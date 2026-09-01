/*
 * RetroMouse Control Panel applet for Windows NT 3.51.
 *
 * The applet reads the state and version of the currently loaded driver,
 * enables or disables RetroMouse integration at runtime, and persists the
 * user's preference in the service Parameters key for the next boot.
 */

#define WIN32_LEAN_AND_MEAN 1

#include <windows.h>
#include <cpl.h>

#include "resource.h"


#define IOCTL_RTMOUSE_GET_STATUS      0x00222004UL
#define IOCTL_RTMOUSE_USER_ENABLE     0x00222014UL
#define IOCTL_RTMOUSE_USER_DISABLE    0x00222018UL
#define IOCTL_RTMOUSE_GET_VERSION      0x0022201CUL


#define RTMOUSE_PARAMETERS_KEY       \
    "SYSTEM\\CurrentControlSet\\Services\\rtmouse\\Parameters"

#define RTMOUSE_ENABLED_VALUE        "Enabled"


typedef struct _RTMOUSE_VERSION_INFO {
    DWORD Size;
    DWORD Major;
    DWORD Minor;
    DWORD Patch;
    DWORD Build;
} RTMOUSE_VERSION_INFO;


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


static HINSTANCE g_hInstance;


/*
 * Keep DllMain intentionally small.  NT's Control Panel loads the .cpl
 * as a normal Win32 DLL.
 */
BOOL WINAPI
DllMain(
    HINSTANCE Instance,
    DWORD Reason,
    LPVOID Reserved
    )
{
    UNREFERENCED_PARAMETER(Reserved);

    if (Reason == DLL_PROCESS_ATTACH) {
        g_hInstance = Instance;
    }

    return TRUE;
}


static HANDLE
RtMouseOpen(
    VOID
    )
{
    return CreateFile(
        "\\\\.\\RetroMouse",
        GENERIC_READ | GENERIC_WRITE,
        0,
        NULL,
        OPEN_EXISTING,
        0,
        NULL
        );
}


static BOOL
RtMouseGetStatus(
    HANDLE Device,
    RTMOUSE_STATUS *Status
    )
{
    DWORD BytesReturned;

    ZeroMemory(
        Status,
        sizeof(*Status)
        );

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
RtMouseGetVersion(
    HANDLE Device,
    RTMOUSE_VERSION_INFO *Version
    )
{
    DWORD BytesReturned;

    ZeroMemory(
        Version,
        sizeof(*Version)
        );

    return DeviceIoControl(
        Device,
        IOCTL_RTMOUSE_GET_VERSION,
        NULL,
        0,
        Version,
        sizeof(*Version),
        &BytesReturned,
        NULL
        ) &&
        BytesReturned >= sizeof(*Version) &&
        Version->Size >= sizeof(*Version);
}


static VOID
RtMouseUpdateVersionText(
    HWND Dialog,
    HANDLE Device
    )
{
    RTMOUSE_VERSION_INFO Version;
    CHAR Text[80];

    if (RtMouseGetVersion(
            Device,
            &Version
            )) {

        if (Version.Patch != 0 || Version.Build != 0) {

            wsprintf(
                Text,
                "Driver v%lu.%lu.%lu.%lu",
                Version.Major,
                Version.Minor,
                Version.Patch,
                Version.Build
                );

        } else {

            wsprintf(
                Text,
                "Driver v%lu.%lu",
                Version.Major,
                Version.Minor
                );
        }

    } else {

        lstrcpy(
            Text,
            "Driver version unavailable"
            );
    }

    SetDlgItemText(
        Dialog,
        IDC_RTMOUSE_VERSION,
        Text
        );
}


static BOOL
RtMouseSetEnabled(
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

    return DeviceIoControl(
        Device,
        IoctlCode,
        NULL,
        0,
        NULL,
        0,
        &BytesReturned,
        NULL
        );
}


/*
 * Persist the user preference separately from the runtime IOCTL.
 *
 * This keeps temporary runtime mode changes (for example a future DOS
 * fullscreen fallback) from ever changing the user's saved preference.
 */
static BOOL
RtMouseSaveEnabled(
    BOOL Enabled
    )
{
    HKEY Key;
    DWORD Disposition;
    DWORD Value;
    LONG Result;

    Result =
        RegCreateKeyEx(
            HKEY_LOCAL_MACHINE,
            RTMOUSE_PARAMETERS_KEY,
            0,
            NULL,
            REG_OPTION_NON_VOLATILE,
            KEY_SET_VALUE,
            NULL,
            &Key,
            &Disposition
            );

    if (Result != ERROR_SUCCESS) {
        return FALSE;
    }

    Value =
        Enabled ? 1 : 0;

    Result =
        RegSetValueEx(
            Key,
            RTMOUSE_ENABLED_VALUE,
            0,
            REG_DWORD,
            (const BYTE *)&Value,
            sizeof(Value)
            );

    RegCloseKey(
        Key
        );

    return Result == ERROR_SUCCESS;
}


static VOID
RtMouseUpdateStatusText(
    HWND Dialog,
    const RTMOUSE_STATUS *Status
    )
{
    LPCSTR Text;

    if (!Status->UserEnabled) {

        Text = "Current input: standard PS/2 mouse";

    } else if (Status->RelativeMode) {

        Text = "Current input: RetroMouse relative";

    } else if (Status->AbsoluteEnabled) {

        Text = "Current input: RetroMouse absolute";

    } else {

        Text = "Current input: RetroMouse enabled, waiting";
    }

    SetDlgItemText(
        Dialog,
        IDC_RTMOUSE_STATUS,
        Text
        );
}


static BOOL
RtMouseInitializeDialog(
    HWND Dialog
    )
{
    HANDLE Device;
    RTMOUSE_STATUS Status;

    Device = RtMouseOpen();

    if (Device == INVALID_HANDLE_VALUE) {

        MessageBox(
            Dialog,
            "The RetroMouse driver could not be opened.",
            "RetroMouse",
            MB_OK | MB_ICONEXCLAMATION
            );

        return FALSE;
    }

    if (!RtMouseGetStatus(
            Device,
            &Status
            )) {

        CloseHandle(
            Device
            );

        MessageBox(
            Dialog,
            "The RetroMouse driver did not return its status.",
            "RetroMouse",
            MB_OK | MB_ICONEXCLAMATION
            );

        return FALSE;
    }

    RtMouseUpdateVersionText(
        Dialog,
        Device
        );

    CloseHandle(
        Device
        );

    CheckDlgButton(
        Dialog,
        IDC_RTMOUSE_ENABLED,
        Status.UserEnabled ?
            1 :
            0
        );

    RtMouseUpdateStatusText(
        Dialog,
        &Status
        );

    return TRUE;
}


static BOOL
RtMouseApplyDialog(
    HWND Dialog
    )
{
    HANDLE Device;
    RTMOUSE_STATUS Status;
    BOOL Enabled;

    Enabled =
        IsDlgButtonChecked(
            Dialog,
            IDC_RTMOUSE_ENABLED
            ) != 0;

    Device = RtMouseOpen();

    if (Device == INVALID_HANDLE_VALUE) {

        MessageBox(
            Dialog,
            "The RetroMouse driver could not be opened.",
            "RetroMouse",
            MB_OK | MB_ICONEXCLAMATION
            );

        return FALSE;
    }

    if (!RtMouseSetEnabled(
            Device,
            Enabled
            )) {

        CloseHandle(
            Device
            );

        MessageBox(
            Dialog,
            Enabled ?
                "RetroMouse could not be enabled." :
                "RetroMouse could not be disabled.",
            "RetroMouse",
            MB_OK | MB_ICONEXCLAMATION
            );

        return FALSE;
    }

    /*
     * Apply the runtime change first.  Only after the driver accepted it
     * do we persist the preference for the next boot.
     */
    if (!RtMouseSaveEnabled(
            Enabled
            )) {

        /*
         * The requested mode is already active for this Windows session.
         * Warn rather than undoing the successful runtime change.
         */
        if (RtMouseGetStatus(
                Device,
                &Status
                )) {

            RtMouseUpdateStatusText(
                Dialog,
                &Status
                );
        }

        CloseHandle(
            Device
            );

        MessageBox(
            Dialog,
            "RetroMouse was changed for this Windows session, "
            "but the setting could not be saved to the registry. "
            "The previous setting may return after reboot.",
            "RetroMouse",
            MB_OK | MB_ICONEXCLAMATION
            );

        return TRUE;
    }

    /*
     * Read the state back instead of assuming that the command worked
     * exactly as requested.  This also updates the mode text.
     */
    if (RtMouseGetStatus(
            Device,
            &Status
            )) {

        RtMouseUpdateStatusText(
            Dialog,
            &Status
            );
    }

    CloseHandle(
        Device
        );

    return TRUE;
}


static BOOL CALLBACK
RtMouseDialogProc(
    HWND Dialog,
    UINT Message,
    WPARAM wParam,
    LPARAM lParam
    )
{
    UNREFERENCED_PARAMETER(lParam);

    switch (Message) {

    case WM_INITDIALOG:

        if (!RtMouseInitializeDialog(
                Dialog
                )) {

            EndDialog(
                Dialog,
                IDCANCEL
                );
        }

        return TRUE;


    case WM_COMMAND:

        switch (LOWORD(wParam)) {

        case IDOK:

            if (RtMouseApplyDialog(
                    Dialog
                    )) {

                EndDialog(
                    Dialog,
                    IDOK
                    );
            }

            return TRUE;


        case IDCANCEL:

            EndDialog(
                Dialog,
                IDCANCEL
                );

            return TRUE;
        }

        break;
    }

    return FALSE;
}


LONG CALLBACK
CPlApplet(
    HWND hwndCPl,
    UINT uMsg,
    LPARAM lParam1,
    LPARAM lParam2
    )
{
    UNREFERENCED_PARAMETER(lParam1);

    switch (uMsg) {

    case CPL_INIT:

        return TRUE;


    case CPL_GETCOUNT:

        return 1;


    case CPL_INQUIRE:
    {
        CPLINFO *Info;

        Info =
            (CPLINFO *)lParam2;

        /*
         * We provide the visible metadata through CPL_NEWINQUIRE.
         * Leave these resource IDs unused.
         */
        Info->idIcon = 0;
        Info->idName = 0;
        Info->idInfo = 0;
        Info->lData = 0;

        return 0;
    }


    case CPL_NEWINQUIRE:
    {
        NEWCPLINFO *Info;

        Info =
            (NEWCPLINFO *)lParam2;

        ZeroMemory(
            Info,
            sizeof(*Info)
            );

        Info->dwSize =
            sizeof(*Info);

        Info->hIcon =
            LoadIcon(
                g_hInstance,
                MAKEINTRESOURCE(IDI_RTMOUSE)
                );

        lstrcpy(
            Info->szName,
            "RetroMouse"
            );

        lstrcpy(
            Info->szInfo,
            "Enable or disable RetroMouse integration."
            );

        return 0;
    }


    case CPL_DBLCLK:

        DialogBoxParam(
            g_hInstance,
            MAKEINTRESOURCE(IDD_RTMOUSE),
            hwndCPl,
            RtMouseDialogProc,
            0
            );

        return 0;


    case CPL_STOP:
    case CPL_EXIT:

        return 0;
    }

    return 0;
}
