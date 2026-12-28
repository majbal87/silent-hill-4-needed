// Direct3D, texture.cpp (name ours): makes textures and gives out their levels (mipmaps), as a surface or for the processor to write into. The arithmetic is in
// pixeljar.cpp.
#include "state.h"
#include "surface.h"

namespace D3D {
D3DSurface *WINAPI CreateSurfaceOfTexture(DWORD Format, DWORD Size, D3DBaseTexture *pParent, DWORD Data);      // 0x18b9e0

#define D3DUSAGE_BORDERSOURCE_TEXTURE 0x00010000   // the border's color comes from the texture itself
#define NEW_TEXTURE (D3DCOMMON_D3DCREATED | D3DCOMMON_TYPE_TEXTURE | 1)

// Makes a texture of any of the three kinds (D3DType: flat, cube or with depth) with memory of its own; NULL if there is not enough. Depth is 1 but for the
// last kind; Levels 0: all down to 1 x 1. What is in it is not defined.
extern "C" D3DBaseTexture *WINAPI D3DDevice_CreateTexture2(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DRESOURCETYPE D3DType)
{
    DWORD FormatWord, SizeWord;
    DWORD Bytes = PixelJar::EncodeFormat(Width, Height, Depth, Levels, Format, 0, D3DType == D3DRTYPE_CUBETEXTURE, D3DType == D3DRTYPE_VOLUMETEXTURE, &FormatWord, &SizeWord);

    if (Usage & D3DUSAGE_BORDERSOURCE_TEXTURE)
        FormatWord &= ~D3DFORMAT_BORDERSOURCE_COLOR;

    D3DBaseTexture *pTexture = (D3DBaseTexture *)XMemAlloc(sizeof(D3DBaseTexture), MEMORY_D3D_OBJECT_ZERO);
    if (pTexture) {
        void *pData = XMemAlloc(Bytes, MEMORY_D3D_PICTURE);

        if (!pData) {
            XMemFree(pTexture, MEMORY_D3D_OBJECT);
            return NULL;
        }
        pTexture->Data = (DWORD)pData & D3DADDRESS_MASK;
        pTexture->Common = NEW_TEXTURE;
        pTexture->Format = FormatWord;
        pTexture->Size = SizeWord;
        pTexture->Lock = 0;
        return pTexture;
    }
    return NULL;
}

extern "C" DWORD WINAPI D3DBaseTexture_GetLevelCount(D3DBaseTexture *pThis)
{
    return (pThis->Format & D3DFORMAT_MIPMAP_MASK) >> D3DFORMAT_MIPMAP_SHIFT;
}

extern "C" void WINAPI D3DTexture_GetLevelDesc(D3DTexture *pThis, UINT Level, D3DSURFACE_DESC *pDesc)
{
    PixelJar::Get2DSurfaceDesc(pThis, Level, pDesc);
}

// A new surface over one level, which the caller must release. NULL if there is no memory for its head. It holds the texture as long as it lives.
extern "C" D3DSurface *WINAPI D3DTexture_GetSurfaceLevel2(D3DTexture *pThis, UINT Level)
{
    DWORD Data, RowPitch, SlicePitch, Format, Size;

    PixelJar::FindSurface(pThis, 0, Level, &Data, &RowPitch, &SlicePitch, &Format, &Size);
    return CreateSurfaceOfTexture(Format, Size, pThis, Data);
}

// Gives the address and the pitch of one level, for the processor to read or write. There is no unlocking. What it waits for: Lock2DSurface.
extern "C" void WINAPI D3DTexture_LockRect(D3DTexture *pThis, UINT Level, D3DLOCKED_RECT *pLockedRect, CONST RECT *pRect, DWORD Flags)
{
    PixelJar::Lock2DSurface(pThis, 0, Level, pLockedRect, pRect, Flags);
}
}
