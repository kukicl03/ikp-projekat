#include "Receiver.h"
#include "Check.h"

#include <cstring>
#include <cwchar>

namespace {

int runSender(const wchar_t* executable, unsigned short port, const wchar_t* source,
    const wchar_t* value)
{
    wchar_t command[MAX_PATH * 3];
    CHECK(std::swprintf(command, MAX_PATH * 3, L"\"%ls\" --port %u --window 3 %ls \"%ls\"",
        executable, static_cast<unsigned>(port), source, value) > 0);
    STARTUPINFOW startup{};
    startup.cb = sizeof(startup);
    PROCESS_INFORMATION process{};
    CHECK(CreateProcessW(executable, command, nullptr, nullptr, FALSE, 0,
        nullptr, nullptr, &startup, &process));
    CloseHandle(process.hThread);
    const DWORD wait = WaitForSingleObject(process.hProcess, 10000);
    DWORD exitCode = 1;
    if (wait == WAIT_OBJECT_0) {
        GetExitCodeProcess(process.hProcess, &exitCode);
    } else {
        TerminateProcess(process.hProcess, 1);
        WaitForSingleObject(process.hProcess, 1000);
    }
    CloseHandle(process.hProcess);
    CHECK(wait == WAIT_OBJECT_0 && exitCode == 0);
    return 0;
}

int checkMessage(ikp::Receiver& receiver, const void* expected, std::size_t bytes)
{
    ikp::Message message;
    CHECK(receiver.pop(message, 1000) == ikp::QueueResult::ok);
    CHECK(message.size == bytes);
    CHECK(std::memcmp(message.data.get(), expected, bytes) == 0);
    return 0;
}

int checkFile(const wchar_t* sender, ikp::Receiver& receiver)
{
    wchar_t temp[MAX_PATH];
    wchar_t path[MAX_PATH];
    const DWORD length = GetTempPathW(MAX_PATH, temp);
    CHECK(length > 0 && length < MAX_PATH);
    CHECK(GetTempFileNameW(temp, L"ikp", 0, path));
    unsigned char expected[4099];
    for (std::size_t index = 0; index < sizeof(expected); ++index) {
        expected[index] = static_cast<unsigned char>(index ^ (index >> 8));
    }
    const HANDLE file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, TRUNCATE_EXISTING, 0, nullptr);
    DWORD written = 0;
    bool saved = false;
    if (file != INVALID_HANDLE_VALUE) {
        saved = WriteFile(file, expected, sizeof(expected), &written, nullptr)
            && written == sizeof(expected);
        CloseHandle(file);
    }
    const int status = saved ? runSender(sender, receiver.port(), L"--file", path) : 1;
    CHECK(DeleteFileW(path));
    CHECK(status == 0);
    return checkMessage(receiver, expected, sizeof(expected));
}

} // namespace

int wmain(int argc, wchar_t** argv)
{
    CHECK(argc == 2);
    ikp::Config config;
    config.windowSize = 3;
    ikp::Receiver receiver(config);
    CHECK(receiver.start(INADDR_LOOPBACK, 0) == 0);

    constexpr char text[] = u8"Ćao, svijete!";
    CHECK(runSender(argv[1], receiver.port(), L"--text", L"Ćao, svijete!") == 0);
    CHECK(checkMessage(receiver, text, sizeof(text) - 1) == 0);
    CHECK(checkFile(argv[1], receiver) == 0);
    ikp::Message extra;
    CHECK(receiver.stop() == 0);
    CHECK(receiver.pop(extra, 0) == ikp::QueueResult::closed);
    return 0;
}
