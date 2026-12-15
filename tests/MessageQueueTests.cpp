#include "MessageQueue.h"
#include "Check.h"

#include <thread>

namespace {

using ikp::Message;
using ikp::MessageQueue;
using ikp::QueueResult;

int checksBoundsAndOrder()
{
    MessageQueue queue;
    Message output;
    CHECK(queue.valid());
    CHECK(queue.pop(output, 10) == QueueResult::timeout);

    // Napuni red dvaput i pomeri indekse preko kraja niza između ciklusa.
    for (int round = 0; round < 2; ++round) {
        for (int index = 0; index < MessageQueue::capacity; ++index) {
            const auto value = static_cast<unsigned char>(round * MessageQueue::capacity + index);
            Message input{std::make_unique<unsigned char[]>(1), 1};
            input.data[0] = value;
            CHECK(queue.push(input, 0) == QueueResult::ok);
            CHECK(input.data == nullptr && input.size == 0);
        }
        Message overflow{std::make_unique<unsigned char[]>(1), 1};
        const auto* original = overflow.data.get();
        CHECK(queue.push(overflow, 10) == QueueResult::timeout);
        CHECK(overflow.data.get() == original && overflow.size == 1);

        for (int index = 0; index < MessageQueue::capacity; ++index) {
            CHECK(queue.pop(output, 0) == QueueResult::ok);
            CHECK(output.size == 1 && output.data[0] == round * MessageQueue::capacity + index);
        }
    }
    const auto* last = output.data.get();
    CHECK(queue.pop(output, 0) == QueueResult::timeout);
    CHECK(output.data.get() == last && output.size == 1);
    return 0;
}

int checksConcurrentTransfer()
{
    MessageQueue queue;
    CHECK(queue.valid());
    constexpr int count = 10000;
    bool sentAll = true;
    std::thread sender([&] {
        for (int index = 0; index < count; ++index) {
            Message input{std::make_unique<unsigned char[]>(2), 2};
            input.data[0] = static_cast<unsigned char>(index >> 8);
            input.data[1] = static_cast<unsigned char>(index);
            if (queue.push(input, 1000) != QueueResult::ok) {
                sentAll = false;
                break;
            }
        }
        queue.close();
    });
    Message output;
    int received = 0;
    bool ordered = true;
    QueueResult result;
    while ((result = queue.pop(output, 1000)) == QueueResult::ok) {
        if (output.size != 2 || ((output.data[0] << 8) | output.data[1]) != received) {
            ordered = false;
        }
        ++received;
    }
    queue.close();
    sender.join();
    CHECK(sentAll);
    CHECK(ordered && received == count && result == QueueResult::closed);
    return 0;
}

int checksShutdown()
{
    MessageQueue full;
    MessageQueue empty;
    CHECK(full.valid() && empty.valid());
    for (int index = 0; index < MessageQueue::capacity; ++index) {
        Message input;
        CHECK(full.push(input, 0) == QueueResult::ok);
    }

    QueueResult pushResult = QueueResult::error;
    QueueResult popResult = QueueResult::error;
    Message unsent{std::make_unique<unsigned char[]>(1), 1};
    const auto* original = unsent.data.get();
    std::thread writer([&] { pushResult = full.push(unsent, INFINITE); });
    std::thread reader([&] {
        Message output;
        popResult = empty.pop(output, INFINITE);
    });
    const DWORD writerWaiting = WaitForSingleObject(writer.native_handle(), 20);
    const DWORD readerWaiting = WaitForSingleObject(reader.native_handle(), 20);
    full.close();
    empty.close();
    writer.join();
    reader.join();

    CHECK(writerWaiting == WAIT_TIMEOUT && readerWaiting == WAIT_TIMEOUT);
    CHECK(pushResult == QueueResult::closed && popResult == QueueResult::closed);
    CHECK(unsent.data.get() == original && unsent.size == 1);
    CHECK(full.push(unsent, 0) == QueueResult::closed);

    Message output;
    for (int index = 0; index < MessageQueue::capacity; ++index) {
        CHECK(full.pop(output, 0) == QueueResult::ok);
        CHECK(output.data == nullptr && output.size == 0);
    }
    CHECK(full.pop(output, 0) == QueueResult::closed);
    return 0;
}

} // namespace

int main()
{
    CHECK(checksBoundsAndOrder() == 0);
    CHECK(checksConcurrentTransfer() == 0);
    CHECK(checksShutdown() == 0);
    return 0;
}
