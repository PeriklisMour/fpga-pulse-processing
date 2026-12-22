@echo off
rem Build the TPG with Vitis HLS. All generated files go to build\
call C:\AMDDesignTools\2026.1\Vitis\settings64.bat
cd /d "%~dp0.."
if not exist build mkdir build
cd build
vitis-run --mode hls --tcl ..\scripts\run_hls.tcl
