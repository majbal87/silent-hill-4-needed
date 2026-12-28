// Direct3D, mpcore.cpp: sets the graphics chip up, gives it objects to work with, waits for it, and stops it again. CDevice::Init and UnInit (dxgcreate.cpp)
// call most of it. The single steps on the registers are in mphal.cpp.
// The order is: InitHardware (which calls MapRegisters, ReadChipInfo, InitEngines, LoadEngines and connects the interrupt), CreateCtxDmaObject for each stretch
// of memory, OpenChannel, BindToChannel for these objects, CreateGrObject for each object that draws or copies. ShutdownEngines ends it.
// Six functions were written with their text in the reference read before: ReserveInstMem, InitGammaRamp, BindToChannel, GetAddressInfo, CreateCtxDmaObject,
// CreateGrObject. The others are written from the program. (The reference is the decompilation of Jet Set Radio Future: libs/README.md, "Where the text comes
// from".)
// This file, mphal.cpp, mpmode.cpp and mpscan.cpp are built for size; the settings of the whole library are for speed.
// Names of ours: OpenChannel, MapRegisters, ReadChipInfo, InitEngines, LoadEngines, FinishFifo, StopFifo, GetTimer, EnableTimerInterrupt, SetTimerAlarm,
// FirstFlip, SetTile, ClearTile, ShutdownEngines.
#include "miniport.h"
#pragma optimize("s", on)

#define NV20_GR_CONTEXT_SIZE 0x330          // ours: the bytes that the 3D object takes in the chip's own memory
#define GR_CONTEXT_BLOCKS 0x37f             // ours: the state of PGRAPH for a channel, in units of 16 bytes; HalFifoOpenChannel (mphal.cpp) clears it
#define REGISTER_BASE ((void *)0xfd000000)  // ours: where the chip's registers stand in the processor's memory
// The three ways in which the chip can name memory, by the names of the numbers: over the PCI bus, as its own, over the AGP bus. This console has only one
// memory for the processor and the chip.
#define ADDR_SYSMEM 1
#define ADDR_FBMEM 2
#define ADDR_AGPMEM 3
#define NV_DMA_PAGE_ENTRY_LINEAR 0x00001000
#define NV_DMA_PAGE_TABLE_PRESENT 0x00002000
#define NV_DMA_FLAGS_MAPPING_COHERENCY_CACHED 0x00008000
#define NV_DMA_TARGET_NODE_NVM 0x00000000
#define NV_DMA_TARGET_NODE_PCI 0x00020000
#define NV_DMA_TARGET_NODE_AGP 0x00030000
#define NV_RAMHT_ENGINE_GRAPHICS 1

extern "C" int __cdecl _outp(unsigned short, int);
#pragma intrinsic(_outp)

union ULARGE_INTEGER { struct { DWORD LowPart, HighPart; }; ULONGLONG QuadPart; };

namespace D3D {

// Takes some of the chip's own memory; nobody gives it back.
ULONG CMiniport::ReserveInstMem(ULONG blocks)
{
    ULONG instance = m_FreeInstAddr;

    m_FreeInstAddr += blocks;
    return instance;
}

// A gamma ramp that changes nothing.
void CMiniport::InitGammaRamp(ULONG RampNo)
{
    D3DGAMMARAMP *GammaRamp = &m_GammaRamp[RampNo];

    for (DWORD i = 0; i < 256; i++) {
        GammaRamp->red[i] = (BYTE)i;
        GammaRamp->green[i] = (BYTE)i;
        GammaRamp->blue[i] = (BYTE)i;
    }
}

// Opens channel 0, through which Direct3D sends its commands. *ppChannel gets the address of the channel's registers (CDevice::CHANNEL). DataObject is the
// stretch of memory in which the push buffer lies. Always returns TRUE, like the other functions here that return a BOOL, but for InitHardware.
BOOL CMiniport::OpenChannel(ULONG ClassNum, void *pUnused, OBJECTINFO *DataObject, ULONG Unused, void **ppChannel)
{
    m_FifoChID = 0;
    m_FifoDmaChannels = 0;
    m_Unknown110 = 0;
    m_Unknown118 = 0;
    m_GrCtxInstance = ReserveInstMem(GR_CONTEXT_BLOCKS);
    HalFifoOpenChannel(128, 128, 8, DataObject);
    *ppChannel = (BYTE *)m_RegisterBase + NV_USER + m_FifoChID * NV_USER_CHANNEL_SIZE;
    return TRUE;
}

// Tells the chip which object a number (Handle) means: only then can a command name it. The chip looks the number up in a hash table, at a place that is made
// of the number's bits.
// Direct3D's own numbers are all below 32 (dxgcreate.cpp), so the place is the number itself.
BOOL CMiniport::BindToChannel(OBJECTINFO *Object)
{
    ULONG Handle = Object->Handle;
    ULONG Hash = (Handle >> 11) ^ Handle;

    Hash = ((Hash >> 11) ^ Handle) & 0x7ff;
    HalFifoHashAdd(Hash, Object->Handle, m_FifoChID, Object->Instance, Object->Engine);
    return TRUE;
}

// Finds the chip and lets it use the memory by itself; no interrupts yet.
BOOL CMiniport::MapRegisters()
{
    m_RegisterBase = REGISTER_BASE;
    REG_WR32(REGISTER_BASE, NV_PBUS_PCI_NV_1, REG_RD32(REGISTER_BASE, NV_PBUS_PCI_NV_1) | NV_PBUS_PCI_NV_1_BUS_MASTER);
    REG_WR32(REGISTER_BASE, NV_PCRTC_INTR_EN_0, 0);
    REG_WR32(REGISTER_BASE, NV_PTIMER_INTR_EN_0, 0);
    return TRUE;
}

// Notes down which chip it is, how much memory there is, and a fixed number for how fast the crystal swings, from which HalMcControlInit works out the clocks.
// Nothing else in this program reads the chip's number or the memory.
BOOL CMiniport::ReadChipInfo()
{
    void *RegisterBase = m_RegisterBase;

    m_ChipId = (REG_RD32(RegisterBase, NV_PBUS_PCI_NV_0) >> 16) & 0xfffc;
    m_ChipRevision = REG_RD32(RegisterBase, NV_PBUS_PCI_NV_2) & 0xff;
    m_MemorySize = REG_RD32(RegisterBase, NV_PFB_CSTATUS);
    m_CrystalFreq = 16666666;
    return TRUE;
}

// Puts each part of the chip into a known state. PMC first (HalMcControlInit switches the parts on), then PTIMER, PFB, the output to the television, PVIDEO,
// PGRAPH and PFIFO.
BOOL CMiniport::InitEngines()
{
    void *RegisterBase = m_RegisterBase;

    REG_WR32(RegisterBase, NV_PBUS_PCI_NV_12, 0);
    REG_WR32(RegisterBase, NV_PBUS_PCI_NV_3, 0xf800);
    HalMcControlInit();
    m_PmcIntrEn0 = 1;
    REG_WR32(RegisterBase, NV_PTIMER_NUMERATOR, 56966);         // a step of the timer becomes 32 nanoseconds
    REG_WR32(RegisterBase, NV_PTIMER_DENOMINATOR, 7629);
    REG_WR32(RegisterBase, NV_PTIMER_ALARM_0, 0xffffffff);
    HalFbControlInit();
    HalDacControlInit();
    InitGammaRamp(0);
    HalVideoControlInit();
    m_GrChID = NUM_FIFOS_NV20;
    HalGrControlInit();
    HalFifoControlInit();
    return TRUE;
}

// Starts the parts of the chip and lets PCRTC, PGRAPH and PFIFO interrupt; PTIMER may only when an alarm is set (SetTimerAlarm). InitHardware has connected the
// interrupt before.
BOOL CMiniport::LoadEngines()
{
    void *RegisterBase = m_RegisterBase;
    ULONG Reg = REG_RD32(RegisterBase, NV_PBUS_PCI_NV_19);

    REG_WR32(RegisterBase, NV_PBUS_PCI_NV_19, Reg & ~0x300);
    REG_WR32(RegisterBase, NV_PBUS_PCI_NV_19, Reg);
    REG_WR32(RegisterBase, NV_PMC_ENABLE, 0xffffffff);
    REG_WR32(RegisterBase, NV_PMC_INTR_EN_0, m_PmcIntrEn0);
    HalDacLoad();
    REG_WR32(RegisterBase, NV_PTIMER_TIME_0, 0);
    REG_WR32(RegisterBase, NV_PTIMER_TIME_1, 0);
    REG_WR32(RegisterBase, NV_PGRAPH_FIFO, 0);
    HalGrControlLoad();
    REG_WR32(RegisterBase, NV_PGRAPH_INTR, 0xffffffff);         // takes back what is left over from before
    REG_WR32(RegisterBase, NV_PGRAPH_INTR_EN, 0xffffffff);
    HalFifoControlLoad();
    REG_WR32(RegisterBase, NV_PFIFO_INTR_0, 0xffffffff);
    REG_WR32(RegisterBase, NV_PFIFO_INTR_EN_0, m_FifoIntrEn0);
    m_NextAlarm = 0xffffffff;
    m_CallbackAlarm = 0xffffffff;
    m_VBlankTime = 0;
    return TRUE;
}

// How the chip sees an address of the processor: *ppAddress gets the chip's address, *pAddressSpace an ADDR_. IsAlias: the same memory by way of the AGP bus;
// nobody here asks for that.
void CMiniport::GetAddressInfo(void *pLinearAddress, void **ppAddress, ULONG *pAddressSpace, BOOL IsAlias)
{
    if (IsAlias) {
        *ppAddress = (void *)(((ULONG)pLinearAddress & 0x0fffffff) | 0x40000000);
        *pAddressSpace = ADDR_AGPMEM;
    } else if (((ULONG)pLinearAddress & 0xf0000000) != 0x80000000) {
        *ppAddress = pLinearAddress;
        *pAddressSpace = ADDR_FBMEM;
    } else {
        *ppAddress = (void *)((ULONG)pLinearAddress & 0x0fffffff);
        *pAddressSpace = ADDR_SYSMEM;
    }
}

// Describes a stretch of memory to the chip (a "DMA object", four words in the chip's own memory), so that commands can name it by a number.
// Dma: the number; ClassNum: whether the chip may read it, write it or both (NV01_CONTEXT_DMA_); Limit: its last byte, counted from Base. BindToChannel must
// follow before a command uses the number.
BOOL CMiniport::CreateCtxDmaObject(ULONG Dma, ULONG ClassNum, void *Base, ULONG Limit, OBJECTINFO *Object)
{
    BYTE *RegisterBase = (BYTE *)m_RegisterBase;
    ULONG RegValue = 0;
    void *Address = NULL;
    ULONG AddressSpace = 0;
    ULONG PteInfo;
    ULONG Instance;

    GetAddressInfo(Base, &Address, &AddressSpace, FALSE);
    PteInfo = (ULONG)Address | 3;
    Instance = ReserveInstMem(1);

    switch (ClassNum) {
    case NV01_CONTEXT_DMA_FROM_MEMORY:
        RegValue |= NV01_CONTEXT_DMA_FROM_MEMORY;
        break;
    case NV01_CONTEXT_DMA_TO_MEMORY:
        RegValue |= NV01_CONTEXT_DMA_TO_MEMORY;
        break;
    case NV01_CONTEXT_DMA_IN_MEMORY:
        RegValue |= NV01_CONTEXT_DMA_IN_MEMORY;
        break;
    default:
        NODEFAULT;
    }

    RegValue |= ((ULONG)Address & 0xfff) << 20;
    RegValue |= NV_DMA_PAGE_ENTRY_LINEAR;
    RegValue |= NV_DMA_PAGE_TABLE_PRESENT;
    if (AddressSpace == ADDR_FBMEM)
        RegValue |= NV_DMA_TARGET_NODE_NVM;
    else if (AddressSpace == ADDR_AGPMEM)
        RegValue |= NV_DMA_TARGET_NODE_AGP;
    else if (AddressSpace == ADDR_SYSMEM)
        RegValue |= NV_DMA_TARGET_NODE_PCI;

    INST_WR32(RegisterBase, Instance, 8, PteInfo);
    INST_WR32(RegisterBase, Instance, 12, PteInfo);
    RegValue |= NV_DMA_FLAGS_MAPPING_COHERENCY_CACHED;
    INST_WR32(RegisterBase, Instance, 0, RegValue);
    INST_WR32(RegisterBase, Instance, 4, Limit);

    memset(Object, 0, sizeof(*Object));
    Object->Handle = Dma;
    Object->ClassNum = ClassNum;
    Object->Instance = Instance;
    Object->Engine = 0;
    return TRUE;
}

// Makes an object that draws or copies, or keeps a setting for one that does, and gives it a number. Unlike CreateCtxDmaObject it calls BindToChannel itself,
// so the channel must be open.
BOOL CMiniport::CreateGrObject(ULONG Handle, ULONG ClassNum, OBJECTINFO *Object)
{
    ULONG InstSize;
    ULONG Instance;
    BOOL Is3D = FALSE;

    switch (ClassNum) {
    case NV20_KELVIN_PRIMITIVE:
        InstSize = NV20_GR_CONTEXT_SIZE;
        Is3D = TRUE;
        break;
    case NV04_CONTEXT_PATTERN:
    case NV04_CONTEXT_COLOR_KEY:
    case NV03_CONTEXT_ROP:
    case NV01_CONTEXT_BETA:
    case NV04_CONTEXT_BETA:
    case NV01_CONTEXT_CLIP_RECTANGLE:
    case NV10_CONTEXT_SURFACES_2D:
    case NV15_IMAGE_BLIT:
    case NV03_MEMORY_TO_MEMORY_FORMAT:
    case NV1_NULL:
        InstSize = 16;
        break;
    default:
        NODEFAULT;
    }

    Instance = ReserveInstMem(InstSize >> 4);
    if (Is3D) {
        m_GrCurrentObjects3d[m_FifoChID] = Instance;
        HalGrInit3d();
    }
    HalGrInitObjectContext(Instance, ClassNum);

    memset(Object, 0, sizeof(*Object));
    Object->Handle = Handle;
    Object->ClassNum = ClassNum;
    Object->Instance = Instance;
    Object->Engine = NV_RAMHT_ENGINE_GRAPHICS;
    BindToChannel(Object);
    return TRUE;
}

// Waits until PFIFO has read and handed on everything that it was sent. It does the work of the interrupts meanwhile, because the chip stops until that is done.
__forceinline void CMiniport::FinishFifo(void *RegisterBase)
{
    while (!(REG_RD32(RegisterBase, NV_PFIFO_CACHE1_STATUS) & NV_PFIFO_CACHE1_STATUS_EMPTY) || !(REG_RD32(RegisterBase, NV_PFIFO_RUNOUT_STATUS) & NV_PFIFO_RUNOUT_STATUS_EMPTY)
           || (REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH) & NV_PFIFO_CACHE1_DMA_PUSH_BUSY)) {
        ServiceFifoInterrupt();
        if (REG_RD32(RegisterBase, NV_PGRAPH_INTR))
            ServiceGrInterrupt();
        if (REG_RD32(RegisterBase, NV_PMC_INTR_0) & NV_PMC_INTR_0_PCRTC_PENDING)
            VBlank();
    }
}

// Waits for PFIFO, then stops it. *pSavedState gets what must be written into NV_PFIFO_CACHE1_DMA_PUSH to start it again.
void CMiniport::StopFifo(ULONG *pSavedState)
{
    void *RegisterBase = m_RegisterBase;

    FinishFifo(RegisterBase);
    *pSavedState = REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH, 0);
    while (REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH) & NV_PFIFO_CACHE1_DMA_PUSH_BUSY)
        ;
}

// The chip's clock, in nanoseconds since LoadEngines. The upper half is read twice, and the second value counts; the program shows no more care for a carry
// between the halves.
ULONGLONG CMiniport::GetTimer()
{
    void *RegisterBase = m_RegisterBase;
    ULARGE_INTEGER Time;

    Time.HighPart = REG_RD32(RegisterBase, NV_PTIMER_TIME_1);
    Time.LowPart = REG_RD32(RegisterBase, NV_PTIMER_TIME_0);
    Time.HighPart = REG_RD32(RegisterBase, NV_PTIMER_TIME_1);
    return Time.QuadPart;
}

void CMiniport::EnableTimerInterrupt(BOOL Enable)
{
    REG_WR32(m_RegisterBase, NV_PTIMER_INTR_EN_0, Enable != 0);
    m_TimerInterruptOn = Enable;
}

// Asks for an interrupt at a time in nanoseconds (ServiceTimerInterrupt). Two such times can wait, and the chip itself knows only the next one: an absolute
// time, for the next vertical blank that the timer makes, and one counted from now, for m_pTimerCallback. m_CallbackAlarm remembers the place in m_AlarmTime of
// the second kind; the first kind takes the other place.
void CMiniport::SetTimerAlarm(ULONGLONG Time, BOOL IsAbsolute)
{
    void *RegisterBase = m_RegisterBase;
    ULONGLONG Alarm;
    ULONG i = 0;

    if (IsAbsolute) {
        if (!m_CallbackAlarm)
            i = 1;
        Alarm = Time;
    } else {
        if (m_CallbackAlarm)
            i = 1;
        m_CallbackAlarm = i;
        Alarm = GetTimer() + Time;
    }
    m_AlarmTime[i] = Alarm;
    if ((m_AlarmTime[0] < m_AlarmTime[1] || !m_AlarmTime[1]) && m_AlarmTime[0])
        m_NextAlarm = 0;
    else
        m_NextAlarm = 1;
    Alarm = m_AlarmTime[m_NextAlarm];
    if (Alarm) {
        REG_WR32(RegisterBase, NV_PTIMER_ALARM_0, (ULONG)Alarm);
        if (!m_TimerInterruptOn)
            EnableTimerInterrupt(TRUE);
    }
}

// Called before the first frame is shown (SwapFirstFlip). On consoles without the bit 0x200 in the kernel's hardware flags it writes two registers of the
// television output, whose meaning was not looked up; and only in the modes with narrow pixels (15, 16 and 18 are the second byte of the modes marked NARROW in
// g_DisplayModes, mpmode.cpp). This game's mode is one of them, but for a television that shows 480 lines in whole frames (P480): there it is 17.
void CMiniport::FirstFlip()
{
    void *RegisterBase = m_RegisterBase;

    if (!(XboxHardwareInfo.Flags & 0x200)) {
        ULONG Mode = (m_DisplayMode >> 16) & 0xff, Value;

        switch (Mode) {
        case 15:
            Value = 0xdaebc;
            break;
        case 16:
            Value = 0xe2194;
            break;
        case 18:
            Value = 0x108e48;
            break;
        default:
            return;
        }
        REG_WR32(RegisterBase, 0x680680, Value);
        REG_WR32(RegisterBase, 0x6806a0, ~REG_RD32(RegisterBase, 0x6806a0) & 1);
    }
}

// Everything that must be done once before the chip can be used. Returns FALSE if the interrupt cannot be connected.
BOOL CMiniport::InitHardware()
{
    KIRQL Irql;
    ULONG Vector, i, j;
    ULONG Agp;

    // The two events are filled in by hand. Both are set at first and stay so until somebody clears them.
    KeInitializeDpc(&m_DpcObject, ServiceDpc, this);
    KEVENT_HEADER(&m_BusyBlockEvent)->Type = NotificationEvent;
    KEVENT_HEADER(&m_BusyBlockEvent)->Size = sizeof(KEVENT) / 4;
    m_BusyBlockEvent.SignalState = TRUE;
    InitializeListHead(&KEVENT_HEADER(&m_BusyBlockEvent)->WaitListHead);
    KEVENT_HEADER(&m_VerticalBlankEvent)->Type = NotificationEvent;
    KEVENT_HEADER(&m_VerticalBlankEvent)->Size = sizeof(KEVENT) / 4;
    m_VerticalBlankEvent.SignalState = TRUE;
    InitializeListHead(&KEVENT_HEADER(&m_VerticalBlankEvent)->WaitListHead);

    if (!MapRegisters())
        return FALSE;
    if (!ReadChipInfo())
        return FALSE;

    Vector = HalGetInterruptVector(3, &Irql);
    KeInitializeInterrupt(&m_InterruptObject, ServiceInterrupt, this, Vector, Irql, 0, TRUE);
    if (!KeConnectInterrupt(&m_InterruptObject))
        return FALSE;

    m_ShutdownRegistration.Priority = 0;
    m_ShutdownRegistration.NotificationRoutine = ShutdownNotification;
    HalRegisterShutdownNotification(&m_ShutdownRegistration, TRUE);

    if (!InitEngines())
        return FALSE;
    for (i = 0; i < 2; i++) {
        for (j = 0; j < 256; j++) {
            m_GammaRamp[i].red[j] = (BYTE)j;
            m_GammaRamp[i].green[j] = (BYTE)j;
            m_GammaRamp[i].blue[j] = (BYTE)j;
        }
    }

    _outp(FIELD_PORT, 1);
    HalReadWritePCISpace(1, 0, 0x4c, &Agp, 4, FALSE);
    Agp |= 0x1f000000;
    HalReadWritePCISpace(1, 0, 0x4c, &Agp, 4, TRUE);

    m_InterruptsOn = TRUE;
    if (!LoadEngines())
        return FALSE;
    return TRUE;
}

#define FIFO_RD32(Base, Addr, ChID, off) (*(volatile DWORD *)((BYTE *)(Base) + (ChID) * 64 + (Addr) + (off)))
#define FIFO_WR32(Base, Addr, ChID, off, val) (FIFO_RD32(Base, Addr, ChID, off) = (val))
#define RDI_TILE(i) NV_PGRAPH_RDI_MEMORY(NV_PGRAPH_RDI_TILE(i))       // where PGRAPH's inner memory has its copies of the tile registers
#define RDI_TLIMIT(i) NV_PGRAPH_RDI_MEMORY(NV_PGRAPH_RDI_TLIMIT(i))
#define RDI_TSIZE(i) NV_PGRAPH_RDI_MEMORY(NV_PGRAPH_RDI_TSIZE(i))
#define RDI_ZCOMP(i) NV_PGRAPH_RDI_MEMORY(NV_PGRAPH_RDI_ZCOMP(i))
#define TILE_LIMIT_COMPARE_MASK 0xffffc000      // ours: a tile's size is a multiple of 16 KB, so only these bits of its last byte must agree

// Makes the chip read a piece of memory in tiles. Address is the chip's own; Flags are D3DTILE_FLAGS_. ZStartTag and ZOffset are for compressed depths; what
// they count was not looked up.
// Three places must know of it: the registers of PFB, the copies in the registers of PGRAPH, and the copies in PGRAPH's inner memory (ZOffset is written into
// the first two only). The first two are read back, and all is written again until they agree. PFIFO is stopped meanwhile, so nothing is drawn.
BOOL CMiniport::SetTile(ULONG Index, ULONG Address, ULONG Size, ULONG Pitch, ULONG Flags, ULONG ZStartTag, ULONG ZOffset)
{
    void *RegisterBase = m_RegisterBase;
    ULONG SavedState;
    ULONG ZComp;

    StopFifo(&SavedState);
    do {
        HalGrIdle();
        REG_WR32(RegisterBase, NV_PFB_TLIMIT(Index), Address + Size - 1);
        REG_WR32(RegisterBase, NV_PFB_TSIZE(Index), Pitch);
        REG_WR32(RegisterBase, NV_PGRAPH_TLIMIT(Index), Address + Size - 1);
        REG_WR32(RegisterBase, NV_PGRAPH_TSIZE(Index), Pitch);
        if (Flags & D3DTILE_FLAGS_ZBUFFER) {
            REG_WR32(RegisterBase, NV_PGRAPH_TILE(Index), Address | (NV_PFB_TILE_ZBUFFER | NV_PFB_TILE_VALID));
            REG_WR32(RegisterBase, NV_PFB_TILE(Index), Address | (NV_PFB_TILE_ZBUFFER | NV_PFB_TILE_VALID));
            REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, RDI_TILE(Index));
            REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, Address | (NV_PFB_TILE_ZBUFFER | NV_PFB_TILE_VALID));
        } else {
            REG_WR32(RegisterBase, NV_PGRAPH_TILE(Index), Address | NV_PFB_TILE_VALID);
            REG_WR32(RegisterBase, NV_PFB_TILE(Index), Address | NV_PFB_TILE_VALID);
            REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, RDI_TILE(Index));
            REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, Address | NV_PFB_TILE_VALID);
        }
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, RDI_TLIMIT(Index));
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, Address + Size - 1);
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, RDI_TSIZE(Index));
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, Pitch);
    } while (REG_RD32(RegisterBase, NV_PFB_TILE(Index)) != REG_RD32(RegisterBase, NV_PGRAPH_TILE(Index)) || REG_RD32(RegisterBase, NV_PFB_TSIZE(Index)) != REG_RD32(RegisterBase, NV_PGRAPH_TSIZE(Index))
             || ((REG_RD32(RegisterBase, NV_PFB_TLIMIT(Index)) ^ REG_RD32(RegisterBase, NV_PGRAPH_TLIMIT(Index))) & TILE_LIMIT_COMPARE_MASK));

    if (Flags & D3DTILE_FLAGS_ZCOMPRESS) {
        ZComp = NV_PFB_ZCOMP_VALID | (ZStartTag >> 2);
        if (Flags & D3DTILE_FLAGS_Z32BITS)
            ZComp |= NV_PFB_ZCOMP_32BITS;
        do {
            HalGrIdle();
            REG_WR32(RegisterBase, NV_PFB_ZCOMP(Index), ZComp);
            REG_WR32(RegisterBase, NV_PGRAPH_ZCOMP(Index), ZComp);
            REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, RDI_ZCOMP(Index));
            REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, ZComp);
        } while (REG_RD32(RegisterBase, NV_PFB_ZCOMP(Index)) != REG_RD32(RegisterBase, NV_PGRAPH_ZCOMP(Index)));

        if (ZOffset) {
            ZComp = NV_PFB_ZCOMP_VALID | ZOffset | Index;
            do {
                HalGrIdle();
                REG_WR32(RegisterBase, NV_PFB_ZCOMP_OFFSET, ZComp);
                REG_WR32(RegisterBase, NV_PGRAPH_ZCOMP_OFFSET, ZComp);
            } while (REG_RD32(RegisterBase, NV_PFB_ZCOMP_OFFSET) != REG_RD32(RegisterBase, NV_PGRAPH_ZCOMP_OFFSET));
        }
    }
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH, SavedState);
    return TRUE;
}

// Switches a tile off again, in the same three places. ZOffset: not 0 if the register for it is to be cleared too.
BOOL CMiniport::ClearTile(ULONG Index, ULONG ZOffset)
{
    void *RegisterBase = m_RegisterBase;
    ULONG SavedState;

    StopFifo(&SavedState);
    do {
        HalGrIdle();
        REG_WR32(RegisterBase, NV_PFB_TILE(Index), 0);
        REG_WR32(RegisterBase, NV_PGRAPH_TILE(Index), 0);
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, RDI_TILE(Index));
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, 0);
    } while (REG_RD32(RegisterBase, NV_PFB_TILE(Index)) != REG_RD32(RegisterBase, NV_PGRAPH_TILE(Index)));

    REG_WR32(RegisterBase, NV_PFB_ZCOMP(Index), 0);
    REG_WR32(RegisterBase, NV_PGRAPH_ZCOMP(Index), 0);
    REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, RDI_ZCOMP(Index));
    REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, 0);
    if (ZOffset) {
        REG_WR32(RegisterBase, NV_PFB_ZCOMP_OFFSET, 0);
        REG_WR32(RegisterBase, NV_PGRAPH_ZCOMP_OFFSET, 0);
    }
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH, SavedState);
    return TRUE;
}

// Stops the chip and puts back what InitHardware found in four registers, for the next program. The screen goes dark, unless a frame is kept for the next
// program to show (AvGetSavedDataAddress).
void CMiniport::ShutdownEngines()
{
    void *RegisterBase = m_RegisterBase;
    ULONG SavedCaches, SavedPush0, SavedPull0;
    ULONG ChID;
    int i;

    if (m_TimerInterruptOn)
        EnableTimerInterrupt(FALSE);
    if (!AvGetSavedDataAddress())
        AvSendTVEncoderOption(RegisterBase, AV_OPTION_BLANK_SCREEN, TRUE, NULL);
    for (i = 0; i < 8; i++)
        ClearTile(i, TRUE);
    REG_WR32(RegisterBase, NV_PFIFO_TIMESLICE, 0);
    FinishFifo(RegisterBase);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH, 0);
    while (REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH) & NV_PFIFO_CACHE1_DMA_PUSH_BUSY)
        ;

    REG_WR32(RegisterBase, NV_PFIFO_CACHES, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE0_PUSH0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE0_PULL0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 0);
    HalFifoContextSwitch(1);                // channel 1 is never opened: this puts the state of channel 0 into memory
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUT, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_GET, 0);

    SavedCaches = REG_RD32(RegisterBase, NV_PFIFO_CACHES);
    SavedPush0 = REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PUSH0);
    SavedPull0 = REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PULL0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHES, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, 0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 0);
    // For each channel: read up to where it is written, so that nothing is left to do (the layout: HalFifoContextSwitch in mphal.cpp).
    for (ChID = 0; ChID < NUM_FIFOS_NV20; ChID++) {
        if (m_FifoOpenChannels) {
            REG_WR32(RegisterBase, m_FifoContextAddr + ChID * 64 + 4, REG_RD32(RegisterBase, m_FifoContextAddr + ChID * 64));
            REG_WR32(RegisterBase, m_FifoContextAddr + ChID * 64 + 16, 0);
        }
    }
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, SavedPull0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PUSH0, SavedPush0);
    REG_WR32(RegisterBase, NV_PFIFO_CACHES, SavedCaches);

    REG_WR32(RegisterBase, NV_PFIFO_DMA, 0);
    REG_WR32(RegisterBase, NV_PFIFO_INTR_EN_0, 0);
    HalGrLoadChannelContext(NUM_FIFOS_NV20);
    REG_WR32(RegisterBase, NV_PFB_CFG0, m_SavedPfbCfg[0]);
    REG_WR32(RegisterBase, NV_PFB_CFG1, m_SavedPfbCfg[1]);
    REG_WR32(RegisterBase, NV_PMC_ENABLE, m_SavedPmcEnable);
    REG_WR32(RegisterBase, NV_PMC_INTR_EN_0, m_SavedPmcIntrEn0);
    HalRegisterShutdownNotification(&m_ShutdownRegistration, FALSE);
    KeDisconnectInterrupt(&m_InterruptObject);
}

}
