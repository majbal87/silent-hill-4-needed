/* cd3dximage.cpp: reads images from the files that games use (BMP, DIB, JPEG, TGA, PPM, PNG, DDS), and writes BMP, DIB and DDS. Load is the way in: it tries one Load... function after the other until one accepts the
 * file. Each of them fills m_Format, the size and the pitches; m_pData and the palette are asked for only if m_bLoadData is set (TGA, PPM and DDS fill m_pData anyway). They return an error at the first thing
 * that does not fit, and Load clears away what they made.
 * JPEG and PNG are read by libjpeg and libpng. Microsoft's own part of D3DX; written anew from the library's code, after the Xbox version in libs/xbox/D3DX8/tex/cd3dximage.cpp. */
#include <windows.h>
#include <ddraw.h>                  /* the head of a DDS file is a DDSURFACEDESC2 of DirectDraw */
#include <stdio.h>
#include <math.h>
#include <ctype.h>
#include <setjmp.h>
#undef FAR
#define XMD_H                       /* the types INT16 and INT32 are there already, from Windows */
#define PNG_READ_SWAP_SUPPORTED     /* the PC's D3DX has kept this part of libpng, the Xbox's has not */
#include "png/png.h"
#include "jpeg/jpeglib.h"
#include "cd3dximage.h"
#include "cd3dxblt.h"
#include "cd3dxfile.h"
#include "d3dxformat.h"

using namespace D3DX;

BOOL isMMXprocessor();              /* math/cpudetect.cpp */

#define BMP_MAGIC       0x4d42          /* "BM", the first two bytes of a BMP file */

/* The byte behind a 0 in a packed BMP says what comes; 3 and more: so many pixels as they are */
#define RLE_END_OF_ROW      0
#define RLE_END_OF_IMAGE    1
#define RLE_DELTA           2           /* two bytes follow: so many pixels to the right, so many rows up */

/* For each kind of file that Save writes: the formats it can hold */
static D3DFORMAT g_pBMPFormats[] = { D3DFMT_P8, D3DFMT_L8, D3DFMT_R3G3B2, D3DFMT_R8G8B8, D3DFMT_UNKNOWN };

static D3DFORMAT g_pDDSFormats[] = {
    D3DFMT_R8G8B8, D3DFMT_A8R8G8B8, D3DFMT_X8R8G8B8, D3DFMT_R5G6B5, D3DFMT_X1R5G5B5, D3DFMT_A8P8, D3DFMT_P8, D3DFMT_A1R5G5B5, D3DFMT_A4R4G4B4, D3DFMT_R3G3B2, D3DFMT_A8, D3DFMT_A8R3G3B2,
    D3DFMT_X4R4G4B4, D3DFMT_A2B10G10R10, D3DFMT_G16R16, D3DFMT_L8, D3DFMT_A8L8, D3DFMT_A4L4, D3DFMT_V8U8, D3DFMT_L6V5U5, D3DFMT_X8L8V8U8, D3DFMT_Q8W8V8U8, D3DFMT_V16U16, D3DFMT_W11V11U10,
    D3DFMT_A2W10V10U10, D3DFMT_UYVY, D3DFMT_YUY2, D3DFMT_DXT1, D3DFMT_DXT2, D3DFMT_DXT3, D3DFMT_DXT4, D3DFMT_DXT5, D3DFMT_D16_LOCKABLE, D3DFMT_UNKNOWN
};

/* How a DDS file says which format it has (the name of the structure is ours) */
struct DDSFORMATDDPF {
    D3DFORMAT     Format;
    DDPIXELFORMAT ddpf;
};

#define DDPF_ENTRY(Format, dwFlags, dwFourCC, dwBits, dwR, dwG, dwB, dwA) { Format, { sizeof(DDPIXELFORMAT), dwFlags, dwFourCC, dwBits, dwR, dwG, dwB, dwA } }

static DDSFORMATDDPF g_pDDSFormatDDPF[] = {
    DDPF_ENTRY(D3DFMT_R8G8B8,       DDPF_RGB,                                 0,           24, 0x00ff0000, 0x0000ff00, 0x000000ff,          0),
    DDPF_ENTRY(D3DFMT_A8R8G8B8,     DDPF_RGB | DDPF_ALPHAPIXELS,              0,           32, 0x00ff0000, 0x0000ff00, 0x000000ff, 0xff000000),
    DDPF_ENTRY(D3DFMT_X8R8G8B8,     DDPF_RGB,                                 0,           32, 0x00ff0000, 0x0000ff00, 0x000000ff,          0),
    DDPF_ENTRY(D3DFMT_R5G6B5,       DDPF_RGB,                                 0,           16, 0x0000f800, 0x000007e0, 0x0000001f,          0),
    DDPF_ENTRY(D3DFMT_X1R5G5B5,     DDPF_RGB,                                 0,           16, 0x00007c00, 0x000003e0, 0x0000001f,          0),
    DDPF_ENTRY(D3DFMT_A8P8,         DDPF_PALETTEINDEXED8 | DDPF_ALPHAPIXELS,  0,           16,          0,          0,          0, 0x0000ff00),
    DDPF_ENTRY(D3DFMT_P8,           DDPF_PALETTEINDEXED8,                     0,           8,           0,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_A1R5G5B5,     DDPF_RGB | DDPF_ALPHAPIXELS,              0,           16, 0x00007c00, 0x000003e0, 0x0000001f, 0x00008000),
    DDPF_ENTRY(D3DFMT_A4R4G4B4,     DDPF_RGB | DDPF_ALPHAPIXELS,              0,           16, 0x00000f00, 0x000000f0, 0x0000000f, 0x0000f000),
    DDPF_ENTRY(D3DFMT_R3G3B2,       DDPF_RGB,                                 0,           8,  0x000000e0, 0x0000001c, 0x00000003,          0),
    DDPF_ENTRY(D3DFMT_A8,           DDPF_ALPHA,                               0,           8,           0,          0,          0, 0x000000ff),
    DDPF_ENTRY(D3DFMT_A8R3G3B2,     DDPF_RGB | DDPF_ALPHAPIXELS,              0,           16, 0x000000e0, 0x0000001c, 0x00000003, 0x0000ff00),
    DDPF_ENTRY(D3DFMT_X4R4G4B4,     DDPF_RGB,                                 0,           16, 0x00000f00, 0x000000f0, 0x0000000f,          0),
    DDPF_ENTRY(D3DFMT_A2B10G10R10,  DDPF_RGB | DDPF_ALPHAPIXELS,              0,           32, 0x3ff00000, 0x000ffc00, 0x000003ff, 0xc0000000),
    DDPF_ENTRY(D3DFMT_G16R16,       DDPF_RGB,                                 0,           32, 0x0000ffff, 0xffff0000,          0,          0),
    DDPF_ENTRY(D3DFMT_L8,           DDPF_LUMINANCE,                           0,           8,  0x000000ff,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_A8L8,         DDPF_LUMINANCE | DDPF_ALPHAPIXELS,        0,           16, 0x000000ff,          0,          0, 0x0000ff00),
    DDPF_ENTRY(D3DFMT_A4L4,         DDPF_LUMINANCE | DDPF_ALPHAPIXELS,        0,           8,  0x0000000f,          0,          0, 0x000000f0),
    DDPF_ENTRY(D3DFMT_V8U8,         DDPF_BUMPDUDV,                            0,           16, 0x000000ff, 0x0000ff00,          0,          0),
    DDPF_ENTRY(D3DFMT_L6V5U5,       DDPF_BUMPLUMINANCE,                       0,           16, 0x0000001f, 0x000003e0, 0x0000fc00,          0),
    DDPF_ENTRY(D3DFMT_X8L8V8U8,     DDPF_BUMPLUMINANCE,                       0,           32, 0x000000ff, 0x0000ff00, 0x00ff0000,          0),
    DDPF_ENTRY(D3DFMT_Q8W8V8U8,     DDPF_BUMPDUDV,                            0,           32, 0x000000ff, 0x0000ff00, 0x00ff0000, 0xff000000),
    DDPF_ENTRY(D3DFMT_V16U16,       DDPF_BUMPDUDV,                            0,           32, 0x0000ffff, 0xffff0000,          0,          0),
    DDPF_ENTRY(D3DFMT_W11V11U10,    DDPF_BUMPDUDV,                            0,           32, 0x000003ff, 0x001ffc00, 0xffe00000,          0),
    DDPF_ENTRY(D3DFMT_A2W10V10U10,  DDPF_BUMPDUDV | DDPF_ALPHAPIXELS,         0,           32, 0x3ff00000, 0x000ffc00, 0x000003ff, 0xc0000000),
    DDPF_ENTRY(D3DFMT_UYVY,         DDPF_FOURCC,                              D3DFMT_UYVY, 0,           0,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_YUY2,         DDPF_FOURCC,                              D3DFMT_YUY2, 0,           0,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_DXT1,         DDPF_FOURCC,                              D3DFMT_DXT1, 0,           0,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_DXT2,         DDPF_FOURCC,                              D3DFMT_DXT2, 0,           0,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_DXT3,         DDPF_FOURCC,                              D3DFMT_DXT3, 0,           0,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_DXT4,         DDPF_FOURCC,                              D3DFMT_DXT4, 0,           0,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_DXT5,         DDPF_FOURCC,                              D3DFMT_DXT5, 0,           0,          0,          0,          0),
    DDPF_ENTRY(D3DFMT_D16_LOCKABLE, DDPF_ZBUFFER,                             0,           16,          0, 0x0000ffff,          0,          0),
    DDPF_ENTRY(D3DFMT_UNKNOWN,      0,                                        0,           0,           0,          0,          0,          0),
};

CD3DXImage::CD3DXImage()
{
    m_Format = D3DFMT_UNKNOWN;
    m_pData = NULL;
    m_pPalette = NULL;
    m_bFreeData = FALSE;
    m_bFreePalette = FALSE;
    m_pNextMip = NULL;
    m_pNextFace = NULL;
}

CD3DXImage::~CD3DXImage()
{
    if (m_pData && m_bFreeData)
        delete[] m_pData;
    if (m_pPalette && m_bFreePalette)
        delete[] m_pPalette;
    if (m_pNextMip)
        delete m_pNextMip;
    if (m_pNextFace)
        delete m_pNextFace;
}

/* Makes the object stand for an image that lies in memory already (a locked surface), so that Save can write it. The pixels stay where they are and are not ours */
HRESULT CD3DXImage::Initialize(D3DX_BLT *pBlt)
{
    if (m_pData && m_bFreeData)
        delete[] m_pData;
    if (m_pPalette && m_bFreePalette)
        delete[] m_pPalette;

    m_Format = pBlt->Format;
    m_pData = pBlt->pData;
    m_pPalette = (PALETTEENTRY *) pBlt->pPalette;
    m_Box = pBlt->Box;
    m_RowPitch = pBlt->RowPitch;
    m_SlicePitch = pBlt->SlicePitch;

    /* DXT is made of blocks of 4 x 4 pixels, YUV of pairs: begin where one begins */
    switch (m_Format) {
    case D3DFMT_DXT1:
    case D3DFMT_DXT2:
    case D3DFMT_DXT3:
    case D3DFMT_DXT4:
    case D3DFMT_DXT5:
        m_Box.Left &= ~3;
        m_Box.Top &= ~3;
        break;

    case D3DFMT_UYVY:
    case D3DFMT_YUY2:
        m_Box.Left &= ~1;
        break;
    }

    m_Width = m_Box.Right - m_Box.Left;
    m_Height = m_Box.Bottom - m_Box.Top;
    m_Depth = m_Box.Back - m_Box.Front;
    m_bFreeData = FALSE;
    m_bFreePalette = FALSE;
    return S_OK;
}

/* An image of 1, 4, 8, 16, 24 or 32 bits a pixel, as in a BMP file without its first 14 bytes, packed (RLE) or not. Goes out as P8 (1, 4, 8 bits) or with as many bits as it has.
 * A BMP has its lowest row first, unless its height is negative: the rows are turned round. The packed forms are unpacked without a look at the limits of the file or of the row, so a broken file can write over
 * other memory */
HRESULT CD3DXImage::LoadDIB(const void *pData, DWORD cbData)
{
    if (cbData < sizeof(BITMAPINFOHEADER))
        return E_FAIL;

    const BITMAPINFOHEADER *pbi = (const BITMAPINFOHEADER *) pData;

    if (pbi->biSize < sizeof(BITMAPINFOHEADER))
        return E_FAIL;

    DWORD dwWidth = pbi->biWidth;
    DWORD dwHeight = pbi->biHeight > 0 ? pbi->biHeight : -pbi->biHeight;
    DWORD dwColors = pbi->biClrUsed;

    if (pbi->biBitCount <= 8 && dwColors == 0)
        dwColors = 1 << pbi->biBitCount;

    DWORD dwOffset = pbi->biSize + dwColors * sizeof(RGBQUAD);

    if (dwOffset > cbData)
        return E_FAIL;
    if (pbi->biPlanes != 1)
        return E_FAIL;
    if (pbi->biHeight < 0 && pbi->biCompression != BI_RGB && pbi->biCompression != BI_BITFIELDS)
        return E_FAIL;

    D3DFORMAT Format = D3DFMT_UNKNOWN;

    switch (pbi->biCompression) {
    case BI_RGB:
    case BI_RLE8:
    case BI_RLE4:
        switch (pbi->biBitCount) {
        case 1:
        case 4:
        case 8:  Format = D3DFMT_P8; break;
        case 16: Format = D3DFMT_X1R5G5B5; break;
        case 24: Format = D3DFMT_R8G8B8; break;
        case 32: Format = D3DFMT_X8R8G8B8; break;
        }
        break;

    case BI_BITFIELDS: {
        DWORD R, G, B, A;

        if (pbi->biSize < sizeof(BITMAPV4HEADER)) {
            const DWORD *pMask = (const DWORD *) ((const BYTE *) pbi + pbi->biSize);

            B = pMask[2];
            G = pMask[1];
            R = pMask[0];
            A = 0;
        } else {
            const BITMAPV4HEADER *pbi4 = (const BITMAPV4HEADER *) pbi;

            B = pbi4->bV4BlueMask;
            G = pbi4->bV4GreenMask;
            R = pbi4->bV4RedMask;
            A = pbi4->bV4AlphaMask;
        }

        /* which of Direct3D's formats has its bits at these places? */
        switch (pbi->biBitCount) {
        case 16:
            if (B == 0xff && G == 0xff && R == 0xff && A == 0xff00)
                Format = D3DFMT_A8L8;
            else if (B == 0x1f && G == 0x7e0 && R == 0xf800 && A == 0)
                Format = D3DFMT_R5G6B5;
            else if (B == 0x1f && G == 0x3e0 && R == 0x7c00 && A == 0)
                Format = D3DFMT_X1R5G5B5;
            else if (B == 0x1f && G == 0x3e0 && R == 0x7c00 && A == 0x8000)
                Format = D3DFMT_A1R5G5B5;
            else if (B == 0xf && G == 0xf0 && R == 0xf00 && A == 0xf000)
                Format = D3DFMT_A4R4G4B4;
            else if (B == 0x3 && G == 0x1c && R == 0xe0 && A == 0xff00)
                Format = D3DFMT_A8R3G3B2;
            else if (B == 0xf && G == 0xf0 && R == 0xf00 && A == 0)
                Format = D3DFMT_X4R4G4B4;
            break;

        case 24:
            if (B == 0xff && G == 0xff00 && R == 0xff0000 && A == 0)
                Format = D3DFMT_R8G8B8;
            break;

        case 32:
            if (B == 0xff && G == 0xff00 && R == 0xff0000 && A == 0)
                Format = D3DFMT_X8R8G8B8;
            else if (B == 0xff && G == 0xff00 && R == 0xff0000 && A == 0xff000000)
                Format = D3DFMT_A8R8G8B8;
            else if (B == 0x3ff00000 && G == 0xffc00 && R == 0x3ff && A == 0xc0000000)
                Format = D3DFMT_A2B10G10R10;
            else if (B == 0 && G == 0xffff0000 && R == 0xffff && A == 0)
                Format = D3DFMT_G16R16;
            break;
        }
        break;
    }

    default:
        return E_NOTIMPL;
    }

    if (Format == D3DFMT_UNKNOWN)
        return E_FAIL;

    if (m_bLoadData && Format == D3DFMT_P8) {
        DWORD dwEntries = pbi->biClrUsed;

        if (dwEntries == 0)
            dwEntries = 1 << pbi->biBitCount;

        m_bFreePalette = TRUE;
        m_pPalette = new PALETTEENTRY[256];
        if (!m_pPalette)
            return E_OUTOFMEMORY;

        const RGBQUAD *pQuad = (const RGBQUAD *) ((const BYTE *) pbi + pbi->biSize);
        DWORD i;

        for (i = 0; i < dwEntries; i++, pQuad++) {
            m_pPalette[i].peRed = pQuad->rgbRed;
            m_pPalette[i].peGreen = pQuad->rgbGreen;
            m_pPalette[i].peBlue = pQuad->rgbBlue;
            m_pPalette[i].peFlags = 0xff;
        }
        for (i = dwEntries; i < 256; i++) {
            m_pPalette[i].peRed = 0xff;
            m_pPalette[i].peGreen = 0xff;
            m_pPalette[i].peBlue = 0xff;
            m_pPalette[i].peFlags = 0xff;
        }
    }

    /* bytes of a row: as we keep it, and in the file (there each row fills whole groups of four) */
    DWORD dwRow, dwSrcPitch;

    switch (pbi->biBitCount) {
    case 1:  dwRow = dwWidth; dwSrcPitch = (((dwWidth + 7) >> 3) + 3) & ~3; break;
    case 4:  dwRow = dwWidth; dwSrcPitch = (((dwWidth + 1) >> 1) + 3) & ~3; break;
    default: dwRow = dwWidth * (pbi->biBitCount >> 3); dwSrcPitch = (dwRow + 3) & ~3; break;
    }

    m_Format = Format;
    m_RowPitch = (dwRow + 3) & ~3;
    m_SlicePitch = 0;
    m_Width = dwWidth;
    m_Height = dwHeight;
    m_Depth = 1;

    if (m_bLoadData) {
        if (pbi->biHeight < 0 && pbi->biBitCount >= 8) {
            /* the top row stands first: the image can stay where it is */
            m_bFreeData = FALSE;
            m_pData = (BYTE *) pbi + dwOffset;
            return S_OK;
        }

        m_bFreeData = TRUE;
        m_pData = new BYTE[m_RowPitch * dwHeight];
        if (!m_pData)
            return E_OUTOFMEMORY;

        const BYTE *pSrc = (const BYTE *) pbi + dwOffset;
        BYTE *pBase = (BYTE *) m_pData;
        BYTE *pDst;
        int iPitch;

        if (pbi->biHeight < 0) {
            iPitch = m_RowPitch;
            pDst = pBase;
        } else {
            iPitch = -(int) m_RowPitch;
            pDst = pBase + (dwHeight - 1) * m_RowPitch;
        }

        BYTE *pLine = pDst;
        BYTE *pEnd = pBase + dwHeight * m_RowPitch;

        if (pbi->biCompression == BI_RLE4) {
            while (pDst >= pBase) {
                if (pSrc[0] == 0) {
                    switch (pSrc[1]) {
                    case RLE_END_OF_ROW:
                        pLine -= m_RowPitch;
                        pDst = pLine;
                        break;
                    case RLE_END_OF_IMAGE:  /* a place in front of the memory ends the loop */
                        pDst = pBase - m_RowPitch;
                        break;
                    case RLE_DELTA:
                        pDst += pSrc[2] - pSrc[3] * m_RowPitch;
                        pSrc += 2;
                        break;
                    default:                /* pixels as they are */
                        for (int i = 0; i < pSrc[1]; i++)
                            pDst[i] = (i & 1) ? pSrc[(i >> 1) + 2] & 0x0f : pSrc[(i >> 1) + 2] >> 4;
                        pDst += pSrc[1];
                        pSrc += ((pSrc[1] >> 1) + 1) & ~1;
                        break;
                    }
                } else {                    /* two colours in turn */
                    for (int i = 0; i < pSrc[0]; i++)
                        pDst[i] = (i & 1) ? pSrc[1] & 0x0f : pSrc[1] >> 4;
                    pDst += pSrc[0];
                }
                pSrc += 2;
            }
        } else if (pbi->biCompression == BI_RLE8) {
            while (pDst >= pBase) {
                if (pSrc[0] == 0) {
                    switch (pSrc[1]) {
                    case RLE_END_OF_ROW:
                        pLine -= m_RowPitch;
                        pDst = pLine;
                        break;
                    case RLE_END_OF_IMAGE:
                        pDst = pBase - m_RowPitch;
                        break;
                    case RLE_DELTA:
                        pDst += pSrc[2] - pSrc[3] * m_RowPitch;
                        pSrc += 2;
                        break;
                    default:
                        memcpy(pDst, pSrc + 2, pSrc[1]);
                        pDst += pSrc[1];
                        pSrc += (pSrc[1] + 1) & ~1;
                        break;
                    }
                } else {
                    memset(pDst, pSrc[1], pSrc[0]);
                    pDst += pSrc[0];
                }
                pSrc += 2;
            }
        } else if (pbi->biBitCount == 1) {
            while (pDst >= pBase && pDst < pEnd) {
                for (DWORD x = 0; x < dwWidth; x++)
                    pDst[x] = (pSrc[x >> 3] >> (7 - (x & 7))) & 1;
                pDst += iPitch;
                pSrc += dwSrcPitch;
            }
        } else if (pbi->biBitCount == 4) {
            while (pDst >= pBase && pDst < pEnd) {
                for (DWORD x = 0; x < dwWidth; x++)
                    pDst[x] = (x & 1) ? pSrc[x >> 1] & 0x0f : pSrc[x >> 1] >> 4;
                pDst += iPitch;
                pSrc += dwSrcPitch;
            }
        } else {
            while (pDst >= pBase && pDst < pEnd) {
                memcpy(pDst, pSrc, dwRow);
                pDst += iPitch;
                pSrc += dwSrcPitch;
            }
        }
    }
    return S_OK;
}

/* Writes the image as a BMP file, or without its first 14 bytes. Save has made sure that it has one of the formats in g_pBMPFormats; R3G3B2 and L8 get a palette that says the same. The answers of WriteFile are not
 * looked at. The linker left this out of the game, with the two other functions that write */
HRESULT CD3DXImage::SaveDIB(HANDLE hFile, BOOL bFileHeader)
{
    BYTE Zero[4] = { 0, 0, 0, 0 };
    BYTE Two[4] = { 0x00, 0x55, 0xaa, 0xff };                                       /* a number of two bits, as one of eight */
    BYTE Three[8] = { 0x00, 0x24, 0x49, 0x6d, 0x92, 0xb6, 0xdb, 0xff };             /* of three bits */
    BITMAPV4HEADER bih;
    RGBQUAD Palette[256];
    DWORD cbPalette = 0;
    DWORD cb;
    UINT i;

    memset(&bih, 0, sizeof(bih));

    switch (m_Format) {
    case D3DFMT_R8G8B8:
        bih.bV4Size = sizeof(BITMAPINFOHEADER);
        bih.bV4V4Compression = BI_RGB;
        bih.bV4BitCount = 24;
        break;

    case D3DFMT_R3G3B2:
        bih.bV4Size = sizeof(BITMAPINFOHEADER);
        bih.bV4V4Compression = BI_RGB;
        bih.bV4BitCount = 8;
        cbPalette = sizeof(Palette);
        for (i = 0; i < 256; i++) {
            Palette[i].rgbRed = Three[i >> 5];
            Palette[i].rgbGreen = Three[(i >> 2) & 7];
            Palette[i].rgbBlue = Two[i & 3];
            Palette[i].rgbReserved = 0;
        }
        break;

    case D3DFMT_P8:
        bih.bV4Size = sizeof(BITMAPINFOHEADER);
        bih.bV4V4Compression = BI_RGB;
        bih.bV4BitCount = 8;
        cbPalette = sizeof(Palette);
        for (i = 0; i < 256; i++) {
            Palette[i].rgbRed = m_pPalette[i].peRed;
            Palette[i].rgbGreen = m_pPalette[i].peGreen;
            Palette[i].rgbBlue = m_pPalette[i].peBlue;
            Palette[i].rgbReserved = 0;
        }
        break;

    case D3DFMT_L8:
        bih.bV4Size = sizeof(BITMAPINFOHEADER);
        bih.bV4V4Compression = BI_RGB;
        bih.bV4BitCount = 8;
        cbPalette = sizeof(Palette);
        for (i = 0; i < 256; i++) {
            Palette[i].rgbRed = (BYTE) i;
            Palette[i].rgbGreen = (BYTE) i;
            Palette[i].rgbBlue = (BYTE) i;
            Palette[i].rgbReserved = 0;
        }
        break;

    default:
        return E_FAIL;
    }

    bih.bV4Width = m_Width;
    bih.bV4Height = m_Height;
    bih.bV4Planes = 1;
    bih.bV4XPelsPerMeter = 2834;            /* 72 pixels to an inch */
    bih.bV4YPelsPerMeter = 2834;

    /* each row fills whole groups of four bytes, and so does the file */
    UINT uBytes = bih.bV4BitCount >> 3;
    DWORD cbRow = m_Width * uBytes;
    DWORD cbPitch = (cbRow + 3) & ~3;
    DWORD cbFile = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + cbPalette + m_Height * cbPitch;
    DWORD cbPad = ((cbFile + 3) & ~3) - cbFile;

    BITMAPFILEHEADER bfh;

    memset(&bfh, 0, sizeof(bfh));
    bfh.bfType = BMP_MAGIC;
    bfh.bfSize = cbFile + cbPad;
    bfh.bfOffBits = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER) + cbPalette;

    if (bFileHeader)
        WriteFile(hFile, &bfh, sizeof(bfh), &cb, NULL);
    WriteFile(hFile, &bih, sizeof(BITMAPINFOHEADER), &cb, NULL);
    if (cbPalette)
        WriteFile(hFile, Palette, cbPalette, &cb, NULL);

    /* the lowest row first */
    BYTE *pFirst = (BYTE *) m_pData + m_Box.Top * m_RowPitch + m_Box.Left * uBytes;

    for (BYTE *pb = pFirst + (m_Height - 1) * m_RowPitch; pb >= pFirst; pb -= m_RowPitch) {
        WriteFile(hFile, pb, cbRow, &cb, NULL);
        if (cbRow < cbPitch)
            WriteFile(hFile, Zero, cbPitch - cbRow, &cb, NULL);
    }
    if (cbPad)
        WriteFile(hFile, Zero, cbPad, &cb, NULL);
    return S_OK;
}

/* ---- JPEG: libjpeg does the work; here are the functions that it calls back. Its structures come first in ours, so a pointer to the one is a pointer to the other */

struct d3dx_jpeg_error {
    jpeg_error_mgr pub;
    jmp_buf jmpbuf;                 /* where to go on after an error */
};

struct d3dx_jpeg_source {
    jpeg_source_mgr pub;
    const JOCTET *pData;
    size_t cbData;
};

/* libjpeg expects that this never returns: back to the setjmp in LoadJPG */
static void d3dx_jpeg_error_exit(j_common_ptr cinfo)
{
    (*cinfo->err->output_message)(cinfo);
    longjmp(((d3dx_jpeg_error *) cinfo->err)->jmpbuf, 1);
}

static void d3dx_jpeg_ignore_message(j_common_ptr cinfo)
{
}

static void d3dx_jpeg_output_message(j_common_ptr cinfo)
{
    char buffer[JMSG_LENGTH_MAX];

    (*cinfo->err->format_message)(cinfo, buffer);       /* what then becomes of the text was left out of this version */
}

static void d3dx_jpeg_init_source(j_decompress_ptr cinfo)
{
}

/* The whole file at once. If libjpeg asks a second time, because the file is cut off, it gets the beginning again */
static boolean d3dx_jpeg_fill_input_buffer(j_decompress_ptr cinfo)
{
    d3dx_jpeg_source *src = (d3dx_jpeg_source *) cinfo->src;

    src->pub.next_input_byte = src->pData;
    src->pub.bytes_in_buffer = src->cbData;
    return TRUE;
}

static void d3dx_jpeg_skip_input_data(j_decompress_ptr cinfo, long num_bytes)
{
    d3dx_jpeg_source *src = (d3dx_jpeg_source *) cinfo->src;

    src->pub.next_input_byte += num_bytes;
    src->pub.bytes_in_buffer -= num_bytes;
}

static void d3dx_jpeg_term_source(j_decompress_ptr cinfo)
{
}

/* JPEG: goes out as X8R8G8B8, or as L8 if it is grey. Without MMX libjpeg takes the faster, less exact way to work out the blocks (JDCT_IFAST). Nobody sees its messages: up to jpeg_start_decompress
 * they are dropped at once, afterwards their text is made and then dropped */
HRESULT CD3DXImage::LoadJPG(const void *pData, DWORD cbData)
{
    HRESULT hr;
    d3dx_jpeg_error jerr;
    jpeg_decompress_struct cinfo;
    d3dx_jpeg_source *src;
    JSAMPARRAY buffer;

    cinfo.err = jpeg_std_error(&jerr.pub);
    jerr.pub.error_exit = d3dx_jpeg_error_exit;
    jerr.pub.output_message = d3dx_jpeg_ignore_message;

    if (setjmp(jerr.jmpbuf)) {
        hr = E_FAIL;
        goto LDone;
    }

    jpeg_create_decompress(&cinfo);

    src = (d3dx_jpeg_source *) (*cinfo.mem->alloc_small)((j_common_ptr) &cinfo, JPOOL_PERMANENT, sizeof(d3dx_jpeg_source));
    cinfo.src = &src->pub;
    src->pub.init_source = d3dx_jpeg_init_source;
    src->pub.fill_input_buffer = d3dx_jpeg_fill_input_buffer;
    src->pub.skip_input_data = d3dx_jpeg_skip_input_data;
    src->pub.resync_to_restart = jpeg_resync_to_restart;
    src->pub.term_source = d3dx_jpeg_term_source;
    src->pub.bytes_in_buffer = 0;
    src->pub.next_input_byte = NULL;
    src->cbData = cbData;
    src->pData = (const JOCTET *) pData;

    jpeg_read_header(&cinfo, TRUE);

    if (!isMMXprocessor())
        cinfo.dct_method = JDCT_IFAST;

    jerr.pub.output_message = d3dx_jpeg_output_message;
    jpeg_start_decompress(&cinfo);

    switch (cinfo.output_components) {
    case 1:
        m_Format = D3DFMT_L8;
        m_RowPitch = cinfo.output_width;
        break;
    case 3:
        m_Format = D3DFMT_X8R8G8B8;
        m_RowPitch = cinfo.output_width * 4;
        break;
    default:
        hr = E_FAIL;
        goto LDone;
    }

    m_SlicePitch = 0;
    m_Width = cinfo.output_width;
    m_Height = cinfo.output_height;
    m_Depth = 1;

    if (!m_bLoadData) {
        hr = S_OK;
        goto LDone;
    }
    m_bFreeData = TRUE;

    m_pData = new BYTE[m_RowPitch * cinfo.output_height];
    if (!m_pData) {
        hr = E_OUTOFMEMORY;
        goto LDone;
    }

    buffer = (*cinfo.mem->alloc_sarray)((j_common_ptr) &cinfo, JPOOL_IMAGE, cinfo.output_width * cinfo.output_components, 1);
    if (!buffer) {
        hr = E_OUTOFMEMORY;
        goto LDone;
    }

    if (m_Format == D3DFMT_L8) {
        BYTE *pDst = (BYTE *) m_pData;

        while (cinfo.output_scanline < cinfo.output_height) {
            jpeg_read_scanlines(&cinfo, buffer, 1);
            memcpy(pDst, buffer[0], cinfo.output_width);
            pDst += cinfo.output_width;
        }
    } else if (m_Format == D3DFMT_X8R8G8B8) {
        DWORD *pDst = (DWORD *) m_pData;

        while (cinfo.output_scanline < cinfo.output_height) {
            jpeg_read_scanlines(&cinfo, buffer, 1);

            const BYTE *pSrc = buffer[0];
            DWORD *pEnd = pDst + cinfo.output_width;

            while (pDst < pEnd) {
                *pDst++ = (pSrc[0] << 16) | (pSrc[1] << 8) | pSrc[2];
                pSrc += 3;
            }
        }
    }

    jpeg_finish_decompress(&cinfo);
    hr = S_OK;

LDone:
    jpeg_destroy_decompress(&cinfo);
    return hr;
}

#pragma pack(push, 1)
struct TGAHEADER {
    BYTE IDLength;              /* +00: bytes of the text behind the head */
    BYTE ColorMapType;          /* +01: is there a palette? */
    BYTE ImageType;             /* +02: TGA_PALETTE, TGA_COLOR or TGA_GREY, and perhaps TGA_PACKED */
    WORD ColorMapFirst;         /* +03 */
    WORD ColorMapLength;        /* +05 */
    BYTE ColorMapBits;          /* +07 */
    WORD XOrigin;
    WORD YOrigin;
    WORD Width;                 /* +0c */
    WORD Height;                /* +0e */
    BYTE PixelDepth;            /* +10: bits of a pixel */
    BYTE ImageDescriptor;       /* +11: TGA_RIGHT_TO_LEFT, TGA_TOP_TO_BOTTOM; the low four bits, the number of alpha bits, are not looked at */
};
#pragma pack(pop)

#define TGA_PALETTE         1
#define TGA_COLOR           2
#define TGA_GREY            3
#define TGA_KIND_MASK       3
#define TGA_PACKED          8
#define TGA_RIGHT_TO_LEFT   0x10
#define TGA_TOP_TO_BOTTOM   0x20

/* TGA: a head, a text, a palette, and the pixels in one of four orders, packed or not. A TGA has no mark by which it can be known; Load tries it after all kinds that have one */
HRESULT CD3DXImage::LoadTGA(const void *pData, DWORD cbData)
{
    if (cbData < sizeof(TGAHEADER))
        return E_FAIL;

    const TGAHEADER *pTga = (const TGAHEADER *) pData;

    if (pTga->ColorMapType & ~1)
        return E_FAIL;
    if (pTga->ImageType & ~(TGA_KIND_MASK | TGA_PACKED))
        return E_FAIL;
    if (!pTga->Width || !pTga->Height)
        return E_FAIL;

    D3DFORMAT Format, PaletteFormat = D3DFMT_UNKNOWN;
    UINT uPaletteBytes = ((UINT) pTga->ColorMapBits + 7) / 8;

    if (pTga->ColorMapType) {
        switch (pTga->ColorMapBits) {
        case 15: PaletteFormat = D3DFMT_X1R5G5B5; break;
        case 16: PaletteFormat = D3DFMT_A1R5G5B5; break;
        case 24: PaletteFormat = D3DFMT_R8G8B8; break;
        case 32: PaletteFormat = D3DFMT_A8R8G8B8; break;
        default: return E_FAIL;
        }
    }

    UINT uBytes = ((UINT) pTga->PixelDepth + 7) / 8;

    switch (pTga->ImageType & TGA_KIND_MASK) {
    case TGA_PALETTE:
        if (!pTga->ColorMapType)
            return E_FAIL;
        if (pTga->PixelDepth != 8)
            return E_FAIL;
        Format = D3DFMT_P8;
        break;

    case TGA_COLOR:
        switch (pTga->PixelDepth) {
        case 15: Format = D3DFMT_X1R5G5B5; break;
        case 16: Format = D3DFMT_A1R5G5B5; break;
        case 24: Format = D3DFMT_R8G8B8; break;
        case 32: Format = D3DFMT_A8R8G8B8; break;
        default: return E_FAIL;
        }
        break;

    case TGA_GREY:
        if (pTga->PixelDepth != 8)
            return E_FAIL;
        Format = D3DFMT_L8;
        break;

    default:
        return E_FAIL;
    }

    BOOL bPacked = pTga->ImageType & TGA_PACKED;
    BOOL bTopDown = (pTga->ImageDescriptor & TGA_TOP_TO_BOTTOM) == TGA_TOP_TO_BOTTOM;
    BOOL bLeftRight = (pTga->ImageDescriptor & TGA_RIGHT_TO_LEFT) != TGA_RIGHT_TO_LEFT;
    const BYTE *pb = (const BYTE *) pData + sizeof(TGAHEADER);

    cbData -= sizeof(TGAHEADER);
    if (cbData < pTga->IDLength)
        return E_FAIL;
    pb += pTga->IDLength;
    cbData -= pTga->IDLength;

    UINT cbPalette = pTga->ColorMapLength * uPaletteBytes;

    if (cbData < cbPalette)
        return E_FAIL;

    if (m_bLoadData && Format == D3DFMT_P8) {
        if (pTga->ColorMapFirst + pTga->ColorMapLength > 256)
            return E_FAIL;

        m_pPalette = new PALETTEENTRY[256];
        if (!m_pPalette)
            return E_OUTOFMEMORY;
        m_bFreePalette = TRUE;
        memset(m_pPalette, 0xff, 256 * sizeof(PALETTEENTRY));

        const BYTE *pbColor = pb;
        PALETTEENTRY *pEntry = m_pPalette + pTga->ColorMapFirst;
        PALETTEENTRY *pLast = pEntry + pTga->ColorMapLength;

        while (pEntry < pLast) {
            DWORD r, g, b, a, dw;

            switch (PaletteFormat) {
            case D3DFMT_R8G8B8:
                a = 0xff;
                r = pbColor[2];
                g = pbColor[1];
                b = pbColor[0];
                pbColor += 3;
                break;

            case D3DFMT_A8R8G8B8:
                dw = *(const DWORD *) pbColor;
                a = dw >> 24;
                r = (dw >> 16) & 0xff;
                g = (dw >> 8) & 0xff;
                b = dw & 0xff;
                pbColor += 4;
                break;

            case D3DFMT_X1R5G5B5:
                dw = *(const WORD *) pbColor;
                a = 0xff;
                r = (dw >> 10) & 0x1f;
                g = (dw >> 5) & 0x1f;
                b = dw & 0x1f;
                r = (r << 3) | (r >> 2);
                g = (g << 3) | (g >> 2);
                b = (b << 3) | (b >> 2);
                pbColor += 2;
                break;

            case D3DFMT_A1R5G5B5:
                dw = *(const WORD *) pbColor;
                a = 0xff * (dw >> 15);
                r = (dw >> 10) & 0x1f;
                g = (dw >> 5) & 0x1f;
                b = dw & 0x1f;
                r = (r << 3) | (r >> 2);
                g = (g << 3) | (g >> 2);
                b = (b << 3) | (b >> 2);
                pbColor += 2;
                break;
            }
            pEntry->peRed = (BYTE) r;
            pEntry->peGreen = (BYTE) g;
            pEntry->peBlue = (BYTE) b;
            pEntry->peFlags = (BYTE) a;
            pEntry++;
        }
    }
    pb += cbPalette;
    cbData -= cbPalette;

    UINT cbPicture = pTga->Width * pTga->Height * uBytes;

    m_Format = Format;
    m_pData = (void *) pb;
    m_RowPitch = pTga->Width;
    m_RowPitch *= uBytes;
    m_SlicePitch = 0;
    m_Width = pTga->Width;
    m_Height = pTga->Height;
    m_Depth = 1;

    if (m_bLoadData) {
        if (!bPacked && bTopDown && bLeftRight) {           /* it lies there as we want it: no copy */
            if (cbData < cbPicture)
                return E_FAIL;
            m_pData = (void *) pb;
            m_bFreeData = FALSE;
        } else {
            m_pData = new BYTE[cbPicture];
            if (!m_pData)
                return E_OUTOFMEMORY;
            m_bFreeData = TRUE;

            BYTE *pLine = bTopDown ? (BYTE *) m_pData : (BYTE *) m_pData + (pTga->Height - 1) * m_RowPitch;

            for (UINT y = 0; y < pTga->Height; y++) {
                BYTE *pTo = bLeftRight ? pLine : pLine + m_RowPitch - uBytes;

                for (UINT x = 0; x < pTga->Width; ) {
                    BOOL bRun;
                    UINT uCount;

                    if (bPacked) {          /* a byte in front of each group: 1 to 128 pixels, one repeated or all given */
                        if (cbData < 1)
                            return E_FAIL;
                        bRun = *pb & 0x80;
                        uCount = (*pb & 0x7f) + 1;
                        pb++;
                        cbData--;
                    } else {
                        bRun = FALSE;
                        uCount = pTga->Width;
                    }
                    x += uCount;
                    while (uCount--) {
                        if (cbData < uBytes)
                            return E_FAIL;
                        memcpy(pTo, pb, uBytes);
                        if (!bRun) {
                            pb += uBytes;
                            cbData -= uBytes;
                        }
                        if (bLeftRight)
                            pTo += uBytes;
                        else
                            pTo -= uBytes;
                    }
                    if (bRun) {
                        pb += uBytes;
                        cbData -= uBytes;
                    }
                }
                if (bTopDown)
                    pLine += m_RowPitch;
                else
                    pLine -= m_RowPitch;
            }
        }
    }
    return S_OK;
}

/* PPM: three numbers in front (width, height, the number that means full brightness), then red, green, blue of each pixel: as text (P3) or as bytes (P6). # begins a remark. uField counts the numbers: 0 to 2 are those
 * in front, 3 to 5 red, green and blue. Goes out as X8R8G8B8. It fills m_pData even if only the size was asked for.
 * Here and in SaveDDS constants stand on the left of a comparison. The bytes ask for it: turned round, the compiler puts some values into other registers. Our guess: the writer's habit */
HRESULT CD3DXImage::LoadPPM(const void *pData, DWORD cbData)
{
    if (cbData < 2)
        return E_FAIL;

    const BYTE *pb = (const BYTE *) pData;
    BOOL bText;

    if ('P' == pb[0] && '3' == pb[1])
        bText = TRUE;
    else if ('P' == pb[0] && '6' == pb[1])
        bText = FALSE;
    else
        return E_FAIL;
    pb += 2;
    cbData -= 2;

    UINT uField = 0, uWidth = 0, uHeight, uMax = 255;
    DWORD *pdw, *pdwEnd;

    while (cbData) {
        if (!bText && 3 == uField)
            goto LBytes;

        if (isspace(*pb)) {
            pb++;
            cbData--;
        } else if ('#' == *pb) {
            while (cbData && '\n' != *pb) {
                pb++;
                cbData--;
            }
            pb++;
            cbData--;
        } else {
            UINT uValue = 0;

            for (; cbData && !isspace(*pb); pb++, cbData--) {
                if (!isdigit(*pb))
                    return E_FAIL;
                uValue = uValue * 10 + (*pb - '0');
            }

            switch (uField) {
            case 0:                             /* width */
                uWidth = uValue;
                if (0 == uWidth)
                    return E_FAIL;
                break;

            case 1:                             /* height */
                uHeight = uValue;
                if (0 == uHeight)
                    return E_FAIL;
                m_pData = new DWORD[uWidth * uHeight];
                if (!m_pData)
                    return E_OUTOFMEMORY;
                pdw = (DWORD *) m_pData;
                pdwEnd = (DWORD *) m_pData + uWidth * uHeight;
                m_bFreeData = TRUE;
                m_Format = D3DFMT_X8R8G8B8;
                m_RowPitch = uWidth * sizeof(DWORD);
                m_SlicePitch = 0;
                m_Width = uWidth;
                m_Height = uHeight;
                m_Depth = 1;
                break;

            case 2:                             /* full brightness */
                uMax = uValue;
                if (0 == uMax)
                    return E_FAIL;
                break;

            case 3:                             /* red */
                if (pdw >= pdwEnd)
                    return E_FAIL;
                *pdw = 0xff000000 | ((uValue * 255 / uMax) << 16);
                break;

            case 4:                             /* green */
                *pdw |= (uValue * 255 / uMax) << 8;
                break;

            case 5:                             /* blue; then back to red */
                *pdw |= uValue * 255 / uMax;
                pdw++;
                if (pdw == pdwEnd)
                    return S_OK;
                uField = 2;
                break;
            }
            uField++;
        }
    }
    return E_FAIL;

LBytes:
    if (uMax > 255)
        return E_FAIL;
    if (cbData > 1 && '\r' == *pb) {
        pb++;
        cbData--;
    }
    pb++;
    cbData--;

    while (cbData && pdw < pdwEnd) {
        *pdw++ = 0xff000000 | ((pb[0] * 255 / uMax) << 16) | ((pb[1] * 255 / uMax) << 8) | (pb[2] * 255 / uMax);
        pb += 3;
        cbData -= 3;
    }
    return pdw == pdwEnd ? S_OK : E_FAIL;
}

/* ---- PNG: libpng does the work; here are the functions that it calls back */

/* what is left of the file */
struct d3dx_png_source {
    const BYTE *pData;
    DWORD cbData;
};

static void d3dx_png_read_fn(png_structp png_ptr, png_bytep data, png_size_t length)
{
    d3dx_png_source *src = (d3dx_png_source *) png_ptr->io_ptr;

    if (length > src->cbData)
        png_error(png_ptr, "read error");

    memcpy(data, src->pData, length);
    src->pData += length;
    src->cbData -= length;
}

/* Back to the setjmp in LoadPNG */
static void d3dx_png_error_fn(png_structp png_ptr, png_const_charp message)
{
    longjmp(png_ptr->jmpbuf, 1);
}

static void d3dx_png_warning_fn(png_structp png_ptr, png_const_charp message)
{
}

/* PNG: goes out with 8 or 16 bits for each number, as grey, colours or palette, with alpha if the file has it; three times 8 bits become X8R8G8B8. If the file says for which gamma it was made (gAMA) and
 * has no sRGB mark, the brightness is changed for a screen with 2.2 */
HRESULT CD3DXImage::LoadPNG(const void *pData, DWORD cbData)
{
    HRESULT hr;
    png_structp png_ptr = NULL;
    png_infop info_ptr = NULL;
    png_bytep *ppRows = NULL;
    d3dx_png_source source;
    png_uint_32 dwWidth, dwHeight;
    int iBitDepth, iColorType, iIntent, iChannels;
    double dGamma;

    if (png_sig_cmp((png_bytep) pData, 0, cbData))
        return E_FAIL;

    png_ptr = png_create_read_struct(PNG_LIBPNG_VER_STRING, NULL, d3dx_png_error_fn, d3dx_png_warning_fn);
    if (!png_ptr)
        goto LMemory;

    info_ptr = png_create_info_struct(png_ptr);
    if (!info_ptr)
        goto LMemory;

    if (setjmp(png_ptr->jmpbuf))
        goto LFail;

    source.pData = (const BYTE *) pData;
    source.cbData = cbData;
    png_set_read_fn(png_ptr, &source, d3dx_png_read_fn);
    png_read_info(png_ptr, info_ptr);
    png_get_IHDR(png_ptr, info_ptr, &dwWidth, &dwHeight, &iBitDepth, &iColorType, NULL, NULL, NULL);

    switch (iColorType) {
    case PNG_COLOR_TYPE_GRAY:       m_Format = D3DFMT_L8; break;
    case PNG_COLOR_TYPE_RGB:        m_Format = D3DFMT_R8G8B8; break;
    case PNG_COLOR_TYPE_PALETTE:    m_Format = D3DFMT_P8; break;
    case PNG_COLOR_TYPE_GRAY_ALPHA: m_Format = D3DFMT_A8L8; break;
    case PNG_COLOR_TYPE_RGB_ALPHA:  m_Format = D3DFMT_A8R8G8B8; break;
    }

    /* numbers of 16 bits stay so, in the order of this processor; smaller ones become 8 bits */
    if (iBitDepth == 16) {
        png_set_swap(png_ptr);

        switch (m_Format) {
        case D3DFMT_L8:       m_Format = D3DFMT_D3DX_L16; break;
        case D3DFMT_R8G8B8:   m_Format = D3DFMT_D3DX_R16G16B16; break;
        case D3DFMT_A8L8:     m_Format = D3DFMT_D3DX_A16L16; break;
        case D3DFMT_A8R8G8B8: m_Format = D3DFMT_D3DX_A16R16G16B16; break;
        default: return E_FAIL;
        }
    }
    if (iBitDepth < 8)
        png_set_packing(png_ptr);
    if (iColorType == PNG_COLOR_TYPE_GRAY && iBitDepth < 8)
        png_set_gray_1_2_4_to_8(png_ptr);

    if (png_get_sRGB(png_ptr, info_ptr, &iIntent))
        png_set_sRGB(png_ptr, info_ptr, iIntent);
    else if (png_get_gAMA(png_ptr, info_ptr, &dGamma))
        png_set_gamma(png_ptr, 2.2, dGamma);

    /* one colour that counts as clear becomes a real alpha */
    if (m_Format != D3DFMT_P8 && png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS)) {
        png_set_tRNS_to_alpha(png_ptr);

        switch (m_Format) {
        case D3DFMT_L8:     m_Format = D3DFMT_A8L8; break;
        case D3DFMT_R8G8B8: m_Format = D3DFMT_A8R8G8B8; break;
        case D3DFMT_D3DX_L16:       m_Format = D3DFMT_D3DX_A16L16; break;
        case D3DFMT_D3DX_R16G16B16: m_Format = D3DFMT_D3DX_A16R16G16B16; break;
        }
    }

    if (m_Format == D3DFMT_R8G8B8 || m_Format == D3DFMT_D3DX_R16G16B16 || m_Format == D3DFMT_A8R8G8B8 || m_Format == D3DFMT_D3DX_A16R16G16B16)
        png_set_bgr(png_ptr);

    if (m_Format == D3DFMT_R8G8B8) {
        png_set_filler(png_ptr, 0xff, PNG_FILLER_AFTER);
        m_Format = D3DFMT_X8R8G8B8;
    }

    png_read_update_info(png_ptr, info_ptr);

    switch (m_Format) {
    case D3DFMT_L8:       iChannels = 1; break;
    case D3DFMT_A8R8G8B8: iChannels = 4; break;
    case D3DFMT_X8R8G8B8: iChannels = 4; break;
    case D3DFMT_P8:       iChannels = 1; break;
    case D3DFMT_A8L8:     iChannels = 2; break;
    case D3DFMT_R8G8B8:   iChannels = 3; break;
    case D3DFMT_D3DX_L16:          iChannels = 1; break;
    case D3DFMT_D3DX_A16L16:       iChannels = 2; break;
    case D3DFMT_D3DX_R16G16B16:    iChannels = 3; break;
    case D3DFMT_D3DX_A16R16G16B16: iChannels = 4; break;
    }

    if (iChannels != png_get_channels(png_ptr, info_ptr))
        goto LFail;

    m_Width = dwWidth;
    m_Height = dwHeight;
    m_Depth = 1;
    m_RowPitch = png_get_rowbytes(png_ptr, info_ptr);
    m_SlicePitch = 0;

    if (m_bLoadData) {
        m_pData = new BYTE[m_RowPitch * dwHeight];
        if (!m_pData)
            goto LMemory;
        m_bFreeData = TRUE;

        ppRows = new png_bytep[dwHeight];
        if (!ppRows)
            goto LMemory;

        for (UINT uRow = 0; uRow < dwHeight; uRow++)
            ppRows[uRow] = (BYTE *) m_pData + m_RowPitch * uRow;

        png_read_image(png_ptr, ppRows);

        if (m_Format == D3DFMT_P8) {
            png_colorp pColors;
            png_bytep pAlpha;
            int iAlphas = 0;
            int iColors = 0;
            BYTE Table[256];
            int i;

            if (png_get_valid(png_ptr, info_ptr, PNG_INFO_PLTE))
                png_get_PLTE(png_ptr, info_ptr, &pColors, &iColors);
            if (png_get_valid(png_ptr, info_ptr, PNG_INFO_tRNS))
                png_get_tRNS(png_ptr, info_ptr, &pAlpha, &iAlphas, NULL);

            /* The brightness of the palette is changed for the screen. BUG (original): libpng has done that already: png_init_read_transformations changes the same table that png_get_PLTE gives. So if the gamma
             * asks for a change (more than PNG_GAMMA_THRESHOLD), the colours are changed twice */
            if (png_ptr->gamma > 1.0e-6 && png_ptr->screen_gamma > 1.0e-6) {
                double dExponent = 1.0 / (png_ptr->gamma * png_ptr->screen_gamma);

                for (i = 0; i < 256; i++)
                    Table[i] = (BYTE) (pow(i * (1.0 / 255.0), dExponent) * 255.0 + 0.5);
            } else {
                for (i = 0; i < 256; i++)
                    Table[i] = (BYTE) i;
            }

            m_pPalette = new PALETTEENTRY[256];
            if (!m_pPalette)
                goto LMemory;
            m_bFreePalette = TRUE;

            for (i = 0; i < iAlphas; i++) {
                m_pPalette[i].peRed = Table[pColors[i].red];
                m_pPalette[i].peGreen = Table[pColors[i].green];
                m_pPalette[i].peBlue = Table[pColors[i].blue];
                m_pPalette[i].peFlags = pAlpha[i];
            }
            for (; i < iColors; i++) {
                m_pPalette[i].peRed = Table[pColors[i].red];
                m_pPalette[i].peGreen = Table[pColors[i].green];
                m_pPalette[i].peBlue = Table[pColors[i].blue];
                m_pPalette[i].peFlags = 0xff;
            }
            for (; i < 256; i++) {
                m_pPalette[i].peRed = 0xff;
                m_pPalette[i].peGreen = 0xff;
                m_pPalette[i].peBlue = 0xff;
                m_pPalette[i].peFlags = 0xff;
            }
        }
    }

    hr = S_OK;
    goto LDone;

LFail:
    hr = E_FAIL;
    goto LDone;

LMemory:
    hr = E_OUTOFMEMORY;

LDone:
    if (png_ptr)
        png_destroy_read_struct(&png_ptr, &info_ptr, NULL);
    if (ppRows)
        delete[] ppRows;
    return hr;
}

/* DDS: one image, a volume, or the six faces of a cube, each with its smaller sizes behind it. Nothing is copied: each part becomes an image of its own that points into the file. That is so too if only the size was
 * asked for. The pitches are worked out from the size; those in the head are not looked at */
HRESULT CD3DXImage::LoadDDS(const void *pData, DWORD cbData)
{
    const BYTE *pb = (const BYTE *) pData;

    if (cbData < sizeof(DWORD))
        return E_FAIL;
    if (*(const DWORD *) pb != MAKEFOURCC('D', 'D', 'S', ' '))
        return E_FAIL;
    pb += sizeof(DWORD);
    cbData -= sizeof(DWORD);

    if (cbData < sizeof(DDSURFACEDESC2))
        return E_FAIL;

    const DDSURFACEDESC2 *pddsd = (const DDSURFACEDESC2 *) pb;

    pb += sizeof(DDSURFACEDESC2);
    cbData -= sizeof(DDSURFACEDESC2);

    m_Width = pddsd->dwWidth;
    m_Height = pddsd->dwHeight;
    m_Depth = (pddsd->dwFlags & DDSD_DEPTH) ? pddsd->dwDepth : 1;
    if (!m_Depth)
        m_Depth = 1;

    UINT uFaces, uMips;
    DWORD dwFaces = pddsd->ddsCaps.dwCaps2 & DDSCAPS2_CUBEMAP_ALLFACES;       /* a cube has all six faces or none */

    if (dwFaces == DDSCAPS2_CUBEMAP_ALLFACES)
        uFaces = 6;
    else if (!dwFaces)
        uFaces = 1;
    else
        return E_FAIL;

    uMips = pddsd->dwMipMapCount;
    if (!uMips)
        uMips = 1;

    /* each number in the head is looked at only if the format has a use for it */
    const DDSFORMATDDPF *pFormat;

    for (pFormat = g_pDDSFormatDDPF; pFormat->Format != D3DFMT_UNKNOWN; pFormat++) {
        if (pddsd->ddpfPixelFormat.dwSize != sizeof(DDPIXELFORMAT))
            continue;

        DWORD dwFlags = pFormat->ddpf.dwFlags;

        if (pddsd->ddpfPixelFormat.dwFlags != dwFlags)
            continue;

        BOOL bBits  = dwFlags & (DDPF_RGB | DDPF_PALETTEINDEXED8 | DDPF_ALPHA | DDPF_ZBUFFER | DDPF_STENCILBUFFER | DDPF_BUMPLUMINANCE | DDPF_BUMPDUDV);
        BOOL bRed   = dwFlags & (DDPF_RGB | DDPF_LUMINANCE | DDPF_STENCILBUFFER | DDPF_BUMPLUMINANCE | DDPF_BUMPDUDV);
        BOOL bGreen = dwFlags & (DDPF_RGB | DDPF_ZBUFFER | DDPF_STENCILBUFFER | DDPF_BUMPLUMINANCE | DDPF_BUMPDUDV);
        BOOL bBlue  = dwFlags & (DDPF_RGB | DDPF_STENCILBUFFER | DDPF_BUMPLUMINANCE | DDPF_BUMPDUDV);
        BOOL bAlpha = dwFlags & (DDPF_ALPHAPIXELS | DDPF_ALPHA | DDPF_BUMPDUDV);

        if ((dwFlags & DDPF_FOURCC) && pddsd->ddpfPixelFormat.dwFourCC != pFormat->ddpf.dwFourCC)
            continue;
        if (bBits && pddsd->ddpfPixelFormat.dwRGBBitCount != pFormat->ddpf.dwRGBBitCount)
            continue;
        if (bRed && pddsd->ddpfPixelFormat.dwRBitMask != pFormat->ddpf.dwRBitMask)
            continue;
        if (bGreen && pddsd->ddpfPixelFormat.dwGBitMask != pFormat->ddpf.dwGBitMask)
            continue;
        if (bBlue && pddsd->ddpfPixelFormat.dwBBitMask != pFormat->ddpf.dwBBitMask)
            continue;
        if (bAlpha && pddsd->ddpfPixelFormat.dwRGBAlphaBitMask != pFormat->ddpf.dwRGBAlphaBitMask)
            continue;
        break;
    }

    D3DFORMAT Format = pFormat->Format;

    if (Format == D3DFMT_UNKNOWN)
        return E_FAIL;

    const D3DXFORMAT_INFO *pInfo = D3DXGetFormatInfo(Format);

    if (pddsd->dwFlags & DDSD_DEPTH)
        m_ResourceType = D3DRTYPE_VOLUMETEXTURE;
    else
        m_ResourceType = uFaces == 6 ? D3DRTYPE_CUBETEXTURE : D3DRTYPE_TEXTURE;

    PALETTEENTRY *pPalette;

    if (pInfo->Kind == KIND_PALETTE) {
        if (cbData < 256 * sizeof(PALETTEENTRY))
            return E_FAIL;
        pPalette = (PALETTEENTRY *) pb;
        pb += 256 * sizeof(PALETTEENTRY);
        cbData -= 256 * sizeof(PALETTEENTRY);
    } else {
        pPalette = NULL;
    }

    CD3DXImage *pFace, *pMip;

    for (UINT uFace = 0; uFace < uFaces; uFace++) {
        UINT uWidth = m_Width;
        UINT uHeight = m_Height;
        UINT uDepth = m_Depth;

        if (uFace == 0) {
            pFace = this;
        } else {
            CD3DXImage *pNew = new CD3DXImage;

            if (!pNew)
                return E_OUTOFMEMORY;
            pFace->m_pNextFace = pNew;
            pFace = pNew;
        }

        for (UINT uMip = 0; uMip < uMips; uMip++) {
            if (uMip == 0) {
                pMip = pFace;
            } else {
                CD3DXImage *pNew = new CD3DXImage;

                if (!pNew)
                    return E_OUTOFMEMORY;
                pMip->m_pNextMip = pNew;
                pMip = pNew;
            }

            UINT uRowPitch, uSlicePitch, cbMip;

            switch (Format) {
            case D3DFMT_DXT1:
                uRowPitch = ((uWidth + 3) >> 2) * 8;
                uSlicePitch = uRowPitch * ((uHeight + 3) >> 2);
                cbMip = uSlicePitch * uDepth;
                break;

            case D3DFMT_DXT2:
            case D3DFMT_DXT3:
            case D3DFMT_DXT4:
            case D3DFMT_DXT5:
                uRowPitch = ((uWidth + 3) >> 2) * 16;
                uSlicePitch = uRowPitch * ((uHeight + 3) >> 2);
                cbMip = uSlicePitch * uDepth;
                break;

            case D3DFMT_UYVY:
            case D3DFMT_YUY2:
                uRowPitch = ((uWidth + 1) >> 1) * 4;
                uSlicePitch = uRowPitch * uHeight;
                cbMip = uSlicePitch * uDepth;
                break;

            default:
                uRowPitch = uWidth * (pInfo->Bits >> 3);
                uSlicePitch = uRowPitch * uHeight;
                cbMip = uSlicePitch * uDepth;
                break;
            }

            pMip->m_Format = Format;
            pMip->m_pData = (void *) pb;
            pMip->m_RowPitch = uRowPitch;
            pMip->m_SlicePitch = uSlicePitch;
            pMip->m_Width = uWidth;
            pMip->m_Height = uHeight;
            pMip->m_Depth = uDepth;
            pMip->m_pPalette = pPalette;
            pMip->m_bFreeData = FALSE;
            pMip->m_bFreePalette = FALSE;

            if (cbData < cbMip)
                return E_FAIL;
            pb += cbMip;
            cbData -= cbMip;

            uWidth = uWidth == 1 ? 1 : uWidth >> 1;
            uHeight = uHeight == 1 ? 1 : uHeight >> 1;
            uDepth = uDepth == 1 ? 1 : uDepth >> 1;
        }
    }
    return S_OK;
}

/* Writes the image as a DDS file, with its smaller sizes and with the other faces of a cube */
HRESULT CD3DXImage::SaveDDS(HANDLE hFile)
{
    DWORD dwMagic, cb;
    UINT uMips = 0;
    CD3DXImage *pMip, *pFace;

    for (pMip = this; pMip; pMip = pMip->m_pNextMip)
        uMips++;

    const DDSFORMATDDPF *pFormat;

    for (pFormat = g_pDDSFormatDDPF; pFormat->Format != D3DFMT_UNKNOWN; pFormat++) {
        if (pFormat->Format == m_Format)
            break;
    }
    if (D3DFMT_UNKNOWN == pFormat->Format)
        return E_FAIL;

    const D3DXFORMAT_INFO *pInfo = D3DXGetFormatInfo(m_Format);
    UINT uBytes = pInfo->Bits >> 3;

    dwMagic = MAKEFOURCC('D', 'D', 'S', ' ');
    WriteFile(hFile, &dwMagic, sizeof(dwMagic), &cb, NULL);

    DDSURFACEDESC2 ddsd;

    memset(&ddsd, 0, sizeof(ddsd));
    ddsd.dwSize = sizeof(ddsd);
    ddsd.dwFlags = DDSD_CAPS | DDSD_HEIGHT | DDSD_WIDTH | DDSD_PIXELFORMAT;
    ddsd.dwHeight = m_Height;
    ddsd.dwWidth = m_Width;
    ddsd.ddpfPixelFormat = pFormat->ddpf;
    ddsd.ddsCaps.dwCaps = DDSCAPS_TEXTURE;

    if (pFormat->ddpf.dwFlags & (DDPF_ALPHAPIXELS | DDPF_ALPHA))
        ddsd.ddsCaps.dwCaps |= DDSCAPS_ALPHA;
    if (pFormat->ddpf.dwFlags & DDPF_PALETTEINDEXED8)
        ddsd.ddsCaps.dwCaps |= DDSCAPS_PALETTE;

    if (m_pNextMip) {
        ddsd.dwFlags |= DDSD_MIPMAPCOUNT;
        ddsd.dwMipMapCount = uMips;
        ddsd.ddsCaps.dwCaps |= DDSCAPS_COMPLEX | DDSCAPS_MIPMAP;
    }
    if (m_pNextFace) {
        ddsd.ddsCaps.dwCaps |= DDSCAPS_COMPLEX;
        ddsd.ddsCaps.dwCaps2 |= DDSCAPS2_CUBEMAP | DDSCAPS2_CUBEMAP_ALLFACES;
    }
    if (m_Depth > 1) {
        ddsd.dwFlags |= DDSD_DEPTH;
        ddsd.dwDepth = m_Depth;
        ddsd.ddsCaps.dwCaps2 |= DDSCAPS2_VOLUME;
    }

    WriteFile(hFile, &ddsd, sizeof(ddsd), &cb, NULL);
    if (pInfo->Kind == KIND_PALETTE)
        WriteFile(hFile, m_pPalette, 256 * sizeof(PALETTEENTRY), &cb, NULL);

    for (pFace = this; pFace; pFace = pFace->m_pNextFace) {
        for (pMip = pFace; pMip; pMip = pMip->m_pNextMip) {
            for (UINT z = 0; z < pMip->m_Depth; z++) {
                for (UINT y = 0; y < pMip->m_Height; y++) {
                    const BYTE *pb;
                    DWORD cbRow;

                    switch (m_Format) {
                    default:
                        pb = (const BYTE *) pMip->m_pData + (pMip->m_Box.Top + y) * pMip->m_RowPitch + (pMip->m_Box.Front + z) * pMip->m_SlicePitch + pMip->m_Box.Left * uBytes;
                        cbRow = pMip->m_Width * uBytes;
                        break;

                    case D3DFMT_UYVY:
                    case D3DFMT_YUY2:
                        pb = (const BYTE *) pMip->m_pData + (pMip->m_Box.Top + y) * pMip->m_RowPitch + (pMip->m_Box.Front + z) * pMip->m_SlicePitch + pMip->m_Box.Left * uBytes;
                        cbRow = ((pMip->m_Width + 1) >> 1) * 4;
                        break;

                    case D3DFMT_DXT1:       /* four rows at once */
                        pb = (const BYTE *) pMip->m_pData + ((pMip->m_Box.Top + y) >> 2) * pMip->m_RowPitch + (pMip->m_Box.Front + z) * pMip->m_SlicePitch + (pMip->m_Box.Left >> 2) * 8;
                        cbRow = ((pMip->m_Width + 3) >> 2) * 8;
                        y += 3;
                        break;

                    case D3DFMT_DXT2:
                    case D3DFMT_DXT3:
                    case D3DFMT_DXT4:
                    case D3DFMT_DXT5:
                        pb = (const BYTE *) pMip->m_pData + ((pMip->m_Box.Top + y) >> 2) * pMip->m_RowPitch + (pMip->m_Box.Front + z) * pMip->m_SlicePitch + (pMip->m_Box.Left >> 2) * 16;
                        cbRow = ((pMip->m_Width + 3) >> 2) * 16;
                        y += 3;
                        break;
                    }
                    WriteFile(hFile, pb, cbRow, &cb, NULL);
                }
            }
        }
    }
    return S_OK;
}

/* Writes the image into a file. Only BMP, DIB and DDS can be written; if they do not have the image's format, the nearest one is taken */
HRESULT CD3DXImage::Save(const void *pFileName, D3DXIMAGE_FILEFORMAT FileFormat, BOOL bUnicode)
{
    HRESULT hr;
    CD3DXFile File;
    const D3DFORMAT *pFormats;

    switch (FileFormat) {
    case D3DXIFF_BMP:
        pFormats = g_pBMPFormats;
        break;

    case D3DXIFF_DIB:
        pFormats = g_pBMPFormats;
        break;

    case D3DXIFF_DDS:
        pFormats = g_pDDSFormats;
        break;

    case D3DXIFF_JPG:
    case D3DXIFF_TGA:
    case D3DXIFF_PNG:
    case D3DXIFF_PPM:
        return D3DXERR_INVALIDDATA;

    default:
        return D3DERR_INVALIDCALL;
    }

    const D3DXFORMAT_INFO *pInfo = D3DXGetFormatInfo(m_Format);
    D3DFORMAT Format = D3DXFindClosestFormat(pFormats, m_pPalette, pInfo);

    if (Format == D3DFMT_UNKNOWN)
        return D3DXERR_INVALIDDATA;

    if (Format != m_Format) {
        D3DX_BLT Dst, Src;
        CD3DXBlt Blt;
        UINT uBytes = D3DXGetFormatInfo(Format)->Bits >> 3;

        for (CD3DXImage *pFace = this; pFace; pFace = pFace->m_pNextFace) {
            for (CD3DXImage *pMip = pFace; pMip; pMip = pMip->m_pNextMip) {
                BYTE *pData = new BYTE[pMip->m_Width * pMip->m_Height * pMip->m_Depth * uBytes];

                if (!pData)
                    return E_OUTOFMEMORY;

                Src.pData = pMip->m_pData;
                Src.Format = pMip->m_Format;
                Src.RowPitch = pMip->m_RowPitch;
                Src.SlicePitch = pMip->m_SlicePitch;
                Src.Whole = pMip->m_Box;
                Src.Box = pMip->m_Box;
                Src.bDither = TRUE;
                Src.ColorKey = 0;
                Src.pPalette = pMip->m_pPalette;

                Dst.pData = pData;
                Dst.Format = Format;
                Dst.RowPitch = pMip->m_Width * uBytes;
                Dst.SlicePitch = pMip->m_Width * uBytes * pMip->m_Height;
                Dst.Whole.Left = 0;
                Dst.Whole.Top = 0;
                Dst.Whole.Right = pMip->m_Width;
                Dst.Whole.Bottom = pMip->m_Height;
                Dst.Whole.Front = 0;
                Dst.Whole.Back = pMip->m_Depth;
                Dst.Box = Dst.Whole;
                Dst.bDither = TRUE;
                Dst.ColorKey = 0;
                Dst.pPalette = pMip->m_pPalette;

                if (FAILED(hr = Blt.Blt(&Dst, &Src, D3DX_FILTER_DITHER | D3DX_FILTER_NONE))) {
                    delete[] pData;
                    return hr;
                }

                if (pMip->m_pData && pMip->m_bFreeData) {
                    delete[] pMip->m_pData;
                    pMip->m_pData = NULL;
                }
                pMip->m_Format = Format;
                pMip->m_pData = pData;
                pMip->m_Box = Dst.Box;
                pMip->m_RowPitch = Dst.RowPitch;
                pMip->m_SlicePitch = Dst.SlicePitch;
                pMip->m_bFreeData = TRUE;
            }
        }
    }

    if (FAILED(hr = File.Create(pFileName, bUnicode)))
        return hr;

    switch (FileFormat) {
    case D3DXIFF_BMP: hr = SaveDIB(File.m_hFile, TRUE); break;
    case D3DXIFF_DIB: hr = SaveDIB(File.m_hFile, FALSE); break;
    case D3DXIFF_DDS: hr = SaveDDS(File.m_hFile); break;
    default:          hr = E_NOTIMPL; break;
    }
    if (FAILED(hr))
        return hr;
    return S_OK;
}

/* BMP: a DIB behind a head of 14 bytes. Where the head says that the pixels begin (bfOffBits) is not looked at */
HRESULT CD3DXImage::LoadBMP(const void *pData, DWORD cbData)
{
    const BITMAPFILEHEADER *pbfh = (const BITMAPFILEHEADER *) pData;

    if (cbData >= sizeof(BITMAPFILEHEADER) && pbfh->bfType == BMP_MAGIC && pbfh->bfSize <= cbData)
        return LoadDIB(pbfh + 1, cbData - sizeof(BITMAPFILEHEADER));

    return E_FAIL;
}

/* Reads a file that lies in memory: tries one kind after the other until one fits. pInfo (may be NULL) gets size, format and kind. bLoadData FALSE: only that is wanted, not the pixels. Returns D3DXERR_INVALIDDATA if
 * no kind fits, also when a kind that would fit ran out of memory.
 * The pragma is ours and there only for the compiler: in the library `delete m_pNextMip` calls the function that the compiler makes for it (the "scalar deleting destructor") here, and has it written
 * out in the destructor above; the compiler that we have writes it out in both places. */
#pragma inline_depth(0)
HRESULT CD3DXImage::Load(const void *pData, DWORD cbData, D3DXIMAGE_INFO *pInfo, BOOL bLoadData)
{
    D3DXIMAGE_FILEFORMAT Formats[] = { D3DXIFF_BMP, D3DXIFF_PPM, D3DXIFF_DDS, D3DXIFF_JPG, D3DXIFF_PNG, D3DXIFF_TGA, D3DXIFF_DIB };
    HRESULT hr;
    UINT i;

    for (i = 0; i < sizeof(Formats) / sizeof(Formats[0]); i++) {
        m_bLoadData = bLoadData;
        m_ResourceType = D3DRTYPE_TEXTURE;
        m_FileFormat = Formats[i];

        switch (m_FileFormat) {
        case D3DXIFF_BMP: hr = LoadBMP(pData, cbData); break;
        case D3DXIFF_JPG: hr = LoadJPG(pData, cbData); break;
        case D3DXIFF_TGA: hr = LoadTGA(pData, cbData); break;
        case D3DXIFF_PNG: hr = LoadPNG(pData, cbData); break;
        case D3DXIFF_DDS: hr = LoadDDS(pData, cbData); break;
        case D3DXIFF_PPM: hr = LoadPPM(pData, cbData); break;
        case D3DXIFF_DIB: hr = LoadDIB(pData, cbData); break;
        }

        if (SUCCEEDED(hr))
            break;

        /* clear away what this kind has begun */
        if (m_pData && m_bFreeData)
            delete[] m_pData;
        if (m_pPalette && m_bFreePalette)
            delete[] m_pPalette;
        if (m_pNextMip)
            delete m_pNextMip;
        if (m_pNextFace)
            delete m_pNextFace;

        m_pData = NULL;
        m_pPalette = NULL;
        m_bFreeData = FALSE;
        m_bFreePalette = FALSE;
        m_pNextMip = NULL;
        m_pNextFace = NULL;
    }

    if (i == sizeof(Formats) / sizeof(Formats[0]))
        return D3DXERR_INVALIDDATA;

    if (pInfo) {
        memset(pInfo, 0, sizeof(D3DXIMAGE_INFO));
        pInfo->Width = m_Width;
        pInfo->Height = m_Height;
        pInfo->Depth = m_Depth;
        pInfo->MipLevels = 1;
        pInfo->Format = D3DXFindClosestExternalFormat(m_Format);
        pInfo->ResourceType = m_ResourceType;
        pInfo->ImageFileFormat = m_FileFormat;

        for (CD3DXImage **pp = &m_pNextMip; *pp; pp = &(*pp)->m_pNextMip)
            pInfo->MipLevels++;
    }

    for (CD3DXImage *pFace = this; pFace; pFace = pFace->m_pNextFace) {
        for (CD3DXImage *pMip = pFace; pMip; pMip = pMip->m_pNextMip) {
            pMip->m_Box.Left = 0;
            pMip->m_Box.Top = 0;
            pMip->m_Box.Right = pMip->m_Width;
            pMip->m_Box.Bottom = pMip->m_Height;
            pMip->m_Box.Front = 0;
            pMip->m_Box.Back = pMip->m_Depth;
        }
    }
    return S_OK;
}
#pragma inline_depth()
