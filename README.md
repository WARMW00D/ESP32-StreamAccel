# ESP32-StreamAccel

[Русская документация](README_RU.md) · [Apache-2.0](LICENSE) · **v0.2.1 (experimental)**

A lightweight C++11 library for bounded-memory lossless block compression, RGB565 compositing and dirty-region planning on ESP32 microcontrollers. Intended for displays, HUDs, custom data transports and streaming raster pipelines.

A collaborative development project by **WARMW00D and ChatGPT (OpenAI)**, originating in ESP32-Performance-Lab.

## Why use it?

- Adaptive lossless packets: RAW, DELTA, SAME, RLE8, RLE16, optional caller-supplied LZ4.
- No heap allocation in the portable core; built-in encoding requires no temporary block-sized scratch buffer.
- RGB565 exact 50% blend, tracking changed pixels and the enclosing span in the same pass.
- Exact dirty-tile bitmaps and rectangle coalescing for partial display updates.
- Optional caller-managed SRAM staging and reusable two-core FreeRTOS worker.
- No LVGL dependency; the core does not require the Arduino runtime.

StreamAccel is not a display driver, transport protocol, hardware SIMD library or general-purpose LZ4 implementation. It does not replace LVGL's invalidation logic.

## Installation

In Arduino IDE, place the repository directory (containing library.properties and src/) in your sketchbook's libraries folder, or install a ZIP containing that directory. Restart the IDE if necessary. Include `<ESP32StreamAccel.h>`.

For other C++11 projects, add src/ to the include path and compile its .cpp files. On ESP32, the optional FreeRTOS adapter is available through `<StreamAccelEsp32.h>` when ESP_PLATFORM is defined.

## Quick start: lossless packets

```cpp
#include <ESP32StreamAccel.h>
#include <cstring>
using namespace streamaccel;

uint8_t previous[512] = {};
uint8_t current[512] = {};
uint8_t packet[sizeof(current) + packet_header_bytes];
uint8_t decoded[sizeof(current)];

bool demo() {
    current[42] = 123;
    size_t bytes = encode_block(current, previous, sizeof(current),
                                packet, sizeof(packet), nullptr, 0,
                                Policy::Fast);
    return bytes != 0 &&
           decode_block(packet, bytes, previous, decoded, sizeof(decoded)) &&
           std::memcmp(current, decoded, sizeof(current)) == 0;
}
```

For an independent/key block, pass nullptr as previous. For a dependent block, both endpoints must retain the identical previous block. Only advance the predictor after successful integrity and sequence verification. The example verifies a local round trip; real transport needs external length, sequence, CRC/error handling and key-block resynchronization.

### Packet format and policies

Three-byte header: method ID (uint8), payload length (little-endian uint16), then payload. The original size is supplied to the decoder by the caller. Valid block sizes: 1–65,535 bytes. Encoder packet capacity must be at least n+3 even if the data compresses well.

| ID | Method | Purpose |
|---:|---|---|
| 0 | RAW | Uncompressed fallback |
| 1 | DELTA | Changes relative to the previous block |
| 2 | LZ4 | Optional external raw-block callbacks |
| 3 | SAME | Identical previous block; 3-byte packet |
| 4 | RLE8 | Runs of bytes |
| 5 | RLE16 | Runs of two-byte units |

- Raw: always emits RAW.
- Fast: sampled candidate selection, prioritizing speed; falls back to RAW.
- Smallest: tests applicable built-in candidates and selects a strictly smaller payload where possible; optional LZ4 is also considered. Not an exhaustive search over arbitrary compressors.
- With no LZ4 backend, scratch=nullptr and scratch_capacity=0 are supported. Optional LZ4 encoding requires n bytes of scratch and both callback functions. No LZ4 implementation ships with this library.
- All buffers must be disjoint; decode failure may leave output modified. Packets have no built-in checksum or authentication.

### RGB565 blending and dirty regions

```cpp
uint16_t foreground[64] = {}, background[64] = {}, output[64] = {};
auto changed = streamaccel::blend565_half_update(
    output, foreground, background, 64);
// changed.first, changed.end (exclusive), changed.count
```

The operation computes the floor of the average of each RGB565 channel. Only changed destination pixels are written. It is not arbitrary-alpha blending.

For framebuffer differences, configure TileLayout (width, height, stride in bytes, bytes per pixel, tile width and height), allocate dirty_map_bytes(layout) bytes and call scan_dirty_tiles. Then call coalesce_dirty_tiles with a caller-provided Rect array (one rectangle per tile is a safe upper bound). Rectangles cover exactly the union of dirty tiles, including clipped edge tiles; unchanged padding bytes are ignored. The application sends these rectangles via its own display driver.

Other APIs:

| API | Use |
|---|---|
| blend565_half_parallel | Two independent partitions; synchronous executor or sequential fallback |
| Esp32PairWorker | Explicit FreeRTOS worker; begin/end and execute from one owner task |
| blend565_half_staged | Caller-supplied disjoint scratch (3 uint16 elements per staged pixel) |
| scan_dirty_tiles_staged | Caller-supplied scratch for two tight copies of a tile-height band plus map storage |
| blend565_half_packed | Experimental portable SWAR; deliberately not the default |

Use separate non-overlapping buffers, respect their capacity and check all returned status values. No implicit allocation or thread scheduling in the core. The optional worker explicitly creates a task and two semaphores; use it only if begin succeeds, and stop with end.

## Tested hardware and benchmarks

Version 0.2.1 was exercised with ESP32-Performance-Lab v0.4.8 using two Arduino-ESP32 board support packages: **3.3.12: 1,320/1,320 rows across six configurations; 4.0.0: 1,591/1,591 across seven configurations**. Combined: **2,911/2,911 result rows passed, zero failures/skips**. Each run reported 2,596 selftest checks. The extra P4 run without detected PSRAM is excluded. Board-package versions are tester-reported context; the sketch does not print them.

**[Arduino-ESP32 3.3.12 vs 4.0.0 comparison](docs/benchmark_arduino_core_3.3.12_vs_4.0.0.md)** — version-specific codec, RGB565, PSRAM and firmware-size results. The historical tables below retain the 3.3.12 baseline, except S31, measured only on 4.0.0.

FAST encoding, internal RAM, 16 KiB blocks, input MiB/s:

| MCU | MHz | PSRAM | Delta | Mixed | Random |
|---|---:|---:|---:|---:|---:|
| ESP32-D0WDQ6 | 240 | 4 MiB | 13.066 | 11.468 | 192.901 |
| ESP32-S3 | 240 | 2 MiB | 15.104 | 13.261 | 214.408 |
| ESP32-S3 | 240 | 8 MiB | 15.104 | 13.263 | 214.408 |
| ESP32-C5 | 240 | none | 40.258 | 18.222 | 170.300 |
| ESP32-C6 | 160 | none | 27.821 | 8.934 | 138.735 |
| ESP32-P4 | 400 | 32 MiB | 72.464 | 32.350 | 303.398 |
| ESP32-S31 | 320 | 16 MiB | 32.843 | 16.183 | 83.949 |

RGB565 dense blend, 8,192 pixels, internal RAM, MPix/s:

| MCU | Scalar | Two cores |
|---|---:|---:|
| ESP32 | 6.638 | 12.748 |
| ESP32-S3 (8 MiB) | 8.525 | 12.879 |
| ESP32-C5 | 9.547 | — |
| ESP32-C6 | 5.123 | — |
| ESP32-P4 | 15.897 | 30.555 |
| ESP32-S31 | 9.372 | 18.379 |

**ESP32-S31:** all 271 result rows passed. At 8,192 pixels, packed SWAR reaches 25.243 MPix/s (same) and 22.709 MPix/s (sparse), versus 7.168 MPix/s (dense). The dual worker reaches 18.379 MPix/s (dense). The old sketch reports the chip as `UNKNOWN`; the board was identified by the tester as S31. Packed remains opt-in.

FAST mixed encoding improved approximately 3.0–4.0x in internal RAM vs 0.1.0, with identical packet sizes and decoded CRC for the tested datasets. Built-in scratch requirement dropped from n to zero bytes; packet and other application buffers remain necessary.

See [benchmark comparison](docs/benchmark_v048.md) for additional results and limitations. These are synthetic repeated-block microbenchmarks, not end-to-end display FPS or cold memory bandwidth. Dirty-tile dense rates are logical early-exit throughput, not actual bytes read.

## Limitations and roadmap

- Experimental API; measure performance in your own firmware and keep a fallback.
- Packed SWAR was slower than scalar on all six 3.3.12 configurations. On 4.0.0, same-block packed throughput improves 5.84x on P4 and 5.23x on C5 relative to 3.3.12; S31 is also promising. Dual can be faster for dense changes. Current staging remains slower. Keep both paths opt-in and measure the actual workload.
- On 4.0.0, FAST delta on C5, P4 and S31 is slower than the embedded StreamAccel 0.1.0 reference; investigate separately. Minor dense blend regression on C6; selected FAST PSRAM cases on S3 and Smallest RLE cases need more investigation.
- Target-specific SIMD, parallel independent-block encoding, adaptive scheduling, cold/full-frame PSRAM and real LCD pipeline tests are future work, not implemented features.
- Other ESP32 variants and toolchains outside the listed board packages have not been hardware-validated in the 0.2.1 matrix.

## Source layout

| Module | Responsibility |
|---|---|
| ESP32StreamAccel.h | Umbrella include and version |
| StreamAccelCodec | Encoding, decoding and optional LZ4 callbacks |
| StreamAccelRegions | Dirty tiles and exact rectangle coalescing |
| StreamAccelGraphics | RGB565 blend, scalar and experimental packed path |
| StreamAccelMemory | Explicit staging |
| StreamAccelParallel | Independent partitions and executor contract |
| StreamAccelEsp32 | Optional FreeRTOS pair-worker |

## Co-development and contributions

- **[WARMW00D](https://github.com/WARMW00D)** — co-developer: project direction, hardware validation, requirements and integration.
- **ChatGPT (OpenAI)** — AI co-development: algorithm design, C++ implementation, optimization, test development, benchmark analysis and documentation.

The source is licensed under Apache License 2.0. See [LICENSE](LICENSE).

