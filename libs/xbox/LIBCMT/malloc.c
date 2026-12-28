/* malloc, and asking the new handler when there is no memory left.
   After the published source of the runtime (Visual C++ 7.0, crt/src/malloc.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void *__cdecl _heap_alloc(size_t size);

void *__cdecl malloc(size_t size)
{
    return _nh_malloc(size, _newmode);
}

void *__cdecl _nh_malloc(size_t size, int nhFlag)
{
    void *pvReturn;

    if (size > _HEAP_MAXREQ)
        return NULL;
    for (;;) {
        if (size <= _HEAP_MAXREQ)
            pvReturn = _heap_alloc(size);
        else
            pvReturn = NULL;
        if (pvReturn || nhFlag == 0)
            return pvReturn;
        if (!_callnewh(size))   /* the new handler may have made room: then once more */
            return NULL;
    }
}

void *__cdecl _heap_alloc(size_t size)
{
    if (size == 0)
        size = 1;
    if (__active_heap != __SYSTEM_HEAP)
        size = (size + BYTES_PER_PARA - 1) & ~(BYTES_PER_PARA - 1);
    return RtlAllocateHeap(_crtheap, 0, size);
}
