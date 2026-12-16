#include "ReceiveWindow.h"
#include "Check.h"

#include <cstring>
#include <utility>

namespace {

using namespace ikp;
constexpr Peer source{0x7f000001, 5000};

struct Sink {
    Message message;
    int count = 0;
    bool full = false;

    static bool deliver(void* context, Message& incoming)
    {
        auto& sink = *static_cast<Sink*>(context);
        if (sink.full) {
            return false;
        }
        sink.message = std::move(incoming);
        ++sink.count;
        return true;
    }
};

// Svaki prihvaćen paket mora dobiti dekodabilan ACK za svoj prenos i broj.
int send(ReceiveWindow& window, Segment segment, const unsigned char* message,
    std::uint64_t time, bool expectAck = true, Peer peer = source)
{
    unsigned char wire[BufferPool::blockBytes];
    unsigned char ack[packetHeaderBytes];
    const auto* payload = message ? message + segment.offset() : nullptr;
    const auto size = encodeData(segment, payload, segment.payloadBytes(), wire, sizeof(wire));
    CHECK(size > 0);
    CHECK(window.receive(peer, wire, size, time, ack) == expectAck);
    if (expectAck) {
        PacketView view;
        CHECK(decodePacket(ack, sizeof(ack), view));
        CHECK(matchesAck(view, segment.transferId, segment.sequence));
    }
    return 0;
}

int reorderedAndRepeated()
{
    Sink sink;
    ReceiveWindow window({2, 2, 10, 3, 100}, Sink::deliver, &sink);
    CHECK(window.valid());
    const unsigned char message[]{0, 1, 2, 255, 4, 5, 6};
    CHECK(send(window, {42, 2, 7, 2}, message, 0, false) == 0);
    CHECK(send(window, {42, 1, 7, 2}, message, 1) == 0);
    CHECK(send(window, {42, 1, 7, 2}, message, 2) == 0);
    CHECK(send(window, {42, 0, 7, 2}, message, 3, false, {source.address, 5001}) == 0);
    CHECK(send(window, {42, 0, 7, 2}, message, 4, false, {1, source.port}) == 0);
    CHECK(send(window, {43, 0, 7, 2}, message, 5, false) == 0);
    CHECK(send(window, {42, 0, 6, 2}, message, 6, false) == 0);
    CHECK(send(window, {42, 0, 7, 3}, message, 7, false) == 0);
    CHECK(send(window, {42, 0, 7, 2}, message, 8) == 0);
    CHECK(send(window, {42, 0, 7, 2}, message, 9) == 0);
    CHECK(send(window, {42, 3, 7, 2}, message, 10) == 0);
    CHECK(sink.count == 0);
    CHECK(send(window, {42, 2, 7, 2}, message, 11) == 0);
    CHECK(sink.count == 1 && sink.message.size == sizeof(message));
    CHECK(std::memcmp(sink.message.data.get(), message, sizeof(message)) == 0);
    CHECK(send(window, {42, 3, 7, 2}, message, 12) == 0);
    CHECK(send(window, {42, 0, 6, 2}, message, 13, false) == 0);
    CHECK(send(window, {43, 0, 3, 2}, message, 14) == 0);
    CHECK(send(window, {42, 2, 7, 2}, message, 15) == 0);
    CHECK(sink.count == 1);
    CHECK(send(window, {43, 1, 3, 2}, message, 16) == 0);
    CHECK(sink.count == 2 && sink.message.size == 3);
    CHECK(send(window, {42, 0, 0, 2}, nullptr, 17, true, {source.address, 5001}) == 0);
    CHECK(sink.count == 3 && sink.message.size == 0);
    return 0;
}

int damagedAndBackpressure()
{
    Sink sink;
    ReceiveWindow window({}, Sink::deliver, &sink);
    unsigned char wire[64]{};
    unsigned char ack[packetHeaderBytes]{};
    auto bytes = encodeAck(1, 0, wire, sizeof(wire));
    CHECK(!window.receive(source, wire, bytes, 0, ack));
    const unsigned char message[]{5, 0, 7};
    bytes = encodeData({1, 0, 3, 3}, message, 3, wire, sizeof(wire));
    CHECK(!window.receive(source, wire, bytes - 1, 1, ack));
    wire[packetHeaderBytes] ^= 1;
    CHECK(!window.receive(source, wire, bytes, 2, ack));
    sink.full = true;
    CHECK(send(window, {2, 1, 3, 2}, message, 3) == 0);
    CHECK(send(window, {2, 0, 3, 2}, message, 4, false) == 0);
    CHECK(sink.count == 0);
    sink.full = false;
    CHECK(send(window, {2, 0, 3, 2}, message, 5) == 0);
    CHECK(send(window, {2, 0, 3, 2}, message, 6) == 0);
    CHECK(sink.count == 1 && sink.message.size == sizeof(message));
    CHECK(std::memcmp(sink.message.data.get(), message, sizeof(message)) == 0);
    return 0;
}

int timeoutsAndReuse()
{
    Sink sink;
    ReceiveWindow window({1, 64, 10, 3, 100}, Sink::deliver, &sink);
    unsigned char message[128]{};
    for (unsigned i = 0; i < sizeof(message); ++i) {
        message[i] = static_cast<unsigned char>(i);
    }
    for (unsigned i = 1; i < 64; ++i) {
        CHECK(send(window, {5, i, 128, 1}, message, i) == 0);
    }
    window.expire(101);
    for (unsigned i = 0; i < 128; ++i) {
        const unsigned sequence = i < 64 ? 63 - i : 191 - i;
        CHECK(send(window, {6, sequence, 128, 1}, message, 102) == 0);
    }
    CHECK(sink.count == 1 && sink.message.size == sizeof(message));
    CHECK(std::memcmp(sink.message.data.get(), message, sizeof(message)) == 0);
    CHECK(send(window, {6, 127, 128, 1}, message, 201) == 0);
    CHECK(send(window, {6, 0, 0, 1}, nullptr, 202) == 0);
    CHECK(send(window, {6, 0, 0, 1}, nullptr, 203) == 0);
    CHECK(sink.count == 2 && !sink.message.data && sink.message.size == 0);
    return 0;
}

int manyMessages()
{
    Sink sink;
    ReceiveWindow window({}, Sink::deliver, &sink);
    for (unsigned id = 1; id <= 10000; ++id) {
        const unsigned char message[]{static_cast<unsigned char>(id >> 8), static_cast<unsigned char>(id)};
        CHECK(send(window, {id, 0, 2, 1024}, message, id) == 0);
        CHECK(sink.message.size == 2 && std::memcmp(message, sink.message.data.get(), 2) == 0);
    }
    const unsigned char first[]{0, 1};
    CHECK(send(window, {1, 0, 2, 1024}, first, 10001) == 0);
    CHECK(sink.count == 10000);
    return 0;
}

} // namespace

int main()
{
    CHECK(reorderedAndRepeated() == 0);
    CHECK(damagedAndBackpressure() == 0);
    CHECK(timeoutsAndReuse() == 0);
    CHECK(manyMessages() == 0);
    return 0;
}
