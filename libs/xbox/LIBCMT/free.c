/* free. The heap for small blocks is not in the Xbox version: looking for the block there always gives "not found", but the lock around it stayed.
   After the published source of the runtime (Visual C++ 7.0, crt/src/free.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

#define __sbh_find_block(block) NULL

void __cdecl free(void *pBlock)
{
    if (pBlock == NULL)
        return;
    if (__active_heap == __V6_HEAP) {
        void *pHeader;

        _lock(_HEAP_LOCK);
        __try {
            pHeader = __sbh_find_block(pBlock);
        } __finally {
            _unlock(_HEAP_LOCK);
        }
        if (pHeader == NULL)
            HeapFree(_crtheap, 0, pBlock);
    } else {
        HeapFree(_crtheap, 0, pBlock);
    }
}
