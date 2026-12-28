// Direct3D: D3DDevice_SetVertexShader, which says how the vertices are transformed from now on. In the original it is probably the end of vshader.cpp, where
// the other functions of vertex shaders are.
#include "device.h"
#include "state.h"

namespace D3D {
extern VertexShader g_SelectedFixedFunctionShader;      // 0x192850, ours: what stands in for a shader when the game sets a vertex format instead of one

void WINAPI TranslateFvf(VertexShader *pVertexShader, DWORD Fvf);       // 0x183970, ours
extern "C" void WINAPI D3DDevice_LoadVertexShader(DWORD Handle, DWORD Address);
extern "C" void WINAPI D3DDevice_SelectVertexShader(DWORD Handle, DWORD Address);

inline BOOL VshdIsProgram(DWORD Handle) { return Handle & 1; }       // else it is a vertex format
inline VertexShader *VshdHandleToPtr(DWORD Handle) { return (VertexShader *)(Handle - 1); }

// Handle is a shader from D3DDevice_CreateVertexShader (its lowest bit is set) or a vertex format (D3DFVF_). There are three ways to go on:
// - a shader with a program: it is loaded from instruction 0 on and selected;
// - vertices that are transformed already (D3DFVF_XYZRHW): the library loads a small program of its own;
// - all others: the chip transforms and lights by itself with the matrices, lights and materials that are set.
// In the last two cases the colors that the vertices do not bring are set here once for all: diffuse white, specular black.
extern "C" void WINAPI D3DDevice_SetVertexShader(DWORD Handle)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD OldFlags = pDevice->m_pVertexShader->Flags;
    DWORD OldDimensionality = pDevice->m_pVertexShader->Dimensionality;
    VertexShader *pVertexShader;

    if (VshdIsProgram(Handle)) {
        pVertexShader = VshdHandleToPtr(Handle);
        if (pVertexShader->Flags & VERTEXSHADER_PROGRAM) {
            D3DDevice_LoadVertexShader(Handle, 0);
            D3DDevice_SelectVertexShader(Handle, 0);
            return;
        }
    } else {
        pVertexShader = &g_SelectedFixedFunctionShader;
        TranslateFvf(pVertexShader, Handle);
    }

    D3D__DirtyFlags |= D3DDIRTYFLAG_STREAMS;
    if (OldDimensionality != pVertexShader->Dimensionality)
        D3D__DirtyFlags |= D3DDIRTYFLAG_TEXGEN;
    if (OldFlags != pVertexShader->Flags)
        D3D__DirtyFlags |= D3DDIRTYFLAG_LIGHTS | D3DDIRTYFLAG_TEXGEN | D3DDIRTYFLAG_TRANSFORM_STATE;

    pDevice->m_pVertexShader = pVertexShader;
    pDevice->m_VertexShaderHandle = Handle;
    pDevice->m_VertexShaderStart = 0;

    PPUSH pPush = pDevice->StartPush();
    if (!(pVertexShader->Flags & VERTEXSHADER_HASDIFFUSE)) {
        Push1(pPush, NV097_SET_VERTEX_DATA4UB + D3DVSDE_DIFFUSE * 4, 0xffffffff);
        pPush += 2;
    }
    if (!(pVertexShader->Flags & VERTEXSHADER_HASSPECULAR)) {
        Push1(pPush, NV097_SET_VERTEX_DATA4UB + D3DVSDE_SPECULAR * 4, 0);
        pPush += 2;
    }
    if (!(pVertexShader->Flags & VERTEXSHADER_HASBACKDIFFUSE)) {
        Push1(pPush, NV097_SET_VERTEX_DATA4UB + D3DVSDE_BACKDIFFUSE * 4, 0xffffffff);
        pPush += 2;
    }
    if (!(pVertexShader->Flags & VERTEXSHADER_HASBACKSPECULAR)) {
        Push1(pPush, NV097_SET_VERTEX_DATA4UB + D3DVSDE_BACKSPECULAR * 4, 0);
        pPush += 2;
    }

    if (pVertexShader->Flags & VERTEXSHADER_PASSTHROUGH) {
        pPush = CommonSetViewport(pDevice, pPush);
        Push1(pPush, NV097_SET_TRANSFORM_PROGRAM_START, 0);
        Push2(pPush + 2, NV097_SET_TRANSFORM_EXECUTION_MODE, TRANSFORM_MODE_PROGRAM, FALSE);
        pDevice->EndPush(pPush + 5);
        CommonSetPassthroughProgram(pDevice);
    } else {
        if ((OldFlags ^ pVertexShader->Flags) & (VERTEXSHADER_PROGRAM | VERTEXSHADER_PASSTHROUGH)) {
            Push1(pPush, NV097_SET_TRANSFORM_EXECUTION_MODE, TRANSFORM_MODE_FIXED);
            pPush = CommonSetViewport(pDevice, pPush + 2);
        }
        pDevice->EndPush(pPush);
    }
}
}
