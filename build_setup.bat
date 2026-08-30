@echo off

call C:\MSVC20\BIN\VCVARS32.BAT

C:
cd \Projects\RetroMouse

if not exist rtmouse.sys goto missing
if not exist rtmouse.cpl goto missing

rc /r rtmousesetup.rc
if errorlevel 1 goto error

cl /nologo /W3 /O2 /DWIN32 /Fesetup.exe rtmousesetup.c rtmousesetup.res /link /subsystem:windows user32.lib kernel32.lib advapi32.lib
if errorlevel 1 goto error

echo.
echo RetroMouse Setup built successfully:
echo C:\Projects\RetroMouse\setup.exe
echo.
echo RTMOUSE.SYS and RTMOUSE.CPL are embedded in SETUP.EXE.
goto end

:missing
echo.
echo RetroMouse Setup build FAILED.
echo RTMOUSE.SYS and RTMOUSE.CPL must be built before SETUP.EXE.
goto end

:error
echo.
echo RetroMouse Setup build FAILED.

:end
