/* Makes a lock. The kernel knows no spinning, so the count is not used; the way over a pointer is left from Windows.
   After the published source of the runtime (Visual C++ 7.0, crt/src/initcrit.c), adapted. Copyright (c) 1999-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#include <excpt.h>
#define STATUS_NO_MEMORY 0xC0000017
#define ERROR_NOT_ENOUGH_MEMORY 8

typedef int(__stdcall *PFN_INIT_CRITSEC_AND_SPIN_COUNT)(PCRITICAL_SECTION, DWORD);

static int __stdcall __crtInitCritSecNoSpinCount(PCRITICAL_SECTION lpCriticalSection, DWORD dwSpinCount)
{
    RtlInitializeCriticalSection(lpCriticalSection);
    return TRUE;
}

int __cdecl __crtInitCritSecAndSpinCount(PCRITICAL_SECTION lpCriticalSection, DWORD dwSpinCount)
{
    static PFN_INIT_CRITSEC_AND_SPIN_COUNT __crtInitCritSecAndSpinCount = NULL;
    int ret;

    if (__crtInitCritSecAndSpinCount == NULL)
        __crtInitCritSecAndSpinCount = __crtInitCritSecNoSpinCount;
    __try {
        ret = __crtInitCritSecAndSpinCount(lpCriticalSection, dwSpinCount);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        if (GetExceptionCode() == STATUS_NO_MEMORY)
            SetLastError(ERROR_NOT_ENOUGH_MEMORY);
        ret = FALSE;
    }
    return ret;
}
