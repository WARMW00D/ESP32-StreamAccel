# StreamAccel 0.2.1 / Performance-Lab v0.4.8 - completed board comparison

2026-12-22: original six configurations, Arduino-ESP32 board package **3.3.12**. 2026-12-30: ESP32-S31 added using **4.0.0**. P4 32 MiB PSRAM detected in final run. This page preserves the original measurements; it is not the complete 4.0.0 comparison.

**[Arduino-ESP32 3.3.12 vs 4.0.0: full comparison](benchmark_arduino_core_3.3.12_vs_4.0.0.md)** — retests of all six original boards, plus the same S31 baseline; **2911/2911 rows** across both packages, no failures or skips. StreamAccel 0.2.1 and Performance-Lab v0.4.8 were used throughout.

| Chip | CPU MHz | Cores | PSRAM detected MiB | Rows OK | Planned rows |
|---|---:|---:|---:|---:|---:|
|ESP32-D0WDQ6|240|2|4|271|271|
|ESP32-S3 (2 MB)|240|2|2|271|271|
|ESP32-S3 (8 MB)|240|2|8|271|271|
|ESP32-C5|240|1|0|118|118|
|ESP32-C6|160|1|0|118|118|
|ESP32-P4|400|2|32|271|271|
|ESP32-S31|320|2|16|271|271|
|Total||||1591|1591|

Zero reported failures and skips. All seven selftest rows report 2596 checks OK. 100% of planned matrix covered. Earlier P4 127-row internal-only run excluded from the total. Seven selftest runs cover 18172 reported checks in aggregate, not distinct test cases.

## FAST encoding (16 KiB, internal memory, MiB/s)

| Chip | Same | Delta | RLE8 | RLE16 | Random | Mixed |
|---|---:|---:|---:|---:|---:|---:|
|ESP32|113.225|13.066|25.832|32.358|192.901|11.468|
|S3 2 MB|82.672|15.104|29.691|38.438|214.408|13.261|
|S3 8 MB|82.672|15.104|29.691|38.450|214.408|13.263|
|C5|126.135|40.258|31.250|43.118|170.300|18.222|
|C6|72.674|27.821|16.297|24.262|138.735|8.934|
|P4|216.638|72.464|52.258|72.464|303.398|32.350|
|S31|99.522|32.843|23.751|29.734|83.949|16.183|

## RGB565 blend (8192 pixels, internal memory, MPix/s)

| Chip | Default same | Default dense | Dual same | Dual dense |
|---|---:|---:|---:|---:|
|ESP32|7.965|6.638|15.157|12.748|
|S3 2 MB|9.180|8.525|12.895|12.877|
|S3 8 MB|9.180|8.525|12.921|12.879|
|C5|11.364|9.547|n/a|n/a|
|C6|6.351|5.123|n/a|n/a|
|P4|19.859|15.897|37.918|30.555|
|S31|12.103|9.372|23.617|18.379|

## PSRAM RGB565 (8192 pixels, MPix/s)

| Chip | Default same | Default dense | Dual same | Dual dense |
|---|---:|---:|---:|---:|
|ESP32 4 MB|2.989|2.373|3.542|2.780|
|S3 2 MB|4.120|3.199|4.700|3.804|
|S3 8 MB|5.783|5.128|8.057|7.245|
|P4 32 MB|19.865|15.902|37.822|30.492|
|S31 16 MB|11.912|9.270|23.276|18.149|

P4 SRAM and PSRAM results almost coincide in current workloads; not proof of equal physical bandwidth (repeated working sets, no cold-cache or full framebuffer benchmark). On P4, direct tiles 640x32 PSRAM same 79.544 vs staged 47.959 logical MPix/s. Current staging slower on all five PSRAM configurations in every measured blend/tile scenario.

## ESP32-S31 extended results (320 MHz, two cores, 16 MiB PSRAM)

The supplied v0.4.8 log identifies the chip as `UNKNOWN`; S31 is the tester-reported board model. Arduino core/SDK version was not included in the log; board package 4.0.0 is assigned from the tester-reported session context. All 271 rows passed, including 2,596 reported selftest checks. Packet comparisons against 0.1.0 report zero differences, and built-in encoder scratch remains zero.

### Encoding at 16 KiB (MiB/s, internal RAM)

| Dataset | Fast 0.1.0 | Fast 0.2.1 | Smallest 0.1.0 | Smallest 0.2.1 |
|---|---:|---:|---:|---:|
| Same | 97.809 | 99.522 | 100.000 | 93.914 |
| Delta | 42.130 | 32.843 | 7.235 | 6.951 |
| RLE8 | 20.279 | 23.751 | 11.430 | 8.878 |
| RLE16 | 26.167 | 29.734 | 8.897 | 7.993 |
| Random | 83.836 | 83.949 | 4.306 | 5.371 |
| Mixed | 5.338 | 16.183 | 5.363 | 4.857 |

Fast delta loses about 22% throughput relative to 0.1.0 despite eliminating scratch. Mixed improves 3.03x. Do not generalize the earlier speedups to every target.

### RGB565 at 8192 pixels (MPix/s)

| Memory | Dataset | Default | Packed | Dual | Staged |
|---|---|---:|---:|---:|---:|
| Internal | Same | 12.103 | 25.243 | 23.617 | n/a |
| Internal | Sparse | 11.970 | 22.709 | 23.319 | n/a |
| Internal | Dense | 9.372 | 7.168 | 18.379 | n/a |
| PSRAM | Same | 11.912 | 24.428 | 23.276 | 8.464 |
| PSRAM | Sparse | 11.770 | 22.047 | 22.965 | 7.662 |
| PSRAM | Dense | 9.270 | 7.104 | 18.149 | 6.503 |

Packed is especially promising for unchanged/sparse destination data; dual is best for dense blocks. On internal-memory 8192-pixel sparse blocks dual slightly exceeds packed, so automatic selection would need a workload-size and density policy; no such dispatch is implemented. Repeated working sets and cache effects limit interpretation. For example, 640x32 unchanged tiles scan at 36.460 logical MPix/s in SRAM versus 23.217 direct and 15.378 staged in PSRAM.

## Arduino-ESP32 version comparison charts

The charts below compare the two board-package versions; the historical tables above retain their original scope. See the [complete comparison with all five charts](benchmark_arduino_core_3.3.12_vs_4.0.0.md).

![FAST throughput change by board package](charts/fast_core_change.svg)

![Experimental packed RGB565 throughput](charts/rgb565_packed.svg)

## Next work

- Freeze v048 as the completed reference; develop future changes in a new revision.
- Current scalar default is the safe baseline. Packed was slower on the original six 3.3.12 configurations, but 4.0.0 substantially improves packed throughput on C5 and P4, with promising S31 results as well. Investigate target-specific dispatch, sampling overhead and actual SIMD separately.
- Dual worker gives strong scaling in sufficiently large internal-memory blocks. Select thresholds and opt-in behavior with measured overhead; do not assume speedup for small workloads or PSRAM.
- Existing staging loses to direct processing on all measured ESP32/S3/P4/S31 configurations. Test cache-friendly consecutive chunks and mixed memory placement rather than enabling current staging by default.
- Investigate S31 FAST delta regression, small C6 dense blend regression and S3 16 KiB PSRAM FAST same/random regressions using repeated alternating timings and controlled alignment. Smallest RLE speed/memory tradeoff remains.
- Add end-to-end framebuffer/LCD update measurements before quoting FPS or transfer speed benefits. Dense dirty-tile logical rate is not memory bandwidth.

