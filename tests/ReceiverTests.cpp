#include "Receiver.h"
#include "Output.h"
#include "Check.h"

#include <cstring>
#include <cwchar>

namespace {

using namespace ikp;
constexpr unsigned char content[]{0, 1, 0xFF, 3, 4};

int exchange(UdpSocket& sender, const sockaddr_in& destination,
    Segment segment, bool damage = false)
{
    unsigned char bytes[BufferPool::blockBytes]{};
    const auto size = static_cast<int>(encodeData(segment, content + segment.offset(),
        segment.payloadBytes(), bytes, sizeof(bytes)));
    CHECK(size > 0);
    if (damage) {
        bytes[size - 1] ^= 1;
    }
    CHECK(sendto(sender.handle(), reinterpret_cast<const char*>(bytes), size, 0,
        reinterpret_cast<const sockaddr*>(&destination), sizeof(destination)) == size);
    if (damage) {
        CHECK(sender.waitReadable(100) == 0);
        return 0;
    }
    CHECK(sender.waitReadable(1500) == 1);
    sockaddr_in source{};
    int length = sizeof(source);
    const int read = recvfrom(sender.handle(), reinterpret_cast<char*>(bytes), sizeof(bytes),
        0, reinterpret_cast<sockaddr*>(&source), &length);
    CHECK(read == packetHeaderBytes);
    CHECK(source.sin_addr.s_addr == destination.sin_addr.s_addr && source.sin_port == destination.sin_port);
    PacketView ack;
    CHECK(decodePacket(bytes, read, ack));
    CHECK(matchesAck(ack, segment.transferId, segment.sequence));
    return 0;
}

int fileOutput(const Message& message)
{
    wchar_t folder[64];
    CHECK(std::swprintf(folder, 64, L"ikp-output-%lu", GetCurrentProcessId()) > 0);
    CHECK(CreateDirectoryW(folder, nullptr));
    unsigned number = 0;
    CHECK(saveFile(folder, number, message) && number == 1);
    number = 0;
    CHECK(saveFile(folder, number, Message{}) && number == 2);
    for (unsigned i = 1; i <= 2; ++i) {
        wchar_t path[MAX_PATH];
        CHECK(std::swprintf(path, MAX_PATH, L"%ls\\poruka-%06u.bin", folder, i) > 0);
        HANDLE file = CreateFileW(path, GENERIC_READ, 0, nullptr, OPEN_EXISTING, 0, nullptr);
        CHECK(file != INVALID_HANDLE_VALUE);
        unsigned char bytes[sizeof(content) + 1]{};
        DWORD read = 0;
        const BOOL ok = ReadFile(file, bytes, sizeof(bytes), &read, nullptr);
        CHECK(CloseHandle(file));
        CHECK(ok && read == (i == 1 ? sizeof(content) : 0));
        CHECK(std::memcmp(content, bytes, read) == 0);
        CHECK(DeleteFileW(path));
    }
    CHECK(RemoveDirectoryW(folder));
    return 0;
}

} // namespace

int main()
{
    ikp::Receiver receiver(ikp::Config{});
    CHECK(receiver.start(INADDR_LOOPBACK, 0) == 0);
    CHECK(receiver.port() != 0);
    ikp::UdpSocket sender;
    CHECK(sender.open(INADDR_LOOPBACK, 0) == 0);
    sockaddr_in destination{};
    destination.sin_family = AF_INET;
    destination.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    destination.sin_port = htons(receiver.port());

    ikp::Message output;
    CHECK(exchange(sender, destination, {7, 0, 5, 2}, true) == 0);
    CHECK(exchange(sender, destination, {8, 1, 5, 2}) == 0);
    CHECK(exchange(sender, destination, {8, 0, 5, 2}) == 0);
    CHECK(receiver.pop(output, 0) == ikp::QueueResult::timeout);
    CHECK(exchange(sender, destination, {8, 2, 5, 2}) == 0);
    CHECK(exchange(sender, destination, {8, 2, 5, 2}) == 0);
    CHECK(receiver.pop(output, 1000) == ikp::QueueResult::ok);
    CHECK(output.size == sizeof(content));
    CHECK(std::memcmp(content, output.data.get(), sizeof(content)) == 0);
    CHECK(fileOutput(output) == 0);
    CHECK(receiver.pop(output, 0) == ikp::QueueResult::timeout);

    // Već potvrđene poruke ostaju dostupne i nakon gašenja niti.
    CHECK(exchange(sender, destination, {9, 0, 0, 2}) == 0);
    CHECK(exchange(sender, destination, {10, 1, 5, 2}) == 0);
    CHECK(receiver.stop() == 0);
    CHECK(receiver.pop(output, 0) == ikp::QueueResult::ok && output.size == 0);
    CHECK(receiver.pop(output, 0) == ikp::QueueResult::closed);
    return 0;
}
