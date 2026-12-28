/* d3dx8tex.cpp: the calls that a game uses to load a texture from an image. Microsoft's own part of D3DX; written from the program's bytes.
 *
 * D3DXCreateTextureFromFileInMemoryEx is the only one that the game calls, and in one place: for the picture that says that the disc cannot be read
 * (a .bmp file, xbox/src/pc/disc_error.c). It uses all the others: CD3DXImage::Load reads the file (cd3dximage.cpp), D3DXCheckTextureRequirements
 * corrects the size, D3DXLoadSurfaceFromMemory copies and converts (CD3DXBlt in cd3dxblt.cpp) and puts the pixels into the order of the chip
 * (XGRAPHC/swizzle.cpp), D3DXFilterTexture makes the smaller levels. A port can replace the whole library by any reader of .bmp files.
 *
 * The names of the functions are those of the PC kit's d3dx8tex.h; IsBumpFormat and the names of the variables are ours. */
#include <string.h>
#include "xd3d.h"
#include "cd3dxblt.h"

#define D3DX_DEFAULT ((UINT) -1)        /* let D3DX choose */
#define DEFAULT_SIZE 256                /* width and height if the caller gives neither */

/* Does the format hold directions (numbers with a sign) and not colours? Those are not mixed: the default for a filter is then the nearest pixel.
 * X8R8G8B8 counts as one too, because the chip has the same number for X8L8V8U8. So by default also a 24-bit .bmp or a JPEG, which become X8R8G8B8,
 * are resized without mixing their pixels. Why LIN_A8R8G8B8 is in the list is not known; most likely it is Q8W8V8U8 in rows as well (a guess) */
BOOL IsBumpFormat(D3DFORMAT Format)
{
    switch (Format) {
    case D3DFMT_X8R8G8B8:       /* the same number as X8L8V8U8, and LIN_X8R8G8B8 as LIN_X8L8V8U8 */
    case D3DFMT_LIN_A8R8G8B8:
    case D3DFMT_LIN_V8U8:
    case D3DFMT_LIN_X8R8G8B8:
    case D3DFMT_L6V5U5:
    case D3DFMT_V8U8:
    case D3DFMT_V16U16:
    case 0x36:                  /* most likely V16U16 in rows (a guess) */
    case 0x37:                  /* L6V5U5 in rows; XGRAPHC/swizzle.cpp calls it D3DFMT_LIN_R6G5B5 */
    case D3DFMT_Q8W8V8U8:
        return TRUE;
    }
    return FALSE;
}

/* Puts an image that lies in memory into a surface, converts its format and resizes it to pDestRect (NULL: the whole surface). Filter:
 * D3DX_FILTER_..., ColorKey: this colour becomes clear, 0: none. pSrcRect must be given. The chip wants most formats in an order of their own
 * ("swizzled"): then the new image is made beside the surface, row by row, and put into that order at the end. Returns S_OK or an error */
extern "C" HRESULT __stdcall D3DXLoadSurfaceFromMemory(D3DSurface *pDestSurface, const PALETTEENTRY *pDestPalette, const RECT *pDestRect, const void *pSrcMemory,
    D3DFORMAT SrcFormat, UINT SrcPitch, const PALETTEENTRY *pSrcPalette, const RECT *pSrcRect, DWORD Filter, DWORD ColorKey)
{
    HRESULT hr;
    CD3DXBlt Blt;
    D3DX_BLT Dest, Src;
    D3DSURFACE_DESC Desc;
    D3DLOCKED_RECT Locked;
    RECT Rect;
    BYTE *pBits;
    BOOL bSwizzled;

    if (!pDestSurface)
        return D3DERR_INVALIDCALL;
    if (!pSrcMemory)
        return D3DERR_INVALIDCALL;
    if (!pSrcRect)
        return D3DERR_INVALIDCALL;

    if (Filter == D3DX_DEFAULT)
        Filter = IsBumpFormat(SrcFormat) ? D3DX_FILTER_POINT | D3DX_FILTER_DITHER : D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;

    D3DSurface_GetDesc(pDestSurface, &Desc);

    if (pDestRect) {
        Rect = *pDestRect;
        if (Rect.left < 0 || (UINT) Rect.right > Desc.Width || Rect.left > Rect.right || Rect.top < 0 || (UINT) Rect.bottom > Desc.Height || Rect.top > Rect.bottom)
            return D3DERR_INVALIDCALL;
    } else {
        Rect.left = 0;
        Rect.top = 0;
        Rect.right = Desc.Width;
        Rect.bottom = Desc.Height;
    }

    D3DSurface_LockRect(pDestSurface, &Locked, NULL, D3DLOCK_TILED);
    bSwizzled = XGIsSwizzledFormat(Desc.Format);
    if (bSwizzled) {
        pBits = new BYTE[Desc.Size];
        if (!pBits) {
            hr = E_OUTOFMEMORY;
            goto LDone;
        }
    } else {
        pBits = (BYTE *) Locked.pBits;
    }

    Dest.pData = pBits;
    Dest.RowPitch = Locked.Pitch;
    Dest.SlicePitch = 0;
    Dest.Format = Desc.Format;
    Dest.ColorKey = 0;
    Dest.pPalette = pDestPalette;
    Dest.Whole.Left = 0;
    Dest.Whole.Top = 0;
    Dest.Whole.Right = Desc.Width;
    Dest.Whole.Bottom = Desc.Height;
    Dest.Whole.Front = 0;
    Dest.Whole.Back = 1;
    Dest.Box.Left = Rect.left;
    Dest.Box.Top = Rect.top;
    Dest.Box.Right = Rect.right;
    Dest.Box.Bottom = Rect.bottom;
    Dest.Box.Front = 0;
    Dest.Box.Back = 1;

    Src.pData = (void *) pSrcMemory;
    Src.RowPitch = SrcPitch;
    Src.SlicePitch = 0;
    Src.Format = SrcFormat;
    Src.ColorKey = ColorKey;
    Src.pPalette = pSrcPalette;
    Src.Box.Left = pSrcRect->left;
    Src.Box.Top = pSrcRect->top;
    Src.Box.Right = pSrcRect->right;
    Src.Box.Bottom = pSrcRect->bottom;
    Src.Box.Front = 0;
    Src.Box.Back = 1;

    hr = Blt.Blt(&Dest, &Src, Filter);
    if (FAILED(hr))
        goto LDone;

    if (bSwizzled) {
        POINT Point;

        Point.x = Rect.left;
        Point.y = Rect.top;
        XGSwizzleRect(pBits, Locked.Pitch, &Rect, Locked.pBits, Desc.Width, Desc.Height, &Point, XGBytesPerPixelFromFormat(Desc.Format));
    }
    hr = S_OK;

LDone:
    if (bSwizzled)
        delete[] pBits;
    return hr;
}

/* Changes the wanted size and number of levels to what the chip can have: not above its greatest size, up to the next power of two, for DXT up to a
 * multiple of 4. A level count of 0 or D3DX_DEFAULT becomes the whole chain down to 1 x 1. Each pointer may be NULL. Pool is only checked. The format
 * is never changed, though it comes as a pointer */
extern "C" HRESULT __stdcall D3DXCheckTextureRequirements(D3DDevice *pDevice, UINT *pWidth, UINT *pHeight, UINT *pNumMipLevels, DWORD Usage, D3DFORMAT *pFormat, D3DPOOL Pool)
{
    void *pD3D;
    D3DCAPS8 Caps;
    D3DDISPLAYMODE Mode;
    UINT uWidth, uHeight, uLevels;
    DWORD dwUsage = Usage;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (dwUsage == D3DX_DEFAULT)
        dwUsage = 0;
    if (dwUsage != (dwUsage & (D3DUSAGE_RENDERTARGET | D3DUSAGE_DEPTHSTENCIL)))
        return D3DERR_INVALIDCALL;
    if (Pool != D3DPOOL_DEFAULT && Pool != D3DPOOL_MANAGED && Pool != D3DPOOL_SYSTEMMEM)
        return D3DERR_INVALIDCALL;

    D3DDevice_GetDirect3D(&pD3D);
    D3DDevice_GetDeviceCaps(&Caps);
    D3DDevice_GetDisplayMode(&Mode);

    uWidth = pWidth ? *pWidth : D3DX_DEFAULT;
    uHeight = pHeight ? *pHeight : D3DX_DEFAULT;

    if (uWidth == D3DX_DEFAULT && uHeight == D3DX_DEFAULT) {
        uWidth = uHeight = DEFAULT_SIZE;
    } else {
        if (uWidth == D3DX_DEFAULT)
            uWidth = uHeight;
        else if (uHeight == D3DX_DEFAULT)
            uHeight = uWidth;
        if (!uWidth)
            uWidth = 1;
        if (!uHeight)
            uHeight = 1;
    }

    if (uWidth > Caps.MaxTextureWidth)
        uWidth = Caps.MaxTextureWidth;
    if (uHeight > Caps.MaxTextureHeight)
        uHeight = Caps.MaxTextureHeight;

    if (Caps.TextureCaps & D3DPTEXTURECAPS_SQUAREONLY)
        Caps.MaxTextureAspectRatio = 1;
    if (Caps.MaxTextureAspectRatio) {
        if (uWidth > Caps.MaxTextureAspectRatio * uHeight)
            uWidth = Caps.MaxTextureAspectRatio * uHeight;
        if (uHeight > Caps.MaxTextureAspectRatio * uWidth)
            uHeight = Caps.MaxTextureAspectRatio * uWidth;
    }

    if (Caps.TextureCaps & D3DPTEXTURECAPS_POW2) {
        UINT u;

        for (u = uWidth, uWidth = 1; uWidth < u; uWidth <<= 1)
            ;
        for (u = uHeight, uHeight = 1; uHeight < u; uHeight <<= 1)
            ;
    }

    if (pFormat) {
        switch (*pFormat) {
        case D3DFMT_DXT1:
        case D3DFMT_DXT3:
        case D3DFMT_DXT5:
            uWidth = (uWidth + 3) & ~3;
            uHeight = (uHeight + 3) & ~3;
            break;
        }
    }

    uLevels = pNumMipLevels ? *pNumMipLevels : D3DX_DEFAULT;
    if ((Caps.TextureCaps & D3DPTEXTURECAPS_MIPMAP) && !(uWidth & (uWidth - 1)) && !(uHeight & (uHeight - 1))) {
        UINT u, uLevelsX, uLevelsY, uLevelsZ, uMost;

        uLevelsX = 1;
        for (u = uWidth; u && !(u & 1); ) {
            u >>= 1;
            uLevelsX++;
        }
        uLevelsY = 1;
        for (u = uHeight; u && !(u & 1); ) {
            u >>= 1;
            uLevelsY++;
        }
        uLevelsZ = 1;               /* a depth of 1; the program has this loop, though nothing asks for its result */
        for (u = 1; u && !(u & 1); ) {
            u >>= 1;
            uLevelsZ++;
        }
        uMost = uLevelsX > uLevelsY ? uLevelsX : uLevelsY;
        if (uLevels > uMost || !uLevels)
            uLevels = uMost;
    } else {
        uLevels = 1;
    }

    if (pWidth)
        *pWidth = uWidth;
    if (pHeight)
        *pHeight = uHeight;
    if (pNumMipLevels)
        *pNumMipLevels = uLevels;
    return S_OK;
}

/* As D3DXLoadSurfaceFromMemory, from another surface; a swizzled one is first put back into rows. pSrcRect NULL: the whole surface */
extern "C" HRESULT __stdcall D3DXLoadSurfaceFromSurface(D3DSurface *pDestSurface, const PALETTEENTRY *pDestPalette, const RECT *pDestRect, D3DSurface *pSrcSurface,
    const PALETTEENTRY *pSrcPalette, const RECT *pSrcRect, DWORD Filter, DWORD ColorKey)
{
    HRESULT hr;
    D3DSURFACE_DESC Desc;
    D3DLOCKED_RECT Locked;
    RECT Rect;
    BYTE *pBits;

    if (!pDestSurface)
        return D3DERR_INVALIDCALL;
    if (!pSrcSurface)
        return D3DERR_INVALIDCALL;

    D3DSurface_GetDesc(pSrcSurface, &Desc);

    if (pSrcRect) {
        Rect = *pSrcRect;
        if (Rect.left < 0 || (UINT) Rect.right > Desc.Width || Rect.left > Rect.right || Rect.top < 0 || (UINT) Rect.bottom > Desc.Height || Rect.top > Rect.bottom)
            return D3DERR_INVALIDCALL;
    } else {
        Rect.left = 0;
        Rect.top = 0;
        Rect.right = Desc.Width;
        Rect.bottom = Desc.Height;
    }

    D3DSurface_LockRect(pSrcSurface, &Locked, NULL, D3DLOCK_TILED | D3DLOCK_READONLY);
    if (XGIsSwizzledFormat(Desc.Format)) {
        pBits = new BYTE[Desc.Size];
        if (!pBits) {
            hr = E_OUTOFMEMORY;
            goto LDone;
        }

        POINT Point;

        Point.x = Rect.left;
        Point.y = Rect.top;
        XGUnswizzleRect(Locked.pBits, Desc.Width, Desc.Height, &Rect, pBits, Locked.Pitch, &Point, XGBytesPerPixelFromFormat(Desc.Format));
    } else {
        pBits = (BYTE *) Locked.pBits;
    }

    hr = D3DXLoadSurfaceFromMemory(pDestSurface, pDestPalette, pDestRect, pBits, Desc.Format, Locked.Pitch, pSrcPalette, &Rect, Filter, ColorKey);
    if (FAILED(hr))
        goto LDone;
    hr = S_OK;

LDone:
    if (pBits != Locked.pBits)
        delete[] pBits;
    return hr;
}

/* Makes the smaller levels of a texture out of level SrcLevel. With the nearest pixel or the mean of 2 x 2 each level is made from the one before it,
 * with the other filters all are made straight from SrcLevel */
extern "C" HRESULT __stdcall D3DXFilterTexture(D3DBaseTexture *pTexture, const PALETTEENTRY *pPalette, UINT SrcLevel, DWORD Filter)
{
    HRESULT hr;
    D3DSurface *pSrc, *pDest;
    BOOL bChain;
    UINT uLevels;

    if (!pTexture)
        return D3DERR_INVALIDCALL;

    if (Filter == D3DX_DEFAULT) {
        D3DSURFACE_DESC Desc;

        D3DTexture_GetLevelDesc(pTexture, 0, &Desc);
        Filter = IsBumpFormat(Desc.Format) ? D3DX_FILTER_POINT : D3DX_FILTER_BOX;
    }

    uLevels = D3DBaseTexture_GetLevelCount(pTexture);
    if (SrcLevel == D3DX_DEFAULT)
        SrcLevel = 0;
    if (SrcLevel >= uLevels)
        return D3DERR_INVALIDCALL;

    pDest = NULL;
    bChain = (Filter & D3DX_FILTER_WAY) == D3DX_FILTER_POINT || (Filter & D3DX_FILTER_WAY) == D3DX_FILTER_BOX;

    hr = GetSurfaceLevel(pTexture, SrcLevel, &pSrc);
    if (FAILED(hr))
        goto LDone;

    for (UINT uLevel = SrcLevel + 1; uLevel < uLevels; uLevel++) {
        hr = GetSurfaceLevel(pTexture, uLevel, &pDest);
        if (FAILED(hr))
            goto LDone;
        hr = D3DXLoadSurfaceFromSurface(pDest, pPalette, NULL, pSrc, pPalette, NULL, Filter, 0);
        if (FAILED(hr))
            goto LDone;

        if (bChain) {
            if (pSrc)
                D3DResource_Release(pSrc);
            pSrc = pDest;
            pDest = NULL;
        } else {
            if (pDest) {
                D3DResource_Release(pDest);
                pDest = NULL;
            }
        }
    }
    hr = S_OK;

LDone:
    if (pSrc)
        D3DResource_Release(pSrc);
    if (pDest)
        D3DResource_Release(pDest);
    return hr;
}

/* Makes a texture out of an image file that lies in memory (.bmp, .ppm, .dds, .jpg, .png, .tga, .dib). A width, height, number of levels or filter of
 * D3DX_DEFAULT is chosen here, Format D3DFMT_UNKNOWN means that of the file. Smaller levels that the file has are used; the missing ones are made
 * with MipFilter.
 * If pPalette is given, it gets the palette. Without it Format D3DFMT_P8 becomes a format of 32 bits, because nobody would have the palette then;
 * that looks into the file's palette, so a caller must not ask for P8 with a file that has none */
extern "C" HRESULT __stdcall D3DXCreateTextureFromFileInMemoryEx(D3DDevice *pDevice, const void *pSrcData, UINT SrcDataSize, UINT Width, UINT Height, UINT MipLevels, DWORD Usage,
    D3DFORMAT Format, D3DPOOL Pool, DWORD Filter, DWORD MipFilter, DWORD ColorKey, D3DXIMAGE_INFO *pSrcInfo, PALETTEENTRY *pPalette, D3DBaseTexture **ppTexture)
{
    HRESULT hr;
    CD3DXImage Image;
    CD3DXImage *pImage;
    D3DBaseTexture *pTexture = NULL;
    D3DSurface *pSurface = NULL;
    PALETTEENTRY Palette[256];
    UINT uImageLevels, uLevel, i;
    BOOL bChain;

    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (!pSrcData)
        return D3DERR_INVALIDCALL;
    if (!SrcDataSize)
        return D3DERR_INVALIDCALL;
    if (!ppTexture)
        return D3DERR_INVALIDCALL;

    hr = Image.Load(pSrcData, SrcDataSize, pSrcInfo);
    if (FAILED(hr))
        return hr;

    uImageLevels = 1;
    for (pImage = Image.m_pNextMip; pImage; pImage = pImage->m_pNextMip)
        uImageLevels++;

    if (Width == 0 || Width == D3DX_DEFAULT)
        Width = Image.m_Rect.right;
    if (Height == 0 || Height == D3DX_DEFAULT)
        Height = Image.m_Rect.bottom;

    if (Format == D3DFMT_UNKNOWN) {
        if (ColorKey) {                 /* the texture needs an alpha for the pixels that become clear */
            switch (Image.m_Format) {
            case D3DFMT_R8G8B8:
            case D3DFMT_X8R8G8B8:
            case D3DFMT_R5G6B5:   Format = D3DFMT_A8R8G8B8; break;
            case D3DFMT_X1R5G5B5: Format = D3DFMT_A1R5G5B5; break;
            case D3DFMT_L8:       Format = D3DFMT_A8L8; break;
            default:              Format = Image.m_Format; break;
            }
        } else {
            Format = Image.m_Format == D3DFMT_R8G8B8 ? D3DFMT_X8R8G8B8 : Image.m_Format;
        }
    }

    if (Filter == D3DX_DEFAULT)
        Filter = IsBumpFormat(Image.m_Format) ? D3DX_FILTER_POINT | D3DX_FILTER_DITHER : D3DX_FILTER_TRIANGLE | D3DX_FILTER_DITHER;
    if (MipFilter == D3DX_DEFAULT)
        MipFilter = IsBumpFormat(Image.m_Format) ? D3DX_FILTER_POINT : D3DX_FILTER_BOX;

    /* are the missing levels made out of the texture itself (D3DXFilterTexture), or each straight from the file's last image? */
    bChain = (Filter & D3DX_FILTER_WAY) == D3DX_FILTER_NONE || (MipFilter & D3DX_FILTER_WAY) == D3DX_FILTER_POINT || (MipFilter & D3DX_FILTER_WAY) == D3DX_FILTER_BOX;

    if (Image.m_pPalette) {
        /* the colour key is applied to the palette here, so the copies below need none */
        DWORD dwKey = ((ColorKey >> 16) & 0xff) | ((ColorKey & 0xff) << 16) | (ColorKey & 0xff00ff00);        /* a palette has red and blue the other way round */
        const DWORD *pdwSrc = (const DWORD *) Image.m_pPalette;
        DWORD *pdwDst = (DWORD *) Palette;

        for (i = 0; i < 256; i++) {
            if (pdwSrc[i] == dwKey)
                pdwDst[i] = 0;
            else
                pdwDst[i] = pdwSrc[i];
        }
        ColorKey = 0;
    } else {
        memset(Palette, 0xff, sizeof(Palette));
    }

    if (pPalette) {
        memcpy(pPalette, Palette, sizeof(Palette));
    } else if (Format == D3DFMT_P8) {
        Format = D3DFMT_X8R8G8B8;
        for (i = 0; i < 256; i++) {
            if (Image.m_pPalette[i].peFlags != 0xff) {
                Format = D3DFMT_A8R8G8B8;
                break;
            }
        }
    }

    hr = D3DXCheckTextureRequirements(pDevice, &Width, &Height, &MipLevels, Usage, &Format, Pool);
    if (FAILED(hr))
        goto LDone;
    hr = CreateTexture(Width, Height, MipLevels, Usage, Format, Pool, &pTexture);
    if (FAILED(hr))
        goto LDone;

    pImage = &Image;
    for (uLevel = 0; uLevel < uImageLevels && uLevel < MipLevels; ) {
        hr = GetSurfaceLevel(pTexture, uLevel, &pSurface);
        if (FAILED(hr))
            goto LDone;
        hr = D3DXLoadSurfaceFromMemory(pSurface, pPalette, NULL, pImage->m_pData, pImage->m_Format, pImage->m_RowPitch, Palette, &pImage->m_Rect, Filter, ColorKey);
        if (pSurface) {
            D3DResource_Release(pSurface);
            pSurface = NULL;
        }
        if (FAILED(hr))
            goto LDone;
        uLevel++;
        if (uLevel < uImageLevels)
            pImage = pImage->m_pNextMip;
    }

    if (!bChain) {
        for (; uLevel < MipLevels; uLevel++) {
            hr = GetSurfaceLevel(pTexture, uLevel, &pSurface);
            if (FAILED(hr))
                goto LDone;
            hr = D3DXLoadSurfaceFromMemory(pSurface, pPalette, NULL, pImage->m_pData, pImage->m_Format, pImage->m_RowPitch, Palette, &pImage->m_Rect, MipFilter, ColorKey);
            if (pSurface) {
                D3DResource_Release(pSurface);
                pSurface = NULL;
            }
            if (FAILED(hr))
                goto LDone;
        }
    } else if (uImageLevels < MipLevels) {
        hr = D3DXFilterTexture(pTexture, Palette, uImageLevels - 1, MipFilter);
        if (FAILED(hr))
            goto LDone;
    }

    *ppTexture = pTexture;
    pTexture = NULL;
    hr = S_OK;

LDone:
    if (pSurface)
        D3DResource_Release(pSurface);
    if (pTexture)
        D3DResource_Release(pTexture);
    return hr;
}
