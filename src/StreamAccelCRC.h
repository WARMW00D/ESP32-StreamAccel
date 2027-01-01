#pragma once
#include <stddef.h>
#include <stdint.h>

namespace streamaccel {
// Optional 4 KiB table. Place in internal SRAM for the caller-managed fast path.
// Initialize once before use; do not modify concurrently with CRC calls.
struct Crc32Table { uint32_t words[4][256]; };
void crc32_prepare(Crc32Table& table);

// CRC-32/ISO-HDLC (reflected IEEE polynomial 0xedb88320).
// previous is the finalized CRC of preceding bytes; start with zero.
// data may be nullptr only when n == 0. An empty chunk returns previous.
// nullptr table uses the immutable built-in table; no allocation or lazy init.
uint32_t crc32_ieee(const void* data, size_t n, uint32_t previous = 0,
                    const Crc32Table* table = nullptr);
}
