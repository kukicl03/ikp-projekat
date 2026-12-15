#include "Config.h"
#include "BufferPool.h"
#include "Packet.h"

namespace ikp {

bool Config::valid() const
{
    return segmentBytes > 0 && segmentBytes <= maxSegmentBytes
        && windowSize > 0 && windowSize <= BufferPool::capacity
        && ackTimeoutMs > 0 && maxAttempts > 0
        && transferTimeoutMs >= ackTimeoutMs;
}

} // namespace ikp
