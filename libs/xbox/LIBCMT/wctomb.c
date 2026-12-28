/* A 16-bit letter to one byte. The Xbox version knows only the C locale: up to 255.
   After the published source of the runtime (Visual C++ 7.0, crt/src/wctomb.c), adapted. Copyright (c) 1990-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl wctomb(char *s, wchar_t wchar)
{
    if (!s)
        return 0;
    if (wchar > 255) {
        errno = EILSEQ;
        return -1;
    }
    *s = (char)wchar;
    return sizeof(char);
}
