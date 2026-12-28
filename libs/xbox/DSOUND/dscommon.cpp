/* DirectSound, dscommon.cpp: the library's memory, and the formats of sound data. 0x1b3c77 to 0x1b3f14.
   Memory comes from three places: the library's own heap (heap.cpp), the kernel's pool, and whole pages for the chip that lie side by side in
   physical memory. MemAlloc chooses between the first two and writes a word in front of what it returns, by which MemFree knows where it came from.
   How much is in use is counted in g_DirectSoundUsage.
   Formats: a program gives a WAVEFORMATEX or a WAVEFORMATEXTENSIBLE; inside, the library uses its short DSWAVEFORMAT. */
#include "segments.h"
#include "dsapi.h"

using namespace DirectSound;

extern "C" {
__declspec(dllimport) PVOID __stdcall ExAllocatePoolWithTag(ULONG NumberOfBytes, ULONG Tag);
__declspec(dllimport) void __stdcall ExFreePool(PVOID P);
__declspec(dllimport) ULONG __stdcall ExQueryPoolBlockSize(PVOID PoolBlock);
__declspec(dllimport) PVOID __stdcall MmAllocateContiguousMemoryEx(ULONG NumberOfBytes, ULONG LowestAcceptableAddress, ULONG HighestAcceptableAddress, ULONG Alignment, ULONG Protect);
__declspec(dllimport) void __stdcall MmFreeContiguousMemory(PVOID BaseAddress);
__declspec(dllimport) ULONG __stdcall MmQueryAllocationSize(PVOID BaseAddress);

extern const GUID KSDATAFORMAT_SUBTYPE_PCM;
extern const GUID KSDATAFORMAT_SUBTYPE_XBOX_ADPCM;
}

DWORD CFpState::m_dwRefCount = 0;
KFLOATING_SAVE CFpState::m_fps;
DWORD &CMemoryManager::m_dwPoolUsage = g_DirectSoundUsage.dwPoolMemory;
DWORD &CMemoryManager::m_dwPhysicalUsage = g_DirectSoundUsage.dwPhysicalMemory;

/* From the kernel's pool. Returns NULL if there is no memory. The whole block is counted and cleared, which can be more than was asked for. */
PVOID CMemoryManager::PoolAlloc(DSOUND_POOL_TAG nPoolTag, DWORD cbBuffer, BOOL fZeroInit)
{
    PVOID pvBuffer = ExAllocatePoolWithTag(cbBuffer, nPoolTag);

    if(pvBuffer) {
        cbBuffer = ExQueryPoolBlockSize(pvBuffer);
        m_dwPoolUsage += cbBuffer;
        if(fZeroInit) {
            ZeroMemory(pvBuffer, cbBuffer);
        }
    }
    return pvBuffer;
}

void CMemoryManager::PoolFree(PVOID pvBuffer)
{
    m_dwPoolUsage -= ExQueryPoolBlockSize(pvBuffer);
    ExFreePool(pvBuffer);
}

/* Whole pages in one stretch of physical memory. dwAlignment: of the physical address; dwProtect: PAGE_... */
PVOID CMemoryManager::PhysicalAlloc(DWORD cbBuffer, DWORD dwAlignment, DWORD dwProtect, BOOL fZeroInit)
{
    PVOID pvBuffer = MmAllocateContiguousMemoryEx(cbBuffer, 0, 0xffffffff, dwAlignment, dwProtect);

    if(pvBuffer) {
        cbBuffer = MmQueryAllocationSize(pvBuffer);
        m_dwPhysicalUsage += cbBuffer;
        if(fZeroInit) {
            ZeroMemory(pvBuffer, cbBuffer);
        }
    }
    return pvBuffer;
}

void CMemoryManager::PhysicalFree(PVOID pvBuffer)
{
    m_dwPhysicalUsage -= MmQueryAllocationSize(pvBuffer);
    MmFreeContiguousMemory(pvBuffer);
}

/* First from the library's heap in the memory that the chip left over, then from the kernel's pool. A block of the heap has the word in front in its
   own head (CMcpxHeapBlock::dwTag). */
PVOID CMemoryManager::MemAlloc(DSOUND_POOL_TAG nPoolTag, DWORD cbBuffer, BOOL fZeroInit)
{
    PVOID pvBuffer;

    if(CMcpxHeap::m_pHeap) {
        pvBuffer = CMcpxHeap::m_pHeap->Alloc(cbBuffer);
        if(pvBuffer && fZeroInit) {
            ZeroMemory(pvBuffer, cbBuffer);
        }
    } else {
        pvBuffer = NULL;
    }

    if(!pvBuffer) {
        pvBuffer = PoolAlloc(nPoolTag, cbBuffer + sizeof(DWORD), fZeroInit);
        if(pvBuffer) {
            *(DWORD *)pvBuffer = MEMORY_FROM_POOL;
            pvBuffer = (DWORD *)pvBuffer + 1;
        }
    }
    return pvBuffer;
}

/* Does nothing for memory whose word it does not know. */
void CMemoryManager::MemFree(PVOID pvBuffer)
{
    DWORD *pdwBuffer = (DWORD *)pvBuffer - 1;

    if(*pdwBuffer == MEMORY_FROM_POOL) {
        PoolFree(pdwBuffer);
    } else if(*pdwBuffer == MEMORY_FROM_HEAP) {
        if(CMcpxHeap::m_pHeap) {
            CMcpxHeap::m_pHeap->Free(pvBuffer);
        }
    }
}

/* Fills a program's format for plain samples. */
void WaveFormat::CreatePcmFormat(WORD nChannels, DWORD nSamplesPerSec, WORD wBitsPerSample, LPWAVEFORMATEX pwfxFormat)
{
    pwfxFormat->wFormatTag = WAVE_FORMAT_PCM;
    pwfxFormat->nChannels = nChannels;
    pwfxFormat->nSamplesPerSec = nSamplesPerSec;
    pwfxFormat->wBitsPerSample = wBitsPerSample;
    pwfxFormat->nBlockAlign = pwfxFormat->nChannels * pwfxFormat->wBitsPerSample / 8;
    pwfxFormat->nAvgBytesPerSec = pwfxFormat->nSamplesPerSec * pwfxFormat->nBlockAlign;
    pwfxFormat->cbSize = 0;
}

void WaveFormat::CreateInternalPcmFormat(DSWAVEFORMAT *pFormat, LPCWAVEFORMATEX pwfxFormat)
{
    pFormat->wFormatTag = WAVE_FORMAT_PCM;
    pFormat->nChannels = (BYTE)pwfxFormat->nChannels;
    pFormat->wBitsPerSample = (BYTE)pwfxFormat->wBitsPerSample;
    pFormat->nSamplesPerSec = pwfxFormat->nSamplesPerSec;
    pFormat->nBlockAlign = (BYTE)pwfxFormat->nBlockAlign;
}

/* ADPCM packs a sample into four bits, whatever the program's format says. */
void WaveFormat::CreateInternalXboxAdpcmFormat(DSWAVEFORMAT *pFormat, LPCWAVEFORMATEX pwfxFormat)
{
    pFormat->wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
    pFormat->nChannels = (BYTE)pwfxFormat->nChannels;
    pFormat->wBitsPerSample = 4;
    pFormat->nSamplesPerSec = pwfxFormat->nSamplesPerSec;
    pFormat->nBlockAlign = (BYTE)pwfxFormat->nBlockAlign;
}

/* Takes the format out of the long form and returns which speakers the channels are for. If it is neither PCM nor ADPCM, *pFormat stays as it was. */
DWORD WaveFormat::CreateInternalExtensibleFormat(DSWAVEFORMAT *pFormat, LPCWAVEFORMATEXTENSIBLE pwfxFormat)
{
    if(!memcmp(&pwfxFormat->SubFormat, &KSDATAFORMAT_SUBTYPE_PCM, sizeof(GUID))) {
        CreateInternalPcmFormat(pFormat, &pwfxFormat->Format);
    } else if(!memcmp(&pwfxFormat->SubFormat, &KSDATAFORMAT_SUBTYPE_XBOX_ADPCM, sizeof(GUID))) {
        CreateInternalXboxAdpcmFormat(pFormat, &pwfxFormat->Format);
    }
    return pwfxFormat->dwChannelMask;
}

/* Turns any format that a program gives into the short form. Returns which speakers the channels are for, one bit for each, or 0 if the format does
   not say it. */
DWORD WaveFormat::CreateInternalFormat(DSWAVEFORMAT *pFormat, LPCWAVEFORMATEX pwfxFormat)
{
    DWORD dwChannelMask = 0;

    switch(pwfxFormat->wFormatTag) {
    case WAVE_FORMAT_PCM:
        CreateInternalPcmFormat(pFormat, pwfxFormat);
        break;
    case WAVE_FORMAT_XBOX_ADPCM:
        CreateInternalXboxAdpcmFormat(pFormat, pwfxFormat);
        break;
    case WAVE_FORMAT_EXTENSIBLE:
        dwChannelMask = CreateInternalExtensibleFormat(pFormat, (LPCWAVEFORMATEXTENSIBLE)pwfxFormat);
        break;
    }
    return dwChannelMask;
}
