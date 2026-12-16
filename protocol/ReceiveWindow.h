#pragma once

#include "Config.h"
#include "Message.h"
#include "Packet.h"

namespace ikp {

// IPv4 adresa i port u redosledu bajtova računara.
struct Peer {
    std::uint32_t address;
    std::uint16_t port;
};

// Na uspeh preuzima vlasništvo nad porukom. Na neuspeh je ostavlja netaknutu.
using MessageSink = bool (*)(void* context, Message& message);

// Jedna prijemna nit, jedan aktivan prenos. Vreme je monotono u milisekundama.
class ReceiveWindow {
public:
    ReceiveWindow(const Config& config, MessageSink deliver, void* context);
    bool valid() const;

    // Proverava DATA i CRC. Samo pri rezultatu true treba poslati ack izvoru.
    bool receive(Peer peer, const unsigned char* bytes, std::size_t size,
        std::uint64_t nowMs, unsigned char (&ack)[packetHeaderBytes]);

    // Oslobađa nedovršen prenos čak i kada nema novih datagrama.
    void expire(std::uint64_t nowMs);

private:
    struct Transfer {
        Peer peer{};
        Segment segment{};
        std::uint64_t timeMs = 0;

        bool matches(Peer source, std::uint64_t id) const;
        bool consistent(const Segment& other) const;
    };

    bool accept(Peer peer, const PacketView& packet, std::uint64_t nowMs);
    bool store(const PacketView& packet);
    void reset();

    Config config_;
    MessageSink deliver_;
    void* context_;
    BufferPool pool_;
    int blocks_[BufferPool::capacity];
    Transfer current_{};
    Message message_;
    std::uint32_t base_ = 0;
    std::uint32_t count_ = 0;

    // Čuvamo samo metapodatke, uključujući seriju od 10.000 kratkih poruka.
    static constexpr int historySize = 16384;
    std::unique_ptr<Transfer[]> history_;
    int next_ = 0;
};

} // namespace ikp
