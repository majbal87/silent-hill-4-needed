/* DirectSound: two managers of memory (heap.cpp). dsapi.h takes this file in. All names but CMcpxHeap's place are ours. */
#ifndef DSOUND_HEAP_H
#define DSOUND_HEAP_H

namespace DirectSound
{
    /* Pages of sound that the chip may play from: a range of entries in its table of pages. */
    struct CMcpxBufferContext {
        LIST_ENTRY le;                                  /* 00 */
        WORD wFirstPage;                                /* 08 */
        WORD wPages;                                    /* 0a */
        DWORD dwRefCount;                               /* 0c  0: free */
        LPVOID pvAddress;                               /* 10 */
    };
    class CMcpxBufferManager {
        LIST_ENTRY m_lstContexts;                       /* 04  the whole table, free and used ranges, in the order of their pages */
        LIST_ENTRY m_lstUnused;                         /* 0c  entries of m_paContexts that stand for nothing now */
        CMcpxBufferContext *m_paContexts;               /* 14 */
        CMcpxBufferContext *m_pLargestFree;             /* 18  NULL: the table is full */
        DWORD &m_dwFreePages;                           /* 1c */

        CMcpxBufferContext *InitializeContext(CMcpxBufferContext *pContext, WORD wFirstPage, WORD wPages, PLIST_ENTRY pPrevious);
        CMcpxBufferContext *Allocate(LPVOID pvAddress, WORD wPages);
        CMcpxBufferContext *Merge(CMcpxBufferContext *pFirst, CMcpxBufferContext *pSecond);
        void Free(CMcpxBufferContext *pContext);
        static void __stdcall MapPages(DWORD dwFirstPage, LPVOID pvAddress, DWORD dwPages);
        static void __stdcall UnmapPages(LPVOID pvAddress, DWORD dwPages);
    public:
        CMcpxBufferManager(void);
        virtual ~CMcpxBufferManager(void);
        HRESULT Initialize(WORD wPages);
        CMcpxBufferContext *Attach(LPVOID pvBuffer, DWORD dwSize);
        void Release(CMcpxBufferContext *pContext);
    };

    /* A heap in the memory that the chip's own tables leave over at the end of their pages. Every block holds a reference, so the heap lives as long
       as something is in it. */
    struct CMcpxHeapRegion {
        LIST_ENTRY le;                                  /* 00 */
        LPVOID pvMemory;                                /* 08  the whole piece, freed when the heap ends */
    };
    struct CMcpxHeapBlock {
        LIST_ENTRY le;                                  /* 00 */
        DWORD dwSize;                                   /* 08  in bytes, with this head */
        DWORD dwTag;                                    /* 0c  0: free, else MEMORY_FROM_HEAP. CMemoryManager::MemFree finds it in front of the memory */
    };
    #define MCPX_HEAP_MIN_BLOCK 0x50                    /* a smaller rest stays with the block */
    class CMcpxHeap : public CRefCount {
        LIST_ENTRY m_lstRegions;                        /* 08 */
        LIST_ENTRY m_lstBlocks;                         /* 10  used and free ones; those of one region stand by address */
        CMcpxHeapBlock *m_pLargestFree;                 /* 18 */
        static DWORD &m_dwHeapSize;
        static DWORD &m_dwHeapUsed;

        CMcpxHeapBlock *InitializeBlock(LPVOID pvBlock, DWORD dwSize, PLIST_ENTRY pPrevious);
        CMcpxHeapBlock *Merge(CMcpxHeapBlock *pFirst, CMcpxHeapBlock *pSecond);
    public:
        static CMcpxHeap *m_pHeap;
        CMcpxHeap(void);
        virtual ~CMcpxHeap(void);
        BOOL AddRegion(LPVOID pvMemory, DWORD dwSize, DWORD dwUsed);
        LPVOID Alloc(DWORD dwSize);
        void Free(LPVOID pvBuffer);
    };
}
/* the word in front of each piece of memory tells where it came from */
#define MEMORY_FROM_POOL 'loop'
#define MEMORY_FROM_HEAP 'pols'
#endif
