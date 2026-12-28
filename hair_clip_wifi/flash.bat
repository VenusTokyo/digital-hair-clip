@echo off
rem Uploads the sketch when Arduino IDE stops at "Failed to start stub flasher".
rem First, in Arduino IDE: Sketch > Export Compiled Binary.
rem Then change these three if yours are different:
set PORT=COM3
set ESPTOOL_VERSION=5.3.1
set BOARD_VERSION=3.3.12

for %%I in ("%~dp0.") do set NAME=%%~nxI
set PKG=%LOCALAPPDATA%\Arduino15\packages\esp32
set B=%~dp0build\esp32.esp32.esp32c3
"%PKG%\tools\esptool_py\%ESPTOOL_VERSION%\esptool.exe" --chip esp32c3 --port %PORT% --baud 115200 --no-stub write-flash --flash-mode keep --flash-freq keep --flash-size keep 0x0 "%B%\%NAME%.ino.bootloader.bin" 0x8000 "%B%\%NAME%.ino.partitions.bin" 0xe000 "%PKG%\hardware\esp32\%BOARD_VERSION%\tools\partitions\boot_app0.bin" 0x10000 "%B%\%NAME%.ino.bin"
pause
