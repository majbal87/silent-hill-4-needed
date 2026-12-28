// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* The ways out when C++ exceptions go wrong: terminate(), unexpected(), and _inconsistency() for tables that contradict each other. Each calls a function that the program can choose, and none of them may
   come back. The source does not ship with the compiler; written from the library's code. The names are Microsoft's, from the library and its records for the debugger. */
#include "cxxeh.h"
#include <stdlib.h>
#include <mtdll.h>

/* the program's own functions are kept for each thread by itself (set_terminate, set_unexpected) */
#define __pTerminate    ((terminate_function)_getptd()->_terminate)
#define __pUnexpected   ((unexpected_function)_getptd()->_unexpected)

typedef void (__cdecl *_inconsistency_function)();
_inconsistency_function __pInconsistency = &terminate;

/* Ends the program: the function of set_terminate first, and abort if that comes back or throws */
void __cdecl terminate(void)
{
    if (__pTerminate != NULL) {
        __try {
            __pTerminate();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    abort();
}

/* For a function that throws what its throw(...) does not allow. The function of set_unexpected may throw something else, so nothing is caught here */
void __cdecl unexpected(void)
{
    if (__pUnexpected != NULL)
        __pUnexpected();
    terminate();
}

/* The exception code calls it when its tables make no sense: they were written over, or they are not this compiler's */
void __cdecl _inconsistency(void)
{
    if (__pInconsistency != NULL) {
        __try {
            __pInconsistency();
        } __except (EXCEPTION_EXECUTE_HANDLER) {
        }
    }
    terminate();
}
