#include "ReceiveWindow.h"

#include <cstring>
#include <new>

namespace ikp {

ReceiveWindow::ReceiveWindow(const Config& config, MessageSink deliver, void* context)
    : config_(config), deliver_(deliver), context_(context),
      history_(new (std::nothrow) Transfer[historySize])
{
    for (int& block : blocks_) {
        block = BufferPool::empty;
    }
}

bool ReceiveWindow::valid() const
{
    return config_.valid() && deliver_ && history_;
}

bool ReceiveWindow::Transfer::matches(Peer source, std::uint64_t id) const
{
    return peer.address == source.address && peer.port == source.port && segment.transferId == id;
}

bool ReceiveWindow::Transfer::consistent(const Segment& other) const
{
    return segment.messageBytes == other.messageBytes && segment.segmentBytes == other.segmentBytes;
}

void ReceiveWindow::reset()
{
    for (int& block : blocks_) {
        if (block != BufferPool::empty) {
            pool_.release(block);
            block = BufferPool::empty;
        }
    }
    message_ = {};
    current_ = {};
    base_ = count_ = 0;
}

void ReceiveWindow::expire(std::uint64_t nowMs)
{
    if (count_ && nowMs - current_.timeMs >= static_cast<std::uint64_t>(config_.transferTimeoutMs)) {
        reset();
    }
}

bool ReceiveWindow::receive(Peer peer, const unsigned char* bytes, std::size_t size,
    std::uint64_t nowMs, unsigned char (&ack)[packetHeaderBytes])
{
    expire(nowMs);
    PacketView packet;
    if (!valid() || !decodePacket(bytes, size, packet) || packet.type != PacketType::data
        || !accept(peer, packet, nowMs)) {
        return false;
    }
    return encodeAck(packet.segment.transferId, packet.segment.sequence, ack, sizeof(ack)) != 0;
}

bool ReceiveWindow::accept(Peer peer, const PacketView& packet, std::uint64_t nowMs)
{
    const auto& segment = packet.segment;
    if (!current_.matches(peer, segment.transferId)) {
        // Stari ACK se mogao izgubiti i dok već primamo sledeću poruku.
        for (int i = 1; i <= historySize; ++i) {
            const auto& old = history_[(next_ + historySize - i) % historySize];
            if (old.segment.transferId == 0 ||
                nowMs - old.timeMs >= static_cast<std::uint64_t>(config_.transferTimeoutMs)) {
                break;
            }
            if (old.matches(peer, segment.transferId)) {
                return old.consistent(segment);
            }
        }
        if (count_ || segment.sequence >= static_cast<std::uint32_t>(config_.windowSize)) {
            return false;
        }

        if (segment.messageBytes) {
            message_.data.reset(new (std::nothrow) unsigned char[segment.messageBytes]);
            if (!message_.data) {
                return false;
            }
        }
        message_.size = segment.messageBytes;
        current_ = {peer, segment, nowMs};
        count_ = message_.size == 0 ? 1 : (message_.size - 1) / segment.segmentBytes + 1;
    }
    if (!current_.consistent(segment) || !store(packet)) {
        return false;
    }
    if (base_ == count_) {
        // Pun red odlaže ACK. Ponovljeni DATA ponovo pokušava predaju cele poruke.
        if (!deliver_(context_, message_)) {
            return false;
        }
        current_.timeMs = nowMs;
        history_[next_] = current_;
        next_ = (next_ + 1) % historySize;
        reset();
    }
    return true;
}

bool ReceiveWindow::store(const PacketView& packet)
{
    const auto& segment = packet.segment;
    const auto width = static_cast<std::uint32_t>(config_.windowSize);
    if (segment.sequence < base_) {
        return true; // Već prepisan u poruku.
    }
    if (segment.sequence - base_ >= width) {
        return false;
    }
    int& block = blocks_[segment.sequence % width];
    if (block != BufferPool::empty) {
        return true; // Već čeka u prozoru.
    }
    block = pool_.acquire();
    if (block == BufferPool::empty) {
        return false;
    }
    if (segment.payloadBytes()) {
        std::memcpy(pool_.data(block), packet.payload, segment.payloadBytes());
    }

    // Samo neprekidan niz pomera levu ivicu kružnog prozora.
    while (base_ < count_) {
        int& first = blocks_[base_ % width];
        if (first == BufferPool::empty) {
            break;
        }
        Segment part = current_.segment;
        part.sequence = base_;
        if (part.payloadBytes()) {
            std::memcpy(message_.data.get() + part.offset(), pool_.data(first), part.payloadBytes());
        }
        pool_.release(first);
        first = BufferPool::empty;
        ++base_;
    }
    return true;
}

} // namespace ikp
