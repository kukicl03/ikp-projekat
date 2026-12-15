#include "Config.h"
#include "BufferPool.h"
#include "Check.h"
#include "Packet.h"

int main()
{
    ikp::Config config;
    CHECK(config.valid());

    config.segmentBytes = 0;
    CHECK(!config.valid());
    config.segmentBytes = ikp::maxSegmentBytes + 1;
    CHECK(!config.valid());
    config.segmentBytes = ikp::maxSegmentBytes;
    config.windowSize = ikp::BufferPool::capacity;
    CHECK(config.valid());
    ++config.windowSize;
    CHECK(!config.valid());
    config.windowSize = 0;
    CHECK(!config.valid());

    config = {};
    config.maxAttempts = 0;
    CHECK(!config.valid());
    config = {};
    config.ackTimeoutMs = 0;
    CHECK(!config.valid());
    config = {};
    config.transferTimeoutMs = config.ackTimeoutMs - 1;
    CHECK(!config.valid());
    return 0;
}
