/* cd3dxblt.cpp: copies an image into another one, with another format or size. Microsoft's own part of D3DX; written from the program's bytes.
 * Blt at the end is the only way in: it makes a codec for each side (cd3dxcodec.cpp) and asks the functions above it one after the other, and the
 * first that fits does the work: the same format and size; the same size; and then one function for each filter. All but the first and those for half
 * the size turn rows into colours of four floats (Decode) and write them in the new format (Encode). What the filters do is said at D3DX_FILTER_ in
 * cd3dxblt.h. The functions with 3D are for images of several slices; nothing in this program copies any. */
#include <string.h>
#include <math.h>
#include "cd3dxblt.h"

CD3DXBlt::CD3DXBlt()
{
    m_pDst = NULL;
    m_pSrc = NULL;
}

CD3DXBlt::~CD3DXBlt()
{
    if (m_pDst)
        delete m_pDst;
    if (m_pSrc)
        delete m_pSrc;
}

/* DXT blocks, whole and unchanged: 8 or 16 bytes for 4 x 4 pixels */
HRESULT CD3DXBlt::BltSame_DXTn()
{
    if ((m_pSrc->m_Box.Left | m_pSrc->m_Box.Top | m_pSrc->m_Box.Right | m_pSrc->m_Box.Bottom) & 3)
        return E_FAIL;
    if ((m_pDst->m_Box.Left | m_pDst->m_Box.Top | m_pDst->m_Box.Right | m_pDst->m_Box.Bottom) & 3)
        return E_FAIL;

    UINT uBlock;

    switch (m_pDst->m_Format) {
    case D3DFMT_DXT1: uBlock = 8; break;
    case D3DFMT_DXT3: uBlock = 16; break;
    case D3DFMT_DXT5: uBlock = 16; break;
    default: return E_FAIL;
    }

    UINT uRow = (m_pDst->m_Width >> 2) * uBlock;
    BYTE *pDst = m_pDst->m_pData + m_pDst->m_Box.Front * m_pDst->m_SlicePitch + (m_pDst->m_Box.Top >> 2) * m_pDst->m_RowPitch + (m_pDst->m_Box.Left >> 2) * uBlock;
    BYTE *pSrc = m_pSrc->m_pData + m_pSrc->m_Box.Front * m_pSrc->m_SlicePitch + (m_pSrc->m_Box.Top >> 2) * m_pSrc->m_RowPitch + (m_pSrc->m_Box.Left >> 2) * uBlock;

    for (UINT z = 0; z < m_pDst->m_Depth; z++) {
        BYTE *pDstRow = pDst;
        BYTE *pSrcRow = pSrc;

        for (UINT y = 0; y < m_pDst->m_Height; y += 4) {
            memcpy(pDstRow, pSrcRow, uRow);
            pDstRow += m_pDst->m_RowPitch;
            pSrcRow += m_pSrc->m_RowPitch;
        }
        pDst += m_pDst->m_SlicePitch;
        pDst += m_pSrc->m_SlicePitch;       /* BUG (original): pSrc must be meant. It shows only with images of several slices */
    }
    return S_OK;
}

/* ---- Half the size, straight from pixel to pixel: the mean of 2 x 2. The colours of a pixel stay in one number; the sums need two bits more, so
 * those that lie next to each other are added apart. The number added at the end is the half that rounds. */

HRESULT CD3DXBlt::BltBox2D_A8R8G8B8()
{
    BYTE *pDstRow = m_pDst->m_pData;
    BYTE *pSrcRow = m_pSrc->m_pData;
    BYTE *pSrcEnd = pSrcRow + m_pSrc->m_Height * m_pSrc->m_RowPitch;

    while (pSrcRow < pSrcEnd) {
        DWORD *pDst = (DWORD *) pDstRow;
        const DWORD *pTop = (const DWORD *) pSrcRow;
        const DWORD *pBottom = (const DWORD *) (pSrcRow + m_pSrc->m_RowPitch);
        const DWORD *pEnd = pTop + m_pSrc->m_Width;

        while (pTop < pEnd) {
            DWORD ag = ((pTop[0] >> 2) & 0x3fc03fc0) + ((pTop[1] >> 2) & 0x3fc03fc0) + ((pBottom[0] >> 2) & 0x3fc03fc0) + ((pBottom[1] >> 2) & 0x3fc03fc0) + 0x00800080;
            DWORD rb = (pTop[0] & 0x00ff00ff) + (pTop[1] & 0x00ff00ff) + (pBottom[0] & 0x00ff00ff) + (pBottom[1] & 0x00ff00ff) + 0x00020002;

            *pDst++ = (ag & 0xff00ff00) | ((rb >> 2) & 0x00ff00ff);
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += m_pSrc->m_RowPitch + m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_X8R8G8B8()
{
    BYTE *pDstRow = m_pDst->m_pData;
    BYTE *pSrcRow = m_pSrc->m_pData;
    BYTE *pSrcEnd = pSrcRow + m_pSrc->m_Height * m_pSrc->m_RowPitch;

    while (pSrcRow < pSrcEnd) {
        DWORD *pDst = (DWORD *) pDstRow;
        const DWORD *pTop = (const DWORD *) pSrcRow;
        const DWORD *pBottom = (const DWORD *) (pSrcRow + m_pSrc->m_RowPitch);
        const DWORD *pEnd = pTop + m_pSrc->m_Width;

        while (pTop < pEnd) {
            DWORD g = (pTop[0] & 0x0000ff00) + (pTop[1] & 0x0000ff00) + (pBottom[0] & 0x0000ff00) + (pBottom[1] & 0x0000ff00) + 0x00000200;
            DWORD rb = (pTop[0] & 0x00ff00ff) + (pTop[1] & 0x00ff00ff) + (pBottom[0] & 0x00ff00ff) + (pBottom[1] & 0x00ff00ff) + 0x00020002;

            *pDst++ = ((g >> 2) & 0x0000ff00) | ((rb >> 2) & 0x00ff00ff);
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += m_pSrc->m_RowPitch + m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_R5G6B5()
{
    BYTE *pDstRow = m_pDst->m_pData;
    BYTE *pSrcRow = m_pSrc->m_pData;
    BYTE *pSrcEnd = pSrcRow + m_pSrc->m_Height * m_pSrc->m_RowPitch;

    while (pSrcRow < pSrcEnd) {
        WORD *pDst = (WORD *) pDstRow;
        const WORD *pTop = (const WORD *) pSrcRow;
        const WORD *pBottom = (const WORD *) (pSrcRow + m_pSrc->m_RowPitch);
        const WORD *pEnd = pTop + m_pSrc->m_Width;

        while (pTop < pEnd) {
            DWORD g = (pTop[0] & 0x07e0) + (pTop[1] & 0x07e0) + (pBottom[0] & 0x07e0) + (pBottom[1] & 0x07e0) + 0x0040;
            DWORD rb = (pTop[0] & 0xf81f) + (pTop[1] & 0xf81f) + (pBottom[0] & 0xf81f) + (pBottom[1] & 0xf81f) + 0x1002;

            g = (g >> 2) & 0x07e0;
            rb = (rb >> 2) & 0xf81f;
            *pDst++ = (WORD) (g | rb);
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += m_pSrc->m_RowPitch + m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_X1R5G5B5()
{
    BYTE *pDstRow = m_pDst->m_pData;
    BYTE *pSrcRow = m_pSrc->m_pData;
    BYTE *pSrcEnd = pSrcRow + m_pSrc->m_Height * m_pSrc->m_RowPitch;

    while (pSrcRow < pSrcEnd) {
        WORD *pDst = (WORD *) pDstRow;
        const WORD *pTop = (const WORD *) pSrcRow;
        const WORD *pBottom = (const WORD *) (pSrcRow + m_pSrc->m_RowPitch);
        const WORD *pEnd = pTop + m_pSrc->m_Width;

        while (pTop < pEnd) {
            DWORD g = (pTop[0] & 0x03e0) + (pTop[1] & 0x03e0) + (pBottom[0] & 0x03e0) + (pBottom[1] & 0x03e0) + 0x0040;
            DWORD rb = (pTop[0] & 0x7c1f) + (pTop[1] & 0x7c1f) + (pBottom[0] & 0x7c1f) + (pBottom[1] & 0x7c1f) + 0x0802;

            g = (g >> 2) & 0x03e0;
            rb = (rb >> 2) & 0x7c1f;
            *pDst++ = (WORD) (g | rb);
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += m_pSrc->m_RowPitch + m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_A1R5G5B5()
{
    BYTE *pDstRow = m_pDst->m_pData;
    BYTE *pSrcRow = m_pSrc->m_pData;
    BYTE *pSrcEnd = pSrcRow + m_pSrc->m_Height * m_pSrc->m_RowPitch;

    while (pSrcRow < pSrcEnd) {
        WORD *pDst = (WORD *) pDstRow;
        const WORD *pTop = (const WORD *) pSrcRow;
        const WORD *pBottom = (const WORD *) (pSrcRow + m_pSrc->m_RowPitch);
        const WORD *pEnd = pTop + m_pSrc->m_Width;

        while (pTop < pEnd) {
            DWORD ag = (pTop[0] & 0x83e0) + (pTop[1] & 0x83e0) + (pBottom[0] & 0x83e0) + (pBottom[1] & 0x83e0) + 0x10040;
            DWORD rb = (pTop[0] & 0x7c1f) + (pTop[1] & 0x7c1f) + (pBottom[0] & 0x7c1f) + (pBottom[1] & 0x7c1f) + 0x0802;

            ag = (ag >> 2) & 0x83e0;
            rb = (rb >> 2) & 0x7c1f;
            *pDst++ = (WORD) (ag | rb);
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += m_pSrc->m_RowPitch + m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_A4R4G4B4()
{
    BYTE *pDstRow = m_pDst->m_pData;
    BYTE *pSrcRow = m_pSrc->m_pData;
    BYTE *pSrcEnd = pSrcRow + m_pSrc->m_Height * m_pSrc->m_RowPitch;

    while (pSrcRow < pSrcEnd) {
        WORD *pDst = (WORD *) pDstRow;
        const WORD *pTop = (const WORD *) pSrcRow;
        const WORD *pBottom = (const WORD *) (pSrcRow + m_pSrc->m_RowPitch);
        const WORD *pEnd = pTop + m_pSrc->m_Width;

        while (pTop < pEnd) {
            DWORD ag = (pTop[0] & 0xf0f0) + (pTop[1] & 0xf0f0) + (pBottom[0] & 0xf0f0) + (pBottom[1] & 0xf0f0) + 0x2020;
            DWORD rb = (pTop[0] & 0x0f0f) + (pTop[1] & 0x0f0f) + (pBottom[0] & 0x0f0f) + (pBottom[1] & 0x0f0f) + 0x0202;

            ag = (ag >> 2) & 0xf0f0;
            rb = (rb >> 2) & 0x0f0f;
            *pDst++ = (WORD) (ag | rb);
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += m_pSrc->m_RowPitch + m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_A8()
{
    BYTE *pDstRow = m_pDst->m_pData;
    BYTE *pSrcRow = m_pSrc->m_pData;
    BYTE *pSrcEnd = pSrcRow + m_pSrc->m_Height * m_pSrc->m_RowPitch;

    while (pSrcRow < pSrcEnd) {
        BYTE *pDst = (BYTE *) pDstRow;
        const BYTE *pTop = (const BYTE *) pSrcRow;
        const BYTE *pBottom = (const BYTE *) (pSrcRow + m_pSrc->m_RowPitch);
        const BYTE *pEnd = pTop + m_pSrc->m_Width;

        while (pTop < pEnd) {
            *pDst++ = (BYTE) (((DWORD) pTop[0] + (DWORD) pTop[1] + (DWORD) pBottom[0] + (DWORD) pBottom[1] + 2) >> 2);
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += m_pSrc->m_RowPitch + m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_A8L8()
{
    BYTE *pDstRow = m_pDst->m_pData;
    BYTE *pSrcRow = m_pSrc->m_pData;
    BYTE *pSrcEnd = pSrcRow + m_pSrc->m_Height * m_pSrc->m_RowPitch;

    while (pSrcRow < pSrcEnd) {
        WORD *pDst = (WORD *) pDstRow;
        const WORD *pTop = (const WORD *) pSrcRow;
        const WORD *pBottom = (const WORD *) (pSrcRow + m_pSrc->m_RowPitch);
        const WORD *pEnd = pTop + m_pSrc->m_Width;

        while (pTop < pEnd) {
            DWORD a = (pTop[0] & 0xff00) + (pTop[1] & 0xff00) + (pBottom[0] & 0xff00) + (pBottom[1] & 0xff00) + 0x0200;
            DWORD l = (pTop[0] & 0x00ff) + (pTop[1] & 0x00ff) + (pBottom[0] & 0x00ff) + (pBottom[1] & 0x00ff) + 0x0002;

            a = (a >> 2) & 0xff00;
            l = (l >> 2) & 0x00ff;
            *pDst++ = (WORD) (a | l);
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += m_pSrc->m_RowPitch + m_pSrc->m_RowPitch;
    }
    return S_OK;
}

/* the same format and the same size: bytes only */
HRESULT CD3DXBlt::BltSame()
{
    if (m_pDst->m_Format != m_pSrc->m_Format)
        return E_FAIL;
    if (m_pSrc->m_bColorKey)
        return E_FAIL;
    if (m_pDst->m_Width != m_pSrc->m_Width || m_pDst->m_Height != m_pSrc->m_Height || m_pDst->m_Depth != m_pSrc->m_Depth)
        return E_FAIL;
    if (!m_pDst->m_bLinear)
        return BltSame_DXTn();
    if (m_pDst->m_bPalette && m_pDst->m_Palette != m_pSrc->m_Palette && memcmp(m_pDst->m_Palette, m_pSrc->m_Palette, 256 * sizeof(PALETTEENTRY)))      /* BUG (original): compares only the first quarter of the colours, because they have 16 bytes here and a PALETTEENTRY has 4 */
        return E_FAIL;

    for (UINT z = 0; z < m_pDst->m_Depth; z++) {
        BYTE *pDst = m_pDst->m_pData + z * m_pDst->m_SlicePitch;
        BYTE *pSrc = m_pSrc->m_pData + z * m_pSrc->m_SlicePitch;

        for (UINT y = 0; y < m_pDst->m_Height; y++) {
            memcpy(pDst, pSrc, m_pDst->m_RowBytes);
            pDst += m_pDst->m_RowPitch;
            pSrc += m_pSrc->m_RowPitch;
        }
    }
    return S_OK;
}

/* the same size: only the format changes */
HRESULT CD3DXBlt::BltCopy()
{
    if (m_pDst->m_Width != m_pSrc->m_Width || m_pDst->m_Height != m_pSrc->m_Height || m_pDst->m_Depth != m_pSrc->m_Depth)
        return E_FAIL;

    D3DXCOLOR *pRow = new D3DXCOLOR[m_pDst->m_Width];

    if (!pRow)
        return E_FAIL;

    for (UINT z = 0; z < m_pDst->m_Depth; z++) {
        for (UINT y = 0; y < m_pDst->m_Height; y++) {
            m_pSrc->Decode(y, z, pRow);
            m_pDst->Encode(y, z, pRow);
        }
    }
    delete[] pRow;
    return S_OK;
}

/* No filter: copies the part that both images have; the rest of the new image becomes clear black */
HRESULT CD3DXBlt::BltNone()
{
    if ((m_Filter & D3DX_FILTER_WAY) != D3DX_FILTER_NONE)
        return E_FAIL;

    /* a row must hold both: Decode writes the old width, Encode reads the new one */
    UINT uWidth = m_pDst->m_Width > m_pSrc->m_Width ? m_pDst->m_Width : m_pSrc->m_Width;
    UINT uHeight = m_pDst->m_Height < m_pSrc->m_Height ? m_pDst->m_Height : m_pSrc->m_Height;
    UINT uDepth = m_pDst->m_Depth < m_pSrc->m_Depth ? m_pDst->m_Depth : m_pSrc->m_Depth;
    D3DXCOLOR *pRow = new D3DXCOLOR[uWidth];

    if (!pRow)
        return E_FAIL;

    D3DXCOLOR *pBlack = new D3DXCOLOR[m_pDst->m_Width];

    if (!pBlack) {
        delete[] pRow;
        return E_FAIL;
    }
    memset(pRow, 0, uWidth * sizeof(D3DXCOLOR));
    memset(pBlack, 0, m_pDst->m_Width * sizeof(D3DXCOLOR));

    UINT y, z;

    for (z = 0; z < uDepth; z++) {
        for (y = 0; y < uHeight; y++) {
            m_pSrc->Decode(y, z, pRow);
            m_pDst->Encode(y, z, pRow);
        }
        for (y = uHeight; y < m_pDst->m_Height; y++)
            m_pDst->Encode(y, z, pBlack);
    }
    for (z = uDepth; z < m_pDst->m_Depth; z++) {
        for (y = 0; y < m_pDst->m_Height; y++)
            m_pDst->Encode(y, z, pBlack);
    }
    delete[] pRow;
    delete[] pBlack;
    return S_OK;
}

/* D3DX_FILTER_POINT: each new pixel is one old one: its place times the ratio of the sizes, cut down to a whole number. Places count in 1/65536 */
HRESULT CD3DXBlt::BltPoint()
{
    if ((m_Filter & D3DX_FILTER_WAY) != D3DX_FILTER_POINT)
        return E_FAIL;

    D3DXCOLOR *pSrc = new D3DXCOLOR[m_pSrc->m_Width];

    if (!pSrc)
        return E_OUTOFMEMORY;

    D3DXCOLOR *pDst = new D3DXCOLOR[m_pDst->m_Width];

    if (!pDst) {
        delete[] pSrc;
        return E_OUTOFMEMORY;
    }

    UINT uStepX = (m_pSrc->m_Width << 16) / m_pDst->m_Width;
    UINT uStepY = (m_pSrc->m_Height << 16) / m_pDst->m_Height;
    UINT uStepZ = (m_pSrc->m_Depth << 16) / m_pDst->m_Depth;
    UINT uSrcZ = 0;

    for (UINT z = 0; z < m_pDst->m_Depth; z++) {
        UINT uSrcY = 0;
        UINT uLast = (UINT) -1;

        for (UINT y = 0; y < m_pDst->m_Height; y++) {
            UINT uSrcX = 0, x = 0;

            if ((uLast ^ uSrcY) & 0xffff0000) {
                m_pSrc->Decode(uSrcY >> 16, uSrcZ >> 16, pSrc);
                uLast = uSrcY;
            }
            for (; x < m_pDst->m_Width; x++) {
                pDst[x] = pSrc[uSrcX >> 16];
                uSrcX += uStepX;
            }
            m_pDst->Encode(y, z, pDst);
            uSrcY += uStepY;
        }
        uSrcZ += uStepZ;
    }
    delete[] pSrc;
    delete[] pDst;
    return S_OK;
}

/* D3DX_FILTER_BOX: the mean of 2 x 2 old pixels. Only if the new image has exactly half the size (or a side of 1 stays 1). Two images of the same
 * format go through a fast function above if there is one for it, unless they are to be dithered or a side is 1 */
HRESULT CD3DXBlt::BltBox2D()
{
    HRESULT hr;

    if ((m_Filter & D3DX_FILTER_WAY) != D3DX_FILTER_BOX)
        return E_FAIL;
    if (m_pDst->m_Type != CODEC_RGB || m_pSrc->m_Type != CODEC_RGB)
        return E_FAIL;
    if (m_pDst->m_Width != m_pSrc->m_Width >> 1 && (m_pDst->m_Width != 1 || m_pSrc->m_Width != 1))
        return E_FAIL;
    if (m_pDst->m_Height != m_pSrc->m_Height >> 1 && (m_pDst->m_Height != 1 || m_pSrc->m_Height != 1))
        return E_FAIL;
    if (m_pDst->m_Depth != 1 || m_pSrc->m_Depth != 1)
        return E_FAIL;

    if (!(m_Filter & D3DX_FILTER_DITHER) && m_pSrc->m_Format == m_pDst->m_Format && m_pSrc->m_Width >= 2 && m_pSrc->m_Height >= 2) {
        switch (m_pSrc->m_Format) {
        case D3DFMT_A8R8G8B8: hr = BltBox2D_A8R8G8B8(); break;
        case D3DFMT_X8R8G8B8: hr = BltBox2D_X8R8G8B8(); break;
        case D3DFMT_R5G6B5:   hr = BltBox2D_R5G6B5(); break;
        case D3DFMT_X1R5G5B5: hr = BltBox2D_X1R5G5B5(); break;
        case D3DFMT_A1R5G5B5: hr = BltBox2D_A1R5G5B5(); break;
        case D3DFMT_A4R4G4B4: hr = BltBox2D_A4R4G4B4(); break;
        case D3DFMT_A8:       hr = BltBox2D_A8(); break;
        case D3DFMT_L8:       hr = BltBox2D_A8(); break;
        case D3DFMT_P8:       hr = E_FAIL; break;           /* the numbers of a palette have no mean */
        case D3DFMT_A8L8:     hr = BltBox2D_A8L8(); break;
        default:              hr = E_FAIL; break;
        }
        if (SUCCEEDED(hr))
            return S_OK;
    }

    D3DXCOLOR *pDst = new D3DXCOLOR[m_pDst->m_Width];

    if (!pDst)
        return E_OUTOFMEMORY;

    D3DXCOLOR *pSrc00, *pSrc01, *pSrc10, *pSrc11;       /* the four pixels: row, column */

    if (m_pSrc->m_Height == 1) {
        pSrc00 = new D3DXCOLOR[m_pSrc->m_Width];
        pSrc10 = pSrc00;
    } else {
        pSrc00 = new D3DXCOLOR[m_pSrc->m_Width * 2];
        pSrc10 = pSrc00 + m_pSrc->m_Width;
    }
    if (!pSrc00) {
        hr = E_OUTOFMEMORY;
        goto LDone;
    }
    if (m_pSrc->m_Width == 1) {
        pSrc01 = pSrc00;
        pSrc11 = pSrc10;
    } else {
        pSrc01 = pSrc00 + 1;
        pSrc11 = pSrc10 + 1;
    }

    for (UINT y = 0; y < m_pDst->m_Height; y++) {
        m_pSrc->Decode(y * 2, 0, pSrc00);
        if (pSrc10 != pSrc00)
            m_pSrc->Decode(y * 2 + 1, 0, pSrc10);
        for (UINT x = 0; x < m_pDst->m_Width; x++) {
            UINT x2 = x << 1;

            pDst[x] = (pSrc00[x2] + pSrc01[x2] + pSrc10[x2] + pSrc11[x2]) * 0.25f;
        }
        m_pDst->Encode(y, 0, pDst);
    }
    delete[] pSrc00;
    hr = S_OK;

LDone:
    delete[] pDst;
    return hr;
}

/* The same for several slices: the mean of 2 x 2 x 2 */
HRESULT CD3DXBlt::BltBox3D()
{
    HRESULT hr;

    if ((m_Filter & D3DX_FILTER_WAY) != D3DX_FILTER_BOX)
        return E_FAIL;
    if (m_pDst->m_Type != CODEC_RGB || m_pSrc->m_Type != CODEC_RGB)
        return E_FAIL;
    if (m_pDst->m_Width != m_pSrc->m_Width >> 1 && (m_pDst->m_Width != 1 || m_pSrc->m_Width != 1))
        return E_FAIL;
    if (m_pDst->m_Height != m_pSrc->m_Height >> 1 && (m_pDst->m_Height != 1 || m_pSrc->m_Height != 1))
        return E_FAIL;
    if (m_pDst->m_Depth != m_pSrc->m_Depth >> 1)
        return E_FAIL;

    D3DXCOLOR *pDst = new D3DXCOLOR[m_pDst->m_Width];

    if (!pDst)
        return E_OUTOFMEMORY;

    D3DXCOLOR *pSrc000, *pSrc001, *pSrc010, *pSrc011, *pSrc100, *pSrc101, *pSrc110, *pSrc111;       /* the eight pixels: slice, row, column */

    if (m_pSrc->m_Height == 1) {
        pSrc000 = new D3DXCOLOR[m_pSrc->m_Width * 2];
        pSrc100 = pSrc000 + m_pSrc->m_Width;
        pSrc010 = pSrc000;
        pSrc110 = pSrc100;
    } else {
        pSrc000 = new D3DXCOLOR[m_pSrc->m_Width * 4];
        pSrc100 = pSrc000 + m_pSrc->m_Width;
        pSrc010 = pSrc000 + m_pSrc->m_Width * 2;
        pSrc110 = pSrc000 + m_pSrc->m_Width * 3;
    }
    if (!pSrc000) {
        hr = E_OUTOFMEMORY;
        goto LDone;
    }
    if (m_pSrc->m_Width == 1) {
        pSrc001 = pSrc000;
        pSrc101 = pSrc100;
        pSrc011 = pSrc010;
        pSrc111 = pSrc110;
    } else {
        pSrc001 = pSrc000 + 1;
        pSrc101 = pSrc100 + 1;
        pSrc011 = pSrc010 + 1;
        pSrc111 = pSrc110 + 1;
    }

    for (UINT z = 0; z < m_pDst->m_Depth; z++) {
        for (UINT y = 0; y < m_pDst->m_Height; y++) {
            UINT y2 = y << 1, z2 = z << 1;

            m_pSrc->Decode(y2, z2, pSrc000);
            if (pSrc100 != pSrc000)
                m_pSrc->Decode(y2, z2 + 1, pSrc100);
            if (pSrc010 != pSrc000)
                m_pSrc->Decode(y2 + 1, z2, pSrc010);
            if (pSrc110 != pSrc100 && pSrc110 != pSrc010)
                m_pSrc->Decode(y2 + 1, z2 + 1, pSrc110);
            for (UINT x = 0; x < m_pDst->m_Width; x++) {
                UINT x2 = x << 1;

                pDst[x] = (pSrc000[x2] + pSrc001[x2] + pSrc100[x2] + pSrc101[x2] + pSrc010[x2] + pSrc011[x2] + pSrc110[x2] + pSrc111[x2]) * 0.125f;
            }
            m_pDst->Encode(y, z, pDst);
        }
    }
    delete[] pSrc000;
    hr = S_OK;

LDone:
    delete[] pDst;
    return hr;
}

/* Float to whole number, cutting off. Between F2IBegin and F2IEnd the processor is set to do so by itself (as in cd3dxcodec.cpp).
 * Most likely written by hand in the original as well: the compiler never writes fldcw and fistp in this way. */
static DWORD g_ulFPU;

static __forceinline void F2IBegin()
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

/* ---- The linear filter. For one new column (row, slice): the two old ones between which it lies, and how much of each it takes */

struct LF_ENTRY {
    UINT  uIndex0;
    float fWeight0;
    UINT  uIndex1;
    float fWeight1;
};

/* bWrap: over the edge the image begins again at the other side; otherwise the pixel at the edge is repeated. Returns uDst entries, which the caller
   frees, or NULL without memory */
static LF_ENTRY *LF_SetupLinear(UINT uSrc, UINT uDst, BOOL bWrap)
{
    LF_ENTRY *pEntry = new LF_ENTRY[uDst];

    if (!pEntry)
        return NULL;

    LF_ENTRY *pFilter = pEntry;
    float fScale = (float) uSrc / (float) uDst;

    F2IBegin();
    for (UINT u = 0; u < uDst; u++) {
        float fSrc = (float) u * fScale - 0.5f;         /* the place in the old image; 0 is the middle of its first pixel */
        float fFloor = floorf(fSrc);
        int i0 = F2I(fFloor);
        int i1 = i0 + 1;

        if (i0 < 0)
            i0 = bWrap ? uSrc - 1 : 0;
        if ((UINT) i1 >= uSrc)
            i1 = bWrap ? 0 : uSrc - 1;

        pEntry->uIndex0 = i0;
        pEntry->fWeight0 = 1.0f - (fSrc - fFloor);
        pEntry->uIndex1 = i1;
        pEntry->fWeight1 = 1.0f - pEntry->fWeight0;
        pEntry++;
    }
    F2IEnd();
    return pFilter;
}

/* D3DX_FILTER_LINEAR: each new pixel is a mixture of the 2 x 2 old ones around its place. Looks only at the first slice */
HRESULT CD3DXBlt::BltLinear2D()
{
    HRESULT hr;
    LF_ENTRY *pFilterX, *pFilterY, *pX, *pY;
    D3DXCOLOR *pDst = NULL;
    D3DXCOLOR *pSrc = NULL;
    D3DXCOLOR *pRow0, *pRow1;           /* the two old rows that are decoded now */
    UINT uRow0, uRow1;                  /* and which they are */

    if (m_pDst->m_Type != CODEC_RGB || m_pSrc->m_Type != CODEC_RGB)
        return E_FAIL;
    if ((m_Filter & D3DX_FILTER_WAY) != D3DX_FILTER_LINEAR)
        return E_FAIL;

    BOOL bWrapU = !(m_Filter & D3DX_FILTER_MIRROR_U);
    BOOL bWrapV = !(m_Filter & D3DX_FILTER_MIRROR_V);

    pFilterX = LF_SetupLinear(m_pSrc->m_Width, m_pDst->m_Width, bWrapU);
    pFilterY = LF_SetupLinear(m_pSrc->m_Height, m_pDst->m_Height, bWrapV);
    if (!pFilterX || !pFilterY)
        goto LMemory;

    pDst = new D3DXCOLOR[m_pDst->m_Width];
    if (!pDst)
        goto LMemory;
    pSrc = new D3DXCOLOR[m_pSrc->m_Width * 2];
    if (!pSrc)
        goto LMemory;

    pRow0 = pSrc;
    pRow1 = pSrc + m_pSrc->m_Width;
    uRow0 = (UINT) -1;
    uRow1 = (UINT) -1;
    pY = pFilterY;

    for (UINT y = 0; y < m_pDst->m_Height; y++) {
        UINT x = 0;

        pX = pFilterX;
        if (pY->uIndex0 != uRow0) {
            if (pY->uIndex0 != uRow1) {
                uRow0 = pY->uIndex0;
                m_pSrc->Decode(uRow0, 0, pRow0);
            } else {                    /* the second row of the last time is the first now */
                D3DXCOLOR *pSwap = pRow0;

                uRow0 = uRow1;
                pRow0 = pRow1;
                pRow1 = pSwap;
                uRow1 = (UINT) -1;
            }
        }
        if (pY->uIndex1 != uRow1) {
            uRow1 = pY->uIndex1;
            m_pSrc->Decode(uRow1, 0, pRow1);
        }

        for (; x < m_pDst->m_Width; x++) {
            pDst[x] = (pRow0[pX->uIndex0] * pX->fWeight0 + pRow0[pX->uIndex1] * pX->fWeight1) * pY->fWeight0 +
                      (pRow1[pX->uIndex0] * pX->fWeight0 + pRow1[pX->uIndex1] * pX->fWeight1) * pY->fWeight1;
            pX++;
        }
        m_pDst->Encode(y, 0, pDst);
        pY++;
    }
    hr = S_OK;
    goto LDone;

LMemory:
    hr = E_OUTOFMEMORY;

LDone:
    delete[] pFilterX;
    delete[] pFilterY;
    delete[] pDst;
    delete[] pSrc;
    return hr;
}

/* The same with 2 x 2 x 2. Images with several slices do not get here as they should: BltLinear2D asks the same questions before it and does not look
 * at the number of slices. Reached only if that one had no memory */
HRESULT CD3DXBlt::BltLinear3D()
{
    HRESULT hr;
    LF_ENTRY *pFilterX, *pFilterY, *pFilterZ, *pX, *pY, *pZ;
    D3DXCOLOR *pDst = NULL;
    D3DXCOLOR *pSrc = NULL;
    D3DXCOLOR *pRow00, *pRow01, *pRow10, *pRow11;       /* the four old rows that are decoded now: slice, row */

    if (m_pDst->m_Type != CODEC_RGB || m_pSrc->m_Type != CODEC_RGB)
        return E_FAIL;
    if ((m_Filter & D3DX_FILTER_WAY) != D3DX_FILTER_LINEAR)
        return E_FAIL;

    BOOL bWrapU = !(m_Filter & D3DX_FILTER_MIRROR_U);
    BOOL bWrapV = !(m_Filter & D3DX_FILTER_MIRROR_V);
    BOOL bWrapW = !(m_Filter & D3DX_FILTER_MIRROR_W);

    pFilterX = LF_SetupLinear(m_pSrc->m_Width, m_pDst->m_Width, bWrapU);
    pFilterY = LF_SetupLinear(m_pSrc->m_Height, m_pDst->m_Height, bWrapV);
    pFilterZ = LF_SetupLinear(m_pSrc->m_Depth, m_pDst->m_Depth, bWrapW);
    if (!pFilterX || !pFilterY || !pFilterZ)
        goto LMemory;

    pDst = new D3DXCOLOR[m_pDst->m_Width];
    if (!pDst)
        goto LMemory;
    pSrc = new D3DXCOLOR[m_pSrc->m_Width * 4];
    if (!pSrc)
        goto LMemory;

    pRow00 = pSrc;
    pRow01 = pSrc + m_pSrc->m_Width;
    pRow10 = pSrc + m_pSrc->m_Width * 2;
    pRow11 = pSrc + m_pSrc->m_Width * 3;
    pZ = pFilterZ;

    for (UINT z = 0; z < m_pDst->m_Depth; z++) {
        UINT y = 0;
        UINT uRow0 = (UINT) -1;
        UINT uRow1 = (UINT) -1;

        pY = pFilterY;
        for (; y < m_pDst->m_Height; y++) {
            UINT x = 0;

            pX = pFilterX;
            if (pY->uIndex0 != uRow0) {
                if (pY->uIndex0 != uRow1) {
                    uRow0 = pY->uIndex0;
                    m_pSrc->Decode(uRow0, pZ->uIndex0, pRow00);
                    m_pSrc->Decode(uRow0, pZ->uIndex1, pRow10);
                } else {
                    D3DXCOLOR *pSwap;

                    uRow0 = uRow1;
                    pSwap = pRow00;
                    pRow00 = pRow01;
                    pRow01 = pSwap;
                    pSwap = pRow10;
                    pRow10 = pRow11;
                    pRow11 = pSwap;
                    uRow1 = (UINT) -1;
                }
            }
            if (pY->uIndex1 != uRow1) {
                uRow1 = pY->uIndex1;
                m_pSrc->Decode(uRow1, pZ->uIndex0, pRow01);
                m_pSrc->Decode(uRow1, pZ->uIndex1, pRow11);
            }

            for (; x < m_pDst->m_Width; x++) {
                pDst[x] = ((pRow00[pX->uIndex0] * pX->fWeight0 + pRow00[pX->uIndex1] * pX->fWeight1) * pY->fWeight0 +
                           (pRow01[pX->uIndex0] * pX->fWeight0 + pRow01[pX->uIndex1] * pX->fWeight1) * pY->fWeight1) * pZ->fWeight0 +
                          ((pRow10[pX->uIndex0] * pX->fWeight0 + pRow10[pX->uIndex1] * pX->fWeight1) * pY->fWeight0 +
                           (pRow11[pX->uIndex0] * pX->fWeight0 + pRow11[pX->uIndex1] * pX->fWeight1) * pY->fWeight1) * pZ->fWeight1;
                pX++;
            }
            m_pDst->Encode(y, z, pDst);
            pY++;
        }
        pZ++;
    }
    hr = S_OK;
    goto LDone;

LMemory:
    hr = E_OUTOFMEMORY;

LDone:
    delete[] pFilterX;
    delete[] pFilterY;
    delete[] pFilterZ;
    delete[] pDst;
    delete[] pSrc;
    return hr;
}

/* ---- The triangle filter. A filter says for each old column (row, slice) into which new ones it goes, and how much of it:
 *   DWORD   bytes of the whole filter
 *   then a part for each old one:   DWORD      bytes of this part, these 4 among them
 *                                   TF_ENTRY   one for each new one */

struct TF_ENTRY {
    UINT  uIndex;
    float fWeight;
};

#define TF_FIRST(pPart) ((TF_ENTRY *) ((pPart) + sizeof(DWORD)))
#define TF_END(pPart)   ((TF_ENTRY *) ((pPart) + *(DWORD *) (pPart)))

#define TF_EPSILON 0.00001f             /* less than this is nothing */

/* A new row (in three dimensions: a new slice) that is being added up */
struct TF_Row {
    D3DXCOLOR *pData;
    float      fWeight;                 /* how much has come in; at 1 it is finished */
    TF_Row    *pNext;

    TF_Row() { pData = NULL; pNext = NULL; }
    ~TF_Row() { delete[] pData; delete pNext; }
};

/* The weight of an old pixel falls evenly from its middle to the middles of its neighbours. So each has two halves, from the one before to itself,
 * and on to the next. Returns the filter in the form above, which the caller frees; NULL without memory or for a size of 0 */
static BYTE *TF_SetupTriangle(UINT uSrc, UINT uDst, BOOL bWrap)
{
    if (!uSrc || !uDst)
        return NULL;

    float fDst = (float) uDst;
    float fSrc = (float) uSrc;
    UINT uWrap = bWrap ? 1 : 0;
    float fScale = fDst / fSrc;
    float fHalf = 0.5f / fScale;
    UINT u;
    UINT uSize = 16;

    for (u = 0; u < uSrc; u++) {
        float f0 = ((float) u - 0.5f) * fScale;
        float f1 = f0 + fScale;

        uSize += 12 + (UINT) (f1 - f0 + (float) uWrap + 1.0f) * 2 * sizeof(TF_ENTRY);
    }

    BYTE *pFilter = new BYTE[uSize];

    if (!pFilter)
        return NULL;

    UINT uAt = sizeof(DWORD);
    UINT uLast = 0;                     /* the new one that fSum belongs to */
    float fSum = 0.0f;

    for (u = 0; u < uSrc; u++) {
        DWORD *pcbPart = (DWORD *) (pFilter + uAt);
        UINT uPart = uAt;

        uAt += sizeof(DWORD);
        for (UINT uHalf = 0; uHalf < 2; uHalf++) {
            float fMiddle = (float) u + (float) uHalf - 0.5f;
            float f0 = fMiddle * fScale;                        /* this half in the new image, from and to */
            float f1 = f0 + fScale;

            if (!bWrap) {
                if (f0 < 0.0f)
                    f0 = 0.0f;
                if (f1 > fDst)
                    f1 = fDst;
            }

            for (int i = (int) floorf(f0); (float) i < f1; i++) {
                float g0 = (float) i;                           /* the part of it that lies in one new pixel */
                float g1 = g0 + 1.0f;
                float fWeight;
                UINT uTo = i < 0 ? i + uDst : i >= (int) uDst ? i - uDst : i;

                if (uTo != uLast) {
                    if (fSum > TF_EPSILON) {
                        TF_ENTRY *pEntry = (TF_ENTRY *) (pFilter + uAt);

                        uAt += sizeof(TF_ENTRY);
                        pEntry->uIndex = uLast;
                        pEntry->fWeight = fSum;
                    }
                    fSum = 0.0f;
                    uLast = uTo;
                }
                if (g0 < f0)
                    g0 = f0;
                if (g1 > f1)
                    g1 = f1;

                if (!bWrap && fMiddle < 0.0f)
                    fWeight = 1.0f;
                else if (!bWrap && fMiddle + 1.0f >= fSrc)
                    fWeight = 0.0f;
                else
                    fWeight = (g0 + g1) * fHalf - fMiddle;
                if (uHalf)
                    fWeight = 1.0f - fWeight;
                fSum += (g1 - g0) * fWeight;
            }
        }
        if (fSum > TF_EPSILON) {
            TF_ENTRY *pEntry = (TF_ENTRY *) (pFilter + uAt);

            uAt += sizeof(TF_ENTRY);
            pEntry->uIndex = uLast;
            pEntry->fWeight = fSum;
        }
        fSum = 0.0f;
        *pcbPart = uAt - uPart;
    }
    *(DWORD *) pFilter = uAt;
    return pFilter;
}

/* D3DX_FILTER_TRIANGLE, and whatever is left over, as a box filter where the size is not half (it does not look at the filter): every old pixel goes
 * into every new one that it touches. Goes over the old rows once and adds each to the new rows that it belongs to; a new row is written as soon as
 * all of its parts are in */
HRESULT CD3DXBlt::BltTriangle2D()
{
    HRESULT hr;
    BYTE *pFilterX = NULL;
    BYTE *pFilterY = NULL;
    BYTE *pPartX, *pPartY, *pEndX, *pEndY;
    TF_ENTRY *pX, *pY, *pLastX, *pLastY;
    TF_Row **ppRow = NULL;              /* the new rows that are begun and not finished */
    TF_Row *pFree = NULL;               /* finished ones, to be used again */
    D3DXCOLOR *pSrc = NULL;
    UINT uRows, y;

    if (m_pDst->m_Type != CODEC_RGB || m_pSrc->m_Type != CODEC_RGB)
        return E_FAIL;
    if (m_pDst->m_Depth != 1 || m_pSrc->m_Depth != 1)
        return E_FAIL;

    BOOL bWrapU = !(m_Filter & D3DX_FILTER_MIRROR_U);
    BOOL bWrapV = !(m_Filter & D3DX_FILTER_MIRROR_V);

    if (!(pFilterX = TF_SetupTriangle(m_pSrc->m_Width, m_pDst->m_Width, bWrapU)) ||
        !(pFilterY = TF_SetupTriangle(m_pSrc->m_Height, m_pDst->m_Height, bWrapV)))
        goto LFail;
    pEndX = pFilterX + *(DWORD *) pFilterX;
    pEndY = pFilterY + *(DWORD *) pFilterY;

    ppRow = new TF_Row *[m_pDst->m_Height];
    if (!ppRow)
        goto LMemory;
    uRows = 0;
    memset(ppRow, 0, m_pDst->m_Height * sizeof(TF_Row *));

    pSrc = new D3DXCOLOR[m_pSrc->m_Width];
    if (!pSrc)
        goto LMemory;

    y = 0;
    for (pPartY = pFilterY + sizeof(DWORD); pPartY < pEndY; pPartY = (BYTE *) pLastY) {
        pLastY = TF_END(pPartY);
        if (TF_FIRST(pPartY) < pLastY) {
            /* begin the new rows that this old one goes into */
            for (pY = TF_FIRST(pPartY); pY < pLastY; pY++) {
                if (!ppRow[pY->uIndex]) {
                    TF_Row *pRow;

                    if (pFree) {
                        pRow = pFree;
                        pFree = pRow->pNext;
                    } else {
                        pRow = new TF_Row;
                        if (!pRow)
                            goto LMemory;
                        if (!(pRow->pData = new D3DXCOLOR[m_pDst->m_Width])) {
                            delete pRow;
                            goto LMemory;
                        }
                    }
                    memset(pRow->pData, 0, m_pDst->m_Width * sizeof(D3DXCOLOR));
                    pRow->fWeight = 0.0f;
                    pRow->pNext = NULL;
                    ppRow[pY->uIndex] = pRow;
                    uRows++;
                }
            }

            /* add each of its pixels to them */
            m_pSrc->Decode(y, 0, pSrc);

            D3DXCOLOR *pColor = pSrc;

            for (pPartX = pFilterX + sizeof(DWORD); pPartX < pEndX; pPartX = (BYTE *) pLastX) {
                pLastX = TF_END(pPartX);
                for (pY = TF_FIRST(pPartY); pY < pLastY; pY++) {
                    TF_Row *pRow = ppRow[pY->uIndex];

                    for (pX = TF_FIRST(pPartX); pX < pLastX; pX++) {
                        float f = pX->fWeight * pY->fWeight;

                        pRow->pData[pX->uIndex].r += pColor->r * f;
                        pRow->pData[pX->uIndex].g += pColor->g * f;
                        pRow->pData[pX->uIndex].b += pColor->b * f;
                        pRow->pData[pX->uIndex].a += pColor->a * f;
                    }
                }
                pColor++;
            }

            /* write those that are finished */
            for (pY = TF_FIRST(pPartY); pY < pLastY; pY++) {
                TF_Row *pRow = ppRow[pY->uIndex];

                pRow->fWeight += pY->fWeight;
                if (pRow->fWeight + TF_EPSILON >= 1.0f) {
                    m_pDst->Encode(pY->uIndex, 0, pRow->pData);
                    ppRow[pY->uIndex] = NULL;
                    uRows--;
                    pRow->pNext = pFree;
                    pFree = pRow;
                }
            }
        }
        y++;
    }

    /* and what is left */
    if (uRows) {
        for (y = 0; y < m_pDst->m_Height; y++) {
            if (ppRow[y]) {
                m_pDst->Encode(y, 0, ppRow[y]->pData);
                delete ppRow[y];
                if (--uRows == 0)
                    break;
            }
        }
    }
    hr = S_OK;
    goto LDone;

LMemory:
    hr = E_OUTOFMEMORY;
    goto LDone;

LFail:
    hr = E_FAIL;

LDone:
    delete[] ppRow;
    delete pFree;
    delete[] pFilterY;
    delete[] pFilterX;
    delete[] pSrc;
    return hr;
}

/* The same for several slices: here a whole new slice is added up before it is written */
HRESULT CD3DXBlt::BltTriangle3D()
{
    HRESULT hr;
    BYTE *pFilterX = NULL;
    BYTE *pFilterY = NULL;
    BYTE *pFilterZ = NULL;
    BYTE *pPartX, *pPartY, *pPartZ, *pEndX, *pEndY, *pEndZ;
    TF_ENTRY *pLastX, *pLastY, *pLastZ;
    TF_Row **ppSlice = NULL;            /* the new slices that are begun and not finished */
    TF_Row *pFree = NULL;               /* finished ones, to be used again */
    TF_Row *pSlice;
    D3DXCOLOR *pSrc = NULL;
    UINT uSlices, z;

    if (m_pDst->m_Type != CODEC_RGB || m_pSrc->m_Type != CODEC_RGB)
        return E_FAIL;

    BOOL bWrapU = !(m_Filter & D3DX_FILTER_MIRROR_U);
    BOOL bWrapV = !(m_Filter & D3DX_FILTER_MIRROR_V);
    BOOL bWrapW = !(m_Filter & D3DX_FILTER_MIRROR_W);

    if (!(pFilterX = TF_SetupTriangle(m_pSrc->m_Width, m_pDst->m_Width, bWrapU)) ||
        !(pFilterY = TF_SetupTriangle(m_pSrc->m_Height, m_pDst->m_Height, bWrapV)) ||
        !(pFilterZ = TF_SetupTriangle(m_pSrc->m_Depth, m_pDst->m_Depth, bWrapW)))
        goto LFail;
    pEndX = pFilterX + *(DWORD *) pFilterX;
    pEndY = pFilterY + *(DWORD *) pFilterY;
    pEndZ = pFilterZ + *(DWORD *) pFilterZ;

    ppSlice = new TF_Row *[m_pDst->m_Depth];
    if (!ppSlice)
        goto LMemory;
    uSlices = 0;
    memset(ppSlice, 0, m_pDst->m_Depth * sizeof(TF_Row *));

    pSrc = new D3DXCOLOR[m_pSrc->m_Width];
    if (!pSrc)
        goto LMemory;

    z = 0;
    for (pPartZ = pFilterZ + sizeof(DWORD); pPartZ < pEndZ; pPartZ = (BYTE *) pLastZ) {
        TF_ENTRY *pZ;

        pLastZ = TF_END(pPartZ);

        /* begin the new slices that this old one goes into */
        for (pZ = TF_FIRST(pPartZ); pZ < pLastZ; pZ++) {
            pSlice = ppSlice[pZ->uIndex];
            if (!pSlice) {
                if (pFree) {
                    pSlice = pFree;
                    pFree = pSlice->pNext;
                } else {
                    pSlice = new TF_Row;
                    if (!pSlice)
                        goto LMemory;
                    if (!(pSlice->pData = new D3DXCOLOR[m_pDst->m_Width * m_pDst->m_Height])) {
                        delete pSlice;
                        goto LMemory;
                    }
                }
                memset(pSlice->pData, 0, m_pDst->m_Width * m_pDst->m_Height * sizeof(D3DXCOLOR));
                pSlice->fWeight = 0.0f;
                pSlice->pNext = NULL;
                ppSlice[pZ->uIndex] = pSlice;
                uSlices++;
            }
        }

        /* add each of its pixels to them */
        UINT y = 0;

        for (pPartY = pFilterY + sizeof(DWORD); pPartY < pEndY; pPartY = (BYTE *) pLastY) {
            pLastY = TF_END(pPartY);
            m_pSrc->Decode(y, z, pSrc);

            D3DXCOLOR *pColor = pSrc;

            for (pPartX = pFilterX + sizeof(DWORD); pPartX < pEndX; pPartX = (BYTE *) pLastX) {
                pLastX = TF_END(pPartX);
                for (pZ = TF_FIRST(pPartZ); pZ < pLastZ; pZ++) {
                    for (TF_ENTRY *pY = TF_FIRST(pPartY); pY < pLastY; pY++) {
                        D3DXCOLOR *pTo = ppSlice[pZ->uIndex]->pData + m_pDst->m_Width * pY->uIndex;

                        for (TF_ENTRY *pX = TF_FIRST(pPartX); pX < pLastX; pX++) {
                            float f = pX->fWeight * pY->fWeight * pZ->fWeight;

                            pTo[pX->uIndex].r += pColor->r * f;
                            pTo[pX->uIndex].g += pColor->g * f;
                            pTo[pX->uIndex].b += pColor->b * f;
                            pTo[pX->uIndex].a += pColor->a * f;
                        }
                    }
                }
                pColor++;
            }
            y++;
        }

        /* write those that are finished */
        for (pZ = TF_FIRST(pPartZ); pZ < pLastZ; pZ++) {
            pSlice = ppSlice[pZ->uIndex];
            pSlice->fWeight += pZ->fWeight;
            if (pSlice->fWeight + TF_EPSILON >= 1.0f) {
                for (UINT y = 0; y < m_pDst->m_Height; y++)
                    m_pDst->Encode(y, pZ->uIndex, pSlice->pData + m_pDst->m_Width * y);
                ppSlice[pZ->uIndex] = NULL;
                uSlices--;
                pSlice->pNext = pFree;
                pFree = pSlice;
            }
        }
        z++;
    }

    /* and what is left */
    if (uSlices) {
        for (UINT z = 0; z < m_pDst->m_Depth; z++) {
            if (ppSlice[z]) {
                for (UINT y = 0; y < m_pDst->m_Height; y++)
                    m_pDst->Encode(y, z, pSlice->pData + m_pDst->m_Width * y);         /* BUG (original): ppSlice[z] must be meant; pSlice is the one
                                                                                          that the loop above looked at last */
                delete ppSlice[z];
                if (--uSlices == 0)
                    break;
            }
        }
    }
    hr = S_OK;
    goto LDone;

LMemory:
    hr = E_OUTOFMEMORY;
    goto LDone;

LFail:
    hr = E_FAIL;

LDone:
    delete[] ppSlice;
    delete pFree;
    delete[] pFilterZ;
    delete[] pFilterY;
    delete[] pFilterX;
    delete[] pSrc;
    return hr;
}

/* Copies pSrc into pDst with one of the filters. Colours and directions (CODEC_BUMP) cannot be turned into each other. Returns S_OK,
 * D3DERR_INVALIDCALL for a wrong filter, or E_FAIL for whatever else went wrong, also too little memory */
HRESULT CD3DXBlt::Blt(D3DX_BLT *pDst, D3DX_BLT *pSrc, DWORD dwFilter)
{
    HRESULT hr;

    m_pDst = NULL;
    m_pSrc = NULL;
    m_Filter = dwFilter;

    if ((dwFilter & 0xffff) <= 0 || (dwFilter & 0xffff) > D3DX_FILTER_BOX || (dwFilter & ~D3DX_FILTER_ALL))
        return D3DERR_INVALIDCALL;

    pDst->bDither = dwFilter & D3DX_FILTER_DITHER;

    if ((m_pDst = CD3DXCodec::Create(pDst)) && (m_pSrc = CD3DXCodec::Create(pSrc)) && m_pDst->m_Type == m_pSrc->m_Type &&
        (SUCCEEDED(BltSame()) || SUCCEEDED(BltCopy()) || SUCCEEDED(BltNone()) || SUCCEEDED(BltPoint()) || SUCCEEDED(BltBox2D()) || SUCCEEDED(BltBox3D()) || SUCCEEDED(BltLinear2D()) || SUCCEEDED(BltLinear3D()) || SUCCEEDED(BltTriangle2D()) || SUCCEEDED(BltTriangle3D())))
        hr = S_OK;
    else
        hr = E_FAIL;

    if (m_pDst) {
        delete m_pDst;
        m_pDst = NULL;
    }
    if (m_pSrc) {
        delete m_pSrc;
        m_pSrc = NULL;
    }
    return hr;
}
