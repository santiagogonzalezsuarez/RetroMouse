#include <ntddk.h>
#include "version.h"

/*
 * NT 3.x DDK compatibility.
 *
 * IoSkipCurrentIrpStackLocation was added as a public DDK macro later.
 * The underlying IRP layout already exists in NT 3.x, so reproduce the
 * operation locally instead of emitting a reference to a nonexistent
 * kernel export.
 */
static VOID
RtMouseSkipCurrentIrpStackLocation(
    IN PIRP Irp
    )
{
    Irp->CurrentLocation++;
    Irp->Tail.Overlay.CurrentStackLocation++;
}


/*
 * Mouse class/port interface definitions required by RetroMouse.
 *
 * Kept locally for compatibility with the NT 3.x build environment.
 */
typedef struct _CONNECT_DATA {
    IN PDEVICE_OBJECT ClassDeviceObject;
    IN PVOID ClassService;
} CONNECT_DATA, *PCONNECT_DATA;

#define IOCTL_INTERNAL_MOUSE_CONNECT \
    CTL_CODE(FILE_DEVICE_MOUSE, 0x0080, METHOD_NEITHER, FILE_ANY_ACCESS)

#define IOCTL_INTERNAL_MOUSE_DISCONNECT \
    CTL_CODE(FILE_DEVICE_MOUSE, 0x0100, METHOD_NEITHER, FILE_ANY_ACCESS)

#define IOCTL_INTERNAL_MOUSE_ENABLE \
    CTL_CODE(FILE_DEVICE_MOUSE, 0x0200, METHOD_NEITHER, FILE_ANY_ACCESS)

#define IOCTL_INTERNAL_MOUSE_DISABLE \
    CTL_CODE(FILE_DEVICE_MOUSE, 0x0400, METHOD_NEITHER, FILE_ANY_ACCESS)


/*
 * Exact NT 3.x MOUSE_INPUT_DATA layout from NTDDMOU.H.
 *
 * Note that this old DDK has one ULONG Buttons field rather than the
 * later ButtonFlags/ButtonData union.
 */
typedef struct _RTMOUSE_INPUT_DATA {
    USHORT UnitId;
    USHORT Flags;
    ULONG Buttons;
    ULONG RawButtons;
    LONG LastX;
    LONG LastY;
    ULONG ExtraInformation;
} RTMOUSE_INPUT_DATA, *PRTMOUSE_INPUT_DATA;


/*
 * Exact NT 3.x MOUSE_ATTRIBUTES layout from NTDDMOU.H.
 */
typedef struct _RTMOUSE_ATTRIBUTES {
    USHORT MouseIdentifier;
    USHORT NumberOfButtons;
    USHORT SampleRate;
    ULONG InputDataQueueLength;
} RTMOUSE_ATTRIBUTES, *PRTMOUSE_ATTRIBUTES;


typedef VOID (*PRTMOUSE_CLASS_SERVICE)(
    PDEVICE_OBJECT DeviceObject,
    PRTMOUSE_INPUT_DATA InputDataStart,
    PRTMOUSE_INPUT_DATA InputDataEnd,
    PULONG InputDataConsumed
    );


/*
 * Public mouse IOCTL from NTDDMOU.H.
 *
 * Mouclass converts this to IRP_MJ_INTERNAL_DEVICE_CONTROL before
 * sending it to the pointer port driver.
 */
#define IOCTL_MOUSE_QUERY_ATTRIBUTES \
    CTL_CODE(FILE_DEVICE_MOUSE, 0, METHOD_BUFFERED, FILE_ANY_ACCESS)


/*
 * MOUSE_INPUT_DATA flags from NTDDMOU.H.
 */
#define MOUSE_MOVE_RELATIVE           0x0000
#define MOUSE_MOVE_ABSOLUTE           0x0001

#define MOUSE_LEFT_BUTTON_DOWN        0x0001UL
#define MOUSE_LEFT_BUTTON_UP          0x0002UL
#define MOUSE_RIGHT_BUTTON_DOWN       0x0004UL
#define MOUSE_RIGHT_BUTTON_UP         0x0008UL
#define MOUSE_MIDDLE_BUTTON_DOWN      0x0010UL
#define MOUSE_MIDDLE_BUTTON_UP        0x0020UL

#define MOUSE_I8042_HARDWARE          0x0002
#define MOUSE_Z_HARDWARE              0x0020


/*
 * RetroMouse is \Device\PointerPort1, therefore NT 3.x expects UnitId 1.
 */
#define RTMOUSE_UNIT_ID               1
#define RTMOUSE_NUMBER_OF_BUTTONS     3
#define RTMOUSE_SAMPLE_RATE           100
#define RTMOUSE_QUEUE_PACKETS         100
#define RTMOUSE_WHEEL_MAGIC           0x40010000UL

/*
 * Persistent user configuration.
 *
 * The service path passed to DriverEntry is:
 *
 *   \Registry\Machine\System\CurrentControlSet\Services\rtmouse
 *
 * User preferences live below its conventional Parameters subkey:
 *
 *   Parameters\Enabled = REG_DWORD 0/1
 *
 * If the key or value is absent, RetroMouse keeps its historical
 * default and starts enabled.
 */
#define RTMOUSE_PARAMETERS_SUFFIX      L"\\Parameters"
#define RTMOUSE_ENABLED_VALUE          L"Enabled"



/*
 * VMware backdoor / VMMouse protocol.
 */
#define VMPORT_MAGIC                  0x564D5868UL
#define VMPORT_PORT                   0x5658

#define VMMOUSE_DATA                  39
#define VMMOUSE_STATUS                40
#define VMMOUSE_COMMAND               41

#define VMMOUSE_READ_ID               0x45414552UL
#define VMMOUSE_DISABLE               0x000000F5UL
#define VMMOUSE_REQUEST_RELATIVE      0x4C455252UL
#define VMMOUSE_REQUEST_ABSOLUTE      0x53424152UL
#define VMMOUSE_VERSION               0x3442554AUL

#define VMMOUSE_RELATIVE_PACKET       0x00010000UL

#define VMMOUSE_LEFT_BUTTON           0x00000020UL
#define VMMOUSE_RIGHT_BUTTON          0x00000010UL
#define VMMOUSE_MIDDLE_BUTTON         0x00000008UL

#define VMMOUSE_BUTTON_MASK           \
    (VMMOUSE_LEFT_BUTTON |            \
     VMMOUSE_RIGHT_BUTTON |           \
     VMMOUSE_MIDDLE_BUTTON)


/*
 * User-mode diagnostic IOCTLs.
 *
 * RetroMouse starts VMMouse and pumps it from the PS/2 wake-driven DPC
 * in kernel mode.  User mode is not responsible for START/PUMP/STOP.
 */
#define IOCTL_RTMOUSE_GET_STATUS      0x00222004UL
#define IOCTL_RTMOUSE_TEST_MOVE       0x00222008UL
#define IOCTL_RTMOUSE_SET_ABSOLUTE    0x0022200CUL
#define IOCTL_RTMOUSE_SET_RELATIVE    0x00222010UL
#define IOCTL_RTMOUSE_USER_ENABLE     0x00222014UL
#define IOCTL_RTMOUSE_USER_DISABLE    0x00222018UL
#define IOCTL_RTMOUSE_GET_VERSION      0x0022201CUL


typedef struct _RTMOUSE_RAW_PACKET {
    ULONG Buttons;
    ULONG X;
    ULONG Y;
    ULONG Wheel;
} RTMOUSE_RAW_PACKET, *PRTMOUSE_RAW_PACKET;


typedef struct _RTMOUSE_VERSION_INFO {
    ULONG Size;
    ULONG Major;
    ULONG Minor;
    ULONG Patch;
    ULONG Build;
} RTMOUSE_VERSION_INFO, *PRTMOUSE_VERSION_INFO;


typedef struct _RTMOUSE_STATUS {
    /*
     * Compatibility prefix.
     *
     * These first 18 ULONG/LONG fields are the RetroMouse 0.1 ABI used
     * by the existing Control Panel applet.  Never reorder or remove them.
     */
    ULONG VmmouseDetected;
    ULONG MouclassConnected;
    ULONG PointerPortNumber;
    ULONG AbsoluteEnabled;

    ULONG LastVmmouseButtons;
    ULONG LastNtButtons;
    ULONG PreviousVmmouseButtons;

    ULONG LastVmmouseWheel;
    ULONG LastExtraInformation;
    ULONG WheelEventCount;

    /*
     * Legacy 0.1 polling fields.  RetroMouse 0.2 is event-driven, so the
     * driver reports these as zero/false but keeps them for ABI stability.
     */
    ULONG PollingActive;
    ULONG PollCount;
    ULONG PollErrorCount;

    LONG MouseEnableCount;
    ULONG EnableIoctlCount;
    ULONG DisableIoctlCount;

    ULONG RelativeMode;
    ULONG UserEnabled;

    /*
     * RetroMouse 0.2 event-driven diagnostics.
     */
    ULONG Ps2FilterAttached;
    ULONG Ps2WakePacketCount;
    ULONG EventDpcQueueCount;
    ULONG EventDpcRunCount;
    ULONG EventPumpPacketCount;
    ULONG EventPumpErrorCount;
} RTMOUSE_STATUS, *PRTMOUSE_STATUS;


typedef struct _RTMOUSE_DEVICE_EXTENSION {
    PDEVICE_OBJECT ClassDeviceObject;
    PVOID ClassService;

    BOOLEAN MouclassConnected;

    /*
     * VMMouse can run in absolute or relative mode.  Queue processing is
     * driven entirely by QEMU's PS/2 wake notification.
     */
    BOOLEAN VmmouseEnabled;
    BOOLEAN RelativeMode;
    volatile BOOLEAN RequestedRelativeMode;
    BOOLEAN HaveAbsolutePosition;

    /*
     * User-controlled integration switch.  TRUE means RetroMouse may
     * activate VMMouse; FALSE leaves the normal PS/2 path in charge.
     */
    BOOLEAN UserEnabled;

    ULONG PreviousButtons;

    LONG LastX;
    LONG LastY;

    ULONG LastVmmouseButtons;
    ULONG LastNtButtons;

    ULONG LastVmmouseWheel;
    ULONG LastExtraInformation;
    ULONG WheelEventCount;

    /*
     * Mirror the NT 3.x i8042 driver's MouseEnableCount semantics:
     * input is consumed only while this count is non-zero.
     */
    LONG MouseEnableCount;
    ULONG EnableIoctlCount;
    ULONG DisableIoctlCount;
    KSPIN_LOCK EnableSpinLock;

    KDPC TestDpc;
    RTMOUSE_INPUT_DATA TestPacket;

    /*
     * PointerPort0 provides the IRQ-driven wake signal used by QEMU
     * VMMouse.  The synthetic +1/0 movement is neutralized before the
     * original PS/2 buffer is forwarded to Mouclass.
     */
    BOOLEAN Ps2FilterAttached;

    /*
     * VMMouse queue pump driven exclusively by QEMU's fake PS/2 wake
     * packet.  RetroMouse 0.2 has no periodic polling timer.
     */
    KDPC VmmouseEventDpc;
    ULONG Ps2WakePacketCount;
    ULONG EventDpcQueueCount;
    ULONG EventDpcRunCount;
    ULONG EventPumpPacketCount;
    ULONG EventPumpErrorCount;

} RTMOUSE_DEVICE_EXTENSION, *PRTMOUSE_DEVICE_EXTENSION;


typedef struct _RTMOUSE_PS2_FILTER_EXTENSION {
    PDEVICE_OBJECT LowerDeviceObject;
    CONNECT_DATA UpperConnectData;
    PRTMOUSE_DEVICE_EXTENSION MainExtension;
} RTMOUSE_PS2_FILTER_EXTENSION, *PRTMOUSE_PS2_FILTER_EXTENSION;


static PDEVICE_OBJECT RtMouseDeviceObject = NULL;
static PDEVICE_OBJECT RtMousePs2FilterDeviceObject = NULL;
static BOOLEAN RtMouseVmmouseDetected = FALSE;


/*
 * Basic VMware backdoor call.
 */
static ULONG
RtMouseBackdoor(
    ULONG EbxValue,
    ULONG EcxValue
    )
{
    ULONG Result;

    __asm {
        push ebx

        mov eax, VMPORT_MAGIC
        mov ebx, EbxValue
        mov ecx, EcxValue
        mov edx, VMPORT_PORT

        in eax, dx

        mov Result, eax

        pop ebx
    }

    return Result;
}


/*
 * Discard 1..6 DWORDs from the VMMouse queue.
 */
static VOID
RtMouseDiscardData(
    ULONG Count
    )
{
    __asm {
        push ebx
        push esi
        push edi

        mov eax, VMPORT_MAGIC
        mov ebx, Count
        mov ecx, VMMOUSE_DATA
        mov edx, VMPORT_PORT

        in eax, dx

        pop edi
        pop esi
        pop ebx
    }
}


/*
 * Read exactly four DWORDs from the VMMouse queue.
 *
 * VMMouse packet:
 *
 *   EAX = buttons
 *   EBX = X
 *   ECX = Y
 *   EDX = wheel
 */
static VOID
RtMouseRead4(
    PULONG Value0,
    PULONG Value1,
    PULONG Value2,
    PULONG Value3
    )
{
    ULONG V0;
    ULONG V1;
    ULONG V2;
    ULONG V3;

    __asm {
        push ebx
        push esi
        push edi

        mov eax, VMPORT_MAGIC
        mov ebx, 4
        mov ecx, VMMOUSE_DATA
        mov edx, VMPORT_PORT

        in eax, dx

        mov V0, eax
        mov V1, ebx
        mov V2, ecx
        mov V3, edx

        pop edi
        pop esi
        pop ebx
    }

    *Value0 = V0;
    *Value1 = V1;
    *Value2 = V2;
    *Value3 = V3;
}


/*
 * Empty all data currently queued by VMMouse.
 */
static VOID
RtMouseDrainQueue(
    VOID
    )
{
    ULONG Status;
    ULONG Count;
    ULONG Chunk;

    for (;;) {

        Status = RtMouseBackdoor(
            0,
            VMMOUSE_STATUS
            );

        Count = Status & 0xFFFFUL;

        if (Count == 0) {
            break;
        }

        if (Count > 6) {
            Chunk = 6;
        } else {
            Chunk = Count;
        }

        RtMouseDiscardData(
            Chunk
            );
    }
}


/*
 * Detect VMMouse robustly.
 */
static BOOLEAN
RtMouseDetectVmmouse(
    VOID
    )
{
    ULONG Version;

    RtMouseBackdoor(
        VMMOUSE_DISABLE,
        VMMOUSE_COMMAND
        );

    RtMouseDrainQueue();

    RtMouseBackdoor(
        VMMOUSE_READ_ID,
        VMMOUSE_COMMAND
        );

    Version = RtMouseBackdoor(
        1,
        VMMOUSE_DATA
        );

    RtMouseBackdoor(
        VMMOUSE_DISABLE,
        VMMOUSE_COMMAND
        );

    RtMouseDrainQueue();

    return (Version == VMMOUSE_VERSION);
}


/*
 * Enable the VMMouse handler and request absolute coordinates.
 */
static BOOLEAN
RtMouseStartAbsoluteMode(
    VOID
    )
{
    ULONG Version;

    RtMouseBackdoor(
        VMMOUSE_DISABLE,
        VMMOUSE_COMMAND
        );

    RtMouseDrainQueue();

    RtMouseBackdoor(
        VMMOUSE_READ_ID,
        VMMOUSE_COMMAND
        );

    Version = RtMouseBackdoor(
        1,
        VMMOUSE_DATA
        );

    if (Version != VMMOUSE_VERSION) {

        RtMouseBackdoor(
            VMMOUSE_DISABLE,
            VMMOUSE_COMMAND
            );

        RtMouseDrainQueue();

        return FALSE;
    }

    RtMouseBackdoor(
        VMMOUSE_REQUEST_ABSOLUTE,
        VMMOUSE_COMMAND
        );

    return TRUE;
}


/*
 * Change the active VMMouse handler between absolute and relative mode.
 *
 * This routine is called by the VMMouse event DPC while VMMouse is active.
 * Drop any packets that were queued in the old coordinate mode before
 * changing handlers.
 */
static VOID
RtMouseApplyRequestedMode(
    PRTMOUSE_DEVICE_EXTENSION Extension
    )
{
    BOOLEAN Relative;

    Relative =
        Extension->RequestedRelativeMode ? TRUE : FALSE;

    if (Relative == Extension->RelativeMode) {
        return;
    }

    RtMouseDrainQueue();

    if (Relative) {

        RtMouseBackdoor(
            VMMOUSE_REQUEST_RELATIVE,
            VMMOUSE_COMMAND
            );

        Extension->RelativeMode = TRUE;

        DbgPrint(
            "RetroMouse: switched VMMouse to relative mode\n"
            );

    } else {

        RtMouseBackdoor(
            VMMOUSE_REQUEST_ABSOLUTE,
            VMMOUSE_COMMAND
            );

        Extension->RelativeMode = FALSE;
        Extension->HaveAbsolutePosition = FALSE;

        DbgPrint(
            "RetroMouse: switched VMMouse to absolute mode\n"
            );
    }
}


/*
 * Disable VMMouse and discard anything left in its queue.
 */
static VOID
RtMouseStopAbsoluteMode(
    VOID
    )
{
    RtMouseBackdoor(
        VMMOUSE_DISABLE,
        VMMOUSE_COMMAND
        );

    RtMouseDrainQueue();
}


/*
 * Call Mouclass.
 *
 * Caller must already be running at DISPATCH_LEVEL.
 */
static ULONG
RtMouseCallClassService(
    PRTMOUSE_DEVICE_EXTENSION Extension,
    PRTMOUSE_INPUT_DATA Packet
    )
{
    PRTMOUSE_CLASS_SERVICE ClassService;
    ULONG InputDataConsumed;

    if (!Extension->MouclassConnected) {
        return 0;
    }

    if (Extension->ClassDeviceObject == NULL ||
        Extension->ClassService == NULL) {

        return 0;
    }

    InputDataConsumed = 0;

    ClassService =
        (PRTMOUSE_CLASS_SERVICE)Extension->ClassService;

    ClassService(
        Extension->ClassDeviceObject,
        Packet,
        Packet + 1,
        &InputDataConsumed
        );

    return InputDataConsumed;
}


/*
 * Deliver one packet to Mouclass.
 *
 * The Mouclass callback is a DISPATCH_LEVEL interface.  Event DPC paths
 * already run at DISPATCH_LEVEL; diagnostic IOCTL paths arrive at
 * PASSIVE_LEVEL.  Handle both cases here.
 */
static ULONG
RtMouseDeliverPacket(
    PRTMOUSE_DEVICE_EXTENSION Extension,
    PRTMOUSE_INPUT_DATA Packet
    )
{
    KIRQL CurrentIrql;
    KIRQL OldIrql;
    ULONG InputDataConsumed;

    CurrentIrql =
        KeGetCurrentIrql();

    InputDataConsumed = 0;

    if (CurrentIrql < DISPATCH_LEVEL) {

        KeRaiseIrql(
            DISPATCH_LEVEL,
            &OldIrql
            );

        InputDataConsumed =
            RtMouseCallClassService(
                Extension,
                Packet
                );

        KeLowerIrql(
            OldIrql
            );

    } else {

        InputDataConsumed =
            RtMouseCallClassService(
                Extension,
                Packet
                );
    }

    return InputDataConsumed;
}


/*
 * Synthetic centre-screen test DPC.
 */
static VOID
RtMouseTestDpc(
    IN PKDPC Dpc,
    IN PVOID DeferredContext,
    IN PVOID SystemArgument1,
    IN PVOID SystemArgument2
    )
{
    PRTMOUSE_DEVICE_EXTENSION Extension;

    UNREFERENCED_PARAMETER(Dpc);
    UNREFERENCED_PARAMETER(SystemArgument1);
    UNREFERENCED_PARAMETER(SystemArgument2);

    Extension =
        (PRTMOUSE_DEVICE_EXTENSION)DeferredContext;

    RtMouseCallClassService(
        Extension,
        &Extension->TestPacket
        );
}


/*
 * Translate QEMU/VMMouse current button state into the transition bits
 * expected by the NT 3.x ULONG MOUSE_INPUT_DATA.Buttons field.
 */
static ULONG
RtMouseTranslateButtons(
    ULONG PreviousButtons,
    ULONG CurrentButtons
    )
{
    ULONG ChangedButtons;
    ULONG NtButtons;

    ChangedButtons =
        PreviousButtons ^ CurrentButtons;

    NtButtons = 0;

    if ((ChangedButtons & VMMOUSE_LEFT_BUTTON) != 0) {

        if ((CurrentButtons & VMMOUSE_LEFT_BUTTON) != 0) {
            NtButtons |= MOUSE_LEFT_BUTTON_DOWN;
        } else {
            NtButtons |= MOUSE_LEFT_BUTTON_UP;
        }
    }

    if ((ChangedButtons & VMMOUSE_RIGHT_BUTTON) != 0) {

        if ((CurrentButtons & VMMOUSE_RIGHT_BUTTON) != 0) {
            NtButtons |= MOUSE_RIGHT_BUTTON_DOWN;
        } else {
            NtButtons |= MOUSE_RIGHT_BUTTON_UP;
        }
    }

    if ((ChangedButtons & VMMOUSE_MIDDLE_BUTTON) != 0) {

        if ((CurrentButtons & VMMOUSE_MIDDLE_BUTTON) != 0) {
            NtButtons |= MOUSE_MIDDLE_BUTTON_DOWN;
        } else {
            NtButtons |= MOUSE_MIDDLE_BUTTON_UP;
        }
    }

    return NtButtons;
}


/*
 * Convert and deliver one real VMMouse packet.
 *
 * Wheel encoding mirrors Microsoft's IntelliPoint-aware msi8042.sys
 * for NT 3.51.
 *
 * The PS/2 wheel byte is first converted to a signed direction value,
 * then Microsoft's driver scales one wheel detent by 120 before the
 * packet is delivered upstream.  On NT 3.x the low 16 bits remain in
 * ExtraInformation and the driver ORs in the private 0x40010000 marker.
 *
 * QEMU VMMouse gives us +1/-1 per detent, so convert that to the
 * Windows wheel unit +120/-120 here.
 */
static VOID
RtMouseDeliverRawPacket(
    PRTMOUSE_DEVICE_EXTENSION Extension,
    PRTMOUSE_RAW_PACKET RawPacket
    )
{
    RTMOUSE_INPUT_DATA Packet;
    ULONG CurrentButtons;
    ULONG WheelValue;
    LONG WheelDelta;
    LONG X;
    LONG Y;

    X = (LONG)RawPacket->X;
    Y = (LONG)RawPacket->Y;

    CurrentButtons =
        RawPacket->Buttons & VMMOUSE_BUTTON_MASK;

    RtlZeroMemory(
        &Packet,
        sizeof(Packet)
        );

    Packet.UnitId = RTMOUSE_UNIT_ID;

    if ((RawPacket->Buttons &
         VMMOUSE_RELATIVE_PACKET) != 0) {

        /*
         * Relative VMMouse packets already contain signed dx/dy.
         */
        Packet.Flags = MOUSE_MOVE_RELATIVE;

    } else {

        Packet.Flags = MOUSE_MOVE_ABSOLUTE;

        if (X < 0) {
            X = 0;
        } else if (X > 65535) {
            X = 65535;
        }

        if (Y < 0) {
            Y = 0;
        } else if (Y > 65535) {
            Y = 65535;
        }

        /*
         * A wheel event is logically button-only.  QEMU's legacy
         * mouse callback also carries the current absolute X/Y, and
         * tiny hand motion while turning the wheel can otherwise make
         * the Windows pointer "dance".
         *
         * Once we know a valid absolute position, keep that position
         * for wheel packets.  Any genuine motion arrives separately.
         */
        if (RawPacket->Wheel != 0 &&
            Extension->HaveAbsolutePosition) {

            X = Extension->LastX;
            Y = Extension->LastY;

        } else {

            Extension->HaveAbsolutePosition = TRUE;
        }
    }

    Packet.Buttons =
        RtMouseTranslateButtons(
            Extension->PreviousButtons,
            CurrentButtons
            );

    Packet.RawButtons = CurrentButtons;

    Packet.LastX = X;
    Packet.LastY = Y;

    /*
     * QEMU VMMouse reports one detent as +1 or -1.
     *
     * Microsoft's IntelliPoint-aware msi8042.sys converts the PS/2
     * wheel value to the canonical Windows wheel unit of 120 before
     * handing it upstream.  NT 3.x carries that signed 16-bit value
     * in ExtraInformation rather than the later ButtonData field.
     *
     * Examples:
     *
     *   +1 -> +120 -> 0x0078 -> 0x40010078
     *   -1 -> -120 -> 0xFF88 -> 0x4001FF88
     */
    /*
     * VMMouse's sign is opposite to the direction expected by the
     * IntelliPoint path on this NT 3.51 guest.
     */
    WheelDelta =
        -((LONG)RawPacket->Wheel) * 120;

    WheelValue =
        (ULONG)((USHORT)WheelDelta);

    if (RawPacket->Wheel != 0) {

        Packet.ExtraInformation =
            RTMOUSE_WHEEL_MAGIC |
            WheelValue;

        /*
         * This looks odd, but it is exactly what Microsoft's wheel
         * driver does before giving the packet to Mouclass.
         */
        if ((CurrentButtons &
             VMMOUSE_MIDDLE_BUTTON) != 0) {

            Packet.Buttons |=
                MOUSE_MIDDLE_BUTTON_DOWN;

        } else {

            Packet.Buttons |=
                MOUSE_MIDDLE_BUTTON_UP;
        }
    }

    Extension->PreviousButtons = CurrentButtons;

    if (Packet.Flags == MOUSE_MOVE_ABSOLUTE) {
        Extension->LastX = X;
        Extension->LastY = Y;
    }

    Extension->LastVmmouseButtons = RawPacket->Buttons;
    Extension->LastNtButtons = Packet.Buttons;

    /*
     * Diagnostic latch:
     *
     * Do not overwrite the last wheel event with the dz=0 packets that
     * inevitably follow it.  This lets rttest inspect the last real wheel
     * event after Ctrl+C.
     */
    if (RawPacket->Wheel != 0) {

        Extension->LastVmmouseWheel =
            RawPacket->Wheel;

        Extension->LastExtraInformation =
            Packet.ExtraInformation;

        Extension->WheelEventCount++;
    }

    RtMouseDeliverPacket(
        Extension,
        &Packet
        );
}


/*
 * Pump every complete packet in the current VMMouse queue snapshot.
 *
 * Preserve every queued transition: a single QEMU wake notification can
 * represent more than one VMMouse packet by the time this DPC runs.
 */
static BOOLEAN
RtMousePumpQueuedPackets(
    PRTMOUSE_DEVICE_EXTENSION Extension,
    PULONG PacketsProcessed
    )
{
    ULONG Status;
    ULONG Count;
    ULONG PacketCount;
    ULONG Index;
    RTMOUSE_RAW_PACKET RawPacket;

    if (PacketsProcessed != NULL) {
        *PacketsProcessed = 0;
    }

    Status = RtMouseBackdoor(
        0,
        VMMOUSE_STATUS
        );

    if ((Status & 0xFFFF0000UL) != 0) {
        return FALSE;
    }

    Count = Status & 0xFFFFUL;

    if (Count == 0) {
        return TRUE;
    }

    if ((Count & 3UL) != 0) {

        RtMouseDrainQueue();

        return FALSE;
    }

    PacketCount = Count / 4;

    if (PacketsProcessed != NULL) {
        *PacketsProcessed = PacketCount;
    }

    for (Index = 0;
         Index < PacketCount;
         Index++) {

        RtMouseRead4(
            &RawPacket.Buttons,
            &RawPacket.X,
            &RawPacket.Y,
            &RawPacket.Wheel
            );

        RtMouseDeliverRawPacket(
            Extension,
            &RawPacket
            );
    }

    return TRUE;
}


/*
 * Release any held guest buttons before leaving absolute mode.
 */
static VOID
RtMouseReleaseButtons(
    PRTMOUSE_DEVICE_EXTENSION Extension
    )
{
    RTMOUSE_INPUT_DATA Packet;
    ULONG NtButtons;

    if (Extension->PreviousButtons == 0) {
        return;
    }

    NtButtons = 0;

    if ((Extension->PreviousButtons &
         VMMOUSE_LEFT_BUTTON) != 0) {

        NtButtons |= MOUSE_LEFT_BUTTON_UP;
    }

    if ((Extension->PreviousButtons &
         VMMOUSE_RIGHT_BUTTON) != 0) {

        NtButtons |= MOUSE_RIGHT_BUTTON_UP;
    }

    if ((Extension->PreviousButtons &
         VMMOUSE_MIDDLE_BUTTON) != 0) {

        NtButtons |= MOUSE_MIDDLE_BUTTON_UP;
    }

    RtlZeroMemory(
        &Packet,
        sizeof(Packet)
        );

    Packet.UnitId = RTMOUSE_UNIT_ID;

    if (Extension->RelativeMode) {

        Packet.Flags = MOUSE_MOVE_RELATIVE;
        Packet.LastX = 0;
        Packet.LastY = 0;

    } else {

        Packet.Flags = MOUSE_MOVE_ABSOLUTE;
        Packet.LastX = Extension->LastX;
        Packet.LastY = Extension->LastY;
    }

    Packet.Buttons = NtButtons;
    Packet.RawButtons = 0;

    Extension->PreviousButtons = 0;
    Extension->LastNtButtons = NtButtons;

    RtMouseDeliverPacket(
        Extension,
        &Packet
        );
}


/*
 * VMMouse event DPC.
 *
 * QEMU generates a synthetic PS/2 dx=+1,dy=0 packet after placing one
 * or more VMMouse packets in the backdoor queue.  The PointerPort0
 * service callback recognizes that wake packet and queues this DPC.
 *
 * Keeping the actual backdoor access here, rather than inside the
 * PointerPort0 class-service callback, avoids re-entering Mouclass while
 * it is still processing the PS/2 notification.
 *
 * This is the only normal VMMouse queue pump.
 */
static VOID
RtMouseVmmouseEventDpc(
    IN PKDPC Dpc,
    IN PVOID DeferredContext,
    IN PVOID SystemArgument1,
    IN PVOID SystemArgument2
    )
{
    PRTMOUSE_DEVICE_EXTENSION Extension;
    ULONG PacketsProcessed;

    UNREFERENCED_PARAMETER(Dpc);
    UNREFERENCED_PARAMETER(SystemArgument1);
    UNREFERENCED_PARAMETER(SystemArgument2);

    Extension =
        (PRTMOUSE_DEVICE_EXTENSION)DeferredContext;

    if (!Extension->VmmouseEnabled ||
        !Extension->MouclassConnected ||
        Extension->MouseEnableCount <= 0 ||
        !Extension->UserEnabled) {

        return;
    }

    Extension->EventDpcRunCount++;
    PacketsProcessed = 0;

    RtMouseApplyRequestedMode(
        Extension
        );

    if (!RtMousePumpQueuedPackets(
            Extension,
            &PacketsProcessed
            )) {

        Extension->EventPumpErrorCount++;

    } else {

        Extension->EventPumpPacketCount +=
            PacketsProcessed;
    }
}


/*
 * Enter normal RetroMouse operating mode.
 *
 * RetroMouse 0.2 activates VMMouse without a timer.  Queue processing
 * begins only when PointerPort0 observes QEMU's fake wake packet.
 */
static BOOLEAN
RtMouseStartInput(
    PRTMOUSE_DEVICE_EXTENSION Extension
    )
{
    /*
     * Mouclass may keep this port logically enabled while the user has
     * switched RetroMouse integration off.  In that state we deliberately
     * leave VMMouse disabled so QEMU falls back to its normal PS/2 mouse.
     */
    if (!Extension->UserEnabled) {
        return TRUE;
    }

    if (Extension->VmmouseEnabled) {
        return TRUE;
    }

    if (!Extension->MouclassConnected ||
        Extension->ClassDeviceObject == NULL ||
        Extension->ClassService == NULL) {

        return FALSE;
    }

    if (!RtMouseStartAbsoluteMode()) {
        return FALSE;
    }

    Extension->PreviousButtons = 0;
    Extension->LastVmmouseButtons = 0;
    Extension->LastNtButtons = 0;
    Extension->LastVmmouseWheel = 0;
    Extension->LastExtraInformation = 0;
    Extension->WheelEventCount = 0;
    Extension->LastX = 32767;
    Extension->LastY = 32767;

    Extension->RelativeMode = FALSE;
    Extension->RequestedRelativeMode = FALSE;
    Extension->HaveAbsolutePosition = FALSE;
    Extension->VmmouseEnabled = TRUE;

    /*
     * The next QEMU fake PS/2 packet will queue VmmouseEventDpc.
     */
    DbgPrint(
        "RetroMouse: event-driven VMMouse input started\n"
        );

    return TRUE;
}


/*
 * Stop event-driven VMMouse input cleanly.
 */
static VOID
RtMouseStopInput(
    PRTMOUSE_DEVICE_EXTENSION Extension
    )
{
    /*
     * A DPC already queued before this transition is harmless because it
     * re-checks VmmouseEnabled, MouseEnableCount and UserEnabled before
     * touching the queue.
     */
    if (Extension->VmmouseEnabled) {

        RtMouseReleaseButtons(
            Extension
            );

        RtMouseStopAbsoluteMode();

        Extension->VmmouseEnabled = FALSE;
        Extension->RelativeMode = FALSE;
        Extension->RequestedRelativeMode = FALSE;
        Extension->HaveAbsolutePosition = FALSE;
    }

    DbgPrint(
        "RetroMouse: event-driven VMMouse input stopped\n"
        );
}


/*
 * PointerPort0 class-service filter callback.
 *
 * QEMU's VMMouse queues a four-DWORD VMMouse packet and then injects a
 * fake PS/2 movement so the guest gets IRQ12.  The normal i8042 mouse
 * driver converts that interrupt into MOUSE_INPUT_DATA and eventually
 * calls Mouclass at DISPATCH_LEVEL.
 *
 * RetroMouse recognizes QEMU's fake +1/0 packet while VMMouse is active,
 * schedules the dedicated VMMouse DPC, and neutralizes that synthetic
 * movement to 0/0 before forwarding the buffer to Mouclass.  The packet is
 * still reported as consumed normally by the upper class callback, which
 * preserves the NT 3.x InputDataConsumed bookkeeping.
 */
static VOID
RtMousePs2ServiceCallback(
    PDEVICE_OBJECT DeviceObject,
    PRTMOUSE_INPUT_DATA InputDataStart,
    PRTMOUSE_INPUT_DATA InputDataEnd,
    PULONG InputDataConsumed
    )
{
    PRTMOUSE_PS2_FILTER_EXTENSION FilterExtension;
    PRTMOUSE_DEVICE_EXTENSION Extension;
    PRTMOUSE_CLASS_SERVICE UpperClassService;
    PRTMOUSE_INPUT_DATA Packet;
    BOOLEAN VmmouseWakeSeen;
    BOOLEAN VmmouseActive;

    FilterExtension =
        (PRTMOUSE_PS2_FILTER_EXTENSION)DeviceObject->DeviceExtension;

    Extension =
        FilterExtension->MainExtension;

    VmmouseWakeSeen = FALSE;
    VmmouseActive = FALSE;

    if (Extension != NULL) {

        /*
         * Only treat +1/0 as the QEMU wake signature while RetroMouse
         * actually owns VMMouse input.  When integration is disabled the
         * normal PS/2 mouse is allowed to deliver genuine +1/0 motion.
         */
        if (Extension->VmmouseEnabled &&
            Extension->MouclassConnected &&
            Extension->MouseEnableCount > 0 &&
            Extension->UserEnabled) {

            VmmouseActive = TRUE;
        }

        Packet = InputDataStart;

        while (Packet < InputDataEnd) {

            /*
             * QEMU's VMMouse notification is a relative PS/2 movement of
             * +1 on X, 0 on Y, with no button transition.  While VMMouse
             * is active this packet is only a doorbell: schedule the queue
             * pump and turn the movement into a no-op before Mouclass sees
             * it.
             *
             * We deliberately mutate rather than remove the packet.  The
             * upper class callback therefore keeps the exact same buffer
             * length and InputDataConsumed semantics used by NT 3.x.
             */
            if (VmmouseActive &&
                (Packet->Flags & MOUSE_MOVE_ABSOLUTE) == 0 &&
                Packet->LastX == 1 &&
                Packet->LastY == 0 &&
                Packet->Buttons == 0) {

                Extension->Ps2WakePacketCount++;
                VmmouseWakeSeen = TRUE;

                Packet->LastX = 0;
                Packet->LastY = 0;
            }

            Packet++;
        }

        if (VmmouseWakeSeen) {

            if (KeInsertQueueDpc(
                    &Extension->VmmouseEventDpc,
                    NULL,
                    NULL
                    )) {

                Extension->EventDpcQueueCount++;
            }
        }
    }

    if (FilterExtension->UpperConnectData.ClassDeviceObject == NULL ||
        FilterExtension->UpperConnectData.ClassService == NULL) {

        return;
    }

    UpperClassService =
        (PRTMOUSE_CLASS_SERVICE)
        FilterExtension->UpperConnectData.ClassService;

    UpperClassService(
        FilterExtension->UpperConnectData.ClassDeviceObject,
        InputDataStart,
        InputDataEnd,
        InputDataConsumed
        );
}


/*
 * Pass-through dispatch for the PointerPort0 filter.
 */
static NTSTATUS
RtMousePs2FilterPassThrough(
    IN PDEVICE_OBJECT DeviceObject,
    IN PIRP Irp
    )
{
    PRTMOUSE_PS2_FILTER_EXTENSION FilterExtension;

    FilterExtension =
        (PRTMOUSE_PS2_FILTER_EXTENSION)DeviceObject->DeviceExtension;

    RtMouseSkipCurrentIrpStackLocation(
        Irp
        );

    return IoCallDriver(
        FilterExtension->LowerDeviceObject,
        Irp
        );
}


/*
 * Intercept Mouclass' CONNECT on PointerPort0 so RetroMouse can use the
 * IRQ-driven QEMU VMMouse wake notification.
 */
static NTSTATUS
RtMousePs2FilterInternalDeviceControl(
    IN PDEVICE_OBJECT DeviceObject,
    IN PIRP Irp
    )
{
    PIO_STACK_LOCATION IrpStack;
    PRTMOUSE_PS2_FILTER_EXTENSION FilterExtension;
    PCONNECT_DATA ConnectData;

    FilterExtension =
        (PRTMOUSE_PS2_FILTER_EXTENSION)DeviceObject->DeviceExtension;

    IrpStack =
        IoGetCurrentIrpStackLocation(Irp);

    if (IrpStack->Parameters.DeviceIoControl.IoControlCode ==
        IOCTL_INTERNAL_MOUSE_CONNECT) {

        if (IrpStack->Parameters.DeviceIoControl.InputBufferLength >=
            sizeof(CONNECT_DATA)) {

            ConnectData =
                (PCONNECT_DATA)IrpStack->Parameters.DeviceIoControl.Type3InputBuffer;

            if (ConnectData != NULL &&
                FilterExtension->UpperConnectData.ClassService == NULL) {

                FilterExtension->UpperConnectData = *ConnectData;

                ConnectData->ClassDeviceObject = DeviceObject;
                ConnectData->ClassService = RtMousePs2ServiceCallback;

                DbgPrint(
                    "RetroMouse: PointerPort0 Mouclass callback filtered for VMMouse wakeups\n"
                    );
            }
        }
    }

    return RtMousePs2FilterPassThrough(
        DeviceObject,
        Irp
        );
}


/*
 * Attach an unnamed transparent filter above the stock PS/2 PointerPort0.
 * RetroMouse 0.2 requires this filter for event-driven VMMouse input.
 */
static NTSTATUS
RtMouseAttachPs2Filter(
    IN PDRIVER_OBJECT DriverObject,
    IN PRTMOUSE_DEVICE_EXTENSION MainExtension
    )
{
    NTSTATUS Status;
    UNICODE_STRING TargetName;
    PRTMOUSE_PS2_FILTER_EXTENSION FilterExtension;

    Status = IoCreateDevice(
        DriverObject,
        sizeof(RTMOUSE_PS2_FILTER_EXTENSION),
        NULL,
        FILE_DEVICE_MOUSE,
        0,
        FALSE,
        &RtMousePs2FilterDeviceObject
        );

    if (!NT_SUCCESS(Status)) {
        return Status;
    }

    FilterExtension =
        (PRTMOUSE_PS2_FILTER_EXTENSION)
        RtMousePs2FilterDeviceObject->DeviceExtension;

    RtlZeroMemory(
        FilterExtension,
        sizeof(RTMOUSE_PS2_FILTER_EXTENSION)
        );

    FilterExtension->MainExtension = MainExtension;

    RtlInitUnicodeString(
        &TargetName,
        L"\\Device\\PointerPort0"
        );

    Status = IoAttachDevice(
        RtMousePs2FilterDeviceObject,
        &TargetName,
        &FilterExtension->LowerDeviceObject
        );

    if (!NT_SUCCESS(Status)) {

        IoDeleteDevice(
            RtMousePs2FilterDeviceObject
            );

        RtMousePs2FilterDeviceObject = NULL;
        return Status;
    }

    RtMousePs2FilterDeviceObject->Flags |=
        FilterExtension->LowerDeviceObject->Flags &
        (DO_BUFFERED_IO | DO_DIRECT_IO);

    MainExtension->Ps2FilterAttached = TRUE;

    DbgPrint(
        "RetroMouse: attached VMMouse wake filter to PointerPort0\n"
        );

    return STATUS_SUCCESS;
}


/*
 * Normal create/close handler.
 */
static NTSTATUS
RtMouseCreateClose(
    IN PDEVICE_OBJECT DeviceObject,
    IN PIRP Irp
    )
{
    if (DeviceObject == RtMousePs2FilterDeviceObject) {
        return RtMousePs2FilterPassThrough(
            DeviceObject,
            Irp
            );
    }

    Irp->IoStatus.Status = STATUS_SUCCESS;
    Irp->IoStatus.Information = 0;

    IoCompleteRequest(
        Irp,
        IO_NO_INCREMENT
        );

    return STATUS_SUCCESS;
}


/*
 * User-mode diagnostic/control interface.
 */
static NTSTATUS
RtMouseDeviceControl(
    IN PDEVICE_OBJECT DeviceObject,
    IN PIRP Irp
    )
{
    PIO_STACK_LOCATION IrpStack;
    PRTMOUSE_DEVICE_EXTENSION Extension;
    RTMOUSE_STATUS LocalStatus;
    RTMOUSE_VERSION_INFO LocalVersion;
    NTSTATUS Status;
    ULONG Information;
    ULONG IoControlCode;
    ULONG OutputLength;
    ULONG CopyLength;

    if (DeviceObject == RtMousePs2FilterDeviceObject) {
        return RtMousePs2FilterPassThrough(
            DeviceObject,
            Irp
            );
    }

    Extension =
        (PRTMOUSE_DEVICE_EXTENSION)DeviceObject->DeviceExtension;

    IrpStack =
        IoGetCurrentIrpStackLocation(Irp);

    IoControlCode =
        IrpStack->Parameters.DeviceIoControl.IoControlCode;

    Status = STATUS_INVALID_DEVICE_REQUEST;
    Information = 0;


    if (IoControlCode == IOCTL_RTMOUSE_GET_VERSION) {

        OutputLength =
            IrpStack->Parameters.DeviceIoControl.OutputBufferLength;

        if (OutputLength < sizeof(LocalVersion)) {

            Status = STATUS_BUFFER_TOO_SMALL;

        } else {

            RtlZeroMemory(
                &LocalVersion,
                sizeof(LocalVersion)
                );

            LocalVersion.Size = sizeof(LocalVersion);
            LocalVersion.Major = RTMOUSE_VERSION_MAJOR;
            LocalVersion.Minor = RTMOUSE_VERSION_MINOR;
            LocalVersion.Patch = RTMOUSE_VERSION_PATCH;
            LocalVersion.Build = RTMOUSE_VERSION_BUILD;

            RtlCopyMemory(
                Irp->AssociatedIrp.SystemBuffer,
                &LocalVersion,
                sizeof(LocalVersion)
                );

            Status = STATUS_SUCCESS;
            Information = sizeof(LocalVersion);
        }
    }


    else if (IoControlCode == IOCTL_RTMOUSE_GET_STATUS) {

        /*
         * ABI compatibility rule:
         *
         * RetroMouse 0.1 exposed the first 18 ULONG/LONG fields of
         * RTMOUSE_STATUS (72 bytes).  RetroMouse 0.2 appends event-driven
         * diagnostics after UserEnabled.
         *
         * Never require callers to know the newest structure size.
         * Old clients such as the existing CPL may pass only the v0.1
         * buffer.  Newer clients such as rttest can pass the full buffer.
         */
        OutputLength =
            IrpStack->Parameters.DeviceIoControl.OutputBufferLength;

        if (OutputLength < (18 * sizeof(ULONG))) {

            Status = STATUS_BUFFER_TOO_SMALL;

        } else {

            RtlZeroMemory(
                &LocalStatus,
                sizeof(LocalStatus)
                );

            LocalStatus.VmmouseDetected =
                RtMouseVmmouseDetected ? 1 : 0;

            LocalStatus.MouclassConnected =
                Extension->MouclassConnected ? 1 : 0;

            LocalStatus.PointerPortNumber = RTMOUSE_UNIT_ID;

            LocalStatus.AbsoluteEnabled =
                (Extension->VmmouseEnabled &&
                 !Extension->RelativeMode) ? 1 : 0;

            LocalStatus.LastVmmouseButtons =
                Extension->LastVmmouseButtons;

            LocalStatus.LastNtButtons =
                Extension->LastNtButtons;

            LocalStatus.PreviousVmmouseButtons =
                Extension->PreviousButtons;

            LocalStatus.LastVmmouseWheel =
                Extension->LastVmmouseWheel;

            LocalStatus.LastExtraInformation =
                Extension->LastExtraInformation;

            LocalStatus.WheelEventCount =
                Extension->WheelEventCount;

            /*
             * RetroMouse 0.2 is event-driven.  These legacy 0.1 fields
             * remain in the ABI so the existing CPL keeps working.
             */
            LocalStatus.PollingActive = 0;
            LocalStatus.PollCount = 0;
            LocalStatus.PollErrorCount = 0;

            LocalStatus.MouseEnableCount =
                Extension->MouseEnableCount;

            LocalStatus.EnableIoctlCount =
                Extension->EnableIoctlCount;

            LocalStatus.DisableIoctlCount =
                Extension->DisableIoctlCount;

            LocalStatus.RelativeMode =
                (Extension->VmmouseEnabled &&
                 Extension->RelativeMode) ? 1 : 0;

            LocalStatus.UserEnabled =
                Extension->UserEnabled ? 1 : 0;

            LocalStatus.Ps2FilterAttached =
                Extension->Ps2FilterAttached ? 1 : 0;

            LocalStatus.Ps2WakePacketCount =
                Extension->Ps2WakePacketCount;

            LocalStatus.EventDpcQueueCount =
                Extension->EventDpcQueueCount;

            LocalStatus.EventDpcRunCount =
                Extension->EventDpcRunCount;

            LocalStatus.EventPumpPacketCount =
                Extension->EventPumpPacketCount;

            LocalStatus.EventPumpErrorCount =
                Extension->EventPumpErrorCount;

            CopyLength = OutputLength;

            if (CopyLength > sizeof(LocalStatus)) {
                CopyLength = sizeof(LocalStatus);
            }

            RtlCopyMemory(
                Irp->AssociatedIrp.SystemBuffer,
                &LocalStatus,
                CopyLength
                );

            Status = STATUS_SUCCESS;
            Information = CopyLength;
        }
    }


    else if (IoControlCode == IOCTL_RTMOUSE_TEST_MOVE) {

        if (!Extension->MouclassConnected ||
            Extension->ClassDeviceObject == NULL ||
            Extension->ClassService == NULL) {

            Status = STATUS_UNSUCCESSFUL;

        } else {

            RtlZeroMemory(
                &Extension->TestPacket,
                sizeof(RTMOUSE_INPUT_DATA)
                );

            Extension->TestPacket.UnitId = RTMOUSE_UNIT_ID;
            Extension->TestPacket.Flags = MOUSE_MOVE_ABSOLUTE;
            Extension->TestPacket.LastX = 32767;
            Extension->TestPacket.LastY = 32767;

            KeInsertQueueDpc(
                &Extension->TestDpc,
                NULL,
                NULL
                );

            Status = STATUS_SUCCESS;
        }
    }



    else if (IoControlCode == IOCTL_RTMOUSE_SET_ABSOLUTE) {

        if (!Extension->VmmouseEnabled) {

            Status = STATUS_UNSUCCESSFUL;

        } else {

            /*
             * The event DPC performs the actual VMMouse command on the
             * next VMMouse wakeup, avoiding a race with a queue read.
             */
            Extension->RequestedRelativeMode = FALSE;
            Status = STATUS_SUCCESS;
        }
    }


    else if (IoControlCode == IOCTL_RTMOUSE_SET_RELATIVE) {

        if (!Extension->VmmouseEnabled) {

            Status = STATUS_UNSUCCESSFUL;

        } else {

            Extension->RequestedRelativeMode = TRUE;
            Status = STATUS_SUCCESS;
        }
    }


    else if (IoControlCode == IOCTL_RTMOUSE_USER_DISABLE) {

        /*
         * Stop consuming VMMouse input and remove the VMMouse handler.
         * The emulated PS/2 mouse remains present and msi8042/mouclass can
         * continue using it normally.
         */
        Extension->UserEnabled = FALSE;

        RtMouseStopInput(
            Extension
            );

        Status = STATUS_SUCCESS;
    }


    else if (IoControlCode == IOCTL_RTMOUSE_USER_ENABLE) {

        Extension->UserEnabled = TRUE;

        /*
         * Only start if Mouclass currently considers this port enabled.
         * Otherwise the next IOCTL_INTERNAL_MOUSE_ENABLE will start it.
         */
        if (Extension->MouclassConnected &&
            Extension->MouseEnableCount > 0) {

            if (!RtMouseStartInput(
                    Extension
                    )) {

                Status = STATUS_UNSUCCESSFUL;

            } else {

                Status = STATUS_SUCCESS;
            }

        } else {

            Status = STATUS_SUCCESS;
        }
    }



    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Information;

    IoCompleteRequest(
        Irp,
        IO_NO_INCREMENT
        );

    return Status;
}


/*
 * Mouclass / pointer-port internal controls.
 */
static NTSTATUS
RtMouseInternalDeviceControl(
    IN PDEVICE_OBJECT DeviceObject,
    IN PIRP Irp
    )
{
    PIO_STACK_LOCATION IrpStack;
    PRTMOUSE_DEVICE_EXTENSION Extension;
    PCONNECT_DATA ConnectData;
    PRTMOUSE_ATTRIBUTES Attributes;
    NTSTATUS Status;
    ULONG Information;

    if (DeviceObject == RtMousePs2FilterDeviceObject) {
        return RtMousePs2FilterInternalDeviceControl(
            DeviceObject,
            Irp
            );
    }

    Extension =
        (PRTMOUSE_DEVICE_EXTENSION)DeviceObject->DeviceExtension;

    IrpStack =
        IoGetCurrentIrpStackLocation(Irp);

    Status = STATUS_INVALID_DEVICE_REQUEST;
    Information = 0;

    switch (IrpStack->Parameters.DeviceIoControl.IoControlCode) {

        case IOCTL_INTERNAL_MOUSE_CONNECT:

            if (IrpStack->Parameters.DeviceIoControl.InputBufferLength <
                sizeof(CONNECT_DATA)) {

                Status = STATUS_INVALID_PARAMETER;
                break;
            }

            if (Extension->ClassService != NULL) {

                Status = STATUS_SHARING_VIOLATION;
                break;
            }

            ConnectData =
                (PCONNECT_DATA)
                IrpStack->Parameters.DeviceIoControl.Type3InputBuffer;

            Extension->ClassDeviceObject =
                ConnectData->ClassDeviceObject;

            Extension->ClassService =
                ConnectData->ClassService;

            Extension->MouclassConnected = TRUE;

            DbgPrint(
                "RetroMouse: Mouclass connected\n"
                );

            /*
             * Match the NT 3.x i8042 contract: CONNECT only establishes
             * the Mouclass callback.  Actual input starts when Mouclass
             * sends IOCTL_INTERNAL_MOUSE_ENABLE.
             */
            Extension->MouseEnableCount = 0;

            Status = STATUS_SUCCESS;
            break;


        case IOCTL_INTERNAL_MOUSE_DISCONNECT:

            RtMouseStopInput(
                Extension
                );

            Extension->MouseEnableCount = 0;

            Extension->ClassDeviceObject = NULL;
            Extension->ClassService = NULL;
            Extension->MouclassConnected = FALSE;

            DbgPrint(
                "RetroMouse: Mouclass disconnected\n"
                );

            Status = STATUS_SUCCESS;
            break;


        case IOCTL_MOUSE_QUERY_ATTRIBUTES:

            if (IrpStack->Parameters.DeviceIoControl.OutputBufferLength <
                sizeof(RTMOUSE_ATTRIBUTES)) {

                Status = STATUS_BUFFER_TOO_SMALL;
                break;
            }

            Attributes =
                (PRTMOUSE_ATTRIBUTES)
                Irp->AssociatedIrp.SystemBuffer;

            /*
             * Microsoft's IntelliPoint-aware msi8042.sys changes the
             * identifier from ordinary i8042 (0x0002) to 0x0020 after
             * successfully detecting an IntelliMouse/ZMouse.
             */
            Attributes->MouseIdentifier =
                MOUSE_Z_HARDWARE;

            Attributes->NumberOfButtons =
                RTMOUSE_NUMBER_OF_BUTTONS;

            Attributes->SampleRate =
                RTMOUSE_SAMPLE_RATE;

            Attributes->InputDataQueueLength =
                RTMOUSE_QUEUE_PACKETS *
                sizeof(RTMOUSE_INPUT_DATA);

            Information =
                sizeof(RTMOUSE_ATTRIBUTES);

            DbgPrint(
                "RetroMouse: query attributes, buttons=%u\n",
                RTMOUSE_NUMBER_OF_BUTTONS
                );

            Status = STATUS_SUCCESS;
            break;


        /*
         * Follow the NT 3.x i8042 model closely.
         *
         * ENABLE increments MouseEnableCount.  Input is consumed while
         * the count is non-zero.
         *
         * DISABLE decrements it and is an error when already zero.
         *
         * Transition 0 -> 1 enables the VMMouse handler.  From that point
         * input is driven exclusively by PointerPort0/QEMU wakeups;
         * transition 1 -> 0 disables the VMMouse handler again.
         */
        case IOCTL_INTERNAL_MOUSE_ENABLE:
        {
            KIRQL OldIrql;
            BOOLEAN StartNeeded;

            StartNeeded = FALSE;

            KeAcquireSpinLock(
                &Extension->EnableSpinLock,
                &OldIrql
                );

            Extension->EnableIoctlCount++;

            if (Extension->MouseEnableCount == 0) {
                StartNeeded = TRUE;
            }

            Extension->MouseEnableCount++;

            KeReleaseSpinLock(
                &Extension->EnableSpinLock,
                OldIrql
                );

            if (StartNeeded) {

                if (!RtMouseStartInput(
                        Extension
                        )) {

                    /*
                     * Keep our externally visible state coherent if
                     * VMMouse could not be activated.
                     */
                    KeAcquireSpinLock(
                        &Extension->EnableSpinLock,
                        &OldIrql
                        );

                    if (Extension->MouseEnableCount > 0) {
                        Extension->MouseEnableCount--;
                    }

                    KeReleaseSpinLock(
                        &Extension->EnableSpinLock,
                        OldIrql
                        );

                    Status = STATUS_UNSUCCESSFUL;
                    break;
                }
            }

            Status = STATUS_SUCCESS;
            break;
        }


        case IOCTL_INTERNAL_MOUSE_DISABLE:
        {
            KIRQL OldIrql;
            BOOLEAN StopNeeded;

            StopNeeded = FALSE;

            KeAcquireSpinLock(
                &Extension->EnableSpinLock,
                &OldIrql
                );

            Extension->DisableIoctlCount++;

            if (Extension->MouseEnableCount == 0) {

                KeReleaseSpinLock(
                    &Extension->EnableSpinLock,
                    OldIrql
                    );

                Status = STATUS_DEVICE_DATA_ERROR;
                break;
            }

            Extension->MouseEnableCount--;

            if (Extension->MouseEnableCount == 0) {
                StopNeeded = TRUE;
            }

            KeReleaseSpinLock(
                &Extension->EnableSpinLock,
                OldIrql
                );

            if (StopNeeded) {

                RtMouseStopInput(
                    Extension
                    );
            }

            Status = STATUS_SUCCESS;
            break;
        }


        default:

            Status = STATUS_INVALID_DEVICE_REQUEST;
            break;
    }

    Irp->IoStatus.Status = Status;
    Irp->IoStatus.Information = Information;

    IoCompleteRequest(
        Irp,
        IO_NO_INCREMENT
        );

    return Status;
}


/*
 * Registry query callback.  Validate the type/size explicitly rather
 * than using RTL_QUERY_REGISTRY_DIRECT, which is safer on old NT where
 * the newer registry type-check flag does not exist.
 */
static NTSTATUS NTAPI
RtMouseRegistryEnabledQuery(
    IN PWSTR ValueName,
    IN ULONG ValueType,
    IN PVOID ValueData,
    IN ULONG ValueLength,
    IN PVOID Context,
    IN PVOID EntryContext
    )
{
    PULONG Enabled;

    UNREFERENCED_PARAMETER(ValueName);
    UNREFERENCED_PARAMETER(EntryContext);

    if (ValueType != REG_DWORD ||
        ValueData == NULL ||
        ValueLength != sizeof(ULONG) ||
        Context == NULL) {

        return STATUS_INVALID_PARAMETER;
    }

    Enabled =
        (PULONG)Context;

    *Enabled =
        (*(PULONG)ValueData != 0) ? 1 : 0;

    return STATUS_SUCCESS;
}


/*
 * Read the persistent integration preference from:
 *
 *   HKLM\SYSTEM\CurrentControlSet\Services\rtmouse\Parameters
 *       Enabled = REG_DWORD 0/1
 *
 * Missing/invalid configuration deliberately falls back to enabled so
 * existing installations keep the same behaviour after this upgrade.
 */
static BOOLEAN
RtMouseReadUserEnabled(
    IN PUNICODE_STRING RegistryPath
    )
{
    PWSTR ParametersPath;
    ULONG ParametersPathSize;
    RTL_QUERY_REGISTRY_TABLE QueryTable[2];
    ULONG Enabled;
    ULONG DefaultEnabled;
    NTSTATUS Status;

    ParametersPathSize =
        RegistryPath->Length +
        sizeof(RTMOUSE_PARAMETERS_SUFFIX);

    ParametersPath =
        (PWSTR)ExAllocatePool(
            PagedPool,
            ParametersPathSize
            );

    if (ParametersPath == NULL) {

        DbgPrint(
            "RetroMouse: no memory for registry path; defaulting enabled\n"
            );

        return TRUE;
    }

    RtlCopyMemory(
        ParametersPath,
        RegistryPath->Buffer,
        RegistryPath->Length
        );

    RtlCopyMemory(
        (PUCHAR)ParametersPath + RegistryPath->Length,
        RTMOUSE_PARAMETERS_SUFFIX,
        sizeof(RTMOUSE_PARAMETERS_SUFFIX)
        );

    Enabled = 1;
    DefaultEnabled = 1;

    RtlZeroMemory(
        QueryTable,
        sizeof(QueryTable)
        );

    QueryTable[0].QueryRoutine =
        RtMouseRegistryEnabledQuery;

    QueryTable[0].Flags = 0;

    QueryTable[0].Name =
        RTMOUSE_ENABLED_VALUE;

    QueryTable[0].DefaultType =
        REG_DWORD;

    QueryTable[0].DefaultData =
        &DefaultEnabled;

    QueryTable[0].DefaultLength =
        sizeof(DefaultEnabled);

    Status =
        RtlQueryRegistryValues(
            RTL_REGISTRY_ABSOLUTE,
            ParametersPath,
            QueryTable,
            &Enabled,
            NULL
            );

    ExFreePool(
        ParametersPath
        );

    if (!NT_SUCCESS(Status)) {

        DbgPrint(
            "RetroMouse: Parameters\\Enabled not available "
            "(status 0x%08lx); defaulting enabled\n",
            Status
            );

        return TRUE;
    }

    if (Enabled == 0) {

        DbgPrint(
            "RetroMouse: integration disabled by registry\n"
            );

        return FALSE;
    }

    DbgPrint(
        "RetroMouse: integration enabled by registry\n"
        );

    return TRUE;
}


/*
 * Publish PointerPort1 in:
 *
 * HKLM\HARDWARE\DEVICEMAP\PointerPort
 */
static NTSTATUS
RtMouseRegisterPointerPort(
    IN PUNICODE_STRING RegistryPath
    )
{
    PWSTR ServicePath;
    ULONG ServicePathSize;
    NTSTATUS Status;

    ServicePathSize =
        RegistryPath->Length + sizeof(WCHAR);

    ServicePath =
        (PWSTR)ExAllocatePool(
            NonPagedPool,
            ServicePathSize
            );

    if (ServicePath == NULL) {
        return STATUS_INSUFFICIENT_RESOURCES;
    }

    RtlCopyMemory(
        ServicePath,
        RegistryPath->Buffer,
        RegistryPath->Length
        );

    ServicePath[
        RegistryPath->Length / sizeof(WCHAR)
        ] = UNICODE_NULL;

    Status = RtlWriteRegistryValue(
        RTL_REGISTRY_DEVICEMAP,
        L"PointerPort",
        L"\\Device\\PointerPort1",
        REG_SZ,
        ServicePath,
        ServicePathSize
        );

    ExFreePool(
        ServicePath
        );

    return Status;
}


NTSTATUS
DriverEntry(
    IN PDRIVER_OBJECT DriverObject,
    IN PUNICODE_STRING RegistryPath
    )
{
    NTSTATUS Status;
    UNICODE_STRING DeviceName;
    UNICODE_STRING DosDeviceName;
    UNICODE_STRING PointerDosDeviceName;
    PRTMOUSE_DEVICE_EXTENSION Extension;

    RtMouseVmmouseDetected =
        RtMouseDetectVmmouse();

    if (!RtMouseVmmouseDetected) {

        DbgPrint(
            "RetroMouse: VMMouse not detected\n"
            );

        return STATUS_UNSUCCESSFUL;
    }

    DbgPrint(
        "RetroMouse: VMMouse detected\n"
        );


    RtlInitUnicodeString(
        &DeviceName,
        L"\\Device\\PointerPort1"
        );

    Status = IoCreateDevice(
        DriverObject,
        sizeof(RTMOUSE_DEVICE_EXTENSION),
        &DeviceName,
        FILE_DEVICE_UNKNOWN,
        0,
        FALSE,
        &RtMouseDeviceObject
        );

    if (!NT_SUCCESS(Status)) {
        return Status;
    }


    Extension =
        (PRTMOUSE_DEVICE_EXTENSION)
        RtMouseDeviceObject->DeviceExtension;

    RtlZeroMemory(
        Extension,
        sizeof(RTMOUSE_DEVICE_EXTENSION)
        );

    Extension->LastX = 32767;
    Extension->LastY = 32767;
    Extension->UserEnabled =
        RtMouseReadUserEnabled(
            RegistryPath
            );

    KeInitializeSpinLock(
        &Extension->EnableSpinLock
        );

    KeInitializeDpc(
        &Extension->VmmouseEventDpc,
        RtMouseVmmouseEventDpc,
        Extension
        );

    KeInitializeDpc(
        &Extension->TestDpc,
        RtMouseTestDpc,
        Extension
        );

    RtMouseDeviceObject->Flags |= DO_BUFFERED_IO;


    /*
     * Install dispatch entry points before attaching the PointerPort0
     * filter, because an attached legacy stack may receive requests as
     * soon as it becomes visible.
     */
    DriverObject->MajorFunction[IRP_MJ_CREATE] =
        RtMouseCreateClose;

    DriverObject->MajorFunction[IRP_MJ_CLOSE] =
        RtMouseCreateClose;

    DriverObject->MajorFunction[IRP_MJ_DEVICE_CONTROL] =
        RtMouseDeviceControl;

    DriverObject->MajorFunction[IRP_MJ_INTERNAL_DEVICE_CONTROL] =
        RtMouseInternalDeviceControl;


    RtlInitUnicodeString(
        &DosDeviceName,
        L"\\DosDevices\\RetroMouse"
        );

    Status = IoCreateSymbolicLink(
        &DosDeviceName,
        &DeviceName
        );

    if (!NT_SUCCESS(Status)) {

        IoDeleteDevice(
            RtMouseDeviceObject
            );

        RtMouseDeviceObject = NULL;

        return Status;
    }


    /*
     * Microsoft's i8042 driver publishes pointer port N as
     * \DosDevices\POINTER(N+1).  Therefore PointerPort1 is POINTER2.
     * IntelliPoint-era user-mode components can use this legacy name.
     */
    RtlInitUnicodeString(
        &PointerDosDeviceName,
        L"\\DosDevices\\POINTER2"
        );

    Status = IoCreateSymbolicLink(
        &PointerDosDeviceName,
        &DeviceName
        );

    if (!NT_SUCCESS(Status)) {

        IoDeleteSymbolicLink(
            &DosDeviceName
            );

        IoDeleteDevice(
            RtMouseDeviceObject
            );

        RtMouseDeviceObject = NULL;

        return Status;
    }


    Status = RtMouseRegisterPointerPort(
        RegistryPath
        );

    if (!NT_SUCCESS(Status)) {

        IoDeleteSymbolicLink(
            &PointerDosDeviceName
            );

        IoDeleteSymbolicLink(
            &DosDeviceName
            );

        IoDeleteDevice(
            RtMouseDeviceObject
            );

        RtMouseDeviceObject = NULL;

        return Status;
    }


    /*
     * Attach only after PointerPort1 is fully published, so a failure in
     * the normal initialization path cannot leave an attached filter
     * behind.
     */
    Status = RtMouseAttachPs2Filter(
        DriverObject,
        Extension
        );

    if (!NT_SUCCESS(Status)) {

        DbgPrint(
            "RetroMouse: PointerPort0 VMMouse wake filter unavailable "
            "(status 0x%08lx); event-driven input is unavailable\n",
            Status
            );
    }


    /*
     * No unload once Mouclass is connected.
     */
    DriverObject->DriverUnload = NULL;

    return STATUS_SUCCESS;
}
