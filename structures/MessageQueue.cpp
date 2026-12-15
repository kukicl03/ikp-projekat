#include "MessageQueue.h"

#include <utility>

namespace ikp {

MessageQueue::MessageQueue()
{
    lockReady_ = InitializeCriticalSectionEx(&lock_, 0, 0) != FALSE;
    if (lockReady_) {
        available_ = CreateSemaphoreW(nullptr, 0, capacity, nullptr);
        freeSlots_ = CreateSemaphoreW(nullptr, capacity, capacity, nullptr);
        stopped_ = CreateEventW(nullptr, TRUE, FALSE, nullptr);
    }
}

MessageQueue::~MessageQueue()
{
    if (stopped_) {
        CloseHandle(stopped_);
    }
    if (freeSlots_) {
        CloseHandle(freeSlots_);
    }
    if (available_) {
        CloseHandle(available_);
    }
    if (lockReady_) {
        DeleteCriticalSection(&lock_);
    }
}

bool MessageQueue::valid() const
{
    return lockReady_ && available_ && freeSlots_ && stopped_;
}

QueueResult MessageQueue::push(Message& message, DWORD timeoutMs)
{
    if (!valid()) {
        return QueueResult::error;
    }
    const HANDLE signals[] = {stopped_, freeSlots_};
    const DWORD result = WaitForMultipleObjects(2, signals, FALSE, timeoutMs);
    switch (result) {
    case WAIT_OBJECT_0:
        return QueueResult::closed;
    case WAIT_TIMEOUT:
        return QueueResult::timeout;
    case WAIT_OBJECT_0 + 1:
        break;
    default:
        return QueueResult::error;
    }

    EnterCriticalSection(&lock_);
    if (closed_) {
        // Zatvaranje je nastupilo između rezervacije mesta i ulaska u sekciju.
        ReleaseSemaphore(freeSlots_, 1, nullptr);
        LeaveCriticalSection(&lock_);
        return QueueResult::closed;
    }
    entries_[writeIndex_] = std::move(message);
    message.size = 0;
    writeIndex_ = (writeIndex_ + 1) % capacity;
    ReleaseSemaphore(available_, 1, nullptr);
    LeaveCriticalSection(&lock_);
    return QueueResult::ok;
}

QueueResult MessageQueue::pop(Message& message, DWORD timeoutMs)
{
    if (!valid()) {
        return QueueResult::error;
    }
    // Ako su oba objekta signalizirana, prvo preuzmi raspoloživu poruku.
    const HANDLE signals[] = {available_, stopped_};
    const DWORD result = WaitForMultipleObjects(2, signals, FALSE, timeoutMs);
    switch (result) {
    case WAIT_OBJECT_0 + 1:
        return QueueResult::closed;
    case WAIT_TIMEOUT:
        return QueueResult::timeout;
    case WAIT_OBJECT_0:
        break;
    default:
        return QueueResult::error;
    }

    EnterCriticalSection(&lock_);
    Message next = std::move(entries_[readIndex_]);
    readIndex_ = (readIndex_ + 1) % capacity;
    ReleaseSemaphore(freeSlots_, 1, nullptr);
    LeaveCriticalSection(&lock_);
    message = std::move(next);
    return QueueResult::ok;
}

void MessageQueue::close()
{
    if (!valid()) {
        return;
    }
    EnterCriticalSection(&lock_);
    closed_ = true;
    SetEvent(stopped_);
    LeaveCriticalSection(&lock_);
}

} // namespace ikp
