#include "Packet.h"

#include <cstring>

namespace ikp {
namespace {

constexpr unsigned char magic[] = {'I', 'K'};
constexpr unsigned char version = 1;
constexpr int transferOffset = 4;
constexpr int sequenceOffset = 12;
constexpr int messageSizeOffset = 16;
constexpr int segmentSizeOffset = 20;
constexpr int payloadSizeOffset = 22;
constexpr int crcOffset = 24;

void writeBigEndian(unsigned char* output, int bytes, std::uint64_t value)
{
    for (int index = bytes - 1; index >= 0; --index) {
        output[index] = static_cast<unsigned char>(value);
        value >>= 8;
    }
}

std::uint64_t readBigEndian(const unsigned char* input, int bytes)
{
    std::uint64_t value = 0;
    for (int index = 0; index < bytes; ++index) {
        value = (value << 8) | input[index];
    }
    return value;
}

std::uint32_t updateCrc(std::uint32_t crc, const unsigned char* input,
    std::size_t bytes)
{
    for (std::size_t index = 0; index < bytes; ++index) {
        crc ^= input[index];
        for (int bit = 0; bit < 8; ++bit) {
            const std::uint32_t polynomial = (crc & 1u) ? 0xEDB88320u : 0u;
            crc = (crc >> 1) ^ polynomial;
        }
    }
    return crc;
}

std::uint32_t packetCrc(const unsigned char* packet, std::size_t payloadBytes)
{
    const auto headerCrc = updateCrc(0xFFFFFFFFu, packet, crcOffset);
    return updateCrc(headerCrc, packet + packetHeaderBytes, payloadBytes)
        ^ 0xFFFFFFFFu;
}

bool validData(const Segment& segment)
{
    if (segment.transferId == 0 || segment.segmentBytes == 0
        || segment.segmentBytes > maxSegmentBytes || segment.messageBytes > maxMessageBytes) {
        return false;
    }
    if (segment.messageBytes == 0) {
        return segment.sequence == 0;
    }
    const auto lastSequence = (segment.messageBytes - 1) / segment.segmentBytes;
    return segment.sequence <= lastSequence;
}

void writeHeader(unsigned char* output, PacketType type, const Segment& segment,
    std::uint16_t payloadBytes)
{
    output[0] = magic[0];
    output[1] = magic[1];
    output[2] = version;
    output[3] = static_cast<unsigned char>(type);
    writeBigEndian(output + transferOffset, 8, segment.transferId);
    writeBigEndian(output + sequenceOffset, 4, segment.sequence);
    writeBigEndian(output + messageSizeOffset, 4, segment.messageBytes);
    writeBigEndian(output + segmentSizeOffset, 2, segment.segmentBytes);
    writeBigEndian(output + payloadSizeOffset, 2, payloadBytes);
    writeBigEndian(output + crcOffset, 4, packetCrc(output, payloadBytes));
}

} // namespace

std::uint32_t Segment::offset() const
{
    return sequence * segmentBytes;
}

std::uint16_t Segment::payloadBytes() const
{
    const auto remaining = messageBytes - offset();
    return remaining < segmentBytes ? static_cast<std::uint16_t>(remaining) : segmentBytes;
}

std::size_t encodeData(const Segment& segment, const unsigned char* payload,
    std::size_t payloadBytes, unsigned char* output, std::size_t capacity)
{
    if (!validData(segment) || payloadBytes != segment.payloadBytes()
        || (payloadBytes != 0 && payload == nullptr)
        || output == nullptr || capacity < packetHeaderBytes + payloadBytes) {
        return 0;
    }
    if (payloadBytes != 0) {
        std::memmove(output + packetHeaderBytes, payload, payloadBytes);
    }
    writeHeader(output, PacketType::data, segment, static_cast<std::uint16_t>(payloadBytes));
    return packetHeaderBytes + payloadBytes;
}

std::size_t encodeAck(std::uint64_t transferId, std::uint32_t sequence,
    unsigned char* output, std::size_t capacity)
{
    if (transferId == 0 || output == nullptr || capacity < packetHeaderBytes) {
        return 0;
    }
    writeHeader(output, PacketType::ack, {transferId, sequence, 0, 0}, 0);
    return packetHeaderBytes;
}

bool decodePacket(const unsigned char* datagram, std::size_t bytes, PacketView& packet)
{
    if (datagram == nullptr || bytes < packetHeaderBytes || bytes > BufferPool::blockBytes
        || datagram[0] != magic[0] || datagram[1] != magic[1] || datagram[2] != version) {
        return false;
    }

    const auto type = static_cast<PacketType>(datagram[3]);
    const Segment segment{
        readBigEndian(datagram + transferOffset, 8),
        static_cast<std::uint32_t>(readBigEndian(datagram + sequenceOffset, 4)),
        static_cast<std::uint32_t>(readBigEndian(datagram + messageSizeOffset, 4)),
        static_cast<std::uint16_t>(readBigEndian(datagram + segmentSizeOffset, 2))
    };
    const auto payloadBytes = bytes - packetHeaderBytes;
    if (payloadBytes != readBigEndian(datagram + payloadSizeOffset, 2)) {
        return false;
    }
    switch (type) {
    case PacketType::data:
        if (!validData(segment) || payloadBytes != segment.payloadBytes()) {
            return false;
        }
        break;
    case PacketType::ack:
        if (segment.transferId == 0 || segment.messageBytes != 0
            || segment.segmentBytes != 0 || payloadBytes != 0) {
            return false;
        }
        break;
    default:
        return false;
    }
    if (packetCrc(datagram, payloadBytes) != readBigEndian(datagram + crcOffset, 4)) {
        return false;
    }
    packet = {type, segment, payloadBytes == 0 ? nullptr : datagram + packetHeaderBytes};
    return true;
}

bool matchesAck(const PacketView& packet, std::uint64_t transferId,
    std::uint32_t sequence)
{
    return packet.type == PacketType::ack && packet.segment.transferId == transferId
        && packet.segment.sequence == sequence;
}

} // namespace ikp
