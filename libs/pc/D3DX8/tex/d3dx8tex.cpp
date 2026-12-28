/* d3dx8tex.cpp: the texture functions that a game calls, and the table of image formats. Microsoft's own part of D3DX; written anew from the library's code. Of the library's file the game has six
 * functions; the linker left the others out. They are written here too, because the numbers that they use stand in the game. The functions stand in the order of the library's object. Of the 66 public ones
 * the 32nd to 55th stand otherwise in the SDK's d3dx8tex.h: it goes by where the image comes from (file, resource, memory), here all that make a texture come first, then those for cubes, then those for volumes.
 * How they hang together: a file or a resource is opened and goes on to the function for a file in memory. That reads it (CD3DXImage) and goes on to the function for memory, D3DXLoadSurfaceFromMemory or
 * D3DXLoadVolumeFromMemory, which locks the target and copies with CD3DXBlt. A texture is made by loading each level that the file has like that and working out the others. A name that ends in A takes names in
 * the system's character set, W in Unicode. */
#include <math.h>
#include "cd3dxblt.h"
#include "cd3dxfile.h"
#include "cd3dxlock.h"
#include "cd3dximage.h"
#include "cd3dxresource.h"
#include "d3dxformat.h"

void D3DXDebugMute(BOOL bMute);         /* d3dx8dbg.cpp: while it is on, Direct3D's messages are not shown */

#define RELEASE(p)      if (p) { (p)->Release(); (p) = NULL; }
#define IS_POW2(n)      (((n) & ((n) - 1)) == 0)

/* Format, kind, bits of a pixel; then the bits of brightness (beside a bump map), alpha, red, green and blue; and whether D3DXFindClosestDeviceFormat may choose the format on its own */
static const D3DXFORMAT_INFO g_D3DXFormatUnknown =
    { D3DFMT_UNKNOWN,               KIND_RGB,       32, 0,  8,  8,  8,  8, FALSE };

static const D3DXFORMAT_INFO g_pD3DXFormatInfo[] = {
    { D3DFMT_R8G8B8,                KIND_RGB,       24, 0,  0,  8,  8,  8, FALSE },
    { D3DFMT_A8R8G8B8,              KIND_RGB,       32, 0,  8,  8,  8,  8, TRUE  },
    { D3DFMT_X8R8G8B8,              KIND_RGB,       32, 0,  0,  8,  8,  8, TRUE  },
    { D3DFMT_R5G6B5,                KIND_RGB,       16, 0,  0,  5,  6,  5, TRUE  },
    { D3DFMT_X1R5G5B5,              KIND_RGB,       16, 0,  0,  5,  5,  5, TRUE  },
    { D3DFMT_A8P8,                  KIND_PALETTE,   16, 0,  8,  8,  8,  8, TRUE  },
    { D3DFMT_P8,                    KIND_PALETTE,    8, 0,  8,  8,  8,  8, TRUE  },
    { D3DFMT_A1R5G5B5,              KIND_RGB,       16, 0,  1,  5,  5,  5, TRUE  },
    { D3DFMT_A4R4G4B4,              KIND_RGB,       16, 0,  4,  4,  4,  4, TRUE  },
    { D3DFMT_R3G3B2,                KIND_RGB,        8, 0,  0,  3,  3,  2, TRUE  },
    { D3DFMT_A8,                    KIND_RGB,        8, 0,  8,  0,  0,  0, TRUE  },
    { D3DFMT_A8R3G3B2,              KIND_RGB,       16, 0,  8,  3,  3,  2, TRUE  },
    { D3DFMT_X4R4G4B4,              KIND_RGB,       16, 0,  0,  4,  4,  4, TRUE  },
    { D3DFMT_A2B10G10R10,           KIND_RGB,       32, 0,  2, 10, 10, 10, TRUE  },
    { D3DFMT_G16R16,                KIND_RGB,       32, 0,  0, 16, 16,  0, TRUE  },
    { D3DFMT_L8,                    KIND_LUMINANCE,  8, 0,  0,  8,  8,  8, TRUE  },
    { D3DFMT_A8L8,                  KIND_LUMINANCE, 16, 0,  8,  8,  8,  8, TRUE  },
    { D3DFMT_A4L4,                  KIND_LUMINANCE,  8, 0,  4,  4,  4,  4, TRUE  },
    { D3DFMT_V8U8,                  KIND_BUMP,      16, 0,  0,  0,  8,  8, TRUE  },
    { D3DFMT_L6V5U5,                KIND_BUMP,      16, 6,  0,  0,  5,  5, TRUE  },
    { D3DFMT_X8L8V8U8,              KIND_BUMP,      32, 8,  0,  0,  8,  8, TRUE  },
    { D3DFMT_Q8W8V8U8,              KIND_BUMP,      32, 0,  8,  8,  8,  8, TRUE  },
    { D3DFMT_V16U16,                KIND_BUMP,      32, 0,  0,  0, 16, 16, TRUE  },
    { D3DFMT_W11V11U10,             KIND_BUMP,      32, 0,  0, 11, 11, 10, TRUE  },
    { D3DFMT_A2W10V10U10,           KIND_BUMP,      32, 2,  0, 10, 10, 10, TRUE  },
    { D3DFMT_UYVY,                  KIND_RGB,       16, 0,  0,  8,  8,  8, FALSE },
    { D3DFMT_YUY2,                  KIND_RGB,       16, 0,  0,  8,  8,  8, FALSE },
    { D3DFMT_DXT1,                  KIND_RGB,       16, 0,  1,  5,  6,  5, FALSE },
    { D3DFMT_DXT2,                  KIND_RGB,       16, 0,  4,  5,  6,  5, FALSE },
    { D3DFMT_DXT3,                  KIND_RGB,       16, 0,  4,  5,  6,  5, FALSE },
    { D3DFMT_DXT4,                  KIND_RGB,       16, 0,  8,  5,  6,  5, FALSE },
    { D3DFMT_DXT5,                  KIND_RGB,       16, 0,  8,  5,  6,  5, FALSE },
    { D3DFMT_D16_LOCKABLE,          KIND_DEPTH,     16, 1,  0,  0,  0, 16, TRUE  },
    { D3DFMT_D32,                   KIND_DEPTH,     32, 0,  0,  0,  0, 32, TRUE  },
    { D3DFMT_D15S1,                 KIND_DEPTH,     16, 0,  0,  0,  1, 15, TRUE  },
    { D3DFMT_D24S8,                 KIND_DEPTH,     32, 0,  0,  0,  8, 24, TRUE  },
    { D3DFMT_D16,                   KIND_DEPTH,     16, 0,  0,  0,  0, 16, TRUE  },
    { D3DFMT_D24X8,                 KIND_DEPTH,     32, 0,  0,  0,  0, 24, TRUE  },
    { D3DFMT_D24X4S4,               KIND_DEPTH,     32, 0,  0,  0,  4, 24, TRUE  },
    { D3DFMT_D3DX_L16,              KIND_LUMINANCE, 16, 0,  0, 16, 16, 16, FALSE },
    { D3DFMT_D3DX_A16L16,           KIND_LUMINANCE, 32, 0, 16, 16, 16, 16, FALSE },
    { D3DFMT_D3DX_R16G16B16,        KIND_RGB,       48, 0,  0, 16, 16, 16, FALSE },
    { D3DFMT_D3DX_A16R16G16B16,     KIND_RGB,       64, 0, 16, 16, 16, 16, FALSE },
};

static const D3DXFORMAT_INFO *g_pD3DXFormatInfoLim = g_pD3DXFormatInfo + sizeof(g_pD3DXFormatInfo) / sizeof(g_pD3DXFormatInfo[0]);

static HRESULT CreateTextureFromFileInMemoryEx(IDirect3DDevice8 *pDevice, LPCVOID pSrcData, UINT SrcDataSize, UINT Width, UINT Height, UINT Depth, UINT MipLevels, DWORD Usage, D3DFORMAT Format,
    D3DPOOL Pool, DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, D3DRESOURCETYPE Type, IDirect3DBaseTexture8 **ppTexture);

const D3DXFORMAT_INFO *D3DXGetFormatInfo(D3DFORMAT Format)
{
    for (const D3DXFORMAT_INFO *pInfo = g_pD3DXFormatInfo; pInfo < g_pD3DXFormatInfoLim; pInfo++) {
        if (Format == pInfo->Format)
            return pInfo;
    }
    return &g_D3DXFormatUnknown;
}

/* What D3DXScoreFormat adds for each of the five numbers of a pixel. So the highest 8 bits count the numbers that get lost whole */
#define SCORE_NUMBER_LOST       0x1000000
#define SCORE_BIT_LOST_SHIFT    16              /* for each bit less: 0x10000 */
#define SCORE_NUMBER_UNUSED     0x100           /* the new format has a number that the old one lacks. For each bit more: 1 */

/* How well one format stands for another: the lower the better, (UINT) -1 for not at all. Each colour and alpha is looked at: bits that get lost count most, then bits that are there for nothing */
static UINT D3DXScoreFormat(const D3DXFORMAT_INFO *pWanted, const D3DXFORMAT_INFO *pFormat)
{
    static const BOOL bConversion[5][5] = {         /* may a format of one kind (down) become one of another kind (across)? */
        { TRUE,  FALSE, FALSE, FALSE, FALSE },
        { TRUE,  TRUE,  FALSE, FALSE, FALSE },
        { TRUE,  FALSE, TRUE,  FALSE, FALSE },
        { FALSE, FALSE, FALSE, TRUE,  FALSE },
        { FALSE, FALSE, FALSE, FALSE, TRUE  },
    };

    if (!bConversion[pWanted->Kind][pFormat->Kind])
        return (UINT) -1;

    UINT uScore = 0;
    UINT uWanted = 0;

    for (int i = 0; i < 5; i++) {
        if (pWanted->ChannelBits[i] > 0)
            uWanted++;

        if (pWanted->ChannelBits[i] < pFormat->ChannelBits[i]) {
            if (pWanted->ChannelBits[i] == 0)
                uScore += SCORE_NUMBER_UNUSED;
            else
                uScore += pFormat->ChannelBits[i] - pWanted->ChannelBits[i];
        } else if (pWanted->ChannelBits[i] > pFormat->ChannelBits[i]) {
            if (pFormat->ChannelBits[i] == 0)
                uScore += SCORE_NUMBER_LOST;
            else
                uScore += (pWanted->ChannelBits[i] - pFormat->ChannelBits[i]) << SCORE_BIT_LOST_SHIFT;
        }
    }

    if (uWanted == uScore >> 24)                    /* nothing of the image would be left */
        return (UINT) -1;
    return uScore;
}

/* Of a list of formats that ends with D3DFMT_UNKNOWN, the one that is nearest to pInfo; of two that are equally near, the one with fewer bits. Formats with a palette count only if there is one (pPalette).
 * Returns D3DFMT_UNKNOWN if none will do */
D3DFORMAT D3DXFindClosestFormat(const D3DFORMAT *pFormats, const PALETTEENTRY *pPalette, const D3DXFORMAT_INFO *pInfo)
{
    UINT uBest = (UINT) -1;
    const D3DXFORMAT_INFO *pBest = &g_D3DXFormatUnknown;

    for (const D3DFORMAT *pFormat = pFormats; *pFormat != D3DFMT_UNKNOWN; pFormat++) {
        const D3DXFORMAT_INFO *pCandidate = D3DXGetFormatInfo(*pFormat);

        if (pCandidate->Format == D3DFMT_UNKNOWN)
            continue;
        if (pCandidate->Kind == KIND_PALETTE && !pPalette)
            continue;
        if (pInfo->Format == pCandidate->Format)
            return pInfo->Format;

        UINT uScore = D3DXScoreFormat(pInfo, pCandidate);

        if (uScore == (UINT) -1 || uScore > uBest || (uScore == uBest && pCandidate->Bits >= pBest->Bits))
            continue;
        uBest = uScore;
        pBest = pCandidate;
    }
    return pBest->Format;
}

/* The same among all formats that a device can use in this way; without a device, among all */
D3DFORMAT D3DXFindClosestDeviceFormat(IDirect3DDevice8 *pDevice, DWORD Usage, D3DRESOURCETYPE Type, const D3DXFORMAT_INFO *pInfo)
{
    IDirect3D8 *pD3D = NULL;
    D3DCAPS8 Caps;
    D3DDISPLAYMODE Mode;

    D3DXDebugMute(TRUE);

    if (pDevice) {
        pDevice->GetDirect3D(&pD3D);
        pDevice->GetDeviceCaps(&Caps);
        pDevice->GetDisplayMode(&Mode);
    }

    UINT uBest = (UINT) -1;
    const D3DXFORMAT_INFO *pBest = &g_D3DXFormatUnknown;

    for (const D3DXFORMAT_INFO *pCandidate = g_pD3DXFormatInfo; pCandidate < g_pD3DXFormatInfoLim; pCandidate++) {
        if (pCandidate->Format == D3DFMT_UNKNOWN)
            continue;
        if (pDevice && FAILED(pD3D->CheckDeviceFormat(Caps.AdapterOrdinal, Caps.DeviceType, Mode.Format, Usage, Type, pCandidate->Format)))
            continue;
        if (pInfo->Format == pCandidate->Format) {
            pBest = pCandidate;
            break;
        }
        if (!pCandidate->bCandidate)
            continue;

        UINT uScore = D3DXScoreFormat(pInfo, pCandidate);

        if (uScore == (UINT) -1 || uScore > uBest || (uScore == uBest && pCandidate->Bits >= pBest->Bits))
            continue;
        uBest = uScore;
        pBest = pCandidate;
    }

    RELEASE(pD3D);
    D3DXDebugMute(FALSE);
    return pBest->Format;
}

/* For the formats that only D3DX itself has: the one of Direct3D that comes nearest */
D3DFORMAT D3DXFindClosestExternalFormat(D3DFORMAT Format)
{
    switch (Format) {
    case D3DFMT_D3DX_L16:           return D3DFMT_L8;
    case D3DFMT_D3DX_A16L16:        return D3DFMT_A8L8;
    case D3DFMT_D3DX_R16G16B16:     return D3DFMT_R8G8B8;
    case D3DFMT_D3DX_A16R16G16B16:  return D3DFMT_A8R8G8B8;
    }
    return Format;
}

/* ---- What is in a file: its size, format and kind */

HRESULT WINAPI D3DXGetImageInfoFromFileA(LPCSTR pSrcFile, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, FALSE)))
        return hr;
    return D3DXGetImageInfoFromFileInMemory(File.m_pData, File.m_cbData, pSrcInfo);
}

HRESULT WINAPI D3DXGetImageInfoFromFileW(LPCWSTR pSrcFile, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, TRUE)))
        return hr;
    return D3DXGetImageInfoFromFileInMemory(File.m_pData, File.m_cbData, pSrcInfo);
}

HRESULT WINAPI D3DXGetImageInfoFromResourceA(HMODULE hSrcModule, LPCSTR pSrcResource, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, FALSE)))
        return hr;
    return D3DXGetImageInfoFromFileInMemory(Resource.m_pData, Resource.m_cbData, pSrcInfo);
}

HRESULT WINAPI D3DXGetImageInfoFromResourceW(HMODULE hSrcModule, LPCWSTR pSrcResource, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, TRUE)))
        return hr;
    return D3DXGetImageInfoFromFileInMemory(Resource.m_pData, Resource.m_cbData, pSrcInfo);
}

/* Size and format of an image in a file, without its pixels. The file lies in memory */
HRESULT WINAPI D3DXGetImageInfoFromFileInMemory(LPCVOID pSrcData, UINT SrcDataSize, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXImage Image;

    if (FAILED(hr = Image.Load(pSrcData, SrcDataSize, pSrcInfo, FALSE)))
        return hr;
    return S_OK;
}

/* ---- Loading into a surface. A rectangle that is NULL means all of the surface or image. Filter: how the size is changed (D3DX_FILTER_). ColorKey: a colour that becomes clear, 0: none */

HRESULT WINAPI D3DXLoadSurfaceFromFileA(LPDIRECT3DSURFACE8 pDestSurface, CONST PALETTEENTRY *pDestPalette, CONST RECT *pDestRect, LPCSTR pSrcFile, CONST RECT *pSrcRect, DWORD Filter,
    D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, FALSE)))
        return hr;
    return D3DXLoadSurfaceFromFileInMemory(pDestSurface, pDestPalette, pDestRect, File.m_pData, File.m_cbData, pSrcRect, Filter, ColorKey, pSrcInfo);
}

HRESULT WINAPI D3DXLoadSurfaceFromFileW(LPDIRECT3DSURFACE8 pDestSurface, CONST PALETTEENTRY *pDestPalette, CONST RECT *pDestRect, LPCWSTR pSrcFile, CONST RECT *pSrcRect, DWORD Filter,
    D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, TRUE)))
        return hr;
    return D3DXLoadSurfaceFromFileInMemory(pDestSurface, pDestPalette, pDestRect, File.m_pData, File.m_cbData, pSrcRect, Filter, ColorKey, pSrcInfo);
}

/* The same for a file that was linked into the program. Of all functions here the game itself calls only this one */
HRESULT WINAPI D3DXLoadSurfaceFromResourceA(LPDIRECT3DSURFACE8 pDestSurface, CONST PALETTEENTRY *pDestPalette, CONST RECT *pDestRect, HMODULE hSrcModule, LPCSTR pSrcResource,
    CONST RECT *pSrcRect, DWORD Filter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, FALSE)))
        return hr;
    return D3DXLoadSurfaceFromFileInMemory(pDestSurface, pDestPalette, pDestRect, Resource.m_pData, Resource.m_cbData, pSrcRect, Filter, ColorKey, pSrcInfo);
}

HRESULT WINAPI D3DXLoadSurfaceFromResourceW(LPDIRECT3DSURFACE8 pDestSurface, CONST PALETTEENTRY *pDestPalette, CONST RECT *pDestRect, HMODULE hSrcModule, LPCWSTR pSrcResource,
    CONST RECT *pSrcRect, DWORD Filter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, TRUE)))
        return hr;
    return D3DXLoadSurfaceFromFileInMemory(pDestSurface, pDestPalette, pDestRect, Resource.m_pData, Resource.m_cbData, pSrcRect, Filter, ColorKey, pSrcInfo);
}

/* A part of an image in a file goes into a part of a surface. The file lies in memory; pSrcInfo gets size and format of the whole image */
HRESULT WINAPI D3DXLoadSurfaceFromFileInMemory(LPDIRECT3DSURFACE8 pDestSurface, CONST PALETTEENTRY *pDestPalette, CONST RECT *pDestRect, LPCVOID pSrcData, UINT SrcDataSize,
    CONST RECT *pSrcRect, DWORD Filter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXImage Image;
    RECT Rect;

    if (!pDestSurface || !pSrcData || !SrcDataSize)
        return D3DERR_INVALIDCALL;

    if (FAILED(hr = Image.Load(pSrcData, SrcDataSize, pSrcInfo, TRUE)))
        return hr;

    if (pSrcRect) {
        Rect = *pSrcRect;
        if (Rect.left < 0 || Rect.right > (LONG) Image.m_Width || Rect.left > Rect.right || Rect.top < 0 || Rect.bottom > (LONG) Image.m_Height || Rect.top > Rect.bottom)
            return D3DERR_INVALIDCALL;
    } else {
        Rect = *(const RECT *) &Image.m_Box;
    }

    if (FAILED(hr = D3DXLoadSurfaceFromMemory(pDestSurface, pDestPalette, pDestRect, Image.m_pData, Image.m_Format, Image.m_RowPitch, Image.m_pPalette, &Rect, Filter, ColorKey)))
        return hr;
    return S_OK;
}

/* A part of a surface goes into a part of another one. If nothing has to be changed, the device is asked to copy it; if it cannot, the processor does it. Both may be the same surface: then a copy is read */
HRESULT WINAPI D3DXLoadSurfaceFromSurface(LPDIRECT3DSURFACE8 pDestSurface, CONST PALETTEENTRY *pDestPalette, CONST RECT *pDestRect, LPDIRECT3DSURFACE8 pSrcSurface, CONST PALETTEENTRY *pSrcPalette,
    CONST RECT *pSrcRect, DWORD Filter, D3DCOLOR ColorKey)
{
    HRESULT hr;
    CD3DXLockSurface Lock;
    D3DX_BLT Src;

    if (!pDestSurface)
        return D3DERR_INVALIDCALL;
    if (!pSrcSurface)
        return D3DERR_INVALIDCALL;

    if ((Filter & 0xffff) != D3DX_FILTER_BOX && !ColorKey &&
        (pDestPalette == pSrcPalette || (pDestPalette && pSrcPalette && !memcmp(pDestPalette, pSrcPalette, 256 * sizeof(PALETTEENTRY))))) {
        D3DSURFACE_DESC Desc;
        RECT DestRect, SrcRect;

        if (pDestRect) {
            DestRect = *pDestRect;
        } else {
            pDestSurface->GetDesc(&Desc);
            DestRect.left = 0;
            DestRect.top = 0;
            DestRect.right = Desc.Width;
            DestRect.bottom = Desc.Height;
        }
        if (pSrcRect) {
            SrcRect = *pSrcRect;
        } else {
            pSrcSurface->GetDesc(&Desc);
            SrcRect.left = 0;
            SrcRect.top = 0;
            SrcRect.right = Desc.Width;
            SrcRect.bottom = Desc.Height;
        }

        if (DestRect.right - DestRect.left == SrcRect.right - SrcRect.left && DestRect.bottom - DestRect.top == SrcRect.bottom - SrcRect.top) {
            IDirect3DDevice8 *pDevice;

            pSrcSurface->GetDevice(&pDevice);
            D3DXDebugMute(TRUE);
            hr = pDevice->CopyRects(pSrcSurface, &SrcRect, 1, pDestSurface, (const POINT *) &DestRect);
            D3DXDebugMute(FALSE);
            pDevice->Release();
            if (SUCCEEDED(hr))
                return S_OK;
        }
    }

    DWORD dwLock = LOCK_READONLY;

    if (pDestSurface == pSrcSurface)
        dwLock |= LOCK_COPY;
    if (FAILED(hr = Lock.Lock(&Src, pSrcSurface, pSrcPalette, pSrcRect, 0, dwLock)))
        return hr;
    if (FAILED(hr = D3DXLoadSurfaceFromMemory(pDestSurface, pDestPalette, pDestRect, Src.pData, Src.Format, Src.RowPitch, pSrcPalette, (const RECT *) &Src.Box, Filter, ColorKey)))
        return hr;
    return S_OK;
}

/* A part of an image in memory goes into a part of a surface, whatever format and size the two have. pSrcRect must be given. The destructor of Lock writes the pixels back */
HRESULT WINAPI D3DXLoadSurfaceFromMemory(LPDIRECT3DSURFACE8 pDestSurface, CONST PALETTEENTRY *pDestPalette, CONST RECT *pDestRect, LPCVOID pSrcMemory, D3DFORMAT SrcFormat, UINT SrcPitch,
    CONST PALETTEENTRY *pSrcPalette, CONST RECT *pSrcRect, DWORD Filter, D3DCOLOR ColorKey)
{
    HRESULT hr;
    CD3DXBlt Blt;
    CD3DXLockSurface Lock;
    D3DX_BLT Dst, Src;

    if (!pDestSurface)
        return D3DERR_INVALIDCALL;
    if (!pSrcMemory)
        return D3DERR_INVALIDCALL;
    if (!pSrcRect)
        return D3DERR_INVALIDCALL;
    if (Filter == D3DX_DEFAULT)
        Filter = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;

    if (FAILED(hr = Lock.Lock(&Dst, pDestSurface, pDestPalette, pDestRect, 0, 0)))
        return hr;

    Src.pData = (void *) pSrcMemory;
    Src.Format = SrcFormat;
    Src.RowPitch = SrcPitch;
    Src.SlicePitch = 0;
    *(RECT *) &Src.Whole = *pSrcRect;
    Src.Whole.Front = 0;
    Src.Whole.Back = 1;
    Src.Box = Src.Whole;
    Src.ColorKey = ColorKey;
    Src.pPalette = pSrcPalette;

    if (FAILED(hr = Blt.Blt(&Dst, &Src, Filter)))
        return hr;
    return S_OK;
}

/* Writes a surface into a file. Of the kinds of file only BMP, DIB and DDS can be written (CD3DXImage::Save) */
static HRESULT SaveSurfaceToFile(LPCVOID pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, IDirect3DSurface8 *pSrc, CONST PALETTEENTRY *pSrcPalette, CONST RECT *pSrcRect, BOOL bUnicode)
{
    HRESULT hr;
    CD3DXImage Image;
    CD3DXLockSurface Lock;
    D3DX_BLT Blt;

    if (!pDestFile)
        return D3DERR_INVALIDCALL;
    if (!pSrc)
        return D3DERR_INVALIDCALL;
    if (FAILED(hr = Lock.Lock(&Blt, pSrc, pSrcPalette, pSrcRect, 0, LOCK_READONLY)))
        return hr;
    if (FAILED(hr = Image.Initialize(&Blt)))
        return hr;
    if (FAILED(hr = Image.Save(pDestFile, DestFormat, bUnicode)))
        return hr;
    return S_OK;
}

HRESULT WINAPI D3DXSaveSurfaceToFileA(LPCSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, LPDIRECT3DSURFACE8 pSrcSurface, CONST PALETTEENTRY *pSrcPalette, CONST RECT *pSrcRect)
{
    return SaveSurfaceToFile(pDestFile, DestFormat, pSrcSurface, pSrcPalette, pSrcRect, FALSE);
}

HRESULT WINAPI D3DXSaveSurfaceToFileW(LPCWSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, LPDIRECT3DSURFACE8 pSrcSurface, CONST PALETTEENTRY *pSrcPalette, CONST RECT *pSrcRect)
{
    return SaveSurfaceToFile(pDestFile, DestFormat, pSrcSurface, pSrcPalette, pSrcRect, TRUE);
}

/* ---- Loading into a volume: the same with boxes in place of rectangles */

HRESULT WINAPI D3DXLoadVolumeFromFileA(LPDIRECT3DVOLUME8 pDestVolume, CONST PALETTEENTRY *pDestPalette, CONST D3DBOX *pDestBox, LPCSTR pSrcFile, CONST D3DBOX *pSrcBox, DWORD Filter,
    D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, FALSE)))
        return hr;
    return D3DXLoadVolumeFromFileInMemory(pDestVolume, pDestPalette, pDestBox, File.m_pData, File.m_cbData, pSrcBox, Filter, ColorKey, pSrcInfo);
}

HRESULT WINAPI D3DXLoadVolumeFromFileW(LPDIRECT3DVOLUME8 pDestVolume, CONST PALETTEENTRY *pDestPalette, CONST D3DBOX *pDestBox, LPCWSTR pSrcFile, CONST D3DBOX *pSrcBox, DWORD Filter,
    D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, TRUE)))
        return hr;
    return D3DXLoadVolumeFromFileInMemory(pDestVolume, pDestPalette, pDestBox, File.m_pData, File.m_cbData, pSrcBox, Filter, ColorKey, pSrcInfo);
}

HRESULT WINAPI D3DXLoadVolumeFromResourceA(LPDIRECT3DVOLUME8 pDestVolume, CONST PALETTEENTRY *pDestPalette, CONST D3DBOX *pDestBox, HMODULE hSrcModule, LPCSTR pSrcResource, CONST D3DBOX *pSrcBox,
    DWORD Filter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, FALSE)))
        return hr;
    return D3DXLoadVolumeFromFileInMemory(pDestVolume, pDestPalette, pDestBox, Resource.m_pData, Resource.m_cbData, pSrcBox, Filter, ColorKey, pSrcInfo);
}

HRESULT WINAPI D3DXLoadVolumeFromResourceW(LPDIRECT3DVOLUME8 pDestVolume, CONST PALETTEENTRY *pDestPalette, CONST D3DBOX *pDestBox, HMODULE hSrcModule, LPCWSTR pSrcResource, CONST D3DBOX *pSrcBox,
    DWORD Filter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, TRUE)))
        return hr;
    return D3DXLoadVolumeFromFileInMemory(pDestVolume, pDestPalette, pDestBox, Resource.m_pData, Resource.m_cbData, pSrcBox, Filter, ColorKey, pSrcInfo);
}

/* A part of a volume in a file goes into a part of a Direct3D volume. The file lies in memory */
HRESULT WINAPI D3DXLoadVolumeFromFileInMemory(LPDIRECT3DVOLUME8 pDestVolume, CONST PALETTEENTRY *pDestPalette, CONST D3DBOX *pDestBox, LPCVOID pSrcData, UINT SrcDataSize, CONST D3DBOX *pSrcBox,
    DWORD Filter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo)
{
    HRESULT hr;
    CD3DXImage Image;
    D3DBOX Box;

    if (!pDestVolume || !pSrcData || !SrcDataSize)
        return D3DERR_INVALIDCALL;

    if (FAILED(hr = Image.Load(pSrcData, SrcDataSize, pSrcInfo, TRUE)))
        return hr;

    if (pSrcBox) {
        Box = *pSrcBox;
        if (Box.Right > Image.m_Width || Box.Left > Box.Right || Box.Bottom > Image.m_Height || Box.Top > Box.Bottom || Box.Back > Image.m_Depth || Box.Front > Box.Back)
            return D3DERR_INVALIDCALL;
    } else {
        Box = Image.m_Box;
    }

    if (FAILED(hr = D3DXLoadVolumeFromMemory(pDestVolume, pDestPalette, pDestBox, Image.m_pData, Image.m_Format, Image.m_RowPitch, Image.m_SlicePitch, Image.m_pPalette, &Box, Filter, ColorKey)))
        return hr;
    return S_OK;
}

/* A part of a Direct3D volume goes into a part of another one */
HRESULT WINAPI D3DXLoadVolumeFromVolume(LPDIRECT3DVOLUME8 pDestVolume, CONST PALETTEENTRY *pDestPalette, CONST D3DBOX *pDestBox, LPDIRECT3DVOLUME8 pSrcVolume, CONST PALETTEENTRY *pSrcPalette,
    CONST D3DBOX *pSrcBox, DWORD Filter, D3DCOLOR ColorKey)
{
    HRESULT hr;
    CD3DXLockVolume Lock;
    D3DX_BLT Src;

    if (!pDestVolume)
        return D3DERR_INVALIDCALL;
    if (!pSrcVolume)
        return D3DERR_INVALIDCALL;

    DWORD dwLock = LOCK_READONLY;

    if (pDestVolume == pSrcVolume)
        dwLock |= LOCK_COPY;
    if (FAILED(hr = Lock.Lock(&Src, pSrcVolume, pSrcPalette, pSrcBox, 0, dwLock)))
        return hr;
    if (FAILED(hr = D3DXLoadVolumeFromMemory(pDestVolume, pDestPalette, pDestBox, Src.pData, Src.Format, Src.RowPitch, Src.SlicePitch, pSrcPalette, &Src.Box, Filter, ColorKey)))
        return hr;
    return S_OK;
}

/* A part of a volume in memory goes into a part of a Direct3D volume */
HRESULT WINAPI D3DXLoadVolumeFromMemory(LPDIRECT3DVOLUME8 pDestVolume, CONST PALETTEENTRY *pDestPalette, CONST D3DBOX *pDestBox, LPCVOID pSrcMemory, D3DFORMAT SrcFormat, UINT SrcRowPitch,
    UINT SrcSlicePitch, CONST PALETTEENTRY *pSrcPalette, CONST D3DBOX *pSrcBox, DWORD Filter, D3DCOLOR ColorKey)
{
    HRESULT hr;
    CD3DXBlt Blt;
    CD3DXLockVolume Lock;
    D3DX_BLT Dst, Src;

    if (!pDestVolume)
        return D3DERR_INVALIDCALL;
    if (!pSrcMemory)
        return D3DERR_INVALIDCALL;
    if (!pSrcBox)
        return D3DERR_INVALIDCALL;
    if (Filter == D3DX_DEFAULT)
        Filter = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;

    if (FAILED(hr = Lock.Lock(&Dst, pDestVolume, pDestPalette, pDestBox, 0, 0)))
        return hr;

    Src.pData = (void *) pSrcMemory;
    Src.Format = SrcFormat;
    Src.RowPitch = SrcRowPitch;
    Src.SlicePitch = SrcSlicePitch;
    Src.Whole = *pSrcBox;
    Src.Box = *pSrcBox;
    Src.ColorKey = ColorKey;
    Src.pPalette = pSrcPalette;

    if (FAILED(hr = Blt.Blt(&Dst, &Src, Filter)))
        return hr;
    return S_OK;
}

/* Writes a volume into a file */
static HRESULT SaveVolumeToFile(LPCVOID pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, IDirect3DVolume8 *pSrc, CONST PALETTEENTRY *pSrcPalette, CONST D3DBOX *pSrcBox, BOOL bUnicode)
{
    HRESULT hr;
    CD3DXImage Image;
    CD3DXLockVolume Lock;
    D3DX_BLT Blt;

    if (!pDestFile)
        return D3DERR_INVALIDCALL;
    if (!pSrc)
        return D3DERR_INVALIDCALL;
    if (FAILED(hr = Lock.Lock(&Blt, pSrc, pSrcPalette, pSrcBox, 0, LOCK_READONLY)))
        return hr;
    if (FAILED(hr = Image.Initialize(&Blt)))
        return hr;
    if (FAILED(hr = Image.Save(pDestFile, DestFormat, bUnicode)))
        return hr;
    return S_OK;
}

HRESULT WINAPI D3DXSaveVolumeToFileA(LPCSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, LPDIRECT3DVOLUME8 pSrcVolume, CONST PALETTEENTRY *pSrcPalette, CONST D3DBOX *pSrcBox)
{
    return SaveVolumeToFile(pDestFile, DestFormat, pSrcVolume, pSrcPalette, pSrcBox, FALSE);
}

HRESULT WINAPI D3DXSaveVolumeToFileW(LPCWSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, LPDIRECT3DVOLUME8 pSrcVolume, CONST PALETTEENTRY *pSrcPalette, CONST D3DBOX *pSrcBox)
{
    return SaveVolumeToFile(pDestFile, DestFormat, pSrcVolume, pSrcPalette, pSrcBox, TRUE);
}

/* ---- Making textures */

/* Changes the wishes for a new texture such that the device can fulfil them: the nearest format that it has, sizes within its limits and, if it needs that, powers of two (rounded up), whole blocks for DXT, and no more
 * levels than there can be. D3DX_DEFAULT is a wish too: 256 x 256, or as large as the other side, and all levels. Each pointer to a wish may be NULL. For D3DPOOL_SCRATCH, which the device never uses, nothing of
 * the device is asked */
static HRESULT CheckTextureRequirements(IDirect3DDevice8 *pDevice, UINT *pWidth, UINT *pHeight, UINT *pDepth, UINT *pNumMipLevels, DWORD Usage, D3DFORMAT *pFormat, D3DPOOL Pool, D3DRESOURCETYPE Type)
{
    UINT uWidth, uHeight, uDepth, uMips;
    D3DFORMAT Format;
    D3DCAPS8 Caps;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (Usage == D3DX_DEFAULT)
        Usage = 0;
    if (Usage != (Usage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL | D3DUSAGE_WRITEONLY | D3DUSAGE_DYNAMIC)))
        return D3DERR_INVALIDCALL;
    if (Pool != D3DPOOL_DEFAULT && Pool != D3DPOOL_MANAGED && Pool != D3DPOOL_SYSTEMMEM && Pool != D3DPOOL_SCRATCH)
        return D3DERR_INVALIDCALL;

    /* the format; what the device never sees may have any */
    if (pFormat)
        Format = *pFormat;
    else
        Format = D3DFMT_UNKNOWN;

    if (Pool != D3DPOOL_SCRATCH) {
        Format = D3DXFindClosestDeviceFormat(pDevice, Usage, Type, D3DXGetFormatInfo(Format));
        if (Format == D3DFMT_UNKNOWN)
            return D3DERR_NOTAVAILABLE;
    } else if (Format == D3DFMT_UNKNOWN) {
        Format = D3DFMT_A8R8G8B8;
    }

    /* the size */
    uWidth = pWidth ? *pWidth : D3DX_DEFAULT;
    uHeight = pHeight ? *pHeight : D3DX_DEFAULT;
    uDepth = pDepth ? *pDepth : D3DX_DEFAULT;

    if (uWidth == D3DX_DEFAULT && uHeight == D3DX_DEFAULT)
        uWidth = uHeight = 256;
    else if (uWidth == D3DX_DEFAULT)
        uWidth = uHeight;
    else if (uHeight == D3DX_DEFAULT)
        uHeight = uWidth;

    if (uWidth == 0)
        uWidth = 1;
    if (uHeight == 0)
        uHeight = 1;
    if (Type == D3DRTYPE_CUBETEXTURE)
        uWidth = uHeight = uWidth > uHeight ? uWidth : uHeight;
    if (uDepth == D3DX_DEFAULT || uDepth == 0)
        uDepth = 1;

    if (Pool != D3DPOOL_SCRATCH) {
        pDevice->GetDeviceCaps(&Caps);

        if (Type == D3DRTYPE_VOLUMETEXTURE) {
            if (uDepth > Caps.MaxVolumeExtent)
                uDepth = Caps.MaxVolumeExtent;
            if (uWidth > Caps.MaxVolumeExtent)
                uWidth = Caps.MaxVolumeExtent;
            if (uHeight > Caps.MaxVolumeExtent)
                uHeight = Caps.MaxVolumeExtent;
        } else {
            if (uWidth > Caps.MaxTextureWidth)
                uWidth = Caps.MaxTextureWidth;
            if (uHeight > Caps.MaxTextureHeight)
                uHeight = Caps.MaxTextureHeight;

            if (Type == D3DRTYPE_TEXTURE) {
                if (Caps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
                    Caps.MaxTextureAspectRatio = 1;

                UINT uAspect = Caps.MaxTextureAspectRatio;

                if (uAspect) {
                    if (uWidth > uAspect * uHeight)
                        uWidth = uAspect * uHeight;
                    if (uHeight > uAspect * uWidth)
                        uHeight = uAspect * uWidth;
                }
            }
        }

        DWORD dwCap;

        switch (Type) {
        case D3DRTYPE_TEXTURE:       dwCap = D3DPTEXTURECAPS_POW2; break;
        case D3DRTYPE_VOLUMETEXTURE: dwCap = D3DPTEXTURECAPS_VOLUMEMAP_POW2; break;
        case D3DRTYPE_CUBETEXTURE:   dwCap = D3DPTEXTURECAPS_CUBEMAP_POW2; break;
        }

        if (Caps.TextureCaps & dwCap) {
            UINT uSize;

            for (uSize = uWidth, uWidth = 1; uWidth < uSize; uWidth <<= 1)
                ;
            for (uSize = uHeight, uHeight = 1; uHeight < uSize; uHeight <<= 1)
                ;
            for (uSize = uDepth, uDepth = 1; uDepth < uSize; uDepth <<= 1)
                ;
        }
    }

    if (Format == D3DFMT_DXT1 || Format == D3DFMT_DXT2 || Format == D3DFMT_DXT3 || Format == D3DFMT_DXT4 || Format == D3DFMT_DXT5) {
        uWidth = (uWidth + 3) & ~3;
        uHeight = (uHeight + 3) & ~3;
    }

    /* the number of sizes */
    DWORD dwMipCap;

    switch (Type) {
    case D3DRTYPE_TEXTURE:       dwMipCap = D3DPTEXTURECAPS_MIPMAP; break;
    case D3DRTYPE_VOLUMETEXTURE: dwMipCap = D3DPTEXTURECAPS_MIPVOLUMEMAP; break;
    case D3DRTYPE_CUBETEXTURE:   dwMipCap = D3DPTEXTURECAPS_MIPCUBEMAP; break;
    }

    uMips = pNumMipLevels ? *pNumMipLevels : D3DX_DEFAULT;

    if (Pool != D3DPOOL_SCRATCH &&
        (!(Caps.TextureCaps & dwMipCap) || ((Caps.TextureCaps & D3DPTEXTURECAPS_NONPOW2CONDITIONAL) && (!IS_POW2(uWidth) || !IS_POW2(uHeight) || !IS_POW2(uDepth))))) {
        uMips = 1;
    } else {
        UINT uMipsWidth, uMipsHeight, uMipsDepth, uMax, uSize;

        for (uMipsWidth = 0, uSize = uWidth; uSize; uMipsWidth++)
            uSize >>= 1;
        for (uMipsHeight = 0, uSize = uHeight; uSize; uMipsHeight++)
            uSize >>= 1;
        for (uMipsDepth = 0, uSize = uDepth; uSize; uMipsDepth++)
            uSize >>= 1;

        uMax = uMipsWidth > uMipsHeight ? uMipsWidth : uMipsHeight;
        if (Type == D3DRTYPE_VOLUMETEXTURE && uMipsDepth > uMax)
            uMax = uMipsDepth;

        if (uMips > uMax || uMips == 0)
            uMips = uMax;
    }

    if (pWidth)
        *pWidth = uWidth;
    if (pHeight)
        *pHeight = uHeight;
    if (pDepth)
        *pDepth = uDepth;
    if (pNumMipLevels)
        *pNumMipLevels = uMips;
    if (pFormat)
        *pFormat = Format;
    return S_OK;
}

HRESULT WINAPI D3DXCheckTextureRequirements(LPDIRECT3DDEVICE8 pDevice, UINT *pWidth, UINT *pHeight, UINT *pNumMipLevels, DWORD Usage, D3DFORMAT *pFormat, D3DPOOL Pool)
{
    return CheckTextureRequirements(pDevice, pWidth, pHeight, NULL, pNumMipLevels, Usage, pFormat, Pool, D3DRTYPE_TEXTURE);
}

HRESULT WINAPI D3DXCheckCubeTextureRequirements(LPDIRECT3DDEVICE8 pDevice, UINT *pSize, UINT *pNumMipLevels, DWORD Usage, D3DFORMAT *pFormat, D3DPOOL Pool)
{
    return CheckTextureRequirements(pDevice, pSize, pSize, NULL, pNumMipLevels, Usage, pFormat, Pool, D3DRTYPE_CUBETEXTURE);
}

HRESULT WINAPI D3DXCheckVolumeTextureRequirements(LPDIRECT3DDEVICE8 pDevice, UINT *pWidth, UINT *pHeight, UINT *pDepth, UINT *pNumMipLevels, DWORD Usage, D3DFORMAT *pFormat, D3DPOOL Pool)
{
    return CheckTextureRequirements(pDevice, pWidth, pHeight, pDepth, pNumMipLevels, Usage, pFormat, Pool, D3DRTYPE_VOLUMETEXTURE);
}

/* An empty texture. It may have another size, another format and fewer levels than were asked for: see above */
HRESULT WINAPI D3DXCreateTexture(LPDIRECT3DDEVICE8 pDevice, UINT Width, UINT Height, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, LPDIRECT3DTEXTURE8 *ppTexture)
{
    HRESULT hr;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (!ppTexture)
        return D3DERR_INVALIDCALL;
    if (Usage == D3DX_DEFAULT)
        Usage = 0;

    if (FAILED(hr = D3DXCheckTextureRequirements(pDevice, &Width, &Height, &MipLevels, Usage, &Format, Pool)))
        return hr;
    if (FAILED(hr = pDevice->CreateTexture(Width, Height, MipLevels, Usage, Format, Pool, ppTexture)))
        return hr;
    return S_OK;
}

HRESULT WINAPI D3DXCreateCubeTexture(LPDIRECT3DDEVICE8 pDevice, UINT Size, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    HRESULT hr;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (!ppCubeTexture)
        return D3DERR_INVALIDCALL;
    if (Usage == D3DX_DEFAULT)
        Usage = 0;

    if (FAILED(hr = D3DXCheckCubeTextureRequirements(pDevice, &Size, &MipLevels, Usage, &Format, Pool)))
        return hr;
    if (FAILED(hr = pDevice->CreateCubeTexture(Size, MipLevels, Usage, Format, Pool, ppCubeTexture)))
        return hr;
    return S_OK;
}

HRESULT WINAPI D3DXCreateVolumeTexture(LPDIRECT3DDEVICE8 pDevice, UINT Width, UINT Height, UINT Depth, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    HRESULT hr;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (!ppVolumeTexture)
        return D3DERR_INVALIDCALL;
    if (Usage == D3DX_DEFAULT)
        Usage = 0;

    if (FAILED(hr = D3DXCheckVolumeTextureRequirements(pDevice, &Width, &Height, &Depth, &MipLevels, Usage, &Format, Pool)))
        return hr;
    if (FAILED(hr = pDevice->CreateVolumeTexture(Width, Height, Depth, MipLevels, Usage, Format, Pool, ppVolumeTexture)))
        return hr;
    return S_OK;
}

/* Textures from files: the short forms take everything from the file, the ones with Ex say it all. All end in CreateTextureFromFileInMemoryEx */
HRESULT WINAPI D3DXCreateTextureFromFileA(LPDIRECT3DDEVICE8 pDevice, LPCSTR pSrcFile, LPDIRECT3DTEXTURE8 *ppTexture)
{
    return D3DXCreateTextureFromFileExA(pDevice, pSrcFile, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL, NULL, ppTexture);
}

HRESULT WINAPI D3DXCreateTextureFromFileW(LPDIRECT3DDEVICE8 pDevice, LPCWSTR pSrcFile, LPDIRECT3DTEXTURE8 *ppTexture)
{
    return D3DXCreateTextureFromFileExW(pDevice, pSrcFile, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL, NULL, ppTexture);
}

HRESULT WINAPI D3DXCreateTextureFromResourceA(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCSTR pSrcResource, LPDIRECT3DTEXTURE8 *ppTexture)
{
    return D3DXCreateTextureFromResourceExA(pDevice, hSrcModule, pSrcResource, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL,
        NULL, ppTexture);
}

HRESULT WINAPI D3DXCreateTextureFromResourceW(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCWSTR pSrcResource, LPDIRECT3DTEXTURE8 *ppTexture)
{
    return D3DXCreateTextureFromResourceExW(pDevice, hSrcModule, pSrcResource, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL,
        NULL, ppTexture);
}

HRESULT WINAPI D3DXCreateTextureFromFileExA(LPDIRECT3DDEVICE8 pDevice, LPCSTR pSrcFile, UINT Width, UINT Height, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, DWORD Filter,
    DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DTEXTURE8 *ppTexture)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, FALSE)))
        return hr;
    return D3DXCreateTextureFromFileInMemoryEx(pDevice, File.m_pData, File.m_cbData, Width, Height, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette, ppTexture);
}

HRESULT WINAPI D3DXCreateTextureFromFileExW(LPDIRECT3DDEVICE8 pDevice, LPCWSTR pSrcFile, UINT Width, UINT Height, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, DWORD Filter,
    DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DTEXTURE8 *ppTexture)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, TRUE)))
        return hr;
    return D3DXCreateTextureFromFileInMemoryEx(pDevice, File.m_pData, File.m_cbData, Width, Height, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette, ppTexture);
}

HRESULT WINAPI D3DXCreateTextureFromResourceExA(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCSTR pSrcResource, UINT Width, UINT Height, UINT MipLevels, DWORD Usage, D3DFORMAT Format,
    D3DPOOL Pool, DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DTEXTURE8 *ppTexture)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, FALSE)))
        return hr;
    return D3DXCreateTextureFromFileInMemoryEx(pDevice, Resource.m_pData, Resource.m_cbData, Width, Height, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette,
        ppTexture);
}

HRESULT WINAPI D3DXCreateTextureFromResourceExW(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCWSTR pSrcResource, UINT Width, UINT Height, UINT MipLevels, DWORD Usage, D3DFORMAT Format,
    D3DPOOL Pool, DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DTEXTURE8 *ppTexture)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, TRUE)))
        return hr;
    return D3DXCreateTextureFromFileInMemoryEx(pDevice, Resource.m_pData, Resource.m_cbData, Width, Height, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette,
        ppTexture);
}

HRESULT WINAPI D3DXCreateTextureFromFileInMemory(LPDIRECT3DDEVICE8 pDevice, LPCVOID pSrcData, UINT SrcDataSize, LPDIRECT3DTEXTURE8 *ppTexture)
{
    return CreateTextureFromFileInMemoryEx(pDevice, pSrcData, SrcDataSize, D3DX_DEFAULT, D3DX_DEFAULT, 1, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL,
        NULL, D3DRTYPE_TEXTURE, (IDirect3DBaseTexture8 **) ppTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromFileA(LPDIRECT3DDEVICE8 pDevice, LPCSTR pSrcFile, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    return D3DXCreateCubeTextureFromFileExA(pDevice, pSrcFile, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL, NULL, ppCubeTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromFileW(LPDIRECT3DDEVICE8 pDevice, LPCWSTR pSrcFile, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    return D3DXCreateCubeTextureFromFileExW(pDevice, pSrcFile, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL, NULL, ppCubeTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromResourceA(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCSTR pSrcResource, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    return D3DXCreateCubeTextureFromResourceExA(pDevice, hSrcModule, pSrcResource, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL, NULL,
        ppCubeTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromResourceW(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCWSTR pSrcResource, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    return D3DXCreateCubeTextureFromResourceExW(pDevice, hSrcModule, pSrcResource, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL, NULL,
        ppCubeTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromFileExA(LPDIRECT3DDEVICE8 pDevice, LPCSTR pSrcFile, UINT Size, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, DWORD Filter, DWORD MipFilter,
    D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, FALSE)))
        return hr;
    return D3DXCreateCubeTextureFromFileInMemoryEx(pDevice, File.m_pData, File.m_cbData, Size, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette, ppCubeTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromFileExW(LPDIRECT3DDEVICE8 pDevice, LPCWSTR pSrcFile, UINT Size, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool, DWORD Filter, DWORD MipFilter,
    D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, TRUE)))
        return hr;
    return D3DXCreateCubeTextureFromFileInMemoryEx(pDevice, File.m_pData, File.m_cbData, Size, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette, ppCubeTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromResourceExA(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCSTR pSrcResource, UINT Size, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
    DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, FALSE)))
        return hr;
    return D3DXCreateCubeTextureFromFileInMemoryEx(pDevice, Resource.m_pData, Resource.m_cbData, Size, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette,
        ppCubeTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromResourceExW(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCWSTR pSrcResource, UINT Size, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
    DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, TRUE)))
        return hr;
    return D3DXCreateCubeTextureFromFileInMemoryEx(pDevice, Resource.m_pData, Resource.m_cbData, Size, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette,
        ppCubeTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemory(LPDIRECT3DDEVICE8 pDevice, LPCVOID pSrcData, UINT SrcDataSize, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    return CreateTextureFromFileInMemoryEx(pDevice, pSrcData, SrcDataSize, D3DX_DEFAULT, D3DX_DEFAULT, 1, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL,
        NULL, D3DRTYPE_CUBETEXTURE, (IDirect3DBaseTexture8 **) ppCubeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromFileA(LPDIRECT3DDEVICE8 pDevice, LPCSTR pSrcFile, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    return D3DXCreateVolumeTextureFromFileExA(pDevice, pSrcFile, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL,
        NULL, ppVolumeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromFileW(LPDIRECT3DDEVICE8 pDevice, LPCWSTR pSrcFile, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    return D3DXCreateVolumeTextureFromFileExW(pDevice, pSrcFile, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT, 0, NULL,
        NULL, ppVolumeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromResourceA(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCSTR pSrcResource, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    return D3DXCreateVolumeTextureFromResourceExA(pDevice, hSrcModule, pSrcResource, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT,
        D3DX_DEFAULT, 0, NULL, NULL, ppVolumeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromResourceW(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCWSTR pSrcResource, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    return D3DXCreateVolumeTextureFromResourceExW(pDevice, hSrcModule, pSrcResource, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT,
        D3DX_DEFAULT, 0, NULL, NULL, ppVolumeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromFileExA(LPDIRECT3DDEVICE8 pDevice, LPCSTR pSrcFile, UINT Width, UINT Height, UINT Depth, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
    DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, FALSE)))
        return hr;
    return D3DXCreateVolumeTextureFromFileInMemoryEx(pDevice, File.m_pData, File.m_cbData, Width, Height, Depth, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette,
        ppVolumeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromFileExW(LPDIRECT3DDEVICE8 pDevice, LPCWSTR pSrcFile, UINT Width, UINT Height, UINT Depth, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
    DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    HRESULT hr;
    CD3DXFile File;

    if (FAILED(hr = File.Open(pSrcFile, TRUE)))
        return hr;
    return D3DXCreateVolumeTextureFromFileInMemoryEx(pDevice, File.m_pData, File.m_cbData, Width, Height, Depth, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette,
        ppVolumeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromResourceExA(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCSTR pSrcResource, UINT Width, UINT Height, UINT Depth, UINT MipLevels, DWORD Usage,
    D3DFORMAT Format, D3DPOOL Pool, DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, FALSE)))
        return hr;
    return D3DXCreateVolumeTextureFromFileInMemoryEx(pDevice, Resource.m_pData, Resource.m_cbData, Width, Height, Depth, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo,
        pPalette, ppVolumeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromResourceExW(LPDIRECT3DDEVICE8 pDevice, HMODULE hSrcModule, LPCWSTR pSrcResource, UINT Width, UINT Height, UINT Depth, UINT MipLevels, DWORD Usage,
    D3DFORMAT Format, D3DPOOL Pool, DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    HRESULT hr;
    CD3DXResource Resource;

    if (FAILED(hr = Resource.Open(hSrcModule, pSrcResource, TRUE, TRUE)))
        return hr;
    return D3DXCreateVolumeTextureFromFileInMemoryEx(pDevice, Resource.m_pData, Resource.m_cbData, Width, Height, Depth, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo,
        pPalette, ppVolumeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromFileInMemory(LPDIRECT3DDEVICE8 pDevice, LPCVOID pSrcData, UINT SrcDataSize, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    return CreateTextureFromFileInMemoryEx(pDevice, pSrcData, SrcDataSize, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, D3DX_DEFAULT, 0, D3DFMT_UNKNOWN, D3DPOOL_MANAGED, D3DX_DEFAULT, D3DX_DEFAULT,
        0, NULL, NULL, D3DRTYPE_VOLUMETEXTURE, (IDirect3DBaseTexture8 **) ppVolumeTexture);
}

/* Makes a texture of any kind from a file in memory. Type may be (D3DRESOURCETYPE) -1: what the file is. As in the file: Width, Height or Depth D3DX_DEFAULT, Format D3DFMT_UNKNOWN.
 * MipLevels D3DX_DEFAULT: as many as there can be; Filter D3DX_DEFAULT: the triangle filter, MipFilter D3DX_DEFAULT: the box filter.
 * The steps: read the file, settle the format, make the texture (and a second one in ordinary memory if the first is in the card's), load each level that the file has, make the others, copy.
 * pPalette gets the palette; if it is NULL, an image with a palette becomes one with colours */
static HRESULT CreateTextureFromFileInMemoryEx(IDirect3DDevice8 *pDevice, LPCVOID pSrcData, UINT SrcDataSize, UINT Width, UINT Height, UINT Depth, UINT MipLevels, DWORD Usage, D3DFORMAT Format,
    D3DPOOL Pool, DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, D3DRESOURCETYPE Type, IDirect3DBaseTexture8 **ppTexture)
{
    HRESULT hr;
    CD3DXImage Image;
    D3DXIMAGE_INFO Info;
    IDirect3DVolume8 *pVolume = NULL;
    IDirect3DSurface8 *pSurface = NULL;
    IDirect3DBaseTexture8 *pResult = NULL;
    IDirect3DBaseTexture8 *pStaging = NULL;     /* a texture in the device's own memory cannot be locked; it is filled from this one, in ordinary memory */
    IDirect3DBaseTexture8 *pTexture;            /* one of the two: the one that is written */
    PALETTEENTRY Palette[256];
    CD3DXImage *pFace, *pMip;
    UINT uFaces, uMips, uFace, uLevel, i;
    BOOL bFilterMips, bStaging;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (!pSrcData)
        return D3DERR_INVALIDCALL;
    if (!SrcDataSize)
        return D3DERR_INVALIDCALL;
    if (!ppTexture)
        return D3DERR_INVALIDCALL;
    if (!pSrcInfo && Type == (D3DRESOURCETYPE) -1)
        pSrcInfo = &Info;

    if (FAILED(hr = Image.Load(pSrcData, SrcDataSize, pSrcInfo, TRUE)))
        return hr;

    /* what the file has */
    if (Type == (D3DRESOURCETYPE) -1)
        Type = pSrcInfo->ResourceType;

    uMips = 1;
    for (pMip = Image.m_pNextMip; pMip; pMip = pMip->m_pNextMip)
        uMips++;

    uFaces = 1;
    if (Type == D3DRTYPE_CUBETEXTURE) {
        for (pFace = Image.m_pNextFace; pFace; pFace = pFace->m_pNextFace)
            uFaces++;
        if (uFaces != 6)
            return E_FAIL;
    }

    /* what was asked for */
    if (Width == 0 || Width == D3DX_DEFAULT)
        Width = Image.m_Width;
    if (Height == 0 || Height == D3DX_DEFAULT)
        Height = Image.m_Height;
    if (Depth == 0 || Depth == D3DX_DEFAULT)
        Depth = Image.m_Depth;
    if (Filter == D3DX_DEFAULT)
        Filter = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;
    if (MipFilter == D3DX_DEFAULT)
        MipFilter = D3DX_FILTER_BOX;
    if (Type == D3DRTYPE_CUBETEXTURE) {
        Filter |= D3DX_FILTER_MIRROR;
        MipFilter |= D3DX_FILTER_MIRROR;
    }

    /* The levels that the file does not have: TRUE: D3DXFilterTexture makes them out of the texture's last one; FALSE: each is loaded from the file's last one.
     * (The first test looks at Filter, the other two at MipFilter: so in the library) */
    bFilterMips = (Filter & 0xff) == D3DX_FILTER_NONE || (MipFilter & 0xff) == D3DX_FILTER_POINT || (MipFilter & 0xff) == D3DX_FILTER_BOX;

    if (Format == D3DFMT_UNKNOWN) {
        D3DFORMAT SrcFormat = Image.m_Format;

        /* a colour that becomes clear needs a format with alpha */
        if (ColorKey) {
            const D3DXFORMAT_INFO *pInfo = D3DXGetFormatInfo(SrcFormat);

            if ((pInfo->Kind == KIND_RGB || pInfo->Kind == KIND_PALETTE || pInfo->Kind == KIND_LUMINANCE) && pInfo->AlphaBits == 0) {
                D3DXFORMAT_INFO WithAlpha = *pInfo;

                WithAlpha.Format = D3DFMT_UNKNOWN;
                WithAlpha.AlphaBits = 1;
                SrcFormat = D3DXFindClosestDeviceFormat(NULL, Usage, Type, &WithAlpha);
                if (SrcFormat == D3DFMT_UNKNOWN)
                    SrcFormat = Image.m_Format;
            }
        }

        Format = D3DXFindClosestExternalFormat(SrcFormat);
        if (Pool != D3DPOOL_SCRATCH && Format == D3DFMT_R8G8B8)
            Format = D3DFMT_X8R8G8B8;
    }

    if (Image.m_pPalette) {
        /* with a palette the clear colour is taken out here; the palette has red and blue the other way round */
        DWORD dwKey = ((ColorKey >> 16) & 0xff) | ((ColorKey & 0xff) << 16) | (ColorKey & 0xff00ff00);

        for (i = 0; i < 256; i++) {
            if (((DWORD *) Image.m_pPalette)[i] == dwKey)
                ((DWORD *) Palette)[i] = 0;
            else
                ((DWORD *) Palette)[i] = ((DWORD *) Image.m_pPalette)[i];
        }
        ColorKey = 0;
    } else {
        memset(Palette, 0xff, sizeof(Palette));
    }

    if (pPalette) {
        memcpy(pPalette, Palette, sizeof(Palette));
    } else if (Format == D3DFMT_A8P8) {
        Format = D3DFMT_A8R8G8B8;               /* nobody takes the palette, so there cannot be one */
    } else if (Format == D3DFMT_P8) {
        Format = D3DFMT_X8R8G8B8;
        for (i = 0; i < 256; i++) {
            if (Palette[i].peFlags != 0xff) {
                Format = D3DFMT_A8R8G8B8;
                break;
            }
        }
    }

    bStaging = Pool == D3DPOOL_DEFAULT && !(Usage & D3DUSAGE_DYNAMIC);

    if (FAILED(hr = CheckTextureRequirements(pDevice, &Width, &Height, &Depth, &MipLevels, Usage, &Format, Pool, Type)))
        goto Done;

    switch (Type) {
    case D3DRTYPE_TEXTURE:
        hr = pDevice->CreateTexture(Width, Height, MipLevels, Usage, Format, Pool, (IDirect3DTexture8 **) &pResult);
        break;
    case D3DRTYPE_VOLUMETEXTURE:
        hr = pDevice->CreateVolumeTexture(Width, Height, Depth, MipLevels, Usage, Format, Pool, (IDirect3DVolumeTexture8 **) &pResult);
        break;
    case D3DRTYPE_CUBETEXTURE:
        hr = pDevice->CreateCubeTexture(Width, MipLevels, Usage, Format, Pool, (IDirect3DCubeTexture8 **) &pResult);
        break;
    }
    if (FAILED(hr))
        goto Done;

    if (bStaging) {
        switch (Type) {
        case D3DRTYPE_TEXTURE:
            hr = pDevice->CreateTexture(Width, Height, MipLevels, 0, Format, D3DPOOL_SYSTEMMEM, (IDirect3DTexture8 **) &pStaging);
            break;
        case D3DRTYPE_VOLUMETEXTURE:
            hr = pDevice->CreateVolumeTexture(Width, Height, Depth, MipLevels, 0, Format, D3DPOOL_SYSTEMMEM, (IDirect3DVolumeTexture8 **) &pStaging);
            break;
        case D3DRTYPE_CUBETEXTURE:
            hr = pDevice->CreateCubeTexture(Width, MipLevels, 0, Format, D3DPOOL_SYSTEMMEM, (IDirect3DCubeTexture8 **) &pStaging);
            break;
        }
        if (FAILED(hr))
            goto Done;
        pTexture = pStaging;
    } else {
        pTexture = pResult;
    }

    /* load the levels that the file has */
    pFace = &Image;
    for (uFace = 0; uFace < uFaces; uFace++) {
        pMip = pFace;

        uLevel = 0;
        while (uLevel < uMips && uLevel < MipLevels) {
            switch (Type) {
            case D3DRTYPE_TEXTURE:
                hr = ((IDirect3DTexture8 *) pTexture)->GetSurfaceLevel(uLevel, &pSurface);
                break;
            case D3DRTYPE_VOLUMETEXTURE:
                hr = ((IDirect3DVolumeTexture8 *) pTexture)->GetVolumeLevel(uLevel, &pVolume);
                break;
            case D3DRTYPE_CUBETEXTURE:
                hr = ((IDirect3DCubeTexture8 *) pTexture)->GetCubeMapSurface((D3DCUBEMAP_FACES) uFace, uLevel, &pSurface);
                break;
            }
            if (FAILED(hr))
                goto Done;

            switch (Type) {
            case D3DRTYPE_TEXTURE:
            case D3DRTYPE_CUBETEXTURE:
                hr = D3DXLoadSurfaceFromMemory(pSurface, pPalette, NULL, pMip->m_pData, pMip->m_Format, pMip->m_RowPitch, Palette, (const RECT *) &pMip->m_Box, Filter, ColorKey);
                break;
            case D3DRTYPE_VOLUMETEXTURE:
                hr = D3DXLoadVolumeFromMemory(pVolume, pPalette, NULL, pMip->m_pData, pMip->m_Format, pMip->m_RowPitch, pMip->m_SlicePitch, Palette, &pMip->m_Box, Filter, ColorKey);
                break;
            }
            if (FAILED(hr))
                goto Done;
            RELEASE(pVolume);
            RELEASE(pSurface);

            uLevel++;
            if (uLevel < uMips)
                pMip = pMip->m_pNextMip;
        }

        if (!bFilterMips) {
            for (; uLevel < MipLevels; uLevel++) {
                switch (Type) {
                case D3DRTYPE_TEXTURE:
                    hr = ((IDirect3DTexture8 *) pTexture)->GetSurfaceLevel(uLevel, &pSurface);
                    break;
                case D3DRTYPE_VOLUMETEXTURE:
                    hr = ((IDirect3DVolumeTexture8 *) pTexture)->GetVolumeLevel(uLevel, &pVolume);
                    break;
                case D3DRTYPE_CUBETEXTURE:
                    hr = ((IDirect3DCubeTexture8 *) pTexture)->GetCubeMapSurface((D3DCUBEMAP_FACES) uFace, uLevel, &pSurface);
                    break;
                }
                if (FAILED(hr))
                    goto Done;

                switch (Type) {
                case D3DRTYPE_TEXTURE:
                case D3DRTYPE_CUBETEXTURE:
                    hr = D3DXLoadSurfaceFromMemory(pSurface, pPalette, NULL, pMip->m_pData, pMip->m_Format, pMip->m_RowPitch, Palette, (const RECT *) &pMip->m_Box, Filter, ColorKey);
                    break;
                case D3DRTYPE_VOLUMETEXTURE:
                    hr = D3DXLoadVolumeFromMemory(pVolume, pPalette, NULL, pMip->m_pData, pMip->m_Format, pMip->m_RowPitch, pMip->m_SlicePitch, Palette, &pMip->m_Box, Filter, ColorKey);
                    break;
                }
                if (FAILED(hr))
                    goto Done;
                RELEASE(pVolume);
                RELEASE(pSurface);
            }
        }
        pFace = pFace->m_pNextFace;
    }

    if (bFilterMips && uMips < MipLevels) {
        if (FAILED(hr = D3DXFilterTexture(pTexture, Palette, uMips - 1, MipFilter)))
            goto Done;
    }
    if (bStaging) {
        if (FAILED(hr = pDevice->UpdateTexture(pStaging, pResult)))
            goto Done;
    }

    *ppTexture = pResult;
    pResult = NULL;
    hr = S_OK;

Done:
    RELEASE(pVolume);
    RELEASE(pSurface);
    RELEASE(pResult);
    RELEASE(pStaging);
    return hr;
}

HRESULT WINAPI D3DXCreateTextureFromFileInMemoryEx(LPDIRECT3DDEVICE8 pDevice, LPCVOID pSrcData, UINT SrcDataSize, UINT Width, UINT Height, UINT MipLevels, DWORD Usage, D3DFORMAT Format,
    D3DPOOL Pool, DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DTEXTURE8 *ppTexture)
{
    return CreateTextureFromFileInMemoryEx(pDevice, pSrcData, SrcDataSize, Width, Height, 1, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette, D3DRTYPE_TEXTURE,
        (IDirect3DBaseTexture8 **) ppTexture);
}

HRESULT WINAPI D3DXCreateCubeTextureFromFileInMemoryEx(LPDIRECT3DDEVICE8 pDevice, LPCVOID pSrcData, UINT SrcDataSize, UINT Size, UINT MipLevels, DWORD Usage, D3DFORMAT Format, D3DPOOL Pool,
    DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DCUBETEXTURE8 *ppCubeTexture)
{
    return CreateTextureFromFileInMemoryEx(pDevice, pSrcData, SrcDataSize, Size, Size, 1, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette, D3DRTYPE_CUBETEXTURE,
        (IDirect3DBaseTexture8 **) ppCubeTexture);
}

HRESULT WINAPI D3DXCreateVolumeTextureFromFileInMemoryEx(LPDIRECT3DDEVICE8 pDevice, LPCVOID pSrcData, UINT SrcDataSize, UINT Width, UINT Height, UINT Depth, UINT MipLevels, DWORD Usage,
    D3DFORMAT Format, D3DPOOL Pool, DWORD Filter, DWORD MipFilter, D3DCOLOR ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, LPDIRECT3DVOLUMETEXTURE8 *ppVolumeTexture)
{
    return CreateTextureFromFileInMemoryEx(pDevice, pSrcData, SrcDataSize, Width, Height, Depth, MipLevels, Usage, Format, Pool, Filter, MipFilter, ColorKey, pSrcInfo, pPalette,
        D3DRTYPE_VOLUMETEXTURE, (IDirect3DBaseTexture8 **) ppVolumeTexture);
}

/* Writes a texture into a file; a DDS file gets its smaller sizes and all faces too, the others the first image only */
static HRESULT SaveTextureToFile(LPCVOID pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, IDirect3DBaseTexture8 *pSrcTexture, CONST PALETTEENTRY *pSrcPalette, BOOL bUnicode)
{
    HRESULT hr;
    CD3DXImage Image;

    if (!pDestFile)
        return D3DERR_INVALIDCALL;
    if (!pSrcTexture)
        return D3DERR_INVALIDCALL;

    IDirect3DTexture8 *pTexture;
    IDirect3DVolumeTexture8 *pVolumeTexture;
    IDirect3DCubeTexture8 *pCubeTexture;
    D3DRESOURCETYPE Type = pSrcTexture->GetType();

    switch (Type) {
    case D3DRTYPE_TEXTURE:       pTexture = (IDirect3DTexture8 *) pSrcTexture; break;
    case D3DRTYPE_VOLUMETEXTURE: pVolumeTexture = (IDirect3DVolumeTexture8 *) pSrcTexture; break;
    case D3DRTYPE_CUBETEXTURE:   pCubeTexture = (IDirect3DCubeTexture8 *) pSrcTexture; break;
    default:
        return D3DERR_INVALIDCALL;
    }

    UINT uFaces, uLevels;

    if (DestFormat == D3DXIFF_DDS) {
        uFaces = Type == D3DRTYPE_CUBETEXTURE ? 6 : 1;
        uLevels = pSrcTexture->GetLevelCount();
    } else {
        uFaces = 1;
        uLevels = 1;
    }

    /* all of them stay locked until the file is written */
    UINT uImages = uLevels * uFaces;
    IDirect3DSurface8 **ppSurfaces = NULL;
    IDirect3DVolume8 **ppVolumes = NULL;
    CD3DXLockSurface *pSurfaceLocks = NULL;
    CD3DXLockVolume *pVolumeLocks = NULL;
    CD3DXImage *pFace, *pMip;
    UINT uFace, uLevel, i;
    D3DX_BLT Blt;

    switch (Type) {
    case D3DRTYPE_TEXTURE:
    case D3DRTYPE_CUBETEXTURE:
        if (!(pSurfaceLocks = new CD3DXLockSurface[uImages]))
            goto OutOfMemory;
        if (!(ppSurfaces = new IDirect3DSurface8 *[uImages]))
            goto OutOfMemory;
        memset(ppSurfaces, 0, uImages * sizeof(IDirect3DSurface8 *));
        break;

    case D3DRTYPE_VOLUMETEXTURE:
        if (!(pVolumeLocks = new CD3DXLockVolume[uImages]))
            goto OutOfMemory;
        if (!(ppVolumes = new IDirect3DVolume8 *[uImages]))
            goto OutOfMemory;
        memset(ppVolumes, 0, uImages * sizeof(IDirect3DVolume8 *));
        break;
    }

    pFace = &Image;
    for (uFace = 0; uFace < uFaces; uFace++) {
        if (uFace) {
            CD3DXImage *pNew = new CD3DXImage;

            if (!pNew)
                goto OutOfMemory;
            pFace->m_pNextFace = pNew;
            pFace = pNew;
        }

        pMip = pFace;
        for (uLevel = 0; uLevel < uLevels; uLevel++) {
            if (uLevel) {
                CD3DXImage *pNew = new CD3DXImage;

                if (!pNew)
                    goto OutOfMemory;
                pMip->m_pNextMip = pNew;
                pMip = pNew;
            }

            i = uFace * uLevels + uLevel;
            switch (Type) {
            case D3DRTYPE_TEXTURE:
                hr = pTexture->GetSurfaceLevel(uLevel, &ppSurfaces[i]);
                break;
            case D3DRTYPE_VOLUMETEXTURE:
                hr = pVolumeTexture->GetVolumeLevel(uLevel, &ppVolumes[i]);
                break;
            case D3DRTYPE_CUBETEXTURE:
                hr = pCubeTexture->GetCubeMapSurface((D3DCUBEMAP_FACES) uFace, uLevel, &ppSurfaces[i]);
                break;
            }
            if (FAILED(hr))
                goto Done;

            switch (Type) {
            case D3DRTYPE_TEXTURE:
            case D3DRTYPE_CUBETEXTURE:
                hr = pSurfaceLocks[i].Lock(&Blt, ppSurfaces[i], pSrcPalette, NULL, 0, LOCK_READONLY);
                break;
            case D3DRTYPE_VOLUMETEXTURE:
                hr = pVolumeLocks[i].Lock(&Blt, ppVolumes[i], pSrcPalette, NULL, 0, LOCK_READONLY);
                break;
            }
            if (FAILED(hr))
                goto Done;
            if (FAILED(hr = pMip->Initialize(&Blt)))
                goto Done;
        }
    }

    if (FAILED(hr = Image.Save(pDestFile, DestFormat, bUnicode)))
        goto Done;
    hr = S_OK;
    goto Done;

OutOfMemory:
    hr = E_OUTOFMEMORY;

Done:
    delete[] pSurfaceLocks;
    delete[] pVolumeLocks;
    if (ppSurfaces) {
        for (i = 0; i < uImages; i++)
            RELEASE(ppSurfaces[i]);
        delete[] ppSurfaces;
    }
    if (ppVolumes) {
        for (i = 0; i < uImages; i++)
            RELEASE(ppVolumes[i]);
        delete[] ppVolumes;
    }
    return hr;
}

HRESULT WINAPI D3DXSaveTextureToFileA(LPCSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, LPDIRECT3DBASETEXTURE8 pSrcTexture, CONST PALETTEENTRY *pSrcPalette)
{
    return SaveTextureToFile(pDestFile, DestFormat, pSrcTexture, pSrcPalette, FALSE);
}

HRESULT WINAPI D3DXSaveTextureToFileW(LPCWSTR pDestFile, D3DXIMAGE_FILEFORMAT DestFormat, LPDIRECT3DBASETEXTURE8 pSrcTexture, CONST PALETTEENTRY *pSrcPalette)
{
    return SaveTextureToFile(pDestFile, DestFormat, pSrcTexture, pSrcPalette, TRUE);
}

/* Makes the smaller levels of a texture from the one at SrcLevel (D3DX_DEFAULT: 0). MipFilter D3DX_DEFAULT: the box filter if all sides are powers of two, else the triangle filter */
HRESULT WINAPI D3DXFilterTexture(LPDIRECT3DBASETEXTURE8 pBaseTexture, CONST PALETTEENTRY *pPalette, UINT SrcLevel, DWORD MipFilter)
{
    HRESULT hr;

    if (!pBaseTexture)
        return D3DERR_INVALIDCALL;

    IDirect3DTexture8 *pTexture;
    IDirect3DVolumeTexture8 *pVolumeTexture;
    IDirect3DCubeTexture8 *pCubeTexture;
    D3DRESOURCETYPE Type = pBaseTexture->GetType();

    switch (Type) {
    case D3DRTYPE_TEXTURE:       pTexture = (IDirect3DTexture8 *) pBaseTexture; break;
    case D3DRTYPE_VOLUMETEXTURE: pVolumeTexture = (IDirect3DVolumeTexture8 *) pBaseTexture; break;
    case D3DRTYPE_CUBETEXTURE:   pCubeTexture = (IDirect3DCubeTexture8 *) pBaseTexture; break;
    default:
        return D3DERR_INVALIDCALL;
    }

    if (MipFilter == D3DX_DEFAULT) {
        D3DSURFACE_DESC Desc;
        D3DVOLUME_DESC VolumeDesc;
        BOOL bPow2;

        switch (Type) {
        case D3DRTYPE_TEXTURE:
            pTexture->GetLevelDesc(0, &Desc);
            bPow2 = IS_POW2(Desc.Width) && IS_POW2(Desc.Height);
            break;
        case D3DRTYPE_VOLUMETEXTURE:
            pVolumeTexture->GetLevelDesc(0, &VolumeDesc);
            bPow2 = IS_POW2(VolumeDesc.Width) && IS_POW2(VolumeDesc.Height) && IS_POW2(VolumeDesc.Depth);
            break;
        case D3DRTYPE_CUBETEXTURE:
            pCubeTexture->GetLevelDesc(0, &Desc);
            bPow2 = IS_POW2(Desc.Width) && IS_POW2(Desc.Height);
            break;
        }

        if (bPow2)
            MipFilter = D3DX_FILTER_BOX;
        else
            MipFilter = D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;
    }
    if (Type == D3DRTYPE_CUBETEXTURE)
        MipFilter |= D3DX_FILTER_MIRROR;

    UINT uLevels = pBaseTexture->GetLevelCount();

    if (SrcLevel == D3DX_DEFAULT)
        SrcLevel = 0;
    if (SrcLevel >= uLevels)
        return D3DERR_INVALIDCALL;

    IDirect3DSurface8 *pSrcSurface = NULL;
    IDirect3DVolume8 *pSrcVolume = NULL;
    IDirect3DSurface8 *pDstSurface = NULL;
    IDirect3DVolume8 *pDstVolume = NULL;
    UINT uFaces = Type == D3DRTYPE_CUBETEXTURE ? 6 : 1;
    BOOL bFromLast = (MipFilter & 0xff) == D3DX_FILTER_POINT || (MipFilter & 0xff) == D3DX_FILTER_BOX;      /* each size from the one before, or all from the first */

    for (UINT uFace = 0; uFace < uFaces; uFace++) {
        switch (Type) {
        case D3DRTYPE_TEXTURE:
            hr = pTexture->GetSurfaceLevel(SrcLevel, &pSrcSurface);
            break;
        case D3DRTYPE_VOLUMETEXTURE:
            hr = pVolumeTexture->GetVolumeLevel(SrcLevel, &pSrcVolume);
            break;
        case D3DRTYPE_CUBETEXTURE:
            hr = pCubeTexture->GetCubeMapSurface((D3DCUBEMAP_FACES) uFace, SrcLevel, &pSrcSurface);
            break;
        }
        if (FAILED(hr))
            goto Done;

        for (UINT uLevel = SrcLevel + 1; uLevel < uLevels; uLevel++) {
            switch (Type) {
            case D3DRTYPE_TEXTURE:
                hr = pTexture->GetSurfaceLevel(uLevel, &pDstSurface);
                break;
            case D3DRTYPE_VOLUMETEXTURE:
                hr = pVolumeTexture->GetVolumeLevel(uLevel, &pDstVolume);
                break;
            case D3DRTYPE_CUBETEXTURE:
                hr = pCubeTexture->GetCubeMapSurface((D3DCUBEMAP_FACES) uFace, uLevel, &pDstSurface);
                break;
            }
            if (FAILED(hr))
                goto Done;

            switch (Type) {
            case D3DRTYPE_TEXTURE:
            case D3DRTYPE_CUBETEXTURE:
                hr = D3DXLoadSurfaceFromSurface(pDstSurface, pPalette, NULL, pSrcSurface, pPalette, NULL, MipFilter, 0);
                break;
            case D3DRTYPE_VOLUMETEXTURE:
                hr = D3DXLoadVolumeFromVolume(pDstVolume, pPalette, NULL, pSrcVolume, pPalette, NULL, MipFilter, 0);
                break;
            }
            if (FAILED(hr))
                goto Done;

            if (bFromLast) {
                RELEASE(pSrcSurface);
                RELEASE(pSrcVolume);
                pSrcSurface = pDstSurface;
                pDstSurface = NULL;
                pSrcVolume = pDstVolume;
                pDstVolume = NULL;
            } else {
                RELEASE(pDstSurface);
                RELEASE(pDstVolume);
            }
        }
        RELEASE(pSrcSurface);
        RELEASE(pSrcVolume);
    }
    hr = S_OK;

Done:
    RELEASE(pSrcSurface);
    RELEASE(pSrcVolume);
    RELEASE(pDstSurface);
    RELEASE(pDstVolume);
    return hr;
}

/* Fills all levels of a texture: pFunction says for each pixel which colour it has. It gets the place of the pixel's middle, from 0 to 1, the size of a pixel, and pData as it came */
HRESULT WINAPI D3DXFillTexture(LPDIRECT3DTEXTURE8 pTexture, LPD3DXFILL2D pFunction, LPVOID pData)
{
    HRESULT hr;
    IDirect3DSurface8 *pSurface = NULL;
    CD3DXLockSurface Lock;

    if (!pTexture)
        return D3DERR_INVALIDCALL;

    UINT uLevels = pTexture->GetLevelCount();
    D3DSURFACE_DESC DescTop;

    if (FAILED(hr = pTexture->GetLevelDesc(0, &DescTop)))
        return hr;

    D3DXCOLOR *pColors = new D3DXCOLOR[DescTop.Width];

    if (!pColors) {
        hr = E_OUTOFMEMORY;
        goto Done;
    }

    UINT uLevel;

    for (uLevel = 0; uLevel < uLevels; uLevel++) {
        D3DSURFACE_DESC Desc;
        D3DX_BLT Blt;
        D3DXVECTOR4 vColor;     /* never used; our guess: the library's object holds the empty constructor of this class, so one of its functions has such a variable, but which one cannot be seen */
        D3DXVECTOR2 vPlace, vSize;

        if (FAILED(hr = pTexture->GetLevelDesc(uLevel, &Desc)))
            goto Done;
        pTexture->GetSurfaceLevel(uLevel, &pSurface);
        if (uLevel == 0) {
            if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, LOCK_DISCARD)))
                goto Done;
        } else {
            if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, 0)))
                goto Done;
        }

        int iWidth = Desc.Width;
        int iHeight = Desc.Height;
        float fWidth = 1.0f / Desc.Width;
        float fHeight = 1.0f / Desc.Height;

        vSize.x = fWidth;
        vSize.y = fHeight;

        CD3DXCodec *pCodec = CD3DXCodec::Create(&Blt);

        if (!pCodec) {
            hr = D3DERR_INVALIDCALL;
            goto Done;
        }

        for (int y = 0; y < iHeight; y++) {
            D3DXCOLOR *pColor = pColors;

            for (int x = 0; x < iWidth; x++) {
                vPlace.x = (x + 0.5f) * fWidth;
                vPlace.y = (y + 0.5f) * fHeight;
                pFunction((D3DXVECTOR4 *) pColor, &vPlace, &vSize, pData);
                pColor++;
            }
            pCodec->Encode(y, 0, pColors);
        }
        delete pCodec;
        RELEASE(pSurface);
    }
    hr = S_OK;

Done:
    RELEASE(pSurface);
    delete[] pColors;
    return hr;
}

/* Fills all levels of a cube: pFunction says for each pixel, by its direction from the cube's middle, which colour it has. A step of 1 is half a side.
 * BUG (original): the middle of a pixel would be at 2 * x + 1; it has 2 * x + 0.5. So all directions are a quarter of a pixel off */
HRESULT WINAPI D3DXFillCubeTexture(LPDIRECT3DCUBETEXTURE8 pCubeTexture, LPD3DXFILL3D pFunction, LPVOID pData)
{
    HRESULT hr;
    IDirect3DSurface8 *pSurface = NULL;
    CD3DXLockSurface Lock;

    if (!pCubeTexture)
        return D3DERR_INVALIDCALL;

    UINT uLevels = pCubeTexture->GetLevelCount();
    D3DSURFACE_DESC DescTop;

    if (FAILED(hr = pCubeTexture->GetLevelDesc(0, &DescTop)))
        return hr;

    D3DXCOLOR *pColors = new D3DXCOLOR[DescTop.Width];

    if (!pColors) {
        hr = E_OUTOFMEMORY;
        goto Done;
    }

    UINT uLevel;

    for (uLevel = 0; uLevel < uLevels; uLevel++) {
        D3DSURFACE_DESC Desc;
        D3DX_BLT Blt;
        CD3DXCodec *pCodec;
        int iSize, x, y;
        float fSize, fU, fV;
        D3DXVECTOR3 vDirection, vSize;

        /* +x */
        if (FAILED(hr = pCubeTexture->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_X, uLevel, &pSurface)))
            goto Done;
        if (FAILED(hr = pCubeTexture->GetLevelDesc(uLevel, &Desc)))
            goto Done;
        if (uLevel == 0) {
            if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, LOCK_DISCARD)))
                goto Done;
        } else {
            if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, 0)))
                goto Done;
        }
        if (!(pCodec = CD3DXCodec::Create(&Blt))) {
            hr = D3DERR_INVALIDCALL;
            goto Done;
        }
        iSize = Desc.Width;
        fSize = 1.0f / Desc.Width;
        vSize.x = 0.0f;
        vSize.y = fSize;
        vSize.z = fSize;
        for (y = 0; y < iSize; y++) {
            D3DXCOLOR *pColor = pColors;

            for (x = 0; x < iSize; x++) {
                fU = (2.0f * x + 0.5f) * fSize;
                fV = (2.0f * y + 0.5f) * fSize;
                vDirection.y = 1.0f - fV;
                vDirection.z = 1.0f - fU;
                vDirection.x = 1.0f;
                pFunction((D3DXVECTOR4 *) pColor, &vDirection, &vSize, pData);
                pColor++;
            }
            pCodec->Encode(y, 0, pColors);
        }
        delete pCodec;
        RELEASE(pSurface);

        /* -x */
        if (FAILED(hr = pCubeTexture->GetCubeMapSurface(D3DCUBEMAP_FACE_NEGATIVE_X, uLevel, &pSurface)))
            goto Done;
        if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, 0)))
            goto Done;
        if (!(pCodec = CD3DXCodec::Create(&Blt))) {
            hr = D3DERR_INVALIDCALL;
            goto Done;
        }
        vSize.x = 0.0f;
        vSize.y = fSize;
        vSize.z = fSize;
        for (y = 0; y < iSize; y++) {
            D3DXCOLOR *pColor = pColors;

            for (x = 0; x < iSize; x++) {
                fU = (2.0f * x + 0.5f) * fSize;
                fV = (2.0f * y + 0.5f) * fSize;
                vDirection.y = 1.0f - fV;
                vDirection.z = fU - 1.0f;
                vDirection.x = -1.0f;
                pFunction((D3DXVECTOR4 *) pColor, &vDirection, &vSize, pData);
                pColor++;
            }
            pCodec->Encode(y, 0, pColors);
        }
        delete pCodec;
        RELEASE(pSurface);

        /* +y */
        if (FAILED(hr = pCubeTexture->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_Y, uLevel, &pSurface)))
            goto Done;
        if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, 0)))
            goto Done;
        if (!(pCodec = CD3DXCodec::Create(&Blt))) {
            hr = D3DERR_INVALIDCALL;
            goto Done;
        }
        vSize.x = fSize;
        vSize.y = 0.0f;
        vSize.z = fSize;
        for (y = 0; y < iSize; y++) {
            D3DXCOLOR *pColor = pColors;

            for (x = 0; x < iSize; x++) {
                fU = (2.0f * x + 0.5f) * fSize;
                fV = (2.0f * y + 0.5f) * fSize;
                vDirection.y = 1.0f;
                vDirection.z = fV - 1.0f;
                vDirection.x = fU - 1.0f;
                pFunction((D3DXVECTOR4 *) pColor, &vDirection, &vSize, pData);
                pColor++;
            }
            pCodec->Encode(y, 0, pColors);
        }
        delete pCodec;
        RELEASE(pSurface);

        /* -y */
        if (FAILED(hr = pCubeTexture->GetCubeMapSurface(D3DCUBEMAP_FACE_NEGATIVE_Y, uLevel, &pSurface)))
            goto Done;
        if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, 0)))
            goto Done;
        if (!(pCodec = CD3DXCodec::Create(&Blt))) {
            hr = D3DERR_INVALIDCALL;
            goto Done;
        }
        vSize.x = fSize;
        vSize.y = 0.0f;
        vSize.z = fSize;
        for (y = 0; y < iSize; y++) {
            D3DXCOLOR *pColor = pColors;

            for (x = 0; x < iSize; x++) {
                fU = (2.0f * x + 0.5f) * fSize;
                fV = (2.0f * y + 0.5f) * fSize;
                vDirection.y = -1.0f;
                vDirection.z = 1.0f - fV;
                vDirection.x = fU - 1.0f;
                pFunction((D3DXVECTOR4 *) pColor, &vDirection, &vSize, pData);
                pColor++;
            }
            pCodec->Encode(y, 0, pColors);
        }
        delete pCodec;
        RELEASE(pSurface);

        /* +z */
        if (FAILED(hr = pCubeTexture->GetCubeMapSurface(D3DCUBEMAP_FACE_POSITIVE_Z, uLevel, &pSurface)))
            goto Done;
        if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, 0)))
            goto Done;
        if (!(pCodec = CD3DXCodec::Create(&Blt))) {
            hr = D3DERR_INVALIDCALL;
            goto Done;
        }
        vSize.x = fSize;
        vSize.y = fSize;
        vSize.z = 0.0f;
        for (y = 0; y < iSize; y++) {
            D3DXCOLOR *pColor = pColors;

            for (x = 0; x < iSize; x++) {
                fU = (2.0f * x + 0.5f) * fSize;
                fV = (2.0f * y + 0.5f) * fSize;
                vDirection.y = 1.0f - fV;
                vDirection.z = 1.0f;
                vDirection.x = fU - 1.0f;
                pFunction((D3DXVECTOR4 *) pColor, &vDirection, &vSize, pData);
                pColor++;
            }
            pCodec->Encode(y, 0, pColors);
        }
        delete pCodec;
        RELEASE(pSurface);

        /* -z */
        if (FAILED(hr = pCubeTexture->GetCubeMapSurface(D3DCUBEMAP_FACE_NEGATIVE_Z, uLevel, &pSurface)))
            goto Done;
        if (FAILED(hr = Lock.Lock(&Blt, pSurface, NULL, NULL, 0, 0)))
            goto Done;
        if (!(pCodec = CD3DXCodec::Create(&Blt))) {
            hr = D3DERR_INVALIDCALL;
            goto Done;
        }
        vSize.x = fSize;
        vSize.y = fSize;
        vSize.z = 0.0f;
        for (y = 0; y < iSize; y++) {
            D3DXCOLOR *pColor = pColors;

            for (x = 0; x < iSize; x++) {
                fU = (2.0f * x + 0.5f) * fSize;
                fV = (2.0f * y + 0.5f) * fSize;
                vDirection.y = 1.0f - fV;
                vDirection.z = -1.0f;
                vDirection.x = 1.0f - fU;
                pFunction((D3DXVECTOR4 *) pColor, &vDirection, &vSize, pData);
                pColor++;
            }
            pCodec->Encode(y, 0, pColors);
        }
        delete pCodec;
        RELEASE(pSurface);
    }
    hr = S_OK;

Done:
    RELEASE(pSurface);
    delete[] pColors;
    return hr;
}

/* Fills all levels of a volume, as D3DXFillTexture */
HRESULT WINAPI D3DXFillVolumeTexture(LPDIRECT3DVOLUMETEXTURE8 pVolumeTexture, LPD3DXFILL3D pFunction, LPVOID pData)
{
    HRESULT hr;
    IDirect3DVolume8 *pVolume = NULL;
    CD3DXLockVolume Lock;

    if (!pVolumeTexture)
        return D3DERR_INVALIDCALL;

    UINT uLevels = pVolumeTexture->GetLevelCount();
    D3DVOLUME_DESC DescTop;

    if (FAILED(hr = pVolumeTexture->GetLevelDesc(0, &DescTop)))
        return hr;

    D3DXCOLOR *pColors = new D3DXCOLOR[DescTop.Width];

    if (!pColors) {
        hr = E_OUTOFMEMORY;
        goto Done;
    }

    UINT uLevel;

    for (uLevel = 0; uLevel < uLevels; uLevel++) {
        D3DVOLUME_DESC Desc;
        D3DX_BLT Blt;
        D3DXVECTOR3 vPlace, vSize;

        if (FAILED(hr = pVolumeTexture->GetLevelDesc(uLevel, &Desc)))
            goto Done;
        pVolumeTexture->GetVolumeLevel(uLevel, &pVolume);
        if (uLevel == 0) {
            if (FAILED(hr = Lock.Lock(&Blt, pVolume, NULL, NULL, 0, LOCK_DISCARD)))
                goto Done;
        } else {
            if (FAILED(hr = Lock.Lock(&Blt, pVolume, NULL, NULL, 0, 0)))
                goto Done;
        }

        CD3DXCodec *pCodec = CD3DXCodec::Create(&Blt);

        if (!pCodec) {
            hr = D3DERR_INVALIDCALL;
            goto Done;
        }

        int iWidth = Desc.Width;
        int iHeight = Desc.Height;
        int iDepth = Desc.Depth;
        float fWidth = 1.0f / Desc.Width;
        float fHeight = 1.0f / Desc.Height;
        float fDepth = 1.0f / Desc.Depth;

        vSize.x = fWidth;
        vSize.y = fHeight;
        vSize.z = fDepth;

        for (int z = 0; z < iDepth; z++) {
            for (int y = 0; y < iHeight; y++) {
                D3DXCOLOR *pColor = pColors;

                for (int x = 0; x < iWidth; x++) {
                    vPlace.x = (x + 0.5f) * fWidth;
                    vPlace.y = (y + 0.5f) * fHeight;
                    vPlace.z = (z + 0.5f) * fDepth;
                    pFunction((D3DXVECTOR4 *) pColor, &vPlace, &vSize, pData);
                    pColor++;
                }
                pCodec->Encode(y, z, pColors);
            }
        }
        delete pCodec;
        RELEASE(pVolume);
    }
    hr = S_OK;

Done:
    RELEASE(pVolume);
    delete[] pColors;
    return hr;
}

/* The height that a pixel of a height map stands for: one of its colours, or its brightness */
static inline float EvalColor(D3DXCOLOR *pColor, DWORD Channel)
{
    switch (Channel) {
    case D3DX_CHANNEL_RED:       return pColor->r;
    case D3DX_CHANNEL_BLUE:      return pColor->b;
    case D3DX_CHANNEL_GREEN:     return pColor->g;
    case D3DX_CHANNEL_ALPHA:     return pColor->a;
    case D3DX_CHANNEL_LUMINANCE: return pColor->r * 0.2125f + pColor->g * 0.7154f + pColor->b * 0.0721f;
    }
    return 0.0f;
}

/* Makes a normal map from a height map: each pixel says, as a colour, which way the ground faces there. Amplitude is what the heights are multiplied by. Both textures must have the same size and number of levels, and
 * may be the same. The edges join on to the opposite side, unless a flag says that they are mirrored. With D3DX_NORMALMAP_COMPUTE_OCCLUSION alpha says how open the place is. pSrcPalette is not looked at */
HRESULT WINAPI D3DXComputeNormalMap(LPDIRECT3DTEXTURE8 pTexture, LPDIRECT3DTEXTURE8 pSrcTexture, CONST PALETTEENTRY *pSrcPalette, DWORD Flags, DWORD Channel, FLOAT Amplitude)
{
    HRESULT hr;
    CD3DXCodec *pSrcCodec = NULL;
    CD3DXCodec *pDstCodec = NULL;
    IDirect3DSurface8 *pSrcSurface = NULL;
    IDirect3DSurface8 *pDstSurface = NULL;
    CD3DXLockSurface DstLock;
    CD3DXLockSurface SrcLock;
    D3DXVECTOR3 vNormal;

    if (!pTexture)
        return D3DERR_INVALIDCALL;
    if (!pSrcTexture)
        return D3DERR_INVALIDCALL;
    if (Flags == D3DX_DEFAULT)
        Flags = 0;
    if (Flags & ~(D3DX_NORMALMAP_MIRROR | D3DX_NORMALMAP_INVERTSIGN | D3DX_NORMALMAP_COMPUTE_OCCLUSION))
        return D3DERR_INVALIDCALL;
    if (Channel == D3DX_DEFAULT)
        Channel = D3DX_CHANNEL_RED;

    switch (Channel) {
    case D3DX_CHANNEL_RED:
    case D3DX_CHANNEL_BLUE:
    case D3DX_CHANNEL_GREEN:
    case D3DX_CHANNEL_ALPHA:
    case D3DX_CHANNEL_LUMINANCE:
        break;
    default:
        return D3DERR_INVALIDCALL;
    }

    D3DSURFACE_DESC DstDesc, SrcDesc;

    if (FAILED(pTexture->GetLevelDesc(0, &DstDesc)))
        return E_FAIL;
    if (FAILED(pSrcTexture->GetLevelDesc(0, &SrcDesc)))
        return E_FAIL;

    const D3DXFORMAT_INFO *pSrcInfo = D3DXGetFormatInfo(SrcDesc.Format);
    const D3DXFORMAT_INFO *pDstInfo = D3DXGetFormatInfo(DstDesc.Format);

    if (pSrcInfo->Format == D3DFMT_UNKNOWN || pDstInfo->Format == D3DFMT_UNKNOWN)
        return D3DERR_INVALIDCALL;
    if (pSrcInfo->Kind != KIND_RGB && pSrcInfo->Kind != KIND_PALETTE && pSrcInfo->Kind != KIND_LUMINANCE && pSrcInfo->Kind != KIND_DEPTH)
        return D3DERR_INVALIDCALL;
    if (pDstInfo->Kind != KIND_RGB)
        return D3DERR_INVALIDCALL;
    if (pDstInfo->RedBits < 2 || pDstInfo->GreenBits < 2 || pDstInfo->BlueBits < 2)
        return D3DERR_INVALIDCALL;
    if (SrcDesc.Width != DstDesc.Width || SrcDesc.Height != DstDesc.Height)
        return D3DERR_INVALIDCALL;

    UINT uSrcLevels = pSrcTexture->GetLevelCount();
    UINT uLevels = pTexture->GetLevelCount();

    if (uSrcLevels != uLevels)
        return D3DERR_INVALIDCALL;

    D3DSURFACE_DESC Desc;

    if (FAILED(hr = pTexture->GetLevelDesc(0, &Desc)))
        return hr;

    /* three rows of the image, and three of heights with one more pixel at each end */
    D3DXCOLOR *pPrevRow = new D3DXCOLOR[Desc.Width];
    D3DXCOLOR *pRow = new D3DXCOLOR[Desc.Width];
    D3DXCOLOR *pNextRow = new D3DXCOLOR[Desc.Width];
    D3DXCOLOR *pOut = new D3DXCOLOR[Desc.Width];
    float *pfPrev = new float[Desc.Width + 2];
    float *pfRow = new float[Desc.Width + 2];
    float *pfNext = new float[Desc.Width + 2];
    UINT uLevel;

    if (!pRow || !pNextRow || !pOut || !pPrevRow || !pfPrev || !pfRow || !pfNext) {
        hr = E_OUTOFMEMORY;
        goto Fail;
    }

    for (uLevel = 0; uLevel < uLevels; uLevel++) {
        D3DX_BLT Dst, Src;
        int x, y;

        pTexture->GetSurfaceLevel(uLevel, &pDstSurface);
        pSrcTexture->GetSurfaceLevel(uLevel, &pSrcSurface);

        if (uLevel == 0) {
            if (FAILED(hr = DstLock.Lock(&Dst, pDstSurface, NULL, NULL, 0, LOCK_DISCARD)))
                goto Done;
        } else {
            if (FAILED(hr = DstLock.Lock(&Dst, pDstSurface, NULL, NULL, 0, 0)))
                goto Done;
        }

        if (pTexture == pSrcTexture) {
            if (FAILED(hr = SrcLock.Lock(&Src, pSrcSurface, NULL, NULL, 0, LOCK_READONLY | LOCK_COPY)))
                goto Done;
        } else {
            if (FAILED(hr = SrcLock.Lock(&Src, pSrcSurface, NULL, NULL, 0, LOCK_READONLY)))
                goto Done;
        }
        if (FAILED(hr = pTexture->GetLevelDesc(uLevel, &DstDesc)))
            goto Done;
        if (FAILED(hr = pSrcTexture->GetLevelDesc(uLevel, &SrcDesc)))
            goto Done;

        pSrcCodec = CD3DXCodec::Create(&Src);
        pDstCodec = CD3DXCodec::Create(&Dst);

        if (!pSrcCodec || !pDstCodec) {
            hr = E_FAIL;
            goto Fail;
        }

        /* the image goes on at the other side: before the first row comes the last */
        pSrcCodec->Decode(SrcDesc.Height - 1, 0, pPrevRow);
        pSrcCodec->Decode(0, 0, pRow);

        pfPrev[0] = EvalColor(&pPrevRow[SrcDesc.Width - 1], Channel);
        pfRow[0] = EvalColor(&pRow[SrcDesc.Width - 1], Channel);
        pfPrev[SrcDesc.Width + 1] = EvalColor(&pPrevRow[0], Channel);
        pfRow[SrcDesc.Width + 1] = EvalColor(&pRow[0], Channel);

        for (x = 0; x < (int) SrcDesc.Width; x++) {
            pfPrev[x + 1] = EvalColor(&pPrevRow[x], Channel);
            pfRow[x + 1] = EvalColor(&pRow[x], Channel);
        }

        for (y = 0; y < (int) SrcDesc.Height; y++) {
            pSrcCodec->Decode((y + 1) % SrcDesc.Height, 0, pNextRow);

            pfNext[0] = EvalColor(&pNextRow[SrcDesc.Width - 1], Channel);
            pfNext[SrcDesc.Width + 1] = EvalColor(&pNextRow[0], Channel);
            for (x = 0; x < (int) SrcDesc.Width; x++)
                pfNext[x + 1] = EvalColor(&pNextRow[x], Channel);

            for (x = 0; x < (int) SrcDesc.Width; x++) {
                float fDx, fDy;
                int iCount;

                /* how much the ground rises to the right and downwards; at a mirrored edge only one side counts */
                fDx = 0.0f;
                iCount = 0;
                if (x != 0 || !(Flags & D3DX_NORMALMAP_MIRROR_U)) {
                    fDx = pfRow[x] + pfRow[x + 1];
                    iCount++;
                }
                if (x < (int) SrcDesc.Width - 1 || !(Flags & D3DX_NORMALMAP_MIRROR_U)) {
                    fDx -= pfRow[x + 1] + pfRow[x + 2];
                    iCount++;
                }
                fDx = iCount == 1 ? fDx * Amplitude : fDx * Amplitude * 0.5f;

                fDy = 0.0f;
                iCount = 0;
                if (y != 0 || !(Flags & D3DX_NORMALMAP_MIRROR_V)) {
                    fDy = pfPrev[x + 1] + pfRow[x + 1];
                    iCount++;
                }
                if (y < (int) SrcDesc.Height - 1 || !(Flags & D3DX_NORMALMAP_MIRROR_V)) {
                    fDy -= pfRow[x + 1] + pfNext[x + 1];
                    iCount++;
                }
                fDy = iCount == 1 ? fDy * Amplitude : fDy * Amplitude * 0.5f;

                D3DXVec3Cross(&vNormal, &D3DXVECTOR3(-1.0f, 0.0f, fDx), &D3DXVECTOR3(0.0f, -1.0f, fDy));
                D3DXVec3Normalize(&vNormal, &vNormal);

                /* how much of the sky the pixel sees: less, the higher the eight pixels around it are */
                float fOcclusion = 1.0f;

                if (Flags & D3DX_NORMALMAP_COMPUTE_OCCLUSION) {
                    float fAround[8];

                    fAround[0] = pfPrev[x];
                    fAround[1] = pfPrev[x + 1];
                    fAround[2] = pfPrev[x + 2];
                    fAround[3] = pfRow[x];
                    fAround[4] = pfRow[x + 2];
                    fAround[5] = pfNext[x];
                    fAround[6] = pfNext[x + 1];
                    fAround[7] = pfNext[x + 2];

                    float fSum = 0.0f;
                    float fHeight = pfRow[x + 1];

                    for (int i = 0; i < 8; i++) {
                        fAround[i] -= fHeight;
                        if (fAround[i] < 0.0f)
                            fAround[i] = 0.0f;
                        fSum += fAround[i];
                    }
                    fSum *= Amplitude;
                    fSum *= 0.125f;

                    if (fSum > 0.0f) {
                        float fRoot = sqrtf(1.0f + fSum * fSum);

                        fOcclusion = (fRoot - fSum) / fRoot;
                    }
                }

                if (Flags & D3DX_NORMALMAP_INVERTSIGN) {
                    pOut[x].r = 0.5f - vNormal.x * 0.5f;
                    pOut[x].g = 0.5f - vNormal.y * 0.5f;
                    pOut[x].b = 0.5f - vNormal.z * 0.5f;
                    pOut[x].a = fOcclusion;
                } else {
                    pOut[x].r = (vNormal.x + 1.0f) * 0.5f;
                    pOut[x].g = (vNormal.y + 1.0f) * 0.5f;
                    pOut[x].b = (vNormal.z + 1.0f) * 0.5f;
                    pOut[x].a = fOcclusion;
                }
            }
            pDstCodec->Encode(y, 0, pOut);

            float *pfSwap = pfPrev;

            pfPrev = pfRow;
            pfRow = pfNext;
            pfNext = pfSwap;
        }

        delete pSrcCodec;
        delete pDstCodec;
        RELEASE(pSrcSurface);
        RELEASE(pDstSurface);
    }
    hr = S_OK;
    goto Done;

Fail:
    delete pSrcCodec;
    delete pDstCodec;

Done:
    RELEASE(pSrcSurface);
    RELEASE(pDstSurface);
    delete[] pPrevRow;
    delete[] pRow;
    delete[] pNextRow;
    delete[] pOut;
    delete[] pfPrev;
    delete[] pfRow;
    delete[] pfNext;
    return hr;
}
