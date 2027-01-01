#include "ESP32StreamAccel.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace streamaccel;

static uint32_t reference(const uint8_t* p, size_t n, uint32_t prev = 0) {
    uint32_t c = ~prev;
    while (n--) {
        c ^= *p++;
        for (unsigned i = 0; i < 8; ++i)
            c = (c >> 1) ^ ((c & 1u) ? 0xedb88320u : 0u);
    }
    return ~c;
}
int main() {
    assert(std::strcmp(version, "0.2.3") == 0);
    Crc32Table table;
    crc32_prepare(table);
    assert(sizeof(table) == 4096);
    assert(crc32_ieee("123456789", 9) == 0xcbf43926u);
    assert(crc32_ieee(nullptr, 0) == 0);
    assert(crc32_ieee(nullptr, 0, 0xabcdef01u, &table) == 0xabcdef01u);
    std::vector<uint8_t> data(65539);
    uint32_t seed = 0x12345678u;
    for (auto& b : data) {
        seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
        b = uint8_t(seed);
    }
    unsigned checks = 0;
    for (size_t off = 0; off < 4; ++off) {
        for (size_t n = 0; n <= 1024; ++n) {
            auto p = data.data() + off;
            auto crc = reference(p, n);
            assert(crc32_ieee(p, n) == crc);
            assert(crc32_ieee(p, n, 0, &table) == crc);
            size_t split = n / 3;
            assert(crc32_ieee(p + split, n - split, crc32_ieee(p, split)) == crc);
            assert(crc32_ieee(p, n, seed, &table) == reference(p, n, seed));
            checks += 4;
        }
        for (size_t n : {size_t(4096), size_t(16384), size_t(65535)}) {
            auto p = data.data() + off;
            auto crc = reference(p, n);
            uint32_t incremental = 0;
            for (size_t i = 0; i < n;) {
                size_t k = n - i < 127 ? n - i : 127;
                incremental = crc32_ieee(p + i, k, incremental, &table);
                i += k;
            }
            assert(crc32_ieee(p, n) == crc && incremental == crc);
            checks += 2;
        }
    }
    unsigned fill_checks = 0;
    fill565(nullptr, 0, 0);
    for (size_t off = 1; off <= 2; ++off) {
        for (size_t n = 0; n <= 257; ++n) {
            std::vector<uint16_t> buf(n + off + 2, 0xa55au);
            for (uint16_t color : {uint16_t(0), uint16_t(0xffff), uint16_t(0x49b6), uint16_t(0x1234)}) {
                fill565(buf.data() + off, color, n);
                for (size_t i = 0; i < buf.size(); ++i)
                    assert(buf[i] == ((i >= off && i - off < n) ? color : 0xa55au));
                ++fill_checks;
            }
        }
    }
    std::vector<uint16_t> big(16386, 0xa55au);
    fill565(big.data()+1, 0xf81fu, 16384);
    assert(big.front() == 0xa55a && big.back() == 0xa55a);
    for (size_t i=1;i<=16384;++i) assert(big[i] == 0xf81f);
    std::printf("v0.2.3 CRC checks=%u fill cases=%u + large guard OK\n", checks, fill_checks);
}
