#include "Transfer.h"
#include "MessageQueue.h"

#include <ws2tcpip.h>

#include <cstdio>
#include <cwchar>
#include <new>
#include <system_error>
#include <thread>

namespace {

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
    ikp::Config config;
    const wchar_t* host = L"127.0.0.1";
    int port = 9000;
    const wchar_t* text = nullptr;
    const wchar_t* path = nullptr;
};

bool readNumber(const wchar_t* input, int maximum, int& number)
{
    int value = 0;
    for (; *input; ++input) {
        if (*input < L'0' || *input > L'9') {
            return false;
        }
        value = value * 10 + (*input - L'0');
        if (value > maximum) {
            return false;
        }
    }
    number = value;
    return value > 0;
}

bool parseOptions(int argc, wchar_t** argv, Options& options)
{
    for (int index = 1; index < argc; index += 2) {
        if (index + 1 == argc) {
            return false;
        }
        const wchar_t* flag = argv[index];
        const wchar_t* value = argv[index + 1];
        if (std::wcscmp(flag, L"--host") == 0) {
            options.host = value;
        } else if (std::wcscmp(flag, L"--port") == 0) {
            if (!readNumber(value, 65535, options.port)) {
                return false;
            }
        } else if (std::wcscmp(flag, L"--window") == 0) {
            if (!readNumber(value, ikp::BufferPool::capacity, options.config.windowSize)) {
                return false;
            }
        } else if (std::wcscmp(flag, L"--text") == 0 && !options.text && !options.path) {
            options.text = value;
        } else if (std::wcscmp(flag, L"--file") == 0 && !options.text && !options.path) {
            options.path = value;
        } else {
            return false;
        }
    }
    return options.text || options.path;
}

bool readText(const wchar_t* text, ikp::Message& message)
{
    const int bytes = WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS,
        text, -1, nullptr, 0, nullptr, nullptr);
    if (bytes == 0 || static_cast<unsigned int>(bytes - 1) > ikp::maxMessageBytes) {
        return false;
    }
    message.data.reset(new (std::nothrow) unsigned char[bytes]);
    if (!message.data || WideCharToMultiByte(CP_UTF8, WC_ERR_INVALID_CHARS, text, -1,
            reinterpret_cast<char*>(message.data.get()), bytes, nullptr, nullptr) != bytes) {
        return false;
    }
    message.size = static_cast<std::uint32_t>(bytes - 1);
    return true;
}

bool readFile(const wchar_t* path, ikp::Message& message)
{
    const HANDLE file = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ,
        nullptr, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) {
        return false;
    }
    LARGE_INTEGER size{};
    bool loaded = GetFileType(file) == FILE_TYPE_DISK && GetFileSizeEx(file, &size)
        && size.QuadPart >= 0 && size.QuadPart <= ikp::maxMessageBytes;
    if (loaded && size.QuadPart != 0) {
        const auto bytes = static_cast<DWORD>(size.QuadPart);
        message.data.reset(new (std::nothrow) unsigned char[bytes]);
        DWORD read = 0;
        loaded = message.data && ReadFile(file, message.data.get(), bytes, &read, nullptr)
            && read == bytes;
    }
    CloseHandle(file);
    if (loaded) {
        message.size = static_cast<std::uint32_t>(size.QuadPart);
    }
    return loaded;
}

int checkSocket()
{
    ikp::UdpSocket socket;
    const int error = socket.open(INADDR_LOOPBACK, 0);
    if (error != 0) {
        std::fprintf(stderr, "Provera UDP soketa nije uspela (%d).\n", error);
        return 1;
    }
    return 0;
}

int report(ikp::TransferResult result, std::uint32_t bytes)
{
    switch (result.status) {
    case ikp::SendStatus::complete:
        std::printf("Primalac je potvrdio prenos (%u B).\n", static_cast<unsigned>(bytes));
        return 0;
    case ikp::SendStatus::attemptsExhausted:
        std::fputs("Primalac nije potvrdio sve segmente u zadatom broju pokusaja.\n", stderr);
        break;
    case ikp::SendStatus::transferTimeout:
        std::fputs("Istekao je ukupan rok prenosa.\n", stderr);
        break;
    case ikp::SendStatus::cancelled:
        std::fputs("Prenos je prekinut.\n", stderr);
        return 130;
    default:
        if (result.socketError) {
            std::fprintf(stderr, "WinSock greska pri prenosu (%d).\n", result.socketError);
        } else {
            std::fputs("Prenos nije uspeo.\n", stderr);
        }
        break;
    }
    return 1;
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    if (argc == 2 && std::wcscmp(argv[1], L"--check") == 0) {
        return checkSocket();
    }
    Options options;
    if (!parseOptions(argc, argv, options)) {
        std::fputs("sender.exe [--host IPv4] [--port 1-65535] [--window 1-64] "
                   "(--text poruka | --file putanja)\nsender.exe --check\n", stderr);
        return 1;
    }
    ikp::Message message;
    if (!(options.text ? readText(options.text, message) : readFile(options.path, message))) {
        std::fputs("Ucitavanje poruke ili fajla do 16 MiB nije uspelo.\n", stderr);
        return 1;
    }
    const auto bytes = message.size;
    ikp::MessageQueue queue;
    if (queue.push(message, 0) != ikp::QueueResult::ok) {
        std::fputs("Red poruka nije dostupan.\n", stderr);
        return 1;
    }
    queue.close();

    ikp::UdpSocket socket;
    const int error = socket.open(INADDR_ANY, 0);
    if (error != 0) {
        std::fprintf(stderr, "Otvaranje UDP soketa nije uspelo (%d).\n", error);
        return 1;
    }
    sockaddr_in peer{};
    peer.sin_family = AF_INET;
    peer.sin_port = htons(static_cast<unsigned short>(options.port));
    if (InetPtonW(AF_INET, options.host, &peer.sin_addr) != 1) {
        std::fputs("Unesi IPv4 adresu primaoca.\n", stderr);
        return 1;
    }
    if (!SetConsoleCtrlHandler(handleInterrupt, TRUE)) {
        std::fputs("Ne mogu da podesim Ctrl+C.\n", stderr);
        return 1;
    }
    ikp::TransferResult result;
    std::thread worker;
    try {
        worker = std::thread([&] {
            ikp::Message pending;
            if (queue.pop(pending, INFINITE) == ikp::QueueResult::ok) {
                result = ikp::sendMessage(socket, peer, options.config, pending, interrupted);
            }
        });
    } catch (const std::system_error&) {
        SetConsoleCtrlHandler(handleInterrupt, FALSE);
        std::fputs("Ne mogu da pokrenem predajnu nit.\n", stderr);
        return 1;
    }
    worker.join();
    SetConsoleCtrlHandler(handleInterrupt, FALSE);
    return report(result, bytes);
}
