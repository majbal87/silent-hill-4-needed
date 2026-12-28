// Direct3D, mpclock.cpp (name ours): two small functions in front of interrupt.cpp. 0x18af20 to 0x18af42.
// They are not in the same file as those that call them: VBlank (0x18b150) saves its ecx as if it did not know that ReadClock leaves it alone.
#include "miniport.h"

namespace D3D {

// Whether a buffer still waits to be shown.
BOOL CMiniport::IsFlipPending()
{
    ULONG i = m_VBlankFlipCount & 1;

    return m_Flips[i].Pending;
}

// The number of clock cycles that the processor has run, the lower half of it. Most likely assembly in the original as well: this compiler has no word for rdtsc.
ULONG CMiniport::ReadClock()
{
    __asm rdtsc
}
}
