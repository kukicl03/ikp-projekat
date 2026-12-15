#include "BufferPool.h"
#include "Check.h"

int main()
{
    using ikp::BufferPool;
    BufferPool pool;
    int indices[BufferPool::capacity];
    CHECK(pool.data(0) == nullptr);
    CHECK(!pool.release(-1));
    CHECK(!pool.release(BufferPool::capacity));

    for (int i = 0; i < BufferPool::capacity; ++i) {
        indices[i] = pool.acquire();
        unsigned char* block = pool.data(indices[i]);
        CHECK(block != nullptr);
        block[0] = static_cast<unsigned char>(i);
        block[BufferPool::blockBytes - 1] = static_cast<unsigned char>(i + 1);
    }
    CHECK(pool.acquire() == BufferPool::empty);

    const int middle = indices[BufferPool::capacity / 2];
    CHECK(pool.release(middle));
    CHECK(pool.data(middle) == nullptr);
    CHECK(!pool.release(middle));
    CHECK(pool.acquire() == middle);
    CHECK(pool.acquire() == BufferPool::empty);

    for (int i = 0; i < BufferPool::capacity; ++i) {
        unsigned char* block = pool.data(indices[i]);
        CHECK(block != nullptr);
        if (indices[i] != middle) {
            CHECK(block[0] == i);
            CHECK(block[BufferPool::blockBytes - 1] == i + 1);
        }
        CHECK(pool.release(indices[i]));
    }
    return 0;
}
