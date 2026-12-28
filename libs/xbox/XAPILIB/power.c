/* Switches the console off when nobody has pressed a button of a controller for six hours, if the owner has chosen so. A timer runs from the start of the
   program on; the driver of the controllers sets it back at each report with a button down (XPP/xidtypes.cpp says which ones count), and when it runs out,
   XapiPowerDownDpcRoutine is called.
   Written from the program; all names are ours but XAutoPowerDownResetTimer and the kernel's. */
#include "xapip.h"

typedef struct _LIST_ENTRY { struct _LIST_ENTRY *Flink, *Blink; } LIST_ENTRY;
typedef struct _KDPC {                               /* something to be done later, outside of any thread */
    USHORT Type;
    UCHAR Inserted;
    UCHAR Padding;
    LIST_ENTRY DpcListEntry;
    PVOID DeferredRoutine, DeferredContext, SystemArgument1, SystemArgument2;
} KDPC, *PKDPC;
typedef struct _KTIMER {
    struct { UCHAR Type, Absolute, Size, Inserted; LONG SignalState; LIST_ENTRY WaitListHead; } Header;
    ULARGE_INTEGER DueTime;
    LIST_ENTRY TimerListEntry;
    PKDPC Dpc;
    LONG Period;
} KTIMER, *PKTIMER;
typedef VOID (NTAPI *PKDEFERRED_ROUTINE)(PKDPC, PVOID, PVOID, PVOID);
NTKERNELAPI VOID NTAPI KeInitializeDpc(PKDPC, PKDEFERRED_ROUTINE, PVOID);
NTKERNELAPI VOID NTAPI KeInitializeTimerEx(PKTIMER, TIMER_TYPE);
NTKERNELAPI BOOLEAN NTAPI KeSetTimer(PKTIMER, LARGE_INTEGER, PKDPC);
NTKERNELAPI VOID NTAPI HalInitiateShutdown(VOID);

typedef struct _XBOX_HARDWARE_INFO { ULONG Flags; UCHAR Rest[4]; } XBOX_HARDWARE_INFO;
extern NTKERNELAPI XBOX_HARDWARE_INFO XboxHardwareInfo[];
#define XBOX_HW_FLAG_NO_SETTINGS 8                   /* our name: neither the disc drive nor these settings are used then (an arcade machine?) */

DWORD WINAPI XQueryValue(ULONG ulValueIndex, PULONG pulType, PVOID pValue, ULONG cbValueLength, PULONG pcbResultLength);
#define XC_MISC_FLAGS 0x11
#define XC_MISC_FLAG_AUTOPOWERDOWN 1

KDPC XapiPowerDownDpc;
KTIMER XapiPowerDownTimer;
BOOL XapiPowerDownWanted;
BOOL XapiPowerDownUnknown;                    /* the setting could not be read */

/* Begins the six hours again */
VOID WINAPI XAutoPowerDownResetTimer(VOID)
{
    LARGE_INTEGER DueTime;

    DueTime.QuadPart = -(LONGLONG)6 * 60 * 60 * 10000000;       /* six hours, in units of 100 nanoseconds; negative: from now on */
    KeSetTimer(&XapiPowerDownTimer, DueTime, &XapiPowerDownDpc);
}

VOID NTAPI XapiPowerDownDpcRoutine(PKDPC Dpc, PVOID DeferredContext, PVOID SystemArgument1, PVOID SystemArgument2)
{
    if (XapiPowerDownWanted)
        HalInitiateShutdown();
}

/* Reads the owner's choice, once, and starts the timer in any case */
VOID WINAPI XapiInitAutoPowerDown(VOID)
{
    ULONG ulValue, ulType, cbResult;

    KeInitializeDpc(&XapiPowerDownDpc, XapiPowerDownDpcRoutine, NULL);
    KeInitializeTimerEx(&XapiPowerDownTimer, NotificationTimer);
    XapiPowerDownWanted = FALSE;
    XapiPowerDownUnknown = FALSE;
    if (!(XboxHardwareInfo->Flags & XBOX_HW_FLAG_NO_SETTINGS)) {
        if (XQueryValue(XC_MISC_FLAGS, &ulType, &ulValue, sizeof(ulValue), &cbResult) == 0)
            XapiPowerDownWanted = ulValue & XC_MISC_FLAG_AUTOPOWERDOWN;
        else
            XapiPowerDownUnknown = TRUE;
    }
    XAutoPowerDownResetTimer();
}
