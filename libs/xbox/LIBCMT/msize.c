/* How large a piece of memory from the heap is.
   After the published source of the runtime (Visual C++ 7.0, crt/src/msize.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

#define __sbh_find_block(block) NULL

size_t __cdecl _msize(void *pblock)
{
    size_t retval;

    if (__active_heap == __V6_HEAP) {
        void *pHeader;

        _lock(_HEAP_LOCK);
        __try {
            pHeader = __sbh_find_block(pblock);
        } __finally {
            _unlock(_HEAP_LOCK);
        }
        if (pHeader == NULL)
            retval = RtlSizeHeap(_crtheap, 0, pblock);
    } else {
        retval = RtlSizeHeap(_crtheap, 0, pblock);
    }
    return retval;
}
