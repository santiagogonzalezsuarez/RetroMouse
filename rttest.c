#define WIN32 1
#define WIN32_LEAN_AND_MEAN 1

#include <windows.h>
#include <stdio.h>

#define IOCTL_RTMOUSE_GET_STATUS    0x00222004UL
#define IOCTL_RTMOUSE_TEST_MOVE     0x00222008UL
#define IOCTL_RTMOUSE_SET_ABSOLUTE  0x0022200CUL
#define IOCTL_RTMOUSE_SET_RELATIVE  0x00222010UL
#define IOCTL_RTMOUSE_USER_ENABLE   0x00222014UL
#define IOCTL_RTMOUSE_USER_DISABLE  0x00222018UL


typedef struct _RTMOUSE_STATUS {
    DWORD VmmouseDetected;
    DWORD MouclassConnected;
    DWORD PointerPortNumber;
    DWORD AbsoluteEnabled;

    DWORD LastVmmouseButtons;
    DWORD LastNtButtons;
    DWORD PreviousVmmouseButtons;

    DWORD LastVmmouseWheel;
    DWORD LastExtraInformation;
    DWORD WheelEventCount;

    DWORD PollingActive;
    DWORD PollCount;
    DWORD PollErrorCount;

    LONG MouseEnableCount;
    DWORD EnableIoctlCount;
    DWORD DisableIoctlCount;

    DWORD RelativeMode;
    DWORD UserEnabled;
} RTMOUSE_STATUS;


static HANDLE
RtTestOpenDevice(
    VOID
    )
{
    HANDLE Device;

    Device = CreateFile(
        "\\\\.\\RetroMouse",
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL
        );

    if (Device == INVALID_HANDLE_VALUE) {

        printf(
            "Cannot open RetroMouse, error %lu\n",
            GetLastError()
            );
    }

    return Device;
}


static BOOL
RtTestReadStatus(
    HANDLE Device,
    RTMOUSE_STATUS *Status
    )
{
    DWORD BytesReturned;

    return DeviceIoControl(
        Device,
        IOCTL_RTMOUSE_GET_STATUS,
        NULL,
        0,
        Status,
        sizeof(*Status),
        &BytesReturned,
        NULL
        );
}


static BOOL
RtTestShowStatus(
    HANDLE Device
    )
{
    RTMOUSE_STATUS Status;

    if (!RtTestReadStatus(
            Device,
            &Status
            )) {

        printf(
            "DeviceIoControl failed, error %lu\n",
            GetLastError()
            );

        return FALSE;
    }

    printf("RetroMouse status\n");
    printf("-----------------\n");

    printf(
        "VMMouse detected   : %s\n",
        Status.VmmouseDetected ? "YES" : "NO"
        );

    printf(
        "Pointer port       : PointerPort%lu\n",
        Status.PointerPortNumber
        );

    printf(
        "Mouclass connected : %s\n",
        Status.MouclassConnected ? "YES" : "NO"
        );

    printf(
        "Absolute enabled   : %s\n",
        Status.AbsoluteEnabled ? "YES" : "NO"
        );

    printf(
        "Autonomous polling : %s\n",
        Status.PollingActive ? "YES" : "NO"
        );

    printf(
        "RetroMouse enabled : %s\n",
        Status.UserEnabled ? "YES" : "NO"
        );

    printf(
        "Input mode         : %s\n",
        Status.RelativeMode ? "RELATIVE" :
        (Status.AbsoluteEnabled ? "ABSOLUTE" : "OFF")
        );

    printf(
        "Poll count         : %lu\n",
        Status.PollCount
        );

    printf(
        "Poll errors        : %lu\n",
        Status.PollErrorCount
        );

    printf(
        "Mouse enable count : %ld\n",
        Status.MouseEnableCount
        );

    printf(
        "ENABLE IOCTLs      : %lu\n",
        Status.EnableIoctlCount
        );

    printf(
        "DISABLE IOCTLs     : %lu\n",
        Status.DisableIoctlCount
        );

    printf("\nInput diagnostics\n");
    printf("-----------------\n");

    printf(
        "Last VMMouse buttons : 0x%08lX\n",
        Status.LastVmmouseButtons
        );

    printf(
        "Last NT Buttons      : 0x%08lX\n",
        Status.LastNtButtons
        );

    printf(
        "Current VMMouse mask : 0x%08lX\n",
        Status.PreviousVmmouseButtons
        );

    printf(
        "Last VMMouse wheel   : 0x%08lX (%ld)\n",
        Status.LastVmmouseWheel,
        (LONG)Status.LastVmmouseWheel
        );

    printf(
        "Last ExtraInformation: 0x%08lX\n",
        Status.LastExtraInformation
        );

    printf(
        "Wheel events seen     : %lu\n",
        Status.WheelEventCount
        );

    return TRUE;
}


static BOOL
RtTestMove(
    HANDLE Device
    )
{
    DWORD BytesReturned;

    if (!DeviceIoControl(
            Device,
            IOCTL_RTMOUSE_TEST_MOVE,
            NULL,
            0,
            NULL,
            0,
            &BytesReturned,
            NULL
            )) {

        printf(
            "Test move failed, error %lu\n",
            GetLastError()
            );

        return FALSE;
    }

    printf(
        "Synthetic absolute packet sent: X=32767 Y=32767\n"
        );

    return TRUE;
}


static BOOL
RtTestSetMode(
    HANDLE Device,
    BOOL Relative
    )
{
    DWORD BytesReturned;
    DWORD IoctlCode;

    IoctlCode =
        Relative ?
        IOCTL_RTMOUSE_SET_RELATIVE :
        IOCTL_RTMOUSE_SET_ABSOLUTE;

    if (!DeviceIoControl(
            Device,
            IoctlCode,
            NULL,
            0,
            NULL,
            0,
            &BytesReturned,
            NULL
            )) {

        printf(
            "Set mouse mode failed, error %lu\n",
            GetLastError()
            );

        return FALSE;
    }

    printf(
        "Requested %s VMMouse mode.\n",
        Relative ? "RELATIVE" : "ABSOLUTE"
        );

    return TRUE;
}


static BOOL
RtTestSetEnabled(
    HANDLE Device,
    BOOL Enabled
    )
{
    DWORD BytesReturned;
    DWORD IoctlCode;

    IoctlCode =
        Enabled ?
        IOCTL_RTMOUSE_USER_ENABLE :
        IOCTL_RTMOUSE_USER_DISABLE;

    if (!DeviceIoControl(
            Device,
            IoctlCode,
            NULL,
            0,
            NULL,
            0,
            &BytesReturned,
            NULL
            )) {

        printf(
            "RetroMouse %s failed, error %lu\n",
            Enabled ? "enable" : "disable",
            GetLastError()
            );

        return FALSE;
    }

    printf(
        "RetroMouse integration: %s\n",
        Enabled ? "ON" : "OFF"
        );

    return TRUE;
}


static VOID
RtTestUsage(
    VOID
    )
{
    printf("Usage:\n");
    printf("  rttest           Show driver status\n");
    printf("  rttest on        Enable RetroMouse / VMMouse\n");
    printf("  rttest off       Disable RetroMouse, use PS/2\n");
    printf("  rttest move      Send synthetic centre-screen packet\n");
    printf("  rttest relative  Request relative VMMouse mode (diagnostic)\n");
    printf("  rttest absolute  Request absolute VMMouse mode (diagnostic)\n");
}


int
main(
    int argc,
    char **argv
    )
{
    HANDLE Device;
    BOOL Result;

    Device = RtTestOpenDevice();

    if (Device == INVALID_HANDLE_VALUE) {
        return 1;
    }

    Result = FALSE;

    if (argc == 1) {

        Result = RtTestShowStatus(
            Device
            );

    } else if (argc == 2 &&
               lstrcmpiA(argv[1], "move") == 0) {

        Result = RtTestMove(
            Device
            );

    } else if (argc == 2 &&
               lstrcmpiA(argv[1], "on") == 0) {

        Result = RtTestSetEnabled(
            Device,
            TRUE
            );

    } else if (argc == 2 &&
               lstrcmpiA(argv[1], "off") == 0) {

        Result = RtTestSetEnabled(
            Device,
            FALSE
            );

    } else if (argc == 2 &&
               lstrcmpiA(argv[1], "relative") == 0) {

        Result = RtTestSetMode(
            Device,
            TRUE
            );

    } else if (argc == 2 &&
               lstrcmpiA(argv[1], "absolute") == 0) {

        Result = RtTestSetMode(
            Device,
            FALSE
            );

    } else {

        RtTestUsage();
        Result = FALSE;
    }

    CloseHandle(
        Device
        );

    return Result ? 0 : 1;
}
