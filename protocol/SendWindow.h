#pragma once

#include "Config.h"
#include "Packet.h"

namespace ikp {

enum class DatagramSendResult { sent, wouldBlock, error };
using DatagramSender = DatagramSendResult (*)(void* context,
    const unsigned char* datagram, std::size_t bytes);

enum class SendStatus {
    idle, active, complete, transferTimeout, attemptsExhausted, error, cancelled
};

// Predajna nit upravlja jednom instancom i svim njenim datagramima.
class SendWindow {
public:
    // Pozajmljuje nepromenjen sadržaj do završetka prenosa. Odbija novi zahtev dok je
    // prethodni aktivan. Sva vremena su milisekunde istog monotonog sata.
    bool start(const Config& config, std::uint64_t transferId,
        const unsigned char* message, std::uint32_t bytes, std::uint64_t nowMs);

    // Šalje nove i istekle segmente preko neblokirajućeg pozivaoca.
    // Datagramski bafer važi samo tokom poziva. Funkcija send ne zove metode prozora.
    SendStatus sendPending(std::uint64_t nowMs, DatagramSender send, void* context);

    // Prihvata dekodirani ACK sa očekivanog udaljenog soketa nakon provere
    // adrese i porta u predajnoj niti. Vraća true samo za novu potvrdu.
    bool acknowledge(const PacketView& packet, std::uint64_t nowMs);

    // Prekida aktivni prenos i vraća sve blokove.
    void cancel();
    SendStatus status() const { return status_; }
    // Broj stvarno poslatih ponavljanja za poslednji započeti prenos.
    std::uint64_t retransmissions() const { return retransmissions_; }

private:
    struct Slot {
        int block = BufferPool::empty;
        std::size_t bytes = 0;
        std::uint64_t sentAt = 0;
        int attempts = 0;
        bool confirmed = false;
    };

    Slot& slotAt(std::uint32_t sequence);
    bool fill();
    bool expire(std::uint64_t nowMs);
    void finish(SendStatus status);

    BufferPool pool_;
    Slot slots_[BufferPool::capacity];
    Config config_;
    const unsigned char* message_ = nullptr;
    std::uint32_t messageBytes_ = 0;
    std::uint64_t transferId_ = 0;
    std::uint64_t startedAt_ = 0;
    std::uint64_t retransmissions_ = 0;
    std::uint32_t segmentCount_ = 0;
    std::uint32_t base_ = 0;
    std::uint32_t next_ = 0;
    SendStatus status_ = SendStatus::idle;
};

} // namespace ikp
