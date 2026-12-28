// Direct3D, vshader.cpp: one function so far.
#include "device.h"
extern "C" void *memcpy(void *, const void *, unsigned int);
#pragma intrinsic(memcpy)

#define STATE_PUREDEVICE 0x10
#define NV097_SET_TRANSFORM_PROGRAM_LOAD 0x41e9c

struct VertexShader {
    DWORD pad[3];
    DWORD ProgramAndConstantsDwords;        // +c: the length of the last member
    DWORD pad1[65];
    DWORD ProgramAndConstants[1];           // +114: commands for the chip
};

namespace D3D { void __stdcall ShadowVertexShaderState(VertexShader *pVertexShader, DWORD Address); }

extern "C" void __stdcall D3DDevice_LoadVertexShader(DWORD Handle, DWORD Address)
{
    CDevice *pDevice = D3D__pDevice;
    VertexShader *pVertexShader = (VertexShader *)(Handle - 1);     // a handle is a pointer with the lowest bit set
    DWORD dwordCount;
    PPUSH pPush;

    if (!(pDevice->m_StateFlags & STATE_PUREDEVICE))
        D3D::ShadowVertexShaderState(pVertexShader, Address);
    dwordCount = pVertexShader->ProgramAndConstantsDwords;
    pPush = D3DDevice_BeginStateBig(dwordCount + 2);
    pPush[0] = NV097_SET_TRANSFORM_PROGRAM_LOAD;
    pPush[1] = Address;
    memcpy((void *)(pPush + 2), pVertexShader->ProgramAndConstants, dwordCount * 4);
    pDevice->m_pPush = pPush + dwordCount + 2;
}
