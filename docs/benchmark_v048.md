# StreamAccel 0.2.1 / Performance-Lab v0.4.8 - completed board comparison

2026-12-22. All six tested configurations pass the planned full matrix. P4 32 MiB PSRAM detected in final run.

| Chip | CPU MHz | Cores | PSRAM detected MiB | Rows OK | Planned rows |
|---|---:|---:|---:|---:|---:|
|ESP32-D0WDQ6|240|2|4|271|271|
|ESP32-S3 (2 MB)|240|2|2|271|271|
|ESP32-S3 (8 MB)|240|2|8|271|271|
|ESP32-C5|240|1|0|118|118|
|ESP32-C6|160|1|0|118|118|
|ESP32-P4|400|2|32|271|271|
|Total||||1320|1320|

Zero reported failures and skips. All six selftest rows report 2596 checks OK. 100% of planned matrix covered. Earlier P4 127-row internal-only run excluded from the total. Six selftest runs cover 15576 reported checks in aggregate, not distinct test cases.

## FAST encoding (16 KiB, internal memory, MiB/s)

| Chip | Same | Delta | RLE8 | RLE16 | Random | Mixed |
|---|---:|---:|---:|---:|---:|---:|
|ESP32|113.225|13.066|25.832|32.358|192.901|11.468|
|S3 2 MB|82.672|15.104|29.691|38.438|214.408|13.261|
|S3 8 MB|82.672|15.104|29.691|38.450|214.408|13.263|
|C5|126.135|40.258|31.250|43.118|170.300|18.222|
|C6|72.674|27.821|16.297|24.262|138.735|8.934|
|P4|216.638|72.464|52.258|72.464|303.398|32.350|

## RGB565 blend (8192 pixels, internal memory, MPix/s)

| Chip | Default same | Default dense | Dual same | Dual dense |
|---|---:|---:|---:|---:|
|ESP32|7.965|6.638|15.157|12.748|
|S3 2 MB|9.180|8.525|12.895|12.877|
|S3 8 MB|9.180|8.525|12.921|12.879|
|C5|11.364|9.547|n/a|n/a|
|C6|6.351|5.123|n/a|n/a|
|P4|19.859|15.897|37.918|30.555|

## PSRAM RGB565 (8192 pixels, MPix/s)

| Chip | Default same | Default dense | Dual same | Dual dense |
|---|---:|---:|---:|---:|
|ESP32 4 MB|2.989|2.373|3.542|2.780|
|S3 2 MB|4.120|3.199|4.700|3.804|
|S3 8 MB|5.783|5.128|8.057|7.245|
|P4 32 MB|19.865|15.902|37.822|30.492|

P4 SRAM and PSRAM results almost coincide in current workloads; not proof of equal physical bandwidth (repeated working sets, no cold-cache or full framebuffer benchmark). On P4, direct tiles 640x32 PSRAM same 79.544 vs staged 47.959 logical MPix/s. Current staging slower on all four PSRAM configurations in every measured blend/tile scenario.

## Next work

- Freeze v048 as the completed reference; develop future changes in a new revision.
- Current scalar default is the safe baseline; packed is slower on every measured chip. Investigate actual target-specific SIMD separately.
- Dual worker gives strong scaling in sufficiently large internal-memory blocks. Select thresholds and opt-in behavior with measured overhead; do not assume speedup for small workloads or PSRAM.
- Existing staging loses to direct processing on all measured ESP32/S3/P4 configurations. Test cache-friendly consecutive chunks and mixed memory placement rather than enabling current staging by default.
- Investigate small C6 dense blend regression and S3 16 KiB PSRAM FAST same/random regressions using repeated alternating timings and controlled alignment. Smallest RLE speed/memory tradeoff remains.
- Add end-to-end framebuffer/LCD update measurements before quoting FPS or transfer speed benefits. Dense dirty-tile logical rate is not memory bandwidth.

