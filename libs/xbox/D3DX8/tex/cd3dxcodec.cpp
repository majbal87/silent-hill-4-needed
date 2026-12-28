/* cd3dxcodec.cpp: the image formats: rows of pixels turned into colours of four floats and back. Microsoft's own part of D3DX; written from the
 * program's bytes. CD3DXCodec::Create at the end chooses the class for a format. How the classes work is said in cd3dxcodec.h.
 * Names of the PC kit's d3dx8.lib: the classes, Decode, Encode, ColorKey, Create, Commit, Fetch, F2IBegin, F2I, F2IEnd. All other names are ours. */
#include <float.h>
#include <string.h>
#include "cd3dxcodec.h"
#include "dxtn.h"

/* The colours in DXT blocks are multiplied by their alpha, and divided again when read. Nothing in the program ever sets this to 0 */
static BOOL g_bPremultiply = TRUE;

/* What is added before a colour is cut down to few bits: always a half, or a pattern of 4 by 4 */
static float g_fDitherOff[4][8] = {
    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
    { 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f },
};

/* the pattern repeats after 4 columns; the codecs begin up to 3 further right for the slice z */
static float g_fDitherOn[4][8] = {
    { 0.96875f, 0.46875f, 0.84375f, 0.34375f, 0.96875f, 0.46875f, 0.84375f, 0.34375f },
    { 0.21875f, 0.71875f, 0.09375f, 0.59375f, 0.21875f, 0.71875f, 0.09375f, 0.59375f },
    { 0.78125f, 0.28125f, 0.90625f, 0.40625f, 0.78125f, 0.28125f, 0.90625f, 0.40625f },
    { 0.03125f, 0.53125f, 0.15625f, 0.65625f, 0.03125f, 0.53125f, 0.15625f, 0.65625f },
};

/* Float to whole number, cutting off. Between F2IBegin and F2IEnd the processor is set to do so by itself.
 * Most likely written by hand in the original as well: the compiler never writes fldcw and fistp in this way. */
static DWORD g_ulFPU;

static void F2IBegin()
{
    DWORD dwNew, dwOld;

    __asm {
        fnstcw     word ptr dwOld
        mov        eax, dwOld
        or         eax, 0x0c00          ; cut off, do not round
        mov        dwNew, eax
        fldcw      word ptr dwNew
    }
    g_ulFPU = dwOld;
}

static __forceinline int F2I(float f)
{
    volatile int i;                 /* volatile is for the compiler and our guess: the program writes the number to memory and reads it back */

    __asm {
        fld        f
        fistp      i
    }
    return i;
}

static __forceinline void F2IEnd()
{
    DWORD dw = g_ulFPU;

    __asm {
        fldcw      word ptr dw
    }
}

/* uBits: of a pixel, 0 if pixels share bytes (YUV and DXT). dwType: CODEC_... Turns the box of pBlt into one that begins at 0, unless pixels share
 * bytes. A palette that is asked for and missing becomes white */
CD3DXCodec::CD3DXCodec(D3DX_BLT *pBlt, UINT uBits, DWORD dwType)
{
    m_pData = (BYTE *) pBlt->pData;
    m_Format = pBlt->Format;
    m_RowPitch = pBlt->RowPitch;
    m_SlicePitch = pBlt->SlicePitch;
    m_Box = pBlt->Box;
    m_ColorKey = pBlt->ColorKey;
    m_bColorKey = pBlt->ColorKey != 0;
    m_pfDither = pBlt->bDither ? g_fDitherOn[0] : g_fDitherOff[0];
    m_PointBytes = uBits / 8;
    m_bLinear = uBits != 0;
    m_Type = dwType;

    if (m_Type == CODEC_P) {
        m_Type = CODEC_RGB;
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
    m_RowBytes = m_PointBytes * m_Width;

    if (m_bLinear) {
        /* let the data begin at the first pixel that is meant */
        m_pData += m_Box.Front * m_SlicePitch + m_Box.Top * m_RowPitch + m_Box.Left * m_PointBytes;
        m_Box.Left = 0;
        m_Box.Top = 0;
        m_Box.Front = 0;
        m_Box.Right = m_Width;
        m_Box.Bottom = m_Height;
        m_Box.Back = m_Depth;
    }
}

void CD3DXCodec::ColorKey(D3DXCOLOR *pColor)
{
    D3DXCOLOR *pEnd = pColor + m_Width;

    while (pColor < pEnd) {
        if (*pColor == m_ColorKey)
            pColor->r = pColor->g = pColor->b = pColor->a = 0.0f;
        pColor++;
    }
}

/* ---- colours to pixels: one Encode for each format. It scales each part from 0 .. 1 to the format's range, adds the half or the pattern (f) and
   cuts off. Nothing holds a colour between 0 and 1 here */

#define ENCODE(name, type)                                                                  \
void CD3DXCodec_##name::Encode(UINT y, UINT z, D3DXCOLOR *pColor)                           \
{                                                                                           \
    type *p = (type *) (m_pData + y * m_RowPitch + z * m_SlicePitch);                       \
    const float *pfDither = &m_pfDither[(y & 3) * 8 + (z & 3)];                             \
                                                                                            \
    F2IBegin();                                                                             \
    for (UINT x = 0; x < m_Width; x++) {                                                    \
        float f = pfDither[x & 3];

#define ENCODE_END                                                                          \
    }                                                                                       \
    F2IEnd();                                                                               \
}

ENCODE(R8G8B8, BYTE)
        p[0] = (BYTE) F2I(pColor[x].b * 255.0f + f);
        p[1] = (BYTE) F2I(pColor[x].g * 255.0f + f);
        p[2] = (BYTE) F2I(pColor[x].r * 255.0f + f);
        p += 3;
ENCODE_END

ENCODE(A8R8G8B8, DWORD)
        DWORD r = F2I(pColor[x].r * 255.0f + f), g = F2I(pColor[x].g * 255.0f + f), b = F2I(pColor[x].b * 255.0f + f), a = F2I(pColor[x].a * 255.0f + f);
        *p++ = (a << 24) | (r << 16) | (g << 8) | b;
ENCODE_END

ENCODE(X8R8G8B8, DWORD)
        DWORD r = F2I(pColor[x].r * 255.0f + f), g = F2I(pColor[x].g * 255.0f + f), b = F2I(pColor[x].b * 255.0f + f);
        *p++ = (r << 16) | (g << 8) | b;
ENCODE_END

ENCODE(R5G6B5, WORD)
        DWORD r = F2I(pColor[x].r * 31.0f + f), g = F2I(pColor[x].g * 63.0f + f), b = F2I(pColor[x].b * 31.0f + f);
        *p++ = (WORD) ((r << 11) | (g << 5) | b);
ENCODE_END

ENCODE(X1R5G5B5, WORD)
        DWORD r = F2I(pColor[x].r * 31.0f + f), g = F2I(pColor[x].g * 31.0f + f), b = F2I(pColor[x].b * 31.0f + f);
        *p++ = (WORD) ((r << 10) | (g << 5) | b);
ENCODE_END

ENCODE(A1R5G5B5, WORD)
        DWORD r = F2I(pColor[x].r * 31.0f + f), g = F2I(pColor[x].g * 31.0f + f), b = F2I(pColor[x].b * 31.0f + f), a = F2I(pColor[x].a * 1.0f + f);
        *p++ = (WORD) ((a << 15) | (r << 10) | (g << 5) | b);
ENCODE_END

ENCODE(A4R4G4B4, WORD)
        DWORD r = F2I(pColor[x].r * 15.0f + f), g = F2I(pColor[x].g * 15.0f + f), b = F2I(pColor[x].b * 15.0f + f), a = F2I(pColor[x].a * 15.0f + f);
        *p++ = (WORD) ((a << 12) | (r << 8) | (g << 4) | b);
ENCODE_END

ENCODE(A8, BYTE)
        *p++ = (BYTE) F2I(pColor[x].a * 255.0f + f);
ENCODE_END

/* the entry of the palette that is nearest to the colour */
void CD3DXCodec_P8::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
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

/* brightness: how much red, green and blue count for the eye (the factors of BT.709) */
ENCODE(L8, BYTE)
        *p++ = (BYTE) F2I((pColor[x].r * 0.2125f + pColor[x].g * 0.7154f + pColor[x].b * 0.0721f) * 255.0f + f);
ENCODE_END

ENCODE(A8L8, WORD)
        DWORD l = F2I((pColor[x].r * 0.2125f + pColor[x].g * 0.7154f + pColor[x].b * 0.0721f) * 255.0f + f), a = F2I(pColor[x].a * 255.0f + f);
        *p++ = (WORD) ((a << 8) | l);
ENCODE_END

ENCODE(V8U8, WORD)
        int u = F2I(pColor[x].r * 128.0f + f), v = F2I(pColor[x].g * 128.0f + f);
        *p++ = (WORD) (((v & 0xff) << 8) | (u & 0xff));
ENCODE_END

ENCODE(L6V5U5, WORD)
        int u = F2I(pColor[x].r * 16.0f + f), v = F2I(pColor[x].g * 16.0f + f), l = F2I(pColor[x].a * 63.0f + f);
        *p++ = (WORD) ((l << 10) | ((v & 0x1f) << 5) | (u & 0x1f));
ENCODE_END

ENCODE(Q8W8V8U8, DWORD)
        int u = F2I(pColor[x].r * 128.0f + f), v = F2I(pColor[x].g * 128.0f + f), w = F2I(pColor[x].b * 128.0f + f), q = F2I(pColor[x].a * 128.0f + f);
        *p++ = ((q & 0xff) << 24) | ((w & 0xff) << 16) | ((v & 0xff) << 8) | (u & 0xff);
ENCODE_END

ENCODE(V16U16, DWORD)
        int u = F2I(pColor[x].r * 32768.0f + f), v = F2I(pColor[x].g * 32768.0f + f);
        *p++ = ((v & 0xffff) << 16) | (u & 0xffff);
ENCODE_END

/* ---- pixels to colours: one Decode for each format. A format without alpha gives 1 */

#define DECODE(name, type)                                                                  \
void CD3DXCodec_##name::Decode(UINT y, UINT z, D3DXCOLOR *pColor)                           \
{                                                                                           \
    const type *p = (const type *) (m_pData + y * m_RowPitch + z * m_SlicePitch);           \
    const type *pEnd = p + m_Width;                                                         \
                                                                                            \
    while (p < pEnd) {

#define DECODE_END                                                                          \
        p++;                                                                                \
        pColor++;                                                                           \
    }                                                                                       \
    if (m_bColorKey)                                                                        \
        ColorKey(pColor - m_Width);                                                         \
}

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
    if (m_bColorKey)
        ColorKey(pColor - m_Width);
}

DECODE(A8R8G8B8, DWORD)
        pColor->r = ((*p >> 16) & 0xff) * (1.0f / 255.0f);
        pColor->g = ((*p >>  8) & 0xff) * (1.0f / 255.0f);
        pColor->b = ((*p      ) & 0xff) * (1.0f / 255.0f);
        pColor->a = ((*p >> 24)       ) * (1.0f / 255.0f);
DECODE_END

DECODE(X8R8G8B8, DWORD)
        pColor->r = ((*p >> 16) & 0xff) * (1.0f / 255.0f);
        pColor->g = ((*p >>  8) & 0xff) * (1.0f / 255.0f);
        pColor->b = ((*p      ) & 0xff) * (1.0f / 255.0f);
        pColor->a = 1.0f;
DECODE_END

DECODE(R5G6B5, WORD)
        pColor->r = ((*p >> 11)       ) * (1.0f / 31.0f);
        pColor->g = ((*p >>  5) & 0x3f) * (1.0f / 63.0f);
        pColor->b = ((*p      ) & 0x1f) * (1.0f / 31.0f);
        pColor->a = 1.0f;
DECODE_END

DECODE(X1R5G5B5, WORD)
        pColor->r = ((*p >> 10) & 0x1f) * (1.0f / 31.0f);
        pColor->g = ((*p >>  5) & 0x1f) * (1.0f / 31.0f);
        pColor->b = ((*p      ) & 0x1f) * (1.0f / 31.0f);
        pColor->a = 1.0f;
DECODE_END

DECODE(A1R5G5B5, WORD)
        pColor->r = ((*p >> 10) & 0x1f) * (1.0f / 31.0f);
        pColor->g = ((*p >>  5) & 0x1f) * (1.0f / 31.0f);
        pColor->b = ((*p      ) & 0x1f) * (1.0f / 31.0f);
        pColor->a = (float) (*p >> 15);
DECODE_END

DECODE(A4R4G4B4, WORD)
        pColor->r = ((*p >>  8) & 0x0f) * (1.0f / 15.0f);
        pColor->g = ((*p >>  4) & 0x0f) * (1.0f / 15.0f);
        pColor->b = ((*p      ) & 0x0f) * (1.0f / 15.0f);
        pColor->a = ((*p >> 12)       ) * (1.0f / 15.0f);
DECODE_END

DECODE(A8, BYTE)
        pColor->r = 1.0f;
        pColor->g = 1.0f;
        pColor->b = 1.0f;
        pColor->a = *p * (1.0f / 255.0f);
DECODE_END

void CD3DXCodec_P8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    const BYTE *p = m_pData + y * m_RowPitch + z * m_SlicePitch;
    const BYTE *pEnd = p + m_Width;

    while (p < pEnd) {
        *pColor = m_Palette[*p++];
        pColor++;
    }
    if (m_bColorKey)
        ColorKey(pColor - m_Width);
}

void CD3DXCodec_L8::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    const BYTE *p = m_pData + y * m_RowPitch + z * m_SlicePitch;
    const BYTE *pEnd = p + m_Width;

    while (p < pEnd) {
        pColor->r = pColor->g = pColor->b = *p++ * (1.0f / 255.0f);
        pColor->a = 1.0f;
        pColor++;
    }
    if (m_bColorKey)
        ColorKey(pColor - m_Width);
}

DECODE(A8L8, WORD)
        pColor->r = pColor->g = pColor->b = (*p & 0xff) * (1.0f / 255.0f);
        pColor->a = (*p >> 8) * (1.0f / 255.0f);
DECODE_END

/* ---- YUV: two pixels share their colour */

static __forceinline int Clamp(int i, int iMin, int iMax)       { return i < iMin ? iMin : i > iMax ? iMax : i; }
/* the same for floats, not as a function: the program reads the number again for each comparison */
#define CLAMP(f, fMin, fMax)   ((f) < (fMin) ? (fMin) : (f) > (fMax) ? (fMax) : (f))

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

/* Writes the kept row into the image, if it was changed */
HRESULT CD3DXCodecYUV::Commit()
{
    if (!m_bDirty || !m_bCacheOK)
        return S_OK;

    /* The numbers are those of the standard BT.601: brightness from 16 to 235, colour from 16 to 240 around 128. The program does not call F2IBegin
     * here, so F2I rounds as the processor is set, although a half has been added already. */
    WORD *p = (WORD *) (m_pData + m_CacheBox.Top * m_RowPitch + m_CacheBox.Front * m_SlicePitch + m_CacheBox.Left * 2);
    D3DXCOLOR *pColor = m_pCache;

    for (UINT x = m_CacheBox.Left; x < m_CacheBox.Right; x += 2) {
        float fY0 = pColor[0].r * 65.481f + pColor[0].g * 128.553f + pColor[0].b * 24.966f;
        float fY1 = pColor[1].r * 65.481f + pColor[1].g * 128.553f + pColor[1].b * 24.966f;
        float fU = pColor[0].b * 112.0f - pColor[0].g * 74.203f - pColor[0].r * 37.797f;
        float fV = pColor[0].r * 112.0f - (pColor[0].g * 93.786f + pColor[0].b * 18.214f);
        int y0 = F2I(fY0 + 0.5f) + 16;
        int y1 = F2I(fY1 + 0.5f) + 16;
        int u = F2I(fU + 0.5f) + 128;
        int v = F2I(fV + 0.5f) + 128;

        y0 = Clamp(y0, 0, 255);
        y1 = Clamp(y1, 0, 255);
        u = Clamp(u, 0, 255);
        v = Clamp(v, 0, 255);

        p[0] = (WORD) ((y0 << m_uShiftY) | (u << m_uShiftUV));
        p[1] = (WORD) ((y1 << m_uShiftY) | (v << m_uShiftUV));
        p += 2;
        pColor += 2;
    }
    m_bDirty = FALSE;
    return S_OK;
}

/* Makes the row y the kept one; bRead: with what the image has there */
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

            pColor[0].r = 0.00456621f * y0 + 0.00625893f * v;
            pColor[0].g = 0.00456621f * y0 - 0.00153632f * u - 0.00318811f * v;
            pColor[0].b = 0.00456621f * y0 + 0.00791071f * u;
            pColor[0].a = 1.0f;
            pColor[0].r = CLAMP(pColor[0].r, 0.0f, 1.0f);
            pColor[0].g = CLAMP(pColor[0].g, 0.0f, 1.0f);
            pColor[0].b = CLAMP(pColor[0].b, 0.0f, 1.0f);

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

/* Puts a row into the cache; Commit writes it when the next row comes */
void CD3DXCodecYUV::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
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
    if (m_bColorKey)
        ColorKey(pColor);
}

/* ---- DXT: blocks of 4 by 4 pixels */

/* An image that is only 1 or 2 pixels wide or high still has whole blocks; then the masks repeat its pixels in the block */
CD3DXCodecDXT::CD3DXCodecDXT(D3DX_BLT *pBlt) : CD3DXCodec(pBlt, 0, CODEC_RGB)
{
    m_bSmall = FALSE;

    switch (pBlt->Whole.Right) {
    case 1:  m_uMaskX = 0; m_bSmall = TRUE; break;
    case 2:  m_uMaskX = 1; m_bSmall = TRUE; break;
    default: m_uMaskX = 3; break;
    }
    switch (pBlt->Whole.Bottom) {
    case 1:  m_uMaskY = 0; m_bSmall = TRUE; break;
    case 2:  m_uMaskY = 1; m_bSmall = TRUE; break;
    default: m_uMaskY = 3; break;
    }

    m_CacheBox.Left = m_Box.Left & ~3;
    m_CacheBox.Top = 0;
    m_CacheBox.Front = 0;
    m_CacheBox.Right = (m_Box.Right + 3) & ~3;
    m_CacheBox.Bottom = 0;
    m_CacheBox.Back = 0;
    m_uLastTop = 0;
    m_CacheWidth = m_CacheBox.Right - m_CacheBox.Left;
    m_bDirty = FALSE;
    m_bCacheOK = TRUE;

    for (UINT i = 0; i < 4; i++) {
        m_pCache[i] = new D3DXCOLOR[m_CacheWidth];
        if (!m_pCache[i])
            m_bCacheOK = FALSE;
    }
}

/* Writes the kept rows into the image, if they were changed: block by block */
HRESULT CD3DXCodecDXT::Commit()
{
    if (!m_bDirty || !m_bCacheOK)
        return S_OK;

    BOOL bPremultiply = g_bPremultiply;

    for (UINT x = m_CacheBox.Left; x < m_CacheBox.Right; x += 4) {
        DWORD dwBlock[4][4], *pdw;

        F2IBegin();
        pdw = dwBlock[0];
        if (bPremultiply) {
            for (UINT i = 0; i < 4; i++) {
                const D3DXCOLOR *pColor = &m_pCache[i][x - m_CacheBox.Left];

                for (UINT j = 0; j < 4; j++) {
                    DWORD r = F2I(pColor->r * pColor->a * 255.0f + 0.5f), g = F2I(pColor->g * pColor->a * 255.0f + 0.5f), b = F2I(pColor->b * pColor->a * 255.0f + 0.5f), a = F2I(pColor->a * 255.0f + 0.5f);
                    *pdw++ = (a << 24) | (r << 16) | (g << 8) | b;
                    pColor++;
                }
            }
        } else {
            for (UINT i = 0; i < 4; i++) {
                const D3DXCOLOR *pColor = &m_pCache[i][x - m_CacheBox.Left];

                for (UINT j = 0; j < 4; j++) {
                    DWORD r = F2I(pColor->r * 255.0f + 0.5f), g = F2I(pColor->g * 255.0f + 0.5f), b = F2I(pColor->b * 255.0f + 0.5f), a = F2I(pColor->a * 255.0f + 0.5f);
                    *pdw++ = (a << 24) | (r << 16) | (g << 8) | b;
                    pColor++;
                }
            }
        }
        F2IEnd();

        if (m_bSmall) {
            for (UINT i = 0; i < 4; i++)
                for (UINT j = 0; j < 4; j++)
                    dwBlock[i][j] = dwBlock[i & m_uMaskY][j & m_uMaskX];
        }

        switch (m_Format) {
        case D3DFMT_DXT1:
            EncodeDXT1((DXTCOLOR *) dwBlock, (DXTBLOCK *) (m_pData + (m_CacheBox.Top / 4) * m_RowPitch + m_CacheBox.Front * m_SlicePitch + (x / 4) * 8));
            break;
        case D3DFMT_DXT3:
            EncodeDXT3((DXTCOLOR *) dwBlock, m_pData + (m_CacheBox.Top / 4) * m_RowPitch + m_CacheBox.Front * m_SlicePitch + (x / 4) * 16);
            break;
        case D3DFMT_DXT5:
            EncodeDXT5((DXTCOLOR *) dwBlock, m_pData + (m_CacheBox.Top / 4) * m_RowPitch + m_CacheBox.Front * m_SlicePitch + (x / 4) * 16);
            break;
        }
    }
    m_bDirty = FALSE;
    return S_OK;
}

/* Makes the four rows around y the kept ones; bRead: with what the image has there */
HRESULT CD3DXCodecDXT::Fetch(UINT y, UINT z, BOOL bRead)
{
    HRESULT hr;

    if (!m_bCacheOK)
        return E_OUTOFMEMORY;

    if (y >= m_CacheBox.Top && y < m_CacheBox.Bottom && z >= m_CacheBox.Front && z < m_CacheBox.Back)
        return S_OK;

    if (FAILED(hr = Commit()))
        return hr;

    m_CacheBox.Top = y & ~3;
    m_CacheBox.Bottom = m_CacheBox.Top + 4;
    m_CacheBox.Front = z;
    m_CacheBox.Back = z + 1;

    /* a row of blocks above the lowest one so far has been written already and must be read, whatever the caller says */
    if (m_uLastTop > m_CacheBox.Top)
        bRead = TRUE;
    else
        m_uLastTop = m_CacheBox.Top;

    if (bRead) {
        BOOL bPremultiply = g_bPremultiply;

        for (UINT x = m_CacheBox.Left; x < m_CacheBox.Right; x += 4) {
            DWORD dwBlock[16];

            switch (m_Format) {
            case D3DFMT_DXT1:
                DecodeDXT1((const DXTBLOCK *) (m_pData + (y / 4) * m_RowPitch + z * m_SlicePitch + (x / 4) * 8), (DXTCOLOR *) dwBlock);
                break;
            case D3DFMT_DXT3:
                DecodeDXT3(m_pData + (y / 4) * m_RowPitch + z * m_SlicePitch + (x / 4) * 16, (DXTCOLOR *) dwBlock);
                break;
            case D3DFMT_DXT5:
                DecodeDXT5(m_pData + (y / 4) * m_RowPitch + z * m_SlicePitch + (x / 4) * 16, (DXTCOLOR *) dwBlock);
                break;
            }

            DWORD *pdw = dwBlock;

            for (UINT i = 0; i < 4; i++) {
                D3DXCOLOR *pColor = &m_pCache[i][x - m_CacheBox.Left];

                for (UINT j = 0; j < 4; j++) {
                    pColor->a = ((*pdw >> 24) & 0xff) * (1.0f / 255.0f);
                    pColor->r = ((*pdw >> 16) & 0xff) * (1.0f / 255.0f);
                    pColor->g = ((*pdw >>  8) & 0xff) * (1.0f / 255.0f);
                    pColor->b = ((*pdw      ) & 0xff) * (1.0f / 255.0f);

                    if (bPremultiply) {
                        if (0.0f == pColor->a) {
                            pColor->r = 0.0f;
                            pColor->g = 0.0f;
                            pColor->b = 0.0f;
                        } else if (1.0f > pColor->a) {
                            pColor->r = pColor->r < pColor->a ? pColor->r / pColor->a : 1.0f;
                            pColor->g = pColor->g < pColor->a ? pColor->g / pColor->a : 1.0f;
                            pColor->b = pColor->b < pColor->a ? pColor->b / pColor->a : 1.0f;
                        }
                    }
                    pColor++;
                    pdw++;
                }
            }
        }
    }
    return S_OK;
}

/* As with YUV. A block is written when a row outside of it is asked for */
void CD3DXCodecDXT::Encode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    y += m_Box.Top;
    z += m_Box.Front;

    if (FAILED(Fetch(y, z, m_CacheWidth != m_Width)))
        return;

    memcpy(&m_pCache[y - m_CacheBox.Top][m_Box.Left - m_CacheBox.Left], pColor, m_Width * sizeof(D3DXCOLOR));
    m_bDirty = TRUE;
}

void CD3DXCodecDXT::Decode(UINT y, UINT z, D3DXCOLOR *pColor)
{
    y += m_Box.Top;
    z += m_Box.Front;

    if (FAILED(Fetch(y, z, TRUE)))
        return;

    memcpy(pColor, &m_pCache[y - m_CacheBox.Top][m_Box.Left - m_CacheBox.Left], m_Width * sizeof(D3DXCOLOR));
    if (m_bColorKey)
        ColorKey(pColor);
}

/* The codec for the format of pBlt, or NULL if there is none for it or no memory. The caller deletes it. A swizzled format and its LIN_ form have the
   same codec: the pixels must stand in rows in both */
CD3DXCodec *CD3DXCodec::Create(D3DX_BLT *pBlt)
{
    switch (pBlt->Format) {
    case D3DFMT_R8G8B8:         return new CD3DXCodec_R8G8B8(pBlt);
    case D3DFMT_A8R8G8B8:
    case D3DFMT_LIN_A8R8G8B8:   return new CD3DXCodec_A8R8G8B8(pBlt);
    case D3DFMT_X8R8G8B8:
    case D3DFMT_LIN_X8R8G8B8:   return new CD3DXCodec_X8R8G8B8(pBlt);
    case D3DFMT_R5G6B5:
    case D3DFMT_LIN_R5G6B5:     return new CD3DXCodec_R5G6B5(pBlt);
    case D3DFMT_X1R5G5B5:
    case D3DFMT_LIN_X1R5G5B5:   return new CD3DXCodec_X1R5G5B5(pBlt);
    case D3DFMT_A1R5G5B5:
    case D3DFMT_LIN_A1R5G5B5:   return new CD3DXCodec_A1R5G5B5(pBlt);
    case D3DFMT_A4R4G4B4:
    case D3DFMT_LIN_A4R4G4B4:   return new CD3DXCodec_A4R4G4B4(pBlt);
    case D3DFMT_A8:
    case D3DFMT_LIN_A8:         return new CD3DXCodec_A8(pBlt);
    case D3DFMT_P8:             return new CD3DXCodec_P8(pBlt);
    case D3DFMT_L8:
    case D3DFMT_LIN_L8:         return new CD3DXCodec_L8(pBlt);
    case D3DFMT_A8L8:
    case D3DFMT_LIN_A8L8:       return new CD3DXCodec_A8L8(pBlt);
    case D3DFMT_V8U8:
    case D3DFMT_LIN_V8U8:       return new CD3DXCodec_V8U8(pBlt);
    case D3DFMT_L6V5U5:         return new CD3DXCodec_L6V5U5(pBlt);
    case D3DFMT_Q8W8V8U8:       return new CD3DXCodec_Q8W8V8U8(pBlt);
    case D3DFMT_V16U16:         return new CD3DXCodec_V16U16(pBlt);
    case D3DFMT_UYVY:           return new CD3DXCodec_UYVY(pBlt);
    case D3DFMT_YUY2:           return new CD3DXCodec_YUY2(pBlt);
    case D3DFMT_DXT1:           return new CD3DXCodec_DXT1(pBlt);
    case D3DFMT_DXT3:           return new CD3DXCodec_DXT3(pBlt);
    case D3DFMT_DXT5:           return new CD3DXCodec_DXT5(pBlt);
    }
    return NULL;
}
