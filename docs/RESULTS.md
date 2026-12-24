# HLS results

Target: xcku5p-ffvb676-2-e, clock 4 ns (250 MHz), Vitis HLS 2026.1.

| Version | Change | II | Latency (cycles) | Fmax (est.) | Slack | FF | LUT | DSP | BRAM |
|---|---|---|---|---|---|---|---|---|---|
| v1 | Baseline: PIPELINE II=1             | 1 | 1 | 414 MHz | 0.50 ns | 177 | 394 | 0 | 0 |
| v2 | Clock 2.5 ns (400 MHz)              | 1 | 2 | 585 MHz | 0.11 ns | 274 | 394 | 0 | 0 |
| v3 | No PIPELINE (pragma removed)        | 16 | 15 | 352 MHz | 0.08 ns | 282 | 619 | 1 | 0 |
| v4 | BCID counter uint16_t, wrap at 3564 | 1 | 1 | 413 MHz | 0.50 ns | 145 | 438 | 0 | 0 |
| v5 | Weights 77/102/77 (0.3/0.4/0.3), reverted after | 1 | 5 | 371 MHz | 0.23 ns | 413 | 398 | 2 | 0 |
| v6 | config_rtl -reset state (no power-on warnings) | 1 | 1 | 413 MHz | 0.50 ns | 145 | 438 | 0 | 0 |
