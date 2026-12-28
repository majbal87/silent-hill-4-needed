/* printf.
   After the published source of the runtime (Visual C++ 7.0, crt/src/printf.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl printf(const char *format, ...)
{
    va_list arglist;
    int buffing;
    int retval;

    va_start(arglist, format);
    _lock_file2(1, stdout);
    __try {
        buffing = _stbuf(stdout);
        retval = _output(stdout, format, arglist);
        _ftbuf(buffing, stdout);
    } __finally {
        _unlock_file2(1, stdout);
    }
    return retval;
}
