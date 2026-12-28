// Direct3D, surface.cpp: surfaces that stand by themselves or point into a texture. 0x18b9e0 to 0x18baaf.
// Names: D3DSurface_GetDesc and D3DSurface_LockRect from the open table of the numbers in .XTLID and an open set of byte patterns (libs/README.md, "Names"),
// the others are ours.
#include "device.h"
#include "state.h"
#include "surface.h"

#define NEW_SURFACE (D3DCOMMON_D3DCREATED | D3DCOMMON_TYPE_SURFACE | 1)      // ours: 1: held once by the game

namespace D3D {

// A new surface over one level of a texture, NULL if there is no memory for it. It holds the texture as long as it lives, and has no bytes of its own. Format
// and Size are the words that FindSurface has made.
D3DSurface *WINAPI CreateSurfaceOfTexture(DWORD Format, DWORD Size, D3DBaseTexture *pParent, DWORD Data)
{
    D3DSurface *pSurface = (D3DSurface *)XMemAlloc(sizeof(D3DSurface), MEMORY_D3D_OBJECT_ZERO);

    if (!pSurface)
        return NULL;
    pSurface->Common = NEW_SURFACE;
    pSurface->Data = Data & D3DADDRESS_MASK;
    pSurface->Format = Format;
    pSurface->Size = Size;
    pSurface->Parent = pParent;
    pSurface->Lock = 0;
    pParent->AddRef();
    return pSurface;
}

// Fills in the head of a surface that stands alone, over memory that the caller has: the frame buffers and the depth buffer (dxgcreate.cpp).
void WINAPI InitializeSurface(D3DSurface *pSurface, DWORD Format, DWORD Size, void *pData)
{
    pSurface->Common = NEW_SURFACE;
    pSurface->Data = (DWORD)pData & D3DADDRESS_MASK;
    pSurface->Format = Format;
    pSurface->Size = Size;
    pSurface->Parent = NULL;
    pSurface->Lock = 0;
}

extern "C" void WINAPI D3DSurface_GetDesc(D3DSurface *pSurface, D3DSURFACE_DESC *pDesc)
{
    PixelJar::Get2DSurfaceDesc(pSurface, 0, pDesc);
}

extern "C" void WINAPI D3DSurface_LockRect(D3DSurface *pSurface, D3DLOCKED_RECT *pLockedRect, CONST RECT *pRect, DWORD Flags)
{
    PixelJar::Lock2DSurface(pSurface, 0, 0, pLockedRect, pRect, Flags);
}
}
