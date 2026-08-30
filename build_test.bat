@echo off

call C:\MSVC20\BIN\VCVARS32.BAT

C:
cd \Projects\RetroMouse

cl /nologo /W3 /O2 /DWIN32 rttest.c /link /subsystem:console /out:rttest.exe kernel32.lib