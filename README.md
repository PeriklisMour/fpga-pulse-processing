# Pulse TPG: a calorimeter trigger primitive generator in C and HLS

A learning project: real-time processing of detector pulses, written in C
and synthesized to FPGA logic with AMD Vitis HLS.

For each 12-bit ADC sample (one per 25 ns bunch crossing) the design:

1. subtracts the pedestal,
2. filters the signal with a 3-tap FIR filter in fixed point,
3. finds peaks above a threshold and assigns the BCID (corrected for latency,
   wrapping at 3564 bunch crossings per orbit),
4. packs each hit into a 32-bit word (energy, BCID, channel, saturation flag).

The HLS top function `tpg_top` processes one sample per call, which becomes
one sample per clock in hardware.

## Status

Tested at every stage, with the same testbench:

| Stage | Result |
|---|---|
| C testbench (gcc) | PASS |
| C simulation (Vitis HLS) | PASS |
| C/RTL co-simulation | PASS (181,870 calls, latency 1, interval 1) |
| Vivado implementation, `xczu1cg-sbva484-2-e`, 250 MHz | Timing met (critical path 1.610 ns), 119 LUT, 98 FF, 0 DSP |

Details and the optimization experiments: [`docs/RESULTS.md`](docs/RESULTS.md).

## Structure

| Path | Contents |
|---|---|
| `src/` | Design, synthesized to hardware (`tpg.c`, `tpg.h`) |
| `tb/` | Self-checking testbench: golden model, edge cases, BCID wrap test, random pulse generator |
| `scripts/` | Vitis HLS build scripts |
| `docs/` | `RESULTS.md`: results and experiments |
| `build/` | Generated files (not in git) |

## Build and test (Linux / WSL)

```bash
make test     # builds build/tb and runs the testbench: prints PASS or FAIL
make clean    # deletes build/, including HLS results
```

## HLS and implementation (Windows, Vitis 2026.1)

```
scripts\run_hls.bat
```

Runs C simulation, C synthesis, C/RTL co-simulation and Vivado implementation
(about 8 minutes). Outputs go to `build\tpg_hls\hls`:

| Report | Path |
|---|---|
| HLS synthesis | `syn\report\csynth.rpt` |
| Co-simulation | `sim\report\tpg_top_cosim.rpt` |
| Implementation | `impl\report\verilog\tpg_top_export.rpt` |
| Packaged IP | `impl\export.zip` |

The script expects Vitis in `C:\AMDDesignTools\2026.1`. If yours is elsewhere, edit the `call` line in `scripts/run_hls.bat`. The implementation needs a Vivado license; the free BASIC tier is enough.

## Known limitations

- Registers are 16 bits wide where fewer bits would do: C has no
  arbitrary-width integer types.
- `ap_rst` resets the state registers (`config_rtl -reset state`), but the
  testbench only exercises the design's own `reset` input.
- The implementation is out of context: the block alone, without I/O or a board.
- The pedestal is an input (a calibration constant), not measured by the design.
- Overlapping pulses (pile-up) are not handled or tested.
