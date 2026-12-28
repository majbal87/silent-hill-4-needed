/* Ends the program with one of the runtime's own errors.
   After the published source of the runtime (Visual C++ 7.0, crt/src/crt0.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void(__cdecl *_aexit_rtn)(int) = _exit;

void __cdecl _amsg_exit(int rterrnum)
{
    _FF_MSGBANNER();
    _NMSG_WRITE(rterrnum);
    _aexit_rtn(255);
}
