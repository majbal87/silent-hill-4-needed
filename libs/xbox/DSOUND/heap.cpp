/* DirectSound, heap.cpp: two managers of memory, 0x1b6722 to 0x1b6de2.
   CMcpxBufferManager gives sound data its pages in the chip's table. It hands out no memory, only ranges of entries: the chip plays a buffer from its
   own table of 2047 pages, so the pages of a buffer must stand there side by side, wherever they lie in memory.
   CMcpxHeap is a heap in the memory that the chip's own tables leave over at the end of their last page. CMemoryManager::MemAlloc tries it first.
   Both work alike: a list of all ranges in order, used and free; the smallest free one that is large enough is taken, and what comes back is joined
   with its free neighbours. Both remember the largest free one, so that a request that is too large fails at once. */
#include "segments.h"
#include "dsapi.h"

using namespace DirectSound;

CMcpxHeap *CMcpxHeap::m_pHeap = NULL;
DWORD &CMcpxHeap::m_dwHeapSize = g_DirectSoundUsage.dwHeapSize;
DWORD &CMcpxHeap::m_dwHeapUsed = g_DirectSoundUsage.dwHeapUsed;

/* ---------------------------------------------------------------- the chip's table of pages */
CMcpxBufferManager::CMcpxBufferManager(void) : m_dwFreePages(g_DirectSoundUsage.dwFreeBufferPages)
{
    InitializeListHead(&m_lstContexts);
    InitializeListHead(&m_lstUnused);
}

CMcpxBufferManager::~CMcpxBufferManager(void)
{
    MEMFREE(m_paContexts);
    m_dwFreePages = 0;
}

/* One entry more than pages: even if every page stands alone, one entry is left over. */
HRESULT CMcpxBufferManager::Initialize(WORD wPages)
{
    HRESULT hr;
    DWORD i;

    m_dwFreePages = wPages;

    hr = HRFROMP(m_paContexts = MEMALLOC(CMcpxBufferContext, wPages + 1));
    if(SUCCEEDED(hr)) {
        m_pLargestFree = InitializeContext(m_paContexts, 0, wPages, &m_lstContexts);
        for(i = 1; i < (DWORD)wPages + 1; i++) {
            AppendToList(&m_lstUnused, &m_paContexts[i].le);
        }
    }
    return hr;
}

/* Makes an entry stand for a free range and puts it into the list behind pPrevious. */
CMcpxBufferContext *CMcpxBufferManager::InitializeContext(CMcpxBufferContext *pContext, WORD wFirstPage, WORD wPages, PLIST_ENTRY pPrevious)
{
    InsertHeadList(pPrevious, &pContext->le);
    pContext->wFirstPage = wFirstPage;
    pContext->wPages = wPages;
    pContext->dwRefCount = 0;
    pContext->pvAddress = NULL;
    return pContext;
}

/* Enters the memory of a sound in the chip's table and returns its range, or NULL if the table has no room. Two buffers with the same memory share
   one, as the game's voices do that all play from the same bank. */
CMcpxBufferContext *CMcpxBufferManager::Attach(LPVOID pvBuffer, DWORD dwSize)
{
    DWORD dwPages = (((DWORD)pvBuffer & (MCPX_PAGE_SIZE - 1)) + dwSize + (MCPX_PAGE_SIZE - 1)) / MCPX_PAGE_SIZE;
    CMcpxBufferContext *pContext;
    PLIST_ENTRY ple;

    pvBuffer = (LPVOID)((DWORD)pvBuffer & ~(MCPX_PAGE_SIZE - 1));

    AutoIrql();

    for(ple = m_lstContexts.Flink; ple != &m_lstContexts; ple = ple->Flink) {
        pContext = (CMcpxBufferContext *)ple;
        if(pContext->dwRefCount && pvBuffer == pContext->pvAddress && (WORD)dwPages == pContext->wPages) {
            pContext->dwRefCount++;
            return pContext;
        }
    }

    // the range is taken; filling the table needs no lock
    if(pContext = Allocate(pvBuffer, (WORD)dwPages)) {
        __AutoIrql.Lower();
        MapPages(pContext->wFirstPage, pvBuffer, (WORD)dwPages);
    }
    return pContext;
}

/* The counterpart of Attach. The last buffer that lets go frees the range. The entries in the chip's table stay as they are. */
void CMcpxBufferManager::Release(CMcpxBufferContext *pContext)
{
    LPVOID pvAddress;
    DWORD dwPages;
    AutoIrql();

    if(!--pContext->dwRefCount) {
        pvAddress = pContext->pvAddress;
        dwPages = pContext->wPages;
        Free(pContext);
        __AutoIrql.Lower();
        UnmapPages(pvAddress, dwPages);
    }
}

/* Takes the smallest free range that is large enough, and cuts off what it does not need as a free range of its own. Returns NULL if there is none. */
/* The last loop: the question whether the list is empty and the two branches that do the same leave no code of their own (the compiler joins them
   with what stands beside them), but without them the registers of the loop come out the other way round. So both are for the compiler and our guess;
   nobody would write them. */
CMcpxBufferContext *CMcpxBufferManager::Allocate(LPVOID pvAddress, WORD wPages)
{
    CMcpxBufferContext *pBest = NULL;
    CMcpxBufferContext *pContext;
    CMcpxBufferContext *pUnused;
    PLIST_ENTRY ple;

    if(m_pLargestFree && m_pLargestFree->wPages >= wPages) {
        for(ple = m_lstContexts.Flink; ple != &m_lstContexts; ple = ple->Flink) {
            pContext = (CMcpxBufferContext *)ple;
            if(!pContext->dwRefCount && pContext->wPages >= wPages) {
                if(!pBest || pContext->wPages < pBest->wPages) {
                    pBest = pContext;
                }
            }
        }
        if(pBest) {
            if(wPages < pBest->wPages) {
                pUnused = (CMcpxBufferContext *)RemoveEntryList(m_lstUnused.Flink);
                InitializeContext(pUnused, pBest->wFirstPage + wPages, pBest->wPages - wPages, &pBest->le);
                pBest->wPages = wPages;
            }
            pBest->dwRefCount = 1;
            pBest->pvAddress = pvAddress;
            m_dwFreePages -= pBest->wPages;

            if(pBest == m_pLargestFree) {
                m_pLargestFree = NULL;
                if(!IsListEmpty(&m_lstContexts)) {
                    for(ple = m_lstContexts.Flink; ple != &m_lstContexts; ple = ple->Flink) {
                        pContext = (CMcpxBufferContext *)ple;
                        if(!pContext->dwRefCount) {
                            if(!m_pLargestFree) {
                                m_pLargestFree = pContext;
                            } else if(pContext->wPages > m_pLargestFree->wPages) {
                                m_pLargestFree = pContext;
                            }
                        }
                    }
                }
            }
        }
    }
    return pBest;
}

/* Joins a range that has become free with the free ones beside it. */
void CMcpxBufferManager::Free(CMcpxBufferContext *pContext)
{
    CMcpxBufferContext *pOther;

    m_dwFreePages += pContext->wPages;

    while(pContext->le.Flink != &m_lstContexts) {
        pOther = (CMcpxBufferContext *)pContext->le.Flink;
        if(pOther->dwRefCount) {
            break;
        }
        pContext = Merge(pContext, pOther);
    }
    while(pContext->le.Blink != &m_lstContexts) {
        pOther = (CMcpxBufferContext *)pContext->le.Blink;
        if(pOther->dwRefCount) {
            break;
        }
        pContext = Merge(pOther, pContext);
    }
    if(!m_pLargestFree || pContext->wPages > m_pLargestFree->wPages) {
        m_pLargestFree = pContext;
    }
}

/* Gives the pages of the second range to the first and returns the first. */
CMcpxBufferContext *CMcpxBufferManager::Merge(CMcpxBufferContext *pFirst, CMcpxBufferContext *pSecond)
{
    pFirst->wPages += pSecond->wPages;
    MoveToTail(&m_lstUnused, &pSecond->le);
    return pFirst;
}

/* Locks the pages in memory and writes their physical addresses into the chip's table, page by page, so that the interrupt level is never raised for
   long. */
void CMcpxBufferManager::MapPages(DWORD dwFirstPage, LPVOID pvAddress, DWORD dwPages)
{
    DWORD dwPhysicalAddress;
    CIrql Irql;

    MmLockUnlockBufferPages(pvAddress, dwPages * MCPX_PAGE_SIZE, FALSE);

    while(dwPages) {
        dwPhysicalAddress = MmGetPhysicalAddress(pvAddress);

        Irql.Raise();
        MCPX_WAIT_PIO(2);
        MCPX_REG(NV1BA0_PIO_SET_CURRENT_INBUF_SGE) = dwFirstPage;
        MCPX_REG(NV1BA0_PIO_SET_CURRENT_INBUF_SGE_OFFSET) = dwPhysicalAddress;
        Irql.Lower();

        pvAddress = (BYTE *)pvAddress + MCPX_PAGE_SIZE;
        dwFirstPage++;
        dwPages--;
    }
}

void CMcpxBufferManager::UnmapPages(LPVOID pvAddress, DWORD dwPages)
{
    MmLockUnlockBufferPages(pvAddress, dwPages * MCPX_PAGE_SIZE, TRUE);
}

/* ---------------------------------------------------------------- the library's heap */
CMcpxHeap::CMcpxHeap(void)
{
    m_pHeap = this;
    InitializeListHead(&m_lstRegions);
    InitializeListHead(&m_lstBlocks);
}

/* Frees the whole pieces of memory, with the chip's tables in front of the heap's part. The chip is off by then: CMcpxCore's destructor lets go of
   the heap last. */
CMcpxHeap::~CMcpxHeap(void)
{
    CMcpxHeapRegion *pRegion;
    AutoIrql();

    m_pHeap = NULL;
    while((PLIST_ENTRY)(pRegion = (CMcpxHeapRegion *)RemoveEntryList(m_lstRegions.Flink)) != &m_lstRegions) {
        if(pRegion->pvMemory) {
            CMemoryManager::PhysicalFree(pRegion->pvMemory);
        }
    }
    m_dwHeapSize = 0;
    m_dwHeapUsed = 0;
}

/* Writes the head of a free block and puts it into the list behind pPrevious. */
CMcpxHeapBlock *CMcpxHeap::InitializeBlock(LPVOID pvBlock, DWORD dwSize, PLIST_ENTRY pPrevious)
{
    CMcpxHeapBlock *pBlock = (CMcpxHeapBlock *)pvBlock;

    InsertHeadList(pPrevious, &pBlock->le);
    pBlock->dwSize = dwSize;
    pBlock->dwTag = 0;
    return pBlock;
}

/* Takes what is behind the first dwUsed bytes of a piece of memory. Returns TRUE if it did: from now on the heap frees the whole piece when it ends.
   FALSE: the rest is too small, and the caller keeps the piece. */
BOOL CMcpxHeap::AddRegion(LPVOID pvMemory, DWORD dwSize, DWORD dwUsed)
{
    DWORD dwFree;
    BOOL fTaken;
    CMcpxHeapRegion *pRegion;
    CMcpxHeapBlock *pBlock;
    AutoIrql();

    dwFree = dwSize - dwUsed;
    if(fTaken = (dwFree > sizeof(CMcpxHeapRegion) + MCPX_HEAP_MIN_BLOCK)) {
        pRegion = (CMcpxHeapRegion *)((BYTE *)pvMemory + dwUsed);
        pRegion->pvMemory = pvMemory;
        AppendToList(&m_lstRegions, &pRegion->le);

        pBlock = InitializeBlock(pRegion + 1, dwFree - sizeof(CMcpxHeapRegion), &m_lstBlocks);
        if(!m_pLargestFree || pBlock->dwSize > m_pLargestFree->dwSize) {
            m_pLargestFree = pBlock;
        }
        m_dwHeapSize += dwSize;
    }
    return fTaken;
}

/* Returns NULL if no block is large enough. The memory is not cleared. */
LPVOID CMcpxHeap::Alloc(DWORD dwSize)
{
    CMcpxHeapBlock *pBest = NULL;
    CMcpxHeapBlock *pBlock;
    PLIST_ENTRY ple;
    AutoIrql();

    dwSize = (dwSize + sizeof(CMcpxHeapBlock) + 7) / 8 * 8;     // with the head, rounded up to a multiple of 8

    if(m_pLargestFree && m_pLargestFree->dwSize >= dwSize) {
        for(ple = m_lstBlocks.Flink; ple != &m_lstBlocks; ple = ple->Flink) {
            pBlock = (CMcpxHeapBlock *)ple;
            if(!pBlock->dwTag && pBlock->dwSize >= dwSize) {
                if(!pBest || pBlock->dwSize < pBest->dwSize) {
                    pBest = pBlock;
                }
            }
        }
        if(pBest) {
            if(dwSize + MCPX_HEAP_MIN_BLOCK < pBest->dwSize) {
                InitializeBlock((BYTE *)pBest + dwSize, pBest->dwSize - dwSize, &pBest->le);
                pBest->dwSize = dwSize;
            }
            pBest->dwTag = MEMORY_FROM_HEAP;

            if(pBest == m_pLargestFree) {
                m_pLargestFree = NULL;
                for(ple = m_lstBlocks.Flink; ple != &m_lstBlocks; ple = ple->Flink) {
                    pBlock = (CMcpxHeapBlock *)ple;
                    if(!pBlock->dwTag) {
                        if(!m_pLargestFree || pBlock->dwSize > m_pLargestFree->dwSize) {
                            m_pLargestFree = pBlock;
                        }
                    }
                }
            }
            m_dwHeapUsed += pBest->dwSize;
            AddRef();
        }
    }
    return pBest ? pBest + 1 : NULL;
}

/* The last block that goes takes the heap with it, if nobody else holds it: Release at the end can delete this object. */
void CMcpxHeap::Free(LPVOID pvBuffer)
{
    CMcpxHeapBlock *pBlock = (CMcpxHeapBlock *)pvBuffer - 1;
    CMcpxHeapBlock *pOther;
    AutoIrql();

    m_dwHeapUsed -= pBlock->dwSize;
    pBlock->dwTag = 0;

    // Two regions do not lie side by side, so free blocks beside each other in the list can be apart in memory.
    while(pBlock->le.Flink != &m_lstBlocks) {
        pOther = (CMcpxHeapBlock *)pBlock->le.Flink;
        if(pOther->dwTag || (CMcpxHeapBlock *)((BYTE *)pBlock + pBlock->dwSize) != pOther) {
            break;
        }
        pBlock = Merge(pBlock, pOther);
    }
    while(pBlock->le.Blink != &m_lstBlocks) {
        pOther = (CMcpxHeapBlock *)pBlock->le.Blink;
        if(pOther->dwTag || (CMcpxHeapBlock *)((BYTE *)pOther + pOther->dwSize) != pBlock) {
            break;
        }
        pBlock = Merge(pOther, pBlock);
    }
    if(!m_pLargestFree || pBlock->dwSize > m_pLargestFree->dwSize) {
        m_pLargestFree = pBlock;
    }
    Release();
}

/* The second block becomes a part of the first, which is returned. */
CMcpxHeapBlock *CMcpxHeap::Merge(CMcpxHeapBlock *pFirst, CMcpxHeapBlock *pSecond)
{
    pFirst->dwSize += pSecond->dwSize;
    RemoveEntryList(&pSecond->le);
    return pFirst;
}
