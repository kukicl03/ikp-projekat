#include "Receiver.h"
#include "Transfer.h"

#include <charconv>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <new>

namespace {

using namespace ikp;

std::atomic<bool> interrupted{false};
static_assert(std::atomic<bool>::is_always_lock_free);

BOOL WINAPI handleInterrupt(DWORD signal)
{
    if (signal != CTRL_C_EVENT && signal != CTRL_BREAK_EVENT) {
        return FALSE;
    }
    interrupted.store(true);
    return TRUE;
}

struct Options {
    Config config;
    int count = 10;
    int bytes = 64;
    int port = 0;
    int pauseSeconds = 0;
};

// Upisuje samo vrednost koja je cela pročitana i unutar granica opcije.
bool parseNumber(const char* text, int minimum, int maximum, int& value)
{
    const char* end = text + std::strlen(text);
    const auto result = std::from_chars(text, end, value);
    return result.ec == std::errc{} && result.ptr == end && value >= minimum && value <= maximum;
}

bool parseOptions(int argc, char** argv, Options& options)
{
    if (argc % 2 == 0) {
        return false;
    }
    for (int index = 1; index < argc; index += 2) {
        const auto* flag = argv[index];
        const auto* value = argv[index + 1];
        bool valid = false;
        if (std::strcmp(flag, "--count") == 0) {
            valid = parseNumber(value, 1, 100000, options.count);
        } else if (std::strcmp(flag, "--bytes") == 0) {
            valid = parseNumber(value, 4, maxMessageBytes, options.bytes);
        } else if (std::strcmp(flag, "--window") == 0) {
            valid = parseNumber(value, 1, BufferPool::capacity, options.config.windowSize);
        } else if (std::strcmp(flag, "--port") == 0) {
            valid = parseNumber(value, 0, 65535, options.port);
        } else if (std::strcmp(flag, "--pause-seconds") == 0) {
            valid = parseNumber(value, 0, 300, options.pauseSeconds);
        }
        if (!valid) {
            return false;
        }
    }
    return true;
}

struct Attempt {
    bool acknowledged = false;
    bool received = false;
};

struct DeliveryCounts {
    int duplicates = 0;
    int invalid = 0;
};

void writeSequence(unsigned char* data, std::uint32_t sequence)
{
    for (int index = 0; index < 4; ++index) {
        data[index] = static_cast<unsigned char>(sequence >> (8 * index));
    }
}

// Svaki zahtev ima redni broj. Upoređuje i veličinu i sve ostale bajtove.
void collect(Receiver& receiver, const Message& sample, Attempt* attempts,
    std::uint32_t started, DeliveryCounts& delivery)
{
    Message output;
    while (receiver.pop(output, 0) == QueueResult::ok) {
        if (output.size != sample.size
            || std::memcmp(output.data.get() + 4, sample.data.get() + 4, sample.size - 4) != 0) {
            ++delivery.invalid;
            continue;
        }
        std::uint32_t sequence = 0;
        for (int index = 3; index >= 0; --index) {
            sequence = (sequence << 8) | output.data[index];
        }
        if (sequence >= started) {
            ++delivery.invalid;
        } else if (attempts[sequence].received) {
            ++delivery.duplicates;
        } else {
            attempts[sequence].received = true;
        }
    }
}

void pauseForSnapshot(int seconds, const char* phase)
{
    if (seconds == 0 || interrupted.load()) {
        return;
    }
    std::printf("snapshot=%s pid=%lu pause_seconds=%d\n", phase, GetCurrentProcessId(), seconds);
    std::fflush(stdout);
    const auto duration = static_cast<std::uint64_t>(seconds) * 1000;
    const auto start = GetTickCount64();
    while (!interrupted.load() && GetTickCount64() - start < duration) {
        Sleep(50);
    }
}

int runBatch(const Options& options)
{
    Receiver receiver(options.config);
    UdpSocket socket;
    const int receiveError = receiver.start(INADDR_LOOPBACK, static_cast<unsigned short>(options.port));
    const int sendError = receiveError == 0 ? socket.open(INADDR_LOOPBACK, 0) : 0;
    if (receiveError || sendError) {
        std::fprintf(stderr, "Pokretanje nije uspelo (prijem=%d, slanje=%d).\n", receiveError, sendError);
        return 1;
    }
    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    peer.sin_port = htons(receiver.port());
    peer.sin_addr.s_addr = htonl(INADDR_LOOPBACK);

    Message sample{std::unique_ptr<unsigned char[]>(new (std::nothrow) unsigned char[options.bytes]),
        static_cast<std::uint32_t>(options.bytes)};
    std::unique_ptr<Attempt[]> attempts(new (std::nothrow) Attempt[options.count]);
    if (!sample.data || !attempts) {
        std::fputs("Nema memorije za test.\n", stderr);
        return 1;
    }
    for (std::uint32_t index = 4; index < sample.size; ++index) {
        sample.data[index] = static_cast<unsigned char>((index * 73) ^ (index >> 7));
    }
    std::printf("port=%u requests=%d bytes_per_request=%d window=%d\n",
        static_cast<unsigned>(receiver.port()), options.count, options.bytes, options.config.windowSize);
    std::fflush(stdout);
    pauseForSnapshot(options.pauseSeconds, "before");

    DeliveryCounts delivery;
    int started = 0;
    std::uint64_t retransmissions = 0;
    const auto start = std::chrono::steady_clock::now();
    while (started < options.count && !interrupted.load()) {
        writeSequence(sample.data.get(), started);
        const auto result = sendMessage(socket, peer, options.config, sample, interrupted);
        retransmissions += result.retransmissions;
        attempts[started].acknowledged = result.status == SendStatus::complete;
        ++started;
        collect(receiver, sample, attempts.get(), started, delivery);
        if (result.status == SendStatus::error) {
            std::fprintf(stderr, "Greska pri slanju zahteva %d (%d).\n", started, result.socketError);
            break;
        }
    }
    const std::chrono::duration<double> elapsed = std::chrono::steady_clock::now() - start;
    pauseForSnapshot(options.pauseSeconds, "after");
    const int stopError = receiver.stop();
    collect(receiver, sample, attempts.get(), started, delivery);

    int acknowledged = 0;
    int delivered = 0;
    int successful = 0;
    for (int index = 0; index < started; ++index) {
        const auto& attempt = attempts[index];
        acknowledged += attempt.acknowledged;
        delivered += attempt.received;
        successful += attempt.acknowledged && attempt.received;
    }
    const auto usefulBytes = static_cast<std::uint64_t>(successful) * sample.size;
    const double goodput = elapsed.count() > 0 ? usefulBytes / elapsed.count() : 0.0;
    std::printf("attempted=%d acknowledged=%d delivered=%d successful=%d failed=%d "
        "duplicates=%d invalid=%d receiver_error=%d\n",
        started, acknowledged, delivered, successful, started - successful,
        delivery.duplicates, delivery.invalid, stopError);
    std::printf("elapsed_s=%.6f useful_bytes=%llu goodput_MiB_s=%.3f retransmissions=%llu\n",
        elapsed.count(), static_cast<unsigned long long>(usefulBytes), goodput / (1024 * 1024),
        static_cast<unsigned long long>(retransmissions));
    if (interrupted.load()) {
        return 130;
    }
    return successful == options.count && delivery.duplicates == 0 && delivery.invalid == 0
        && stopError == 0 ? 0 : 1;
}

} // namespace

int main(int argc, char** argv)
{
    Options options;
    if (argc == 2 && std::strcmp(argv[1], "--help") == 0) {
        std::puts("udp_batch [--count 1-100000] [--bytes 4-16777216] "
            "[--window 1-64] [--port 0-65535] [--pause-seconds 0-300]");
        return 0;
    }
    if (!parseOptions(argc, argv, options) || !SetConsoleCtrlHandler(handleInterrupt, TRUE)) {
        std::fputs("Neispravne opcije ili nedostupan Ctrl+C. Pokreni udp_batch --help.\n", stderr);
        return 1;
    }
    const int result = runBatch(options);
    SetConsoleCtrlHandler(handleInterrupt, FALSE);
    return result;
}
