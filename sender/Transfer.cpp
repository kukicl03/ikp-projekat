#include "Transfer.h"

#include <bcrypt.h>

namespace ikp {
namespace {

struct SendContext {
    SOCKET socket;
    const sockaddr_in& peer;
    int error = 0;
};

DatagramSendResult sendDatagram(void* context, const unsigned char* data, std::size_t bytes)
{
    auto& link = *static_cast<SendContext*>(context);
    const auto length = static_cast<int>(bytes);
    const int sent = sendto(link.socket, reinterpret_cast<const char*>(data), length, 0,
        reinterpret_cast<const sockaddr*>(&link.peer), sizeof(link.peer));
    if (sent == length) {
        return DatagramSendResult::sent;
    }
    const int error = sent == SOCKET_ERROR ? WSAGetLastError() : WSAEMSGSIZE;
    if (error == WSAEWOULDBLOCK || error == WSAENOBUFS) {
        return DatagramSendResult::wouldBlock;
    }
    link.error = error;
    return DatagramSendResult::error;
}

int readAck(SOCKET socket, const sockaddr_in& peer, SendWindow& window)
{
    unsigned char datagram[packetHeaderBytes];
    sockaddr_in source{};
    int sourceSize = sizeof(source);
    const int bytes = recvfrom(socket, reinterpret_cast<char*>(datagram), sizeof(datagram),
        0, reinterpret_cast<sockaddr*>(&source), &sourceSize);
    if (bytes == SOCKET_ERROR) {
        const int error = WSAGetLastError();
        return error == WSAEWOULDBLOCK || error == WSAEMSGSIZE ? 0 : error;
    }
    PacketView packet;
    if (source.sin_family == AF_INET && source.sin_addr.s_addr == peer.sin_addr.s_addr
        && source.sin_port == peer.sin_port && decodePacket(datagram, bytes, packet)) {
        window.acknowledge(packet, GetTickCount64());
    }
    return 0;
}

} // namespace

TransferResult sendMessage(const UdpSocket& socket, const sockaddr_in& peer,
    const Config& config, const Message& message, const std::atomic<bool>& stopping)
{
    std::uint64_t id = 0;
    do {
        if (BCryptGenRandom(nullptr, reinterpret_cast<PUCHAR>(&id), sizeof(id),
                BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) {
            return {};
        }
    } while (id == 0);

    SendWindow window;
    if (!window.start(config, id, message.data.get(), message.size, GetTickCount64())) {
        return {};
    }
    SendContext link{socket.handle(), peer};
    const int waitMs = config.ackTimeoutMs < 10 ? config.ackTimeoutMs : 10;
    while (window.status() == SendStatus::active) {
        if (stopping.load()) {
            window.cancel();
            break;
        }
        if (window.sendPending(GetTickCount64(), sendDatagram, &link) != SendStatus::active) {
            break;
        }
        const int ready = socket.waitReadable(waitMs);
        if (ready == SOCKET_ERROR) {
            return {SendStatus::error, WSAGetLastError(), window.retransmissions()};
        }
        if (ready != 0) {
            const int error = readAck(socket.handle(), peer, window);
            if (error != 0) {
                return {SendStatus::error, error, window.retransmissions()};
            }
        }
    }
    return {window.status(), link.error, window.retransmissions()};
}

} // namespace ikp
