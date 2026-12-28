/* The language that is set. In the Xbox version always the plain C one: zeros. From the published source.
   The published source is crt/src/nlsdata2.c of Visual C++ 7.0: Copyright (c) 1991-2001, Microsoft Corporation. All rights reserved. */
#include <locale.h>

unsigned long __lc_handle[LC_MAX - LC_MIN + 1] = { 0, 0, 0, 0, 0, 0 };
unsigned int __lc_codepage = 0;
unsigned int __lc_collate_cp = 0;       /* the code page for sorting. Nothing reads it; the program has the 4 bytes for it */
int __lc_clike = 1;                     /* the first 127 letters are as in plain C. Nothing reads it: the place, 0x330930, is the only number 1 of this library that nothing else explains.
                                           Not explained: behind it stand 12 zeros, and 16 in front of __lc_handle, where our files would leave no room */
