// Direct3D, mpscan.cpp: tells the chip which buffer it is to send to the television, and with what gamma ramp. ShowDueFlips (interrupt.cpp) calls both
// functions, ServiceInterrupt there only the first. A small file between pixeljar.cpp and math.cpp in the program, 0x1892b5 to 0x18938f; its name is ours.
#include "miniport.h"
#pragma optimize("s", on)               // built for size, as mpcore.cpp, mphal.cpp and mpmode.cpp (flags.txt)

#define NV_PCRTC_START 0x00600800           // where the shown buffer begins
#define NV_USER_DAC_WRITE_MODE_ADDRESS 0x006813c8    // the table of the gamma ramp: first the number of the entry, then red, green and blue, one byte after the other; the number goes on by itself
#define NV_USER_DAC_PALETTE_DATA 0x006813c9

inline void REG_WR08(void *Ptr, ULONG Addr, BYTE Val) { *(volatile BYTE *)((BYTE *)Ptr + Addr) = Val; }

// Makes the chip finish the writes it has taken in: it does so before it answers a read of any register. The value read is not used.
inline void FlushWriteCache(void *RegisterBase)
{
    volatile DWORD *pRegister = (volatile DWORD *)((BYTE *)RegisterBase + NV_PFIFO_CACHE1_DMA_PUT);

    *pRegister;
}

namespace D3D {

// Shows the buffer at Offset (as the chip counts addresses) from the next frame or field on. While the television has not been switched to its mode
// (m_FirstFlip) it does nothing.
// For the even field the start is moved back in two cases: by half a pitch if the buffer holds one field alone, by a whole pitch if a high-definition
// television gets fields out of a whole frame.
void CMiniport::HalDacSetStart(ULONG Offset)
{
    void *RegisterBase = m_RegisterBase;
    BOOL IsEvenField = !m_OddField;

    if (!m_FirstFlip) {
        if ((m_CurrentAvInfo & AV_FLAGS_FIELD) && (m_DisplayMode & DISPLAY_FIELD_MASK) != DISPLAY_FIELD_FRAME && IsEvenField)
            Offset -= m_SurfacePitch / 2;
        else if ((m_DisplayMode & DISPLAY_FIELD_MASK) == DISPLAY_FIELD_FRAME && (m_CurrentAvInfo & AV_FLAGS_INTERLACED) && IsEvenField)
            Offset -= m_SurfacePitch;
        REG_WR32(RegisterBase, NV_PCRTC_START, Offset);
    }
}

// Writes the 256 entries of a gamma ramp into the television output.
void CMiniport::HalDacLoadGammaRamp(CONST D3DGAMMARAMP *pRamp)
{
    void *RegisterBase = m_RegisterBase;

    REG_WR08(RegisterBase, NV_USER_DAC_WRITE_MODE_ADDRESS, 0);
    for (ULONG i = 0; i < 256; i++) {
        if (!(i & 7))                       // not too many writes on their way at once
            FlushWriteCache(RegisterBase);
        REG_WR08(RegisterBase, NV_USER_DAC_PALETTE_DATA, pRamp->red[i]);
        REG_WR08(RegisterBase, NV_USER_DAC_PALETTE_DATA, pRamp->green[i]);
        REG_WR08(RegisterBase, NV_USER_DAC_PALETTE_DATA, pRamp->blue[i]);
    }
}
}
