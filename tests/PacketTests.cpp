#include "Packet.h"
#include "Check.h"

#include <cstring>

int main()
{
    constexpr std::uint64_t transferId = 0x0123456789ABCDEFu;
    const unsigned char payload[] = {0x00, 0xFF};
    const ikp::Segment last{transferId, 1, 6, 4};
    // Fiksni vektor izracunat pomocu struct.pack i zlib.crc32.
    const unsigned char expected[] = {
        0x49, 0x4B, 0x01, 0x01, 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF,
        0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x00, 0x06, 0x00, 0x04, 0x00, 0x02,
        0x88, 0xCC, 0x8A, 0x7E, 0x00, 0xFF
    };
    unsigned char wire[ikp::BufferPool::blockBytes]{};
    ikp::PacketView decoded;

    CHECK(ikp::encodeData(last, payload, sizeof(payload), wire, sizeof(wire)) == sizeof(expected));
    CHECK(std::memcmp(wire, expected, sizeof(expected)) == 0);
    CHECK(ikp::decodePacket(wire, sizeof(expected), decoded));
    CHECK(decoded.type == ikp::PacketType::data);
    CHECK(decoded.segment.transferId == transferId);
    CHECK(decoded.segment.sequence == 1);
    CHECK(decoded.segment.messageBytes == 6);
    CHECK(decoded.segment.segmentBytes == 4);
    CHECK(decoded.segment.offset() == 4);
    CHECK(decoded.segment.payloadBytes() == 2);
    CHECK(std::memcmp(decoded.payload, payload, sizeof(payload)) == 0);
    CHECK(!ikp::matchesAck(decoded, transferId, 1));

    for (std::size_t bytes = 0; bytes < sizeof(expected); ++bytes) {
        CHECK(!ikp::decodePacket(wire, bytes, decoded));
    }
    CHECK(!ikp::decodePacket(wire, sizeof(expected) + 1, decoded));
    // Svaki bajt zaglavlja i korisnih podataka mora biti zasticen.
    for (std::size_t index = 0; index < sizeof(expected); ++index) {
        wire[index] ^= 1;
        CHECK(!ikp::decodePacket(wire, sizeof(expected), decoded));
        wire[index] ^= 1;
    }
    CHECK(decoded.segment.transferId == transferId && decoded.payload == wire + ikp::packetHeaderBytes);

    CHECK(ikp::encodeData(last, payload, sizeof(payload), wire, sizeof(expected) - 1) == 0);
    CHECK(ikp::encodeData(last, payload, 1, wire, sizeof(wire)) == 0);
    CHECK(ikp::encodeData(last, nullptr, sizeof(payload), wire, sizeof(wire)) == 0);
    CHECK(ikp::encodeData({transferId, 0xFFFFFFFFu, 6, 4}, payload, 2, wire, sizeof(wire)) == 0);
    CHECK(ikp::encodeData({transferId, 0, ikp::maxMessageBytes + 1, 4},
        payload, 2, wire, sizeof(wire)) == 0);
    CHECK(std::memcmp(wire, expected, sizeof(expected)) == 0);

    CHECK(ikp::encodeAck(0, 1, wire, sizeof(wire)) == 0);
    CHECK(ikp::encodeAck(transferId, 1, wire, sizeof(wire)) == ikp::packetHeaderBytes);
    CHECK(ikp::decodePacket(wire, ikp::packetHeaderBytes, decoded));
    CHECK(ikp::matchesAck(decoded, transferId, 1));
    CHECK(!ikp::matchesAck(decoded, transferId + 1, 1));
    CHECK(!ikp::matchesAck(decoded, transferId, 2));
    CHECK(decoded.payload == nullptr);
    CHECK(!ikp::decodePacket(wire, ikp::packetHeaderBytes + 1, decoded));
    wire[11] ^= 1;
    CHECK(!ikp::decodePacket(wire, ikp::packetHeaderBytes, decoded));

    CHECK(ikp::encodeData({transferId, 0, 0, 4}, nullptr, 0, wire, sizeof(wire))
        == ikp::packetHeaderBytes);
    CHECK(ikp::decodePacket(wire, ikp::packetHeaderBytes, decoded));
    CHECK(decoded.type == ikp::PacketType::data && decoded.payload == nullptr);
    CHECK(decoded.segment.payloadBytes() == 0);

    std::memset(wire, 0xA5, ikp::maxSegmentBytes);
    CHECK(ikp::encodeData({transferId, 0, ikp::maxMessageBytes, ikp::maxSegmentBytes},
        wire, ikp::maxSegmentBytes, wire, sizeof(wire)) == sizeof(wire));
    CHECK(ikp::decodePacket(wire, sizeof(wire), decoded));
    CHECK(decoded.segment.payloadBytes() == ikp::maxSegmentBytes);
    for (int index = 0; index < ikp::maxSegmentBytes; ++index) {
        CHECK(decoded.payload[index] == 0xA5);
    }
    return 0;
}
