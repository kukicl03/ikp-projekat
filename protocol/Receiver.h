#pragma once

#include "UdpSocket.h"
#include "MessageQueue.h"
#include "ReceiveWindow.h"

#include <atomic>

namespace ikp {

// Windows prijemnik. Glavna nit koristi start, pop i stop.
class Receiver {
public:
    explicit Receiver(const Config& config);
    ~Receiver();

    // Pokreće se jednom. Port 0 prepušta izbor sistemu. Uspeh vraća nulu.
    int start(unsigned long address, unsigned short port);
    unsigned short port() const { return port_; }

    // Na uspeh vlasništvo nad celom porukom prelazi na pozivaoca.
    QueueResult pop(Message& message, DWORD timeoutMs);

    // Završava nit i vraća kod greške prijema ili 0. Red se još može isprazniti.
    int stop();

private:
    static unsigned __stdcall run(void* context);
    static bool enqueue(void* context, Message& message);
    int receiveLoop();

    UdpSocket socket_;
    MessageQueue queue_;
    ReceiveWindow window_;
    unsigned short port_ = 0;
    HANDLE thread_ = nullptr;
    std::atomic<bool> stopping_{false};
    int error_ = 0;
};

} // namespace ikp
