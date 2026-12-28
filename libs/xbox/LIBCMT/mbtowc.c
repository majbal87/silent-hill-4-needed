/* A byte to a 16-bit letter. The Xbox version knows only the C locale.
   After the published source of the runtime (Visual C++ 7.0, crt/src/mbtowc.c), adapted. Copyright (c) 1990-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl mbtowc(wchar_t *pwc, const char *s, size_t n)
{
    if (!s || n == 0)
        return 0;
    if (!*s) {                  /* the zero at the end */
        if (pwc)
            *pwc = 0;
        return 0;
    }
    if (pwc)
        *pwc = (wchar_t)(unsigned char)*s;
    return sizeof(char);
}
