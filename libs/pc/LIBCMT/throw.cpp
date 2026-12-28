// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* What the compiler makes of `throw`: a system exception that carries the object and the table of the types as which it can be caught. The source does not ship with the compiler; written from the
   library's code. The names are Microsoft's, from the library and its records for the debugger. */
#include "cxxeh.h"

/* the filter in unhandld.cpp comes with every program that throws, because this asks for it */
void *__pMyUnhandledExceptionFilter = &__CxxUnhandledExceptionFilter;

/* (the object, the table; both 0 in `throw;`). The compiler knows this function, and calls the table's type _s__ThrowInfo */
extern "C" void __stdcall _CxxThrowException(void *pExceptionObject, _s__ThrowInfo const *pThrowInfo)
{
    static const EHExceptionRecord ExceptionTemplate = {
        EH_EXCEPTION_NUMBER,
        EXCEPTION_NONCONTINUABLE,               /* nobody may simply go on behind the throw */
        NULL,
        NULL,
        EH_EXCEPTION_PARAMETERS,
        { EH_MAGIC_NUMBER1, NULL, NULL }
    };
    EHExceptionRecord ThisException = ExceptionTemplate;

    ThisException.params.pExceptionObject = pExceptionObject;
    ThisException.params.pThrowInfo = (ThrowInfo *)pThrowInfo;
    RaiseException(ThisException.ExceptionCode, ThisException.ExceptionFlags, ThisException.NumberParameters, (PULONG_PTR)&ThisException.params);
}
