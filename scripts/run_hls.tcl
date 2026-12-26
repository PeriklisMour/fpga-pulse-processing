# Build the TPG with Vitis HLS
# Run from the project root with:  scripts\run_hls.bat
# The .bat runs this script inside build\, so all paths are relative to build\.

open_component tpg_hls -reset
set_top      tpg_top
add_files    ../src/tpg.c
add_files    -tb ../tb/tb.c
set_part     xczu1cg-sbva484-2-e
create_clock -period 4 -name default
config_rtl -reset state

csim_design
csynth_design
cosim_design
export_design -flow impl -format ip_catalog

exit
