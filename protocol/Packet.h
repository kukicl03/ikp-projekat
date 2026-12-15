#pragma once

#include "BufferPool.h"

#include <cstddef>
#include <cstdint>

namespace ikp {

constexpr int packetHeaderBytes = 28;
constexpr int maxSegmentBytes = BufferPool::blockBytes - packetHeaderBytes;
constexpr std::uint32_t maxMessageBytes = 16u * 1024u * 1024u;

enum class PacketType : unsigned char { data = 1, ack = 2 };

struct Segment {
    std::uint64_t transferId = 0;
    std::uint32_t sequence = 0;
    std::uint32_t messageBytes = 0;
    std::uint16_t segmentBytes = 0;

    // Polja moraju pripadati validnom DATA segmentu.
    std::uint32_t offset() const;
    std::uint16_t payloadBytes() const;
};

struct PacketView {
    PacketType type = PacketType::data;
    Segment segment;
    // Pozajmljeni pogled na datagram. Za ACK i prazan DATA je nullptr.
    const unsigned char* payload = nullptr;
};

// Upisuju paket u bafer pozivaoca i vracaju duzinu datagrama.
// Na gresku vracaju 0 i ne menjaju izlazni bafer.
// DATA prihvata preklapanje ulaznih podataka i izlaznog bafera.
std::size_t encodeData(const Segment& segment, const unsigned char* payload,
    std::size_t payloadBytes, unsigned char* output, std::size_t capacity);
std::size_t encodeAck(std::uint64_t transferId, std::uint32_t sequence,
    unsigned char* output, std::size_t capacity);

// Proverava format, duzinu i CRC. Na gresku ne menja packet.
bool decodePacket(const unsigned char* datagram, std::size_t bytes, PacketView& packet);

// Poredjenje sa konkretnim zapisom predajnog prozora nakon dekodiranja.
bool matchesAck(const PacketView& packet, std::uint64_t transferId,
    std::uint32_t sequence);

} // namespace ikp
