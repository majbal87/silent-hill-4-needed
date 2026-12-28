// Direct3D, interrupt.cpp (name ours): what is done when the chip interrupts the processor. 0x18af50 to 0x18b9d6.
// The kernel calls ServiceInterrupt, which switches the chip's interrupts off and leaves the work to ServiceDpc, a call that the kernel makes a little later.
// ServiceDpc asks which parts of the chip want something and does it:
// - PCRTC, the vertical blank (VBlank): buffers whose time has come are shown (ShowDueFlips), and whoever waits for the vertical blank is woken;
// - PGRAPH (ServiceGrInterrupt): mostly a software method, that is a command with which Direct3D itself has asked for work at this place in the push buffer
//   (NVX_ in pusher.h); else an error;
// - PFIFO (ServiceFifoInterrupt): errors, and the queue that must go on; PTIMER (ServiceTimerInterrupt): alarms.
// A swap goes this way: SwapFlip pushes NVX_FLIP_IMMEDIATE; when the chip gets there, ServiceSoftwareMethod works out in which vertical blank the buffer is due
// and puts it into m_Flips. If it is due now, ServiceSoftwareMethod shows it at once, else VBlank does when the time has come.
// The program has ReportError written in place where its arguments are known numbers, and called where they are not: the compiler chose. With /Ob1 it could not
// (flags.txt).
// All names are ours but for those of the registers (miniport.h says where they come from) and of the kernel.
#include "miniport.h"
#include "pusher.h"
#include "debug.h"

#define NV_PTIMER_INTR_0 0x00009100
#define NV_PGRAPH_NSOURCE 0x00400108        // what is wrong with the command that PGRAPH stopped at
#define NV_PGRAPH_TRAPPED_ADDR 0x00400704   // that command, and the channel it is for
#define NV_PGRAPH_TRAPPED_ADDR_MTHD_MASK 0x1ffc
#define NV_PGRAPH_TRAPPED_DATA 0x00400708   // and its value
#define NV_PGRAPH_INCREMENT 0x0040071c
#define NV_PGRAPH_INCREMENT_READ_3D 2       // counts the shown buffer on, for NV097_FLIP_STALL
#define NV_PFIFO_CACHE1_PULL0_BUSY 0x1000   // ours: a command is still on its way from PFIFO to PGRAPH

#define NV_PFIFO_ENGINE 0x00002080          // ours. What it says is not known; while its lowest bit is set, ServiceDpc goes on
#define NV_PFIFO_CACHES_SUSPENDED 0x10      // ours
#define NV_PGRAPH_COLOR_CLEAR 0x0040186c    // the last values for clearing; Direct3D also hands numbers to software methods with them
#define NV_PGRAPH_ZSTENCIL_CLEAR 0x00401a88
#define NV_PRAMDAC_TV_SETUP 0x0068084c      // ours
#define NV_PGRAPH_CTX_SWITCH1_ABSOLUTE 0xfd40014c   // the class of the object at work, in the lowest byte; as an address, not from m_RegisterBase

// ReportError: Type. The names are ours
#define ERROR_GRAPHICS 0
#define ERROR_FIFO 1
#define ERROR_SOFTWARE_METHOD 3

inline BYTE REG_RD08(void *Ptr, ULONG Addr) { return *(volatile BYTE *)((BYTE *)Ptr + Addr); }
inline void REG_WR08(void *Ptr, ULONG Addr, BYTE Val) { *(volatile BYTE *)((BYTE *)Ptr + Addr) = Val; }
extern "C" {
int __cdecl _inp(unsigned short Port);
__declspec(dllimport) BOOL WINAPI KeInsertQueueDpc(KDPC *Dpc, void *SystemArgument1, void *SystemArgument2);
__declspec(dllimport) LONG WINAPI KeSetEvent(KEVENT *Event, LONG Increment, BOOL Wait);
}
#pragma intrinsic(_inp)

namespace D3D {
void WINAPI FlushWriteBuffer();               // 0x185ec0
extern DWORD g_AvInfo;

static ULONG g_ShownOffset;                 // 0x1929b0: the address of the buffer that is shown now

// A frame of an ordinary television has two fields, the odd and the even lines. A bit of FIELD_PORT (miniport.h) says which one is being drawn.

// Reads it into m_OddField. In the modes with 50 fields a second the bit means the opposite.
__forceinline void CMiniport::ReadField()
{
    m_OddField = ~(_inp(FIELD_PORT) >> FIELD_PORT_BIT) & 1;
    if ((m_DisplayMode & DISPLAY_FIELD_MASK) == DISPLAY_FIELD_REVERSED)
        m_OddField = !m_OddField;
}

// The interrupt itself. Returns FALSE if it is not ours. Everything can wait for ServiceDpc but one thing: in some modes the start address differs from field to
// field (HalDacSetStart in mpscan.cpp: a buffer that holds one field alone, and 1080 lines in fields), and it must be there in time.
// So in these modes it is set here, for the buffer that ServiceDpc is about to show or, if none is due, for the one that is shown already. The interrupts stay
// off until ServiceDpc switches them on again.
BYTE WINAPI ServiceInterrupt(KINTERRUPT *Interrupt, void *pContext)
{
    CMiniport *pMiniport = (CMiniport *)pContext;
    void *RegisterBase = pMiniport->m_RegisterBase;

    if (!pMiniport->m_InterruptsOn || !REG_RD32(RegisterBase, NV_PMC_INTR_EN_0))
        return FALSE;

    ULONG Field = pMiniport->m_DisplayMode & DISPLAY_FIELD_MASK;
    BOOL IsFrameOfTwoFields = Field == DISPLAY_FIELD_FRAME && (pMiniport->m_CurrentAvInfo & AV_FLAGS_INTERLACED);

    if (!pMiniport->m_DpcPending && ((pMiniport->m_CurrentAvInfo & AV_FLAGS_FIELD) || IsFrameOfTwoFields) && (REG_RD32(RegisterBase, NV_PMC_INTR_0) & NV_PMC_INTR_0_PCRTC_PENDING)) {
        pMiniport->m_OddField = ~(_inp(FIELD_PORT) >> FIELD_PORT_BIT) & 1;
        if (Field == DISPLAY_FIELD_REVERSED)
            pMiniport->m_OddField = !pMiniport->m_OddField;

        ULONG i = pMiniport->m_VBlankFlipCount & 1;

        pMiniport->m_DpcPending = TRUE;
        if (pMiniport->m_Flips[i].Pending && pMiniport->m_Flips[i].VBlank == pMiniport->m_VBlankCount + 1)
            g_ShownOffset = pMiniport->m_Flips[i].Offset;
        pMiniport->HalDacSetStart(g_ShownOffset);
    }
    REG_WR32(RegisterBase, NV_PMC_INTR_EN_0, 0);
    KeInsertQueueDpc(&pMiniport->m_DpcObject, NULL, NULL);
    return TRUE;
}

// Shows the buffers whose time has come, with the gamma ramp that belongs to each, and lets the chip draw into the ones that are free now. Returns how many
// there were.
ULONG CMiniport::ShowDueFlips()
{
    void *RegisterBase = m_RegisterBase;
    ULONG Count = 0;

    ULONG i;

    while (m_Flips[i = m_VBlankFlipCount & 1].Pending) {
        if (m_VBlankCount != m_Flips[i].VBlank)
            break;
        m_Flips[i].Pending = FALSE;
        g_ShownOffset = m_Flips[i].Offset;
        HalDacSetStart(g_ShownOffset);
        i = m_VBlankFlipCount & 1;
        if (m_GammaRampChanged[i] == TRUE) {
            HalDacLoadGammaRamp(&m_GammaRamp[i]);
            m_GammaRampChanged[i] = FALSE;
        }
        REG_WR32(RegisterBase, NV_PGRAPH_INCREMENT, REG_RD32(RegisterBase, NV_PGRAPH_INCREMENT) | NV_PGRAPH_INCREMENT_READ_3D);
        m_VBlankFlipCount++;
        Count++;
    }
    return Count;
}

// The vertical blank: one frame or field of the television has ended. Counts it, shows what is due, wakes D3DDevice_BlockUntilVerticalBlank and tells the
// game's function. Always returns 0: there is nothing more to do.
// The number in the VGA register is kept and put back, presumably because the interrupt may have come between somebody's choice of a register and his access to it.
ULONG CMiniport::VBlank()
{
    void *RegisterBase = m_RegisterBase;
    ULONG Flags;
    ULONG Clock = ReadClock();

    if (m_LastVBlankClock)
        m_VBlankClocks = Clock - m_LastVBlankClock;
    m_LastVBlankClock = Clock;
    m_VBlankCount++;

    BYTE Index = REG_RD08(RegisterBase, NV_PRMCIO_CRX);

    Flags = 0;
    if (ShowDueFlips())
        Flags = D3DVBLANK_SWAPDONE;
    else if (m_VBlankCount == m_NextSwapVBlank) {
        m_NextSwapVBlank++;
        Flags = D3DVBLANK_SWAPMISSED;
    }
    if (!(m_CurrentAvInfo & AV_FLAGS_FIELD))
        ReadField();
    do {
        REG_WR32(RegisterBase, NV_PCRTC_INTR_0, 1);
    } while (REG_RD32(RegisterBase, NV_PMC_INTR_0) & NV_PMC_INTR_0_PCRTC_PENDING);
    KeSetEvent(&m_VerticalBlankEvent, 1, FALSE);
    if (m_pVBlankCallback) {
        D3DVBLANKDATA Data;

        Data.VBlank = m_VBlankCount;
        Data.Swap = m_VBlankFlipCount;
        Data.Flags = Flags;
        m_pVBlankCallback(&Data);
    }
    REG_WR08(RegisterBase, NV_PRMCIO_CRX, Index);
    return 0;
}

// The chip's timer has reached one of the two alarms (SetTimerAlarm in mpcore.cpp). One calls a function once; the other makes a vertical blank, if the timer
// does that instead of the television, and sets itself again.
// If the second alarm has come meanwhile, it is seen to at once. Returns 0.
ULONG CMiniport::ServiceTimerInterrupt()
{
    REG_WR32(m_RegisterBase, NV_PTIMER_INTR_0, 1);

    if (m_NextAlarm == -1 || !m_AlarmTime[m_NextAlarm]) {
        EnableTimerInterrupt(FALSE);
        return 0;
    }
    for (int n = 0; n < 2; n++) {
        int i = m_NextAlarm;

        m_NextAlarm = (i + 1) % 2;
        m_AlarmTime[i] = 0;
        if (i == m_CallbackAlarm) {
            void (__cdecl *pCallback)(DWORD) = m_pTimerCallback;

            m_CallbackAlarm = -1;
            if (pCallback) {
                m_pTimerCallback = NULL;
                pCallback(m_TimerContext);
            }
        } else if ((ULONGLONG)m_VBlankTime > 0) {
            m_NextVBlankTime += m_VBlankTime;
            SetTimerAlarm(m_NextVBlankTime, TRUE);
            VBlank();
        }
        if (!m_AlarmTime[m_NextAlarm] || GetTimer() < m_AlarmTime[m_NextAlarm])
            break;
    }
    return 0;
}

// The kernel calls this before the console is switched off or started again. Which cables have the numbers 3 and 5, for which the register is set to 0: 5 is
// that of a VGA monitor, 3 the program does not say (mpmode.cpp).
void WINAPI ShutdownNotification(HAL_SHUTDOWN_REGISTRATION *pRegistration)
{
    CMiniport *pMiniport = (CMiniport *)((BYTE *)pRegistration - (ULONG)&((CMiniport *)0)->m_ShutdownRegistration);
    void *RegisterBase = pMiniport->m_RegisterBase;

    if (g_AvInfo) {
        if ((g_AvInfo & AV_PACK_MASK) != 3 && (g_AvInfo & AV_PACK_MASK) != 5)
            REG_WR32(RegisterBase, NV_PRAMDAC_TV_SETUP, 0x800080);
        else
            REG_WR32(RegisterBase, NV_PRAMDAC_TV_SETUP, 0);
    }
    REG_WR32(RegisterBase, NV_PMC_INTR_EN_0, 0);
    pMiniport->ShutdownEngines();
}

// Prints what went wrong for a debugger, then stops the program with a breakpoint.
static void WINAPI ReportError(ULONG Type, ULONG Source, ULONG Method, ULONG Data)
{
    DebugPrint("GPU generated an error!\nTry reproing with D3D8I.LIB or D3D8D.LIB for more debugging help.\n");
    ULONG Class = *(volatile DWORD *)NV_PGRAPH_CTX_SWITCH1_ABSOLUTE;
    DebugPrint("\n");
    DebugPrint("   Type: %i\n Source: %08x\n  Class: %x\n Method: %08x\n   Data: %08x\n", Type, Source, Class & 0xff, Method, Data);
    __asm int 3             // assembly in the original too, our inference: with the compiler's own __debugbreak() the callers have other bytes
}

// Does what a software method asks for (NVX_ in pusher.h). PGRAPH takes no commands meanwhile.
void CMiniport::ServiceSoftwareMethod(ULONG Data)
{
    void *RegisterBase = m_RegisterBase;
    ULONG Value = Data >> NVX_SHIFT;

    switch (Data & NVX_MASK) {
    case NVX_FLIP_IMMEDIATE: {              // show the buffer at Offset, Wait vertical blanks after the last swap was shown
        ULONG Wait = Value & FLIP_INTERVAL_MASK;
        ULONG Immediate = Value & FLIP_NO_WAIT;
        ULONG Offset = Value & ~FLIP_BITS;
        ULONG Now = m_VBlankCount;
        ULONG Missed = 0;
        LONG TimeUntil = 0;
        ULONG Due = m_LastSwapVBlank + Wait;
        LONG Distance = Due - Now;

        // Too late for that: in the next vertical blank, or at once if the game does not want to wait.
        if (Distance <= 0) {
            if (Wait)
                Missed = 1 - Distance;
            Due = Now;
            if (!Immediate)
                Due = Now + 1;
            Distance = Due - Now;
        }
        m_NextSwapVBlank = Due + Wait;
        m_LastSwapVBlank = Due;
        // For the game's function: how many clock cycles of the processor until then.
        if (m_VBlankClocks) {
            TimeUntil = m_VBlankClocks * Distance + m_LastVBlankClock - ReadClock();
            if (TimeUntil < 0)
                TimeUntil = 0;
        }

        ULONG i = m_FlipCount & 1;

        m_Flips[i].Pending = TRUE;
        m_Flips[i].VBlank = Due;
        m_Flips[i].Offset = Offset;
        m_FlipCount++;
        ShowDueFlips();
        if (m_pSwapCallback) {
            D3DSWAPDATA Swap;

            Swap.Swap = m_FlipCount;
            Swap.SwapVBlank = Due;
            Swap.MissedVBlanks = Missed;
            Swap.TimeUntilSwapVBlank = TimeUntil;
            Swap.TimeBetweenSwapVBlanks = Wait * m_VBlankClocks;
            m_pSwapCallback(&Swap);
        }
        break;
    }
    case NVX_PUSHRUN_RETURNED:
        g_Device.m_PushRunsPending--;
        FinishPushRuns(&g_Device.m_PushRuns[Value]);
        FlushWriteBuffer();
        break;
    case NVX_PUSHRUN_AT_RETURNED:
        g_Device.m_PushRunsPending--;
        /* fall through */
    case NVX_PUSHRUN_AT_FINISH:
        FinishPushRuns((PUSHRUN *)(Value | 0x80000000));       // the processor's address
        FlushWriteBuffer();
        break;
    case NVX_WAKE_PROCESSOR:                // BlockOnTime sleeps until the chip gets this far
        KeSetEvent(&m_BusyBlockEvent, 1, FALSE);
        break;
    case NVX_CALL_FUNCTION:
    case NVX_CALL_FUNCTION_7: {
        void (__cdecl *pCallback)(DWORD) = (void (__cdecl *)(DWORD))REG_RD32(RegisterBase, NV_PGRAPH_ZSTENCIL_CLEAR);
        DWORD Context = REG_RD32(RegisterBase, NV_PGRAPH_COLOR_CLEAR);

        pCallback(Context);
        break;
    }
    case NVX_DXT1_NOISE_ENABLE:             // two words of PGRAPH's inner memory; what else lies there was not looked up
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, 0xe00050);
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, Value);
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_INDEX, 0xdf0008);
        REG_WR32(RegisterBase, NV_PGRAPH_RDI_DATA, Value);
        break;
    case NVX_SET_REGISTER: {
        ULONG Register = REG_RD32(RegisterBase, NV_PGRAPH_ZSTENCIL_CLEAR);
        DWORD Contents = REG_RD32(RegisterBase, NV_PGRAPH_COLOR_CLEAR);

        REG_WR32(RegisterBase, Register, Contents);
        break;
    }
    case NVX_NOTHING:
        break;
    default:
        ReportError(ERROR_SOFTWARE_METHOD, 0, 0, Data);
        break;
    }
}

__forceinline void WaitUntilDrawn(void *RegisterBase)
{
    while (REG_RD32(RegisterBase, NV_PGRAPH_STATUS))
        ;
}

// PGRAPH wants something: the state of another channel, a software method, or there is an error. Returns what it wants by now, 0 if nothing.
ULONG CMiniport::ServiceGrInterrupt()
{
    void *RegisterBase = m_RegisterBase;

    REG_WR32(RegisterBase, NV_PGRAPH_FIFO, 0);

    ULONG Pending = REG_RD32(RegisterBase, NV_PGRAPH_INTR);
    ULONG Method = REG_RD32(RegisterBase, NV_PGRAPH_TRAPPED_ADDR);
    ULONG Source = REG_RD32(RegisterBase, NV_PGRAPH_NSOURCE);
    Method &= NV_PGRAPH_TRAPPED_ADDR_MTHD_MASK;     // in a statement of its own, or the registers differ

    if (Pending & NV_PGRAPH_INTR_CONTEXT_SWITCH) {
        REG_WR32(RegisterBase, NV_PGRAPH_INTR, NV_PGRAPH_INTR_CONTEXT_SWITCH);
        ULONG ChID = (Method >> 20) & 0x1f;         // BUG (original): always 0, for the line above has cut the channel's number off. Channel 0 is the only one, so nothing goes wrong
        WaitUntilDrawn(m_RegisterBase);
        HalGrLoadChannelContext(ChID);
        Pending = REG_RD32(RegisterBase, NV_PGRAPH_INTR);
        if (!Pending)
            goto Done;
    }
    REG_WR32(RegisterBase, NV_PGRAPH_INTR, Pending);
    if (Source && (Pending & (NV_PGRAPH_INTR_ERROR | NV_PGRAPH_INTR_NOTIFY))) {
        ULONG Data = REG_RD32(RegisterBase, NV_PGRAPH_TRAPPED_DATA);

        if (!(Source & 0x40)) {
            if (Method == NV097_NO_OPERATION)
                ServiceSoftwareMethod(Data);
            else
                ReportError(ERROR_GRAPHICS, Source, Method, Data);
        }
    }
Done:
    REG_WR32(RegisterBase, NV_PGRAPH_FIFO, 1);
    return REG_RD32(RegisterBase, NV_PGRAPH_INTR);
}

// PFIFO wants something. Returns what it wants by now, together with the lowest bit of NV_PFIFO_ENGINE; 0 if nothing.
ULONG CMiniport::ServiceFifoInterrupt()
{
    void *RegisterBase = m_RegisterBase;
    ULONG Pending = REG_RD32(RegisterBase, NV_PFIFO_INTR_0);

    if (Pending & NV_PFIFO_INTR_0_SEMAPHORE)
        REG_WR32(RegisterBase, NV_PFIFO_INTR_0, NV_PFIFO_INTR_0_SEMAPHORE);
    if (Pending & NV_PFIFO_INTR_0_ACQUIRE_TIMEOUT)
        REG_WR32(RegisterBase, NV_PFIFO_INTR_0, NV_PFIFO_INTR_0_ACQUIRE_TIMEOUT);
    Pending = REG_RD32(RegisterBase, NV_PFIFO_INTR_0);

    // An error in the queue: stop PFIFO, wait until the command on its way has arrived, start it again.
    if (Pending & NV_PFIFO_INTR_0_CACHE_ERROR) {
        ULONG Pull = REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PULL0);
        ULONG Tries;

        REG_WR32(RegisterBase, NV_PFIFO_CACHES, 0);
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 0);
        REG_WR32(RegisterBase, NV_PFIFO_INTR_0, NV_PFIFO_INTR_0_CACHE_ERROR);
        Tries = 0xffff;
        do {
            if (!(Pull & NV_PFIFO_CACHE1_PULL0_BUSY))
                break;
            Tries--;
            Pull = REG_RD32(RegisterBase, NV_PFIFO_CACHE1_PULL0);
        } while (Tries);
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_HASH, 0);
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 1);
        REG_WR32(RegisterBase, NV_PFIFO_CACHES, 1);
    }

    // A word in the push buffer that is no command: leave it out.
    if (Pending & NV_PFIFO_INTR_0_DMA_PUSHER) {
        ReportError(ERROR_FIFO, 0, 0, 0);
        REG_WR32(RegisterBase, NV_PFIFO_INTR_0, NV_PFIFO_INTR_0_DMA_PUSHER);
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_STATE, 0);
        if (REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUT) != REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_GET))
            REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_GET, REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_GET) + 4);
    }

    // PFIFO has stopped reading: when its queue is empty, let it go on. PGRAPH and the vertical blank are served meanwhile, or the queue might never get empty.
    if (REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH) & NV_PFIFO_CACHE1_DMA_PUSH_SUSPENDED) {
        while (!(REG_RD32(RegisterBase, NV_PFIFO_CACHE1_STATUS) & NV_PFIFO_CACHE1_STATUS_EMPTY)) {
            if (REG_RD32(RegisterBase, NV_PFIFO_INTR_0))
                break;
            if (REG_RD32(RegisterBase, NV_PGRAPH_INTR))
                ServiceGrInterrupt();
            if (REG_RD32(RegisterBase, NV_PMC_INTR_0) & NV_PMC_INTR_0_PCRTC_PENDING)
                VBlank();
        }
        if (REG_RD32(RegisterBase, NV_PFIFO_CACHE1_STATUS) & NV_PFIFO_CACHE1_STATUS_EMPTY) {
            while (REG_RD32(RegisterBase, NV_PFIFO_CACHES) & NV_PFIFO_CACHES_SUSPENDED)
                ;
            REG_WR32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH, REG_RD32(RegisterBase, NV_PFIFO_CACHE1_DMA_PUSH) & ~NV_PFIFO_CACHE1_DMA_PUSH_SUSPENDED);
        }
    }
    if (!REG_RD32(RegisterBase, NV_PFIFO_INTR_0)) {
        REG_WR32(RegisterBase, NV_PFIFO_CACHE1_PULL0, 1);
        REG_WR32(RegisterBase, NV_PFIFO_CACHES, 1);
    }
    return REG_RD32(RegisterBase, NV_PFIFO_INTR_0) | (REG_RD32(RegisterBase, NV_PFIFO_ENGINE) & 1);
}

// What the interrupt put off. It goes on as long as one of the parts wants more, then switches the interrupts on again.
void WINAPI ServiceDpc(KDPC *Dpc, void *pContext, void *, void *)
{
    CMiniport *pMiniport = (CMiniport *)pContext;
    void *RegisterBase = pMiniport->m_RegisterBase;
    ULONG More;

    do {
        ULONG Pending = REG_RD32(RegisterBase, NV_PMC_INTR_0);

        More = 0;
        if (Pending & NV_PMC_INTR_0_PGRAPH_PENDING)
            More = pMiniport->ServiceGrInterrupt();
        if (Pending & ~NV_PMC_INTR_0_PGRAPH_PENDING) {
            if (Pending & NV_PMC_INTR_0_PTIMER_PENDING)
                More |= pMiniport->ServiceTimerInterrupt();
            if (Pending & NV_PMC_INTR_0_PCRTC_PENDING) {
                if (!pMiniport->m_VBlankTime)
                    More |= pMiniport->VBlank();
                else {                      // the timer makes the vertical blanks, so that of the television is only taken back
                    do {
                        REG_WR32(RegisterBase, NV_PCRTC_INTR_0, 1);
                        Pending = REG_RD32(RegisterBase, NV_PMC_INTR_0);
                    } while (Pending & NV_PMC_INTR_0_PCRTC_PENDING);
                }
            }
            if (Pending & NV_PMC_INTR_0_PFIFO_PENDING)
                More |= pMiniport->ServiceFifoInterrupt();
            if (Pending & NV_PMC_INTR_0_PVIDEO_PENDING) {       // the overlay: only taken back
                if (REG_RD32(pMiniport->m_RegisterBase, NV_PVIDEO_INTR) & 1)
                    REG_WR32(pMiniport->m_RegisterBase, NV_PVIDEO_INTR, 1);
            }
        }
    } while (More);
    pMiniport->m_DpcPending = FALSE;
    REG_WR32(RegisterBase, NV_PMC_INTR_EN_0, pMiniport->m_PmcIntrEn0);
}
}
