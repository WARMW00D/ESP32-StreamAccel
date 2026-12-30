# Arduino-ESP32 board package 3.3.12 vs 4.0.0

Hardware comparison, 2026-12-30. All runs use **ESP32-Performance-Lab v0.4.8 and StreamAccel 0.2.1**. The labels 3.3.12 and 4.0.0 refer to the Arduino-ESP32 board support package, not the StreamAccel version. The embedded 0.1.0 reference encoder/blender is a separate baseline. Package versions are assigned from the tester's session context; they are not printed by the v0.4.8 firmware. Exact compiler/SDK builds, optimization flags and all board-menu settings were not logged, so this is a measured build/configuration comparison, not a controlled compiler-only experiment.

[Original measurements and S31 details](benchmark_v048.md).

**[New 3.3.13 retest: C5 and P4, with three-version comparison and chart](benchmark_arduino_core_3.3.13.md)** — 389 additional result rows, all passed.

## Hardware validation / Аппаратная проверка

| MCU | MHz | Cores | PSRAM (MiB) | 3.3.12 rows OK | 4.0.0 rows OK |
|---|---:|---:|---:|---:|---:|
| ESP32-D0WDQ6 | 240 | 2 | 4 | 271/271 | 271/271 |
| ESP32-S3 R2 | 240 | 2 | 2 | 271/271 | 271/271 |
| ESP32-S3 N16R8 | 240 | 2 | 8 | 271/271 | 271/271 |
| ESP32-C5 | 240 | 1 | 0 | 118/118 | 118/118 |
| ESP32-C6 | 160 | 1 | 0 | 118/118 | 118/118 |
| ESP32-P4 ECO7 | 400 | 2 | 32 | 271/271 | 271/271 |
| ESP32-S31 | 320 | 2 | 16 | — | 271/271 |
| **Total** | | | | **1320/1320** | **1591/1591** |

**2911/2911 result rows across 13 full runs; zero reported failures or skips.** Each run reports 2596 selftest checks (33,748 in aggregate, not distinct cases). The S31 run, already included in the original comparison, is counted only once. The additional P4 internal-only run is excluded. The S31 board is tester-identified; the sketch reports UNKNOWN.

## FAST encoding / Сжатие FAST

16 KiB blocks, internal RAM, input MiB/s. Each cell: **3.3.12 → 4.0.0**. S31 has only the 4.0.0 baseline.

![FAST encoding throughput change by CPU and method](charts/fast_core_change.svg)

![FAST Delta and Mixed throughput by Arduino-ESP32 package](charts/fast_delta_mixed.svg)

| MCU | Same | Delta | RLE8 | RLE16 | Random | Mixed |
|---|---:|---:|---:|---:|---:|---:|
| ESP32 | 113.225 → 113.020 | 13.066 → 13.064 | 25.832 → 25.832 | 32.358 → 32.367 | 192.901 → 193.199 | 11.468 → 10.751 |
| S3 R2 | 82.672 → 76.781 | 15.104 → 14.035 | 29.691 → 27.563 | 38.438 → 35.704 | 214.408 → 198.098 | 13.261 → 12.807 |
| S3 R8 | 82.672 → 82.672 | 15.104 → 15.095 | 29.691 → 29.684 | 38.450 → 38.438 | 214.408 → 213.311 | 13.263 → 13.780 |
| C5 | 126.135 → 118.036 | 40.258 → 45.045 | 31.250 → 29.544 | 43.118 → 40.970 | 170.300 → 163.399 | 18.222 → 18.190 |
| C6 | 72.674 → 65.206 | 27.821 → 25.197 | 16.297 → 16.673 | 24.262 → 20.583 | 138.735 → 129.668 | 8.934 → 9.063 |
| P4 | 216.638 → 216.638 | 72.464 → 81.222 | 52.258 → 52.258 | 72.464 → 72.674 | 303.398 → 302.663 | 32.350 → 32.308 |
| S31 | — → 99.522 | — → 32.843 | — → 23.751 | — → 29.734 | — → 83.949 | — → 16.183 |

All paired encoder measurements report identical packet sizes and packet comparisons (packet_vs_old=0) against StreamAccel 0.1.0; built-in 0.2.1 encoding requires zero additional scratch. On 4.0.0, 16 KiB FAST Delta is slower than the embedded 0.1.0 reference on C5 (53.972 → 45.045 MiB/s), P4 (96.376 → 81.222) and S31 (42.130 → 32.843). These regressions are **library-path comparisons within one build**, not board-package regressions. C6 and S3 remain substantially faster than the reference for FAST Delta.

## RGB565, internal RAM / Внутренняя RAM

8,192 pixels, exact half-blend, MPix/s. **3.3.12 → 4.0.0.**

![Scalar and dual-core RGB565 throughput comparison](charts/rgb565_scalar_dual.svg)

| MCU | Default same | Default dense | Dual same | Dual dense |
|---|---:|---:|---:|---:|
| ESP32 | 7.965 → 7.708 | 6.638 → 6.638 | 15.157 → 14.641 | 12.748 → 12.669 |
| S3 R2 | 9.180 → 8.529 | 8.525 → 7.916 | 12.895 → 12.438 | 12.877 → 12.363 |
| S3 R8 | 9.180 → 9.180 | 8.525 → 8.524 | 12.921 → 12.872 | 12.879 → 12.870 |
| C5 | 11.364 → 10.715 | 9.547 → 9.014 | n/a | n/a |
| C6 | 6.351 → 5.825 | 5.123 → 4.698 | n/a | n/a |
| P4 | 19.859 → 22.057 | 15.897 → 17.271 | 37.918 → 41.809 | 30.555 → 33.126 |
| S31 | — → 12.103 | — → 9.372 | — → 23.617 | — → 18.379 |

### Experimental packed SWAR

Internal RAM, 8,192 pixels, MPix/s, **3.3.12 → 4.0.0**.

![Experimental packed RGB565 throughput for same and dense data](charts/rgb565_packed.svg)

| MCU | Same | Sparse | Dense |
|---|---:|---:|---:|
| ESP32 | 3.142 → 3.160 | 3.039 → 3.056 | 1.769 → 1.775 |
| S3 R2 | 3.184 → 2.877 | 3.096 → 2.798 | 1.990 → 1.809 |
| S3 R8 | 3.184 → 3.101 | 3.096 → 3.017 | 1.990 → 1.950 |
| C5 | 4.775 → 24.995 | 4.682 → 22.942 | 3.177 → 9.192 |
| C6 | 2.971 → 2.647 | 2.918 → 2.604 | 2.037 → 1.831 |
| P4 | 7.967 → 46.504 | 7.833 → 42.625 | 5.319 → 16.893 |
| S31 | — → 25.243 | — → 22.709 | — → 7.168 |

P4 same packed throughput improves 5.84x and C5 5.23x versus the earlier package. Packed is still not universally optimal: on 4.0.0 P4 and S31 prefer dual for dense blocks; C5 packed dense is only slightly faster than default. On S31 sparse, dual (23.319 MPix/s) slightly exceeds packed. Packed remains experimental and opt-in. Combined packed+dual and automatic selection are future work, not implemented or measured.

## RGB565, PSRAM / Внешняя RAM

8,192 pixels, MPix/s, **3.3.12 → 4.0.0**.

![RGB565 scalar and dual-core PSRAM throughput comparison](charts/rgb565_psram.svg)

| MCU | Default same | Default dense | Dual same | Dual dense |
|---|---:|---:|---:|---:|
| ESP32 | 2.989 → 2.938 | 2.373 → 2.362 | 3.542 → 3.493 | 2.780 → 2.774 |
| S3 R2 | 4.120 → 3.870 | 3.199 → 3.011 | 4.700 → 4.678 | 3.804 → 3.855 |
| S3 R8 | 5.783 → 5.782 | 5.128 → 5.128 | 8.057 → 8.026 | 7.245 → 7.252 |
| P4 | 19.865 → 22.064 | 15.902 → 17.275 | 37.822 → 41.749 | 30.492 → 33.016 |
| S31 | — → 11.912 | — → 9.270 | — → 23.276 | — → 18.149 |

Staging remains slower than direct processing in the measured workloads. These repeated-block tests are not physical memory-bandwidth measurements. Dirty-tile dense rates are logical rates due to early exit, not actual bytes read. No display-transfer or end-to-end FPS tests were performed.

## Firmware size / Размер прошивки

Bytes reported by the sketch, not library-only size.

| MCU | 3.3.12 | 4.0.0 |
|---|---:|---:|
| ESP32 | 300880 | 320832 |
| S3 R2 | 319136 | 321184 |
| S3 R8 | 297792 | 304016 |
| C5 | 331504 | 329408 |
| C6 | 294112 | 305008 |
| P4 | 347808 | 374016 |
| S31 | — | 347072 |

## Practical conclusions / Практические выводы

- **P4:** 4.0.0 gives substantial packed gains and roughly 9–11% default/dual blend gains in these tests. FAST Delta is faster than on 3.3.12 but slower than the embedded 0.1.0 reference.
- **C5:** packed gains are substantial for same/sparse workloads; FAST Delta improves, while several other FAST methods and default blend slow down.
- **C6:** most operations regress, with default blend about 8% slower. Keep scalar as baseline.
- **S3 R2:** most FAST and scalar blend cases lose about 7%; dual loses less. **S3 R8:** nearly unchanged. Different memory/board settings and compiler options may contribute; exact cause not established.
- **Classic ESP32:** mostly unchanged; Mixed FAST drops about 6%.
- **S31:** first baseline only; no cross-version conclusion.
- On migration, P4 and S3 N16R8 showed startup/serial issues. On N16R8 full flash erase restored normal output. Core-dump checksum warnings were observed on multiple boards, including Classic, whose full benchmark still completed. Cause is not established by the logs. Before erasing flash, back up any required NVS/settings/files. Verify the USB CDC/UART port and board-menu configuration first.

Все семь конфигураций на пакете плат 4.0.0 прошли тесты. Для существующих проектов на S3/C6 переход только ради скорости не оправдан этими замерами; P4/C5 заслуживают отдельной проверки Packed на реальной нагрузке. Прежние результаты 3.3.12 сохранены. Версия самой библиотеки StreamAccel не изменена: 0.2.1.
