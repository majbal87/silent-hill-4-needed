/* Threads: their start and end, those who want to hear of it, and what happens when an exception finds nobody.
   CreateThread asks the kernel for a thread that begins in XapiThreadStartup. That gives the thread its own variables (__declspec(thread)): the kernel has
   set aside XapiTlsSize bytes for them (TlsData), whose first word is made to lead to the variables behind it; xapi0.c works out the size and the number by
   which the compiler's code finds that word. Then it calls whoever has registered (the runtime does, for its data of each thread), and the thread's own
   function.
   Written from the program. The functions' names come from the open table of the numbers in .XTLID and an open set of byte patterns (libs/README.md,
   "Names"); the ones marked ours are ours, and those of the types and constants do not come from the program either. */
#include "xapip.h"
#include "dm.h"

extern void *__cdecl memset(void *, int, unsigned int);
extern void *__cdecl memcpy(void *, const void *, unsigned int);
#pragma intrinsic(memset, memcpy)

typedef struct _LIST_ENTRY { struct _LIST_ENTRY *Flink, *Blink; } LIST_ENTRY, *PLIST_ENTRY;
#define InsertTailList(Head, Entry) { \
    PLIST_ENTRY Last = (Head)->Blink; \
    (Entry)->Flink = (Head); \
    (Entry)->Blink = Last; \
    Last->Flink = (Entry); \
    (Head)->Blink = (Entry); }
#define RemoveEntryList(Entry) { \
    PLIST_ENTRY Next = (Entry)->Flink; \
    PLIST_ENTRY Before = (Entry)->Blink; \
    Before->Flink = Next; \
    Next->Blink = Before; }

typedef struct _RTL_CRITICAL_SECTION {
    struct { UCHAR Type, Absolute, Size, Inserted; LONG SignalState; LIST_ENTRY WaitListHead; } Event;
    LONG LockCount;
    LONG RecursionCount;
    HANDLE OwningThread;
} RTL_CRITICAL_SECTION, *PRTL_CRITICAL_SECTION;
NTKERNELAPI void NTAPI RtlEnterCriticalSection(PRTL_CRITICAL_SECTION);
NTKERNELAPI void NTAPI RtlLeaveCriticalSection(PRTL_CRITICAL_SECTION);

typedef struct { char before[0x28]; PVOID TlsData; char between[0x100]; HANDLE UniqueThread; } KTHREAD, *PKTHREAD;
#define DISPATCH_LEVEL 2
/* From the segment fs, where the kernel keeps what belongs to the processor. Assembly as in error.c; read from C (__readfsdword) the bytes are others. */
static __forceinline UCHAR KeGetCurrentIrql(void) { __asm movzx eax, byte ptr fs:[24h] }
static __forceinline PKTHREAD KeGetCurrentThread(void) { __asm mov eax, fs:[28h] }
static __forceinline BOOL XapiIsXapiThread(void)
{
    return KeGetCurrentIrql() < DISPATCH_LEVEL && KeGetCurrentThread()->TlsData != NULL;
}

/* where the linker puts the start values of the threads' own variables */
extern const struct {
    ULONG StartAddressOfRawData;
    ULONG EndAddressOfRawData;
    LONG *AddressOfIndex;
    PVOID AddressOfCallBacks;
    ULONG SizeOfZeroFill;
    ULONG Characteristics;
} _tls_used;
LONG XapiTlsSize;                                    /* set by mainCRTStartup, before the first thread */

#define EXCEPTION_MAXIMUM_PARAMETERS 15
#define EXCEPTION_NONCONTINUABLE 1
#define EXCEPTION_EXECUTE_HANDLER 1
#define EXCEPTION_CONTINUE_SEARCH 0
#define EXCEPTION_CONTINUE_EXECUTION (-1)
typedef struct _EXCEPTION_RECORD {
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    ULONG_PTR ExceptionInformation[EXCEPTION_MAXIMUM_PARAMETERS];
} EXCEPTION_RECORD, *PEXCEPTION_RECORD;
typedef struct _EXCEPTION_POINTERS { PEXCEPTION_RECORD ExceptionRecord; PVOID ContextRecord; } EXCEPTION_POINTERS, *LPEXCEPTION_POINTERS;
typedef LONG (WINAPI *LPTOP_LEVEL_EXCEPTION_FILTER)(LPEXCEPTION_POINTERS);
#define GetExceptionInformation() ((LPEXCEPTION_POINTERS)_exception_info())
extern void *__cdecl _exception_info(void);
NTKERNELAPI void NTAPI RtlRaiseException(PEXCEPTION_RECORD);
#define DMTELL_EXCEPTION 12                          /* our name */

typedef DWORD (WINAPI *LPTHREAD_START_ROUTINE)(LPVOID lpThreadParameter);
typedef VOID (NTAPI *PKSYSTEM_ROUTINE)(LPTHREAD_START_ROUTINE, PVOID);
NTKERNELAPI NTSTATUS NTAPI PsCreateSystemThreadEx(HANDLE *, SIZE_T, SIZE_T, SIZE_T, PDWORD, LPTHREAD_START_ROUTINE, PVOID, BOOLEAN, BOOLEAN, PKSYSTEM_ROUTINE);
NTKERNELAPI __declspec(noreturn) NTSTATUS NTAPI PsTerminateSystemThread(NTSTATUS);
#define CREATE_SUSPENDED 4
#define XBE_SIZE_OF_STACK (*(ULONG *)0x10130)        /* in the head of the program */

/* Somebody who is told of every thread that begins or ends */
typedef VOID (WINAPI *XTHREAD_NOTIFY_PROC)(BOOL fCreate);
typedef struct _XTHREAD_NOTIFICATION {
    LIST_ENTRY Reserved;
    XTHREAD_NOTIFY_PROC pfnNotifyRoutine;
} XTHREAD_NOTIFICATION, *PXTHREAD_NOTIFICATION;

RTL_CRITICAL_SECTION XapiThreadNotifyLock = { { 1, 0, 4, 0, 0, { &XapiThreadNotifyLock.Event.WaitListHead, &XapiThreadNotifyLock.Event.WaitListHead } }, -1, 0, NULL };     /* ours */
LIST_ENTRY XapiThreadNotifyList = { &XapiThreadNotifyList, &XapiThreadNotifyList };                                                                                          /* ours */
LPTOP_LEVEL_EXCEPTION_FILTER g_XapiCurrentTopLevelFilter;       /* the last to be asked about an exception. No source of this program sets it */

/* fCreate: the thread that calls this begins (TRUE) or ends. The routines run in that thread, under the lock */
VOID WINAPI XapiCallThreadNotifyRoutines(BOOL fCreate)
{
    PLIST_ENTRY pEntry;

    RtlEnterCriticalSection(&XapiThreadNotifyLock);
    pEntry = XapiThreadNotifyList.Flink;
    while (pEntry != &XapiThreadNotifyList) {
        PXTHREAD_NOTIFICATION pNotification = (PXTHREAD_NOTIFICATION)pEntry;

        pEntry = pEntry->Flink;                      /* first, because the routine may take itself out */
        pNotification->pfnNotifyRoutine(fCreate);
    }
    RtlLeaveCriticalSection(&XapiThreadNotifyLock);
}

/* As in Windows. Of the flags only "cannot be continued" counts, and more than 15 arguments are cut off */
VOID WINAPI RaiseException(DWORD dwExceptionCode, DWORD dwExceptionFlags, DWORD nNumberOfArguments, const ULONG_PTR *lpArguments)
{
    EXCEPTION_RECORD ExceptionRecord;
    ULONG n;
    ULONG_PTR *s, *d;

    ExceptionRecord.ExceptionCode = dwExceptionCode;
    ExceptionRecord.ExceptionFlags = dwExceptionFlags & EXCEPTION_NONCONTINUABLE;
    ExceptionRecord.ExceptionRecord = NULL;
    ExceptionRecord.ExceptionAddress = (PVOID)RaiseException;
    if (ARGUMENT_PRESENT(lpArguments)) {
        n = nNumberOfArguments;
        if (n > EXCEPTION_MAXIMUM_PARAMETERS)
            n = EXCEPTION_MAXIMUM_PARAMETERS;
        ExceptionRecord.NumberParameters = n;
        s = (ULONG_PTR *)lpArguments;
        d = ExceptionRecord.ExceptionInformation;
        while (n--)
            *d++ = *s++;
    } else {
        ExceptionRecord.NumberParameters = 0;
    }
    RtlRaiseException(&ExceptionRecord);
}

/* From now on (fRegister), or no longer, the routine is told of each thread that begins or ends. The structure belongs to the caller and must stay as long
   as it is registered */
VOID WINAPI XRegisterThreadNotifyRoutine(PXTHREAD_NOTIFICATION pThreadNotification, BOOL fRegister)
{
    RtlEnterCriticalSection(&XapiThreadNotifyLock);
    if (fRegister)
        InsertTailList(&XapiThreadNotifyList, &pThreadNotification->Reserved)
    else
        RemoveEntryList(&pThreadNotification->Reserved)
    RtlLeaveCriticalSection(&XapiThreadNotifyLock);
}

/* Nobody in the thread wants the exception: the debugger is told first; if there is none, or it gives back 0, the game's own filter is asked. Only that can
   let the thread go on. Otherwise the search goes on, and the kernel gets the exception */
LONG WINAPI UnhandledExceptionFilter(LPEXCEPTION_POINTERS ExceptionInfo)
{
    if (DmTell(DMTELL_EXCEPTION, NULL) == 0) {
        if (g_XapiCurrentTopLevelFilter && g_XapiCurrentTopLevelFilter(ExceptionInfo) == EXCEPTION_CONTINUE_EXECUTION)
            return EXCEPTION_CONTINUE_EXECUTION;
    }
    return EXCEPTION_CONTINUE_SEARCH;
}

/* Every thread begins here: its own variables get their start values, then its function runs */
VOID NTAPI XapiThreadStartup(LPTHREAD_START_ROUTINE StartRoutine, PVOID StartContext)
{
    DWORD dwExitCode;

    __try {
        PKTHREAD Thread = KeGetCurrentThread();
        PCHAR TlsData = (PCHAR)Thread->TlsData + sizeof(PVOID);
        ULONG RawDataSize;

        *((PVOID *)TlsData - 1) = TlsData;
        RawDataSize = _tls_used.EndAddressOfRawData - _tls_used.StartAddressOfRawData;
        memcpy(TlsData, (PVOID)_tls_used.StartAddressOfRawData, RawDataSize);
        if (_tls_used.SizeOfZeroFill)
            memset(TlsData + RawDataSize, 0, _tls_used.SizeOfZeroFill);

        XapiCallThreadNotifyRoutines(TRUE);
        dwExitCode = StartRoutine(StartContext);
        XapiCallThreadNotifyRoutines(FALSE);
    } __except (UnhandledExceptionFilter(GetExceptionInformation())) {
        /* never reached: the filter never gives back EXCEPTION_EXECUTE_HANDLER */
    }
    PsTerminateSystemThread(dwExitCode);
}

/* As in Windows; the attributes are not looked at. Stack size 0: as the head of the program says.
   A slip of the original: that the kernel refused is only noticed if the caller is itself a thread of this library. Else the value that is returned
   was never set by this function. */
HANDLE WINAPI CreateThread(LPSECURITY_ATTRIBUTES lpThreadAttributes, DWORD dwStackSize, LPTHREAD_START_ROUTINE lpStartAddress, LPVOID lpParameter, DWORD dwCreationFlags, LPDWORD lpThreadId)
{
    HANDLE hThread;
    NTSTATUS Status;

    if (dwStackSize == 0)
        dwStackSize = XBE_SIZE_OF_STACK;
    Status = PsCreateSystemThreadEx(&hThread, 0, dwStackSize, XapiTlsSize, lpThreadId, lpStartAddress, lpParameter, (BOOLEAN)((dwCreationFlags & CREATE_SUSPENDED) != 0), FALSE, XapiThreadStartup);
    if (!NT_SUCCESS(Status) && XapiIsXapiThread()) {
        XapiSetLastNTError(Status);
        return NULL;
    }
    return hThread;
}

DWORD WINAPI GetCurrentThreadId(void)
{
    return (DWORD)KeGetCurrentThread()->UniqueThread;
}
