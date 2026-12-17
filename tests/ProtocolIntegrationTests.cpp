#include "Check.h"
#include "ReceiveWindow.h"
#include "SendWindow.h"

#include <cstdio>
#include <cstring>
#include <memory>
#include <utility>

namespace {

using namespace ikp;
constexpr Peer source{0x7f000001, 5000};

struct Datagram {
    unsigned char data[BufferPool::blockBytes];
    std::size_t size;
};

struct Sink {
    Message message;
    int deliveries = 0;

    // Preuzimamo bafer kao pri uspešnoj predaji u red.
    static bool deliver(void* context, Message& incoming)
    {
        auto& sink = *static_cast<Sink*>(context);
        sink.message = std::move(incoming);
        ++sink.deliveries;
        return true;
    }

    bool matches(const unsigned char* data, std::uint32_t size) const
    {
        return message.size == size && (size == 0 ||
            (message.data && std::memcmp(message.data.get(), data, size) == 0));
    }
};

enum class Ack { accept, duplicate, drop, none };

struct Link {
    SendWindow sender;
    Sink sink;
    ReceiveWindow receiver;
    Datagram packets[BufferPool::capacity];
    int count = 0;
    std::uint64_t now = 0;

    explicit Link(const Config& config) : receiver(config, Sink::deliver, &sink) {}

    // SendWindow pozajmljuje datagram samo tokom poziva. Čuvamo kopiju
    // da bismo menjali redosled i sadržaj bez promene bloka za ponavljanje.
    static DatagramSendResult capture(void* context, const unsigned char* data, std::size_t size)
    {
        auto& link = *static_cast<Link*>(context);
        if (link.count == BufferPool::capacity || size > BufferPool::blockBytes) {
            return DatagramSendResult::error;
        }
        auto& packet = link.packets[link.count++];
        std::memcpy(packet.data, data, size);
        packet.size = size;
        return DatagramSendResult::sent;
    }

    // Svaki poziv zamenjuje prethodnu grupu. Neprosleđeni paketi su izgubljeni.
    SendStatus sendAt(std::uint64_t time)
    {
        now = time;
        count = 0;
        return sender.sendPending(now, capture, this);
    }

    // ACK vraćamo predajnom prozoru tek po izlasku iz sendPending.
    int forward(int index, std::uint64_t id, std::uint32_t sequence, Ack expected = Ack::accept)
    {
        CHECK(index >= 0 && index < count);
        const auto& packet = packets[index];
        unsigned char ack[packetHeaderBytes];
        const bool accepted = receiver.receive(source, packet.data, packet.size, now, ack);
        CHECK(accepted == (expected != Ack::none));
        if (accepted) {
            PacketView view;
            CHECK(decodePacket(ack, sizeof(ack), view));
            CHECK(matchesAck(view, id, sequence));
            if (expected != Ack::drop) {
                CHECK(sender.acknowledge(view, now) == (expected == Ack::accept));
            }
        }
        return 0;
    }
};

int lostAndDamagedData()
{
    constexpr Config config{3, 3, 20, 3, 200};
    const unsigned char bytes[]{0, 1, 2, 255, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15};
    Link link(config);
    CHECK(link.receiver.valid());
    CHECK(link.sender.start(config, 42, bytes, sizeof(bytes), 0));
    CHECK(link.sendAt(0) == SendStatus::active && link.count == 3);

    // DATA 0 gubimo, DATA 1 kvarimo posle CRC-a, DATA 2 stiže dvaput.
    CHECK(link.packets[1].size > packetHeaderBytes);
    link.packets[1].data[packetHeaderBytes] ^= 1;
    CHECK(link.forward(1, 42, 1, Ack::none) == 0);
    CHECK(link.forward(2, 42, 2) == 0);
    CHECK(link.forward(2, 42, 2, Ack::duplicate) == 0);
    CHECK(link.sink.deliveries == 0);
    CHECK(link.sendAt(19) == SendStatus::active && link.count == 0);
    CHECK(link.sendAt(20) == SendStatus::active && link.count == 2);
    CHECK(link.forward(1, 42, 1) == 0);
    CHECK(link.forward(0, 42, 0) == 0);

    // Oba kružna prozora ponovo koriste ista mesta. Poslednji segment je kraći.
    CHECK(link.sendAt(21) == SendStatus::active && link.count == 3);
    CHECK(link.forward(2, 42, 5) == 0);
    CHECK(link.forward(1, 42, 4) == 0);
    CHECK(link.sink.deliveries == 0);
    CHECK(link.forward(0, 42, 3) == 0);
    CHECK(link.sender.status() == SendStatus::complete);
    CHECK(link.sender.retransmissions() == 2);
    CHECK(link.sink.deliveries == 1 && link.sink.matches(bytes, sizeof(bytes)));
    return 0;
}

int lostFinalAck()
{
    constexpr Config config{2, 2, 20, 3, 200};
    const unsigned char bytes[]{0, 255, 3};
    Link link(config);
    CHECK(link.sender.start(config, 43, bytes, sizeof(bytes), 0));
    CHECK(link.sendAt(0) == SendStatus::active && link.count == 2);
    CHECK(link.forward(0, 43, 0) == 0);
    CHECK(link.forward(1, 43, 1, Ack::drop) == 0);
    CHECK(link.sink.deliveries == 1 && link.sink.matches(bytes, sizeof(bytes)));
    CHECK(link.sendAt(19) == SendStatus::active && link.count == 0);
    CHECK(link.sendAt(20) == SendStatus::active && link.count == 1);
    CHECK(link.forward(0, 43, 1) == 0);
    CHECK(link.sender.status() == SendStatus::complete);
    CHECK(link.sender.retransmissions() == 1);
    CHECK(link.sink.deliveries == 1);
    return 0;
}

int permanentLossAndRecovery()
{
    constexpr Config config{1, 2, 10, 2, 100};
    const unsigned char bytes[]{1, 2};
    Link link(config);
    CHECK(link.sender.start(config, 44, bytes, sizeof(bytes), 0));
    CHECK(link.sendAt(0) == SendStatus::active && link.count == 2);
    CHECK(link.forward(1, 44, 1) == 0);
    CHECK(link.sendAt(10) == SendStatus::active && link.count == 1);
    CHECK(link.sendAt(20) == SendStatus::attemptsExhausted && link.count == 0);
    CHECK(link.sink.deliveries == 0);
    link.receiver.expire(100);
    CHECK(link.sender.start(config, 45, nullptr, 0, 100));
    CHECK(link.sendAt(100) == SendStatus::active && link.count == 1);
    CHECK(link.forward(0, 45, 0) == 0);
    CHECK(link.sender.status() == SendStatus::complete);
    CHECK(link.sink.deliveries == 1 && link.sink.matches(nullptr, 0));
    return 0;
}

int manyMessages()
{
    const Config config;
    Link link(config);
    for (std::uint32_t id = 1; id <= 10000; ++id) {
        const unsigned char bytes[]{static_cast<unsigned char>(id >> 8), static_cast<unsigned char>(id)};
        CHECK(link.sender.start(config, id, bytes, sizeof(bytes), id));
        CHECK(link.sendAt(id) == SendStatus::active && link.count == 1);
        CHECK(link.forward(0, id, 0) == 0);
        CHECK(link.sender.status() == SendStatus::complete);
        CHECK(link.sink.deliveries == static_cast<int>(id) && link.sink.matches(bytes, sizeof(bytes)));
    }
    return 0;
}

// Bez mrežnog kašnjenja. Sat napreduje samo kada nema novog DATA
// i pošiljalac mora da sačeka rok za ACK. Gubitak uključuje i ponavljanja.
int largeTransfer(const Message& message, const Config& config, int dropEvery, SendStatus expected)
{
    Link link(config);
    CHECK(link.receiver.valid());
    CHECK(link.sender.start(config, 46, message.data.get(), message.size, 0));
    int sent = 0;
    int dropped = 0;
    const auto segments = (message.size - 1) / config.segmentBytes + 1;
    std::uint64_t now = 0;
    while (link.sender.status() == SendStatus::active) {
        CHECK(now <= static_cast<std::uint64_t>(config.transferTimeoutMs));
        if (link.sendAt(now) != SendStatus::active) {
            break;
        }
        if (link.count == 0) {
            now += config.ackTimeoutMs;
            continue;
        }
        for (int i = 0; i < link.count; ++i) {
            ++sent;
            CHECK(static_cast<std::uint32_t>(sent) <= segments * config.maxAttempts);
            if (dropEvery && sent % dropEvery == 0) {
                ++dropped;
                continue;
            }
            PacketView view;
            CHECK(decodePacket(link.packets[i].data, link.packets[i].size, view));
            CHECK(link.forward(i, 46, view.segment.sequence) == 0);
        }
    }
    CHECK(link.sender.status() == expected);
    if (expected == SendStatus::complete) {
        CHECK(link.sink.deliveries == 1 && link.sink.matches(message.data.get(), message.size));
        CHECK(static_cast<std::uint32_t>(sent - dropped) == segments);
        CHECK(link.sender.retransmissions() == static_cast<std::uint64_t>(dropped));
    } else {
        CHECK(now == static_cast<std::uint64_t>(config.transferTimeoutMs));
        CHECK(link.sink.deliveries == 0);
    }
    std::printf("window=%d ack_ms=%d drop_every=%d sent=%d dropped=%d retries=%llu "
        "simulated_ms=%llu status=%s\n", config.windowSize, config.ackTimeoutMs, dropEvery,
        sent, dropped, static_cast<unsigned long long>(link.sender.retransmissions()),
        static_cast<unsigned long long>(now), expected == SendStatus::complete ? "complete" : "transferTimeout");
    return 0;
}

int stress()
{
    Message message;
    message.size = 10 * 1024 * 1024;
    message.data = std::make_unique<unsigned char[]>(message.size);
    for (std::uint32_t i = 0; i < message.size; ++i) {
        message.data[i] = static_cast<unsigned char>((i * 73) ^ (i >> 10) ^ (i >> 18));
    }
    Config config;
    for (int width = 1; width <= BufferPool::capacity; width *= 2) {
        config.windowSize = width;
        CHECK(largeTransfer(message, config, 0, SendStatus::complete) == 0);
    }
    // Isti obrazac gubitaka sa dva roka za ACK, bez izmene parametara biblioteke.
    config = {1024, 8, 250, 8, 120000};
    CHECK(largeTransfer(message, config, 20, SendStatus::transferTimeout) == 0);
    CHECK(largeTransfer(message, config, 5, SendStatus::transferTimeout) == 0);
    config.ackTimeoutMs = 50;
    CHECK(largeTransfer(message, config, 20, SendStatus::complete) == 0);
    CHECK(largeTransfer(message, config, 5, SendStatus::complete) == 0);
    return 0;
}

} // namespace

int main(int argc, char** argv)
{
    if (argc == 2 && std::strcmp(argv[1], "--stress") == 0) {
        return stress();
    }
    CHECK(argc == 1);
    CHECK(lostAndDamagedData() == 0);
    CHECK(lostFinalAck() == 0);
    CHECK(permanentLossAndRecovery() == 0);
    CHECK(manyMessages() == 0);
    return 0;
}
