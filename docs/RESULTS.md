# HLS results

Vitis HLS and Vivado 2026.1, clock 4 ns (250 MHz).

## Final design on xczu1cg-sbva484-2-e

| Step | Result |
|---|---|
| C simulation | PASS: 8900/8900 random pulses found, 0 fake hits, max energy error 9.9 ADC counts |
| C/RTL co-simulation (Verilog, XSIM) | PASS: 181,870 calls, latency 1 cycle, interval 1 cycle |
| HLS estimate | II 1, latency 1 cycle, Fmax 401 MHz, 145 FF, 436 LUT, 0 DSP, 0 BRAM |
| Vivado implementation (out of context) | Timing met: critical path 1.610 ns vs 4.000 ns required (WNS 2.39 ns); 98 FF, 119 LUT, 0 DSP, 0 BRAM |
| Reset | `config_rtl -reset state`: `ap_rst` resets the state registers; no power-on initialization warnings (RTGEN 206-101) |

The experiments below were run on `xcku5p-ffvb676-2-e`. The Vivado installation
used here only provides Zynq devices, so the final flow (including implementation)
was run on `xczu1cg-sbva484-2-e`, which has the same UltraScale+ programmable logic.

## Experiments (HLS estimates, xcku5p-ffvb676-2-e)

| Version | Change | II | Latency (cycles) | Fmax (est.) | Slack | FF | LUT | DSP | BRAM |
|---|---|---|---|---|---|---|---|---|---|
| v1 | Baseline: PIPELINE II=1 | 1 | 1 | 414 MHz | 0.50 ns | 177 | 394 | 0 | 0 |
| v2 | Clock 2.5 ns (400 MHz) | 1 | 2 | 585 MHz | 0.11 ns | 274 | 394 | 0 | 0 |
| v3 | No PIPELINE (pragma removed) | 16 | 15 | 352 MHz | 0.08 ns | 282 | 619 | 1 | 0 |
| v4 | BCID counter uint16_t, wrap at 3564 (kept) | 1 | 1 | 413 MHz | 0.50 ns | 145 | 438 | 0 | 0 |
| v5 | Weights 77/102/77 (0.3/0.4/0.3), reverted after | 1 | 5 | 371 MHz | 0.23 ns | 413 | 398 | 2 | 0 |
| v6 | config_rtl -reset state (no power-on warnings, kept) | 1 | 1 | 413 MHz | 0.50 ns | 145 | 438 | 0 | 0 |

v2, v3 and v5 were experiments and were reverted. The final design is v4 + v6.

## Conclusions

- `PIPELINE II=1` is essential. Without it the interval is 16 cycles (64 ns per
  sample), slower than the 25 ns bunch spacing, and the design is larger
  (619 vs 394 LUT) because of the extra control logic.
- A faster clock (2.5 ns) keeps II=1: HLS adds a pipeline stage instead
  (latency 1 -> 2 cycles, FF 177 -> 274).
- Filter weights that are powers of two need no multipliers. Weights 77/102/77
  used 2 DSP and raised the latency to 5 cycles and the FF count to 413.
- The BCID counter must wrap at 3564. A test found the bug; the fix with a
  16-bit counter also saved 32 FF. C has no 12-bit type, so HLS kept 16 bits.
- With `config_rtl -reset state`, `ap_rst` also resets the registers that come
  from static variables, so the power-on initialization warnings disappear,
  with no change in II, latency or resources (v6 vs v4).
- The HLS estimates are conservative: after implementation the design uses
  119 LUT and 98 FF, and its critical path is 1.610 ns.