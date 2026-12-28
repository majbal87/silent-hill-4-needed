/* xd3d.h: as much of the Xbox's Direct3D 8 and of its helper XGraphics as D3DX uses. The functions are plain C functions of Microsoft's own; the
 * names that a game writes (IDirect3DTexture8 and so on) are small inline functions around them. Names and numbers after the PC's DirectX 8.1 and the
 * game's header xbox_d3d.h; what each function takes was read off the program. */
#ifndef XD3D_H
#define XD3D_H

#include "cd3dximage.h"

struct D3DBaseTexture;
struct D3DSurface;
struct D3DDevice;

struct POINT { LONG x, y; };

struct D3DLOCKED_RECT {
    int   Pitch;
    void *pBits;
};

struct D3DSURFACE_DESC {
    D3DFORMAT Format;
    DWORD     Type;
    DWORD     Usage;
    UINT      Size;
    DWORD     MultiSampleType;
    UINT      Width;
    UINT      Height;
};

struct D3DDISPLAYMODE {
    UINT      Width;
    UINT      Height;
    UINT      RefreshRate;
    DWORD     Flags;
    D3DFORMAT Format;
};

struct D3DCAPS8 {                       /* 53 numbers; only those that D3DX looks at have a name here */
    DWORD unused_00[15];
    DWORD TextureCaps;                  /* +3c */
    DWORD unused_40[6];
    DWORD MaxTextureWidth;              /* +58 */
    DWORD MaxTextureHeight;             /* +5c */
    DWORD unused_60[2];
    DWORD MaxTextureAspectRatio;        /* +68 */
    DWORD unused_6c[26];
};

#define D3DPTEXTURECAPS_POW2        0x00000002
#define D3DPTEXTURECAPS_SQUAREONLY  0x00000020
#define D3DPTEXTURECAPS_MIPMAP      0x00004000

#define D3DUSAGE_RENDERTARGET       0x00000001
#define D3DUSAGE_DEPTHSTENCIL       0x00000002

/* What they do in this Direct3D: D3D8/surface.h and surface.cpp */
#define D3DLOCK_TILED               0x00000040
#define D3DLOCK_READONLY            0x00000080

#define D3DERR_INVALIDCALL          ((HRESULT) 0x8876086c)

enum D3DPOOL { D3DPOOL_DEFAULT = 0, D3DPOOL_MANAGED = 1, D3DPOOL_SYSTEMMEM = 2 };

extern "C" {
void __stdcall D3DDevice_GetDirect3D(void **ppD3D);
void __stdcall D3DDevice_GetDeviceCaps(D3DCAPS8 *pCaps);
void __stdcall D3DDevice_GetDisplayMode(D3DDISPLAYMODE *pMode);
D3DBaseTexture *__stdcall D3DDevice_CreateTexture2(UINT Width, UINT Height, UINT Depth, UINT Levels, DWORD Usage, D3DFORMAT Format, DWORD Type);
DWORD __stdcall D3DBaseTexture_GetLevelCount(D3DBaseTexture *pTexture);
void __stdcall D3DTexture_GetLevelDesc(D3DBaseTexture *pTexture, UINT Level, D3DSURFACE_DESC *pDesc);
D3DSurface *__stdcall D3DTexture_GetSurfaceLevel2(D3DBaseTexture *pTexture, UINT Level);
void __stdcall D3DSurface_GetDesc(D3DSurface *pSurface, D3DSURFACE_DESC *pDesc);
void __stdcall D3DSurface_LockRect(D3DSurface *pSurface, D3DLOCKED_RECT *pLocked, const RECT *pRect, DWORD Flags);
DWORD __stdcall D3DResource_Release(void *pResource);

BOOL __stdcall XGIsSwizzledFormat(D3DFORMAT Format);
DWORD __stdcall XGBytesPerPixelFromFormat(D3DFORMAT Format);
void __stdcall XGSwizzleRect(const void *pSource, DWORD Pitch, const RECT *pRect, void *pDest, DWORD Width, DWORD Height, const POINT *pPoint, DWORD BytesPerPixel);
void __stdcall XGUnswizzleRect(const void *pSource, DWORD Width, DWORD Height, const RECT *pRect, void *pDest, DWORD Pitch, const POINT *pPoint, DWORD BytesPerPixel);
}

__forceinline HRESULT CreateTexture(UINT Width, UINT Height, UINT Levels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, D3DBaseTexture **ppTexture)
{
    *ppTexture = D3DDevice_CreateTexture2(Width, Height, 1, Levels, Usage, Format, 3);
    return *ppTexture ? S_OK : E_OUTOFMEMORY;
}

__forceinline HRESULT GetSurfaceLevel(D3DBaseTexture *pTexture, UINT Level, D3DSurface **ppSurface)
{
    *ppSurface = D3DTexture_GetSurfaceLevel2(pTexture, Level);
    return *ppSurface ? S_OK : E_OUTOFMEMORY;
}

#endif
