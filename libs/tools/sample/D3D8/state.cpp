// Direct3D, state.cpp: one function so far.
#include "device.h"

#define D3DRS_LINEWIDTH 157                 // 138 in the reference's older version
#define NV097_SET_LINE_WIDTH 0x40380        // the command, with one number behind it

namespace D3D { LONG __stdcall FloatToLong(float x); }

inline float Floatify(DWORD x) { return *(float *)&x; }
inline LONG Round(float x) { return D3D::FloatToLong(x + 0.5f); }

extern "C" void __stdcall D3DDevice_SetRenderState_LineWidth(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD width = Round(Floatify(Value) * pDevice->m_SuperSampleScale * 8.0f);      // three bits behind the point
    PPUSH pPush;

    if (width > 0x1ff)
        width = 0x1ff;
    pPush = pDevice->m_pPush;
    if (pPush >= pDevice->m_pPushLimit)
        pPush = D3DDevice_MakeSpace();
    pPush[0] = NV097_SET_LINE_WIDTH;
    pPush[1] = width;
    pDevice->m_pPush = pPush + 2;
    D3D__RenderState[D3DRS_LINEWIDTH] = Value;
}
