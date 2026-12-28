/* What the library does when the console is switched off or starts again: it lets the disk finish what it is doing and puts the kernel's code segment back.
   XapiInitProcess registers XapiShutdownRegistration with the kernel, which then calls XapiShutdownNotification. (Not in the reference; written from
   the program. The names of the functions are ours; the kernel's names come from its table.) */
#include "xapip.h"

typedef struct _KEVENT {
    UCHAR Type;
    UCHAR Absolute;
    UCHAR Size;                                         /* counted in numbers of 4 bytes */
    UCHAR Inserted;
    LONG SignalState;
    struct { PVOID Flink, Blink; } WaitListHead;
} KEVENT;

typedef struct _HAL_SHUTDOWN_REGISTRATION {
    void (NTAPI *NotificationRoutine)(struct _HAL_SHUTDOWN_REGISTRATION *);
    LONG Priority;
    struct { PVOID Flink, Blink; } ListEntry;
} HAL_SHUTDOWN_REGISTRATION;

typedef struct _IDE_CHANNEL_OBJECT {
    char before[0x10];
    void (NTAPI *StartNextPacketRoutine)(PVOID, PVOID); /* +10, what follows when a request is done. The names of these two are ours */
    void (NTAPI *FinishRoutine)(void);                  /* +14 */
    char between[8];
    PVOID CurrentIrp;                                   /* +20, the request the disk is working on */
} IDE_CHANNEL_OBJECT;

extern NTKERNELAPI IDE_CHANNEL_OBJECT IdexChannelObject;
NTKERNELAPI UCHAR NTAPI KeRaiseIrqlToDpcLevel(void);
NTKERNELAPI void __fastcall KfLowerIrql(UCHAR);
NTKERNELAPI LONG NTAPI KeSetEvent(KEVENT *, LONG, BOOLEAN);
NTKERNELAPI NTSTATUS NTAPI KeWaitForSingleObject(PVOID, ULONG, KPROCESSOR_MODE, BOOLEAN, PLARGE_INTEGER);
ULARGE_INTEGER NTAPI XapiSwapCodeSegment(ULARGE_INTEGER Entry);

void NTAPI XapiShutdownNotification(HAL_SHUTDOWN_REGISTRATION *Registration);

HAL_SHUTDOWN_REGISTRATION XapiShutdownRegistration = { XapiShutdownNotification, 0x80000000 };          /* the lowest priority: after everyone else */
KEVENT XapiDiskIdleEvent = { NotificationEvent, 0, sizeof(KEVENT) / 4, 0, 0, { &XapiDiskIdleEvent.WaitListHead, &XapiDiskIdleEvent.WaitListHead } };

extern ULARGE_INTEGER XapiOldCodeSegment;                               /* what stood in the table of segments before, or 0 */

/* These two take the place of the kernel's own routines for the disk: when the request that is under way is done, it is marked as gone and whoever waits is
   woken; and no further request is begun */
void NTAPI XapiDiskFinished(void)
{
    IdexChannelObject.CurrentIrp = NULL;
    KeSetEvent(&XapiDiskIdleEvent, 1, FALSE);
}

void NTAPI XapiDiskNothingNext(PVOID First, PVOID Second)
{
}

/* From here on the disk begins nothing new; waits for what it is doing. Then the processor's table of segments is as it was before krnlfix.c changed it */
void NTAPI XapiShutdownNotification(HAL_SHUTDOWN_REGISTRATION *Registration)
{
    IDE_CHANNEL_OBJECT *Channel = &IdexChannelObject;
    UCHAR OldIrql = KeRaiseIrqlToDpcLevel();

    Channel->StartNextPacketRoutine = XapiDiskNothingNext;
    Channel->FinishRoutine = XapiDiskFinished;
    KfLowerIrql(OldIrql);
    if (Channel->CurrentIrp)
        KeWaitForSingleObject(&XapiDiskIdleEvent, 0, UserMode, FALSE, NULL);

    if (XapiOldCodeSegment.QuadPart)
        XapiSwapCodeSegment(XapiOldCodeSegment);
}
