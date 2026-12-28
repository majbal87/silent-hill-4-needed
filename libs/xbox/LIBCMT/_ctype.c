/* The questions about letters as functions. Only these two are in the program.
   After the published source of the runtime (Visual C++ 7.0, crt/src/_ctype.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include <ctype.h>
#undef isdigit
#undef isspace

int __cdecl isdigit(int c)
{
    return __mb_cur_max > 1 ? _isctype(c, _DIGIT) : _pctype[c] & _DIGIT;
}

int __cdecl isspace(int c)
{
    return __mb_cur_max > 1 ? _isctype(c, _SPACE) : _pctype[c] & _SPACE;
}
