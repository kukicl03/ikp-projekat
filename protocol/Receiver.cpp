#include "Receiver.h"

#include <process.h>

namespace ikp {

Receiver::Receiver(const Config& config) : window_(config, enqueue, this) {}

Receiver::~Receiver()
{
    stop();
}

int Receiver::start(unsigned long address, unsigned short port)
{
    if (thread_ || stopping_) {
        return WSAEALREADY;
    }
    if (!queue_.valid() || !window_.valid()) {
        return WSAEINVAL;
    }
    const int error = socket_.open(address, port);
    if (error) {
        return error;
    }
    sockaddr_in local{};
    int size = sizeof(local);
    if (getsockname(socket_.handle(), reinterpret_cast<sockaddr*>(&local), &size) == SOCKET_ERROR) {
        return WSAGetLastError();
    }
    port_ = ntohs(local.sin_port);
    thread_ = reinterpret_cast<HANDLE>(_beginthreadex(nullptr, 0, run, this, 0, nullptr));
    return thread_ ? 0 : ERROR_NOT_ENOUGH_MEMORY;
}

QueueResult Receiver::pop(Message& message, DWORD timeoutMs)
{
    return queue_.pop(message, timeoutMs);
}

int Receiver::stop()
{
    stopping_ = true;
    if (thread_) {
        WaitForSingleObject(thread_, INFINITE);
        CloseHandle(thread_);
        thread_ = nullptr;
    }
    return error_;
}

unsigned __stdcall Receiver::run(void* context)
{
    auto& receiver = *static_cast<Receiver*>(context);
    receiver.error_ = receiver.receiveLoop();
    receiver.queue_.close();
    return 0;
}

bool Receiver::enqueue(void* context, Message& message)
{
    auto& receiver = *static_cast<Receiver*>(context);
    const auto result = receiver.queue_.push(message, 0);
    if (result == QueueResult::error) {
        receiver.error_ = ERROR_INVALID_HANDLE;
    }
    return result == QueueResult::ok;
}

int Receiver::receiveLoop()
{
    unsigned char datagram[BufferPool::blockBytes];
    unsigned char ack[packetHeaderBytes];
    while (!stopping_) {
        const int ready = socket_.waitReadable(50);
        if (ready == SOCKET_ERROR) {
            return WSAGetLastError();
        }
        if (stopping_) {
            break;
        }
        if (!ready) {
            window_.expire(GetTickCount64());
            continue;
        }

        sockaddr_in source{};
        int size = sizeof(source);
        const int bytes = recvfrom(socket_.handle(), reinterpret_cast<char*>(datagram),
            sizeof(datagram), 0, reinterpret_cast<sockaddr*>(&source), &size);
        if (bytes == SOCKET_ERROR) {
            const int error = WSAGetLastError();
            // Prevelik datagram i nedostupan prethodni pošiljalac ne prekidaju prijem.
            if (error == WSAEMSGSIZE || error == WSAEWOULDBLOCK || error == WSAECONNRESET) {
                continue;
            }
            return error;
        }

        const Peer peer{ntohl(source.sin_addr.s_addr), ntohs(source.sin_port)};
        if (!window_.receive(peer, datagram, bytes, GetTickCount64(), ack)) {
            if (error_) {
                return error_;
            }
            continue;
        }
        const int sent = sendto(socket_.handle(), reinterpret_cast<const char*>(ack),
            sizeof(ack), 0, reinterpret_cast<const sockaddr*>(&source), size);
        if (sent == SOCKET_ERROR) {
            const int error = WSAGetLastError();
            // Ako nema prostora za ACK, pošiljalac će ponoviti DATA.
            if (error != WSAEWOULDBLOCK && error != WSAENOBUFS && error != WSAECONNRESET) {
                return error;
            }
        }
    }
    return 0;
}

} // namespace ikp
