/* DirectSound, gpdsp.cpp: the chip's first signal processor (GP). It works the effects, for instance the reverb, on the 32 sums of the voices. The
   programs of the effects come in one file, the effects image, which a game brings along (XAudioDownloadEffectsImage).
   We and the processor meet in a stretch of ordinary memory, the shared memory ("scratch"), which it sees through a table of pages (dspdma.cpp). Our
   own small program for it, g_adwGpDspImage, lies at its begin and runs from the start.
   It looks at GP_IMAGE_HEADER in every round and copies code and data into the processor's own memory when dwCommand says so. After that the settings
   of an effect are changed in two ways: directly in the processor's memory, or in the shared copy, which it then takes over between two rounds
   (SetEffectData, CommitChanges).
   0x1b47a5 to 0x1b4c21. The names of DSEFFECTIMAGEDESC and DSEFFECTMAP are the public descriptions'; all others are ours. */
#include "segments.h"
#include "dsapi.h"

using namespace DirectSound;

#define HRESULT_FROM_WIN32(x) ((HRESULT)(x) <= 0 ? (HRESULT)(x) : (HRESULT)(((x) & 0xffff) | 0x80070000))

#define min(a, b) (((a) < (b)) ? (a) : (b))

/* One effect. In the file these are offsets in the image; CreateImageDesc turns them into addresses. The scratch segment is ordinary memory, the
   others are the processor's own. */
struct DSEFFECTMAP {
    BYTE *lpvCodeSegment;                               /* 00 */
    DWORD dwCodeSize;                                   /* 04 */
    BYTE *lpvStateSegment;                              /* 08  what the program sets with SetEffectData */
    DWORD dwStateSize;                                  /* 0c */
    BYTE *lpvYMemorySegment;                            /* 10 */
    DWORD dwYMemorySize;                                /* 14 */
    BYTE *lpvScratchSegment;                            /* 18 */
    DWORD dwScratchSize;                                /* 1c */
};
struct DSEFFECTIMAGEDESC {
    DWORD dwEffectCount;                                /* 00 */
    DWORD dwTotalScratchSize;                           /* 04 */
    DSEFFECTMAP aEffectMaps[1];                         /* 08  dwEffectCount of them */
};

/* a program for the processor; ours is there from the start and loads the effects image */
struct DirectSound::MCPX_DSP_PROGRAM {
    LPCVOID pvCode;
    DWORD dwSize;
    MCPX_DSP_PROGRAM(void) { pvCode = NULL; dwSize = 0; }
};
extern "C" { extern const DWORD g_adwGpDspImage[371]; }                                                                 /* gpdspimage.cpp */
typedef unsigned __int64 QWORD;
void __stdcall GetFixedKey(BYTE *pbKey);                                                                                /* cipher.cpp */
int __stdcall DirectSoundDecipher(QWORD *pqwKey, const BYTE *pbIn, DWORD dwSize, BYTE *pbOut, BOOL fKeyInFront);

/* The shared memory: our program at 0, then the head of the effects image, then the image itself. */
#define GP_IMAGE_HEADER_OFFSET 0x800
#define GP_IMAGE_OFFSET 0x818
/* The processor's table of pages has 0x20c entries. The first 8 are this shared memory; the other 0x204 are free at first and filled in this order:
   three pages of the second processor's memory (MapMemory), one with the outputs (MapMixBins), and 0x200 for the working memory of the effects. */
#define GP_FREE_PAGES 0x204
#define GP_XMEMORY (MCPX_REG_BASE + 0x30000)            /* the processor's three memories, as we see them */
#define GP_YMEMORY (MCPX_REG_BASE + 0x36000)
#define GP_PMEMORY (MCPX_REG_BASE + 0x3a000)
/* An effect's data lie in the image behind the code; in the processor's X memory they begin at word 0x80, that is 0x200 bytes on. So the way from the
   one to the other is 0x818 - 0x200, and the length of the code. The names of this one and the next are ours. */
#define GP_STATE_DELTA (GP_IMAGE_OFFSET - 0x200)
#define GP_SCRATCH_BASE (12 * MCPX_PAGE_SIZE)           /* where the effects' working memory begins for the processor: behind 8, 3 and 1 pages. The image counts from there */
#define GP_COMMAND_COPY 2                               /* bit 1: copy data. For CommitChanges */
#define GP_COMMAND_START 3                              /* and bit 0: copy the code of the effects first. For a new image */

CMcpxGPDspManager::CMcpxGPDspManager(void)
{
    m_pDspDma = NULL;
    m_pProgram = NULL;
    m_dwCodeWords = 0x1000;
    m_dwUnused10 = 0;
    m_dwChangedOffset = GP_NOTHING_CHANGED;
    m_dwChangedSize = 0;
}

CMcpxGPDspManager::~CMcpxGPDspManager(void)
{
    DELETE_(m_pDspDma);
    DELETE_(m_pProgram);
    MEMFREE(m_pImageDesc);
}

// Puts our program into the shared memory; CMcpxCore::InitializeGP then lets the processor run. Whether there is memory for the two objects is not
// checked before they are used.
void CMcpxGPDspManager::Initialize(void)
{
    MCPX_DSP_PROGRAM *pProgram = NEW(MCPX_DSP_PROGRAM);

    m_pProgram = pProgram;
    pProgram->pvCode = g_adwGpDspImage;
    pProgram->dwSize = sizeof(g_adwGpDspImage);

    m_pDspDma = NEW(CMcpxDspDma(MCPX_DSP_GP));
    m_pDspDma->Initialize(GP_FREE_PAGES);
    if(m_pDspDma) {
        m_pDspDma->WriteScratch(0, m_pProgram->pvCode, m_pProgram->dwSize);
    }
}

// These two show the processor more memory, one page for each context, MCPX_PAGE_SIZE bytes in each.
void CMcpxGPDspManager::MapMemory(const MCPX_ALLOC_CONTEXT *paContexts, DWORD dwCount)
{
    m_pDspDma->MapMemory(paContexts, dwCount, &m_dwMemoryAddress);
}

void CMcpxGPDspManager::MapMixBins(const MCPX_ALLOC_CONTEXT *paContexts, DWORD dwCount)
{
    m_pDspDma->MapMemory(paContexts, dwCount, &m_dwMixBinAddress);
}

// Takes a new effects image: copies it into the shared memory and has the processor load it. *ppImageDesc, if asked for: the list of its effects,
// which stays ours.
HRESULT CMcpxGPDspManager::DownloadEffectsImage(LPCVOID pvImageBuffer, DWORD dwImageSize, LPDSEFFECTIMAGEDESC *ppImageDesc)
{
    const GP_IMAGE_HEADER *pSource = (const GP_IMAGE_HEADER *)((const BYTE *)pvImageBuffer + GP_IMAGE_HEADER_OFFSET);
    GP_IMAGE_HEADER *pHeader = (GP_IMAGE_HEADER *)(m_pDspDma->GetScratch() + GP_IMAGE_HEADER_OFFSET);
    HRESULT hr;

    ZeroMemory(pHeader, sizeof(GP_IMAGE_HEADER));
    pHeader->dwDelta = pSource->dwDelta;
    pHeader->dwCodeWords = pSource->dwCodeWords;
    pHeader->dwScratchOffset = pSource->dwScratchOffset;
    pHeader->dwWords = pSource->dwWords;
    pHeader->dwUnread14 = pSource->dwUnread14;
    m_pDspDma->WriteScratch(GP_IMAGE_OFFSET, pSource + 1, dwImageSize - GP_IMAGE_OFFSET);

    hr = CreateImageDesc(pvImageBuffer);
    if(SUCCEEDED(hr)) {
        if(ppImageDesc) {
            *ppImageDesc = m_pImageDesc;
        }
        m_ImageHeader = *pHeader;
    }
    return hr;
}

/* Behind the image's code and data stands the list of the effects. Its offsets become addresses here, and a copy of it stays in m_pImageDesc. The
   code is enciphered in the file; it is deciphered in place, in the shared memory. At the end the processor is told to load everything, and this
   waits until it has. */
HRESULT CMcpxGPDspManager::CreateImageDesc(LPCVOID pvImageBuffer)
{
    BYTE *pbScratch = m_pDspDma->GetScratch();
    GP_IMAGE_HEADER *pHeader = (GP_IMAGE_HEADER *)(pbScratch + GP_IMAGE_HEADER_OFFSET);
    DSEFFECTIMAGEDESC *pImageDesc = (DSEFFECTIMAGEDESC *)(pbScratch + (pHeader->dwWords + pHeader->dwCodeWords) * 4 + GP_IMAGE_OFFSET);
    DWORD dwSize = (pImageDesc->dwEffectCount - 1) * sizeof(DSEFFECTMAP) + sizeof(DSEFFECTIMAGEDESC);
    HRESULT hr;
    BYTE *pbCode;
    QWORD *pqwKeys;
    QWORD qwFixedKey;
    DWORD i;

    MEMFREE(m_pImageDesc);
    m_pImageDesc = (LPDSEFFECTIMAGEDESC)new BYTE[dwSize];
    if(!m_pImageDesc) {
        return E_OUTOFMEMORY;
    }

    hr = m_pDspDma->AllocateImage(pImageDesc->dwTotalScratchSize);
    if(FAILED(hr)) {
        return hr;
    }

    // Behind the list a key of eight bytes for each effect, enciphered too.
    pbCode = pbScratch + GP_IMAGE_OFFSET;
    pqwKeys = (QWORD *)((BYTE *)pImageDesc + dwSize);
    GetFixedKey((BYTE *)&qwFixedKey);
    hr = DirectSoundDecipher(&qwFixedKey, (BYTE *)pqwKeys, pImageDesc->dwEffectCount * sizeof(QWORD), (BYTE *)pqwKeys, FALSE);
    if(FAILED(hr = HRESULT_FROM_WIN32(hr))) {
        return hr;
    }

    for(i = 0; i < pImageDesc->dwEffectCount; i++) {
        hr = DirectSoundDecipher(&pqwKeys[i], pbCode, pImageDesc->aEffectMaps[i].dwCodeSize, pbCode, FALSE);
        if(FAILED(hr = HRESULT_FROM_WIN32(hr))) {
            return hr;
        }
        pbCode += pImageDesc->aEffectMaps[i].dwCodeSize;

        // in the processor's program memory the effects stand behind our own program; how the other three are counted: see the defines above
        pImageDesc->aEffectMaps[i].lpvCodeSegment += m_pProgram->dwSize + GP_PMEMORY - GP_IMAGE_OFFSET;
        pImageDesc->aEffectMaps[i].lpvYMemorySegment += GP_YMEMORY;
        pImageDesc->aEffectMaps[i].lpvStateSegment += ((LONG)(GP_XMEMORY - GP_STATE_DELTA) / 4 - (LONG)pHeader->dwCodeWords) * 4;
        pImageDesc->aEffectMaps[i].lpvScratchSegment += (DWORD)m_pDspDma->GetImage() - GP_SCRATCH_BASE;
    }

    CopyMemory(m_pImageDesc, pImageDesc, dwSize);

    pHeader->dwCommand = GP_COMMAND_START;
    // the processor sets it back to 0 when it is done
    while(*(volatile DWORD *)&pHeader->dwCommand) {
    }
    return DS_OK;
}

// DSERR_INVALIDCALL: the image has no such effect. An image must be loaded: without one m_pImageDesc is NULL.
HRESULT CMcpxGPDspManager::GetEffectMap(DWORD dwEffectIndex, DSEFFECTMAP **ppEffectMap)
{
    if(dwEffectIndex > m_pImageDesc->dwEffectCount - 1) {
        return DSERR_INVALIDCALL;
    }
    *ppEffectMap = &m_pImageDesc->aEffectMaps[dwEffectIndex];
    return DS_OK;
}

/* Changes settings of an effect, dwDataSize bytes from dwOffset on in its state segment. The shared copy is always changed. With GP_DEFERRED the
   range is only noted, and CommitChanges tells the processor to take it over; else the data also go directly into the processor's memory. */
HRESULT CMcpxGPDspManager::SetEffectData(DWORD dwEffectIndex, DWORD dwOffset, LPCVOID pvData, DWORD dwDataSize, DWORD dwFlags)
{
    HRESULT hr;
    DSEFFECTMAP *pEffectMap;
    DWORD dwScratchOffset;
    DWORD dwFirstChange;

    hr = GetEffectMap(dwEffectIndex, &pEffectMap);
    if(FAILED(hr)) {
        return hr;
    }

    dwScratchOffset = (DWORD)pEffectMap->lpvStateSegment + ((GP_IMAGE_HEADER *)(m_pDspDma->GetScratch() + GP_IMAGE_HEADER_OFFSET))->dwCodeWords * 4 - (GP_XMEMORY - GP_STATE_DELTA) + dwOffset;
    m_pDspDma->WriteScratch(dwScratchOffset, pvData, dwDataSize);

    if(dwFlags & GP_DEFERRED) {
        // one range has to hold all changes that wait, with what lies between them. If the new one overlaps the old one, it comes out too long by the
        // overlap
        if(m_dwChangedOffset != GP_NOTHING_CHANGED) {
            if(m_dwChangedOffset + m_dwChangedSize < dwScratchOffset) {
                dwDataSize += dwScratchOffset - m_dwChangedSize - m_dwChangedOffset;
            } else if(m_dwChangedOffset > dwScratchOffset + dwDataSize) {
                dwDataSize = m_dwChangedOffset - dwScratchOffset;
            }
        }
        dwFirstChange = min(m_dwChangedOffset, dwScratchOffset);
        m_dwChangedSize += dwDataSize;
        m_dwChangedOffset = dwFirstChange;
    } else {
        CopyMemory(pEffectMap->lpvStateSegment + dwOffset, pvData, dwDataSize);
    }
    return DS_OK;
}

// Reads settings of an effect directly from the processor's memory.
HRESULT CMcpxGPDspManager::GetEffectData(DWORD dwEffectIndex, DWORD dwOffset, LPVOID pvData, DWORD dwDataSize)
{
    HRESULT hr;
    DSEFFECTMAP *pEffectMap;

    hr = GetEffectMap(dwEffectIndex, &pEffectMap);
    if(SUCCEEDED(hr)) {
        CopyMemory(pvData, pEffectMap->lpvStateSegment + dwOffset, dwDataSize);
        hr = DS_OK;
    }
    return hr;
}

/* Has the processor take over a range of the shared memory; dwSize 0: everything that waits. First waits until it is done with the command before. */
void CMcpxGPDspManager::CommitChanges(DWORD dwOffset, DWORD dwSize)
{
    GP_IMAGE_HEADER *pHeader;

    if(!dwSize) {
        dwOffset = m_dwChangedOffset;
        dwSize = m_dwChangedSize;
        if(dwOffset == GP_NOTHING_CHANGED || !dwSize) {
            return;
        }
    }

    pHeader = (GP_IMAGE_HEADER *)(m_pDspDma->GetScratch() + GP_IMAGE_HEADER_OFFSET);
    while(*(volatile DWORD *)&pHeader->dwCommand) {
    }
    pHeader->dwDelta = dwOffset / 4 - pHeader->dwCodeWords - GP_IMAGE_OFFSET / 4;
    pHeader->dwScratchOffset = dwOffset;
    pHeader->dwWords = dwSize / 4;
    pHeader->dwCommand = GP_COMMAND_COPY;

    m_dwChangedSize = 0;
    m_dwChangedOffset = GP_NOTHING_CHANGED;
}
