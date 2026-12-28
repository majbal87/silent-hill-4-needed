/* cd3dxcodec.cpp: the image formats: rows of pixels turned into colours of four floats and back. First the class that all formats have in common, then Encode and Decode of the simple formats, then YUV, then DXT.
 * Microsoft's own part of D3DX; written anew from the library's code, after libs/xbox/D3DX8/tex/cd3dxcodec.cpp, which this project wrote from the Xbox program. The names of classes and functions are the library's, all other names are ours.
 * ORDER: where the compiler puts the functions of this file among the inline ones of cd3dxcodec.h depends on how the lines are divided at a few places in YUV and DXT, and on how much code stands above line 128 of the file.
 * It is chosen so that the order is the library's; no byte of a function hangs on it, and other divisions would do it too. Whoever adds a line above line 128 must take one away there. Create stood before the functions of
 * YUV in the original, and QuantizeColorKey of DXT right behind the destructor. More: libs/pc/forms-for-the-bytes.md, "Why the division into lines can count". */
#include <float.h>
#include <string.h>
#include "cd3dxcodec.h"
#include "f2i.h"

/* dxtn.cpp: blocks of 4 by 4 pixels */
HRESULT D3DXDecodeDXT1(D3DXCOLOR *pColor, const BYTE *pBlock);
HRESULT D3DXDecodeDXT2(D3DXCOLOR *pColor, const BYTE *pBlock);
HRESULT D3DXDecodeDXT3(D3DXCOLOR *pColor, const BYTE *pBlock);
HRESULT D3DXDecodeDXT4(D3DXCOLOR *pColor, const BYTE *pBlock);
HRESULT D3DXDecodeDXT5(D3DXCOLOR *pColor, const BYTE *pBlock);
HRESULT D3DXEncodeDXT1(BYTE *pBlock, const D3DXCOLOR *pColor);
HRESULT D3DXEncodeDXT2(BYTE *pBlock, const D3DXCOLOR *pColor);
HRESULT D3DXEncodeDXT3(BYTE *pBlock, const D3DXCOLOR *pColor);
HRESULT D3DXEncodeDXT4(BYTE *pBlock, const D3DXCOLOR *pColor);
HRESULT D3DXEncodeDXT5(BYTE *pBlock, const D3DXCOLOR *pColor);

/* What is added before a colour is cut down to few bits: always a half, which rounds, or an ordered pattern of 4 by 4 pixels, which spreads the error. Each row has it twice, so that a codec may begin at a slice
 * z & 3 further (ENCODE_ROW) */
static float g_fDitherOff[4][8] = {
    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
};

static float g_fDitherOn[4][8] = {
    { 0.96875f, 0.46875f, 0.84375f, 0.34375f, 0.96875f, 0.46875f, 0.84375f, 0.34375f },
    { 0.21875f, 0.71875f, 0.09375f, 0.59375f, 0.21875f, 0.71875f, 0.09375f, 0.59375f },
    { 0.78125f, 0.28125f, 0.90625f, 0.40625f, 0.78125f, 0.28125f, 0.90625f, 0.40625f },
    { 0.03125f, 0.53125f, 0.15625f, 0.65625f, 0.03125f, 0.53125f, 0.15625f, 0.65625f },
};

/* ---- The class that all formats have in common */

/* uBits: bits of a pixel, 0 for DXT and YUV, where a pixel has no bytes of its own. A palette that is missing counts as white */
CD3DXCodec::CD3DXCodec(D3DX_BLT *pBlt, UINT uBits, DWORD dwType)
{
    m_pData = (BYTE *) pBlt->pData;
    m_Format = pBlt->Format;
    m_RowPitch = pBlt->RowPitch;
    m_SlicePitch = pBlt->SlicePitch;
    m_Box = pBlt->Box;
    m_pfDither = pBlt->bDither ? g_fDitherOn[0] : g_fDitherOff[0];
    m_PixelBytes = uBits / 8;
    m_SrcType = 0;
    m_pConverted = NULL;
    m_bLinear = uBits != 0;
    m_Type = dwType;
    m_bColorKey = pBlt->ColorKey;
    if (m_bColorKey)
        m_ColorKey = pBlt->ColorKey;

    if (m_Format == D3DFMT_P8 || m_Format == D3DFMT_A8P8) {
        m_bPalette = TRUE;
        if (pBlt->pPalette) {
            for (UINT i = 0; i < 256; i++) {
                m_Palette[i].r = pBlt->pPalette[i].peRed * (1.0f / 255.0f);
                m_Palette[i].g = pBlt->pPalette[i].peGreen * (1.0f / 255.0f);
                m_Palette[i].b = pBlt->pPalette[i].peBlue * (1.0f / 255.0f);
                m_Palette[i].a = pBlt->pPalette[i].peFlags * (1.0f / 255.0f);
            }
        } else {
            for (UINT i = 0; i < 256; i++)
                m_Palette[i].r = m_Palette[i].g = m_Palette[i].b = m_Palette[i].a = 1.0f;
        }
    } else {
        m_bPalette = FALSE;
    }

    m_Width = m_Box.Right - m_Box.Left;
    m_Height = m_Box.Bottom - m_Box.Top;
    m_Depth = m_Box.Back - m_Box.Front;
    m_RowBytes = m_PixelBytes * m_Width;

    if (m_bLinear) {
        /* let the data begin at the first pixel that is meant */
        m_pData += m_Box.Left * m_PixelBytes;
        m_pData += m_Box.Top * m_RowPitch;
        m_pData += m_Box.Front * m_SlicePitch;
        m_Box.Left = 0;
        m_Box.Top = 0;
        m_Box.Front = 0;
        m_Box.Right = m_Width;
        m_Box.Bottom = m_Height;
        m_Box.Back = m_Depth;
    }
}

CD3DXCodec::~CD3DXCodec()
{
    delete[] m_pConverted;
}

void CD3DXCodec::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
}

void CD3DXCodec::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
}

/* To be called before colours that pSrc decoded go into Encode. If the two mean different things by their numbers, Encode converts each row first */
HRESULT CD3DXCodec::ConvertFrom(CD3DXCodec *pSrc)
{
    if (m_Type != pSrc->m_Type) {
        m_pConverted = new D3DXCOLOR[m_Width];
        if (!m_pConverted)
            return E_OUTOFMEMORY;
        m_SrcType = pSrc->m_Type;
    }
    return S_OK;
}

/* Encodes the key into an image of one pixel and decodes it again. So it has lost what the format loses, and ColorKey can compare it with decoded pixels */
void CD3DXCodec::QuantizeColorKey()
{
    BYTE Pixel[8];

    UINT uWidth = m_Width;
    UINT uRowBytes = m_RowBytes;
    BYTE *pData = m_pData;
    const float *pfDither = m_pfDither;
    BOOL bColorKey = m_bColorKey;

    m_Width = 1;
    m_RowBytes = m_PixelBytes;
    m_pData = Pixel;
    m_pfDither = g_fDitherOff[0];
    m_bColorKey = FALSE;

    if (m_Type != CODEC_RGB) {
        DWORD dwSrcType = m_SrcType;
        D3DXCOLOR *pConverted = m_pConverted;

        m_SrcType = CODEC_RGB;
        m_pConverted = &m_ColorKey;
        Convert(&m_ColorKey);
        m_SrcType = dwSrcType;
        m_pConverted = pConverted;
    }
    Encode(0, 0, &m_ColorKey);
    Decode(0, 0, &m_ColorKey);

    m_Width = uWidth;
    m_RowBytes = uRowBytes;
    m_pData = pData;
    m_pfDither = pfDither;
    m_bColorKey = bColorKey;
}

/* Colours of one kind as those of another: from 0..1 to -1..1 or back. Where alpha is of the same kind on both sides it stays */
D3DXCOLOR *CD3DXCodec::Convert(D3DXCOLOR *pColor)
{
    UINT x;

    switch (m_Type) {
    case CODEC_RGB:
        switch (m_SrcType) {
        case CODEC_BUMP:
            for (x = 0; x < m_Width; x++) {
                m_pConverted[x].r = (pColor[x].r + 1.0f) * 0.5f;
                m_pConverted[x].g = (pColor[x].g + 1.0f) * 0.5f;
                m_pConverted[x].b = (pColor[x].b + 1.0f) * 0.5f;
                m_pConverted[x].a = pColor[x].a;
            }
            break;
        case CODEC_SIGNED:
            for (x = 0; x < m_Width; x++) {
                m_pConverted[x].r = (pColor[x].r + 1.0f) * 0.5f;
                m_pConverted[x].g = (pColor[x].g + 1.0f) * 0.5f;
                m_pConverted[x].b = (pColor[x].b + 1.0f) * 0.5f;
                m_pConverted[x].a = (pColor[x].a + 1.0f) * 0.5f;
            }
            break;
        }
        break;

    case CODEC_BUMP:
        switch (m_SrcType) {
        case CODEC_RGB:
            for (x = 0; x < m_Width; x++) {
                m_pConverted[x].r = pColor[x].r * 2.0f - 1.0f;
                m_pConverted[x].g = pColor[x].g * 2.0f - 1.0f;
                m_pConverted[x].b = pColor[x].b * 2.0f - 1.0f;
                m_pConverted[x].a = pColor[x].a;
            }
            break;
        case CODEC_SIGNED:
            for (x = 0; x < m_Width; x++) {
                m_pConverted[x].r = pColor[x].r;
                m_pConverted[x].g = pColor[x].g;
                m_pConverted[x].b = pColor[x].b;
                m_pConverted[x].a = (pColor[x].a + 1.0f) * 0.5f;
            }
            break;
        }
        break;

    case CODEC_SIGNED:
        switch (m_SrcType) {
        case CODEC_RGB:
            for (x = 0; x < m_Width; x++) {
                m_pConverted[x].r = pColor[x].r * 2.0f - 1.0f;
                m_pConverted[x].g = pColor[x].g * 2.0f - 1.0f;
                m_pConverted[x].b = pColor[x].b * 2.0f - 1.0f;
                m_pConverted[x].a = pColor[x].a * 2.0f - 1.0f;
            }
            break;
        case CODEC_BUMP:
            for (x = 0; x < m_Width; x++) {
                m_pConverted[x].r = pColor[x].r;
                m_pConverted[x].g = pColor[x].g;
                m_pConverted[x].b = pColor[x].b;
                m_pConverted[x].a = pColor[x].a * 2.0f - 1.0f;
            }
            break;
        }
        break;
    }
    return m_pConverted;
}

/* Makes the pixels of a decoded row clear black that are equal to the key in all four numbers */
void CD3DXCodec::ColorKey(D3DXCOLOR *pColor)
{
    D3DXCOLOR *pEnd = pColor + m_Width;

    for (D3DXCOLOR *p = pColor; p < pEnd; p++) {
        if (*p == m_ColorKey)
            p->r = p->g = p->b = p->a = 0.0f;
    }
}

/* Makes the codec for the format of pBlt. NULL if there is none or no memory; the caller deletes it */
CD3DXCodec *CD3DXCodec::Create(D3DX_BLT *pBlt)
{
    CD3DXCodec *pCodec = NULL;

    switch (pBlt->Format) {
    case D3DFMT_R8G8B8:             pCodec = new CD3DXCodec_R8G8B8(pBlt); break;
    case D3DFMT_A8R8G8B8:           pCodec = new CD3DXCodec_A8R8G8B8(pBlt); break;
    case D3DFMT_X8R8G8B8:           pCodec = new CD3DXCodec_X8R8G8B8(pBlt); break;
    case D3DFMT_R5G6B5:             pCodec = new CD3DXCodec_R5G6B5(pBlt); break;
    case D3DFMT_X1R5G5B5:           pCodec = new CD3DXCodec_X1R5G5B5(pBlt); break;
    case D3DFMT_A1R5G5B5:           pCodec = new CD3DXCodec_A1R5G5B5(pBlt); break;
    case D3DFMT_A4R4G4B4:           pCodec = new CD3DXCodec_A4R4G4B4(pBlt); break;
    case D3DFMT_R3G3B2:             pCodec = new CD3DXCodec_R3G3B2(pBlt); break;
    case D3DFMT_A8:                 pCodec = new CD3DXCodec_A8(pBlt); break;
    case D3DFMT_A8R3G3B2:           pCodec = new CD3DXCodec_A8R3G3B2(pBlt); break;
    case D3DFMT_X4R4G4B4:           pCodec = new CD3DXCodec_X4R4G4B4(pBlt); break;
    case D3DFMT_A2B10G10R10:        pCodec = new CD3DXCodec_A2B10G10R10(pBlt); break;
    case D3DFMT_G16R16:             pCodec = new CD3DXCodec_G16R16(pBlt); break;
    case D3DFMT_A8P8:               pCodec = new CD3DXCodec_A8P8(pBlt); break;
    case D3DFMT_P8:                 pCodec = new CD3DXCodec_P8(pBlt); break;
    case D3DFMT_L8:                 pCodec = new CD3DXCodec_L8(pBlt); break;
    case D3DFMT_A8L8:               pCodec = new CD3DXCodec_A8L8(pBlt); break;
    case D3DFMT_A4L4:               pCodec = new CD3DXCodec_A4L4(pBlt); break;
    case D3DFMT_V8U8:               pCodec = new CD3DXCodec_V8U8(pBlt); break;
    case D3DFMT_L6V5U5:             pCodec = new CD3DXCodec_L6V5U5(pBlt); break;
    case D3DFMT_X8L8V8U8:           pCodec = new CD3DXCodec_X8L8V8U8(pBlt); break;
    case D3DFMT_Q8W8V8U8:           pCodec = new CD3DXCodec_Q8W8V8U8(pBlt); break;
    case D3DFMT_V16U16:             pCodec = new CD3DXCodec_V16U16(pBlt); break;
    case D3DFMT_W11V11U10:          pCodec = new CD3DXCodec_W11V11U10(pBlt); break;
    case D3DFMT_A2W10V10U10:        pCodec = new CD3DXCodec_A2W10V10U10(pBlt); break;
    case D3DFMT_D16_LOCKABLE:       pCodec = new CD3DXCodec_D16_LOCKABLE(pBlt); break;
    case D3DFMT_D3DX_L16:           pCodec = new CD3DXCodec_D3DX_L16(pBlt); break;
    case D3DFMT_D3DX_A16L16:        pCodec = new CD3DXCodec_D3DX_A16L16(pBlt); break;
    case D3DFMT_D3DX_R16G16B16:     pCodec = new CD3DXCodec_D3DX_R16G16B16(pBlt); break;
    case D3DFMT_D3DX_A16R16G16B16:  pCodec = new CD3DXCodec_D3DX_A16R16G16B16(pBlt); break;
    case D3DFMT_UYVY:               pCodec = new CD3DXCodec_UYVY(pBlt); break;
    case D3DFMT_YUY2:               pCodec = new CD3DXCodec_YUY2(pBlt); break;
    case D3DFMT_DXT1:               pCodec = new CD3DXCodec_DXT1(pBlt); break;
    case D3DFMT_DXT2:               pCodec = new CD3DXCodec_DXT2(pBlt); break;
    case D3DFMT_DXT3:               pCodec = new CD3DXCodec_DXT3(pBlt); break;
    case D3DFMT_DXT4:               pCodec = new CD3DXCodec_DXT4(pBlt); break;
    case D3DFMT_DXT5:               pCodec = new CD3DXCodec_DXT5(pBlt); break;
    }

    if (pCodec && pCodec->m_bColorKey)
        pCodec->QuantizeColorKey();
    return pCodec;
}

/* ---- Colours to pixels */

/* The pattern of each Encode: multiply a colour (0 to 1) by the greatest number that its bits can hold, add the number for this place in the dither pattern, cut off, and put the bits together.
 * F2I cuts off only between F2IBegin and F2IEnd. Signed numbers are multiplied by a power of two. Nothing here keeps a colour within its limits.
 * ENCODE_ROW is what every Encode begins with. p: the place of the row in the image; pfDither: what is added to the numbers of a pixel before they are cut off */
#define ENCODE_ROW(type)                                                                    \
    if (m_SrcType)                                                                          \
        pColor = Convert(pColor);                                                           \
    type *p = (type *) (m_pData + y * m_RowPitch + z * m_SlicePitch);                       \
    const float *pfDither = &m_pfDither[(y & 3) * 8 + (z & 3)]

/* The brightness of a colour, by the weights of the standard BT.709 */
#define BRIGHTNESS(c)       ((c).r * 0.2125f + (c).g * 0.7154f + (c).b * 0.0721f)

void CD3DXCodec_R8G8B8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(BYTE);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        p[0] = (BYTE) F2I(pColor[x].b * 255.0f + f);
        p[1] = (BYTE) F2I(pColor[x].g * 255.0f + f);
        p[2] = (BYTE) F2I(pColor[x].r * 255.0f + f);
        p += 3;
    }
    F2IEnd();
}

void CD3DXCodec_A8R8G8B8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 255.0f + f);
        DWORD g = F2I(pColor[x].g * 255.0f + f);
        DWORD b = F2I(pColor[x].b * 255.0f + f);
        DWORD a = F2I(pColor[x].a * 255.0f + f);
        *p++ = (a << 24) | (r << 16) | (g << 8) | b;
    }
    F2IEnd();
}

void CD3DXCodec_X8R8G8B8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 255.0f + f);
        DWORD g = F2I(pColor[x].g * 255.0f + f);
        DWORD b = F2I(pColor[x].b * 255.0f + f);
        *p++ = (r << 16) | (g << 8) | b;
    }
    F2IEnd();
}

void CD3DXCodec_R5G6B5::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 31.0f + f);
        DWORD g = F2I(pColor[x].g * 63.0f + f);
        DWORD b = F2I(pColor[x].b * 31.0f + f);
        *p++ = (WORD) ((r << 11) | (g << 5) | b);
    }
    F2IEnd();
}

void CD3DXCodec_X1R5G5B5::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 31.0f + f);
        DWORD g = F2I(pColor[x].g * 31.0f + f);
        DWORD b = F2I(pColor[x].b * 31.0f + f);
        *p++ = (WORD) ((r << 10) | (g << 5) | b);
    }
    F2IEnd();
}

void CD3DXCodec_A1R5G5B5::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 31.0f + f);
        DWORD g = F2I(pColor[x].g * 31.0f + f);
        DWORD b = F2I(pColor[x].b * 31.0f + f);
        DWORD a = F2I(pColor[x].a * 1.0f + f);
        *p++ = (WORD) ((a << 15) | (r << 10) | (g << 5) | b);
    }
    F2IEnd();
}

void CD3DXCodec_A4R4G4B4::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 15.0f + f);
        DWORD g = F2I(pColor[x].g * 15.0f + f);
        DWORD b = F2I(pColor[x].b * 15.0f + f);
        DWORD a = F2I(pColor[x].a * 15.0f + f);
        *p++ = (WORD) ((a << 12) | (r << 8) | (g << 4) | b);
    }
    F2IEnd();
}

void CD3DXCodec_R3G3B2::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(BYTE);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 7.0f + f);
        DWORD g = F2I(pColor[x].g * 7.0f + f);
        DWORD b = F2I(pColor[x].b * 3.0f + f);
        *p++ = (BYTE) ((r << 5) | (g << 2) | b);
    }
    F2IEnd();
}

void CD3DXCodec_A8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(BYTE);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        *p++ = (BYTE) F2I(pColor[x].a * 255.0f + f);
    }
    F2IEnd();
}

void CD3DXCodec_A8R3G3B2::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 7.0f + f);
        DWORD g = F2I(pColor[x].g * 7.0f + f);
        DWORD b = F2I(pColor[x].b * 3.0f + f);
        DWORD a = F2I(pColor[x].a * 255.0f + f);
        *p++ = (WORD) ((a << 8) | (r << 5) | (g << 2) | b);
    }
    F2IEnd();
}

void CD3DXCodec_X4R4G4B4::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 15.0f + f);
        DWORD g = F2I(pColor[x].g * 15.0f + f);
        DWORD b = F2I(pColor[x].b * 15.0f + f);
        *p++ = (WORD) ((r << 8) | (g << 4) | b);
    }
    F2IEnd();
}

void CD3DXCodec_A2B10G10R10::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 1023.0f + f);
        DWORD g = F2I(pColor[x].g * 1023.0f + f);
        DWORD b = F2I(pColor[x].b * 1023.0f + f);
        DWORD a = F2I(pColor[x].a * 3.0f + f);
        *p++ = (a << 30) | (b << 20) | (g << 10) | r;
    }
    F2IEnd();
}

void CD3DXCodec_G16R16::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD r = F2I(pColor[x].r * 65535.0f + f);
        DWORD g = F2I(pColor[x].g * 65535.0f + f);
        *p++ = (g << 16) | r;
    }
    F2IEnd();
}

/* BUG (original): the entry of the palette that is nearest to the colour is meant. But the library compares the first colour of the row each time, not this one, and never sets fBest to what it found: so each entry
 * is nearer, and it is always the last one that is taken */
void CD3DXCodec_A8P8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        UINT uBest = 0;
        float fBest = FLT_MAX;

        for (UINT i = 0; i < 256; i++) {
            D3DXCOLOR d = *pColor - m_Palette[i];

            if (d.r * d.r + d.g * d.g + d.b * d.b < fBest)
                uBest = i;
        }
        *p++ = (WORD) ((F2I(pColor[x].a * 255.0f + f) << 8) | uBest);
    }
    F2IEnd();
}

/* Takes the entry of the palette that is nearest to the colour, alpha counted too. No dithering */
void CD3DXCodec_P8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    if (m_SrcType)
        pColor = Convert(pColor);

    BYTE *p = m_pData + y * m_RowPitch + z * m_SlicePitch;

    for (UINT x = 0; x < m_Width; x++) {
        UINT uBest = 0;
        float fBest = FLT_MAX;

        for (UINT i = 0; i < 256; i++) {
            D3DXCOLOR d = pColor[x] - m_Palette[i];
            float f = d.r * d.r + d.g * d.g + d.b * d.b + d.a * d.a;

            if (f < fBest) {
                fBest = f;
                uBest = i;
            }
        }
        *p++ = (BYTE) uBest;
    }
}

void CD3DXCodec_L8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(BYTE);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        *p++ = (BYTE) F2I(BRIGHTNESS(pColor[x]) * 255.0f + f);
    }
    F2IEnd();
}

void CD3DXCodec_A8L8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD l = F2I(BRIGHTNESS(pColor[x]) * 255.0f + f);
        DWORD a = F2I(pColor[x].a * 255.0f + f);
        *p++ = (WORD) ((a << 8) | l);
    }
    F2IEnd();
}

void CD3DXCodec_A4L4::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(BYTE);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD l = F2I(BRIGHTNESS(pColor[x]) * 15.0f + f);
        DWORD a = F2I(pColor[x].a * 15.0f + f);
        *p++ = (BYTE) ((a << 4) | l);
    }
    F2IEnd();
}

/* The bump map formats: red is u, green v, blue w; alpha is the brightness l, the fourth number q, or alpha.
 * BUG (original): a colour of 1.0, or so near that it is rounded up, becomes 128 (16, 512 ...), one more than the signed number can hold, and comes back as -1.0 */
void CD3DXCodec_V8U8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        int u = F2I(pColor[x].r * 128.0f + f);
        int v = F2I(pColor[x].g * 128.0f + f);
        *p++ = (WORD) (((v & 0xff) << 8) | (u & 0xff));
    }
    F2IEnd();
}

void CD3DXCodec_L6V5U5::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        int u = F2I(pColor[x].r * 16.0f + f);
        int v = F2I(pColor[x].g * 16.0f + f);
        int l = F2I(pColor[x].a * 63.0f + f);
        *p++ = (WORD) ((l << 10) | ((v & 0x1f) << 5) | (u & 0x1f));
    }
    F2IEnd();
}

void CD3DXCodec_X8L8V8U8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        int u = F2I(pColor[x].r * 128.0f + f);
        int v = F2I(pColor[x].g * 128.0f + f);
        int l = F2I(pColor[x].a * 255.0f + f);
        *p++ = ((l & 0xff) << 16) | ((v & 0xff) << 8) | (u & 0xff);
    }
    F2IEnd();
}

void CD3DXCodec_Q8W8V8U8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        int u = F2I(pColor[x].r * 128.0f + f);
        int v = F2I(pColor[x].g * 128.0f + f);
        int w = F2I(pColor[x].b * 128.0f + f);
        int q = F2I(pColor[x].a * 128.0f + f);
        *p++ = ((q & 0xff) << 24) | ((w & 0xff) << 16) | ((v & 0xff) << 8) | (u & 0xff);
    }
    F2IEnd();
}

void CD3DXCodec_V16U16::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        int u = F2I(pColor[x].r * 32768.0f + f);
        int v = F2I(pColor[x].g * 32768.0f + f);
        *p++ = ((v & 0xffff) << 16) | (u & 0xffff);
    }
    F2IEnd();
}

void CD3DXCodec_W11V11U10::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        int u = F2I(pColor[x].r * 512.0f + f);
        int v = F2I(pColor[x].g * 1024.0f + f);
        int w = F2I(pColor[x].b * 1024.0f + f);
        *p++ = ((w & 0x7ff) << 21) | ((v & 0x7ff) << 10) | (u & 0x3ff);
    }
    F2IEnd();
}

void CD3DXCodec_A2W10V10U10::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        int u = F2I(pColor[x].r * 512.0f + f);
        int v = F2I(pColor[x].g * 512.0f + f);
        int w = F2I(pColor[x].b * 512.0f + f);
        int a = F2I(pColor[x].a * 2.0f + f);        /* BUG (original): Decode divides by 3, so an alpha of 1 comes back as 2/3 */
        *p++ = (a << 30) | ((w & 0x3ff) << 20) | ((v & 0x3ff) << 10) | (u & 0x3ff);
    }
    F2IEnd();
}

/* A depth of 16 bits is treated like a grey of 16 bits */
void CD3DXCodec_D16_LOCKABLE::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        *p++ = (WORD) F2I(BRIGHTNESS(pColor[x]) * 65535.0f + f);
    }
    F2IEnd();
}

void CD3DXCodec_D3DX_L16::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        *p++ = (WORD) F2I(BRIGHTNESS(pColor[x]) * 65535.0f + f);
    }
    F2IEnd();
}

void CD3DXCodec_D3DX_A16L16::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORD l = F2I(BRIGHTNESS(pColor[x]) * 65535.0f + f);
        DWORD a = F2I(pColor[x].a * 65535.0f + f);
        *p++ = (a << 16) | l;
    }
    F2IEnd();
}

void CD3DXCodec_D3DX_R16G16B16::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(WORD);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        p[0] = (WORD) F2I(pColor[x].b * 65535.0f + f);
        p[1] = (WORD) F2I(pColor[x].g * 65535.0f + f);
        p[2] = (WORD) F2I(pColor[x].r * 65535.0f + f);
        p += 3;
    }
    F2IEnd();
}

void CD3DXCodec_D3DX_A16R16G16B16::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    ENCODE_ROW(DWORDLONG);

    F2IBegin();
    for (UINT x = 0; x < m_Width; x++) {
        float f = pfDither[x & 3];

        DWORDLONG r = F2I(pColor[x].r * 65535.0f + f);
        DWORDLONG g = F2I(pColor[x].g * 65535.0f + f);
        DWORDLONG b = F2I(pColor[x].b * 65535.0f + f);
        DWORDLONG a = F2I(pColor[x].a * 65535.0f + f);
        *p++ = (a << 48) | (r << 32) | (g << 16) | b;
    }
    F2IEnd();
}

/* ---- Pixels to colours: the same the other way round. What a format does not have becomes 0 (a colour; but blue of G16R16 becomes 1) or 1 (alpha). At the end the colour key, if there is one */

/* The row in the image, from p to pEnd */
#define DECODE_ROW(type)                                                                    \
    const type *p = (const type *) (m_pData + y * m_RowPitch + z * m_SlicePitch);           \
    const type *pEnd = p + m_Width

void CD3DXCodec_R8G8B8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    const BYTE *p = m_pData + y * m_RowPitch + z * m_SlicePitch;
    const BYTE *pEnd = p + m_RowBytes;

    while (p < pEnd) {
        pColor->r = p[2] * (1.0f / 255.0f);
        pColor->g = p[1] * (1.0f / 255.0f);
        pColor->b = p[0] * (1.0f / 255.0f);
        pColor->a = 1.0f;
        pColor++;
        p += 3;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A8R8G8B8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        pColor->r = ((*p >> 16) & 0xff) * (1.0f / 255.0f);
        pColor->g = ((*p >>  8) & 0xff) * (1.0f / 255.0f);
        pColor->b = ((*p      ) & 0xff) * (1.0f / 255.0f);
        pColor->a = ((*p >> 24)       ) * (1.0f / 255.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_X8R8G8B8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        pColor->r = ((*p >> 16) & 0xff) * (1.0f / 255.0f);
        pColor->g = ((*p >>  8) & 0xff) * (1.0f / 255.0f);
        pColor->b = ((*p      ) & 0xff) * (1.0f / 255.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_R5G6B5::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = ((*p >> 11)       ) * (1.0f / 31.0f);
        pColor->g = ((*p >>  5) & 0x3f) * (1.0f / 63.0f);
        pColor->b = ((*p      ) & 0x1f) * (1.0f / 31.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_X1R5G5B5::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = ((*p >> 10) & 0x1f) * (1.0f / 31.0f);
        pColor->g = ((*p >>  5) & 0x1f) * (1.0f / 31.0f);
        pColor->b = ((*p      ) & 0x1f) * (1.0f / 31.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A1R5G5B5::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = ((*p >> 10) & 0x1f) * (1.0f / 31.0f);
        pColor->g = ((*p >>  5) & 0x1f) * (1.0f / 31.0f);
        pColor->b = ((*p      ) & 0x1f) * (1.0f / 31.0f);
        pColor->a = (float) (*p >> 15);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A4R4G4B4::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = ((*p >>  8) & 0x0f) * (1.0f / 15.0f);
        pColor->g = ((*p >>  4) & 0x0f) * (1.0f / 15.0f);
        pColor->b = ((*p      ) & 0x0f) * (1.0f / 15.0f);
        pColor->a = ((*p >> 12)       ) * (1.0f / 15.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A2B10G10R10::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        pColor->r = ((*p      ) & 0x3ff) * (1.0f / 1023.0f);
        pColor->g = ((*p >> 10) & 0x3ff) * (1.0f / 1023.0f);
        pColor->b = ((*p >> 20) & 0x3ff) * (1.0f / 1023.0f);
        pColor->a = ((*p >> 30)        ) * (1.0f / 3.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_G16R16::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        pColor->r = ((*p      ) & 0xffff) * (1.0f / 65535.0f);
        pColor->g = ((*p >> 16)         ) * (1.0f / 65535.0f);
        pColor->b = 1.0f;
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_R3G3B2::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(BYTE);

    while (p < pEnd) {
        pColor->r = ((*p >> 5)       ) * (1.0f / 7.0f);
        pColor->g = ((*p >> 2) & 0x07) * (1.0f / 7.0f);
        pColor->b = ((*p     ) & 0x03) * (1.0f / 3.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(BYTE);

    while (p < pEnd) {
        pColor->r = 0.0f;
        pColor->g = 0.0f;
        pColor->b = 0.0f;
        pColor->a = *p * (1.0f / 255.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A8R3G3B2::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = ((*p >> 5) & 0x07) * (1.0f / 7.0f);
        pColor->g = ((*p >> 2) & 0x07) * (1.0f / 7.0f);
        pColor->b = ((*p     ) & 0x03) * (1.0f / 3.0f);
        pColor->a = ((*p >> 8)       ) * (1.0f / 255.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_X4R4G4B4::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = ((*p >>  8) & 0x0f) * (1.0f / 15.0f);
        pColor->g = ((*p >>  4) & 0x0f) * (1.0f / 15.0f);
        pColor->b = ((*p      ) & 0x0f) * (1.0f / 15.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A8P8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        *pColor = m_Palette[*p & 0xff];
        pColor->a = (*p >> 8) * (1.0f / 255.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_P8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(BYTE);

    while (p < pEnd) {
        *pColor = m_Palette[*p];
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_L8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(BYTE);

    while (p < pEnd) {
        pColor->r = pColor->g = pColor->b = *p * (1.0f / 255.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A8L8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = pColor->g = pColor->b = (*p & 0xff) * (1.0f / 255.0f);
        pColor->a = (*p >> 8) * (1.0f / 255.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A4L4::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(BYTE);

    while (p < pEnd) {
        pColor->r = pColor->g = pColor->b = (*p & 0x0f) * (1.0f / 15.0f);
        pColor->a = (*p >> 4) * (1.0f / 15.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_V8U8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = (signed char) (*p     ) * (1.0f / 128.0f);
        pColor->g = (signed char) (*p >> 8) * (1.0f / 128.0f);
        pColor->b = 0.0f;
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_L6V5U5::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        signed char u = (signed char) *p, v = (signed char) (*p >> 5);

        u <<= 3; u >>= 3;           /* the highest of the five bits is the sign */
        v <<= 3; v >>= 3;
        pColor->r = u * (1.0f / 16.0f);
        pColor->g = v * (1.0f / 16.0f);
        pColor->b = 0.0f;
        pColor->a = (*p >> 10) * (1.0f / 63.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_X8L8V8U8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        pColor->r = ((const signed char *) p)[0] * (1.0f / 128.0f);
        pColor->g = ((const signed char *) p)[1] * (1.0f / 128.0f);
        pColor->b = 0.0f;
        pColor->a = ((const BYTE *) p)[2] * (1.0f / 255.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_Q8W8V8U8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        pColor->r = ((const signed char *) p)[0] * (1.0f / 128.0f);
        pColor->g = ((const signed char *) p)[1] * (1.0f / 128.0f);
        pColor->b = ((const signed char *) p)[2] * (1.0f / 128.0f);
        pColor->a = ((const signed char *) p)[3] * (1.0f / 128.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_V16U16::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        pColor->r = (short) (*p      ) * (1.0f / 32768.0f);
        pColor->g = (short) (*p >> 16) * (1.0f / 32768.0f);
        pColor->b = 0.0f;
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_W11V11U10::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        short u = (short) *p, v = (short) (*p >> 10), w = (short) (*p >> 21);

        u <<= 6; u >>= 6;
        v <<= 5; v >>= 5;
        w <<= 5; w >>= 5;
        pColor->r = u * (1.0f / 512.0f);
        pColor->g = v * (1.0f / 1024.0f);
        pColor->b = w * (1.0f / 1024.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_A2W10V10U10::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        short u = (short) *p, v = (short) (*p >> 10), w = (short) (*p >> 20);

        u <<= 6; u >>= 6;
        v <<= 6; v >>= 6;
        w <<= 6; w >>= 6;
        pColor->r = u * (1.0f / 512.0f);
        pColor->g = v * (1.0f / 512.0f);
        pColor->b = w * (1.0f / 512.0f);
        pColor->a = (*p >> 30) * (1.0f / 3.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_D16_LOCKABLE::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = pColor->g = pColor->b = *p * (1.0f / 65535.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_D3DX_L16::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(WORD);

    while (p < pEnd) {
        pColor->r = pColor->g = pColor->b = *p * (1.0f / 65535.0f);
        pColor->a = 1.0f;
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_D3DX_A16L16::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORD);

    while (p < pEnd) {
        pColor->r = pColor->g = pColor->b = (*p & 0xffff) * (1.0f / 65535.0f);
        pColor->a = (*p >> 16) * (1.0f / 65535.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_D3DX_R16G16B16::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    const WORD *p = (const WORD *) (m_pData + y * m_RowPitch + z * m_SlicePitch);
    const WORD *pEnd = (const WORD *) ((const BYTE *) p + m_RowBytes);

    while (p < pEnd) {
        pColor->r = p[2] * (1.0f / 65535.0f);
        pColor->g = p[1] * (1.0f / 65535.0f);
        pColor->b = p[0] * (1.0f / 65535.0f);
        pColor->a = 1.0f;
        pColor++;
        p += 3;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

void CD3DXCodec_D3DX_A16R16G16B16::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    DECODE_ROW(DWORDLONG);

    while (p < pEnd) {
        pColor->r = ((DWORD) (*p >> 32) & 0xffff) * (1.0f / 65535.0f);
        pColor->g = ((DWORD) (*p >> 16) & 0xffff) * (1.0f / 65535.0f);
        pColor->b = ((DWORD) (*p      ) & 0xffff) * (1.0f / 65535.0f);
        pColor->a = ((DWORD) (*p >> 48)         ) * (1.0f / 65535.0f);
        p++, pColor++;
    }
    if (m_bColorKey) ColorKey(pColor - m_Width);
}

/* ---- YUV: two pixels share their colour. Two 16-bit words hold them: each has the brightness of its own pixel, the first also U, the second V. The class keeps one row decoded and writes it back when another
 * is wanted, or in the destructor: so a partly written pair keeps its other half */

#define CLAMP(x, low, high)     ((x) < (low) ? (low) : (x) > (high) ? (high) : (x))

CD3DXCodecYUV::CD3DXCodecYUV(D3DX_BLT *pBlt) : CD3DXCodec(pBlt, 0, CODEC_RGB)
{
    m_CacheBox.Left = m_Box.Left & ~1;
    m_CacheBox.Top = 0;
    m_CacheBox.Front = 0;
    m_CacheBox.Right = (m_Box.Right + 1) & ~1;
    m_CacheBox.Bottom = 0;
    m_CacheBox.Back = 0;
    m_CacheWidth = m_CacheBox.Right - m_CacheBox.Left;
    m_bDirty = FALSE;
    m_bCacheOK = TRUE;

    m_pCache = new D3DXCOLOR[m_CacheWidth];
    if (!m_pCache)
        m_bCacheOK = FALSE;

    if (pBlt->Format == D3DFMT_UYVY) {
        m_uShiftY = 8;
        m_uShiftUV = 0;
    } else {
        m_uShiftY = 0;
        m_uShiftUV = 8;
    }
}

CD3DXCodecYUV::~CD3DXCodecYUV()
{
    Commit();
    if (m_pCache)
        delete[] m_pCache;
}

/* Writes the kept row into the image, if it was changed */
HRESULT CD3DXCodecYUV::Commit()
{
    if (!m_bDirty || !m_bCacheOK)
        return S_OK;

    /* The numbers are those of the standard BT.601: brightness from 16 to 235, colour from 16 to 240 around 128. The library does not call F2IBegin here, so F2I rounds as the
     * processor is set, although a half has been added already. */
    WORD *p = (WORD *) (m_pData + m_CacheBox.Top * m_RowPitch + m_CacheBox.Front * m_SlicePitch + m_CacheBox.Left * 2);
    D3DXCOLOR *pColor = m_pCache;

    for (UINT x = m_CacheBox.Left; x < m_CacheBox.Right; x += 2, p += 2, pColor += 2) {
        float fY0 = pColor->r * 65.481f + pColor->g * 128.553f + pColor->b * 24.966f;
        float fY1 = pColor[1].r * 65.481f + pColor[1].g * 128.553f + pColor[1].b * 24.966f;
        float fU = pColor->b * 112.0f - pColor->g * 74.203f - pColor->r * 37.797f;
        float fV = pColor->r * 112.0f - (pColor->g * 93.786f + pColor->b * 18.214f);
        int y0 = F2I(fY0 + 0.5f) + 16;
        int y1 = F2I(fY1 + 0.5f) + 16;
        int u = F2I(fU + 0.5f) + 128;
        int v = F2I(fV + 0.5f) + 128;

        y0 = CLAMP(y0, 0, 255);
        y1 = CLAMP(y1, 0, 255);
        u = CLAMP(u, 0, 255);
        v = CLAMP(v, 0, 255);

        p[0] = (WORD) ((y0 << m_uShiftY) | (u << m_uShiftUV));
        p[1] = (WORD) ((y1 << m_uShiftY) | (v << m_uShiftUV));
    }
    m_bDirty = FALSE;
    return S_OK;
}

/* Makes the row y of the slice z the kept one, after it has written back the last one. bRead: fill it with what the image has there.
 * 0.00456621 is 1 / 219, for the range 16 to 235; the other four are 1.402, 0.344 and 0.714, and 1.772 of the standard, each divided by 224, for the range 16 to 240 */
HRESULT CD3DXCodecYUV::Fetch(UINT y, UINT z, BOOL bRead)
{
    HRESULT hr;

    if (!m_bCacheOK)
        return E_OUTOFMEMORY;

    if (y >= m_CacheBox.Top && y < m_CacheBox.Bottom && z >= m_CacheBox.Front && z < m_CacheBox.Back)
        return S_OK;

    if (FAILED(hr = Commit()))
        return hr;

    m_CacheBox.Top = y;
    m_CacheBox.Bottom = y + 1;
    m_CacheBox.Front = z;
    m_CacheBox.Back = z + 1;

    if (bRead) {
        const WORD *p = (const WORD *) (m_pData + y * m_RowPitch + z * m_SlicePitch + m_CacheBox.Left * 2);
        D3DXCOLOR *pColor = m_pCache;

        for (UINT x = m_CacheBox.Left; x < m_CacheBox.Right; x += 2) {
            float y0 = (float) ((p[0] >> m_uShiftY) & 0xff) - 16.0f;
            float u = (float) ((p[0] >> m_uShiftUV) & 0xff) - 128.0f;
            float y1 = (float) ((p[1] >> m_uShiftY) & 0xff) - 16.0f;
            float v = (float) ((p[1] >> m_uShiftUV) & 0xff) - 128.0f;

            pColor->r = 0.00456621f * y0 + 0.00625893f * v;
            pColor->g = 0.00456621f * y0 - 0.00153632f * u - 0.00318811f * v;
            pColor->b = 0.00456621f * y0 + 0.00791071f * u;
            pColor->a = 1.0f;
            pColor->r = CLAMP(pColor->r, 0.0f, 1.0f);
            pColor->g = CLAMP(pColor->g, 0.0f, 1.0f);
            pColor->b = CLAMP(pColor->b, 0.0f, 1.0f);

            pColor[1].r = 0.00456621f * y1 + 0.00625893f * v;
            pColor[1].g = 0.00456621f * y1 - 0.00153632f * u - 0.00318811f * v;
            pColor[1].b = 0.00456621f * y1 + 0.00791071f * u;
            pColor[1].a = 1.0f;
            pColor[1].r = CLAMP(pColor[1].r, 0.0f, 1.0f);
            pColor[1].g = CLAMP(pColor[1].g, 0.0f, 1.0f);
            pColor[1].b = CLAMP(pColor[1].b, 0.0f, 1.0f);

            p += 2;
            pColor += 2;
        }
    }
    return S_OK;
}

void CD3DXCodecYUV::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    if (m_SrcType) pColor = Convert(pColor);

    y += m_Box.Top;
    z += m_Box.Front;

    /* if the whole kept row is written over, it need not be read */
    if (FAILED(Fetch(y, z, m_CacheWidth != m_Width)))
        return;

    memcpy(&m_pCache[m_Box.Left - m_CacheBox.Left], pColor, m_Width * sizeof(D3DXCOLOR));
    m_bDirty = TRUE;
}

void CD3DXCodecYUV::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    y += m_Box.Top;
    z += m_Box.Front;

    if (FAILED(Fetch(y, z, TRUE)))
        return;

    memcpy(pColor, &m_pCache[m_Box.Left - m_CacheBox.Left], m_Width * sizeof(D3DXCOLOR));
    if (m_bColorKey) ColorKey(pColor);
}

void CD3DXCodecYUV::QuantizeColorKey() {}

/* ---- DXT: blocks of 4 by 4 pixels */

/* Which pixel of a block an image has that is 1, 2 or more pixels wide or high: x & mask */
#define MASK_OF(mask, size)     switch (size) { case 1: mask = 0; break; case 2: mask = 1; break; default: mask = 3; }

CD3DXCodecDXT::CD3DXCodecDXT(D3DX_BLT *pBlt) : CD3DXCodec(pBlt, 0, CODEC_RGB)
{
    MASK_OF(m_uMaskX, pBlt->Whole.Right);
    MASK_OF(m_uMaskY, pBlt->Whole.Bottom);
    m_bSmall = m_uMaskX != 3 || m_uMaskY != 3;

    switch (m_Format) {
    case D3DFMT_DXT1: m_uBlock = 8;  m_pfnEncode = D3DXEncodeDXT1; m_pfnDecode = D3DXDecodeDXT1; break;
    case D3DFMT_DXT2: m_uBlock = 16; m_pfnEncode = D3DXEncodeDXT2; m_pfnDecode = D3DXDecodeDXT2; break;
    case D3DFMT_DXT3: m_uBlock = 16; m_pfnEncode = D3DXEncodeDXT3; m_pfnDecode = D3DXDecodeDXT3; break;
    case D3DFMT_DXT4: m_uBlock = 16; m_pfnEncode = D3DXEncodeDXT4; m_pfnDecode = D3DXDecodeDXT4; break;
    case D3DFMT_DXT5: m_uBlock = 16; m_pfnEncode = D3DXEncodeDXT5; m_pfnDecode = D3DXDecodeDXT5;
    }

    m_BlockBox.Left = m_Box.Left & ~3;
    m_BlockBox.Top = m_Box.Top & ~3;
    m_BlockBox.Front = m_Box.Front;
    m_BlockBox.Right = (m_Box.Right + 3) & ~3;
    m_BlockBox.Bottom = (m_Box.Bottom + 3) & ~3;
    m_BlockBox.Back = m_Box.Back;
    m_uBlocksX = (m_BlockBox.Right - m_BlockBox.Left) / 4;
    m_uBlocksY = (m_BlockBox.Bottom - m_BlockBox.Top) / 4;
    m_uBlocksZ = m_BlockBox.Back - m_BlockBox.Front;

    m_uReadY = (UINT) -1; m_uReadZ = (UINT) -1;
    m_pRead = NULL; m_cRows = 0; m_pRows = NULL;
}

/* Rows of blocks that never got all their pixels are thrown away, not written */
CD3DXCodecDXT::~CD3DXCodecDXT()
{
    if (m_cRows && m_pRows) {
        ROW *pRow = m_pRows;

        for (UINT z = m_BlockBox.Front; z < m_BlockBox.Back; z++) {
            for (UINT y = m_BlockBox.Top; y < m_BlockBox.Bottom; y += 4) {
                delete[] pRow->pColor;
                pRow++;
            }
        }
    }
    delete[] m_pRead;
    delete[] m_pRows;
}

/* Only the numbers of bits count here, not what a block makes of its 16 colours. F2IBegin is not called */
void CD3DXCodecDXT::QuantizeColorKey()
{
    m_fAlphaMax = m_Format == D3DFMT_DXT2 || m_Format == D3DFMT_DXT3 ? 15.0f : 255.0f;
    m_fAlphaScale = 1.0f / m_fAlphaMax;

    m_ColorKey.r = F2I(m_ColorKey.r * 31.0f + 0.5f) * (1.0f / 31.0f);
    m_ColorKey.g = F2I(m_ColorKey.g * 63.0f + 0.5f) * (1.0f / 63.0f);
    m_ColorKey.b = F2I(m_ColorKey.b * 31.0f + 0.5f) * (1.0f / 31.0f);
    m_ColorKey.a = F2I(m_ColorKey.a * m_fAlphaMax + 0.5f) * m_fAlphaScale;
}

/* Puts a row of pixels into the memory of its row of blocks. When that has all its four rows, the blocks are made and written, and the memory goes to the next row of blocks or is let go. Rows may come in any
 * order. If there is no memory the row is lost, and nobody is told */
void CD3DXCodecDXT::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    y += m_Box.Top;
    z += m_Box.Front;

    if (!m_pRows) {
        m_pRows = new ROW[m_uBlocksY * m_uBlocksZ];
        if (!m_pRows)
            return;
        memset(m_pRows, 0, m_uBlocksY * m_uBlocksZ * sizeof(ROW));
    }

    ROW *pRow = &m_pRows[(z - m_BlockBox.Front) * m_uBlocksY + (y - m_BlockBox.Top) / 4];

    if (!pRow->pColor) {
        pRow->pColor = new D3DXCOLOR[m_uBlocksX * 16];
        if (!pRow->pColor)
            return;
        pRow->dwDone = 0;
        m_cRows++;
    }

    if (!pRow->dwDone) {
        /* The first pixels of this row of blocks. Blocks that reach over the box keep what they have outside it, so they must be read first. (y & 3 is the library's; the first row of the blocks,
         * y & ~3, must be meant) */
        UINT uBottom = max(4, m_Box.Bottom);

        if ((y & 3) < m_Box.Top || (y & 3) + 4 > uBottom) {
            const BYTE *pBlock = m_pData + z * m_SlicePitch + (y / 4) * m_RowPitch + (m_BlockBox.Left / 4) * m_uBlock;
            D3DXCOLOR *pTo = pRow->pColor;

            for (UINT x = m_BlockBox.Left; x < m_BlockBox.Right; x += 4) {
                m_pfnDecode(pTo, pBlock);
                pBlock += m_uBlock;
                pTo += 16;
            }
        } else {
            UINT uRight = max(4, m_Box.Right);

            if (m_BlockBox.Left < m_Box.Left)
                m_pfnDecode(pRow->pColor,
                    m_pData + z * m_SlicePitch + (y / 4) * m_RowPitch + (m_BlockBox.Left / 4) * m_uBlock);
            if (m_BlockBox.Right > uRight)              /* the last block, but it comes into the place of the first: so in the library */
                m_pfnDecode(pRow->pColor,
                    m_pData + z * m_SlicePitch + (y / 4) * m_RowPitch + ((m_BlockBox.Right - 4) / 4) * m_uBlock);
        }
    }

    if (m_SrcType)
        pColor = Convert(pColor);

    UINT x = m_Box.Left - m_BlockBox.Left;
    UINT uRow = (y - m_BlockBox.Top) & 3;           /* which of the four rows of pixels this is */
    UINT uEnd = x + m_Width;

    for (; x < uEnd; x++) {
        pRow->pColor[(((x & ~3) | uRow) << 2) | (x & 3)] = *pColor;
        pColor++;
    }

    uRow = (y - m_BlockBox.Top) & 3;                /* the library works it out a second time */
    if (!m_bSmall) {
        pRow->dwDone |= 1 << uRow;
    } else {
        for (UINT i = 0; i < 4; i++) {
            if ((i & m_uMaskY) == uRow)
                pRow->dwDone |= 1 << i;
        }
    }

    if (pRow->dwDone == 0xf) {
        BYTE *pBlock = m_pData + z * m_SlicePitch + (y / 4) * m_RowPitch + (m_BlockBox.Left / 4) * m_uBlock;
        D3DXCOLOR *pFrom = pRow->pColor;

        for (UINT x = m_BlockBox.Left; x < m_BlockBox.Right; x += 4) {
            if (m_bSmall) {
                for (UINT i = 0; i < 4; i++) {
                    for (UINT j = 0; j < 4; j++) {
                        UINT uTo = i * 4 + j;
                        UINT uFrom = (i & m_uMaskY) * 4 + (j & m_uMaskX);

                        if (uTo != uFrom)
                            pFrom[uTo] = pFrom[uFrom];
                    }
                }
            }
            m_pfnEncode(pBlock, pFrom);
            pBlock += m_uBlock;
            pFrom += 16;
        }

        /* the next row of blocks takes over the memory, if it has none yet */
        if (&pRow[1] < &m_pRows[m_uBlocksY * m_uBlocksZ] && !pRow[1].dwDone && !pRow[1].pColor) {
            pRow[1].pColor = pRow->pColor;
            pRow->pColor = NULL;
        } else {
            delete[] pRow->pColor;
            m_cRows--;
        }
        pRow->pColor = NULL;                        /* in the first case for the second time: so in the library */
    }
}

/* Gives a row of pixels. The row of blocks that it lies in is decoded whole and kept, so the other rows of it only have to be copied */
void CD3DXCodecDXT::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    UINT x;

    y += m_Box.Top;
    z += m_Box.Front;

    if (!m_pRead) {
        if (!(m_pRead = new D3DXCOLOR[m_uBlocksX * 16]))
            return;
    }

    if ((y & ~3) != m_uReadY || z != m_uReadZ) {
        m_uReadY = y & ~3;
        m_uReadZ = z;

        const BYTE *pBlock = m_pData + m_uReadZ * m_SlicePitch + (m_uReadY / 4) * m_RowPitch + (m_BlockBox.Left / 4) * m_uBlock;
        D3DXCOLOR *pTo = m_pRead;

        for (x = m_BlockBox.Left; x < m_BlockBox.Right; x += 4) {
            m_pfnDecode(pTo, pBlock);
            pBlock += m_uBlock;
            pTo += 16;
        }
    }

    UINT uLeft = m_Box.Left - m_BlockBox.Left;
    UINT uRow = (y - m_BlockBox.Top) & 3;
    UINT uEnd = uLeft + m_Width;

    for (x = uLeft; x < uEnd; x++)
        *pColor++ = m_pRead[(((x & ~3) | uRow) << 2) | (x & 3)];

    /* BUG (original): pColor stands behind the row now, and is not set back. So the library looks for the key in the memory behind the row, not in the row */
    if (m_bColorKey) {
        D3DXCOLOR *pEnd = pColor + m_Width;

        F2IBegin();
        while (pColor < pEnd) {
            D3DXCOLOR c;

            c.r = F2I(pColor->r * 31.0f + 0.5f) * (1.0f / 31.0f);
            c.g = F2I(pColor->g * 63.0f + 0.5f) * (1.0f / 63.0f);
            c.b = F2I(pColor->b * 31.0f + 0.5f) * (1.0f / 31.0f);
            c.a = F2I(pColor->a * m_fAlphaMax + 0.5f) * m_fAlphaScale;
            if (c == m_ColorKey)
                *pColor = D3DXCOLOR(0.0f, 0.0f, 0.0f, 0.0f);
            pColor++;
        }
        F2IEnd();
    }
}
