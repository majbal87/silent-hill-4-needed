/* The error number of each thread, and the result of a read or write that went on in the background. The whole file, as far as the program has it (the reference: Xapi/error.c). */
typedef void *HANDLE;
typedef unsigned long DWORD;
typedef unsigned char UCHAR;
typedef long NTSTATUS;
typedef int BOOL;
#define NULL 0
#define FALSE 0
#define TRUE 1
#define STATUS_PENDING 0x103
#define INFINITE 0xffffffff
#define WAIT_TIMEOUT 0x102
#define ERROR_IO_INCOMPLETE 996
#define DISPATCH_LEVEL 2

typedef struct _OVERLAPPED {
    DWORD Internal;       /* the status of the kernel */
    DWORD InternalHigh;   /* how many bytes were moved */
    DWORD Offset;
    DWORD OffsetHigh;
    HANDLE hEvent;
} OVERLAPPED;

typedef struct { char before[0x28]; void *TlsData; } KTHREAD;

DWORD __stdcall WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds);
__declspec(dllimport) DWORD __stdcall RtlNtStatusToDosError(NTSTATUS Status);

/* The kernel keeps these two in the segment fs. Most likely in assembly in the original's headers as well: the reads stay in the program although nothing uses what they give;
   the compiler's own way to read fs from C (__readfsbyte, __readfsdword) leaves them out then. */
static __forceinline UCHAR KeGetCurrentIrql(void) { __asm movzx eax, byte ptr fs:[24h] }
static __forceinline KTHREAD *KeGetCurrentThread(void) { __asm mov eax, fs:[28h] }

static __forceinline BOOL XapiIsXapiThread(void)
{
    return KeGetCurrentIrql() < DISPATCH_LEVEL && KeGetCurrentThread()->TlsData != NULL;
}

__declspec(thread) DWORD XapiLastErrorCode = 0;

DWORD __stdcall GetLastError(void)
{
    if (!XapiIsXapiThread()) {
        /* a message of the developers' version stood here */
    }
    return XapiLastErrorCode;
}

void __stdcall SetLastError(DWORD dwErrCode)
{
    if (!XapiIsXapiThread()) {
        /* here too */
    }
    XapiLastErrorCode = dwErrCode;
}

/* Turns the kernel's status into an error number of Windows, notes it for GetLastError and returns it */
DWORD __stdcall XapiSetLastNTError(NTSTATUS Status)
{
    DWORD dwErrorCode = RtlNtStatusToDosError(Status);

    SetLastError(dwErrorCode);
    return dwErrorCode;
}

/* Has the read or write come to its end? With bWait it waits for that. Returns TRUE if it went well, and how many bytes were moved; FALSE with
   ERROR_IO_INCOMPLETE if it is still under way.
   Without an event of its own it waits for the file, which tells the end of any read or write on it */
BOOL __stdcall GetOverlappedResult(HANDLE hFile, OVERLAPPED *lpOverlapped, DWORD *lpNumberOfBytesTransferred, BOOL bWait)
{
    DWORD WaitReturn;

    if (lpOverlapped->Internal == STATUS_PENDING) {
        if (bWait)
            WaitReturn = WaitForSingleObject(lpOverlapped->hEvent ? lpOverlapped->hEvent : hFile, INFINITE);
        else
            WaitReturn = WAIT_TIMEOUT;
        if (WaitReturn == WAIT_TIMEOUT) {
            SetLastError(ERROR_IO_INCOMPLETE);
            return FALSE;
        }
        if (WaitReturn != 0)
            return FALSE;
    }
    *lpNumberOfBytesTransferred = lpOverlapped->InternalHigh;
    if ((NTSTATUS)lpOverlapped->Internal >= 0)
        return TRUE;
    XapiSetLastNTError(lpOverlapped->Internal);
    return FALSE;
}
