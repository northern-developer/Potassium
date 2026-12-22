#pragma once

#include <cstdint>
#include <utility>

namespace ptasm {

/// The low `bits` bits set: all 64 from 64 on.
[[nodiscard]] constexpr uint64_t mask(int bits) {
    constexpr int kWidest = 64;
    return bits >= kWidest ? ~uint64_t{0} : (uint64_t{1} << static_cast<unsigned>(bits)) - 1;
}

/// Whether bytes [first, end) leave an address space of `addressBits`: every
/// byte must lie in [0, 2^addressBits); an address with no bytes (a label, a
/// section's end) may be 2^addressBits, one past the last.
[[nodiscard]] constexpr bool outsideAddressSpace(int64_t first, int64_t end, int addressBits) {
    constexpr int kWidest = 64;
    if (first < 0 || end < first) {
        return true;
    }
    return addressBits < kWidest && std::cmp_greater(end, uint64_t{1} << static_cast<unsigned>(addressBits));
}

} // namespace ptasm
