/* What the plain C language says about letters and numbers.
   After the published source of the runtime (Visual C++ 7.0, crt/src/nlsdata1.c), adapted. Copyright (c) 1991-2001, Microsoft Corporation. All rights reserved. */
#include <stddef.h>

int __mb_cur_max = 1;                   /* one byte for each letter */
char __decimal_point[] = ".";
size_t __decimal_point_length = 1;
