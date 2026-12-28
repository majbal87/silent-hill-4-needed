// Direct3D, present.cpp: one function so far.
#include "device.h"

// The names of this structure and its values are not in the reference and not proven.
struct D3DFIELD_STATUS { DWORD Field; DWORD VBlankCount; };
#define D3DFIELD_ODD 1
#define D3DFIELD_EVEN 2
#define D3DFIELD_PROGRESSIVE 3
#define MODE_INTERLACED 0x01200000          // ours

// Which half of a television picture is shown now, and how many were shown.
extern "C" void __stdcall D3DDevice_GetDisplayFieldStatus(D3DFIELD_STATUS *pFieldStatus)
{
    CDevice *pDevice = D3D__pDevice;

    pFieldStatus->VBlankCount = pDevice->m_VBlankCount;
    if (pDevice->m_ModeFlags & MODE_INTERLACED)
        pFieldStatus->Field = pDevice->m_OddField == 0 ? D3DFIELD_EVEN : D3DFIELD_ODD;
    else
        pFieldStatus->Field = D3DFIELD_PROGRESSIVE;
}
