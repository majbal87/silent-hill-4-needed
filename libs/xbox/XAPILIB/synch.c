/* Waiting: for an object of the kernel, or for some time. (The reference: Xapi/synch.c.) */
#include "xapip.h"

/* Waits until the object is set or the time is over (-1: without a limit). Returns the kernel's status as it is, which for the good cases has the numbers of
   Windows: 0 set, 0x102 the time is over, 0xC0 interrupted by a call for this thread (only with bAlertable). -1 is a failure, with the reason in
   GetLastError. If the thread is woken for another reason, it waits on, with the full time again */
DWORD APIENTRY WaitForSingleObjectEx(
    HANDLE hHandle,
    DWORD dwMilliseconds,
    BOOL bAlertable)
{
    NTSTATUS Status;
    LARGE_INTEGER TimeOut;
    PLARGE_INTEGER pTimeOut;

    pTimeOut = XapiFormatTimeOut(&TimeOut,dwMilliseconds);
    do {
        Status = NtWaitForSingleObjectEx(hHandle, UserMode, (BOOLEAN)bAlertable, pTimeOut);
        if (!NT_SUCCESS(Status)) {
            XapiSetLastNTError(Status);
            Status = (NTSTATUS)0xffffffff;
            break;
        }
    } while (bAlertable && Status == STATUS_ALERTED);
    return (DWORD)Status;
}

/* Lets the thread rest. Returns 0, or WAIT_IO_COMPLETION if a call for this thread has woken it (only with bAlertable) */
DWORD APIENTRY SleepEx(
    DWORD dwMilliseconds,
    BOOL bAlertable)
{
    LARGE_INTEGER TimeOut;
    PLARGE_INTEGER pTimeOut;
    NTSTATUS Status;

    pTimeOut = XapiFormatTimeOut(&TimeOut,dwMilliseconds);
    if (pTimeOut == NULL) {             /* without a limit: the farthest time there is, some 29,000 years */
        TimeOut.LowPart = 0x0;
        TimeOut.HighPart = 0x80000000;
        pTimeOut = &TimeOut;
        }

    do {
        Status = KeDelayExecutionThread(UserMode, (BOOLEAN)bAlertable, pTimeOut);
    } while (bAlertable && Status == STATUS_ALERTED);

    return Status == STATUS_USER_APC ? WAIT_IO_COMPLETION : 0;
}

DWORD APIENTRY WaitForSingleObject(
    HANDLE hHandle,
    DWORD dwMilliseconds)
{
    return WaitForSingleObjectEx(hHandle,dwMilliseconds,FALSE);
}

VOID APIENTRY Sleep(DWORD dwMilliseconds)
{
    SleepEx(dwMilliseconds,FALSE);
}
