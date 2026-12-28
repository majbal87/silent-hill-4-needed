/* _snwprintf: writes a text of 16-bit letters into memory, at most count letters.
   After the published source of the runtime (Visual C++ 7.0, crt/src/swprintf.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl _snwprintf(wchar_t *string, size_t count, const wchar_t *format, ...)
{
    FILE str;                   /* a stream that is only this piece of memory */
    FILE *outfile = &str;
    va_list arglist;
    int retval;

    va_start(arglist, format);
    outfile->_flag = _IOWRT | _IOSTRG;
    outfile->_ptr = outfile->_base = (char *)string;
    outfile->_cnt = (int)(count * sizeof(wchar_t));
    retval = _woutput(outfile, format, arglist);
    _putc_lk('\0', outfile);    /* the zero at the end has two bytes */
    _putc_lk('\0', outfile);
    return retval;
}
