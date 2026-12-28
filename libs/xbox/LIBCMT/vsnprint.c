/* _vsnprintf: writes a text into memory, at most count letters.
   After the published source of the runtime (Visual C++ 7.0, crt/src/vsprintf.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl _vsnprintf(char *string, size_t count, const char *format, va_list ap)
{
    FILE str;                   /* a stream that is only this piece of memory */
    FILE *outfile = &str;
    int retval;

    outfile->_cnt = (int)count;
    outfile->_flag = _IOWRT | _IOSTRG;
    outfile->_ptr = outfile->_base = string;
    retval = _output(outfile, format, ap);
    if (string != NULL)
        _putc_lk('\0', outfile);
    return retval;
}
