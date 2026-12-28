/* What a program can replace: it is asked what to do when a mathematical function got a number it cannot take.
   After the published source of the runtime (Visual C++ 7.0, crt/src/merr.c), adapted. Copyright (c) 1991-2001, Microsoft Corporation. All rights reserved. */
#include <math.h>
#undef _matherr

int _matherr_flag = 9876;

int __cdecl _matherr(struct _exception *pexcept)
{
    return 0;
}
