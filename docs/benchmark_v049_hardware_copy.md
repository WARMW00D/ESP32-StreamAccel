# Hardware copy research — Performance Lab v0.4.9

Measured on the user's boards: ESP32-P4 at 400 MHz (rev 302, 32 MiB PSRAM), ESP32-S31 at 320 MHz (reported rev 0, 16 MiB PSRAM), ESP32-C5 at 240 MHz (no PSRAM). Arduino 4.0.0, ESP-IDF v6.1.1-dirty, GCC 15.2.0. Source: serial outputs of K, L revision 2 and P (C5 L earlier revision, visible rows only). All rates below are MiB/s of logical copied bytes, not bus traffic. These are **Performance Lab measurements, not StreamAccel 0.2.2 library performance**. No library backend or dispatch policy has been changed.

## CPU vector copy and hardware loop (K)

Single core (core 1), 1 MiB logical work repeated over a 16 KiB SRAM working buffer or 256 KiB PSRAM buffer. Best matched chunk/variant in each region; same variant for branch vs hardware loop.

| Target / memory | Variant / chunk | Branch | HW loop | HW loop / branch |
|---|---|---:|---:|---:|
| P4 SRAM | Q4 / 16 KiB | 2212.389 | 2702.703 | 1.222x |
| S31 SRAM | Q4 / 16 KiB | 643.915 | 693.963 | 1.078x |
| P4 PSRAM | Q8 / 4 KiB | 64.168 | 64.454 | 1.004x |
| S31 PSRAM | Q4 / 4 KiB | 60.161 | 60.096 | 0.999x |
| C5 | K unsupported | — | — | — |

P4/S31: K each completed 20 rows, 0 failures. C5: 1 skip. SIMD is CPU execution, not DMA. High cached SRAM rates are not promises of sustained cold memory bandwidth; PSRAM working set and memory placement matter. Core 0 SIMD was not tested by K. Q4/Q8 refer to the tested register variants, not DMA queue depth.

## DMA tuning (L)

Best observed copy-only settings per transfer size and direction. 1 MiB total work, median of five samples; queue depth and burst from the log. Cache sync outside timed interval; submission/completion overhead included. 64 KiB queued SRAM cases were not available in the tested matrix; compare only rows actually measured.

| Target | Direction | 16 KiB rate / backend burst queue | 64 KiB rate / backend burst queue |
|---|---|---|---|
| P4 | SRAM → SRAM | 166.223 / AHB 64 Q8 | 157.978 / AXI 32 Q1 |
| P4 | PSRAM → PSRAM | 159.949 / AXI 128 Q8 | 178.444 / AXI 128 Q8 |
| P4 | PSRAM → SRAM | 162.496 / AXI 64 Q8 | 156.177 / AXI 64 Q1 |
| P4 | SRAM → PSRAM | 163.132 / AXI 16 Q8 | 156.814 / AXI 32 Q1 |
| S31 | SRAM → SRAM | 202.347 / AXI 64 Q8 | 333.778 / AXI 64 Q1 |
| S31 | PSRAM → PSRAM | 127.226 / AXI 128 Q8 | 146.886 / AXI 128 Q8 |
| S31 | PSRAM → SRAM | 180.571 / AXI 128 Q8 | 175.316 / AXI 128 Q1 |
| S31 | SRAM → PSRAM | 156.348 / AXI 128 Q8 | 237.812 / AXI 128 Q1 |
| C5 | SRAM → SRAM | 36.527 / AHB 16 Q4 | 36.614 / AHB 16 Q1 |

P4/S31 L revision 2: 322 rows each, 0 failures, 3 intentional skips. An earlier S31 run asserted at AHB burst 128; revised test excludes this before driver installation. Tested AHB settings for P4/S31: 16/32/64; AXI: 16/32/64/128. C5 table contains only the visible supported results (16/32, no PSRAM). Do not assume a generic burst limit or that the largest burst is always fastest. At 4 KiB overhead dominates (P4 SRAM around 73 MiB/s, S31 around 55 MiB/s, C5 around 34 MiB/s).

### Overlap: copy plus independent work

Identical 1 MiB logical DMA copy, 16 KiB transfers, Q4; 4096 xorshift steps or 2048 RGB pixels per batch. Total elapsed microseconds (lower is better). These are independent workloads, not a measured chained copy-and-process pipeline.

| Target / configuration | Copy alone | ALU serial | ALU overlap | RGB serial | RGB overlap |
|---|---:|---:|---:|---:|---:|
| P4 PSRAM→PSRAM AXI128 | 6715 | 8856 | 6639 | 6852 | 6728 |
| S31 SRAM→SRAM AXI64 | 5230 | 8397 | 7974 | 5528 | 5293 |
| S31 PSRAM→PSRAM AXI128 | 8481 | 11641 | 9385 | 8779 | 8480 |
| C5 SRAM→SRAM AHB16 | 27377 | 31152 | 27378 | 28470 | 27373 |

Small negative differences relative to copy-only are measurement variation, not negative compute cost. S31 shows substantial but not always complete overlap. C5 RGB uses SWAR, P4/S31 SIMD.

## Memory verification and warm-cache copy (P)

Allocated/active/flush pointers matched, guard bytes intact, framebuffer golden CRC matched in both memory types. P used repeated memcpy, not DMA; 1 MiB logical work, cache enabled.

| Target | SRAM 20 KiB | PSRAM 20 KiB | SRAM 128 KiB | PSRAM 128 KiB |
|---|---:|---:|---:|---:|
| P4 | 592.560 | 592.560 | 399.202 | 58.082 |
| S31 | 171.800 | 171.592 | 172.058 | 43.605 |
| C5 | 334.596 | — | skipped | — |

Small PSRAM repeated buffers can behave like SRAM because the active data is cached. This is not evidence that PSRAM was substituted by SRAM or vice versa. The larger working set shows the difference; actual placement was verified.

## Pending library decisions

- Retain current portable API/implementation until testing is finished. No automatic DMA/SIMD dispatch thresholds inferred from these results alone.
- Consider P4/S31 SIMD copy for aligned SRAM blocks, with safe scalar head/tail and explicit core compatibility checks. For PSRAM, evaluate cache-aware staging and AXI DMA with overlap, not just SIMD.
- C5 CPU memcpy for pure copy; test DMA only where independent processing can overlap or CPU availability is valuable.
- For any production DMA backend include cache writeback/invalidation, descriptor and queue allocation, failure fallback, alignment, concurrency, submission/wait costs and lifetime in end-to-end testing. Measure C6, S3 and ESP32 separately before generalizing.
- S (CPU microarchitecture diagnostics) is a separate follow-up; no LVGL changes or unverified S results are included here.
