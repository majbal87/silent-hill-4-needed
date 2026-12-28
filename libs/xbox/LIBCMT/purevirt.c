/* A method without a body was called.
   After the published source of the runtime (Visual C++ 7.0, crt/src/purevirt.c), adapted. Copyright (c) 1992-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#define _RT_PUREVIRT 25

_PVFV __pPurecall = NULL;       /* the program's own handler. The Visual C++ 7.0 source does not have it; the name is mine */

void __cdecl _purecall(void)
{
    if (__pPurecall != NULL)
        (*__pPurecall)();
    _amsg_exit(_RT_PUREVIRT);
}
