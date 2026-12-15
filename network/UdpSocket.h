#pragma once

#include <winsock2.h>

namespace ikp {

class UdpSocket {
public:
    UdpSocket() = default;
    UdpSocket(const UdpSocket&) = delete;
    UdpSocket& operator=(const UdpSocket&) = delete;
    // Oslobadja soket i odgovarajucu WinSock sesiju.
    ~UdpSocket();

    // Otvara neblokirajuci IPv4 soket. Adresa i port su u redosledu bajtova
    // racunara. Port 0 prepusta izbor sistemu. Vraca 0 ili WinSock gresku.
    int open(unsigned long address, unsigned short port);
    // Vraca 1 za podatke, 0 za istek roka ili SOCKET_ERROR za gresku.
    int waitReadable(int timeoutMs) const;
    // Pozajmljeni handle. Vlasnistvo ostaje u ovoj instanci.
    SOCKET handle() const { return socket_; }

private:
    SOCKET socket_ = INVALID_SOCKET;
};

} // namespace ikp
