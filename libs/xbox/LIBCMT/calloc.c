/* Memory from the heap, set to zero.
   After the published source of the runtime (Visual C++ 7.0, crt/src/calloc.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void *__cdecl calloc(size_t num, size_t size)
{
    void *pvReturn;

    size = size * num;
    if (size == 0)
        size = 1;
    for (;;) {
        pvReturn = NULL;
        if (size <= _HEAP_MAXREQ) {
            if (__active_heap == __V6_HEAP)
                size = (size + BYTES_PER_PARA - 1) & ~(BYTES_PER_PARA - 1);
            pvReturn = RtlAllocateHeap(_crtheap, HEAP_ZERO_MEMORY, size);
        }
        if (pvReturn || _newmode == 0)
            return pvReturn;
        if (!_callnewh(size))
            return NULL;
    }
}
