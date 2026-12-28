/* Is a letter of a kind?
   After the published source of the runtime (Visual C++ 7.0, crt/src/isctype.c), adapted. Copyright (c) 1991-2001, Microsoft Corporation. All rights reserved. */
#include <ctype.h>

int __cdecl _isctype(int c, int mask)
{
    if ((unsigned)(c + 1) <= 256)
        return _pctype[c] & mask;
    return 0;
}
