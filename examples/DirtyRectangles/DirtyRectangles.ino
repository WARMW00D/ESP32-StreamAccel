#include <ESP32StreamAccel.h>
using namespace streamaccel;

static uint16_t previous[8 * 4] = {};
static uint16_t current[8 * 4] = {};
static const TileLayout layout = {8, 4, 8 * 2, 2, 4, 2};
static uint8_t map[1]; // four tiles
static Rect rects[4];  // worst-case capacity, one per tile

void setup() {
  Serial.begin(115200);
  delay(1000);
  current[1] = 0xffff;
  current[6] = 0xffff;
  DirtyStats stats;
  size_t count = 0;
  const bool ok = scan_dirty_tiles(
      reinterpret_cast<const uint8_t*>(current),
      reinterpret_cast<const uint8_t*>(previous),
      sizeof(current), layout, map, sizeof(map), stats)
      && coalesce_dirty_tiles(layout, map, sizeof(map), rects, 4, count);
  if (!ok) { Serial.println("FAIL"); return; }
  Serial.printf("map=%02X tiles=%u dirty=%u bytes=%u rects=%u\n",
                unsigned(map[0]), unsigned(stats.tiles), unsigned(stats.changed_tiles),
                unsigned(stats.changed_bytes), unsigned(count));
  for (size_t i = 0; i < count; ++i) {
    const Rect& r = rects[i];
    Serial.printf("x=%u y=%u w=%u h=%u\n", unsigned(r.x), unsigned(r.y),
                  unsigned(r.width), unsigned(r.height));
    // Send rows current + (r.y + row)*8 + r.x, r.width pixels each,
    // using your LCD driver. Update previous only after a successful transfer.
  }
}

void loop() { delay(1000); }
