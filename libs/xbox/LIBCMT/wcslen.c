/* The length of a text of 16-bit letters.
   After the published source of the runtime (Visual C++ 7.0, crt/src/wcslen.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
typedef unsigned short wchar_t;

unsigned int __cdecl wcslen(const wchar_t *wcs)
{
    const wchar_t *eos = wcs;

    while (*eos++)
        ;
    return (unsigned int)(eos - wcs - 1);
}
