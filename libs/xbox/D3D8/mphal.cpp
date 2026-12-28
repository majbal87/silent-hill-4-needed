// Direct3D, mphal.cpp: single steps on the registers of the graphics chip. 0x18bab0 to 0x18d174. For most parts of the chip there is a function that puts them
// into a known state (...ControlInit), and for three of them one that starts them (HalDacLoad, HalGrControlLoad, HalFifoControlLoad); InitEngines and
// LoadEngines in mpcore.cpp call them in turn. The others change the channel, add an object, or wait.
// The functions that change PFIFO, but for HalFifoControlInit, stop it first (CACHES, PUSH0 and PULL0 = 0), change the registers and start it again.
// The names of the functions and of the members of CMiniport are not proven.
// HalGrInitObjectContext and HalGrInit3d were written with their text in the reference read before (the numbers of the second are the program's); the others
// are written from the program. (The reference is the decompilation of Jet Set Radio Future: libs/README.md, "Where the text comes from".)
// The names of the registers and their bits: miniport.h says where they come from.
#include "miniport.h"
#pragma optimize("s", on)

// PVIDEO, the overlay: it shows an image of its own (a film) over the frame
#define NV_PVIDEO_LUMINANCE(i) (0x8910 + (i) * 4)
#define NV_PVIDEO_CHROMINANCE(i) (0x8918 + (i) * 4)
#define NV_PVIDEO_SIZE_IN(i) (0x8928 + (i) * 4)
#define NV_PVIDEO_POINT_IN(i) (0x8930 + (i) * 4)
#define NV_PVIDEO_DS_DX(i) (0x8938 + (i) * 4)
#define NV_PVIDEO_DT_DY(i) (0x8940 + (i) * 4)

// PFIFO, which fetches the commands
#define NV_PFIFO_DELAY_0 0x2040
#define NV_PFIFO_TIMEOUT 0x204c             // ours
#define NV_PFIFO_RAMHT 0x2210               // where its tables lie in the chip's own memory
#define NV_PFIFO_RAMFC 0x2214
#define NV_PFIFO_RUNOUT_PUT 0x2410
#define NV_PFIFO_RUNOUT_GET 0x2420
#define NV_PFIFO_MODE 0x2504                // one bit for each channel whose commands PFIFO reads from memory by itself
#define NV_PFIFO_SIZE 0x250c
#define NV_PFIFO_CACHE0_HASH 0x3058
#define NV_PFIFO_CACHE1_PUSH1 0x3204        // the channel at work, and whether its commands are read from memory
#define NV_PFIFO_CACHE1_PUSH1_CHID_MASK 0x1f
#define NV_PFIFO_CACHE1_PUSH1_MODE_DMA 0x100
#define NV_PFIFO_CACHE1_DMA_FETCH 0x3224    // how many bytes it reads at a time (HalFifoOpenChannel)
#define NV_PFIFO_CACHE1_DMA_INSTANCE 0x322c
#define NV_PFIFO_CACHE1_DMA_CTL 0x3230
#define NV_PFIFO_CACHE1_REF 0x3248
#define NV_PFIFO_CACHE1_DMA_SUBROUTINE 0x324c
#define NV_PFIFO_CACHE1_PULL1 0x3254
#define NV_PFIFO_CACHE1_ACQUIRE_0 0x3260
#define NV_PFIFO_CACHE1_ACQUIRE_1 0x3264
#define NV_PFIFO_CACHE1_ACQUIRE_2 0x3268
#define NV_PFIFO_CACHE1_SEMAPHORE 0x326c
#define NV_PFIFO_CACHE1_ENGINE 0x3280

// Clocks and memory
#define NV_PBUS_FBIO_RAM 0x1218
#define NV_PFB_NVM 0x100214
#define NV_PRAMDAC_NVPLL_COEFF 0x680500
#define NV_PRAMDAC_MPLL_COEFF 0x680504
#define NV_PRAMDAC_VPLL_COEFF 0x680508

// PGRAPH, which carries the commands out
#define NV_PGRAPH_DEBUG_0 0x400080
#define NV_PGRAPH_DEBUG_1 0x400084
#define NV_PGRAPH_DEBUG_3 0x40008c
#define NV_PGRAPH_CTX_USER 0x400148         // the channel at work, in the bits below
#define NV_PGRAPH_CTX_USER_CHID_SHIFT 24
#define NV_PGRAPH_CTX_USER_CHID_MASK 0x1f000000
#define NV_PGRAPH_CTX_SWITCH1 0x40014c
#define NV_PGRAPH_CTX_SWITCH2 0x400150
#define NV_PGRAPH_CTX_SWITCH3 0x400154
#define NV_PGRAPH_CTX_SWITCH4 0x400158
#define NV_PGRAPH_FFINTFC_ST2 0x400764
#define INSTANCE_MASK 0xffff                // ours: a place in the chip's own memory, in units of 16 bytes, as the registers take it

// How HalFbControlInit divides the chip's own memory. The names are ours
#define INSTANCE_MEMORY_BYTES 0x5000
#define HASH_TABLE_BYTES 0x1000
#define FIFO_CONTEXT_BYTES 64
#define RUNOUT_BYTES 0x20
#define GR_CONTEXT_WORDS 0xdfc              // the state of PGRAPH for a channel; OpenChannel (mpcore.cpp) reserves the room

inline BYTE REG_RD08(void *Ptr, ULONG Addr) { return *(volatile BYTE *)((BYTE *)Ptr + Addr); }
inline void REG_WR08(void *Ptr, ULONG Addr, BYTE Val) { *(volatile BYTE *)((BYTE *)Ptr + Addr) = Val; }
extern "C" __declspec(dllimport) ULONG WINAPI MmClaimGpuInstanceMemory(ULONG NumberOfBytes, ULONG *NumberOfPaddingBytes);

namespace D3D {

// Remembers what the kernel had set, switches every part of the chip on, and works out how fast its three clocks run: memory, television output, and the chip's
// core. Nothing in this program reads the results.
void CMiniport::HalMcControlInit()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG M, N, O, P;

    m_SavedPmcEnable = REG_RD32(RegisterBase, NV_PMC_ENABLE);
    if (!m_SavedPmcEnable)
        REG_WR32(RegisterBase, NV_PMC_ENABLE, m_SavedPmcEnable);
    m_SavedPmcIntrEn0 = REG_RD32(RegisterBase, NV_PMC_INTR_EN_0);
    REG_WR32(RegisterBase, NV_PMC_ENABLE, 0xffffffff);

#define READ_CLOCK(Register, Pll, Clock) \
    M = REG_RD32(RegisterBase, Register) & 0xff; \
    N = (REG_RD32(RegisterBase, Register) >> 8) & 0xff; \
    O = 1; \
    P = (REG_RD32(RegisterBase, Register) >> 16) & 7; \
    Pll.M = M; \
    Pll.N = N; \
    Pll.O = O; \
    Pll.P = P; \
    Clock = M ? N * m_CrystalFreq / (O << P) / M : 0;

    READ_CLOCK(NV_PRAMDAC_MPLL_COEFF, m_MemoryPll, m_MemoryClock)
    READ_CLOCK(NV_PRAMDAC_VPLL_COEFF, m_VideoPll, m_VideoClock)
    READ_CLOCK(NV_PRAMDAC_NVPLL_COEFF, m_CorePll, m_CoreClock)
}

// Divides the chip's own memory, of which the kernel gives 20 KB: 4 KB for the table that BindToChannel fills, 128 bytes for PFIFO's state of two channels, 32
// for commands that it could not hand on; the rest is free, and ReserveInstMem gives it out.
// The three pieces must be named to PFIFO in the odd form of its registers: hence the shifts.
void CMiniport::HalFbControlInit()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG Padding, Address;

    m_SavedPfbCfg[0] = REG_RD32(RegisterBase, NV_PFB_CFG0);
    m_SavedPfbCfg[1] = REG_RD32(RegisterBase, NV_PFB_CFG1);
    m_Unknownb0 = (REG_RD32(RegisterBase, NV_PBUS_FBIO_RAM) & 0x100) == 0x100 ? 2 : 3;      // the kind of memory, by the name of the register; nothing reads it

    m_Unknown10 = MmClaimGpuInstanceMemory(INSTANCE_MEMORY_BYTES, &Padding) - INSTANCE_MEMORY_BYTES;
    Address = Padding + NV_PRAMIN;
    m_FifoHashAddr = Address;
    REG_WR32(RegisterBase, NV_PFIFO_RAMHT, ((Padding >> 8) & 0x1f0) | 0x03000000);
    Address += HASH_TABLE_BYTES;
    m_FifoContextAddr = Address;
    Address += NUM_FIFOS_NV20 * FIFO_CONTEXT_BYTES;
    m_FifoRunoutAddr = Address;
    REG_WR32(RegisterBase, NV_PFIFO_RAMFC, (((Address & 0x1fc00) | 0x200) << 7) | ((m_FifoContextAddr >> 8) & 0x1fc));
    m_FreeInstAddr = (Address + RUNOUT_BYTES - NV_PRAMIN) >> 4;
    REG_WR32(RegisterBase, NV_PFB_NVM, REG_RD32(RegisterBase, NV_PFB_NVM) & ~1);
    for (ULONG i = NV_PRAMIN; i < NV_PRAMIN + INSTANCE_MEMORY_BYTES; i += 4)
        REG_WR32(RegisterBase, Padding + i, 0);
    m_GrCtxTableBase = ReserveInstMem(8);
}

// The part that sends the frame to the television still has the registers of an old VGA card: write the number of one (CRX), then read or write its value (CR).
// The numbers 0x1b, 0x20 and 0x52 below were not looked up; what is set there and in the next three registers seems to be how early and how much the output
// reads from memory (a guess from their names).
#define NV_PRMCIO_CR 0x6013d5
#define NV_CIO_SR_LOCK 0x1f                 // 0x57 opens the numbers behind it, 0x99 shuts them; read, it is 0 if they are shut
#define NV_CIO_SR_UNLOCK_VALUE 0x57
#define NV_CIO_SR_LOCK_VALUE 0x99
#define NV_PVIDEO_FIFO_THRESHOLD 0x8088     // ours
#define NV_PVIDEO_FIFO_BURST 0x808c         // ours
#define NV_PCRTC_CONFIG 0x600804
#define CRTC_RD(index) (REG_WR08(RegisterBase, NV_PRMCIO_CRX, index), REG_RD08(RegisterBase, NV_PRMCIO_CR))
#define CRTC_WR(index, value) REG_WR08(RegisterBase, NV_PRMCIO_CRX, index); REG_WR08(RegisterBase, NV_PRMCIO_CR, value)

// The output to the television. If its numbers were shut before, they are shut again at the end.
void CMiniport::HalDacControlInit()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    BYTE Lock = CRTC_RD(NV_CIO_SR_LOCK);

    CRTC_WR(NV_CIO_SR_LOCK, NV_CIO_SR_UNLOCK_VALUE);

    BYTE Pad = CRTC_RD(0x52);

    Pad += 4;
    CRTC_WR(0x52, Pad);

    REG_WR32(RegisterBase, NV_PVIDEO_FIFO_THRESHOLD, (REG_RD32(RegisterBase, NV_PVIDEO_FIFO_THRESHOLD) & 0xfffff43f) | 0x400);
    REG_WR32(RegisterBase, NV_PVIDEO_FIFO_THRESHOLD, (REG_RD32(RegisterBase, NV_PVIDEO_FIFO_THRESHOLD) & 0xf43fffff) | 0x4000000);
    REG_WR32(RegisterBase, NV_PVIDEO_FIFO_BURST, (REG_RD32(RegisterBase, NV_PVIDEO_FIFO_BURST) & 0xfffff40f) | 0x400);
    REG_WR32(RegisterBase, NV_PVIDEO_FIFO_BURST, (REG_RD32(RegisterBase, NV_PVIDEO_FIFO_BURST) & 0xf40fffff) | 0x4000000);
    CRTC_WR(0x20, 0x29);
    CRTC_WR(0x1b, 0x05);
    REG_WR32(RegisterBase, NV_PCRTC_CONFIG, (REG_RD32(RegisterBase, NV_PCRTC_CONFIG) & ~5) | 2);
    if (!Lock) {
        CRTC_WR(NV_CIO_SR_LOCK, NV_CIO_SR_LOCK_VALUE);
    }
}

// The overlay: both of its buffers get neutral values. That they are neutral (no other brightness, colors or size) is a guess from the names of the registers.
void CMiniport::HalVideoControlInit()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;

    for (int i = 0; i < 2; i++) {
        REG_WR32(RegisterBase, NV_PVIDEO_LUMINANCE(i), 0x1000);
        REG_WR32(RegisterBase, NV_PVIDEO_CHROMINANCE(i), 0x1000);
        REG_WR32(RegisterBase, NV_PVIDEO_DS_DX(i), 0x100000);
        REG_WR32(RegisterBase, NV_PVIDEO_DT_DY(i), 0x100000);
        REG_WR32(RegisterBase, NV_PVIDEO_POINT_IN(i), 0);
        REG_WR32(RegisterBase, NV_PVIDEO_SIZE_IN(i), 0xffffffff);
    }
}

// Clears the table in which PGRAPH finds the state of each channel, and tells it where the table lies.
void CMiniport::HalGrControlInit()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;

    ULONG TableBase = m_GrCtxTableBase;

    REG_WR32(RegisterBase, NV_PGRAPH_CHANNEL_CTX_TABLE, TableBase & INSTANCE_MASK);
    for (ULONG i = 0; i < NUM_FIFOS_NV20; i++)
        INST_WR32(RegisterBase, TableBase, i << 2, 0);
}

// PFIFO: empties its queues and chooses its interrupts. It is started by HalFifoControlLoad.
void CMiniport::HalFifoControlInit()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;

    m_FifoRetryCount = 0xff;
    m_Unknown124 = 0x800000;
    m_FifoIntrEn0 = 0x01111111;
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUT, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_GET, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUT, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_GET, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE0_HASH, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_HASH, 0);
    REG_WR32(RegisterBase, NV_PFIFO_MODE, m_FifoDmaChannels);
    REG_WR32(RegisterBase, NV_PFIFO_DMA, 0);
    REG_WR32(RegisterBase, NV_PFIFO_SIZE, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_STATE, 0);
    REG_WR32(RegisterBase, NV_PFIFO_RUNOUT_PUT, 0);
    REG_WR32(RegisterBase, NV_PFIFO_RUNOUT_GET, 0);
}

// Waits until nothing is being drawn. If the chip interrupts meanwhile, the work is done here: PGRAPH stands still until it is done, and this loop would never end.
void CMiniport::HalGrIdle()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;

    while (REG_RD32(RegisterBase, NV_PGRAPH_STATUS)) {
        ULONG Pending = REG_RD32(RegisterBase, NV_PMC_INTR_0);

        if (Pending & NV_PMC_INTR_0_PGRAPH_PENDING)
            ServiceGrInterrupt();
        if (Pending & NV_PMC_INTR_0_PCRTC_PENDING)
            VBlank();
    }
}

// Lets PGRAPH write its state for a channel into the chip's own memory, and leaves it without a channel.
void CMiniport::HalGrUnloadChannelContext(ULONG ChID)
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;

    if (ChID == NUM_FIFOS_NV20)
        return;
    REG_WR32(RegisterBase, NV_PGRAPH_CHANNEL_CTX_POINTER, m_GrCtxTable[ChID] & INSTANCE_MASK);
    REG_WR32(RegisterBase, NV_PGRAPH_CHANNEL_CTX_TRIGGER, NV_PGRAPH_CHANNEL_CTX_TRIGGER_WRITE_OUT);
    HalGrIdle();
    REG_WR32(RegisterBase, NV_PGRAPH_CTX_CONTROL, 0x10000000);
}

// Where PFIFO's state for a channel is kept while another one is at work: 64 bytes for each, one word for each register in the order below.
#define FIFO_CONTEXT(ChID, Offset) ((ChID) * FIFO_CONTEXT_BYTES + FifoContextAddr + (Offset))

// Puts PFIFO's state for the channel at work into memory and fetches that of channel ChID. Direct3D has only channel 0; both callers (HalFifoControlLoad and
// ShutdownEngines) change to channel 1, which is never opened.
void CMiniport::HalFifoContextSwitch(ULONG ChID)
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG FifoContextAddr = m_FifoContextAddr;
    ULONG Caches = REG_RD32(RegisterBase, NV_PFIFO_CACHES);
    ULONG Push = REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PUSH0);
    ULONG Pull = REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PULL0);
    ULONG Old;

    REG_WR32(RegisterBase, NV_PFIFO_CACHES, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 0);

    Old = REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PUSH1) & NV_PFIFO_CACHE1_PUSH1_CHID_MASK;
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x00), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUT));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x04), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_GET));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x08), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_REF));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x0c), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_INSTANCE));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x10), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_STATE));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x14), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_FETCH));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x18), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_ENGINE));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x1c), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PULL1));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x20), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_ACQUIRE_2));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x24), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_ACQUIRE_1));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x28), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_ACQUIRE_0));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x2c), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_SEMAPHORE));
    REG_WR32(RegisterBase, FIFO_CONTEXT(Old, 0x30), REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_SUBROUTINE));

    // If the old channel has not read all its commands, the chip must know that it is to go on later.
    if (REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PUSH1) & NV_PFIFO_CACHE1_PUSH1_MODE_DMA) {
        ULONG Channels = REG_RD32(RegisterBase, NV_PFIFO_DMA);
        ULONG Waiting = ~(1 << Old) & Channels;
        if (REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUT) != REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_GET))
            Waiting |= 1 << Old;
        REG_WR32(RegisterBase, NV_PFIFO_DMA, Waiting);
    }

    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH1, ChID & NV_PFIFO_CACHE1_PUSH1_CHID_MASK);
    if ((m_FifoDmaChannels & (1 << ChID)) && ChID != 1)
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH1, REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PUSH1) | NV_PFIFO_CACHE1_PUSH1_MODE_DMA);

    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUT, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x00)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_GET, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x04)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_REF, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x08)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_INSTANCE, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x0c)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_STATE, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x10)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_FETCH, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x14)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_ENGINE, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x18)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL1, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x1c)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_ACQUIRE_2, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x20)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_ACQUIRE_1, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x24)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_ACQUIRE_0, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x28)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_SEMAPHORE, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x2c)));
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_SUBROUTINE, REG_RD32(RegisterBase, FIFO_CONTEXT(ChID, 0x30)));
    if ((m_FifoDmaChannels & (1 << ChID)) && ChID != 1)
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH, 1);
    REG_WR32(RegisterBase, NV_PFIFO_TIMEOUT, 0x1fffff);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, Pull);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, Push);
    REG_WR32(RegisterBase, NV_PFIFO_CACHES, Caches);
}

// From now on each vertical blank interrupts; one that is left over is taken back first.
void CMiniport::HalDacLoad()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;

    REG_WR32(RegisterBase, NV_PCRTC_INTR_0, 1);
    REG_WR32(RegisterBase, NV_PCRTC_INTR_EN_0, 1);
}

// Makes channel m_FifoChID ready to read commands from memory. Trigger and Size: how many bytes PFIFO fetches at a time (multiples of 8 and 32, up to 256);
// Requests: how many fetches may be under way (up to 15).
// DataObject: the stretch of memory in which the commands lie. The state is written twice, into the chip's own memory and into the registers, because the
// channel is at work from now on.
void CMiniport::HalFifoOpenChannel(ULONG Trigger, ULONG Size, ULONG Requests, OBJECTINFO *DataObject)
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG ChID = m_FifoChID;
    ULONG Caches = REG_RD32(RegisterBase, NV_PFIFO_CACHES);     // read, but never used, as the program does; HalFifoContextSwitch writes such a value back at its end, this function writes 1
    ULONG i, Fetch;

    REG_WR32(RegisterBase, NV_PFIFO_CACHES, 0);
    for (i = 0; i < GR_CONTEXT_WORDS; i++)  // PGRAPH's state for the channel
        INST_WR32(RegisterBase, m_GrCtxInstance, i << 2, 0);
    REG_WR32(RegisterBase, NV_PRAMIN + (m_GrCtxTableBase << 4) + (ChID << 2), m_GrCtxInstance);      // for the chip, and below for us
    m_GrCtxTable[ChID] = m_GrCtxInstance;

    ULONG Context = m_FifoContextAddr + (ChID << 6);

    for (i = 0; i < 16; i++)
        REG_WR32(RegisterBase, Context + i * 4, 0);
    REG_WR32(RegisterBase, Context + 0xc, DataObject->Instance);
    if (Trigger < 8)
        Trigger = 8;
    if (Trigger > 256)
        Trigger = 256;
    Trigger = (Trigger >> 3) - 1;
    if (Size < 32)
        Size = 32;
    if (Size > 256)
        Size = 256;
    Size = (Size >> 5) - 1;
    if (Requests > 15)
        Requests = 15;
    Fetch = ((((Requests & 0x1f) << 3 | (Size & 7)) << 10) | (Trigger & 0x1f)) << 3;
    REG_WR32(RegisterBase, Context + 0x14, Fetch);

    m_FifoDmaChannels |= 1 << ChID;
    REG_WR32(RegisterBase, NV_PFIFO_MODE, m_FifoDmaChannels);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH1, ChID & NV_PFIFO_CACHE1_PUSH1_CHID_MASK);
    if (m_FifoDmaChannels & (1 << ChID))
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH1, REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PUSH1) | NV_PFIFO_CACHE1_PUSH1_MODE_DMA);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUT, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_GET, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_INSTANCE, DataObject->Instance);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_CTL, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_STATE, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_ENGINE, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_FETCH, Fetch);
    if (m_FifoDmaChannels & (1 << ChID))
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH, 1);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 1);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, 1);
    REG_WR32(RegisterBase, NV_PFIFO_CACHES, 1);
    m_FifoOpenChannels |= 1 << ChID;
}

// Writes one line of the table by which PFIFO finds an object from its number: the number, then the channel, who works with it (OBJECTINFO::Engine) and where
// it lies. The highest bit says that the line is in use.
void CMiniport::HalFifoHashAdd(ULONG Entry, ULONG Handle, ULONG ChID, ULONG Instance, ULONG Engine)
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG Address = m_FifoHashAddr + Entry * 8;

    REG_WR32(RegisterBase, Address, Handle);
    REG_WR32(RegisterBase, Address + 4, 0x80000000 | (ChID << 24) | (Engine << 16) | (Instance & INSTANCE_MASK));
}

// The first four words of an object in the chip's own memory. The lowest byte is its class; what the other bits say was not looked up.
void CMiniport::HalGrInitObjectContext(ULONG Instance, ULONG ClassNum)
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG ctx1 = ClassNum & 0xff;
    ULONG ctx2 = 0;
    ULONG ctx3 = 0;

    switch (ClassNum) {
    case NV20_KELVIN_PRIMITIVE:
        ctx2 = 0x0a00;
        break;
    case NV03_MEMORY_TO_MEMORY_FORMAT:
        ctx1 |= 0x01000000;
        break;
    case NV04_CONTEXT_PATTERN:
        ctx2 = 0x0201;
        break;
    case NV04_CONTEXT_COLOR_KEY:
        ctx2 = 0x0b00;
        break;
    }
    INST_WR32(RegisterBase, Instance, 0, ctx1);
    INST_WR32(RegisterBase, Instance, 4, ctx2);
    INST_WR32(RegisterBase, Instance, 8, 0);
    INST_WR32(RegisterBase, Instance, 12, ctx3);
}

// Fills the stretch of the chip's own memory where PGRAPH keeps its state for the channel, word by word: what everything is before the first command.
// HalGrLoadChannelContext then lets PGRAPH read it.
// What most words are was not looked up; the numbers are the program's. Known are the instructions and the constants for vertex programs, by their count and
// their contents.
void CMiniport::HalGrInit3d()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG Context = m_GrCtxTable[m_FifoChID];
    ULONG i;
    ULONG First, Constants, Lights, LightConsts, LightRanges;   // ours: where some of the parts begin
    ULONG offset;                                               // in words

#define PUT(value) INST_WR32(RegisterBase, Context, offset++ << 2, value)
#define PUT2(value) PUT(value); PUT(value)
#define PUT4(value) PUT2(value); PUT2(value)
#define PUT8(value) PUT4(value); PUT4(value)
#define PUT4F(a, b, c, d) PUT(a); PUT(b); PUT(c); PUT(d)
#define FILL(count, value) for (i = 0; i < (count); i++) PUT(value)
#define FLOAT_ONE 0x3f800000                                    // the bits of 1.0 and so on
#define FLOAT_TWO 0x40000000
#define FLOAT_HALF 0x3f000000
#define FLOAT_MINUS_ONE 0xbf800000
#define FLOAT_1E30 0x7149f2ca

    First = INST_RD32(RegisterBase, Context, 0);
    First |= 1;                                                 // presumably: this channel has a 3D state
    INST_WR32(RegisterBase, Context, 0, First);

    offset = 0xcf;                                              // what stands in front of it, but for the first word, stays 0 (HalFifoOpenChannel)
    PUT(0xffff0000);
    PUT8(0); PUT8(0); PUT8(0);
    PUT2(0x0fff0000);
    PUT8(0); PUT8(0); PUT8(0); PUT8(0); PUT8(0); PUT8(0); PUT4(0); PUT(0);
    PUT(0x101);
    PUT4(0);
    PUT(0x111);
    PUT4(0); PUT(0);
    PUT(0x44400000);
    PUT8(0); PUT2(0);
    PUT4(0x30303);
    PUT4(0);
    PUT4(0x80000);
    PUT2(0);
    PUT4(0x01012000);
    PUT4(0x105b8);
    PUT4(0x00080008);
    PUT8(0);
    FILL(8, 0x07ff0000);
    FILL(8, 0x07ff0000);
    PUT2(0);
    PUT(0x4b7fffff);                                            // the farthest depth, 16777215.0
    PUT8(0); PUT8(0); PUT4(0); PUT(0);
    PUT(1);
    PUT(0);
    PUT(0x4000);
    PUT2(0);
    PUT(1);
    PUT(0);
    PUT(0x00040000);
    PUT(0x00010000);
    PUT2(0); PUT(0);

    FILL(35, 0);
    FILL(29, 0);
    FILL(29, 0);
    FILL(29, 0);
    FILL(2, 0);
    FILL(128, 0);
    FILL(128, 0);
    FILL(128, 0);
    FILL(128, 0);
    FILL(192, 0);
    FILL(480, 0);
    for (i = 0; i < 136 * 4; i += 4) {                          // the memory for vertex programs: 136 instructions that do nothing, their fourth word first
        PUT4F(0x10700ff9, 0x0436086c, 0x000c001b, 0);
    }

    Constants = offset;                                         // the 192 constants for vertex programs, four numbers each
    FILL(192 * 4, 0);
    Lights = offset;
    FILL(26 * 4, 0);
    FILL(52 * 4, 0);
    LightConsts = offset;
    FILL(4, 0);
    LightRanges = offset;
    FILL(20, 0);
    FILL(15, 0);
    FILL(14, 0);
    FILL(68, 0);
    FILL(32, 0);
    FILL(15, 0);
    FILL(1, 0);

    // Some of the constants are not zero. The four numbers of each stand here in reverse order, w first. 60 to 62 (0x3c to 0x3e) are g_FixedFunctionConstants
    // of vshader.cpp; 56 and 57 have the values that D3DDevice_SetShaderConstantMode sends as eye position and fog plane.
    offset = Constants + (0x38 << 2);
    PUT4F(FLOAT_ONE, 0, 0, 0);
    offset = Constants + (0x3c << 2);
    PUT4F(FLOAT_TWO, FLOAT_ONE, FLOAT_HALF, 0);
    offset = Constants + (0x3d << 2);
    PUT4F(FLOAT_TWO, FLOAT_ONE, 0, FLOAT_MINUS_ONE);
    offset = Constants + (0x3e << 2);
    PUT4F(0, FLOAT_MINUS_ONE, 0, 0);
    offset = Constants + (0x39 << 2);
    PUT4F(0, FLOAT_ONE, 0, 0);
    offset = Constants + (0x3f << 2);
    PUT4F(0, 0, 0, 0);

    offset = Lights + (0x16 << 2);
    PUT4F(0, 0, 0, 0);
    offset = Lights + (0x10 << 2);
    PUT4F(0, 0, FLOAT_ONE >> 10, 0);                            // floats with 22 bits only
    offset = Lights + (0x11 << 2);
    PUT4F(0, 0, 0, 0);
    offset = Lights + (0x13 << 2);
    PUT4F(0, 0, 0, 0);
    offset = Lights + (0x18 << 2);
    PUT4F(0, FLOAT_ONE >> 20, 0, 0);

    INST_WR32(RegisterBase, Context, (LightConsts + 1) << 2, FLOAT_MINUS_ONE >> 10);
    INST_WR32(RegisterBase, Context, (LightRanges + 4) << 2, FLOAT_1E30 >> 10);         // how far each of the eight lights reaches
    INST_WR32(RegisterBase, Context, (LightRanges + 5) << 2, FLOAT_1E30 >> 10);
    INST_WR32(RegisterBase, Context, (LightRanges + 6) << 2, FLOAT_1E30 >> 10);
    INST_WR32(RegisterBase, Context, (LightRanges + 7) << 2, FLOAT_1E30 >> 10);
    INST_WR32(RegisterBase, Context, (LightRanges + 8) << 2, FLOAT_1E30 >> 10);
    INST_WR32(RegisterBase, Context, (LightRanges + 9) << 2, FLOAT_1E30 >> 10);
    INST_WR32(RegisterBase, Context, (LightRanges + 10) << 2, FLOAT_1E30 >> 10);
    INST_WR32(RegisterBase, Context, (LightRanges + 11) << 2, FLOAT_1E30 >> 10);
}

// Gives PGRAPH the state of a channel, or of none (NUM_FIFOS_NV20). The state of the old one is written into memory first.
void CMiniport::HalGrLoadChannelContext(ULONG ChID)
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG Fifo;

    if (REG_RD32(RegisterBase, NV_PGRAPH_INTR))
        ServiceGrInterrupt();
    Fifo = REG_RD32(RegisterBase, NV_PGRAPH_FIFO);
    REG_WR32(RegisterBase, NV_PGRAPH_FIFO, 0);
    HalGrIdle();
    if (m_GrChID != ChID)
        HalGrUnloadChannelContext(m_GrChID);
    m_GrChID = ChID;
    if (ChID == NUM_FIFOS_NV20) {           // in the two values for CTX_CONTROL below, 0x10000 is the difference: a channel is loaded
        REG_WR32(RegisterBase, NV_PGRAPH_CTX_CONTROL, 0x10000100);
        REG_WR32(RegisterBase, NV_PGRAPH_FFINTFC_ST2, 0x08000000);
        REG_WR32(RegisterBase, NV_PGRAPH_FIFO, Fifo | 1);
    } else {
        if (m_GrCurrentObjects3d[ChID]) {
            ULONG Unused;                   // reading makes the chip finish the write

            REG_WR32(RegisterBase, NV_PGRAPH_DEBUG_0, 0x00070000);
            Unused = REG_RD32(RegisterBase, NV_PGRAPH_DEBUG_0);
            REG_WR32(RegisterBase, NV_PGRAPH_DEBUG_0, 0);
            Unused = REG_RD32(RegisterBase, NV_PGRAPH_DEBUG_0);
            REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, 0x3d0000);
            for (ULONG i = 0; i < 15; i++)
                REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, 0);
        }
        REG_WR32(RegisterBase, NV_PGRAPH_DEBUG_1, REG_RD32(RegisterBase, NV_PGRAPH_DEBUG_1) | 0x01000000);
        REG_WR32(RegisterBase, NV_PGRAPH_CTX_USER, (ChID & 0x1f) << NV_PGRAPH_CTX_USER_CHID_SHIFT);
        REG_WR32(RegisterBase, NV_PGRAPH_CHANNEL_CTX_POINTER, m_GrCtxTable[ChID] & INSTANCE_MASK);
        REG_WR32(RegisterBase, NV_PGRAPH_CHANNEL_CTX_TRIGGER, NV_PGRAPH_CHANNEL_CTX_TRIGGER_READ_IN);
        HalGrIdle();
        REG_WR32(RegisterBase, NV_PGRAPH_CTX_USER, (REG_RD32(RegisterBase, NV_PGRAPH_CTX_USER) & ~NV_PGRAPH_CTX_USER_CHID_MASK) | ((ChID & 0x1f) << NV_PGRAPH_CTX_USER_CHID_SHIFT));
        REG_WR32(RegisterBase, NV_PGRAPH_CTX_CONTROL, 0x10010100);
        REG_WR32(RegisterBase, NV_PGRAPH_FFINTFC_ST2, REG_RD32(RegisterBase, NV_PGRAPH_FFINTFC_ST2) & 0xcfffffff);
    }
}

// Starts PFIFO. At the end CACHES is set to 1 and at once to 0 again, so it really runs only when HalFifoOpenChannel has set it to 1.
void CMiniport::HalFifoControlLoad()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;

    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_FETCH, 0x000f0078);
    REG_WR32(RegisterBase, NV_PFIFO_TIMESLICE, 0x0101ffff);
    REG_WR32(RegisterBase, NV_PFIFO_DELAY_0, m_FifoRetryCount & 0x3ff);
    REG_WR32(RegisterBase, NV_PFIFO_CACHES, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE0_PUSH0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE0_PULL0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH, 0);
    HalFifoContextSwitch(1);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUT, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_GET, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 1);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, 1);
    REG_WR32(RegisterBase, NV_PFIFO_CACHES, 1);
    REG_WR32(RegisterBase, NV_PFIFO_CACHES, 0);
}

// Writes one word into PGRAPH's inner memory. Two statements: not for an if without braces.
#define RDI_WR(place, value) REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, NV_PGRAPH_RDI_MEMORY(place)); REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, value)

// Resets PGRAPH and starts it: sets its switches (the NV_PGRAPH_DEBUG_ registers and others; their bits were not looked up, but for the three that
// CommonSetDebugRegisters in state.cpp changes) and gives it copies of what PFB's registers say about the tiles and the memory.
void CMiniport::HalGrControlLoad()
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG x;
    int i;

    REG_WR32(RegisterBase, NV_PMC_ENABLE, REG_RD32(RegisterBase, NV_PMC_ENABLE) & ~NV_PMC_ENABLE_PGRAPH);
    REG_WR32(RegisterBase, NV_PMC_ENABLE, REG_RD32(RegisterBase, NV_PMC_ENABLE) | NV_PMC_ENABLE_PGRAPH);

    m_GraphicsDebugOther[0] = 0;
    m_GraphicsDebugOther[1] = 0x118700;
    m_GraphicsDebugOther[2] = 0x28c3ff;
    m_GraphicsDebugOther[3] = 0xf3de0479;
    m_GraphicsDebugOther[4] = 0;
    m_GraphicsDebug0 = 4;
    m_GraphicsDebug1 = 0x45ead10e;
    m_GraphicsDebugMore[0] = 0;
    m_GraphicsDebugMore[1] = 0x78;
    m_GraphicsDebugMore[2] = 0x40;
    m_GraphicsDebugMore[3] = 0;
    REG_WR32(RegisterBase, NV_PGRAPH_DEBUG_0, m_GraphicsDebugOther[0]);
    REG_WR32(RegisterBase, NV_PGRAPH_DEBUG_1, m_GraphicsDebugOther[1]);
    REG_WR32(RegisterBase, 0x400880, m_GraphicsDebugOther[2]);
    REG_WR32(RegisterBase, NV_PGRAPH_DEBUG_3, m_GraphicsDebugOther[3]);
    REG_WR32(RegisterBase, 0x400090, m_GraphicsDebugOther[4]);
    REG_WR32(RegisterBase, NV_PGRAPH_SWITCHES_0, m_GraphicsDebug0);
    REG_WR32(RegisterBase, NV_PGRAPH_SWITCHES_1, m_GraphicsDebug1);
    REG_WR32(RegisterBase, 0x400b84, m_GraphicsDebugMore[0]);
    REG_WR32(RegisterBase, 0x400098, m_GraphicsDebugMore[1]);
    REG_WR32(RegisterBase, 0x40009c, m_GraphicsDebugMore[2]);
    REG_WR32(RegisterBase, 0x400b88, m_GraphicsDebugMore[3]);
    REG_WR32(RegisterBase, NV_PGRAPH_CHANNEL_CTX_TABLE, m_GrCtxTableBase & INSTANCE_MASK);
    HalGrIdle();
    for (i = 0; i < 8; i++) {
        x = REG_RD32(RegisterBase, NV_PFB_TLIMIT(i));
        REG_WR32(RegisterBase, NV_PGRAPH_TLIMIT(i), x);
        RDI_WR(NV_PGRAPH_RDI_TLIMIT(i), x);
        x = REG_RD32(RegisterBase, NV_PFB_TSIZE(i));
        REG_WR32(RegisterBase, NV_PGRAPH_TSIZE(i), x);
        RDI_WR(NV_PGRAPH_RDI_TSIZE(i), x);
        x = REG_RD32(RegisterBase, NV_PFB_TILE(i));
        REG_WR32(RegisterBase, NV_PGRAPH_TILE(i), x);
        RDI_WR(NV_PGRAPH_RDI_TILE(i), x);
    }
    for (i = 0; i < 8; i++) {
        x = REG_RD32(RegisterBase, NV_PFB_ZCOMP(i));
        REG_WR32(RegisterBase, NV_PGRAPH_ZCOMP(i), x);
        RDI_WR(NV_PGRAPH_RDI_ZCOMP(i), x);
    }
    x = REG_RD32(RegisterBase, NV_PFB_ZCOMP_OFFSET);
    REG_WR32(RegisterBase, NV_PGRAPH_ZCOMP_OFFSET, x);
    RDI_WR(NV_PGRAPH_RDI_ZCOMP_OFFSET, x);
    x = REG_RD32(RegisterBase, NV_PFB_CFG0);
    REG_WR32(RegisterBase, NV_PGRAPH_CFG0_COPY, x);
    RDI_WR(NV_PGRAPH_RDI_CFG0, x);
    x = REG_RD32(RegisterBase, NV_PFB_CFG1);
    REG_WR32(RegisterBase, NV_PGRAPH_CFG1_COPY, x);
    RDI_WR(NV_PGRAPH_RDI_CFG1, x);
    REG_WR32(RegisterBase, NV_PGRAPH_CTX_SWITCH1, 0);
    REG_WR32(RegisterBase, NV_PGRAPH_CTX_SWITCH2, 0);
    REG_WR32(RegisterBase, NV_PGRAPH_CTX_SWITCH3, 0);
    REG_WR32(RegisterBase, NV_PGRAPH_CTX_SWITCH4, 0);
    REG_WR32(RegisterBase, NV_PGRAPH_CTX_CONTROL, 0x10000000);
    REG_WR32(RegisterBase, NV_PGRAPH_FFINTFC_ST2, 0x08000000);
    HalGrLoadChannelContext(m_GrChID);
}
}
