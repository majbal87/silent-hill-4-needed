/* One 16-bit letter into a stream. In a text file it becomes a byte.
   After the published source of the runtime (Visual C++ 7.0, crt/src/fputwc.c), adapted. Copyright (c) 1993-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#include <limits.h>
#include <wchar.h>

wint_t __cdecl _putwc_lk(wchar_t ch, FILE *str)
{
    if (!(str->_flag & _IOSTRG) && (_osfile_safe(_fileno(str)) & FTEXT)) {
        int size, i;
        char mbc[MB_LEN_MAX];

        if ((size = wctomb(mbc, ch)) == -1) {
            errno = EILSEQ;
            return WEOF;
        }
        for (i = 0; i < size; i++) {
            if (_putc_lk(mbc[i], str) == EOF)
                return WEOF;
        }
        return (wint_t)(0xffff & ch);
    }
    if ((str->_cnt -= sizeof(wchar_t)) >= 0)
        return (wint_t)(0xffff & (*((wchar_t *)(str->_ptr))++ = (wchar_t)ch));
    else
        return (wint_t)_flswbuf(ch, str);
}
