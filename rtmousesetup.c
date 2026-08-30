#include <windows.h>
#include <winsvc.h>

#include "setup_resource.h"

#define RTMOUSE_SERVICE_NAME        "rtmouse"
#define RTMOUSE_DISPLAY_NAME        "RetroMouse"
#define RTMOUSE_LOAD_GROUP          "Keyboard Port"
#define RTMOUSE_DRIVER_IMAGE        "\\SystemRoot\\System32\\drivers\\rtmouse.sys"
#define RTMOUSE_PARAMETERS_KEY      "SYSTEM\\CurrentControlSet\\Services\\rtmouse\\Parameters"
#define RTMOUSE_ENABLED_VALUE       "Enabled"

static HINSTANCE g_hInstance;


static void
RtSetupCenterWindow(
    HWND Window
    )
{
    RECT Rect;
    INT Width;
    INT Height;
    INT X;
    INT Y;

    if (!GetWindowRect(
            Window,
            &Rect
            )) {

        return;
    }

    Width =
        Rect.right - Rect.left;

    Height =
        Rect.bottom - Rect.top;

    X =
        (GetSystemMetrics(SM_CXSCREEN) - Width) / 2;

    Y =
        (GetSystemMetrics(SM_CYSCREEN) - Height) / 2;

    if (X < 0) {
        X = 0;
    }

    if (Y < 0) {
        Y = 0;
    }

    SetWindowPos(
        Window,
        NULL,
        X,
        Y,
        0,
        0,
        SWP_NOSIZE |
        SWP_NOZORDER |
        SWP_NOACTIVATE
        );
}


static void
RtSetupShowError(
    HWND Window,
    LPCSTR Operation,
    DWORD Error
    );


static BOOL
RtSetupRestartWindows(
    HWND Window
    )
{
    HANDLE Token;
    TOKEN_PRIVILEGES Privileges;
    LUID Luid;
    DWORD Error;

    Token = NULL;

    if (!OpenProcessToken(
            GetCurrentProcess(),
            TOKEN_ADJUST_PRIVILEGES | TOKEN_QUERY,
            &Token
            )) {

        RtSetupShowError(
            Window,
            "Windows could not be restarted.",
            GetLastError()
            );

        return FALSE;
    }

    if (!LookupPrivilegeValue(
            NULL,
            SE_SHUTDOWN_NAME,
            &Luid
            )) {

        Error = GetLastError();
        CloseHandle(Token);

        RtSetupShowError(
            Window,
            "Windows could not be restarted.",
            Error
            );

        return FALSE;
    }

    Privileges.PrivilegeCount = 1;
    Privileges.Privileges[0].Luid = Luid;
    Privileges.Privileges[0].Attributes = SE_PRIVILEGE_ENABLED;

    SetLastError(ERROR_SUCCESS);

    if (!AdjustTokenPrivileges(
            Token,
            FALSE,
            &Privileges,
            0,
            NULL,
            NULL
            ) ||
        GetLastError() == ERROR_NOT_ALL_ASSIGNED) {

        Error = GetLastError();

        if (Error == ERROR_SUCCESS) {
            Error = ERROR_PRIVILEGE_NOT_HELD;
        }

        CloseHandle(Token);

        RtSetupShowError(
            Window,
            "Windows could not be restarted.",
            Error
            );

        return FALSE;
    }

    CloseHandle(Token);

    if (!ExitWindowsEx(
            EWX_REBOOT,
            0
            )) {

        RtSetupShowError(
            Window,
            "Windows could not be restarted.",
            GetLastError()
            );

        return FALSE;
    }

    return TRUE;
}


static void
RtSetupOfferRestart(
    HWND Window,
    LPCSTR Message
    )
{
    INT Answer;

    Answer =
        MessageBox(
            Window,
            Message,
            "RetroMouse Setup",
            MB_YESNO |
            MB_ICONQUESTION |
            MB_DEFBUTTON2
            );

    if (Answer == IDYES) {
        RtSetupRestartWindows(Window);
    }
}


static void
RtSetupShowError(
    HWND Window,
    LPCSTR Operation,
    DWORD Error
    )
{
    CHAR Message[512];
    CHAR SystemMessage[320];
    DWORD Length;

    SystemMessage[0] = '\0';

    Length =
        FormatMessage(
            FORMAT_MESSAGE_FROM_SYSTEM |
            FORMAT_MESSAGE_IGNORE_INSERTS,
            NULL,
            Error,
            0,
            SystemMessage,
            sizeof(SystemMessage),
            NULL
            );

    if (Length != 0) {

        wsprintf(
            Message,
            "%s\r\n\r\nError %lu: %s",
            Operation,
            Error,
            SystemMessage
            );

    } else {

        wsprintf(
            Message,
            "%s\r\n\r\nError %lu.",
            Operation,
            Error
            );
    }

    MessageBox(
        Window,
        Message,
        "RetroMouse Setup",
        MB_OK | MB_ICONEXCLAMATION
        );
}


static BOOL
RtSetupBuildDestinationPath(
    LPCSTR RelativePath,
    LPSTR Path
    )
{
    UINT Length;

    Length =
        GetSystemDirectory(
            Path,
            MAX_PATH
            );

    if (Length == 0 || Length >= MAX_PATH) {
        return FALSE;
    }

    if ((DWORD)(lstrlen(Path) + 1 + lstrlen(RelativePath) + 1) > MAX_PATH) {
        return FALSE;
    }

    lstrcat(
        Path,
        "\\"
        );

    lstrcat(
        Path,
        RelativePath
        );

    return TRUE;
}


static BOOL
RtSetupFileExists(
    LPCSTR Path
    )
{
    DWORD Attributes;

    Attributes =
        GetFileAttributes(
            Path
            );

    return Attributes != 0xFFFFFFFFUL &&
           !(Attributes & FILE_ATTRIBUTE_DIRECTORY);
}


static BOOL
RtSetupWriteBufferToFile(
    LPCSTR Path,
    LPCVOID Buffer,
    DWORD Size
    )
{
    HANDLE File;
    const BYTE *Current;
    DWORD Remaining;
    DWORD Written;
    DWORD Error;

    File =
        CreateFile(
            Path,
            GENERIC_WRITE,
            0,
            NULL,
            CREATE_ALWAYS,
            FILE_ATTRIBUTE_NORMAL,
            NULL
            );

    if (File == INVALID_HANDLE_VALUE) {
        return FALSE;
    }

    Current =
        (const BYTE *)Buffer;

    Remaining =
        Size;

    while (Remaining != 0) {

        Written = 0;

        if (!WriteFile(
                File,
                Current,
                Remaining,
                &Written,
                NULL
                )) {

            Error = GetLastError();
            CloseHandle(File);
            DeleteFile(Path);
            SetLastError(Error);
            return FALSE;
        }

        if (Written == 0) {

            CloseHandle(File);
            DeleteFile(Path);
            SetLastError(ERROR_WRITE_FAULT);
            return FALSE;
        }

        Current += Written;
        Remaining -= Written;
    }

    if (!CloseHandle(File)) {
        return FALSE;
    }

    return TRUE;
}


static BOOL
RtSetupGetResourceData(
    WORD ResourceId,
    LPCVOID *Buffer,
    DWORD *Size
    )
{
    HRSRC ResourceInfo;
    HGLOBAL ResourceData;
    LPVOID ResourceBuffer;
    DWORD ResourceSize;

    ResourceInfo =
        FindResource(
            g_hInstance,
            MAKEINTRESOURCE(ResourceId),
            RT_RCDATA
            );

    if (ResourceInfo == NULL) {
        return FALSE;
    }

    ResourceSize =
        SizeofResource(
            g_hInstance,
            ResourceInfo
            );

    if (ResourceSize == 0) {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }

    ResourceData =
        LoadResource(
            g_hInstance,
            ResourceInfo
            );

    if (ResourceData == NULL) {
        return FALSE;
    }

    ResourceBuffer =
        LockResource(
            ResourceData
            );

    if (ResourceBuffer == NULL) {
        SetLastError(ERROR_INVALID_DATA);
        return FALSE;
    }

    *Buffer = ResourceBuffer;
    *Size = ResourceSize;

    return TRUE;
}


static BOOL
RtSetupInstallResource(
    WORD ResourceId,
    LPCSTR Destination,
    BOOL *Deferred
    )
{
    LPCVOID Buffer;
    DWORD Size;
    DWORD Error;
    CHAR StagedPath[MAX_PATH];

    *Deferred = FALSE;

    if (!RtSetupGetResourceData(
            ResourceId,
            &Buffer,
            &Size
            )) {

        return FALSE;
    }

    if (RtSetupWriteBufferToFile(
            Destination,
            Buffer,
            Size
            )) {

        return TRUE;
    }

    Error = GetLastError();

    if (Error != ERROR_SHARING_VIOLATION &&
        Error != ERROR_ACCESS_DENIED) {

        SetLastError(Error);
        return FALSE;
    }

    if ((DWORD)(lstrlen(Destination) + 5) > MAX_PATH) {

        SetLastError(ERROR_BUFFER_OVERFLOW);
        return FALSE;
    }

    lstrcpy(
        StagedPath,
        Destination
        );

    lstrcat(
        StagedPath,
        ".new"
        );

    DeleteFile(
        StagedPath
        );

    if (!RtSetupWriteBufferToFile(
            StagedPath,
            Buffer,
            Size
            )) {

        return FALSE;
    }

    if (!MoveFileEx(
            StagedPath,
            Destination,
            MOVEFILE_DELAY_UNTIL_REBOOT |
            MOVEFILE_REPLACE_EXISTING
            )) {

        Error = GetLastError();

        DeleteFile(
            StagedPath
            );

        SetLastError(
            Error
            );

        return FALSE;
    }

    *Deferred = TRUE;

    return TRUE;
}


static BOOL
RtSetupConfigureService(
    SC_HANDLE Scm
    )
{
    SC_HANDLE Service;
    DWORD Error;

    Service =
        CreateService(
            Scm,
            RTMOUSE_SERVICE_NAME,
            RTMOUSE_DISPLAY_NAME,
            SERVICE_CHANGE_CONFIG |
            SERVICE_QUERY_STATUS |
            DELETE,
            SERVICE_KERNEL_DRIVER,
            SERVICE_SYSTEM_START,
            SERVICE_ERROR_NORMAL,
            RTMOUSE_DRIVER_IMAGE,
            RTMOUSE_LOAD_GROUP,
            NULL,
            NULL,
            NULL,
            NULL
            );

    if (Service != NULL) {

        CloseServiceHandle(
            Service
            );

        return TRUE;
    }

    Error =
        GetLastError();

    if (Error != ERROR_SERVICE_EXISTS) {

        SetLastError(
            Error
            );

        return FALSE;
    }

    Service =
        OpenService(
            Scm,
            RTMOUSE_SERVICE_NAME,
            SERVICE_CHANGE_CONFIG |
            SERVICE_QUERY_STATUS |
            DELETE
            );

    if (Service == NULL) {
        return FALSE;
    }

    if (!ChangeServiceConfig(
            Service,
            SERVICE_KERNEL_DRIVER,
            SERVICE_SYSTEM_START,
            SERVICE_ERROR_NORMAL,
            RTMOUSE_DRIVER_IMAGE,
            RTMOUSE_LOAD_GROUP,
            NULL,
            NULL,
            NULL,
            NULL,
            RTMOUSE_DISPLAY_NAME
            )) {

        Error =
            GetLastError();

        CloseServiceHandle(
            Service
            );

        SetLastError(
            Error
            );

        return FALSE;
    }

    CloseServiceHandle(
        Service
        );

    return TRUE;
}


static BOOL
RtSetupInitializeParameters(
    void
    )
{
    HKEY Key;
    DWORD Disposition;
    DWORD Type;
    DWORD Value;
    DWORD Size;
    LONG Result;

    Result =
        RegCreateKeyEx(
            HKEY_LOCAL_MACHINE,
            RTMOUSE_PARAMETERS_KEY,
            0,
            NULL,
            REG_OPTION_NON_VOLATILE,
            KEY_QUERY_VALUE | KEY_SET_VALUE,
            NULL,
            &Key,
            &Disposition
            );

    if (Result != ERROR_SUCCESS) {

        SetLastError(
            (DWORD)Result
            );

        return FALSE;
    }

    Type = 0;
    Value = 0;
    Size = sizeof(Value);

    Result =
        RegQueryValueEx(
            Key,
            RTMOUSE_ENABLED_VALUE,
            NULL,
            &Type,
            (LPBYTE)&Value,
            &Size
            );

    if (Result == ERROR_SUCCESS &&
        Type == REG_DWORD &&
        Size == sizeof(Value)) {

        RegCloseKey(
            Key
            );

        return TRUE;
    }

    Value = 1;

    Result =
        RegSetValueEx(
            Key,
            RTMOUSE_ENABLED_VALUE,
            0,
            REG_DWORD,
            (CONST BYTE *)&Value,
            sizeof(Value)
            );

    RegCloseKey(
        Key
        );

    if (Result != ERROR_SUCCESS) {

        SetLastError(
            (DWORD)Result
            );

        return FALSE;
    }

    return TRUE;
}


static BOOL
RtSetupIsInstalled(
    void
    )
{
    SC_HANDLE Scm;
    SC_HANDLE Service;
    BOOL Installed;

    Installed = FALSE;

    Scm =
        OpenSCManager(
            NULL,
            NULL,
            SC_MANAGER_CONNECT
            );

    if (Scm == NULL) {
        return FALSE;
    }

    Service =
        OpenService(
            Scm,
            RTMOUSE_SERVICE_NAME,
            SERVICE_QUERY_STATUS
            );

    if (Service != NULL) {

        Installed = TRUE;

        CloseServiceHandle(
            Service
            );
    }

    CloseServiceHandle(
        Scm
        );

    return Installed;
}


static void
RtSetupRefreshDialog(
    HWND Dialog
    )
{
    BOOL Installed;

    Installed =
        RtSetupIsInstalled();

    if (Installed) {

        SetDlgItemText(
            Dialog,
            IDC_SETUP_STATUS,
            "RetroMouse is installed. Install will refresh the files and configuration."
            );

        SetDlgItemText(
            Dialog,
            IDC_INSTALL,
            "Update"
            );

        EnableWindow(
            GetDlgItem(Dialog, IDC_UNINSTALL),
            TRUE
            );

    } else {

        SetDlgItemText(
            Dialog,
            IDC_SETUP_STATUS,
            "RetroMouse is not installed."
            );

        SetDlgItemText(
            Dialog,
            IDC_INSTALL,
            "Install"
            );

        EnableWindow(
            GetDlgItem(Dialog, IDC_UNINSTALL),
            FALSE
            );
    }
}


static BOOL
RtSetupInstall(
    HWND Dialog
    )
{
    CHAR DestinationSys[MAX_PATH];
    CHAR DestinationCpl[MAX_PATH];
    BOOL DeferredSys;
    BOOL DeferredCpl;
    SC_HANDLE Scm;
    DWORD Error;

    if (!RtSetupBuildDestinationPath(
            "drivers\\rtmouse.sys",
            DestinationSys
            ) ||
        !RtSetupBuildDestinationPath(
            "rtmouse.cpl",
            DestinationCpl
            )) {

        MessageBox(
            Dialog,
            "RetroMouse Setup could not build the installation paths.",
            "RetroMouse Setup",
            MB_OK | MB_ICONEXCLAMATION
            );

        return FALSE;
    }

    Scm =
        OpenSCManager(
            NULL,
            NULL,
            SC_MANAGER_CONNECT |
            SC_MANAGER_CREATE_SERVICE
            );

    if (Scm == NULL) {

        RtSetupShowError(
            Dialog,
            "The Service Control Manager could not be opened. Run Setup from an Administrator account.",
            GetLastError()
            );

        return FALSE;
    }

    DeferredSys = FALSE;
    DeferredCpl = FALSE;

    if (!RtSetupInstallResource(
            IDR_RTMOUSE_SYS,
            DestinationSys,
            &DeferredSys
            )) {

        Error = GetLastError();
        CloseServiceHandle(Scm);

        RtSetupShowError(
            Dialog,
            "RTMOUSE.SYS could not be installed.",
            Error
            );

        return FALSE;
    }

    if (!RtSetupInstallResource(
            IDR_RTMOUSE_CPL,
            DestinationCpl,
            &DeferredCpl
            )) {

        Error = GetLastError();
        CloseServiceHandle(Scm);

        RtSetupShowError(
            Dialog,
            "RTMOUSE.CPL could not be installed.",
            Error
            );

        return FALSE;
    }

    if (!RtSetupConfigureService(
            Scm
            )) {

        Error = GetLastError();
        CloseServiceHandle(Scm);

        RtSetupShowError(
            Dialog,
            "The RetroMouse driver service could not be configured.",
            Error
            );

        return FALSE;
    }

    CloseServiceHandle(
        Scm
        );

    if (!RtSetupInitializeParameters()) {

        RtSetupShowError(
            Dialog,
            "RetroMouse was installed, but its configuration could not be initialized.",
            GetLastError()
            );

        return FALSE;
    }

    if (DeferredSys || DeferredCpl) {

        RtSetupOfferRestart(
            Dialog,
            "RetroMouse has been updated. Some files are in use and will be replaced when Windows restarts.\r\n\r\nRestart Windows now?"
            );

    } else {

        RtSetupOfferRestart(
            Dialog,
            "RetroMouse has been installed successfully.\r\n\r\nRestart Windows now to activate the driver?"
            );
    }

    RtSetupRefreshDialog(
        Dialog
        );

    return TRUE;
}


static BOOL
RtSetupDeleteFile(
    LPCSTR Path,
    BOOL *Deferred
    )
{
    DWORD Error;

    *Deferred = FALSE;

    if (!RtSetupFileExists(Path)) {
        return TRUE;
    }

    if (DeleteFile(Path)) {
        return TRUE;
    }

    Error =
        GetLastError();

    if (Error != ERROR_SHARING_VIOLATION &&
        Error != ERROR_ACCESS_DENIED) {

        SetLastError(
            Error
            );

        return FALSE;
    }

    if (!MoveFileEx(
            Path,
            NULL,
            MOVEFILE_DELAY_UNTIL_REBOOT
            )) {

        return FALSE;
    }

    *Deferred = TRUE;

    return TRUE;
}


static BOOL
RtSetupUninstall(
    HWND Dialog
    )
{
    SC_HANDLE Scm;
    SC_HANDLE Service;
    CHAR DestinationSys[MAX_PATH];
    CHAR DestinationCpl[MAX_PATH];
    BOOL DeferredSys;
    BOOL DeferredCpl;
    DWORD Error;
    INT Answer;

    Answer =
        MessageBox(
            Dialog,
            "Remove RetroMouse from this computer?",
            "RetroMouse Setup",
            MB_YESNO | MB_ICONQUESTION
            );

    if (Answer != IDYES) {
        return FALSE;
    }

    if (!RtSetupBuildDestinationPath(
            "drivers\\rtmouse.sys",
            DestinationSys
            ) ||
        !RtSetupBuildDestinationPath(
            "rtmouse.cpl",
            DestinationCpl
            )) {

        MessageBox(
            Dialog,
            "RetroMouse Setup could not build the uninstall paths.",
            "RetroMouse Setup",
            MB_OK | MB_ICONEXCLAMATION
            );

        return FALSE;
    }

    Scm =
        OpenSCManager(
            NULL,
            NULL,
            SC_MANAGER_CONNECT
            );

    if (Scm == NULL) {

        RtSetupShowError(
            Dialog,
            "The Service Control Manager could not be opened. Run Setup from an Administrator account.",
            GetLastError()
            );

        return FALSE;
    }

    Service =
        OpenService(
            Scm,
            RTMOUSE_SERVICE_NAME,
            SERVICE_CHANGE_CONFIG |
            DELETE
            );

    if (Service != NULL) {

        /*
         * The driver deliberately cannot unload once connected to Mouclass.
         * Disable it first so that a service marked for deletion cannot be
         * loaded again during the next boot.
         */
        if (!ChangeServiceConfig(
                Service,
                SERVICE_KERNEL_DRIVER,
                SERVICE_DISABLED,
                SERVICE_ERROR_NORMAL,
                RTMOUSE_DRIVER_IMAGE,
                RTMOUSE_LOAD_GROUP,
                NULL,
                NULL,
                NULL,
                NULL,
                RTMOUSE_DISPLAY_NAME
                )) {

            Error = GetLastError();

            CloseServiceHandle(Service);
            CloseServiceHandle(Scm);

            RtSetupShowError(
                Dialog,
                "The RetroMouse driver service could not be disabled.",
                Error
                );

            return FALSE;
        }

        if (!DeleteService(
                Service
                )) {

            Error = GetLastError();

            CloseServiceHandle(Service);
            CloseServiceHandle(Scm);

            RtSetupShowError(
                Dialog,
                "The RetroMouse driver service could not be removed.",
                Error
                );

            return FALSE;
        }

        CloseServiceHandle(
            Service
            );

    } else if (GetLastError() != ERROR_SERVICE_DOES_NOT_EXIST) {

        Error = GetLastError();
        CloseServiceHandle(Scm);

        RtSetupShowError(
            Dialog,
            "The RetroMouse driver service could not be opened.",
            Error
            );

        return FALSE;
    }

    CloseServiceHandle(
        Scm
        );

    DeferredSys = FALSE;
    DeferredCpl = FALSE;

    if (!RtSetupDeleteFile(
            DestinationCpl,
            &DeferredCpl
            )) {

        RtSetupShowError(
            Dialog,
            "RTMOUSE.CPL could not be removed.",
            GetLastError()
            );

        return FALSE;
    }

    if (!RtSetupDeleteFile(
            DestinationSys,
            &DeferredSys
            )) {

        RtSetupShowError(
            Dialog,
            "RTMOUSE.SYS could not be removed.",
            GetLastError()
            );

        return FALSE;
    }

    RtSetupOfferRestart(
        Dialog,
        "RetroMouse has been removed.\r\n\r\nRestart Windows now to complete the uninstall?"
        );

    RtSetupRefreshDialog(
        Dialog
        );

    return TRUE;
}


static BOOL CALLBACK
RtSetupDialogProc(
    HWND Dialog,
    UINT Message,
    WPARAM wParam,
    LPARAM lParam
    )
{
    UNREFERENCED_PARAMETER(lParam);

    switch (Message) {

        case WM_INITDIALOG:

            RtSetupCenterWindow(
                Dialog
                );

            RtSetupRefreshDialog(
                Dialog
                );

            return TRUE;

        case WM_COMMAND:

            switch (LOWORD(wParam)) {

                case IDC_INSTALL:

                    EnableWindow(
                        GetDlgItem(Dialog, IDC_INSTALL),
                        FALSE
                        );

                    EnableWindow(
                        GetDlgItem(Dialog, IDC_UNINSTALL),
                        FALSE
                        );

                    RtSetupInstall(
                        Dialog
                        );

                    RtSetupRefreshDialog(
                        Dialog
                        );

                    EnableWindow(
                        GetDlgItem(Dialog, IDC_INSTALL),
                        TRUE
                        );

                    return TRUE;

                case IDC_UNINSTALL:

                    EnableWindow(
                        GetDlgItem(Dialog, IDC_INSTALL),
                        FALSE
                        );

                    EnableWindow(
                        GetDlgItem(Dialog, IDC_UNINSTALL),
                        FALSE
                        );

                    RtSetupUninstall(
                        Dialog
                        );

                    RtSetupRefreshDialog(
                        Dialog
                        );

                    EnableWindow(
                        GetDlgItem(Dialog, IDC_INSTALL),
                        TRUE
                        );

                    return TRUE;

                case IDCANCEL:

                    EndDialog(
                        Dialog,
                        0
                        );

                    return TRUE;
            }

            break;

        case WM_CLOSE:

            EndDialog(
                Dialog,
                0
                );

            return TRUE;
    }

    return FALSE;
}


int WINAPI
WinMain(
    HINSTANCE Instance,
    HINSTANCE PreviousInstance,
    LPSTR CommandLine,
    int ShowCommand
    )
{
    UNREFERENCED_PARAMETER(PreviousInstance);
    UNREFERENCED_PARAMETER(CommandLine);
    UNREFERENCED_PARAMETER(ShowCommand);

    g_hInstance = Instance;

    DialogBox(
        Instance,
        MAKEINTRESOURCE(IDD_SETUP),
        NULL,
        RtSetupDialogProc
        );

    return 0;
}
