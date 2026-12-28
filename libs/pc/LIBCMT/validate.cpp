// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* Asking the system whether an address can be read, written or called, before the runtime uses one that came from somewhere else. The sources do not ship with the compiler; written from the
   library's code. The names are Microsoft's, from the library and its records for the debugger. */
#include "cxxeh.h"

/* All three return TRUE if it can be done. size is in bytes; without it, 1 (cxxeh.h) */
BOOL _ValidateRead(const void *data, unsigned int size)
{
    BOOL fValid = TRUE;

    if (IsBadReadPtr(data, size))
        fValid = FALSE;
    return fValid;
}

BOOL _ValidateWrite(void *data, unsigned int size)
{
    BOOL fValid = TRUE;

    if (IsBadWritePtr(data, size))
        fValid = FALSE;
    return fValid;
}

BOOL _ValidateExecute(FARPROC code)
{
    BOOL fValid = TRUE;

    if (IsBadCodePtr(code))
        fValid = FALSE;
    return fValid;
}
