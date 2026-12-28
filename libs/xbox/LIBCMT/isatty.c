/* Does a file number lead to a device?
   After the published source of the runtime (Visual C++ 7.0, crt/src/isatty.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl _isatty(int fh)
{
    if ((unsigned)fh >= (unsigned)_nhandle)
        return 0;
    return (int)(_osfile(fh) & FDEV);
}
