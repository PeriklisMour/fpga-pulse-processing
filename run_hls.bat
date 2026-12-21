@echo off
call C:\AMDDesignTools\2026.1\Vitis\settings64.bat
cd /d %~dp0
vitis-run --mode hls --tcl run_hls.tcl 