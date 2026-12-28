// Direct3D, pusher.cpp: the push buffer, in which the commands for the chip are written, and the marks (fences) by which the processor knows how far the chip
// has come.
// The push buffer is a ring: the processor writes at m_pPush, the chip reads at its own pace behind it, up to the place that KickOff has told it (Put). When
// the end is near, a jump back to the start is written (D3D_MakeRequestedSpace). For room the processor waits only if the chip has not yet read what stands
// where it wants to write.
// A mark is a command with which the chip writes a number into *m_pGpuTime when everything in front of it is drawn. The numbers go up by two. A resource keeps
// the number of the last mark that matters to it (D3DResource::Lock); whoever wants to touch its memory calls D3D_BlockOnResource, which waits for that mark
// (BlockOnTime).
// To know where the mark with a certain number stands, the device remembers the last 64 (m_Marks) and, further back, one for each piece of g_KickOffSize bytes
// (m_pSegments).
// The numbers are compared by their distance from m_CpuTime, not directly, so it does no harm when they run over 32 bits. Only one test in
// D3D_MakeRequestedSpace compares them as they are.
// Names from an open set of byte patterns (libs/README.md, "Names"): KickOff, SetFence, BlockOnTime, D3D_MakeRequestedSpace, D3DDevice_MakeSpace,
// D3DDevice_BeginStateBig, D3D_BlockOnResource. The others are ours.
#include "device.h"
#include "state.h"
#include "miniport.h"

#define NV097_BACK_END_WRITE_SEMAPHORE_RELEASE 0x1d70       // write the value into memory (*m_pGpuTime); by its name, when everything in front is drawn
#define NV097_SET_COLOR_CLEAR_VALUE 0x1d90
#define SUBCH_MARK 5                        // ours
// ours: a command of the pattern object, which InitializeObjects (dxgcreate.cpp) puts behind this subchannel. The copying of rectangles is told to use no
// pattern, so the value is only kept in a register of the chip, and there it tells how far PGRAPH is
#define MARK_POSITION 0x0310
#define NV_PGRAPH_MARK 0x00400b10           // ours: that register
// The value (SetFence): bits 0 and 1 are the lowest bits of m_WrapCount, bits 2 to 6 those of the mark's number, the rest is the place in the push buffer. The
// names are ours
#define POSITION_WRAP_MASK 3
#define POSITION_TIME_SHIFT 2
#define POSITION_TIME_MASK 31
#define POSITION_ADDRESS(position) (((position) >> 5) & 0x07fffffc)
#define NV_PFB_WBC 0x00100410               // the buffer for writes on their way to memory
#define NV_PFB_WBC_FLUSH 0x00010000

#define PUSH_SLACK 0x204                    // ours: so many bytes stay free behind m_pPushLimit, for whoever uses StartPush without asking for room
#define WRAP_MARGIN 0x4000                  // ours: this near to its end the push buffer gives no whole piece any more
#define FAR_BYTES 0x2400                    // ours: with so many bytes left to read, the thread sleeps instead of asking again and again
#define NEAR_BYTES 0x2000                   // ours: with fewer it is too late for that
#define MARK_COUNT 64                       // ours: the length of m_Marks
#define NO_MARK 0xffffffff                  // ours
#define MEMORY_D3D_COMMANDS 0xbc800000      // ours, for XMemAlloc (state.h): in one piece, written past the cache, aligned to 4 KB
#define CONTAINING_RECORD(address, type, field) ((type *)((BYTE *)(address) - (DWORD)&((type *)0)->field))

namespace D3D {
extern DWORD g_KickOffSize;                 // 0x1929a8, ours: after so many bytes the chip is told. The game sets both (Direct3D_SetPushBufferSize): 32 KB and 512 KB
extern DWORD g_PushBufferSize;              // 0x1929ac, ours
extern BOOL g_NoChip;                       // 0x18fd20, ours: a test without the chip
extern DWORD g_NoChannel[2];                // 0x18fd10, ours: stands in for the channel's registers then

// For loops that ask the chip something: so that they do not ask all the time.
void WINAPI ShortDelay()
{
    volatile DWORD i = 400;

    while (--i)
        ;
}

// Makes two addresses comparable. What lies in front of m_pPush was written after the last jump back to the start, so it is later than all that lies behind; it
// gets the length of the last round added.
__forceinline DWORD Unwrap(CDevice *pDevice, DWORD Address)
{
    if (Address <= (DWORD)pDevice->m_pPush)
        Address += pDevice->m_WrapSize;
    return Address;
}

// How many bytes the chip still has to read up to a mark, if it is reading at ReadAddress; 0 if it has passed the mark.
inline DWORD __fastcall DistanceToMark(CDevice *pDevice, PUSHMARK *pMark, DWORD ReadAddress)
{
    LONG Distance = Unwrap(pDevice, ReadAddress);           // first the one address, then the difference: for the compiler and our guess
    Distance = Unwrap(pDevice, pMark->Push) - Distance;
    if (Distance < 0)
        return 0;
    return Distance;
}

// Writes a matrix as a command with sixteen values. The chip wants it column by column. The caller moves on by 17 words himself.
PPUSH WINAPI PushMatrix(PPUSH pPush, DWORD EncodedMethod, CONST D3DMATRIX *pMatrix)
{
    CONST DWORD *m = (CONST DWORD *)pMatrix;

    pPush[0] = EncodedMethod;
    pPush[1] = m[0];
    pPush[2] = m[4];
    pPush[3] = m[8];
    pPush[4] = m[12];
    pPush[5] = m[1];
    pPush[6] = m[5];
    pPush[7] = m[9];
    pPush[8] = m[13];
    pPush[9] = m[2];
    pPush[10] = m[6];
    pPush[11] = m[10];
    pPush[12] = m[14];
    pPush[13] = m[3];
    pPush[14] = m[7];
    pPush[15] = m[11];
    pPush[16] = m[15];
    return pPush;                           // the register holds it anyway; whether the original returned anything cannot be seen
}

// Gets the memory for the push buffer and for the ring of far marks. The ring has as many places as the push buffer has pieces of g_KickOffSize bytes, or the
// next power of two if that is none; at least two.
HRESULT CDevice::InitializePushBuffer()
{
    m_pPushBase = (PPUSH)XMemAlloc(g_PushBufferSize, MEMORY_D3D_COMMANDS);
    if (!m_pPushBase)
        return E_OUTOFMEMORY;
    m_pPushEnd = m_pPushBase + g_PushBufferSize / 4;
    m_pPush = m_pPushBase;
    m_pPushLimit = m_pPushBase + g_KickOffSize / 4 - PUSH_SLACK / 4;
    m_CpuTime = 5;                          // the numbers are odd, so 0 in D3DResource::Lock can never be a mark. 3 counts as passed
    *m_pGpuTime = 3;

    DWORD Segments = (g_PushBufferSize - 1) / g_KickOffSize;
    DWORD Bits = 0;
    do {
        Segments >>= 1;
        Bits++;
    } while (Segments);
    Segments = 1 << Bits;
    m_SegmentMask = Segments - 1;
    m_pSegments = (PUSHMARK *)XMemAlloc(Segments * sizeof(PUSHMARK), MEMORY_D3D_OBJECT_ZERO);
    return m_pSegments ? S_OK : E_OUTOFMEMORY;
}

void CDevice::FreePushBuffer()
{
    if (m_pPushBase)
        XMemFree((void *)m_pPushBase, MEMORY_D3D_PICTURE_FREE);
    if (m_pSegments)
        XMemFree(m_pSegments, MEMORY_D3D_OBJECT);
}

// Finds a mark by its number; if it is not among the last 64, the next one behind it that is still noted down: a far mark, or the oldest of the 64. NULL if it
// is so old that it has been written over, and then the chip has long passed it.
static PUSHMARK *WINAPI FindMark(DWORD Time)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD Age = pDevice->m_CpuTime - Time;
    DWORD i, Last, Push, Next;
    DWORD Mark, Segment;
    PUSHMARK *pMark;

    if (Age <= 2 * MARK_COUNT) {
        Mark = (Time >> 1) & (MARK_COUNT - 1);
    } else {
        // Is the newest far mark older than the one we want? Then the oldest of the 64 is the next one behind it. Else go through the far marks from the oldest on.
        Segment = pDevice->m_Segment;
        if (pDevice->m_CpuTime - pDevice->m_pSegments[Segment].Time > Age) {
            Mark = (pDevice->m_CpuTime >> 1) & (MARK_COUNT - 1);
        } else {
            do {
                Segment = (Segment + 1) & pDevice->m_SegmentMask;
            } while (pDevice->m_CpuTime - pDevice->m_pSegments[Segment].Time > Age);
            Mark = NO_MARK;
        }
    }

    // It is written over if a later mark lies in front of it, counted round the ring.
    if (Mark != NO_MARK) {
        pMark = &pDevice->m_Marks[Mark];
        Push = Unwrap(pDevice, pMark->Push);
        Last = (pDevice->m_CpuTime >> 1) & (MARK_COUNT - 1);
        for (i = (Mark + 1) & (MARK_COUNT - 1); i != Last; i = (i + 1) & (MARK_COUNT - 1)) {
            Next = Unwrap(pDevice, pDevice->m_Marks[i].Push);
            if (Next < Push)
                return NULL;
        }
    } else {
        PUSHMARK *pSegments = pDevice->m_pSegments;

        pMark = &pSegments[Segment];
        Push = Unwrap(pDevice, pMark->Push);

        DWORD Mask = pDevice->m_SegmentMask;

        Last = (pDevice->m_Segment + 1) & Mask;
        for (i = (Segment + 1) & Mask; i != Last; i = (i + 1) & Mask) {
            Next = Unwrap(pDevice, pSegments[i].Push);
            if (Next < Push)
                return NULL;
        }
    }
    return pMark;
}

// Where in the push buffer the chip reads, as an address of the processor, and in which round (m_ReadWrapCount). Get alone does not tell while the chip reads a
// push buffer of the game's own: then the value that the last mark has left in NV_PGRAPH_MARK is taken, unless the place known before is further on.
DWORD CDevice::GetReadAddress()
{
    DWORD Address = m_pChannel->Get | D3DADDRESS_CACHED;
    DWORD WrapCount;

    if (Address >= (DWORD)m_pPushBase && Address < (DWORD)m_pPushEnd) {
        WrapCount = m_WrapCount - ((DWORD)m_pPush < Address);
    } else {
        WrapCount = m_WrapCount;

        DWORD Position = REG_RD32(m_NvBase, NV_PGRAPH_MARK);
        DWORD Wraps = (WrapCount - Position) & POSITION_WRAP_MASK;      // so many rounds ago
        DWORD Passed = WrapCount - m_ReadWrapCount;
        Address = POSITION_ADDRESS(Position) | D3DADDRESS_CACHED;

        if (Passed < Wraps || (Passed == Wraps && m_ReadAddress > Address))
            return m_ReadAddress;
        WrapCount -= Wraps;
    }
    m_ReadWrapCount = WrapCount;
    m_ReadAddress = Address;
    return Address;
}

// The same without remembering anything. If Get does not tell, it takes the mark after the last one that the chip has written back, so the true place may be a
// little before that.
// Exact: first waits until NV_PGRAPH_MARK agrees with the number in memory, that is until no mark is half done.
DWORD WINAPI GetReadPointer(CDevice *pDevice, BOOL Exact)
{
    if (Exact) {
        DWORD Position, GpuTime;

        do {
            Position = REG_RD32(pDevice->m_NvBase, NV_PGRAPH_MARK);
            GpuTime = *pDevice->m_pGpuTime;
        } while (((GpuTime << POSITION_TIME_SHIFT) ^ Position) & (POSITION_TIME_MASK << POSITION_TIME_SHIFT));
    }

    DWORD Address = pDevice->m_pChannel->Get | D3DADDRESS_CACHED;

    if (Address >= (DWORD)pDevice->m_pPushBase && Address < (DWORD)pDevice->m_pPushEnd)
        return Address;

    volatile DWORD *pGpuTime = pDevice->m_pGpuTime;         // for one reading only: for the compiler and our guess
    DWORD Time = *pGpuTime + 2;

    if (Time == pDevice->m_CpuTime)
        return (DWORD)pDevice->m_pPush;

    PUSHMARK *pMark = FindMark(Time);

    if (pMark)
        return pMark->Push;
    return (DWORD)pDevice->m_pPush + 4;
}

// What the processor has written must be in the memory before the chip reads it: the processor's own store first (sfence), then the one between it and the
// memory.
// "sfence" here and "emms" in BlockOnTime are assembly in the original too, our inference: the compiler could also write them from C (_mm_sfence, _m_empty),
// but then the bytes are others.
__forceinline void FlushWrites()
{
    void *RegisterBase = D3D__pDevice->m_Miniport.m_RegisterBase;

    __asm sfence
    REG_WR32(RegisterBase, NV_PFB_WBC, REG_RD32(RegisterBase, NV_PFB_WBC) | NV_PFB_WBC_FLUSH);
    while (REG_RD32(RegisterBase, NV_PFB_WBC) & NV_PFB_WBC_FLUSH)
        ;
}

void WINAPI FlushWriteBuffer()
{
    FlushWrites();
}

// Tells the chip how far it may read: everything up to m_pPush (while the game records, up to where the chip's own commands ended).
// With STATE_NO_CHIP there is no chip: Put and Get are two variables, and the last mark counts as passed at once, the last swap as shown. KickOff itself sets
// that state the first time that it finds g_NoChip set.
void CDevice::KickOff()
{
    DWORD Put = (m_StateFlags & STATE_RECORDING) ? (DWORD)m_pPushWhileRecording : (DWORD)m_pPush;

    if (!(m_StateFlags & STATE_NO_CHIP)) {
        FlushWrites();
        m_pChannel->Put = Put & D3DADDRESS_MASK;
        if (g_NoChip) {
            while (D3DDevice_IsBusy())
                ;
            m_StateFlags |= STATE_NO_CHIP;
        }
    } else {
        m_pChannel = CONTAINING_RECORD(g_NoChannel, CHANNEL, Put);
        Put = (DWORD)m_pPush & D3DADDRESS_MASK;
        m_pChannel->Put = Put;
        m_pChannel->Get = Put;
        *m_pGpuTime = m_CpuTime - 2;
        m_Miniport.m_VBlankFlipCount = m_SwapCount;
    }
}

// The same, but returns only when the chip has nothing more to do. It asks again and again and sets no mark; DebugGet uses it.
void CDevice::KickOffAndWait()
{
    DWORD Put = (m_StateFlags & STATE_RECORDING) ? (DWORD)m_pPushWhileRecording : (DWORD)m_pPush;

    if (!(m_StateFlags & STATE_NO_CHIP)) {
        FlushWrites();
        m_pChannel->Put = Put & D3DADDRESS_MASK;
        while (D3DDevice_IsBusy())
            ;
    }
}

// Sets a mark behind all that has been written so far and returns its number. Flags: FENCE_ (device.h). It takes eight words: the place for NV_PGRAPH_MARK, the
// number for *m_pGpuTime, and two commands that only set the clear value for color (which D3DDevice_Clear sets anew each time), so that BlockOnTime can write
// others over them.
DWORD WINAPI SetFence(DWORD Flags)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();
    DWORD Time = pDevice->m_CpuTime;

    pPush[0] = PUSHER_METHOD_SUBCH(SUBCH_MARK, MARK_POSITION, 1);
    pPush[1] = ((((DWORD)pPush << 3) | (Time & POSITION_TIME_MASK)) << POSITION_TIME_SHIFT) | (pDevice->m_WrapCount & POSITION_WRAP_MASK);
    Push1(pPush + 2, NV097_BACK_END_WRITE_SEMAPHORE_RELEASE, Time);
    Push1(pPush + 4, NV097_SET_COLOR_CLEAR_VALUE, 0);       // BlockOnTime can write other commands over these two
    Push1(pPush + 6, NV097_SET_COLOR_CLEAR_VALUE, 0);
    pDevice->EndPush(pPush + 8);

    DWORD Mark = (Time >> 1) & (MARK_COUNT - 1);

    pDevice->m_Marks[Mark].Time = Time;
    pDevice->m_Marks[Mark].Push = (DWORD)pPush;
    if (Flags & FENCE_FAR) {
        DWORD Segment = (pDevice->m_Segment + 1) & pDevice->m_SegmentMask;

        pDevice->m_Segment = Segment;
        pDevice->m_pSegments[Segment].Time = Time;
        pDevice->m_pSegments[Segment].Push = (DWORD)pPush;
    }
    pDevice->m_Unknown3c = 0;
    pDevice->m_CpuTime += 2;
    if (!(Flags & FENCE_NO_KICKOFF))
        pDevice->KickOff();
    return Time;
}

// Whether the chip has not come to a mark yet.
__forceinline BOOL IsPending(CDevice *pDevice, DWORD Time)
{
    DWORD GpuTime = *pDevice->m_pGpuTime;

    return pDevice->m_CpuTime - Time < pDevice->m_CpuTime - GpuTime;
}

// Waits until the chip has come to the mark Time. Flags: BLOCK_ (device.h). m_CpuTime as Time means a new mark behind everything.
// If the chip still has much to read, the thread sleeps and the chip wakes it. For that two commands are written over the last two of the mark, into the push
// buffer that the chip is reading: wait until everything is drawn (not with BLOCK_FOR_SPACE), then the software method NVX_WAKE_PROCESSOR. That may only be
// done while the chip is far enough away, so its place is looked up once more afterwards. If it has come too near, the two are made harmless again.
// Else it is asked again and again until the mark is passed.
void WINAPI BlockOnTime(DWORD Time, BOOL Flags)
{
    CDevice *pDevice = D3D__pDevice;

    if (!IsPending(pDevice, Time))
        return;
    if (Time == pDevice->m_CpuTime)
        SetFence(0);

    PUSHMARK *pMark = FindMark(Time);

    if (!pMark)
        return;
    if (DistanceToMark(pDevice, pMark, GetReadPointer(pDevice, FALSE)) >= FAR_BYTES) {
        if (pDevice->m_pBlockCallback) {
            __asm emms
            pDevice->m_BlockTime = Time;
            pDevice->m_pBlockCallback(Flags);
            if (DistanceToMark(pDevice, pMark, GetReadPointer(pDevice, FALSE)) < NEAR_BYTES)
                goto Spin;
        }

        PPUSH pPush = (PPUSH)pMark->Push;

        pDevice->m_Miniport.m_BusyBlockEvent.SignalState = 0;
        if (!(Flags & BLOCK_FOR_SPACE))
            Push1(pPush + 4, NV097_WAIT_FOR_IDLE, 0);
        Push1(pPush + 6, NV097_NO_OPERATION, NVX_WAKE_PROCESSOR);
        FlushWriteBuffer();
        if (DistanceToMark(pDevice, pMark, GetReadPointer(pDevice, TRUE)) < NEAR_BYTES) {
            pPush[4] = PUSHER_METHOD(NV097_NO_OPERATION, 1);        // the chip may read them any moment now: back to commands that do nothing
            pPush[5] = 0;
            pPush[6] = PUSHER_METHOD(NV097_NO_OPERATION, 1);
            pPush[7] = 0;
            FlushWriteBuffer();
            Time = pMark->Time;
        } else {
            while (KeWaitForSingleObject(&pDevice->m_Miniport.m_BusyBlockEvent, UserRequest, UserMode, FALSE, NULL))
                ;
            return;
        }
    }
Spin:
    if (pDevice->m_pBlockCallback) {
        __asm emms
        pDevice->m_BlockTime = Time;
        pDevice->m_pBlockCallback(Flags | BLOCK_SPINNING);
    }
    while (IsPending(pDevice, Time))
        ;
}

// Makes room for more commands and returns the place for them: at least MinimumSpace bytes, better RequestedSpace. On the way it sets a far mark (within a
// drawing it cannot; DrawEnd in draw.cpp does it then) and tells the chip of all that has been written, so this happens about once for each piece of
// g_KickOffSize bytes. m_pPush may be somewhere else afterwards.
extern "C" PPUSH WINAPI D3D_MakeRequestedSpace(DWORD MinimumSpace, DWORD RequestedSpace)
{
    CDevice *pDevice = D3D__pDevice;

    // A recording that is longer than its memory begins again at the start and spoils itself; only its length is counted on, so that the game can be told.
    if (pDevice->m_StateFlags & STATE_RECORDING) {
        pDevice->m_RecordedSize += (DWORD)pDevice->m_pPush - ((D3DResource *)pDevice->m_pRecording)->Data;
        pDevice->m_pPush = (PPUSH)((D3DResource *)pDevice->m_pRecording)->Data;
        return pDevice->m_pPush;
    }

    DWORD Push = (DWORD)pDevice->m_pPush;
    DWORD End = Push + RequestedSpace;
    DWORD GpuTime = *pDevice->m_pGpuTime;
    DWORD Read = pDevice->GetReadAddress();

    // Near the end: if not even the minimum fits, jump back to the start; else make do with what is left.
    if (End + WRAP_MARGIN >= (DWORD)pDevice->m_pPushEnd) {
        if (Push + MinimumSpace > (DWORD)pDevice->m_pPushEnd) {
            pDevice->m_WrapCount++;
            pDevice->m_WrapSize = (DWORD)pDevice->m_pPush - (DWORD)pDevice->m_pPushBase;
            *pDevice->m_pPush = ((DWORD)pDevice->m_pPushBase & D3DADDRESS_MASK) + PUSH_JUMP;
            if (Read > (DWORD)pDevice->m_pPush)
                Read = (DWORD)pDevice->m_pPushBase + 4;
            Push = (DWORD)pDevice->m_pPushBase;
            if (Read == Push)
                Read = Push + 4;
            End = Push + RequestedSpace;
            pDevice->m_pPush = (PPUSH)Push;
        } else {
            End = (DWORD)pDevice->m_pPushEnd;
        }
    }

    // The chip has yet to read what stands there. Wait not only until this piece is free, but until about half of the push buffer is: until the first far mark
    // that lies more than half a push buffer behind this place.
    // The far marks are gone through from the newest back.
    if (Push < Read && Read <= End) {
        DWORD Middle = Push + g_PushBufferSize / 2;
        DWORD Segment = pDevice->m_Segment;
        DWORD Time, Next;

        do {
            Time = pDevice->m_pSegments[Segment].Time;
            Segment = (Segment - 1) & pDevice->m_SegmentMask;
            Next = pDevice->m_pSegments[Segment].Push;
            if (Next < Push)
                Next += pDevice->m_WrapSize;
        } while (Next > Middle && Segment != pDevice->m_Segment && pDevice->m_pSegments[Segment].Time > GpuTime);
        BlockOnTime(Time, BLOCK_FOR_SPACE);
    }

    pDevice->m_pPushLimit = (PPUSH)(End - PUSH_SLACK);
    if (pDevice->m_StateFlags & STATE_IN_BEGIN)
        pDevice->m_StateFlags |= STATE_KICKOFF_AFTER_END;
    else
        SetFence(FENCE_FAR | FENCE_NO_KICKOFF);
    pDevice->KickOff();
    return pDevice->m_pPush;
}

// What StartPush calls when m_pPushLimit is reached: a new piece of g_KickOffSize bytes.
extern "C" PPUSH WINAPI D3DDevice_MakeSpace()
{
    return D3D_MakeRequestedSpace(g_KickOffSize / 2, g_KickOffSize);
}

// The place for the next commands, as StartPush, but with room for Count words. EndPush must follow in the same way.
extern "C" PPUSH WINAPI D3DDevice_BeginStateBig(DWORD Count)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->m_pPush;

    if (pPush + Count >= pDevice->m_pPushLimit + 128) {
        DWORD Minimum = g_KickOffSize, Requested = Minimum;

        Minimum /= 2;

        DWORD Space = Count * 4 + PUSH_SLACK;

        Minimum = max(Space, Minimum);          // both numbers in steps: for the compiler and our guess
        Requested = max(Space, Requested);
        pPush = D3D_MakeRequestedSpace(Minimum, Requested);
    }
    return pPush;
}

// Sends everything and waits until the chip has drawn it.
void WINAPI KickOffAndWaitForIdle()
{
    BlockOnTime(D3D__pDevice->m_CpuTime, BLOCK_FOR_IDLE);
}

// Waits until the chip no longer needs a resource, before the processor touches its memory. If the resource is set in the device, the next drawing may use it,
// so nothing less than all commands will do; else its last mark.
// A surface that is part of a texture has no mark of its own.
extern "C" void WINAPI D3D_BlockOnResource(D3DResource *pResource)
{
    if (!D3D__pDevice)
        return;

    if ((pResource->Common & D3DCOMMON_TYPE_MASK) == D3DCOMMON_TYPE_SURFACE) {
        D3DBaseTexture *pParent = ((D3DSurface *)pResource)->Parent;

        if (pParent) {
            if (IsResourceSetInDevice(pResource)) {
                BlockOnTime(D3D__pDevice->m_CpuTime, BLOCK_FOR_IDLE);
                return;
            }
            pResource = pParent;
        }
    }

    DWORD Time = pResource->Lock;

    if (IsResourceSetInDevice(pResource))
        BlockOnTime(D3D__pDevice->m_CpuTime, BLOCK_FOR_IDLE);
    else if (Time)
        BlockOnTime(Time, BLOCK_FOR_RESOURCE);
}

// The same for a resource that is surely no surface: a vertex buffer or a palette.
void WINAPI BlockOnNonSurfaceResource(D3DResource *pResource)
{
    if (D3D__pDevice) {
        DWORD Time = pResource->Lock;

        if (pResource->Common & D3DCOMMON_INTREFCOUNT_MASK)
            BlockOnTime(D3D__pDevice->m_CpuTime, BLOCK_FOR_IDLE);
        else if (Time)
            BlockOnTime(Time, BLOCK_FOR_RESOURCE);
    }
}
}
