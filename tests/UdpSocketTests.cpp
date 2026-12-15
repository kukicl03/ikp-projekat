#include "UdpSocket.h"
#include "Check.h"
#include <string.h>

int main()
{
    ikp::UdpSocket sender;
    ikp::UdpSocket receiver;
    CHECK(sender.open(INADDR_LOOPBACK, 0) == 0);
    CHECK(receiver.open(INADDR_LOOPBACK, 0) == 0);
    CHECK(receiver.open(INADDR_LOOPBACK, 0) == WSAEALREADY);
    CHECK(receiver.waitReadable(5) == 0);

    char bytes[16]{};
    CHECK(recvfrom(receiver.handle(), bytes, sizeof(bytes), 0, nullptr, nullptr) == SOCKET_ERROR);
    CHECK(WSAGetLastError() == WSAEWOULDBLOCK);

    sockaddr_in address{};
    int length = sizeof(address);
    CHECK(getsockname(receiver.handle(), reinterpret_cast<sockaddr*>(&address), &length) == 0);
    const char sample[] = "IKP\0UDP";
    const int sent = sendto(sender.handle(), sample, sizeof(sample), 0,
                            reinterpret_cast<const sockaddr*>(&address), length);
    CHECK(sent == static_cast<int>(sizeof(sample)));
    CHECK(receiver.waitReadable(2000) == 1);
    const int received = recvfrom(receiver.handle(), bytes, sizeof(bytes), 0, nullptr, nullptr);
    CHECK(received == sent);
    CHECK(memcmp(bytes, sample, sizeof(sample)) == 0);
    CHECK(receiver.waitReadable(0) == 0);
    return 0;
}
