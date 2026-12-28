/* realloc. The heap for small blocks is not in the Xbox version (see free.c), but its loop with the lock stayed.
   After the published source of the runtime (Visual C++ 7.0, crt/src/realloc.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

#define __sbh_find_block(block) NULL

void *__cdecl realloc(void *pBlock, size_t newsize)
{
    void *pvReturn;

    if (pBlock == NULL)
        return malloc(newsize);
    if (newsize == 0) {
        free(pBlock);
        return NULL;
    }
    if (__active_heap == __V6_HEAP) {
        void *pHeader;

        for (;;) {
            pvReturn = NULL;
            if (newsize <= _HEAP_MAXREQ) {
                _lock(_HEAP_LOCK);
                __try {
                    pHeader = __sbh_find_block(pBlock);
                } __finally {
                    _unlock(_HEAP_LOCK);
                }
                if (pHeader == NULL) {
                    if (newsize == 0)
                        newsize = 1;
                    newsize = (newsize + BYTES_PER_PARA - 1) & ~(BYTES_PER_PARA - 1);
                    pvReturn = RtlReAllocateHeap(_crtheap, 0, pBlock, newsize);
                }
            }
            if (pvReturn || _newmode == 0)
                return pvReturn;
            if (!_callnewh(newsize))
                return NULL;
        }
    } else {
        for (;;) {
            pvReturn = NULL;
            if (newsize <= _HEAP_MAXREQ) {
                if (newsize == 0)
                    newsize = 1;
                pvReturn = RtlReAllocateHeap(_crtheap, 0, pBlock, newsize);
            }
            if (pvReturn || _newmode == 0)
                return pvReturn;
            if (!_callnewh(newsize))
                return NULL;
        }
    }
}
