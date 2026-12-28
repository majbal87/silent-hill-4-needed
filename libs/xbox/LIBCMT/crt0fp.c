/* Stands in the places of the number routines when a program was linked without them.
   After the published source of the runtime (Visual C++ 7.0, crt/src/crt0fp.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#define _RT_FLOAT 2

void __cdecl _fptrap(void)
{
    _amsg_exit(_RT_FLOAT);
}
