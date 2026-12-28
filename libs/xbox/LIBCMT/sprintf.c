/* sprintf: writes a text into memory, without a limit.
   After the published source of the runtime (Visual C++ 7.0, crt/src/sprintf.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#include <limits.h>

int __cdecl sprintf(char *string, const char *format, ...)
{
    FILE str;                   /* a stream that is only this piece of memory */
    FILE *outfile = &str;
    va_list arglist;
    int retval;

    va_start(arglist, format);
    outfile->_cnt = INT_MAX;
    outfile->_flag = _IOWRT | _IOSTRG;
    outfile->_ptr = outfile->_base = string;
    retval = _output(outfile, format, arglist);
    if (string != NULL)
        _putc_lk('\0', outfile);
    return retval;
}
