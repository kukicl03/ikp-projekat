#include "Config.h"
#include "UdpSocket.h"
#include <stdio.h>

int main()
{
    const ikp::Config config;
    if (!config.valid()) {
        fputs("Neispravna konfiguracija posiljaoca.\n", stderr);
        return 1;
    }
    ikp::UdpSocket socket;
    const int error = socket.open(INADDR_LOOPBACK, 0);
    if (error != 0) {
        fprintf(stderr, "Posiljalac: WinSock greska %d\n", error);
        return 1;
    }
    printf("Posiljalac: UDP provera OK, prozor %d, segment %d B.\n",
           config.windowSize, config.segmentBytes);
    return 0;
}
