// Direct3D: buffers for vertices and indices, and palettes: makes them, and gives out the address of their bytes. A vertex buffer and a palette are read by the
// chip, so their bytes are memory of the chip's kind; the indices are copied by the processor (draw.cpp), so an index buffer is ordinary memory, and its bytes
// lie right behind its head.
// The names come from an open set of byte patterns (libs/README.md, "Names"); in the original these are probably several files.
#include "device.h"
#include "state.h"
#include "surface.h"

#define NV097_BREAK_VERTEX_BUFFER_CACHE 0x1710       // forget the vertices that the chip has read ahead: they may be about to change
#define MEMORY_D3D_VERTICES 0xb2800000      // ours, for XMemAlloc (state.h): in one piece, written past the cache, aligned to 4 bytes
#define MEMORY_D3D_PALETTE 0xb6800000       // ours: the same, aligned to 64 bytes
#define D3DPALETTE_COMMON_SIZE_SHIFT 30

namespace D3D {
extern const DWORD g_PaletteBytes[4] = { 1024, 512, 256, 128 };     // ours: a palette of 256, 128, 64 or 32 colors

void WINAPI BlockOnNonSurfaceResource(D3DResource *pResource);      // 0x186480, ours

// Length in bytes, here and below. NULL if there is not enough memory.
extern "C" D3DIndexBuffer *WINAPI D3DDevice_CreateIndexBuffer2(UINT Length)
{
    D3DIndexBuffer *pIndexBuffer = (D3DIndexBuffer *)XMemAlloc(sizeof(D3DIndexBuffer) + Length, MEMORY_D3D_OBJECT);

    if (!pIndexBuffer)
        return NULL;
    memset(pIndexBuffer, 0, sizeof(*pIndexBuffer));
    pIndexBuffer->Common = D3DCOMMON_D3DCREATED | D3DCOMMON_TYPE_INDEXBUFFER | 1;
    pIndexBuffer->Data = (DWORD)(pIndexBuffer + 1);
    return pIndexBuffer;
}

extern "C" D3DVertexBuffer *WINAPI D3DDevice_CreateVertexBuffer2(UINT Length)
{
    D3DVertexBuffer *pVertexBuffer = (D3DVertexBuffer *)XMemAlloc(sizeof(D3DVertexBuffer), MEMORY_D3D_OBJECT_ZERO);

    if (!pVertexBuffer)
        return NULL;

    void *pData = XMemAlloc(Length, MEMORY_D3D_VERTICES);

    if (!pData) {
        XMemFree(pVertexBuffer, MEMORY_D3D_OBJECT);
        return NULL;
    }
    pVertexBuffer->Data = (DWORD)pData & D3DADDRESS_MASK;
    pVertexBuffer->Common = D3DCOMMON_D3DCREATED | D3DCOMMON_TYPE_VERTEXBUFFER | 1;
    return pVertexBuffer;
}

// Gives the address of the vertices for the processor. Flags: D3DLOCK_. Without READONLY or NOOVERWRITE it waits until the chip no longer needs the buffer.
// There is no unlocking.
extern "C" BYTE *WINAPI D3DVertexBuffer_Lock2(D3DVertexBuffer *pVertexBuffer, DWORD Flags)
{
    if (!(Flags & D3DLOCK_NOFLUSH)) {
        CDevice *pDevice = D3D__pDevice;
        PPUSH pPush = pDevice->StartPush();

        Push1(pPush, NV097_BREAK_VERTEX_BUFFER_CACHE, 0);
        pDevice->EndPush(pPush + 2);
    }
    if (!(Flags & (D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)))
        BlockOnNonSurfaceResource(pVertexBuffer);
    return (BYTE *)(pVertexBuffer->Data | D3DADDRESS_CACHED);
}

// Size: 0 to 3, the place in g_PaletteBytes.
extern "C" D3DPalette *WINAPI D3DDevice_CreatePalette2(DWORD Size)
{
    D3DPalette *pPalette = (D3DPalette *)XMemAlloc(sizeof(D3DPalette), MEMORY_D3D_OBJECT_ZERO);

    if (!pPalette)
        return NULL;

    void *pData = XMemAlloc(g_PaletteBytes[Size], MEMORY_D3D_PALETTE);

    if (!pData) {
        XMemFree(pPalette, MEMORY_D3D_OBJECT);
        return NULL;
    }
    pPalette->Common = (Size << D3DPALETTE_COMMON_SIZE_SHIFT) | D3DCOMMON_D3DCREATED | D3DCOMMON_TYPE_PALETTE | 1;
    pPalette->Data = (DWORD)pData & D3DADDRESS_MASK;
    return pPalette;
}

// Gives the address of the colors, 32 bits each, for the processor, and waits as the function for vertex buffers does.
extern "C" DWORD *WINAPI D3DPalette_Lock2(D3DPalette *pPalette, DWORD Flags)
{
    if (!(Flags & (D3DLOCK_READONLY | D3DLOCK_NOOVERWRITE)))
        BlockOnNonSurfaceResource(pPalette);
    return (DWORD *)(pPalette->Data | D3DADDRESS_CACHED);
}

// 0 to 3 again, not the number of colors.
extern "C" DWORD WINAPI D3DPalette_GetSize(D3DPalette *pPalette)
{
    return pPalette->Common >> D3DPALETTE_COMMON_SIZE_SHIFT;
}
}
