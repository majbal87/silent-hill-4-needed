/* Copies a text of 16-bit letters. (wcscat of the same file is not in the program.)
   After the published source of the runtime (Visual C++ 7.0, crt/src/wcscat.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
typedef unsigned short wchar_t;

wchar_t *__cdecl wcscpy(wchar_t *dst, const wchar_t *src)
{
    wchar_t *cp = dst;

    while (*cp++ = *src++)
        ;
    return dst;
}
