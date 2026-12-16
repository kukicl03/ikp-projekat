#pragma once

#include <cstdint>
#include <memory>

namespace ikp {

// Vlasnik cele poruke. Za praznu poruku data može biti nullptr.
struct Message {
    std::unique_ptr<unsigned char[]> data;
    std::uint32_t size = 0;
};

} // namespace ikp
