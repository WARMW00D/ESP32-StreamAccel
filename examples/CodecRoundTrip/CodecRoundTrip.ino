#include <ESP32StreamAccel.h>
#include <cstring>

using namespace streamaccel;
static uint8_t previous[512] = {};
static uint8_t current[512] = {};
static uint8_t packet[sizeof(current) + packet_header_bytes];
static uint8_t decoded[sizeof(current)];

void setup() {
  Serial.begin(115200);
  current[42] = 123;
  const size_t bytes = encode_block(current, previous, sizeof(current),
                                    packet, sizeof(packet), nullptr, 0, Policy::Fast);
  const bool ok = bytes && decode_block(packet, bytes, previous, decoded, sizeof(decoded))
               && std::memcmp(current, decoded, sizeof(current)) == 0;
  Serial.printf("StreamAccel %s: %u bytes -> %u bytes, %s\n",
                streamaccel::version, unsigned(sizeof(current)), unsigned(bytes),
                ok ? "OK" : "FAIL");
}

void loop() { delay(1000); }
