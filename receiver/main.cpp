#include "Config.h"
#include "UdpSocket.h"
#include <stdio.h>

int main()
{
    const ikp::Config config;
    if (!config.valid()) {
        fputs("Neispravna konfiguracija primaoca.\n", stderr);
        return 1;
    }
    ikp::UdpSocket socket;
    const int error = socket.open(INADDR_LOOPBACK, 0);
    if (error != 0) {
        fprintf(stderr, "Primalac: WinSock greska %d\n", error);
        return 1;
    }
    if (socket.waitReadable(0) == SOCKET_ERROR) {
        fprintf(stderr, "Primalac: select greska %d\n", WSAGetLastError());
        return 1;
    }
    printf("Primalac: UDP i select provera OK, prozor %d.\n", config.windowSize);
    return 0;
}
