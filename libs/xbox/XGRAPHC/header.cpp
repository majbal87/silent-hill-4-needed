// XGraphics, header.cpp: fills in the head of a resource. The name of the file is the reference's; the original has more in it
// (surfaces, textures), which the linker left out because the game does not use it.
// With these functions a game makes a buffer itself: it reserves the 12 bytes of the head, puts the vertices or indices where it likes, and lets the
// head point to them. Direct3D is not asked and counts nothing. Data is the address of the vertices or indices; Length, Usage and the others are
// there for the PC's form of the call and are not used.
#include "segments.h"

typedef unsigned long DWORD;
typedef unsigned int UINT;

struct IDirect3DResource8 { DWORD Common, Data, Lock; };        // the head of every resource of the graphics chip; what the bits of Common mean stands in D3D8/state.h

#define ONE_USER 1                                      // the lower 16 bits of Common: how often the resource is held
#define D3DCOMMON_TYPE_VERTEXBUFFER 0x00000000
#define D3DCOMMON_TYPE_INDEXBUFFER 0x00010000

// The place of the lowest bit that is set, for a power of two its logarithm. Most likely in assembly in the original as well: the argument goes to
// memory first and is read from there, as __asm does it. The name and this one line are the reference's.
DWORD __fastcall Log2(DWORD Value)
{
    __asm bsf eax, Value
}

extern "C" void __stdcall XGSetVertexBufferHeader(UINT Length, DWORD Usage, DWORD FVF, DWORD Pool, IDirect3DResource8 *pBuffer, UINT Data)
{
    pBuffer->Common = D3DCOMMON_TYPE_VERTEXBUFFER | ONE_USER;
    pBuffer->Data = Data;
    pBuffer->Lock = 0;
}

extern "C" void __stdcall XGSetIndexBufferHeader(UINT Length, DWORD Usage, DWORD Format, DWORD Pool, IDirect3DResource8 *pBuffer, UINT Data)
{
    pBuffer->Common = D3DCOMMON_TYPE_INDEXBUFFER | ONE_USER;
    pBuffer->Data = Data;
    pBuffer->Lock = 0;
}
