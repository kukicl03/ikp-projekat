#include "BufferPool.h"

namespace ikp {

BufferPool::BufferPool()
{
    for (int i = 0; i < capacity - 1; ++i) {
        next[i] = i + 1;
    }
    next[capacity - 1] = empty;
}

int BufferPool::acquire()
{
    if (first == empty) {
        return empty;
    }

    const int index = first;
    first = next[index];
    next[index] = inUse;
    return index;
}

unsigned char* BufferPool::data(int index)
{
    if (index < 0 || index >= capacity || next[index] != inUse) {
        return nullptr;
    }
    return blocks[index];
}

bool BufferPool::release(int index)
{
    if (!data(index)) {
        return false;
    }
    next[index] = first;
    first = index;
    return true;
}

} // namespace ikp
