/* operator new: memory from the heap. If there is none, the program's new handler is asked (that is the 1).
   After the published source of the runtime (Visual C++ 7.0, crt/src/new.cpp), adapted. Copyright (c) 1990-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void *operator new(size_t cb)
{
    void *res = _nh_malloc(cb, 1);

    return res;
}
