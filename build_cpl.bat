@echo off

call C:\MSVC20\BIN\VCVARS32.BAT

C:
cd \Projects\RetroMouse

rc /r rtmousecpl.rc
if errorlevel 1 goto error

cl /nologo /W3 /O2 /DWIN32 /LD /Fertmouse.cpl rtmousecpl.c rtmousecpl.res /link /def:rtmousecpl.def user32.lib kernel32.lib advapi32.lib
if errorlevel 1 goto error

echo.
echo RetroMouse CPL built successfully:
echo C:\Projects\RetroMouse\rtmouse.cpl
goto end

:error
echo.
echo RetroMouse CPL build FAILED.

:end
