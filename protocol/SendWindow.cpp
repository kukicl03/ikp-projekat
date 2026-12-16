#include "SendWindow.h"

namespace ikp {

bool SendWindow::start(const Config& config, std::uint64_t transferId,
    const unsigned char* message, std::uint32_t bytes, std::uint64_t nowMs)
{
    if (status_ == SendStatus::active || !config.valid() || transferId == 0
        || bytes > maxMessageBytes || (bytes != 0 && message == nullptr)) {
        return false;
    }

    config_ = config;
    transferId_ = transferId;
    message_ = message;
    messageBytes_ = bytes;
    startedAt_ = nowMs;
    retransmissions_ = 0;
    segmentCount_ = bytes == 0 ? 1 : (bytes - 1) / config_.segmentBytes + 1;
    base_ = 0;
    next_ = 0;
    status_ = SendStatus::active;
    return true;
}

SendWindow::Slot& SendWindow::slotAt(std::uint32_t sequence)
{
    return slots_[sequence % config_.windowSize];
}

bool SendWindow::fill()
{
    const auto capacity = static_cast<std::uint32_t>(config_.windowSize);
    while (next_ < segmentCount_ && next_ - base_ < capacity) {
        const Segment segment{transferId_, next_, messageBytes_,
            static_cast<std::uint16_t>(config_.segmentBytes)};
        auto& slot = slotAt(next_);
        slot.block = pool_.acquire();
        const auto payloadBytes = segment.payloadBytes();
        const auto* payload = payloadBytes == 0 ? nullptr : message_ + segment.offset();
        slot.bytes = encodeData(segment, payload, payloadBytes,
            pool_.data(slot.block), BufferPool::blockBytes);
        if (slot.bytes == 0) {
            return false;
        }
        ++next_;
    }
    return true;
}

bool SendWindow::expire(std::uint64_t nowMs)
{
    if (nowMs - startedAt_ < static_cast<std::uint64_t>(config_.transferTimeoutMs)) {
        return false;
    }
    finish(SendStatus::transferTimeout);
    return true;
}

SendStatus SendWindow::sendPending(std::uint64_t nowMs, DatagramSender send, void* context)
{
    if (status_ != SendStatus::active || expire(nowMs)) {
        return status_;
    }
    if (send == nullptr || !fill()) {
        finish(SendStatus::error);
        return status_;
    }

    const auto ackTimeout = static_cast<std::uint64_t>(config_.ackTimeoutMs);
    bool blocked = false;
    for (auto sequence = base_; sequence < next_; ++sequence) {
        auto& slot = slotAt(sequence);
        if (slot.confirmed || (slot.attempts != 0 && nowMs - slot.sentAt < ackTimeout)) {
            continue;
        }
        if (slot.attempts == config_.maxAttempts) {
            finish(SendStatus::attemptsExhausted);
            break;
        }
        if (blocked) {
            continue;
        }
        switch (send(context, pool_.data(slot.block), slot.bytes)) {
        case DatagramSendResult::sent:
            retransmissions_ += slot.attempts != 0;
            slot.sentAt = nowMs;
            ++slot.attempts;
            break;
        case DatagramSendResult::wouldBlock:
            blocked = true;
            break;
        case DatagramSendResult::error:
            finish(SendStatus::error);
            return status_;
        }
    }
    return status_;
}

bool SendWindow::acknowledge(const PacketView& packet, std::uint64_t nowMs)
{
    const auto sequence = packet.segment.sequence;
    if (status_ != SendStatus::active || expire(nowMs) || sequence < base_
        || sequence >= next_ || !matchesAck(packet, transferId_, sequence)) {
        return false;
    }
    auto& slot = slotAt(sequence);
    if (slot.confirmed || slot.attempts == 0) {
        return false;
    }
    pool_.release(slot.block);
    slot.block = BufferPool::empty;
    slot.confirmed = true;

    while (base_ < next_ && slotAt(base_).confirmed) {
        slotAt(base_) = {};
        ++base_;
    }
    if (base_ == segmentCount_) {
        finish(SendStatus::complete);
    }
    return true;
}

void SendWindow::cancel()
{
    if (status_ == SendStatus::active) {
        finish(SendStatus::cancelled);
    }
}

void SendWindow::finish(SendStatus status)
{
    for (auto& slot : slots_) {
        if (slot.block != BufferPool::empty) {
            pool_.release(slot.block);
        }
        slot = {};
    }
    message_ = nullptr;
    status_ = status;
}

} // namespace ikp
