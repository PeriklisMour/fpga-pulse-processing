# Build the TPG with Vitis HLS
# Run from a Windows cmd: vitis-run --mode hls --tcl run_hls.tcl

open_component tpg_hls -reset
set_top      tpg_top
add_files    tpg.c
add_files    -tb tb.c
set_part     xcku5p-ffvb676-2-e
create_clock -period 4 -name default

csim_design
csynth_design
exit