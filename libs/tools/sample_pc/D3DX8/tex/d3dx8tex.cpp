/* d3dx8tex.cpp: the texture functions that a game calls, and the table of picture formats. Microsoft's own part of D3DX; written anew from the library's code. Of the 80 functions of the library's
 * file the game has six; D3DXLoadSurfaceFromFileInMemory and D3DXLoadSurfaceFromResourceA are still to be written, and the linker left the others out. */
#include "cd3dxblt.h"
#include "cd3dxlock.h"

/* Four formats that D3DX uses only for itself; the letters are those of the library's classes for them (CD3DXCodec_D3DX_L16 ...) */
#define D3DFMT_D3DX_L16             ((D3DFORMAT) 0x36314c20)    /* " L16", read from the end */
#define D3DFMT_D3DX_A16L16          ((D3DFORMAT) 0x36314c41)    /* "AL16" */
#define D3DFMT_D3DX_R16G16B16       ((D3DFORMAT) 0x36315220)    /* " R16" */
#define D3DFMT_D3DX_A16R16G16B16    ((D3DFORMAT) 0x36315241)    /* "AR16" */

/* What the numbers of a point mean (names ours) */
enum { KIND_RGB, KIND_PALETTE, KIND_LUMINANCE, KIND_BUMP, KIND_DEPTH };

/* What D3DX knows about a format. The name is the library's, the names of the members are ours */
typedef struct _D3DXFORMAT_INFO {
    D3DFORMAT Format;
    int       Kind;
    UINT      Bits;             /* of one point */
    UINT      LuminanceBits;    /* beside a bump map's two directions; 1 and 2 with a few others, where we do not know what it says */
    UINT      AlphaBits;
    UINT      RedBits;
    UINT      GreenBits;
    UINT      BlueBits;
    BOOL      bCandidate;       /* D3DXFindClosestFormat may choose it (our reading) */
} D3DXFORMAT_INFO;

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

const D3DXFORMAT_INFO *D3DXGetFormatInfo(D3DFORMAT Format)
{
    for (const D3DXFORMAT_INFO *pInfo = g_pD3DXFormatInfo; pInfo < g_pD3DXFormatInfoLim; pInfo++) {
        if (Format == pInfo->Format)
            return pInfo;
    }
    return &g_D3DXFormatUnknown;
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

/* A part of a picture in memory goes into a part of a surface, whatever format and size the two have */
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
