#pragma once
#include <stddef.h>
#include <stdint.h>
namespace streamaccel {
constexpr size_t max_block_bytes = 65535;
constexpr size_t packet_header_bytes = 3;
// Wire IDs retained from Performance-Lab 0.4.3.
enum class Method : uint8_t { RAW=0, DELTA=1, LZ4=2, SAME=3, RLE8=4, RLE16=5 };
enum class Policy : uint8_t { Raw, Fast, Smallest };
// Optional existing LZ4 raw-block implementation supplied by the caller.
// encode returns zero on failure; callbacks must honor bounds and exact decoded length.
struct Lz4Backend {
    size_t (*encode)(void*, const uint8_t*, size_t, uint8_t*, size_t);
    bool (*decode)(void*, const uint8_t*, size_t, uint8_t*, size_t);
    void* context;
};
// Buffers must not overlap. prev=nullptr means independent/key block.
// Built-in methods require no scratch. Optional LZ4 encoding requires n bytes scratch.
// Fast chooses the first successful sampled candidate; Smallest evaluates all built-ins.
// Returns packet length or 0 on failure. Packet: method, payload length LE16, payload.
size_t encode_block(const uint8_t* current, const uint8_t* prev, size_t n,
                    uint8_t* packet, size_t capacity, uint8_t* scratch,
                    size_t scratch_capacity, Policy policy=Policy::Fast,
                    const Lz4Backend* lz4=nullptr);
// On false, output may have changed; never commit it as predictor until verified.
// Caller provides integrity/sequence checks (e.g. ROM CRC), not part of this wire format.
bool decode_block(const uint8_t* packet, size_t length, const uint8_t* prev,
                  uint8_t* out, size_t n, const Lz4Backend* lz4=nullptr);


}
