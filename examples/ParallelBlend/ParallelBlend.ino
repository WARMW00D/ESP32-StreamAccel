#include <ESP32StreamAccel.h>
#include <StreamAccelEsp32.h>
#include <cstring>
using namespace streamaccel;

constexpr size_t N = 4096;
static uint16_t a[N], b[N], dst[N], reference[N];
#if defined(ESP_PLATFORM)
static Esp32PairWorker worker;
#endif

void setup() {
  Serial.begin(115200);
  delay(1000);
  for (size_t i = 0; i < N; ++i) { a[i] = 0xf800; b[i] = 0x001f; }
  const ChangedSpan expected = blend565_half_update(reference, a, b, N);
  PairExecutor executor = nullptr;
  void* context = nullptr;
#if defined(ESP_PLATFORM)
  if (worker.begin()) { executor = Esp32PairWorker::execute; context = &worker; }
#endif
  const ChangedSpan actual = blend565_half_parallel(dst, a, b, N, executor, context);
  const bool ok = actual.first == expected.first && actual.end == expected.end
               && actual.count == expected.count
               && std::memcmp(dst, reference, sizeof(dst)) == 0;
  Serial.printf("%s: count=%u, pixel=%04X, %s\n",
                executor ? "Dual-core" : "Scalar fallback",
                unsigned(actual.count), unsigned(dst[0]), ok ? "OK" : "FAIL");
#if defined(ESP_PLATFORM)
  worker.end(); // In real firmware, reuse worker across many calls.
#endif
}

void loop() { delay(1000); }
