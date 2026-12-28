/* A to Z becomes a to z.
   After the published source of the runtime (Visual C++ 7.0, crt/src/tolower.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include <ctype.h>
#undef tolower

int __cdecl tolower(int c)
{
    return isupper(c) ? c - 'A' + 'a' : c;
}
