#include "Output.h"

#include <windows.h>
#include <cwchar>

namespace ikp {

// Ime određuje primalac. CREATE_NEW čuva postojeće fajlove od prepisivanja.
bool saveFile(const wchar_t* directory, unsigned& number, const Message& message)
{
    wchar_t path[MAX_PATH];
    HANDLE file = INVALID_HANDLE_VALUE;
    while (file == INVALID_HANDLE_VALUE) {
        const int length = std::swprintf(path, MAX_PATH, L"%ls\\poruka-%06u.bin", directory, ++number);
        if (length < 0 || length >= MAX_PATH) {
            return false;
        }
        file = CreateFileW(path, GENERIC_WRITE, 0, nullptr, CREATE_NEW, FILE_ATTRIBUTE_NORMAL, nullptr);
        if (file == INVALID_HANDLE_VALUE && GetLastError() != ERROR_FILE_EXISTS) {
            return false;
        }
    }
    DWORD written = 0;
    const bool ok = message.size == 0 ||
        (WriteFile(file, message.data.get(), message.size, &written, nullptr) && written == message.size);
    if (!CloseHandle(file) || !ok) {
        return false;
    }
    std::fprintf(stderr, "Sacuvano poruka-%06u.bin (%u B)\n", number, message.size);
    return true;
}

bool printMessage(std::FILE* output, const Message& message)
{
    return (!message.size || std::fwrite(message.data.get(), 1, message.size, output) == message.size)
        && std::fputc('\n', output) != EOF && std::fflush(output) == 0;
}

} // namespace ikp
