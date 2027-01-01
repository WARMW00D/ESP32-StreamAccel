#include "StreamAccelCRC.h"
#include <string.h>

namespace streamaccel {
namespace {
// Generated offline as literals: no RAM initialization, heap or lock.
const Crc32Table default_table = {
#include "StreamAccelCRC_table.inc"
};
}

void crc32_prepare(Crc32Table& table) {
    memcpy(&table, &default_table, sizeof(table));
}

#if defined(__GNUC__) && !defined(__clang__)
__attribute__((optimize("O2")))
#endif
uint32_t crc32_ieee(const void* data, size_t n, uint32_t previous,
                    const Crc32Table* table) {
    if (!n) return previous;
    const uint8_t* p = static_cast<const uint8_t*>(data);
    const auto& t = (table ? *table : default_table).words;
    uint32_t c = ~previous;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && (defined(__GNUC__) || defined(__clang__))
    // Consume at most three bytes before aligned word loads; no per-word
    // unaligned memcpy call on targets that do not inline memcpy.
    while (n && (reinterpret_cast<uintptr_t>(p) & 3u)) {
        c = t[0][(c ^ *p++) & 255u] ^ (c >> 8);
        --n;
    }
#endif
    while (n >= 4) {
        uint32_t v;
#if defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__ && (defined(__GNUC__) || defined(__clang__))
        typedef uint32_t AliasWord __attribute__((__may_alias__));
        v = *reinterpret_cast<const AliasWord*>(p);
#elif defined(__BYTE_ORDER__) && __BYTE_ORDER__ == __ORDER_LITTLE_ENDIAN__
        memcpy(&v, p, sizeof(v));
#else
        v = uint32_t(p[0]) | (uint32_t(p[1]) << 8) |
            (uint32_t(p[2]) << 16) | (uint32_t(p[3]) << 24);
#endif
        v ^= c;
        c = t[3][v & 255u] ^ t[2][(v >> 8) & 255u] ^
            t[1][(v >> 16) & 255u] ^ t[0][v >> 24];
        p += 4;
        n -= 4;
    }
    while (n--) c = t[0][(c ^ *p++) & 255u] ^ (c >> 8);
    return ~c;
}
}
