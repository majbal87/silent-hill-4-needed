/* The x87 counts with 53 bits, like a double. Written from the program's instructions.
   The published source of the runtime has the same function in crt/src/intel/fp8.c: Copyright (c) 1993-2001, Microsoft Corporation. All rights reserved. */
#include <float.h>

void __cdecl _setdefaultprecision(void)
{
    _controlfp(_PC_53, _MCW_PC);
}
