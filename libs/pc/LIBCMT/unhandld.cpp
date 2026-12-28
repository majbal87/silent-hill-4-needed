// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* A C++ exception that nobody catches must end in terminate(). The system calls a filter for every exception that nobody took; the runtime puts its own there when the program starts, and puts the old one
   back at the end. The source does not ship with the compiler; written from the library's code. The names are Microsoft's, from the library and its records for the debugger. */
#include "cxxeh.h"
#include <internal.h>

int __CxxSetUnhandledExceptionFilter(void);
void __CxxRestoreUnhandledExceptionFilter(void);

/* one entry each for the lists that the runtime walks at the start and at the end */
#pragma data_seg(".CRT$XIY")
static _PIFV pinit = &__CxxSetUnhandledExceptionFilter;
#pragma data_seg(".CRT$XTB")
static _PVFV pterm = &__CxxRestoreUnhandledExceptionFilter;
#pragma data_seg()

static LPTOP_LEVEL_EXCEPTION_FILTER pOldExceptFilter;

/* The filter. For an exception that is not C++'s own it asks the one that was there before */
LONG WINAPI __CxxUnhandledExceptionFilter(LPEXCEPTION_POINTERS pPtrs)
{
    if (PER_IS_MSVC_EH((EHExceptionRecord *)pPtrs->ExceptionRecord))
        terminate();
    if (pOldExceptFilter != NULL && _ValidateExecute((FARPROC)pOldExceptFilter))
        return pOldExceptFilter(pPtrs);
    return EXCEPTION_CONTINUE_SEARCH;
}

/* 0: the start of the program may go on */
int __CxxSetUnhandledExceptionFilter(void)
{
    pOldExceptFilter = SetUnhandledExceptionFilter(&__CxxUnhandledExceptionFilter);
    return 0;
}

void __CxxRestoreUnhandledExceptionFilter(void)
{
    SetUnhandledExceptionFilter(pOldExceptFilter);
}
