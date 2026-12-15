#pragma once

#include <windows.h>

#include <cstdint>
#include <memory>

namespace ikp {

// Vlasnik celovite poruke. Prazna poruka može imati nullptr i dužinu nula.
struct Message {
    std::unique_ptr<unsigned char[]> data;
    std::uint32_t size = 0;
};

enum class QueueResult { ok, timeout, closed, error };

// Kružni red za predaju poruka između glavne i protokolske niti.
class MessageQueue {
public:
    static constexpr int capacity = 8;

    MessageQueue();
    MessageQueue(const MessageQueue&) = delete;
    MessageQueue& operator=(const MessageQueue&) = delete;

    // Pozvati tek po završetku niti koje koriste red.
    ~MessageQueue();

    // Proverava da li su svi sinhronizacioni resursi napravljeni.
    bool valid() const;

    // Prenosi vlasništvo samo pri rezultatu ok. Nula znači probu bez čekanja.
    QueueResult push(Message& message, DWORD timeoutMs);

    // Pri rezultatu ok preuzima sledeću poruku. Ostali rezultati ne menjaju izlaz.
    QueueResult pop(Message& message, DWORD timeoutMs);

    // Zaustavlja nove upise i budi niti. Preostale poruke mogu se preuzeti.
    void close();

private:
    Message entries_[capacity];
    int readIndex_ = 0;
    int writeIndex_ = 0;
    CRITICAL_SECTION lock_{};
    bool lockReady_ = false;
    bool closed_ = false;
    HANDLE available_ = nullptr;
    HANDLE freeSlots_ = nullptr;
    HANDLE stopped_ = nullptr;
};

} // namespace ikp
