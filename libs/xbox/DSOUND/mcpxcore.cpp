/* DirectSound, mcpxcore.cpp: the sound chip as a whole, 0x1b9f29 to 0x1bab51: its memory, its registers, the start and the end.
   Initialize switches everything off, allocates all the memory that the chip works on, and then starts the parts: front end, voice processor, output
   (AC97), the two signal processors (GP for the effects, EP for the digital output), and last the counter of samples, by which all of them run. What
   the parts are: mcpxcore.h.
   Many registers here get numbers whose meaning no description that we know gives; they stand as the program has them.
   Written from the program's bytes. Names of functions are ours; those of the registers see mcpxcore.h. */
#include "segments.h"
#include "dsapi.h"
#include "mcpx.h"

using namespace DirectSound;

extern "C" const DSMIXBINS DirectSoundRequiredMixBins_3D;       // globals.cpp

const DWORD CMcpxCore::m_dwGpFifoSize = 0x2000;
const DWORD CMcpxCore::m_adwEpFifoSizes[2] = { 0x2000, 0x4000 };
MCPX_ALLOC_CONTEXT CMcpxCore::m_aMemory[MCPX_MEMORY_COUNT];

CMcpxCore::CMcpxCore(CDirectSoundSettings *pSettings)
{
    m_pSettings = ADDREF(pSettings);
}

// Frees the memory, but for the pieces whose unused rest is in the library's heap: that heap frees them when it ends itself.
CMcpxCore::~CMcpxCore(void)
{
    DWORD i;

    DELETE_(m_pGpDspManager);
    DELETE_(m_pEpDspManager);

    for(i = 0; i < MCPX_MEMORY_COUNT; i++) {
        if(m_aMemory[i].MustFree) {
            PHYSICALFREE(m_aMemory[i].VirtualAddress);
        } else {
            m_aMemory[i].VirtualAddress = NULL;
        }
        m_aMemory[i].PhysicalAddress = 0;
        m_aMemory[i].Size = 0;
    }

    RELEASE(m_pSettings);
    RELEASE(m_pHeap);
}

HRESULT CMcpxCore::Initialize(void)
{
    HRESULT hr;

    Terminate();

    hr = AllocateMemory();
    if(SUCCEEDED(hr)) {
        hr = InitializeFrontEnd();
    }
    if(SUCCEEDED(hr)) {
        hr = InitializeVoiceProcessor();
    }
    if(SUCCEEDED(hr)) {
        hr = InitializeAc97();
    }
    if(SUCCEEDED(hr)) {
        hr = InitializeDsps();
    }
    if(SUCCEEDED(hr)) {
        SetSetupEngineState(MCPX_SE_COUNTER_1);
        m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)->Run(AC97_RUN_WHERE_IT_STANDS);
        m_Ac97.GetChannel(AC97_CHANNEL_ANALOG)->Run(AC97_RUN_WHERE_IT_STANDS);
    }
    return hr;
}

// Everything off: also before the first start, because the chip may still be running from another program.
void CMcpxCore::Terminate(void)
{
    SetIdleVoice(TRUE);
    EnableInterrupts(FALSE);
    EnableMemoryWrites(TRUE);
    SetFrontEndState(MCPX_FE_HALTED);
    SetSetupEngineState(MCPX_SE_COUNTER_OFF);

    MCPX_REG(NV_PAPU_TVL2D) = MCPX_HW_INVALID_VOICE;
    MCPX_REG(NV_PAPU_TVL3D) = MCPX_HW_INVALID_VOICE;
    MCPX_REG(NV_PAPU_TVLMP) = MCPX_HW_INVALID_VOICE;
    MCPX_REG(NV_PAPU_CVL2D) = MCPX_HW_INVALID_VOICE;
    MCPX_REG(NV_PAPU_CVL3D) = MCPX_HW_INVALID_VOICE;
    MCPX_REG(NV_PAPU_CVLMP) = MCPX_HW_INVALID_VOICE;
    MCPX_REG(NV_PAPU_NVL2D) = MCPX_HW_INVALID_VOICE;
    MCPX_REG(NV_PAPU_NVL3D) = MCPX_HW_INVALID_VOICE;
    MCPX_REG(NV_PAPU_NVLMP) = MCPX_HW_INVALID_VOICE;

    MCPX_REG(NV_PAPU_GPRST) = 0;
    MCPX_REG(NV_PAPU_EPRST) = MCPX_DSP_RESET_OFF;
    m_Ac97.Terminate();
}

/* ---------------------------------------------------------------- memory */
// Returns the physical address of a piece of memory, which is the only one that the chip understands. *pdwOffset: its offset in the page.
// *pdwContiguous: how many bytes from there on lie side by side in physical memory too, dwSize at most. Both can be NULL.
DWORD CMcpxCore::GetPhysicalAddress(LPVOID pvAddress, DWORD dwSize, DWORD *pdwOffset, DWORD *pdwContiguous)
{
    DWORD dwAddress = MmGetPhysicalAddress(pvAddress);
    DWORD dwOffset = (DWORD)pvAddress & (MCPX_PAGE_SIZE - 1);
    DWORD dwContiguous;

    if(pdwOffset) {
        *pdwOffset = dwOffset;
    }

    if(pdwContiguous) {
        dwContiguous = MCPX_PAGE_SIZE - dwOffset;

        while(dwContiguous < dwSize) {
            if(dwAddress + dwContiguous != MmGetPhysicalAddress((BYTE *)pvAddress + dwContiguous)) {
                break;
            }
            dwContiguous += MCPX_PAGE_SIZE;
        }
        *pdwContiguous = min(dwContiguous, dwSize);
    }
    return dwAddress;
}

// For filling a table of pages: returns the physical address at *ppbAddress and moves on to the next page. *pdwSize goes down to 0 and stays there.
DWORD CMcpxCore::MapPage(BYTE **ppbAddress, DWORD *pdwSize, DWORD *pdwMapped)
{
    DWORD dwOffset;
    DWORD dwAddress = GetPhysicalAddress(*ppbAddress, *pdwSize, &dwOffset, NULL);
    DWORD dwMapped = min(MCPX_PAGE_SIZE - dwOffset, *pdwSize);

    *ppbAddress += dwMapped;
    *pdwSize -= dwMapped;
    if(pdwMapped) {
        *pdwMapped = dwMapped;
    }
    return dwAddress;
}

// Allocates pContext->Size bytes that lie in one stretch of the physical memory, set to zeros.
HRESULT CMcpxCore::AllocateContext(MCPX_ALLOC_CONTEXT *pContext, DWORD dwAlignment, DWORD dwProtect)
{
    HRESULT hr;

    pContext->VirtualAddress = CMemoryManager::PhysicalAlloc(pContext->Size, dwAlignment, dwProtect, TRUE);
    hr = HRFROMP(pContext->VirtualAddress);

    if(SUCCEEDED(hr)) {
        pContext->PhysicalAddress = MmGetPhysicalAddress(pContext->VirtualAddress);
    }
    return hr;
}

// Memory for all that the chip reads and writes. What is left of the last page of a piece becomes the library's heap (CMcpxHeap), if it is large enough.
HRESULT CMcpxCore::AllocateMemory(void)
{
    HRESULT hr = DS_OK;
    struct { DWORD dwSize, dwAlignment; } aSizes[MCPX_MEMORY_COUNT];
    DWORD dwEpFifoSize;
    DWORD i;

    aSizes[MCPX_MEMORY_GP_FIFO].dwSize = m_dwGpFifoSize;
    aSizes[MCPX_MEMORY_GP_FIFO].dwAlignment = MCPX_PAGE_SIZE;
    for(i = 0, dwEpFifoSize = 0; i < NUMELMS(m_adwEpFifoSizes); i++) {
        dwEpFifoSize += m_adwEpFifoSizes[i];
    }
    aSizes[MCPX_MEMORY_EP_FIFO].dwSize = dwEpFifoSize;
    aSizes[MCPX_MEMORY_EP_FIFO].dwAlignment = MCPX_PAGE_SIZE;
    aSizes[MCPX_MEMORY_GP_NOTIFIER].dwSize = sizeof(DWORD);
    aSizes[MCPX_MEMORY_GP_NOTIFIER].dwAlignment = MCPX_PAGE_SIZE;
    aSizes[MCPX_MEMORY_VOICES].dwSize = MCPX_HW_MAX_VOICES * sizeof(MCPX_HW_VOICE);
    aSizes[MCPX_MEMORY_VOICES].dwAlignment = 0x8000;
    aSizes[MCPX_MEMORY_NOTIFIERS].dwSize = (MCPX_FIRST_VOICE_NOTIFIER + MCPX_HW_MAX_VOICES * MCPX_NOTIFIERS_PER_VOICE) * sizeof(MCPX_NOTIFIER);
    aSizes[MCPX_MEMORY_NOTIFIERS].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_VP_PAGES].dwSize = MCPX_VP_PAGES * sizeof(MCPX_PAGE);
    aSizes[MCPX_MEMORY_VP_PAGES].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_VP_PACKETS].dwSize = MCPX_HW_MAX_VOICES * MCPX_STREAM_LISTS * MCPX_STREAM_LIST_PIECES * sizeof(MCPX_PAGE);    // a piece is an address and a length
    aSizes[MCPX_MEMORY_VP_PACKETS].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_HRTF_TARGET].dwSize = MCPX_HW_MAX_3D_VOICES * 2 * 64;            // two filters for each voice, each of 32 bytes for either ear
    aSizes[MCPX_MEMORY_HRTF_TARGET].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_HRTF_CURRENT].dwSize = MCPX_HW_MAX_3D_VOICES * 2 * 64;
    aSizes[MCPX_MEMORY_HRTF_CURRENT].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_GP_FIFO_PAGES].dwSize = aSizes[MCPX_MEMORY_GP_FIFO].dwSize / MCPX_PAGE_SIZE * sizeof(MCPX_PAGE);
    aSizes[MCPX_MEMORY_GP_FIFO_PAGES].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_EP_FIFO_PAGES].dwSize = aSizes[MCPX_MEMORY_EP_FIFO].dwSize / MCPX_PAGE_SIZE * sizeof(MCPX_PAGE);
    aSizes[MCPX_MEMORY_EP_FIFO_PAGES].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_MIXBINS].dwSize = MCPX_PAGE_SIZE;
    aSizes[MCPX_MEMORY_MIXBINS].dwAlignment = 0x4000;
    // twelve pages, of which CMcpxGPDspManager shows the processor the first eight; its table has room for 0x204 pages more (gpdsp.cpp)
    aSizes[MCPX_MEMORY_GP_SCRATCH].dwSize = 0xc000;
    aSizes[MCPX_MEMORY_GP_SCRATCH].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_GP_SCRATCH_PAGES].dwSize = 0x20c * sizeof(MCPX_PAGE);
    aSizes[MCPX_MEMORY_GP_SCRATCH_PAGES].dwAlignment = 0x4000;
    // rounded up to whole pages, and three more behind them, which the first processor sees too (CMcpxEPDspManager::MapScratch)
    aSizes[MCPX_MEMORY_EP_SCRATCH].dwSize = (CMcpxEPDspManager::GetScratchSize() / MCPX_PAGE_SIZE + 4) * MCPX_PAGE_SIZE;
    aSizes[MCPX_MEMORY_EP_SCRATCH].dwAlignment = 0x4000;
    aSizes[MCPX_MEMORY_EP_SCRATCH_PAGES].dwSize = aSizes[MCPX_MEMORY_EP_SCRATCH].dwSize / MCPX_PAGE_SIZE * sizeof(MCPX_PAGE);
    aSizes[MCPX_MEMORY_EP_SCRATCH_PAGES].dwAlignment = 0x4000;

    if(CMcpxHeap::m_pHeap) {
        m_pHeap = ADDREF(CMcpxHeap::m_pHeap);
    } else {
        m_pHeap = NEW(CMcpxHeap);
        hr = HRFROMP(m_pHeap);
    }

    for(i = 0; i < MCPX_MEMORY_COUNT && SUCCEEDED(hr); i++) {
        m_aMemory[i].Size = aSizes[i].dwSize;
        hr = AllocateContext(&m_aMemory[i], aSizes[i].dwAlignment, PAGE_READWRITE);

        if(SUCCEEDED(hr)) {
            m_aMemory[i].MustFree = !m_pHeap->AddRegion(m_aMemory[i].VirtualAddress, (m_aMemory[i].Size + MCPX_PAGE_SIZE - 1) / MCPX_PAGE_SIZE * MCPX_PAGE_SIZE, m_aMemory[i].Size);
        }
    }
    return hr;
}

/* ---------------------------------------------------------------- the switches */
// fIdle: halts the work on the voices and waits until the chip stands still, but no longer than about one frame. Returns TRUE if it was running and
// was told to halt, also if no answer came in that time; only then must the caller let it go on again. With FALSE it lets the chip go on and returns
// FALSE.
BOOL CMcpxCore::SetIdleVoice(BOOL fIdle)
{
    DWORD dwTimeout = 667;                              // microseconds: as long as a frame of 32 samples lasts
    CMcpxNotifier Notifier;
    AutoIrql();

    if(fIdle) {
        fIdle = FALSE;

        // only if the front end takes commands and the counter of samples runs; else nobody would answer
        if(!MCPX_GET_REG_VALUE(MCPX_REG(NV_PAPU_FECTL), NV_PAPU_FECTL_MODE) && (0 != MCPX_GET_REG_VALUE(MCPX_REG(NV_PAPU_SECTL), NV_PAPU_SECTL_COUNTER_MODE))) {
            fIdle = TRUE;
            MCPX_WAIT_PIO(1);
            MCPX_REG(NV1BA0_PIO_RUN_VOICES) = 0;

            if(m_aMemory[MCPX_MEMORY_NOTIFIERS].VirtualAddress) {
                Notifier.Attach((MCPX_NOTIFIER *)m_aMemory[MCPX_MEMORY_NOTIFIERS].VirtualAddress, 1);
                MCPX_REG(NV1BA0_PIO_NOTIFY_IDLE) = 2;

                while(!Notifier.GetStatus(0)) {
                    KeStallExecutionProcessor(1);
                    if(!dwTimeout--) {
                        break;
                    }
                }
                Notifier.Reset();
            } else {
                KeStallExecutionProcessor(dwTimeout);   // no memory for the answer yet: waits the whole frame
            }
        }
    } else {
        MCPX_WAIT_PIO(1);
        MCPX_REG(NV1BA0_PIO_RUN_VOICES) = 1;
    }
    return fIdle;
}

// The switch for all interrupts of the chip. Which kinds it lets through then is set once, in InitializeFrontEnd.
void CMcpxCore::EnableInterrupts(BOOL fEnable)
{
    DWORD dwEnable;
    AutoIrql();

    dwEnable = MCPX_REG(NV_PAPU_IEN);
    MCPX_SET_REG_FIELD(dwEnable, fEnable ? 1 : 0, NV_PAPU_IEN_GLOBAL);
    MCPX_REG(NV_PAPU_IEN) = dwEnable;
}

// Whether the chip carries out writes through NV_PAPU_FEMEMADDR and FEMEMDATA. While the chip runs it is off but for the moment of such a write
// (CMcpxAPU::WaitForFrontEnd).
void CMcpxCore::EnableMemoryWrites(BOOL fEnable)
{
    DWORD dwEnable;
    AutoIrql();

    dwEnable = MCPX_REG(NV_PAPU_FE_MEMORY_WRITES);
    MCPX_SET_REG_FIELD(dwEnable, fEnable ? 1 : 0, NV_PAPU_FE_MEMORY_WRITES_ENABLE);
    MCPX_REG(NV_PAPU_FE_MEMORY_WRITES) = dwEnable;
}

// dwState: MCPX_FE_... The first two say whether the front end takes commands, the other two (a guess) whether it stops at those that are meant for the
// driver.
void CMcpxCore::SetFrontEndState(DWORD dwState)
{
    DWORD dwControl;
    AutoIrql();

    dwControl = MCPX_REG(NV_PAPU_FECTL);

    switch(dwState) {
    case MCPX_FE_HALTED:
        MCPX_SET_REG_FIELD(dwControl, NV_PAPU_FECTL_MODE_HALTED, NV_PAPU_FECTL_MODE);
        break;
    case MCPX_FE_FREE_RUNNING:
        MCPX_SET_REG_FIELD(dwControl, NV_PAPU_FECTL_MODE_FREE_RUNNING, NV_PAPU_FECTL_MODE);
        break;
    case MCPX_FE_TRAPS_ON:
        dwControl |= NV_PAPU_FECTL_TRAPS;
        break;
    case MCPX_FE_TRAPS_OFF:
        dwControl &= ~NV_PAPU_FECTL_TRAPS;
        break;
    }
    MCPX_REG(NV_PAPU_FECTL) = dwControl;
}

// dwState: MCPX_SE_... The first four set the counter of samples: it stands still, or runs in one of three ways, of which the library uses only the
// first. What makes them differ is not known.
void CMcpxCore::SetSetupEngineState(DWORD dwState)
{
    DWORD dwControl;
    AutoIrql();

    dwControl = MCPX_REG(NV_PAPU_SECTL);

    switch(dwState) {
    case MCPX_SE_COUNTER_OFF:
        MCPX_SET_REG_FIELD(dwControl, 0, NV_PAPU_SECTL_COUNTER_MODE);
        break;
    case MCPX_SE_COUNTER_1:
        MCPX_SET_REG_FIELD(dwControl, 1, NV_PAPU_SECTL_COUNTER_MODE);
        break;
    case MCPX_SE_COUNTER_2:
        MCPX_SET_REG_FIELD(dwControl, 2, NV_PAPU_SECTL_COUNTER_MODE);
        break;
    case MCPX_SE_COUNTER_3:
        MCPX_SET_REG_FIELD(dwControl, 3, NV_PAPU_SECTL_COUNTER_MODE);
        break;
    case MCPX_SE_ON:
        dwControl |= NV_PAPU_SECTL_ON;
        break;
    case MCPX_SE_OFF:
        dwControl &= ~NV_PAPU_SECTL_ON;
        break;
    }
    MCPX_REG(NV_PAPU_SECTL) = dwControl;
}

/* ---------------------------------------------------------------- the start */
// Always DS_OK. A guess about 1104, 1108 and 1138: they are limits, because 0xff is the number of the last hardware voice, 0x3f that of the last one
// for sounds in space, and 0x7ff that of the last page of the voices' table.
HRESULT CMcpxCore::InitializeFrontEnd(void)
{
    MCPX_REG(NV_PAPU_IEN) = NV_PAPU_IEN_ALL;
    MCPX_REG(NV_PAPU_FECTL) = 0x00000088;               // halted, and a bit that we do not know
    MCPX_REG(NV_PAPU_SECTL) = 0;
    MCPX_REG(NV_PAPU_FE_1500) = 0;
    MCPX_REG(NV_PAPU_FE_1500 + 4) = 0x00008000;
    MCPX_REG(NV_PAPU_FE_1500 + 8) = 0x00800040;
    MCPX_REG(NV_PAPU_FE_1500 + 12) = 0;
    InitializeSetupEngine();
    MCPX_REG(NV_PAPU_FE_1104) = 0x000000ff;
    MCPX_REG(NV_PAPU_FE_1108) = 0x0000003f;
    MCPX_REG(NV_PAPU_FE_111C) = 0x0000007f;
    MCPX_REG(NV_PAPU_FE_1124) = 0x00001fff;
    MCPX_REG(NV_PAPU_FE_1138) = 0x000007ff;
    MCPX_REG(NV_PAPU_FE_1158) = 0x00000020;
    MCPX_REG(NV_PAPU_FE_WINDOW1_BEGIN) = 0;
    MCPX_REG(NV_PAPU_FE_WINDOW1_END) = 0x08000000;      // 128 MB
    MCPX_REG(NV_PAPU_FE_WINDOW2_BEGIN) = 0;
    MCPX_REG(NV_PAPU_FE_WINDOW2_END) = 0x08000000;
    MCPX_REG(NV_PAPU_FE_WINDOW3_BEGIN) = 0;
    MCPX_REG(NV_PAPU_FE_WINDOW3_END) = 0x08000000;
    EnableMemoryWrites(FALSE);
    SetFrontEndState(MCPX_FE_FREE_RUNNING);
    SetFrontEndState(MCPX_FE_TRAPS_ON);
    SetSetupEngineState(MCPX_SE_ON);
    return DS_OK;
}

__inline DWORD GetSamplesPerRound(void) { return 0x800; }

// The counter of samples, by which the whole chip runs, and with it where in its two FIFOs the second processor begins to write. Also after the setup
// engine stopped (CMcpxAPU). What each of the nine numbers does is not known.
void CMcpxCore::InitializeSetupEngine(void)
{
    static const DWORD dwSamples = GetSamplesPerRound();

    MCPX_REG(NV_PAPU_SE_SAMPLES) = dwSamples;
    MCPX_REG(NV_PAPU_SE_SAMPLES + 0x04) = 0;
    MCPX_REG(NV_PAPU_SE_SAMPLES + 0x08) = dwSamples;
    MCPX_REG(NV_PAPU_SE_SAMPLES + 0x0c) = dwSamples / 2;
    MCPX_REG(NV_PAPU_SE_SAMPLES + 0x10) = dwSamples - 1;
    MCPX_REG(NV_PAPU_SE_SAMPLES + 0x14) = 0;
    MCPX_REG(NV_PAPU_SE_SAMPLES + 0x18) = 0x600;
    MCPX_REG(NV_PAPU_SE_SAMPLES + 0x1c) = 0x100;
    MCPX_REG(NV_PAPU_SE_SAMPLES + 0x20) = 0x100;
    // both a good way in front of the output, which begins at the FIFO's begin: the first FIFO begins at 0, the second at 0x2000 (m_adwEpFifoSizes)
    MCPX_REG(NV_PAPU_EP_FIFO + MCPX_FIFO_PLACE) = 0x600;
    MCPX_REG(NV_PAPU_EP_FIFO + MCPX_FIFO_STRIDE + MCPX_FIFO_PLACE) = 0x3800;
}

// Tells the chip where its tables lie. Always DS_OK.
HRESULT CMcpxCore::InitializeVoiceProcessor(void)
{
    DWORD i;

    MCPX_WAIT_PIO(8);

    for(i = 0; i < MCPX_HW_MAX_VOICES; i++) {
        McpxGetVoice(i)->dwPitchLink = i & 0xffff;      // in no list: leads to itself
    }

    MCPX_REG(NV_PAPU_VPVADDR) = m_aMemory[MCPX_MEMORY_VOICES].PhysicalAddress;
    MCPX_REG(NV_PAPU_VPHTADDR) = m_aMemory[MCPX_MEMORY_HRTF_TARGET].PhysicalAddress;
    MCPX_REG(NV_PAPU_VPHCADDR) = m_aMemory[MCPX_MEMORY_HRTF_CURRENT].PhysicalAddress;
    MCPX_REG(NV_PAPU_VPSGEADDR) = m_aMemory[MCPX_MEMORY_VP_PAGES].PhysicalAddress;
    MCPX_REG(NV_PAPU_VPSSLADDR) = m_aMemory[MCPX_MEMORY_VP_PACKETS].PhysicalAddress;
    MCPX_REG(NV_PAPU_FENADDR) = m_aMemory[MCPX_MEMORY_NOTIFIERS].PhysicalAddress;

    MCPX_REG(NV1BA0_PIO_SET_HEADROOM_2A0 + 0x04) = 0xfff;
    MCPX_REG(NV1BA0_PIO_SET_HEADROOM_2A0 + 0x10) = 0xfff;
    MCPX_REG(NV1BA0_PIO_SET_HEADROOM_2A0) = 0xfff;
    MCPX_REG(NV1BA0_PIO_SET_HEADROOM_2A0 + 0x08) = 0xfff;
    MCPX_REG(NV1BA0_PIO_SET_HEADROOM_2A0 + 0x0c) = 0xfff;

    // the last page of the voices' table: the outputs of the effects, for voices that play them (CMcpxBuffer::AttachMixBin)
    MCPX_REG(NV1BA0_PIO_SET_CURRENT_INBUF_SGE) = MCPX_MIXBIN_PAGE;
    MCPX_REG(NV1BA0_PIO_SET_CURRENT_INBUF_SGE_OFFSET) = m_aMemory[MCPX_MEMORY_MIXBINS].PhysicalAddress;

    // the four outputs into which the voices in space play
    MCPX_REG(NV1BA0_PIO_SET_HRTF_SUBMIXES) =
        MCPX_MAKE_REG_VALUE(DirectSoundRequiredMixBins_3D.lpMixBinVolumePairs[0].dwMixBin, 4:0) |
        MCPX_MAKE_REG_VALUE(DirectSoundRequiredMixBins_3D.lpMixBinVolumePairs[1].dwMixBin, 12:8) |
        MCPX_MAKE_REG_VALUE(DirectSoundRequiredMixBins_3D.lpMixBinVolumePairs[2].dwMixBin, 20:16) |
        MCPX_MAKE_REG_VALUE(DirectSoundRequiredMixBins_3D.lpMixBinVolumePairs[3].dwMixBin, 28:24);
    return DS_OK;
}

// Gives the two outputs their FIFO as the one piece that they play. With Dolby Digital the digital output has the second FIFO, which carries the
// packed sound; without, it plays the same samples as the analog one.
HRESULT CMcpxCore::InitializeAc97(void)
{
    HRESULT hr;
    DWORD dwAddress = m_aMemory[MCPX_MEMORY_EP_FIFO].PhysicalAddress;

    hr = m_Ac97.Initialize(AC97_DEVICE_NO_DPC);
    if(SUCCEEDED(hr)) {
        hr = m_Ac97.CreateChannel(AC97_CHANNEL_ANALOG, NULL);
    }
    if(SUCCEEDED(hr)) {
        hr = m_Ac97.GetChannel(AC97_CHANNEL_ANALOG)->Initialize(0, NULL, NULL);
    }
    if(SUCCEEDED(hr)) {
        m_Ac97.GetChannel(AC97_CHANNEL_ANALOG)->AttachBuffer(dwAddress, m_adwEpFifoSizes[0]);
        hr = m_Ac97.CreateChannel(AC97_CHANNEL_DIGITAL, NULL);
    }
    if(SUCCEEDED(hr)) {
        hr = m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)->Initialize(0, NULL, NULL);
    }
    if(SUCCEEDED(hr)) {
        if(g_dwDirectSoundSpeakerConfig & DSSPEAKER_ENABLE_AC3) {
            m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)->AttachBuffer(dwAddress + m_adwEpFifoSizes[0], m_adwEpFifoSizes[1]);
            m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)->SetSpdifFormat(AC97_SPDIF_48000HZ | AC97_SPDIF_NOT_PCM);
        } else {
            m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)->AttachBuffer(dwAddress, m_adwEpFifoSizes[0]);
            m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)->SetSpdifFormat(AC97_SPDIF_48000HZ);
        }
    }
    return hr;
}

// Starts the first signal processor, for the effects: its FIFO, its table of pages, our program for it. It is held in reset until all that is in place.
HRESULT CMcpxCore::InitializeGP(void)
{
    HRESULT hr;
    MCPX_PAGE *paPages;
    DWORD dwAddress;
    DWORD dwControl;
    DWORD dwLastPage;
    DWORD dwBegin;
    DWORD dwPage;
    DWORD i;
    DWORD j;

    MCPX_REG(NV_PAPU_GPFADDR) = m_aMemory[MCPX_MEMORY_GP_FIFO_PAGES].PhysicalAddress;
    MCPX_REG(NV_PAPU_GP_CONTROL) = 0;
    MCPX_REG(NV_PAPU_GP_CONTROL + 4) = 0;
    dwLastPage = m_aMemory[MCPX_MEMORY_GP_FIFO].Size / MCPX_PAGE_SIZE - 1;
    MCPX_REG(NV_PAPU_GPFMAXSGE) = dwLastPage;
    MCPX_REG(NV_PAPU_FE_1148) = dwLastPage;
    MCPX_REG(NV_PAPU_GP_FIFO + MCPX_FIFO_BEGIN) = 0;
    MCPX_REG(NV_PAPU_GP_FIFO + MCPX_FIFO_END) = m_dwGpFifoSize;

    dwPage = 0;
    for(i = 0; i < 1; i++) {                            // as InitializeEP does it; the library uses only the first of this processor's four FIFOs
        paPages = (MCPX_PAGE *)m_aMemory[MCPX_MEMORY_GP_FIFO_PAGES].VirtualAddress;

        for(j = 0; j < m_dwGpFifoSize / MCPX_PAGE_SIZE; j++) {
            dwAddress = m_aMemory[MCPX_MEMORY_GP_FIFO].PhysicalAddress + (dwPage + j) * MCPX_PAGE_SIZE;
            MCPX_WAIT_PIO(2);
            MCPX_REG(NV1BA0_PIO_SET_OUTBUF_SGE) = dwPage + j;
            MCPX_REG(NV1BA0_PIO_SET_OUTBUF_SGE_OFFSET) = dwAddress;
            paPages[dwPage + j].dwAddress = dwAddress;
            paPages[dwPage + j].dwControl = 0;
        }
        dwPage += j;
    }

    MCPX_WAIT_PIO(2);
    MCPX_REG(NV1BA0_PIO_SET_OUTBUF_BASE) = 0;
    MCPX_REG(NV1BA0_PIO_SET_OUTBUF_BASE + 4) = m_dwGpFifoSize;

    hr = DS_OK;
    if(!m_pGpDspManager) {
        m_pGpDspManager = NEW(CMcpxGPDspManager);
        hr = HRFROMP(m_pGpDspManager);

        if(SUCCEEDED(hr)) {
            m_pGpDspManager->Initialize();
        }
    }

    MCPX_REG(NV_PAPU_GPRST) = MCPX_DSP_RESET_OFF;
    // BUG (original): only bits 0 and 3 of dwControl are set; the others were never given a value, so what lay on the stack goes to the chip
    MCPX_SET_REG_FIELD(dwControl, 1, 0:0);
    MCPX_SET_REG_FIELD(dwControl, 0, 3:3);
    MCPX_REG(NV_PAPU_GP_CONTROL + 0x10) = dwControl;
    MCPX_REG(NV_PAPU_GP_CONTROL + 0x14) = 0xff;

    // the processor begins to write at the begin of each of its four FIFOs. The variable counts: without it the registers of `this` and of the
    // constant 1 are exchanged
    dwBegin = MCPX_REG(NV_PAPU_GP_FIFO + MCPX_FIFO_BEGIN);
    MCPX_REG(NV_PAPU_GP_FIFO + MCPX_FIFO_PLACE) = dwBegin;
    dwBegin = MCPX_REG(NV_PAPU_GP_FIFO + 1 * MCPX_FIFO_STRIDE + MCPX_FIFO_BEGIN);
    MCPX_REG(NV_PAPU_GP_FIFO + 1 * MCPX_FIFO_STRIDE + MCPX_FIFO_PLACE) = dwBegin;
    dwBegin = MCPX_REG(NV_PAPU_GP_FIFO + 2 * MCPX_FIFO_STRIDE + MCPX_FIFO_BEGIN);
    MCPX_REG(NV_PAPU_GP_FIFO + 2 * MCPX_FIFO_STRIDE + MCPX_FIFO_PLACE) = dwBegin;
    dwBegin = MCPX_REG(NV_PAPU_GP_FIFO + 3 * MCPX_FIFO_STRIDE + MCPX_FIFO_BEGIN);
    MCPX_REG(NV_PAPU_GP_FIFO + 3 * MCPX_FIFO_STRIDE + MCPX_FIFO_PLACE) = dwBegin;
    MCPX_REG(NV_PAPU_GPRST) = MCPX_DSP_RESET_OFF | MCPX_DSP_NMI_OFF;
    return hr;
}

// Starts the second one, which writes the two FIFOs that the outputs play. It runs also after the setup engine has stopped
// (CMcpxAPU::ServiceSetupEngineInterrupt); then its program and its settings are still in place, and only the registers are set again.
HRESULT CMcpxCore::InitializeEP(void)
{
    HRESULT hr = DS_OK;
    BOOL fNew;
    MCPX_PAGE *paPages;
    EP_ENCODER_STATE *pState;
    DWORD dwPage;
    DWORD i;
    DWORD j;

    MCPX_REG(NV_PAPU_EPRST) = MCPX_DSP_RESET_OFF;

    fNew = !m_pEpDspManager;
    if(fNew) {
        m_pEpDspManager = NEW(CMcpxEPDspManager);
        hr = HRFROMP(m_pEpDspManager);

        if(SUCCEEDED(hr)) {
            m_pEpDspManager->Initialize(m_pGpDspManager);
        }
    }

    MCPX_REG(NV_PAPU_EPFADDR) = m_aMemory[MCPX_MEMORY_EP_FIFO_PAGES].PhysicalAddress;
    MCPX_REG(NV_PAPU_EP_CONTROL) = 0;
    MCPX_REG(NV_PAPU_EP_CONTROL + 4) = 0;
    MCPX_REG(NV_PAPU_EPFMAXSGE) = m_aMemory[MCPX_MEMORY_EP_FIFO].Size / MCPX_PAGE_SIZE - 1;

    paPages = (MCPX_PAGE *)m_aMemory[MCPX_MEMORY_EP_FIFO_PAGES].VirtualAddress;
    dwPage = 0;

    for(i = 0; i < NUMELMS(m_adwEpFifoSizes); i++) {
        for(j = 0; j < m_adwEpFifoSizes[i] / MCPX_PAGE_SIZE; j++) {
            paPages[dwPage + j].dwAddress = m_aMemory[MCPX_MEMORY_EP_FIFO].PhysicalAddress + (dwPage + j) * MCPX_PAGE_SIZE;
            paPages[dwPage + j].dwControl = 0;
        }
        MCPX_REG(NV_PAPU_EP_FIFO + i * MCPX_FIFO_STRIDE) = dwPage * MCPX_PAGE_SIZE;
        MCPX_REG(NV_PAPU_EP_FIFO + MCPX_FIFO_END + i * MCPX_FIFO_STRIDE) = dwPage * MCPX_PAGE_SIZE + m_adwEpFifoSizes[i];
        dwPage += j;
    }

    if(SUCCEEDED(hr) && fNew) {
        m_pEpDspManager->SetInput(0, m_adwEpFifoSizes[0]);
        m_pEpDspManager->SetOutput(1, m_adwEpFifoSizes[1]);
        m_pGpDspManager->MapMixBins(&m_aMemory[MCPX_MEMORY_MIXBINS], 1);

        // for mono and stereo without Dolby Digital the program gets three other settings; what they do is guessed from this use
        if(DSSPEAKER_BASIC(g_dwDirectSoundSpeakerConfig) != DSSPEAKER_SURROUND && !(g_dwDirectSoundSpeakerConfig & DSSPEAKER_ENABLE_AC3)) {
            pState = m_pEpDspManager->GetState();
            pState->dwDisabled = 0;
            pState->dw08 = 0;
            pState->dwMode = (DSSPEAKER_BASIC(g_dwDirectSoundSpeakerConfig) == DSSPEAKER_MONO) ? 1 : 2;
        }
    }

    MCPX_REG(NV_PAPU_EP_CONTROL + 0x5c) = 0;
    MCPX_REG(NV_PAPU_EP_CONTROL + 0x10) = 1;
    MCPX_REG(NV_PAPU_EP_CONTROL + 0x14) = 0xffffffff;
    MCPX_REG(NV_PAPU_EPRST) = MCPX_DSP_RESET_OFF | MCPX_DSP_NMI_OFF;
    return hr;
}

// The GP must come first: InitializeEP enters three pages of the EP's memory in the GP's table (CMcpxEPDspManager::MapScratch).
HRESULT CMcpxCore::InitializeDsps(void)
{
    HRESULT hr;

    hr = InitializeGP();
    if(SUCCEEDED(hr)) {
        hr = InitializeEP();
    }
    if(SUCCEEDED(hr)) {
        KeStallExecutionProcessor(10000);               // until their programs are up
    }
    return hr;
}
