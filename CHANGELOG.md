# Changelog

## 0.2.3 (experimental)

- Added optional `crc32_ieee` (IEEE/ISO-HDLC, incremental slicing-by-4) and `crc32_prepare` for a caller-owned 4 KiB table. No implicit allocation or initialization; the built-in constant table does not require writable RAM.
- Added `fill565` with alias-safe packed 32-bit writes, aligned head/tail and local GCC -O2. No change to global compiler flags, existing blending or LVGL.
- Added `CrcAndFill` example with short correctness and timing checks and portable regression coverage. Revision 2 passed on classic ESP32 at 240 MHz (CRC 32.48–32.55 MiB/s, fill 237.34–237.67 Mpixel/s) and ESP32-P4 at 400 MHz (CRC 66.09–66.11 MiB/s, fill 198.75–198.82 Mpixel/s). Other targets pending.
- Existing API, packet format, codec, dirty regions, memory staging and worker are unchanged. SIMD/hardware-loop/DMA dispatch is deferred.
- ESP32-C6 partial device log (revision 2): CRC offset 2 20.86–21.62 MiB/s, fill 79.30–79.32 Mpixel/s; all four supplied rows OK. Offset 0 CRC and startup line not supplied.
- ESP32-C5 partial device log (revision 2): CRC offset 2 33.71–33.72 MiB/s, fill 118.97–119.18 Mpixel/s; all four supplied rows OK. Offset 0 CRC and startup line not supplied.
- ESP32-S3 N16R8 at 240 MHz (revision 2): CRC 43.356–43.369 MiB/s, fill 237.557–237.665 Mpixel/s; all six rows and startup check OK.
- ESP32-S3 SuperMini N4R2 partial device log (revision 2): CRC offset 2 43.354–43.356 MiB/s, fill 237.234–237.665 Mpixel/s; all four supplied rows OK. Offset 0 CRC and startup line not supplied.
- ESP32-S31 partial device log (revision 2): CRC offset 2 36.777 MiB/s, fill 105.874–105.895 Mpixel/s; all four supplied rows OK. Offset 0 CRC and startup line not supplied.
- Revision 2 hardware total: 34 received timing rows across seven configurations, zero failures. Three complete logs and four partial logs; no claim of unreported checks passing. Host regressions also passed.

## 0.2.2

- Added English and Russian API references covering every public function, buffer requirements, status values, and expected example results.
- Added Arduino IDE examples: CodecPolicies, RGB565Blend, DirtyRectangles, ParallelBlend, and StagedMemory.
- Linked the API references and examples from both README files.
- Updated library metadata and version constant. No changes to algorithms or packet format; the 0.2.1 hardware benchmark results remain the baseline.

## 0.2.1

- First public release: bounded-memory adaptive lossless block codec, RGB565 compositing, dirty tiles and rectangle merging, optional staging and FreeRTOS pair-worker.
- Hardware benchmark matrix: 1,320 passing result rows, no failures or skips.
