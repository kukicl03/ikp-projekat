#include "UdpSocket.h"

namespace ikp {

UdpSocket::~UdpSocket()
{
    if (socket_ != INVALID_SOCKET) {
        closesocket(socket_);
        WSACleanup();
    }
}

int UdpSocket::open(unsigned long address, unsigned short port)
{
    if (socket_ != INVALID_SOCKET) {
        return WSAEALREADY;
    }
    WSADATA data{};
    const int startupError = WSAStartup(MAKEWORD(2, 2), &data);
    if (startupError != 0) {
        return startupError;
    }

    const SOCKET candidate = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (candidate == INVALID_SOCKET) {
        const int error = WSAGetLastError();
        WSACleanup();
        return error;
    }

    sockaddr_in local{};
    local.sin_family = AF_INET;
    local.sin_addr.s_addr = htonl(address);
    local.sin_port = htons(port);
    u_long nonBlocking = 1;
    if (ioctlsocket(candidate, FIONBIO, &nonBlocking) == SOCKET_ERROR ||
        bind(candidate, reinterpret_cast<const sockaddr*>(&local), sizeof(local)) == SOCKET_ERROR) {
        const int error = WSAGetLastError();
        closesocket(candidate);
        WSACleanup();
        return error;
    }
    socket_ = candidate;
    return 0;
}

int UdpSocket::waitReadable(int timeoutMs) const
{
    if (socket_ == INVALID_SOCKET || timeoutMs < 0) {
        WSASetLastError(WSAEINVAL);
        return SOCKET_ERROR;
    }
    fd_set readSet;
    FD_ZERO(&readSet);
    FD_SET(socket_, &readSet);
    timeval timeout{timeoutMs / 1000, (timeoutMs % 1000) * 1000};
    return select(0, &readSet, nullptr, nullptr, &timeout);
}

} // namespace ikp
