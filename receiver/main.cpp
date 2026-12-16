#include "Receiver.h"
#include "Output.h"

#include <cstdio>
#include <cwchar>

namespace {

volatile LONG interrupted = 0;

BOOL WINAPI handleInterrupt(DWORD signal)
{
    if (signal != CTRL_C_EVENT && signal != CTRL_BREAK_EVENT) {
        return FALSE;
    }
    InterlockedExchange(&interrupted, 1);
    return TRUE;
}

struct Options {
    ikp::Config config;
    int port = 9000;
    const wchar_t* directory = nullptr;
    bool lan = false;
    bool check = false;
};

bool readNumber(const wchar_t* text, int maximum, int& number)
{
    int value = 0;
    for (; *text; ++text) {
        if (*text < L'0' || *text > L'9') {
            return false;
        }
        value = 10 * value + (*text - L'0');
        if (value > maximum) {
            return false;
        }
    }
    number = value;
    return value > 0;
}

bool parseOptions(int argc, wchar_t** argv, Options& options)
{
    if (argc == 2 && std::wcscmp(argv[1], L"--check") == 0) {
        options.check = true;
        options.port = 0;
        return true;
    }
    for (int i = 1; i < argc; ++i) {
        if (std::wcscmp(argv[i], L"--lan") == 0) {
            options.lan = true;
        } else if (i + 1 < argc && std::wcscmp(argv[i], L"--port") == 0) {
            if (!readNumber(argv[++i], 65535, options.port)) {
                return false;
            }
        } else if (i + 1 < argc && std::wcscmp(argv[i], L"--window") == 0) {
            if (!readNumber(argv[++i], ikp::BufferPool::capacity, options.config.windowSize)) {
                return false;
            }
        } else if (i + 1 < argc && std::wcscmp(argv[i], L"--out") == 0) {
            options.directory = argv[++i];
            const DWORD attributes = GetFileAttributesW(options.directory);
            if (attributes == INVALID_FILE_ATTRIBUTES || !(attributes & FILE_ATTRIBUTE_DIRECTORY)) {
                std::fputs("Izlazni direktorijum ne postoji.\n", stderr);
                return false;
            }
        } else {
            return false;
        }
    }
    return true;
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    Options options;
    if (!parseOptions(argc, argv, options)) {
        std::fputs("receiver.exe [--port 1-65535] [--window 1-64] [--out direktorijum] [--lan]\n"
                   "receiver.exe --check\n", stderr);
        return 1;
    }
    if (!options.check && !SetConsoleCtrlHandler(handleInterrupt, TRUE)) {
        std::fputs("Ne mogu da podesim Ctrl+C.\n", stderr);
        return 1;
    }
    ikp::Receiver receiver(options.config);
    const int error = receiver.start(options.lan ? INADDR_ANY : INADDR_LOOPBACK,
        static_cast<unsigned short>(options.port));
    if (error) {
        std::fprintf(stderr, "Pokretanje primaoca nije uspelo (%d).\n", error);
        return 1;
    }
    std::fprintf(stderr, "Primalac %s:%u, prozor %d. Ctrl+C za kraj.\n",
        options.lan ? "0.0.0.0" : "127.0.0.1", static_cast<unsigned>(receiver.port()),
        options.config.windowSize);
    unsigned number = 0;
    bool ok = true;
    while (!options.check) {
        if (InterlockedCompareExchange(&interrupted, 0, 0)) {
            receiver.stop(); // Isprazni već potvrđene poruke pre izlaska.
        }
        ikp::Message message;
        const auto result = receiver.pop(message, 50);
        if (result == ikp::QueueResult::timeout) {
            continue;
        }
        if (result == ikp::QueueResult::closed) {
            break;
        }
        if (result == ikp::QueueResult::error) {
            std::fputs("Greska reda poruka.\n", stderr);
            ok = false;
            break;
        }
        ok = options.directory ? ikp::saveFile(options.directory, number, message)
                               : ikp::printMessage(stdout, message);
        if (!ok) {
            std::fputs("Greska pri ispisu ili cuvanju poruke.\n", stderr);
            break;
        }
    }
    const int receiveError = receiver.stop();
    if (!options.check) {
        SetConsoleCtrlHandler(handleInterrupt, FALSE);
    }
    if (receiveError) {
        std::fprintf(stderr, "Greska pri prijemu (%d).\n", receiveError);
        return 1;
    }
    return ok ? 0 : 1;
}
