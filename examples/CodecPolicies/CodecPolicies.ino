#include <ESP32StreamAccel.h>
#include <cstring>
using namespace streamaccel;

static uint8_t previous[512] = {};
static uint8_t current[512] = {};
static uint8_t packet[sizeof(current) + packet_header_bytes];
static uint8_t decoded[sizeof(current)];

static bool test(const char* label, Policy policy, const uint8_t* predictor) {
  const size_t z = encode_block(current, predictor, sizeof(current),
                                packet, sizeof(packet), nullptr, 0, policy);
  const bool ok = z && decode_block(packet, z, predictor, decoded, sizeof(decoded))
                    && std::memcmp(current, decoded, sizeof(current)) == 0;
  Serial.printf("%s: %u bytes, method=%d, %s\n", label, unsigned(z),
                z ? int(packet[0]) : -1, ok ? "OK" : "FAIL");
  return ok;
}

void setup() {
  Serial.begin(115200);
  delay(1000);
  current[42] = 123;
  test("Independent RAW", Policy::Raw, nullptr); // 515 bytes, ID 0
  test("Independent Fast", Policy::Fast, nullptr);
  test("Dependent Smallest", Policy::Smallest, previous); // 6 bytes, ID 1
  std::memcpy(previous, current, sizeof(current)); // local demo only
  test("Unchanged", Policy::Fast, previous); // 3 bytes, ID 3
}

void loop() { delay(1000); }
