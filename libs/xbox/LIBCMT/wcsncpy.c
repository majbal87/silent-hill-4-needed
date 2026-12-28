/* Copies at most count 16-bit letters; if the text is shorter, zeros fill the rest.
   After the published source of the runtime (Visual C++ 7.0, crt/src/wcsncpy.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include <stddef.h>

wchar_t *__cdecl wcsncpy(wchar_t *dest, const wchar_t *source, size_t count)
{
    wchar_t *start = dest;

    while (count && (*dest++ = *source++))
        count--;
    if (count)
        while (--count)
            *dest++ = L'\0';
    return start;
}
