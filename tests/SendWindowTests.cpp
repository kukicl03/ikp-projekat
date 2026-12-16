#include "SendWindow.h"
#include "Check.h"

#include <cstring>

namespace {

using namespace ikp;

struct Wire {
    const unsigned char* message = nullptr;
    std::uint32_t sequences[80]{};
    int packetCount = 0;
    DatagramSendResult result = DatagramSendResult::sent;

    static DatagramSendResult send(void* context, const unsigned char* bytes,
        std::size_t size)
    {
        auto& wire = *static_cast<Wire*>(context);
        PacketView packet;
        if (!decodePacket(bytes, size, packet) || packet.type != PacketType::data
            || wire.packetCount >= 80) {
            return DatagramSendResult::error;
        }
        const auto payloadBytes = packet.segment.payloadBytes();
        if (payloadBytes != 0 && (wire.message == nullptr
            || std::memcmp(packet.payload, wire.message + packet.segment.offset(),
                payloadBytes) != 0)) {
            return DatagramSendResult::error;
        }
        if (wire.result == DatagramSendResult::sent) {
            wire.sequences[wire.packetCount++] = packet.segment.sequence;
        }
        return wire.result;
    }
};

bool ack(SendWindow& window, std::uint64_t id, std::uint32_t sequence, std::uint64_t time)
{
    unsigned char datagram[packetHeaderBytes];
    const auto bytes = encodeAck(id, sequence, datagram, sizeof(datagram));
    PacketView packet;
    return decodePacket(datagram, bytes, packet) && window.acknowledge(packet, time);
}

int checksSlidingAndLostAck()
{
    const Config config{2, 2, 20, 3, 200};
    const unsigned char message[]{1, 2, 3, 4, 5, 6, 7};
    SendWindow window;
    Wire wire{message};
    CHECK(!window.start(config, 0, message, sizeof(message), 100));
    CHECK(window.start(config, 1, message, sizeof(message), 100));
    CHECK(!window.start(config, 2, message, sizeof(message), 100));
    CHECK(!ack(window, 1, 0, 100));
    CHECK(window.sendPending(100, Wire::send, &wire) == SendStatus::active);
    CHECK(wire.packetCount == 2 && wire.sequences[0] == 0 && wire.sequences[1] == 1);

    CHECK(!ack(window, 9, 0, 105));
    CHECK(!ack(window, 1, 2, 105));
    CHECK(ack(window, 1, 1, 105));
    CHECK(!ack(window, 1, 1, 105));
    CHECK(window.sendPending(119, Wire::send, &wire) == SendStatus::active);
    CHECK(wire.packetCount == 2);
    CHECK(window.sendPending(120, Wire::send, &wire) == SendStatus::active);
    CHECK(wire.packetCount == 3 && wire.sequences[2] == 0);
    CHECK(window.retransmissions() == 1);

    CHECK(ack(window, 1, 0, 121));
    CHECK(window.sendPending(121, Wire::send, &wire) == SendStatus::active);
    CHECK(wire.packetCount == 5 && wire.sequences[3] == 2 && wire.sequences[4] == 3);
    CHECK(ack(window, 1, 3, 122));
    CHECK(ack(window, 1, 2, 123));
    CHECK(window.status() == SendStatus::complete);
    CHECK(!ack(window, 1, 2, 125));
    return 0;
}

int checksFailuresAndReuse()
{
    const Config config{1, 1, 10, 2, 30};
    SendWindow window;
    Wire wire;
    CHECK(window.start(config, 4, nullptr, 0, 100));
    wire.result = DatagramSendResult::wouldBlock;
    CHECK(window.sendPending(100, Wire::send, &wire) == SendStatus::active);
    CHECK(window.sendPending(101, Wire::send, &wire) == SendStatus::active);
    CHECK(!ack(window, 4, 0, 101));
    CHECK(wire.packetCount == 0);
    wire.result = DatagramSendResult::sent;
    CHECK(window.sendPending(102, Wire::send, &wire) == SendStatus::active);
    CHECK(window.sendPending(112, Wire::send, &wire) == SendStatus::active);
    CHECK(window.sendPending(121, Wire::send, &wire) == SendStatus::active);
    CHECK(window.sendPending(122, Wire::send, &wire) == SendStatus::attemptsExhausted);
    CHECK(wire.packetCount == 2);

    CHECK(window.start(config, 5, nullptr, 0, 200));
    CHECK(window.retransmissions() == 0);
    CHECK(window.sendPending(225, Wire::send, &wire) == SendStatus::active);
    CHECK(!ack(window, 5, 0, 230));
    CHECK(window.status() == SendStatus::transferTimeout);
    CHECK(window.start(config, 6, nullptr, 0, 300));
    wire.result = DatagramSendResult::error;
    CHECK(window.sendPending(305, Wire::send, &wire) == SendStatus::error);

    Config full{1, BufferPool::capacity, 10, 2, 30};
    const unsigned char message[BufferPool::capacity]{};
    wire = Wire{message};
    CHECK(window.start(full, 7, message, sizeof(message), 400));
    CHECK(window.sendPending(400, Wire::send, &wire) == SendStatus::active);
    CHECK(wire.packetCount == BufferPool::capacity);
    window.cancel();
    CHECK(window.status() == SendStatus::cancelled);
    wire.packetCount = 0;
    CHECK(window.start(full, 8, message, sizeof(message), 500));
    CHECK(window.sendPending(500, Wire::send, &wire) == SendStatus::active);
    CHECK(wire.packetCount == BufferPool::capacity);
    for (std::uint32_t sequence = 0; sequence < sizeof(message); ++sequence) {
        CHECK(ack(window, 8, sequence, 505));
    }
    CHECK(window.status() == SendStatus::complete);
    return 0;
}

} // namespace

int main()
{
    CHECK(checksSlidingAndLostAck() == 0);
    CHECK(checksFailuresAndReuse() == 0);
    return 0;
}
