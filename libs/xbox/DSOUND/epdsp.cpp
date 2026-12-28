/* DirectSound, epdsp.cpp: the sound chip's second processor (EP), which makes Dolby Digital out of the finished sound, 0x1bb399 to 0x1bb680. Its
   program and its tables lie in the program's section DOLBY as numbers for the chip (epdspimage.cpp, where the parts are described).
   This file only lays them out in the memory that the processor shares with us, and fills EP_CONTROL, by which its program finds everything. The
   program is too large for the processor's own memory, so it fetches parts ("overlays") in turns.
   The shared memory, in words of four bytes: 000 the loader, 100 EP_CONTROL, 180 the part that always stays, 300 the six overlays, behind them
   EP_ENCODER_STATE and 0x2000 words of working memory. Three pages at its end are shared with the first processor, which puts the sound there.
   Written from the program's bytes; all names are ours. */
#include "segments.h"
#include "dsapi.h"
#include "mcpx.h"

using namespace DirectSound;

/* the chip's program, by its pieces; in the section DOLBY */
extern "C" {
extern const DWORD g_adwEpLoader[0x320 / 4];
extern const DWORD g_adwEpProgram[0x5fc / 4];
extern const DWORD g_adwEpOverlay0[0x2f2];
extern const DWORD g_adwEpOverlay1[0x862];
extern const DWORD g_adwEpOverlay2[0x652];
extern const DWORD g_adwEpOverlay3[0x6d3];
extern const DWORD g_adwEpOverlay4[0xbc];
extern const DWORD g_adwEpOverlay5[0xc9];
extern const DWORD g_adwEpState[0x18];
}

/* places in the shared memory, in bytes */
#define EP_CONTROL_OFFSET 0x400
#define EP_PROGRAM_OFFSET 0x600
#define EP_OVERLAYS_OFFSET 0xc00
#define EP_OVERLAY_COUNT 6
#define EP_HEAP_WORDS 0x2000                            /* the working memory */
#define EP_SHARED_PAGES 3                               /* for the first processor */

// Everything that Initialize lays out, in bytes.
DWORD CMcpxEPDspManager::GetScratchSize(void)
{
    return EP_OVERLAYS_OFFSET + sizeof(g_adwEpOverlay0) + sizeof(g_adwEpOverlay1) + sizeof(g_adwEpOverlay2) + sizeof(g_adwEpOverlay3) + sizeof(g_adwEpOverlay4) + sizeof(g_adwEpOverlay5) +
        sizeof(g_adwEpState) + EP_HEAP_WORDS * sizeof(DWORD);
}

// The overlays: the parts that do not lie in the processor's own memory all the time. *pdwSize: in words of four bytes.
void CMcpxEPDspManager::GetOverlay(DWORD dwIndex, LPCVOID *ppvCode, DWORD *pdwSize)
{
    switch(dwIndex) {
    case 0:
        *ppvCode = g_adwEpOverlay0;
        *pdwSize = NUMELMS(g_adwEpOverlay0);
        break;
    case 1:
        *ppvCode = g_adwEpOverlay1;
        *pdwSize = NUMELMS(g_adwEpOverlay1);
        break;
    case 2:
        *ppvCode = g_adwEpOverlay2;
        *pdwSize = NUMELMS(g_adwEpOverlay2);
        break;
    case 3:
        *ppvCode = g_adwEpOverlay3;
        *pdwSize = NUMELMS(g_adwEpOverlay3);
        break;
    case 4:
        *ppvCode = g_adwEpOverlay4;
        *pdwSize = NUMELMS(g_adwEpOverlay4);
        break;
    case 5:
        *ppvCode = g_adwEpOverlay5;
        *pdwSize = NUMELMS(g_adwEpOverlay5);
        break;
    default:
        *ppvCode = NULL;
        *pdwSize = 0;
        break;
    }
}

CMcpxEPDspManager::CMcpxEPDspManager(void)
{
    m_pGpDspManager = NULL;
    m_pDspDma = NULL;
    m_pState = NULL;
}

CMcpxEPDspManager::~CMcpxEPDspManager(void)
{
    DELETE_(m_pDspDma);
}

// The settings that the processor's program reads while it runs, in the shared memory.
EP_ENCODER_STATE *CMcpxEPDspManager::GetState(void)
{
    return m_pState;
}

// Lays the parts out in the shared memory and tells the processor's program where they are. What is not set in Control goes over as it lay on the
// stack; Scratch, the input and the output are set afterwards.
void CMcpxEPDspManager::Initialize(CMcpxGPDspManager *pGpDspManager)
{
    EP_CONTROL Control;
    LPCVOID pvCode;
    DWORD dwSize;
    DWORD dwOffset;
    DWORD i;

    m_pGpDspManager = pGpDspManager;
    m_pDspDma = NEW(CMcpxDspDma(MCPX_DSP_EP));
    m_pDspDma->Initialize(0);

    m_pDspDma->WriteScratch(0, g_adwEpLoader, sizeof(g_adwEpLoader));

    pvCode = g_adwEpProgram;
    dwSize = NUMELMS(g_adwEpProgram);
    m_pDspDma->WriteScratch(EP_PROGRAM_OFFSET, pvCode, dwSize * 4);

    Control.dwOverlayTable = 0x24;
    Control.dwOverlayCount = EP_OVERLAY_COUNT;
    dwOffset = EP_OVERLAYS_OFFSET / 4;                  // from here on in words

    for(i = 0; i < EP_OVERLAY_COUNT; i++) {
        GetOverlay(i, &pvCode, &dwSize);
        m_pDspDma->WriteScratch(dwOffset * 4, pvCode, dwSize * 4);
        Control.aOverlays[i].dwOffset = dwOffset;
        Control.aOverlays[i].dwSize = dwSize;
        dwOffset += dwSize;
    }

    Control.State.dwOffset = dwOffset;
    Control.State.dwSize = NUMELMS(g_adwEpState);
    m_pDspDma->WriteScratch(dwOffset * 4, g_adwEpState, sizeof(g_adwEpState));
    m_pState = (EP_ENCODER_STATE *)(m_pDspDma->GetScratch() + dwOffset * 4);
    dwOffset += NUMELMS(g_adwEpState);

    Control.dw58 = 0;
    Control.dw5c = 0;
    Control.dw64 = 0;
    Control.dw6c = 0;
    Control.Heap.dwOffset = dwOffset;
    Control.Heap.dwSize = EP_HEAP_WORDS;
    m_pDspDma->WriteScratch(EP_CONTROL_OFFSET, &Control, sizeof(Control));

    MapScratch(CMcpxCore::m_aMemory[MCPX_MEMORY_EP_SCRATCH].Size - EP_SHARED_PAGES * MCPX_PAGE_SIZE);
}

// The last three pages are seen by the first processor too: there it hands over the sound. dwOffset: where they begin, in bytes. The size that the
// program is told is 0x600 words, half of the three pages; why is not known.
void CMcpxEPDspManager::MapScratch(DWORD dwOffset)
{
    MCPX_ALLOC_CONTEXT actx[EP_SHARED_PAGES];
    DWORD i;

    ((EP_SCRATCH *)m_pDspDma->GetScratch())->Control.Scratch.dwOffset = dwOffset / 4;
    ((EP_SCRATCH *)m_pDspDma->GetScratch())->Control.Scratch.dwSize = 0x600;

    for(i = 0; i < EP_SHARED_PAGES; i++) {
        actx[i].VirtualAddress = m_pDspDma->GetScratch() + dwOffset;
        actx[i].PhysicalAddress = m_pDspDma->GetScratchAddress() + dwOffset;
        actx[i].Size = MCPX_PAGE_SIZE;
        dwOffset += MCPX_PAGE_SIZE;
    }
    m_pGpDspManager->MapMemory(actx, EP_SHARED_PAGES);
}

// Tells the program one of its two FIFOs and its size in bytes. The name "input" is a guess and may well be wrong: CMcpxCore gives it FIFO 0, and
// that is what the analog output plays, so the processor should write there.
void CMcpxEPDspManager::SetInput(DWORD dwFifo, DWORD dwSize)
{
    ((EP_SCRATCH *)m_pDspDma->GetScratch())->Control.dwInput = dwFifo;
    ((EP_SCRATCH *)m_pDspDma->GetScratch())->Control.dwInputSize = dwSize / 4;
}

// The FIFO for the digital output, and its size in bytes.
void CMcpxEPDspManager::SetOutput(DWORD dwFifo, DWORD dwSize)
{
    ((EP_SCRATCH *)m_pDspDma->GetScratch())->Control.dwOutput = dwFifo;
    ((EP_SCRATCH *)m_pDspDma->GetScratch())->Control.dwOutputEnabled = 1;
    ((EP_SCRATCH *)m_pDspDma->GetScratch())->Control.dwOutputReset = 1;
    ((EP_SCRATCH *)m_pDspDma->GetScratch())->Control.dwOutputSize = dwSize / 4;
}
