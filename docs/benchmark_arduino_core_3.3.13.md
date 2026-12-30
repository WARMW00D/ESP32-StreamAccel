# Arduino-ESP32 3.3.13 retest — ESP32-C5 and ESP32-P4

Hardware runs supplied on 2026-12-30. ESP32-Performance-Lab **v0.4.8**, StreamAccel **0.2.1** throughout. The board-package version was supplied by the tester, not printed by firmware. Exact compiler configuration and SDK build are not recorded; this is a build/configuration comparison, not a controlled compiler-only experiment.

[Original 3.3.12 vs 4.0.0 comparison (seven configurations)](benchmark_arduino_core_3.3.12_vs_4.0.0.md). The older tables and charts are preserved.

## Validation

| MCU | MHz | Cores | PSRAM MiB | 3.3.13 rows OK | Selftest checks |
|---|---:|---:|---:|---:|---:|
| ESP32-C5 | 240 | 1 | 0 | 118/118 | 2596 |
| ESP32-P4 ECO7 | 400 | 2 | 32 | 271/271 | 2596 |

389/389 new result rows, no failures or skips; aggregate across the original 13 and these two full runs: **3300/3300 rows**. Both new runs report sink `14d6114e`; packet comparisons against the embedded 0.1.0 reference report zero differences, and new encoder scratch requirement is zero. No 3.3.13 measurements are available for the other boards yet.

![Three-version FAST and packed RGB565 comparison](charts/core_3.3.13_c5_p4.svg)

## FAST encoder, 16 KiB internal RAM (MiB/s)

| MCU | Dataset | 3.3.12 | 3.3.13 | 4.0.0 |
|---|---|---:|---:|---:|
| C5 | Same | 126.135 | 119.275 | 118.036 |
| C5 | Delta | 40.258 | 38.904 | 45.045 |
| C5 | RLE8 | 31.250 | 29.412 | 29.544 |
| C5 | RLE16 | 43.118 | 40.690 | 40.970 |
| C5 | Random | 170.300 | 161.917 | 163.399 |
| C5 | Mixed | 18.222 | 17.166 | 18.190 |
| P4 | Same | 216.638 | 216.638 | 216.638 |
| P4 | Delta | 72.464 | 70.982 | 81.222 |
| P4 | RLE8 | 52.258 | 52.236 | 52.258 |
| P4 | RLE16 | 72.464 | 72.380 | 72.674 |
| P4 | Random | 303.398 | 302.663 | 302.663 |
| P4 | Mixed | 32.350 | 32.342 | 32.308 |

C5 loses approximately 3–6% versus 3.3.12 across these FAST cases. P4 is nearly unchanged except Delta (~2% lower). On both targets 4.0.0 improves FAST Delta compared with 3.3.13.

## RGB565, 8192 pixels, internal RAM (MPix/s)

| MCU | Mode / data | 3.3.12 | 3.3.13 | 4.0.0 |
|---|---|---:|---:|---:|
| C5 | Default same | 11.364 | 10.718 | 10.715 |
| C5 | Default dense | 9.547 | 9.000 | 9.014 |
| C5 | Packed same | 4.775 | 4.506 | 24.995 |
| C5 | Packed sparse | 4.682 | 4.421 | 22.942 |
| C5 | Packed dense | 3.177 | 3.156 | 9.192 |
| P4 | Default same | 19.859 | 19.856 | 22.057 |
| P4 | Default dense | 15.897 | 15.897 | 17.271 |
| P4 | Dual same | 37.918 | 37.926 | 41.809 |
| P4 | Dual dense | 30.555 | 30.556 | 33.126 |
| P4 | Packed same | 7.967 | 7.967 | 46.504 |
| P4 | Packed sparse | 7.833 | 7.832 | 42.625 |
| P4 | Packed dense | 5.319 | 5.377 | 16.893 |

4.0.0 versus 3.3.13 improves packed same 5.55x on C5 and 5.84x on P4. Packed remains experimental; scalar is faster than packed on both 3.3.x builds. P4 dual is faster than packed for dense data on 4.0.0.

## P4 PSRAM RGB565, 8192 pixels (MPix/s)

| Mode / data | 3.3.12 | 3.3.13 | 4.0.0 |
|---|---:|---:|---:|
| Default same | 19.865 | 19.861 | 22.064 |
| Default dense | 15.902 | 15.900 | 17.275 |
| Dual same | 37.822 | 37.803 | 41.749 |
| Dual dense | 30.492 | 30.461 | 33.016 |

Repeated working sets are not physical memory-bandwidth tests. On 3.3.13, direct processing remains faster than staging in the measured P4 blend/tile cases.

## Reference encoder anomaly

FAST Delta, 16 KiB, internal RAM (MiB/s). These compare **different library implementations within each board-package build**, not different versions of the installed StreamAccel library.

| MCU | Board package | Embedded 0.1.0 | Current 0.2.1 |
|---|---|---:|---:|
| C5 | 3.3.13 | 10.871 | 38.904 |
| C5 | 4.0.0 | 53.972 | 45.045 |
| P4 | 3.3.13 | 19.556 | 70.982 |
| P4 | 4.0.0 | 96.376 | 81.222 |

The embedded reference is much slower on 3.3.13 on both targets, despite identical output packets. The change in toolchain/code generation or build settings is a hypothesis; disassembly and repeated controlled tests are needed.

## Firmware and heap

| MCU | Sketch bytes 3.3.12 | 3.3.13 | 4.0.0 | Internal heap at start 3.3.13 | 4.0.0 |
|---|---:|---:|---:|---:|---:|
| C5 | 331504 | 329952 | 329408 | 297688 | 307360 |
| P4 | 347808 | 369040 | 374016 | 576464 | 581896 |

C5 3.3.13 starts with 9672 fewer internal heap bytes than 4.0.0; this is general internal memory, not DMA-specific free space. P4 PSRAM heap before/after is unchanged (33549824 bytes). These are not long-term leak tests.

## Practical conclusions / Выводы

- **C5:** 3.3.12 is modestly faster than 3.3.13 for the measured general encoder paths, whereas 4.0.0 is markedly faster for packed graphics. For the CAN FD sniffer, measure DMA heap, SD write latency, Wi-Fi downloads and dropped CAN frames separately. It uses Heatshrink rather than StreamAccel, so this test does not establish logger throughput.
- **P4:** 3.3.13 is near 3.3.12 for current FAST and RGB565 paths; 4.0.0 merits testing for graphics.
- No firmware or library changes are implied by this report. Further board-package measurements can be added as they become available.
