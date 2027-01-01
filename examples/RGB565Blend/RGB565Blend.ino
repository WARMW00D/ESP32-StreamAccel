#include <ESP32StreamAccel.h>
using namespace streamaccel;

static const uint16_t a[] = {0xf800, 0xffff, 0x07e0, 0x001f};
static const uint16_t b[] = {0x001f, 0xffff, 0x07e0, 0xf800};
static uint16_t dst[] = {0, 0xffff, 0x07e0, 0};

static void show(const ChangedSpan& s) {
  Serial.printf("first=%u end=%u count=%u\n",
                unsigned(s.first), unsigned(s.end), unsigned(s.count));
  for (uint16_t p : dst) Serial.printf("%04X ", unsigned(p));
  Serial.println();
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  show(blend565_half_update(dst, a, b, 4)); // 0,4,2; 780F FFFF 07E0 780F
  show(blend565_half_update(dst, a, b, 4)); // 4,4,0; no further changes
}

void loop() { delay(1000); }
