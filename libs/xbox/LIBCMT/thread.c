/* What the runtime does when a thread begins or ends.
   After the published source of the runtime (Visual C++ 7.0, crt/src/thread.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void __cdecl _freeptd(_ptiddata);
extern _PVFV _FPmtinit;         /* set when the number routines are in the program */
extern _PVFV _FPmtterm;

void __stdcall _mtxthreadnotification(int fCreate)
{
    if (fCreate) {
        if (_FPmtinit != NULL)
            (*_FPmtinit)();
    } else {
        if (_FPmtterm != NULL)
            (*_FPmtterm)();
        _freeptd(NULL);
    }
}
