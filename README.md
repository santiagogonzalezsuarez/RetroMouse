# RetroMouse

RetroMouse is a VMMouse-compatible mouse driver for **Windows NT 3.51** that provides seamless mouse integration in virtual machines.

Its main goal is to give Windows NT 3.51 a modern-feeling mouse experience under QEMU: the guest receives absolute pointer coordinates, so the mouse can move freely between the host and guest without manual capture/release.

RetroMouse is written specifically for the Windows NT 3.x driver model and integrates with the native NT mouse class stack rather than replacing the normal PS/2 mouse driver.

## Features

- Absolute mouse positioning through the VMware-compatible VMMouse protocol
- Seamless host/guest pointer movement without manual mouse capture
- Left, right and middle mouse buttons
- Mouse wheel support
- Native integration with the Windows NT 3.x `Mouclass` stack
- Coexists with the standard PS/2 mouse path
- Control Panel applet for enabling or disabling RetroMouse
- Persistent enable/disable setting stored in the Registry
- Self-contained Win32 installer
- Designed for Windows NT 3.51 and old Microsoft build tools

When RetroMouse integration is disabled, `rtmouse.sys` remains loaded but VMMouse is not activated, allowing the normal PS/2 mouse path to remain in control.

## Components

### `rtmouse.sys`

The kernel-mode mouse port driver.

RetroMouse exposes an additional pointer port to Windows NT and connects it to `Mouclass`. It polls the VMware-compatible VMMouse backdoor and converts VMMouse packets into the `MOUSE_INPUT_DATA` format used by Windows NT 3.x.

The driver currently uses:

- `\Device\PointerPort1`
- absolute NT mouse packets
- autonomous 100 Hz polling
- three mouse buttons
- wheel input

The driver deliberately remains loaded after it has connected to `Mouclass`.

### `rtmouse.cpl`

The RetroMouse Control Panel applet.

It allows the user to enable or disable seamless mouse integration without uninstalling the driver.

The setting is applied immediately through a private driver IOCTL and is also persisted in:

```text
HKEY_LOCAL_MACHINE\SYSTEM\CurrentControlSet\Services\rtmouse\Parameters
```

with:

```text
Enabled    REG_DWORD
```

where:

- `1` = enable RetroMouse/VMMouse integration
- `0` = leave RetroMouse loaded but keep VMMouse integration disabled

If the value does not exist, the driver defaults to enabled.

### `setup.exe`

The RetroMouse installer.

The final installer is self-contained: `rtmouse.sys` and `rtmouse.cpl` are embedded directly inside the executable as Win32 resources.

Setup:

1. Extracts `rtmouse.sys` to `%SystemRoot%\System32\drivers`
2. Extracts `rtmouse.cpl` to `%SystemRoot%\System32`
3. Registers `rtmouse` as a kernel driver service
4. Creates the default RetroMouse configuration when necessary
5. Supports updating an existing installation
6. Supports uninstalling RetroMouse
7. Offers to restart Windows when required

Because the driver cannot be safely unloaded after connecting to `Mouclass`, installation, updates and removal are completed across a reboot when necessary.

### `rttest.exe`

`rttest` is a development and diagnostic utility and is **not intended to be part of the normal distribution**.

It can query internal driver state, inspect polling/button/wheel diagnostics, switch VMMouse modes, enable or disable integration and inject a synthetic test packet.

It is kept in the repository because it is useful while developing and debugging the driver.

## Architecture

RetroMouse is an additional mouse port driver rather than a replacement for the standard PS/2 stack.

Conceptually:

```text
                         Mouclass
                        /        \
                       /          \
                i8042prt        rtmouse.sys
                   |                |
                PS/2 mouse       VMMouse
                                    |
                                    |
                                  QEMU
```

When RetroMouse is enabled, VMMouse provides absolute coordinates to the guest.

When RetroMouse is disabled, the driver stays installed and connected, but VMMouse is not activated and the normal PS/2 path remains available.

This distinction is intentional. The persistent user preference controls whether RetroMouse integration should be used; it does not control whether the driver itself is installed or loaded.

## Requirements

### Guest

- Windows NT 3.51 for x86
- Windows NT 3.51 SP5 is recommended
- A working standard NT mouse stack (`Mouclass` / `i8042prt`)

### Virtual machine

The hypervisor must expose a VMware-compatible VMMouse interface.

RetroMouse is primarily being developed for use with **QEMU**.

Without a compatible VMMouse interface, the driver will not provide absolute mouse integration.

## Building

RetroMouse is intentionally built with period-appropriate Microsoft tools.

The current development environment uses:

- Microsoft Visual C++ 2.0
- Windows NT 3.x DDK
- Microsoft Resource Compiler
- `BUILD.EXE` for the kernel driver

The supplied batch files assume the development tree is located at:

```text
C:\Projects\RetroMouse
```

and that the Microsoft tools are installed in the paths referenced by the scripts.

### Build the driver

```bat
build_checked
```

The kernel driver is built through the NT DDK `BUILD.EXE` environment using the `SOURCES` and `makefile` files.

### Build the Control Panel applet

```bat
build_cpl
```

This produces:

```text
rtmouse.cpl
```

The CPL uses `ADVAPI32.LIB` in addition to the normal Win32 libraries because it persists the user's RetroMouse setting in the Registry.

### Build the setup program

Build `rtmouse.sys` and `rtmouse.cpl` first, then run:

```bat
build_setup
```

During this step the resource compiler embeds both binaries directly inside the installer:

```text
setup.exe
  |
  +-- RTMOUSE.SYS  (RCDATA)
  +-- RTMOUSE.CPL  (RCDATA)
```

The resulting `setup.exe` is therefore sufficient for normal distribution.

## Installation

For a normal release, copy `setup.exe` to the Windows NT 3.51 guest and run it from an Administrator account.

Select **Install**, then restart Windows when prompted.

After restarting, RetroMouse appears in Control Panel and seamless integration is enabled by default unless a previous configuration is being preserved.

## Updating

Run a newer `setup.exe` over an existing installation and select **Update**.

If a currently loaded file cannot be replaced immediately, Setup stages the new file and schedules the replacement for the next reboot.

The existing `Parameters\Enabled` preference is preserved during an update.

## Uninstalling

Run `setup.exe` and select **Uninstall**.

Setup disables and removes the RetroMouse service and removes the installed SYS/CPL files. Files that are still in use are scheduled for removal during the next reboot.

A restart is required to completely remove the driver from the running system.

## Repository layout

The important source files are:

```text
rtmouse.c             Kernel-mode driver
rtmousecpl.c          Control Panel applet
rtmousecpl.rc         CPL resources
rtmousecpl.def        CPL exports
resource.h            CPL resource IDs

rtmousesetup.c        Installer
rtmousesetup.rc       Installer resources and embedded payloads
setup_resource.h      Installer resource IDs

rttest.c              Development/diagnostic utility

SOURCES               NT DDK BUILD.EXE description
makefile              NT DDK build entry point

build_checked.bat     Driver build
build_cpl.bat         CPL build
build_setup.bat       Self-contained installer build
build_test.bat        Diagnostic utility build
```


## AI assistance disclosure

Artificial intelligence tools were used during the development of RetroMouse, including assistance with research, implementation ideas, debugging, code review, documentation and installer development.

AI-generated suggestions were reviewed, adapted and tested as part of the normal development process. The presence of AI-assisted work should not be taken as a guarantee of correctness, compatibility or safety; RetroMouse remains an experimental low-level driver project and should be tested accordingly.

## Current limitations and future work

RetroMouse is still a small, focused Windows NT 3.51 integration driver.

Possible future work includes:

- Automatically suspending seamless mode while a full-screen DOS/VDM application owns the display
- Restoring absolute mode automatically when returning to the Windows desktop
- Passing the Windows cursor shape to the QEMU host so the host can render the guest cursor
- Additional installer/versioning polish
- Further compatibility testing outside the current QEMU/NT 3.51 target

These features are intentionally separate from the first usable driver release.

## Design goals

RetroMouse deliberately avoids modern dependencies and large compatibility layers.

The project aims to:

- use the native Windows NT 3.x driver model
- remain compatible with old Microsoft compilers and DDKs
- keep the kernel driver small and understandable
- preserve the normal PS/2 mouse path
- provide seamless integration without requiring a modern guest agent
- remain useful as a learning project for classic Windows NT driver development
