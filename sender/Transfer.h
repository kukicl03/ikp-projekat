#pragma once

#include "UdpSocket.h"
#include "Message.h"
#include "SendWindow.h"

#include <atomic>

namespace ikp {

struct TransferResult {
    SendStatus status = SendStatus::error;
    int socketError = 0;
    std::uint64_t retransmissions = 0;
};

// Prenosi jednu poruku preko već otvorenog neblokirajućeg soketa.
// Nit zadržava poruku i soket do povratka. Druga nit može postaviti stopping.
TransferResult sendMessage(const UdpSocket& socket, const sockaddr_in& peer,
    const Config& config, const Message& message, const std::atomic<bool>& stopping);

} // namespace ikp
