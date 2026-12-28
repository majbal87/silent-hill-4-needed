/* What operator new does when there is no memory: the program's own handler, if it set one.
   After the published source of the runtime (Visual C++ 7.0, crt/src/handler.cpp), adapted. Copyright (c) 1990-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
typedef int(__cdecl *_PNH)(size_t);

_PNH _pnhHeap;

extern "C" int __cdecl _callnewh(size_t size)
{
    _PNH pnh = _pnhHeap;

    if (pnh == NULL || (*pnh)(size) == 0)
        return 0;
    return 1;
}
