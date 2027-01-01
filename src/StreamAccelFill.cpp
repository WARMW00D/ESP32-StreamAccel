#include "StreamAccelGraphics.h"
#include <string.h>

namespace streamaccel {
// Keep the sketch-wide optimization policy unchanged. T measured packed32
// -O2 and scalar16 -O3; this alias-safe implementation needs its own HW check.
#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O2")))
#endif
void fill565(uint16_t* dst, uint16_t color, size_t n) {
    if (!n) return;
    // Naturally aligned uint16_t buffers, including a 2-byte offset.
    if ((reinterpret_cast<uintptr_t>(dst) & 3u) != 0) {
        *dst++ = color;
        --n;
    }
    const uint32_t pair = uint32_t(color) | (uint32_t(color) << 16);
#if defined(__GNUC__) || defined(__clang__)
    // Explicit alias-safe word stores on ESP GCC, even under -fno-builtin.
    // Match the counted packed32 loop measured by T, not a memcpy per pair.
    typedef uint32_t AliasWord __attribute__((__may_alias__));
    auto* words = reinterpret_cast<AliasWord*>(dst);
    const size_t count = n / 2;
    for (size_t i = 0; i < count; ++i) words[i] = pair;
    dst += count * 2;
    n &= 1u;
#else
    while (n >= 2) {
        // memcpy rather than a uint32_t* cast: no strict-aliasing violation.
        memcpy(dst, &pair, sizeof(pair));
        dst += 2;
        n -= 2;
    }
#endif
    if (n) *dst = color;
}
}
