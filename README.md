# Pulse TPG: a calorimeter trigger primitive generator in C and HLS

A learning project: real-time processing of detector pulses, written in C
and synthesized to FPGA logic with AMD Vitis HLS.

For each 12-bit ADC sample (one per 25 ns bunch crossing) the design:

1. subtracts the pedestal,
2. filters the signal with a 3-tap FIR filter in fixed point,
3. finds peaks above a threshold and assigns the BCID (corrected for latency),
4. packs each hit into a 32-bit word (energy, BCID, channel, saturation flag).

## Structure

| Path | Contents |
|---|---|
| `src/` | Design, synthesized to hardware (`tpg.c`, `tpg.h`) |
| `tb/` | Self-checking testbench: golden model, edge cases, random pulse generator |
| `scripts/` | Vitis HLS build scripts |
| `docs/` | `RESULTS.md`: HLS results for every design version |
| `build/` | Generated files (not in git) |

## Build and test (Linux / WSL)

```bash
make test     # builds build/tb and runs the testbench: prints PASS or FAIL
make clean    # deletes build/, including HLS results
```

## HLS (Windows, Vitis 2026.1)

```
scripts\run_hls.bat
```

Runs C simulation and C synthesis. Outputs go to `build\tpg_hls`.
Main report: `build\tpg_hls\hls\syn\report\csynth.rpt`.

Target device: `xcku5p-ffvb676-2-e` at 250 MHz. Results: `docs/RESULTS.md`.
The script expects Vitis in `C:\AMDDesignTools\2026.1`. If yours is elsewhere, edit the `call` line in `scripts/run_hls.bat`.