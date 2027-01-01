# ESP32-StreamAccel 0.2.3 — API reference

[Русский](API_RU.md) · [README](../README.md) · [Benchmarks](benchmark_v048.md)

Co-developed by **WARMW00D and ChatGPT (OpenAI)**. Apache-2.0. Existing algorithms are unchanged from 0.2.1; 0.2.3 adds standalone helpers.

## 1. Installation and API selection

Install the library in the Arduino sketchbook libraries directory or via Sketch → Include Library → Add .ZIP Library. Open File → Examples → ESP32-StreamAccel. Examples print to the serial monitor at 115200 baud. Other C++11/ESP-IDF projects can add src to the include path and compile its .cpp files.

```cpp
#include <ESP32StreamAccel.h>
using namespace streamaccel;
// Optional FreeRTOS adapter:
// #include <StreamAccelEsp32.h>
```

| Task | API |
|---|---|
| Lossless block compression | encode_block, decode_block |
| 50/50 RGB565 blend | blend565_half_update |
| Detect changed frame tiles | dirty_map_bytes, scan_dirty_tiles |
| Combine changed tiles | coalesce_dirty_tiles |
| Dual-core blending | blend565_half_parallel, Esp32PairWorker |
| Explicit SRAM staging | blend565_half_staged, scan_dirty_tiles_staged |
| Compare scalar/packed implementations | blend565_half_scalar, blend565_half_packed |
| Fill a native RGB565 buffer | fill565 |
| Incremental CRC32 | crc32_ieee, crc32_prepare |

All APIs are in namespace streamaccel; version is "0.2.3". The portable core does not allocate memory, schedule tasks or drive a display. Supply valid, disjoint, sufficiently sized buffers. Ordinary buffers may be in PSRAM; staging scratch must be internal RAM. Do not concurrently modify buffers during a call.

### New helpers in 0.2.3

```cpp
void fill565(uint16_t* dst, uint16_t color, size_t n);
struct Crc32Table { uint32_t words[4][256]; };
void crc32_prepare(Crc32Table& table);
uint32_t crc32_ieee(const void* data, size_t n, uint32_t previous = 0,
                    const Crc32Table* table = nullptr);
```

- `fill565`: n pixels, naturally aligned uint16_t storage of at least n elements, native byte order, including a 2-byte offset. Writes all pixels, no changed span; n=0 is a no-op (nullptr allowed only for n=0). Local GCC -O2 only; other compilers use normal build flags.
- `crc32_ieee`: n bytes at any alignment (nullptr only for n=0). CRC-32/ISO-HDLC, reflected polynomial 0xedb88320, init/final XOR 0xffffffff, check `123456789` = `0xcbf43926`. Pass the finalized CRC of preceding chunks as previous; start at zero. Empty chunk returns previous. This is not authentication.
- Default table: immutable 4096 bytes of static storage, mapped flash on normal ESP32 builds. For caller-managed SRAM, allocate a naturally aligned `Crc32Table` (4096 bytes), call `crc32_prepare` once, then pass its address; keep it valid, initialized and unmodified throughout calls. The default table still occupies static storage when the SRAM copy is used. Do not allocate a 4 KiB table on a small task stack.
- No changes to the existing packet format; no implicit checksum, cache synchronization, DMA, or LVGL dependency. The caller manages buffers and any I/O. See `CrcAndFill` for hardware checks.

## 2. Block codec (StreamAccelCodec.h)

```cpp
size_t encode_block(const uint8_t* current, const uint8_t* prev, size_t n,
                    uint8_t* packet, size_t capacity,
                    uint8_t* scratch, size_t scratch_capacity,
                    Policy policy = Policy::Fast,
                    const Lz4Backend* lz4 = nullptr);
bool decode_block(const uint8_t* packet, size_t length, const uint8_t* prev,
                  uint8_t* out, size_t n,
                  const Lz4Backend* lz4 = nullptr);
```

| Argument | Meaning |
|---|---|
| current | n source bytes |
| prev | n predictor bytes; nullptr for an independent/key block |
| n | Original/decoded size; 1..max_block_bytes (65535) |
| packet | Encoded output or decoder input |
| capacity | Packet allocation in bytes, at least n+packet_header_bytes (3), even for SAME |
| scratch, scratch_capacity | nullptr, 0 for built-ins; separate n bytes for external LZ4 encoding |
| policy | Raw, Fast or Smallest |
| length | Actual packet length returned by encode |
| out | Decoder output, at least n bytes |
| lz4 | Optional external LZ4 callbacks |

encode returns full packet length or 0 on failure; length never exceeds n+3. decode returns true on successful reconstruction of n bytes or false for invalid input. On false, output may already have changed. The functions cannot verify the actual allocations behind pointers or detect every corrupted packet; integrity and sequencing are the caller's responsibility.

| ID (packet[0]) | Method | Meaning |
|---:|---|---|
| 0 | RAW | Uncompressed bytes |
| 1 | DELTA | Replacement runs relative to prev |
| 2 | LZ4 | External raw-block LZ4 |
| 3 | SAME | Identical to prev; zero payload |
| 4 | RLE8 | Repeated byte runs |
| 5 | RLE16 | Repeated two-byte units; n must be even |

There is no separate XOR method. The wire header is ID, payload length low byte, payload length high byte (LE16). Decoded size is supplied separately. DELTA and SAME require an identical predictor at both endpoints.

- Raw: always RAW.
- Fast: sampled selection of the first successful smaller built-in candidate or RAW; may also try external LZ4.
- Smallest: compares applicable built-in candidates and optional LZ4; keeps an earlier choice on equal size. It is not a global optimum across arbitrary codecs. Supplying n scratch bytes optionally enables buffered candidate encoding rather than count-then-emit.

```cpp
uint8_t prev[512] = {}, current[512] = {}, restored[512];
uint8_t packet[512 + packet_header_bytes];
current[42] = 123;
size_t z = encode_block(current, prev, 512, packet, sizeof(packet),
                        nullptr, 0, Policy::Smallest);
bool ok = z && decode_block(packet, z, prev, restored, 512);
```

Expected: z=6, ID=1, payload length=3; restored[42]=123, all other bytes zero. Raw gives 515 bytes; Fast with identical predictor and source gives 3 bytes. Complete examples: [CodecPolicies](../examples/CodecPolicies/CodecPolicies.ino) and [CodecRoundTrip](../examples/CodecRoundTrip/CodecRoundTrip.ino).

For a real stream, start with an independent block; check framing, sequence, CRC/integrity and decode success before committing a new predictor. Resynchronize with independent blocks after loss. This packet format is not a network protocol, PCL raster format or LCD controller format.

### External LZ4

```cpp
struct Lz4Backend {
    size_t (*encode)(void*, const uint8_t*, size_t, uint8_t*, size_t);
    bool (*decode)(void*, const uint8_t*, size_t, uint8_t*, size_t);
    void* context;
};
```

encode(context, source, source_bytes, destination, max_bytes) returns payload bytes or 0; never writes more than max_bytes. decode(context, source, compressed_bytes, destination, expected_bytes) returns true only after writing exactly expected_bytes. Initialize Lz4Backend with your two callbacks and context, pass its address to encode/decode, and provide n separate scratch bytes for encoding. Both callbacks are required for LZ4 selection. Raw and early SAME do not need scratch; decoding LZ4 requires the decode callback. No LZ4 implementation is bundled.

## 3. RGB565 (StreamAccelGraphics.h)

```cpp
struct ChangedSpan { size_t first, end, count; };
ChangedSpan blend565_half_update(uint16_t* dst, const uint16_t* a,
                                 const uint16_t* b, size_t n);
ChangedSpan blend565_half_scalar(uint16_t* dst, const uint16_t* a,
                                 const uint16_t* b, size_t n);
ChangedSpan blend565_half_packed(uint16_t* dst, const uint16_t* a,
                                 const uint16_t* b, size_t n);
```

All three arrays hold n uint16_t pixels, not bytes; dst must contain initialized previous output. Computes floor((a+b)/2) independently for R5/G6/B5, writing only changed destination pixels. Operates on numeric RGB565 values, not byte-swapped SPI data. No arbitrary alpha.

first is the first changed index, end is exclusive, count is the actual number of changed pixels. Unchanged: first=end=n, count=0. The enclosing interval may include unchanged pixels. n=0 returns {0,0,0}; for n>0 pointers must be valid; there is no separate status return.

```cpp
uint16_t a[] = {0xf800, 0xffff, 0x07e0, 0x001f};
uint16_t b[] = {0x001f, 0xffff, 0x07e0, 0xf800};
uint16_t dst[] = {0, 0xffff, 0x07e0, 0};
ChangedSpan s = blend565_half_update(dst, a, b, 4);
// dst: 780F FFFF 07E0 780F; s={0,4,2}
```

Repeating the call yields {4,4,0}. update and scalar are equivalent. Packed is an experimental SWAR path with identical output but slower on tested boards; use update by default. [RGB565Blend](../examples/RGB565Blend/RGB565Blend.ino).

## 4. Dirty regions (StreamAccelRegions.h)

```cpp
struct TileLayout {
    size_t width, height, stride, pixel_bytes, tile_width, tile_height;
};
struct DirtyStats { size_t tiles, changed_tiles, changed_bytes; };
struct Rect { size_t x, y, width, height; };
size_t dirty_map_bytes(const TileLayout& layout);
bool scan_dirty_tiles(const uint8_t* current, const uint8_t* prev,
                      size_t image_capacity, const TileLayout& layout,
                      uint8_t* map, size_t map_capacity, DirtyStats& stats);
bool coalesce_dirty_tiles(const TileLayout& layout, const uint8_t* map,
                          size_t map_capacity, Rect* rects,
                          size_t rect_capacity, size_t& count);
```

Width, height and tile dimensions are pixels; stride is bytes per row; pixel_bytes is bytes per pixel (2 for RGB565). Nonzero dimensions; stride>=width*pixel_bytes. image_capacity is the available size of EACH image, at least (height-1)*stride+width*pixel_bytes. Row padding is ignored.

Let tx=ceil(width/tile_width), ty=ceil(height/tile_height). dirty_map_bytes returns ceil(tx*ty/8), or 0 on invalid geometry. The map is row-major, LSB first: bit k=y*tx+x is map[k/8] & (1u << (k%8)). scan returns true on success and fills map and stats. stats.tiles counts all tiles, changed_tiles counts dirty tiles, changed_bytes counts the full visible bytes within dirty tiles, not just differing bytes. Edge tiles are clipped.

coalesce returns true and count rectangles; it merges horizontal runs and identical runs vertically, exactly covering dirty tiles without overlap, but not necessarily minimizing rectangle count globally. rect_capacity is in Rect elements; tx*ty is a safe upper bound. An empty map permits nullptr rects and zero capacity, count=0. On false, count=0 and rectangle output is invalid. Do not use the map on scan failure.

```cpp
uint16_t prev[32] = {}, cur[32] = {};
cur[1] = cur[6] = 0xffff;
TileLayout l = {8, 4, 16, 2, 4, 2};
uint8_t map[1];
Rect rects[4];
DirtyStats stats;
size_t count = 0;
bool ok = scan_dirty_tiles(reinterpret_cast<const uint8_t*>(cur),
    reinterpret_cast<const uint8_t*>(prev), sizeof(cur), l,
    map, sizeof(map), stats)
    && coalesce_dirty_tiles(l, map, sizeof(map), rects, 4, count);
```

Expected: map=0x03, tiles=4, changed_tiles=2, changed_bytes=32, count=1, rects[0]={0,0,8,2}. Send each of two rows of 8 pixels at cur+(rect.y+row)*8+rect.x using your display driver. For a general framebuffer use stride, not width. Commit prev only after successful transfer. Start with a full refresh if the previous display contents are unknown. Do not access rects[0] when count=0. [DirtyRectangles](../examples/DirtyRectangles/DirtyRectangles.ino).

## 5. Parallel blend (StreamAccelParallel.h, StreamAccelEsp32.h)

```cpp
using Job = void(*)(void*);
using PairExecutor = void(*)(Job, void*, Job, void*, void*);
ChangedSpan blend565_half_parallel(uint16_t* dst, const uint16_t* a,
    const uint16_t* b, size_t n, PairExecutor executor,
    void* context = nullptr);
```

Same ChangedSpan semantics as update. Splits into two independent partitions. executor(a,x,b,y,context) must execute a(x) and b(y) exactly once and join before returning (otherwise stack-owned job arguments can become invalid). nullptr or n<2 uses the sequential path.

The optional adapter is available with ESP_PLATFORM and an explicit include of StreamAccelEsp32.h. Esp32PairWorker::begin() creates a task on the other core and two semaphores; returns true on success, false on unicore or failed setup. active() reports whether the worker exists. execute is a static PairExecutor; absent/inactive context executes sequentially. end() stops the task and releases semaphores. The destructor calls end(); copying is disabled. Call begin/execute/end from a single owner task, never concurrently. Reuse the worker across calls; small blocks may not benefit.

```cpp
#include <StreamAccelEsp32.h>
// Inside the owner task, with initialized a/b/dst and size n.
Esp32PairWorker worker;
bool dual = worker.begin();
ChangedSpan s = blend565_half_parallel(dst, a, b, n,
    dual ? Esp32PairWorker::execute : nullptr, &worker);
worker.end();
```

[ParallelBlend](../examples/ParallelBlend/ParallelBlend.ino) compares with scalar output: count=4096, pixel=780F, OK; unicore shows Scalar fallback.

## 6. PSRAM staging (StreamAccelMemory.h)

```cpp
bool blend565_half_staged(uint16_t* dst, const uint16_t* a,
    const uint16_t* b, size_t n, uint16_t* scratch,
    size_t scratch_elements, ChangedSpan& result);
bool scan_dirty_tiles_staged(const uint8_t* current, const uint8_t* prev,
    size_t image_capacity, const TileLayout& layout, uint8_t* map,
    size_t map_capacity, DirtyStats& stats, uint8_t* scratch,
    size_t scratch_bytes);
```

Blend scratch is in internal RAM and holds three k-pixel arrays: scratch_elements=3*k **uint16_t elements** (6*k bytes), k>=1. result matches direct blending; each chunk writes back the enclosing changed span, including unchanged pixels inside it. true on success, false for invalid arguments/scratch. n=0 returns true without accessing buffers.

Scan scratch is internal RAM: 2*width*pixel_bytes*min(height,tile_height) + ceil(tx/8) **bytes** (two tight bands plus a temporary band map). Other arguments/results match direct scan. On false, do not use map or stats.

```cpp
uint16_t scratch[3 * 128];
ChangedSpan s;
bool ok = blend565_half_staged(dst, a, b, n, scratch, 3 * 128, s);
// For l={8,4,16,2,4,2}, scan scratch requires 65 bytes.
```

[StagedMemory](../examples/StagedMemory/StagedMemory.ino) explicitly allocates PSRAM via heap_caps_malloc, checks allocation and frees buffers. Expected: changed=1024, pixel=780F; map=0F, dirty=4, bytes=64. Boards without available PSRAM skip the example. Staging is opt-in; it was slower in the 0.2.1 benchmark matrix. Measure on your actual workload.

## 7. Integration notes

- Zero scratch only means no temporary block-sized buffer for built-in encoding; packet, output and any predictor storage are still needed.
- RGB565 memory can be encoded as bytes, provided both endpoints agree on byte order.
- For LVGL integration, use the existing flush callback and keep a draw buffer alive until DMA completion. StreamAccel does not replace LVGL invalidation.
- Use bounded blocks or bands on memory-constrained boards; allocate ahead of time. Benchmark direct paths before adopting parallel or staging paths.
- Benchmark throughput is not LCD FPS or network throughput. The API remains experimental; hardware SIMD is not implemented.
