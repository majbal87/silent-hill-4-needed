/* DirectSound, dspdma.cpp: the memory of the sound chip's two signal processors, 0x1b9b67 to 0x1b9db3. They see the box's memory only through a table
   of pages, which begins with the memory that a processor shares with us (CMcpxCore::m_aMemory, the pieces ..._SCRATCH). The first processor's table
   has free entries behind it for more: MapMemory and AllocateImage fill them.
   Each processor has one object of this class; gpdsp.cpp and epdsp.cpp decide what stands in the memory.
   Written from the program's bytes; all names are ours. */
#include "segments.h"
#include "dsapi.h"
#include "mcpx.h"

using namespace DirectSound;

CMcpxDspDma::CMcpxDspDma(DWORD nDsp)
{
    m_dwPageCount = 0;
    m_nDsp = nDsp;
    memset(&m_ctxImage, 0, sizeof(m_ctxImage));
}

CMcpxDspDma::~CMcpxDspDma(void)
{
    if(m_ctxImage.VirtualAddress && m_ctxImage.Size) {
        MmLockUnlockBufferPages(m_ctxImage.VirtualAddress, m_ctxImage.Size, TRUE);
        POOLFREE(m_ctxImage.VirtualAddress);
    }
}

// Enters the shared memory page by page in the table and tells the chip where the table is. dwFreePages: so many entries at its end stay empty for later.
void CMcpxDspDma::Initialize(DWORD dwFreePages)
{
    MCPX_PAGE *paPages;
    BYTE *pbScratch;
    DWORD dwSize;
    DWORD dwMapped;
    DWORD dwMemory;
    DWORD i;

    dwMemory = (m_nDsp == MCPX_DSP_GP) ? MCPX_MEMORY_GP_SCRATCH : MCPX_MEMORY_EP_SCRATCH;
    m_pScratch = &CMcpxCore::m_aMemory[dwMemory];
    m_pPages = &CMcpxCore::m_aMemory[dwMemory + 1];     // ..._SCRATCH_PAGES follows ..._SCRATCH
    m_dwPageCount = (WORD)(m_pPages->Size / sizeof(MCPX_PAGE));
    m_dwFreePages = dwFreePages;

    paPages = (MCPX_PAGE *)m_pPages->VirtualAddress;
    dwSize = m_pScratch->Size;
    dwMapped = 0;
    pbScratch = (BYTE *)m_pScratch->VirtualAddress;

    for(i = 0; i < m_dwPageCount - dwFreePages; i++) {
        paPages[i].dwAddress = CMcpxCore::MapPage(&pbScratch, &dwSize, &dwMapped);
        paPages[i].dwControl = 0;
    }

    if(m_nDsp) {                                        // MCPX_DSP_GP
        MCPX_REG(NV_PAPU_GPSADDR) = m_pPages->PhysicalAddress;
        MCPX_REG(NV_PAPU_GPSMAXSGE) = m_dwPageCount - m_dwFreePages;
    } else {
        MCPX_REG(NV_PAPU_EPSADDR) = m_pPages->PhysicalAddress;
        MCPX_REG(NV_PAPU_EPSMAXSGE) = m_dwPageCount;
    }
}

// Shows the first processor more memory, one page for each context. *pdwDspAddress: where it finds the first of them, in bytes. It must not be called
// for the second one: the table is always the first one's.
void CMcpxDspDma::MapMemory(const MCPX_ALLOC_CONTEXT *paContexts, DWORD dwCount, DWORD *pdwDspAddress)
{
    DWORD dwFirst = m_dwPageCount - m_dwFreePages;
    MCPX_PAGE *paPages;
    DWORD i;

    m_dwFreePages -= dwCount;
    paPages = (MCPX_PAGE *)CMcpxCore::m_aMemory[MCPX_MEMORY_GP_SCRATCH_PAGES].VirtualAddress;

    for(i = 0; i < dwCount; i++) {
        paPages[dwFirst + i].dwAddress = paContexts[i].PhysicalAddress;
        paPages[dwFirst + i].dwControl = 0;
    }

    MCPX_REG(NV_PAPU_GPSMAXSGE) = m_dwPageCount - m_dwFreePages;
    *pdwDspAddress = dwFirst * MCPX_PAGE_SIZE;
}

// Copies into the shared memory. dwOffset: in bytes from its begin.
void CMcpxDspDma::WriteScratch(DWORD dwOffset, LPCVOID pvData, DWORD dwSize)
{
    memcpy((BYTE *)m_pScratch->VirtualAddress + dwOffset, pvData, dwSize);
}

// Memory for the effects to work in, behind the pages that are there already. A smaller image keeps the memory of the larger one before it. dwSize
// should be a multiple of a page: a rest is allocated, but the processor does not see it.
// BUG (original): if there is no memory for the larger piece, the old one is neither kept nor freed, and m_ctxImage has the new size without an
// address.
HRESULT CMcpxDspDma::AllocateImage(DWORD dwSize)
{
    DWORD dwFirst = m_dwPageCount - m_dwFreePages;
    MCPX_PAGE *paPages = (MCPX_PAGE *)CMcpxCore::m_aMemory[MCPX_MEMORY_GP_SCRATCH_PAGES].VirtualAddress;
    DWORD dwPages = dwSize / MCPX_PAGE_SIZE;
    MCPX_ALLOC_CONTEXT ctxOld;
    DWORD i;

    if(dwPages > m_dwFreePages) {
        goto NoMemory;
    }

    if(m_ctxImage.Size < dwSize) {
        ctxOld = m_ctxImage;

        m_ctxImage.Size = dwSize;
        m_ctxImage.VirtualAddress = CMemoryManager::PoolAlloc(DSOUND_DATA_POOL_TAG, dwSize, TRUE);
        if(!m_ctxImage.VirtualAddress) {
            goto NoMemory;
        }
        MmLockUnlockBufferPages(m_ctxImage.VirtualAddress, dwSize, FALSE);

        // the pages do not lie side by side in physical memory; the table makes one stretch of them
        for(i = 0; i < dwPages; i++) {
            paPages[dwFirst + i].dwAddress = MmGetPhysicalAddress((BYTE *)m_ctxImage.VirtualAddress + i * MCPX_PAGE_SIZE);
            paPages[dwFirst + i].dwControl = 0;
        }
        MCPX_REG(NV_PAPU_GPSMAXSGE) = m_dwPageCount - m_dwFreePages + dwPages;

        if(ctxOld.Size) {
            MmLockUnlockBufferPages(ctxOld.VirtualAddress, ctxOld.Size, TRUE);
            POOLFREE(ctxOld.VirtualAddress);
        }
    }
    return DS_OK;

NoMemory:
    return E_OUTOFMEMORY;
}
