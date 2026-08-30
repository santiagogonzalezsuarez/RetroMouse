@echo off

call C:\MSVC20\BIN\VCVARS32.BAT
call C:\DDK\bin\SETENV.BAT C:\DDK checked
set PATH=C:\DDKTOOLS;C:\MSTOOLS\bin;%PATH%

C:
cd \Projects\RetroMouse

build -c -e

copy C:\DDK\lib\i386\checked\rtmouse.sys .\