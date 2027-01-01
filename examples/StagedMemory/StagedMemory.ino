#include <ESP32StreamAccel.h>
#include <esp_heap_caps.h>
#include <cstring>
using namespace streamaccel;

constexpr size_t N = 1024;
static uint16_t scratch[3 * 128]; // internal RAM; three arrays of 128 pixels
static uint8_t tileScratch[2 * 8 * 2 * 2 + 1]; // two bands + local map

void setup() {
  Serial.begin(115200);
  delay(1000);
  const uint32_t caps = MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT;
  uint16_t* a = static_cast<uint16_t*>(heap_caps_malloc(N * 2, caps));
  uint16_t* b = static_cast<uint16_t*>(heap_caps_malloc(N * 2, caps));
  uint16_t* dst = static_cast<uint16_t*>(heap_caps_malloc(N * 2, caps));
  if (a && b && dst) {
    for (size_t i = 0; i < N; ++i) { a[i] = 0xf800; b[i] = 0x001f; dst[i] = 0; }
    ChangedSpan s;
    const bool ok = blend565_half_staged(dst, a, b, N, scratch,
                                        sizeof(scratch) / sizeof(scratch[0]), s);
    Serial.printf("Staged blend: %s, changed=%u, pixel=%04X\n",
                  ok ? "OK" : "FAIL", unsigned(s.count), unsigned(dst[0]));
    const TileLayout l = {8, 4, 16, 2, 4, 2};
    uint8_t map[1];
    DirtyStats stats;
    // First 32 pixels: all four tiles differ between a and b.
    const bool scanOk = scan_dirty_tiles_staged(
        reinterpret_cast<const uint8_t*>(a), reinterpret_cast<const uint8_t*>(b),
        N * 2, l, map, sizeof(map), stats, tileScratch, sizeof(tileScratch));
    if (scanOk) Serial.printf("Staged tiles: map=%02X dirty=%u bytes=%u\n",
                              unsigned(map[0]), unsigned(stats.changed_tiles), unsigned(stats.changed_bytes));
    else Serial.println("Staged scan FAIL");
  } else {
    Serial.println("PSRAM unavailable or allocation failed; example skipped.");
  }
  heap_caps_free(a); heap_caps_free(b); heap_caps_free(dst);
}

void loop() { delay(1000); }
