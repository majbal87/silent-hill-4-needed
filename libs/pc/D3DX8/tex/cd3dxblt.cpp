/* cd3dxblt.cpp: copies an image into another one, with another format or size. Microsoft's own part of D3DX; after libs/xbox/D3DX8/tex/cd3dxblt.cpp, which this project wrote from the Xbox program,
 * changed to what the PC's d3dx8.lib has. The PC's own are the triangle filter (the Xbox adds up weights to know when a new row is finished, the PC counts beforehand how many old rows go into it) and the box
 * filters for more formats.
 * Blt is the only way in: it asks the functions below it one after the other, and the first that fits does the work.
 * The functions stand in the order that the library's source had, read off its object: the compiler lets a function wait that calls one which it has not written yet, so what stands at the end of the object (BltBox2D,
 * BltBox3D, the linear filter, BltTriangle2D, Blt) stood early in the source. */
#include <windows.h>
#include <math.h>
#include "cd3dxblt.h"
#include "f2i.h"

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

/* Copies the part pSrc->Box of one image into the part pDst->Box of the other. If the two have different sizes, dwFilter says how the image is made larger or smaller; if they have the same size, only its
 * flag for dithering counts. Writes pDst->bDither. Returns D3DERR_INVALIDCALL for a filter that does not exist, E_FAIL if a format has no codec or if none of the ways below worked */
HRESULT CD3DXBlt::Blt(D3DX_BLT *pDst, D3DX_BLT *pSrc, DWORD dwFilter)
{
    HRESULT hr;

    m_pDst = NULL;
    m_pSrc = NULL;
    m_Filter = dwFilter;

    if ((dwFilter & 0xffff) <= 0 || (dwFilter & 0xffff) > D3DX_FILTER_BOX || (dwFilter & ~D3DX_FILTER_ALL))
        return D3DERR_INVALIDCALL;

    pDst->bDither = dwFilter & D3DX_FILTER_DITHER;

    if (!(m_pDst = CD3DXCodec::Create(pDst)) || !(m_pSrc = CD3DXCodec::Create(pSrc))) {
        hr = E_FAIL;
        goto LDone;
    }
    if (FAILED(hr = m_pDst->ConvertFrom(m_pSrc)))
        goto LDone;

    /* the first that fits does the work */
    if (SUCCEEDED(BltSame()) || SUCCEEDED(BltCopy()) || SUCCEEDED(BltNone()) || SUCCEEDED(BltPoint()) || SUCCEEDED(BltBox2D()) || SUCCEEDED(BltBox3D()) || SUCCEEDED(BltLinear2D()) || SUCCEEDED(BltLinear3D()) || SUCCEEDED(BltTriangle2D()) || SUCCEEDED(BltTriangle3D()))
        hr = S_OK;
    else
        hr = E_FAIL;

LDone:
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

/* ---- Half the size, for any two formats: the mean of 2 x 2 pixels (2 x 2 x 2 in BltBox3D). Two images of the same simple format have a faster way, BltBox2D_... below */

/* Only for the box filter, and only if the new image has half the width and height (1 stays 1). For any other size BltTriangle2D or 3D does the box filter's work */
HRESULT CD3DXBlt::BltBox2D()
{
    HRESULT hr;

    if ((m_Filter & 0xff) != D3DX_FILTER_BOX)
        return E_FAIL;
    if (m_pDst->m_Width != m_pSrc->m_Width >> 1 && (m_pDst->m_Width != 1 || m_pSrc->m_Width != 1))
        return E_FAIL;
    if (m_pDst->m_Height != m_pSrc->m_Height >> 1 && (m_pDst->m_Height != 1 || m_pSrc->m_Height != 1))
        return E_FAIL;
    if (m_pDst->m_Depth != 1 || m_pSrc->m_Depth != 1)
        return E_FAIL;

    /* the last column and row of an odd size count for nothing */
    if (m_pSrc->m_Width > 1 && (m_pSrc->m_Width & 1)) {
        m_pSrc->m_Width &= ~1;
        m_pSrc->m_RowBytes -= m_pSrc->m_PixelBytes;
    }
    if (m_pSrc->m_Height > 1)
        m_pSrc->m_Height &= ~1;

    if (!(m_Filter & D3DX_FILTER_DITHER) && m_pSrc->m_Format == m_pDst->m_Format && m_pSrc->m_Width >= 2 && m_pSrc->m_Height >= 2) {
        switch (m_pSrc->m_Format) {
        case D3DFMT_R8G8B8:   hr = BltBox2D_R8G8B8(); break;
        case D3DFMT_A8R8G8B8: hr = BltBox2D_A8R8G8B8(); break;
        case D3DFMT_X8R8G8B8: hr = BltBox2D_X8R8G8B8(); break;
        case D3DFMT_R5G6B5:   hr = BltBox2D_R5G6B5(); break;
        case D3DFMT_X1R5G5B5: hr = BltBox2D_X1R5G5B5(); break;
        case D3DFMT_A1R5G5B5: hr = BltBox2D_A1R5G5B5(); break;
        case D3DFMT_A4R4G4B4: hr = BltBox2D_A4R4G4B4(); break;
        case D3DFMT_R3G3B2:   hr = BltBox2D_R3G3B2(); break;
        case D3DFMT_A8:       hr = BltBox2D_A8(); break;
        case D3DFMT_A8R3G3B2: hr = BltBox2D_A8R3G3B2(); break;
        case D3DFMT_X4R4G4B4: hr = BltBox2D_X4R4G4B4(); break;
        case D3DFMT_A8P8:     hr = BltBox2D_A8P8(); break;
        case D3DFMT_P8:       hr = BltBox2D_P8(); break;
        case D3DFMT_L8:       hr = BltBox2D_A8(); break;
        case D3DFMT_A8L8:     hr = BltBox2D_A8L8(); break;
        case D3DFMT_A4L4:     hr = BltBox2D_A4L4(); break;
        default:              hr = E_NOTIMPL; break;
        }
        if (SUCCEEDED(hr))
            return S_OK;
    }

    D3DXCOLOR *pDst = new D3DXCOLOR[m_pDst->m_Width];

    if (!pDst)
        return E_OUTOFMEMORY;

    D3DXCOLOR *pSrc, *pSrc00, *pSrc01, *pSrc10, *pSrc11;        /* what is allocated, and the four pixels: row, column */

    if (m_pSrc->m_Height == 1) {
        pSrc = new D3DXCOLOR[m_pSrc->m_Width];
        pSrc00 = pSrc;
        pSrc10 = pSrc;
    } else {
        pSrc = new D3DXCOLOR[m_pSrc->m_Width * 2];
        pSrc00 = pSrc;
        pSrc10 = pSrc + m_pSrc->m_Width;
    }
    if (!pSrc) {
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
    delete[] pSrc;
    hr = S_OK;

LDone:
    delete[] pDst;
    return hr;
}

/* The same for volumes: the new one must have half the slices too */
HRESULT CD3DXBlt::BltBox3D()
{
    HRESULT hr;

    if ((m_Filter & 0xff) != D3DX_FILTER_BOX)
        return E_FAIL;
    if (m_pDst->m_Width != m_pSrc->m_Width >> 1 && (m_pDst->m_Width != 1 || m_pSrc->m_Width != 1))
        return E_FAIL;
    if (m_pDst->m_Height != m_pSrc->m_Height >> 1 && (m_pDst->m_Height != 1 || m_pSrc->m_Height != 1))
        return E_FAIL;
    if (m_pDst->m_Depth != m_pSrc->m_Depth >> 1)
        return E_FAIL;

    /* the last column, row and slice of an odd size count for nothing */
    if (m_pSrc->m_Width > 1 && (m_pSrc->m_Width & 1)) {
        m_pSrc->m_Width &= ~1;
        m_pSrc->m_RowBytes -= m_pSrc->m_PixelBytes;
    }
    if (m_pSrc->m_Height > 1)
        m_pSrc->m_Height &= ~1;
    if (m_pSrc->m_Depth > 1)
        m_pSrc->m_Depth &= ~1;

    D3DXCOLOR *pDst = new D3DXCOLOR[m_pDst->m_Width];

    if (!pDst)
        return E_OUTOFMEMORY;

    D3DXCOLOR *pSrc, *pSrc000, *pSrc001, *pSrc010, *pSrc011, *pSrc100, *pSrc101, *pSrc110, *pSrc111;        /* what is allocated, and the eight pixels: slice, row, column */

    if (m_pSrc->m_Height == 1) {
        pSrc = new D3DXCOLOR[m_pSrc->m_Width * 2];
        pSrc000 = pSrc;
        pSrc100 = pSrc + m_pSrc->m_Width;
        pSrc010 = pSrc000;
        pSrc110 = pSrc100;
    } else {
        pSrc = new D3DXCOLOR[m_pSrc->m_Width * 4];
        pSrc000 = pSrc;
        pSrc100 = pSrc + m_pSrc->m_Width;
        pSrc010 = pSrc + m_pSrc->m_Width * 2;
        pSrc110 = pSrc + m_pSrc->m_Width * 3;
    }
    if (!pSrc) {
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
    delete[] pSrc;
    hr = S_OK;

LDone:
    delete[] pDst;
    return hr;
}

/* ---- The linear filter. For one new column (row, slice): the two old ones between which it lies, and how much of each it takes */

struct LF_ENTRY {
    UINT  uIndex0;
    float fWeight0;
    UINT  uIndex1;
    float fWeight1;
};

/* Works out the table for uDst new columns (rows, slices) out of uSrc old ones; NULL if there is no memory. The caller deletes it.
 * bWrap: over the edge the image begins again at the other side; otherwise the pixel at the edge is repeated.
 * The place of a new pixel is taken as u * fScale - 0.5, not as (u + 0.5) * fScale - 0.5, which would be its middle: so the image moves a little when its size changes */
static BYTE *LF_SetupLinear(UINT uSrc, UINT uDst, BOOL bWrap)
{
    LF_ENTRY *pEntry = (LF_ENTRY *) new BYTE[uDst * sizeof(LF_ENTRY)];

    if (!pEntry)
        return NULL;

    LF_ENTRY *pFilter = pEntry;
    float fScale = (float) uSrc / (float) uDst;

    F2IBegin();
    for (UINT u = 0; u < uDst; u++) {
        float fSrc = (float) u * fScale - 0.5f;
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
    return (BYTE *) pFilter;
}

/* Each new pixel is mixed from the four old ones round it. Two old rows are kept decoded; going down, the lower one mostly becomes the upper one, so few are decoded twice.
 * BUG (original): it does not look at the depth. Blt asks it before BltLinear3D, and it refuses a linear filter only when there is no memory: so of a volume only the first slice is written */
HRESULT CD3DXBlt::BltLinear2D()
{
    HRESULT hr;
    LF_ENTRY *pFilterX, *pFilterY, *pX, *pY;
    D3DXCOLOR *pDst = NULL;
    D3DXCOLOR *pSrc = NULL;
    D3DXCOLOR *pRow0, *pRow1;           /* the two old rows that are decoded now */
    UINT uRow0, uRow1;                  /* and which they are */

    if ((m_Filter & 0xff) != D3DX_FILTER_LINEAR)
        return E_FAIL;

    BOOL bWrapU = !(m_Filter & D3DX_FILTER_MIRROR_U);
    BOOL bWrapV = !(m_Filter & D3DX_FILTER_MIRROR_V);

    pFilterX = (LF_ENTRY *) LF_SetupLinear(m_pSrc->m_Width, m_pDst->m_Width, bWrapU);
    pFilterY = (LF_ENTRY *) LF_SetupLinear(m_pSrc->m_Height, m_pDst->m_Height, bWrapV);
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
    pY = pFilterY;

    UINT y = 0;

    uRow0 = (UINT) -1;
    uRow1 = (UINT) -1;

    for (; y < m_pDst->m_Height; y++) {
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

/* The same for volumes, mixed from eight pixels. It gets work only when BltLinear2D had no memory (see there) */
HRESULT CD3DXBlt::BltLinear3D()
{
    HRESULT hr;
    LF_ENTRY *pFilterX, *pFilterY, *pFilterZ, *pX, *pY, *pZ;
    D3DXCOLOR *pDst = NULL;
    D3DXCOLOR *pSrc = NULL;
    D3DXCOLOR *pRow00, *pRow01, *pRow10, *pRow11;       /* the four old rows that are decoded now: slice, row */

    if ((m_Filter & 0xff) != D3DX_FILTER_LINEAR)
        return E_FAIL;

    BOOL bWrapU = !(m_Filter & D3DX_FILTER_MIRROR_U);
    BOOL bWrapV = !(m_Filter & D3DX_FILTER_MIRROR_V);
    BOOL bWrapW = !(m_Filter & D3DX_FILTER_MIRROR_W);

    pFilterX = (LF_ENTRY *) LF_SetupLinear(m_pSrc->m_Width, m_pDst->m_Width, bWrapU);
    pFilterY = (LF_ENTRY *) LF_SetupLinear(m_pSrc->m_Height, m_pDst->m_Height, bWrapV);
    pFilterZ = (LF_ENTRY *) LF_SetupLinear(m_pSrc->m_Depth, m_pDst->m_Depth, bWrapW);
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

/* ---- The triangle filter, for every other change of size. It goes through the old image once and adds each old pixel to all the new ones that it touches.
 * A filter says for each old column (row, slice) into which new ones it goes, and how much of it:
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

/* A new row (in three dimensions: a new slice) that is being added up. The name of the struct is the library's */
struct TF_Row {
    D3DXCOLOR *pData;
    TF_Row    *pNext;                   /* rows that are finished: their memory is used again */
    UINT       cLeft;                   /* how many old rows still go into it */

    TF_Row() { pData = NULL; pNext = NULL; cLeft = 0; }
    ~TF_Row() { delete[] pData; }
};

/* Works out the filter from uSrc old columns (rows, slices) to uDst new ones; NULL if there is no memory or one of the numbers is 0. The caller deletes it.
 * The weight of an old pixel falls evenly from its middle to the middles of its neighbours. So each has two halves, from the one before to itself, and on to the next */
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

    /* first the size of the whole, reckoned a little too large */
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

/* A new row is held in memory from the first old row that touches it to the last one, then it is written and its memory goes to another row */
HRESULT CD3DXBlt::BltTriangle2D()
{
    HRESULT hr;
    BYTE *pFilterX = NULL;
    BYTE *pFilterY = NULL;
    TF_Row *pRows = NULL;               /* one for each new row */
    TF_Row *pFree = NULL;               /* finished ones, whose memory can be used again */
    D3DXCOLOR *pSrc = NULL;
    D3DXCOLOR *pUnused = NULL;          /* the library deletes one pointer more, which is always NULL; the name and what it points to are our guess */
    BYTE *pPartX, *pPartY, *pEndX, *pEndY;
    TF_ENTRY *pX, *pY, *pLastX, *pLastY;
    UINT y;

    if (m_pDst->m_Depth != 1 || m_pSrc->m_Depth != 1)
        return E_FAIL;

    BOOL bWrapU = !(m_Filter & D3DX_FILTER_MIRROR_U);
    BOOL bWrapV = !(m_Filter & D3DX_FILTER_MIRROR_V);

    if (!(pFilterX = TF_SetupTriangle(m_pSrc->m_Width, m_pDst->m_Width, bWrapU)) ||
        !(pFilterY = TF_SetupTriangle(m_pSrc->m_Height, m_pDst->m_Height, bWrapV))) {
        hr = E_FAIL;
        goto LDone;
    }
    pEndX = pFilterX + *(DWORD *) pFilterX;
    pEndY = pFilterY + *(DWORD *) pFilterY;

    pRows = new TF_Row[m_pDst->m_Height];
    if (!pRows) {
        hr = E_OUTOFMEMORY;
        goto LDone;
    }
    pSrc = new D3DXCOLOR[m_pSrc->m_Width];
    if (!pSrc) {
        hr = E_OUTOFMEMORY;
        goto LDone;
    }

    /* count how many old rows go into each new one */
    for (pPartY = pFilterY + sizeof(DWORD); pPartY < pEndY; pPartY = (BYTE *) pLastY) {
        pLastY = TF_END(pPartY);
        for (pY = TF_FIRST(pPartY); pY < pLastY; pY++)
            pRows[pY->uIndex].cLeft++;
    }

    y = 0;
    for (pPartY = pFilterY + sizeof(DWORD); pPartY < pEndY; pPartY = (BYTE *) pLastY) {
        pLastY = TF_END(pPartY);

        /* memory for the new rows that this old one goes into */
        for (pY = TF_FIRST(pPartY); pY < pLastY; pY++) {
            TF_Row *pRow = &pRows[pY->uIndex];

            if (!pRow->pData) {
                if (pFree) {
                    pRow->pData = pFree->pData;
                    pFree->pData = NULL;
                    pFree = pFree->pNext;
                } else {
                    pRow->pData = new D3DXCOLOR[m_pDst->m_Width];
                    if (!pRow->pData) {
                        hr = E_OUTOFMEMORY;
                        goto LDone;
                    }
                }
                memset(pRow->pData, 0, m_pDst->m_Width * sizeof(D3DXCOLOR));
            }
        }

        /* add each of its points to them */
        m_pSrc->Decode(y, 0, pSrc);

        D3DXCOLOR *pColor = pSrc;

        for (pPartX = pFilterX + sizeof(DWORD); pPartX < pEndX; pPartX = (BYTE *) pLastX) {
            pLastX = TF_END(pPartX);
            for (pY = TF_FIRST(pPartY); pY < pLastY; pY++) {
                D3DXCOLOR *pTo = pRows[pY->uIndex].pData;

                for (pX = TF_FIRST(pPartX); pX < pLastX; pX++) {
                    float f = pX->fWeight * pY->fWeight;

                    pTo[pX->uIndex].r += pColor->r * f;
                    pTo[pX->uIndex].g += pColor->g * f;
                    pTo[pX->uIndex].b += pColor->b * f;
                    pTo[pX->uIndex].a += pColor->a * f;
                }
            }
            pColor++;
        }

        /* write those that are finished */
        for (pY = TF_FIRST(pPartY); pY < pLastY; pY++) {
            TF_Row *pRow = &pRows[pY->uIndex];

            if (--pRow->cLeft == 0) {
                m_pDst->Encode(pY->uIndex, 0, pRow->pData);
                pRow->pNext = pFree;
                pFree = pRow;
            }
        }
        y++;
    }
    hr = S_OK;

LDone:
    delete[] pRows;
    delete[] pFilterY;
    delete[] pFilterX;
    delete[] pSrc;
    delete[] pUnused;
    return hr;
}

/* The same for volumes, with whole slices in place of rows. It is the last that Blt asks, and it takes everything */
HRESULT CD3DXBlt::BltTriangle3D()
{
    HRESULT hr;
    BYTE *pFilterX = NULL;
    BYTE *pFilterY = NULL;
    BYTE *pFilterZ = NULL;
    TF_Row *pSlices = NULL;             /* one for each new slice */
    TF_Row *pFree = NULL;               /* finished ones, whose memory can be used again */
    D3DXCOLOR *pSrc = NULL;
    D3DXCOLOR *pUnused = NULL;          /* as in BltTriangle2D */
    BYTE *pPartX, *pPartY, *pPartZ, *pEndX, *pEndY, *pEndZ;
    TF_ENTRY *pX, *pY, *pZ, *pLastX, *pLastY, *pLastZ;
    UINT z;

    BOOL bWrapU = !(m_Filter & D3DX_FILTER_MIRROR_U);
    BOOL bWrapV = !(m_Filter & D3DX_FILTER_MIRROR_V);
    BOOL bWrapW = !(m_Filter & D3DX_FILTER_MIRROR_W);

    if (!(pFilterX = TF_SetupTriangle(m_pSrc->m_Width, m_pDst->m_Width, bWrapU)) ||
        !(pFilterY = TF_SetupTriangle(m_pSrc->m_Height, m_pDst->m_Height, bWrapV)) ||
        !(pFilterZ = TF_SetupTriangle(m_pSrc->m_Depth, m_pDst->m_Depth, bWrapW))) {
        hr = E_FAIL;
        goto LDone;
    }
    pEndX = pFilterX + *(DWORD *) pFilterX;
    pEndY = pFilterY + *(DWORD *) pFilterY;
    pEndZ = pFilterZ + *(DWORD *) pFilterZ;

    pSlices = new TF_Row[m_pDst->m_Depth];
    if (!pSlices) {
        hr = E_OUTOFMEMORY;
        goto LDone;
    }
    pSrc = new D3DXCOLOR[m_pSrc->m_Width];
    if (!pSrc) {
        hr = E_OUTOFMEMORY;
        goto LDone;
    }

    /* count how many old slices go into each new one */
    for (pPartZ = pFilterZ + sizeof(DWORD); pPartZ < pEndZ; pPartZ = (BYTE *) pLastZ) {
        pLastZ = TF_END(pPartZ);
        for (pZ = TF_FIRST(pPartZ); pZ < pLastZ; pZ++)
            pSlices[pZ->uIndex].cLeft++;
    }

    z = 0;
    for (pPartZ = pFilterZ + sizeof(DWORD); pPartZ < pEndZ; pPartZ = (BYTE *) pLastZ) {
        pLastZ = TF_END(pPartZ);

        /* memory for the new slices that this old one goes into */
        for (pZ = TF_FIRST(pPartZ); pZ < pLastZ; pZ++) {
            TF_Row *pSlice = &pSlices[pZ->uIndex];

            if (!pSlice->pData) {
                if (pFree) {
                    pSlice->pData = pFree->pData;
                    pFree->pData = NULL;
                    pFree = pFree->pNext;
                } else {
                    pSlice->pData = new D3DXCOLOR[m_pDst->m_Width * m_pDst->m_Height];
                    if (!pSlice->pData) {
                        hr = E_OUTOFMEMORY;
                        goto LDone;
                    }
                }
                memset(pSlice->pData, 0, m_pDst->m_Width * m_pDst->m_Height * sizeof(D3DXCOLOR));
            }
        }

        /* add each of its points to them */
        UINT y = 0;

        for (pPartY = pFilterY + sizeof(DWORD); pPartY < pEndY; pPartY = (BYTE *) pLastY) {
            pLastY = TF_END(pPartY);
            m_pSrc->Decode(y, z, pSrc);

            D3DXCOLOR *pColor = pSrc;

            for (pPartX = pFilterX + sizeof(DWORD); pPartX < pEndX; pPartX = (BYTE *) pLastX) {
                pLastX = TF_END(pPartX);
                for (pZ = TF_FIRST(pPartZ); pZ < pLastZ; pZ++) {
                    for (pY = TF_FIRST(pPartY); pY < pLastY; pY++) {
                        D3DXCOLOR *pTo = &pSlices[pZ->uIndex].pData[pY->uIndex * m_pDst->m_Width];

                        for (pX = TF_FIRST(pPartX); pX < pLastX; pX++) {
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
            TF_Row *pSlice = &pSlices[pZ->uIndex];

            if (--pSlice->cLeft == 0) {
                for (UINT y = 0; y < m_pDst->m_Height; y++)
                    m_pDst->Encode(y, pZ->uIndex, &pSlice->pData[y * m_pDst->m_Width]);
                pSlice->pNext = pFree;
                pFree = pSlice;
            }
        }
        z++;
    }
    hr = S_OK;

LDone:
    delete[] pSlices;
    delete[] pFilterZ;
    delete[] pFilterY;
    delete[] pFilterX;
    delete[] pSrc;
    delete[] pUnused;
    return hr;
}

/* Copies DXT blocks whole and unchanged: 8 or 16 bytes for 4 x 4 pixels. Only if both boxes begin and end on borders of blocks. Called by BltSame, which has made sure that format and size are the same */
HRESULT CD3DXBlt::BltSame_DXTn()
{
    if ((m_pSrc->m_Box.Left | m_pSrc->m_Box.Top | m_pSrc->m_Box.Right | m_pSrc->m_Box.Bottom) & 3)
        return E_FAIL;
    if ((m_pDst->m_Box.Left | m_pDst->m_Box.Top | m_pDst->m_Box.Right | m_pDst->m_Box.Bottom) & 3)
        return E_FAIL;

    UINT uBlock;

    switch (m_pDst->m_Format) {
    case D3DFMT_DXT1: uBlock = 8; break;
    case D3DFMT_DXT2: uBlock = 16; break;
    case D3DFMT_DXT3: uBlock = 16; break;
    case D3DFMT_DXT4: uBlock = 16; break;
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
        pSrc += m_pSrc->m_SlicePitch;
    }
    return S_OK;
}

/* ---- Half the size, straight from pixel to pixel: the mean of 2 x 2. The colours of a pixel stay in one number; the sums need two bits more, so those that lie
 * next to each other are added apart. The number added at the end is the half that rounds. */

HRESULT CD3DXBlt::BltBox2D_R8G8B8()
{
    return E_NOTIMPL;
}

/* The two formats with 32 bits have a second way with MMX. The first call asks which one the processor can do and puts it into the variables */
typedef HRESULT (*BOXFILTER)(UINT *pDst, UINT *pSrc, UINT uWidth, UINT uHeight, UINT uSrcPitch, UINT uDstPitch);

HRESULT init_BoxFilter2D_A8R8G8B8(UINT *pDst, UINT *pSrc, UINT uWidth, UINT uHeight, UINT uSrcPitch, UINT uDstPitch);
HRESULT init_BoxFilter2D_X8R8G8B8(UINT *pDst, UINT *pSrc, UINT uWidth, UINT uHeight, UINT uSrcPitch, UINT uDstPitch);

BOOL isMMXprocessor();

BOXFILTER g_pBoxFilter2D_A8R8G8B8 = init_BoxFilter2D_A8R8G8B8;
BOXFILTER g_pBoxFilter2D_X8R8G8B8 = init_BoxFilter2D_X8R8G8B8;

/* The two ways without MMX. uWidth and uHeight are those of the old image and even; the pitches are in bytes. Here alpha and green are divided by 4 before they are added, because above alpha there is no room for the
 * sum; red and blue are divided afterwards */
HRESULT c_BoxFilter2D_A8R8G8B8(UINT *pDst, UINT *pSrc, UINT uWidth, UINT uHeight, UINT uSrcPitch, UINT uDstPitch)
{
    UINT *pSrcEnd = (UINT *) ((BYTE *) pSrc + uHeight * uSrcPitch);

    while (pSrc < pSrcEnd) {
        UINT *pNew = pDst;
        const UINT *pTop = pSrc;
        const UINT *pBottom = (UINT *) ((BYTE *) pSrc + uSrcPitch);
        const UINT *pEnd = pTop + uWidth;

        while (pTop < pEnd) {
            DWORD ag = ((pTop[0] >> 2) & 0x3fc03fc0) + ((pTop[1] >> 2) & 0x3fc03fc0) + ((pBottom[0] >> 2) & 0x3fc03fc0) + ((pBottom[1] >> 2) & 0x3fc03fc0) + 0x00800080;
            DWORD rb = (pTop[0] & 0x00ff00ff) + (pTop[1] & 0x00ff00ff) + (pBottom[0] & 0x00ff00ff) + (pBottom[1] & 0x00ff00ff) + 0x00020002;

            *pNew++ = (ag & 0xff00ff00) | ((rb >> 2) & 0x00ff00ff);
            pTop += 2;
            pBottom += 2;
        }
        pDst = (UINT *) ((BYTE *) pDst + uDstPitch);
        pSrc = (UINT *) ((BYTE *) pSrc + uSrcPitch + uSrcPitch);
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_A8R8G8B8()
{
    UINT *pDst = (UINT *) m_pDst->m_pData;
    UINT *pSrc = (UINT *) m_pSrc->m_pData;

    return g_pBoxFilter2D_A8R8G8B8(pDst, pSrc, m_pSrc->m_Width, m_pSrc->m_Height, m_pSrc->m_RowPitch, m_pDst->m_RowPitch);
}

HRESULT c_BoxFilter2D_X8R8G8B8(UINT *pDst, UINT *pSrc, UINT uWidth, UINT uHeight, UINT uSrcPitch, UINT uDstPitch)
{
    UINT *pSrcEnd = (UINT *) ((BYTE *) pSrc + uHeight * uSrcPitch);

    while (pSrc < pSrcEnd) {
        UINT *pNew = pDst;
        const UINT *pTop = pSrc;
        const UINT *pBottom = (UINT *) ((BYTE *) pSrc + uSrcPitch);
        const UINT *pEnd = pTop + uWidth;

        while (pTop < pEnd) {
            DWORD g = (pTop[0] & 0x0000ff00) + (pTop[1] & 0x0000ff00) + (pBottom[0] & 0x0000ff00) + (pBottom[1] & 0x0000ff00) + 0x00000200;
            DWORD rb = (pTop[0] & 0x00ff00ff) + (pTop[1] & 0x00ff00ff) + (pBottom[0] & 0x00ff00ff) + (pBottom[1] & 0x00ff00ff) + 0x00020002;

            *pNew++ = ((g >> 2) & 0x0000ff00) | ((rb >> 2) & 0x00ff00ff);
            pTop += 2;
            pBottom += 2;
        }
        pDst = (UINT *) ((BYTE *) pDst + uDstPitch);
        pSrc = (UINT *) ((BYTE *) pSrc + uSrcPitch + uSrcPitch);
    }
    return S_OK;
}

/* Two new pixels at a time, for both formats: X8R8G8B8 has its unused byte filtered along. A width that is no multiple of 4 goes to the C version. Each byte becomes a
 * word, so the four sums have room. Written by hand in the original too: this compiler never writes MMX by itself. (The first movq and the pxor are in the original; nothing uses what they load) */
HRESULT mmx_BoxFilter2D_A8R8G8B8(UINT *pDst, UINT *pSrc, UINT uWidth, UINT uHeight, UINT uSrcPitch, UINT uDstPitch)
{
    if (uWidth & 3)
        return c_BoxFilter2D_A8R8G8B8(pDst, pSrc, uWidth, uHeight, uSrcPitch, uDstPitch);

    BYTE *pSrcEnd = (BYTE *) pSrc + uHeight * uSrcPitch;
    BYTE *pDstRow, *pSrcRow;
    UINT Zero[2] = { 0, 0 };
    UINT Half[2] = { 0x00020002, 0x00020002 };      /* rounds the division by 4 */

    __asm {
        emms
        mov        eax, uWidth
        shl        eax, 2
        mov        uWidth, eax          ; in bytes from here on
        mov        eax, pSrc
        mov        edx, pDst
        movq       mm4, Half
        pxor       mm6, mm6
        cmp        eax, pSrcEnd
        jge        done
row:
        mov        edi, eax             ; the upper row
        mov        esi, eax
        add        esi, uSrcPitch       ; the lower one
        mov        ebx, edi
        add        ebx, uWidth
        mov        pSrcRow, eax
        mov        pDstRow, edx
        mov        eax, edx
        cmp        edi, ebx
        jge        row_end
points:
        movq       mm0, [edi]
        movq       mm2, [esi]
        movq       mm4, [edi + 8]
        movq       mm6, [esi + 8]
        movq       mm1, mm0
        movq       mm3, mm2
        movq       mm5, mm4
        movq       mm7, mm6
        punpcklbw  mm0, Zero
        punpckhbw  mm1, Zero
        punpcklbw  mm2, Zero
        punpckhbw  mm3, Zero
        punpcklbw  mm4, Zero
        punpckhbw  mm5, Zero
        punpcklbw  mm6, Zero
        punpckhbw  mm7, Zero
        mov        ecx, eax
        paddw      mm0, mm1
        add        edi, 16
        paddw      mm4, mm5
        add        esi, 16
        paddw      mm0, mm2
        paddw      mm4, mm6
        add        eax, 8
        paddw      mm0, mm3
        paddw      mm4, mm7
        cmp        edi, ebx
        paddw      mm0, Half
        paddw      mm4, Half
        psraw      mm0, 2
        psraw      mm4, 2
        packuswb   mm0, mm4
        movq       [ecx], mm0
        jl         points
row_end:
        mov        edx, pDstRow
        mov        eax, pSrcRow
        add        eax, uSrcPitch
        add        eax, uSrcPitch
        add        edx, uDstPitch
        cmp        eax, pSrcEnd
        jl         row
done:
        emms
    }
    return S_OK;
}

/* Where the two variables lead at first: each of these chooses for both formats, and then does the call that it was made for */
HRESULT init_BoxFilter2D_A8R8G8B8(UINT *pDst, UINT *pSrc, UINT uWidth, UINT uHeight, UINT uSrcPitch, UINT uDstPitch)
{
    if (isMMXprocessor()) {
        g_pBoxFilter2D_A8R8G8B8 = mmx_BoxFilter2D_A8R8G8B8;
        g_pBoxFilter2D_X8R8G8B8 = mmx_BoxFilter2D_A8R8G8B8;
    } else {
        g_pBoxFilter2D_A8R8G8B8 = c_BoxFilter2D_A8R8G8B8;
        g_pBoxFilter2D_X8R8G8B8 = c_BoxFilter2D_X8R8G8B8;
    }
    return g_pBoxFilter2D_A8R8G8B8(pDst, pSrc, uWidth, uHeight, uSrcPitch, uDstPitch);
}

HRESULT init_BoxFilter2D_X8R8G8B8(UINT *pDst, UINT *pSrc, UINT uWidth, UINT uHeight, UINT uSrcPitch, UINT uDstPitch)
{
    if (isMMXprocessor()) {
        g_pBoxFilter2D_A8R8G8B8 = mmx_BoxFilter2D_A8R8G8B8;
        g_pBoxFilter2D_X8R8G8B8 = mmx_BoxFilter2D_A8R8G8B8;
    } else {
        g_pBoxFilter2D_A8R8G8B8 = c_BoxFilter2D_A8R8G8B8;
        g_pBoxFilter2D_X8R8G8B8 = c_BoxFilter2D_X8R8G8B8;
    }
    return g_pBoxFilter2D_X8R8G8B8(pDst, pSrc, uWidth, uHeight, uSrcPitch, uDstPitch);
}

HRESULT CD3DXBlt::BltBox2D_X8R8G8B8()
{
    UINT *pDst = (UINT *) m_pDst->m_pData;
    UINT *pSrc = (UINT *) m_pSrc->m_pData;

    return g_pBoxFilter2D_X8R8G8B8(pDst, pSrc, m_pSrc->m_Width, m_pSrc->m_Height, m_pSrc->m_RowPitch, m_pDst->m_RowPitch);
}

/* The sum of the four pixels, of each only the colours in the mask. The library has no such name: that it was a macro is our guess. What is certain is that all stood in one expression and that the pixels were made
 * DWORDs before the `&`: written otherwise the compiler puts other numbers on its temporary values, and in the two formats of 8 bits it then works out the two halves in the other order */
#define BOX_SUM(mask) (((DWORD) pTop[0] & (mask)) + ((DWORD) pTop[1] & (mask)) + ((DWORD) pBottom[0] & (mask)) + ((DWORD) pBottom[1] & (mask)))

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
            *pDst++ = (WORD) ((((BOX_SUM(0x07e0) + 0x0040) >> 2) & 0x07e0) | (((BOX_SUM(0xf81f) + 0x1002) >> 2) & 0xf81f));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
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
            *pDst++ = (WORD) ((((BOX_SUM(0x03e0) + 0x0040) >> 2) & 0x03e0) | (((BOX_SUM(0x7c1f) + 0x0802) >> 2) & 0x7c1f));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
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
            *pDst++ = (WORD) ((((BOX_SUM(0x83e0) + 0x10040) >> 2) & 0x83e0) | (((BOX_SUM(0x7c1f) + 0x0802) >> 2) & 0x7c1f));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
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
            *pDst++ = (WORD) ((((BOX_SUM(0xf0f0) + 0x2020) >> 2) & 0xf0f0) | (((BOX_SUM(0x0f0f) + 0x0202) >> 2) & 0x0f0f));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_R3G3B2()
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
            *pDst++ = (BYTE) ((((BOX_SUM(0x1c) + 0x08) >> 2) & 0x1c) | (((BOX_SUM(0xe3) + 0x42) >> 2) & 0xe3));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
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
        pSrcRow += 2 * m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_A8R3G3B2()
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
            *pDst++ = (WORD) ((((BOX_SUM(0xff1c) + 0x0208) >> 2) & 0xff1c) | (((BOX_SUM(0x00e3) + 0x0042) >> 2) & 0x00e3));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_X4R4G4B4()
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
            *pDst++ = (WORD) ((((BOX_SUM(0x00f0) + 0x0020) >> 2) & 0x00f0) | (((BOX_SUM(0x0f0f) + 0x0202) >> 2) & 0x0f0f));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_A8P8()
{
    return E_NOTIMPL;
}

HRESULT CD3DXBlt::BltBox2D_P8()
{
    return E_NOTIMPL;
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
            *pDst++ = (WORD) ((((BOX_SUM(0xff00) + 0x0200) >> 2) & 0xff00) | (((BOX_SUM(0x00ff) + 0x0002) >> 2) & 0x00ff));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
    }
    return S_OK;
}

HRESULT CD3DXBlt::BltBox2D_A4L4()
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
            *pDst++ = (BYTE) ((((BOX_SUM(0x0f) + 0x02) >> 2) & 0x0f) | (((BOX_SUM(0xf0) + 0x20) >> 2) & 0xf0));
            pTop += 2;
            pBottom += 2;
        }
        pDstRow += m_pDst->m_RowPitch;
        pSrcRow += 2 * m_pSrc->m_RowPitch;
    }
    return S_OK;
}

/* The same format and the same size: copies the bytes. Not with a colour key, which would have to be looked for, and not from one palette to another */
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
    if (m_pDst->m_bPalette && m_pDst->m_Palette != m_pSrc->m_Palette && memcmp(m_pDst->m_Palette, m_pSrc->m_Palette, 256 * sizeof(PALETTEENTRY)))      /* only a quarter of the colours: they have 16 bytes here */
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

/* The same size: each row is decoded and encoded, so only the format changes */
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

/* D3DX_FILTER_NONE: copies the part that both sizes have, beginning at the upper left corner. The rest of the new image becomes clear black (all four numbers 0) */
HRESULT CD3DXBlt::BltNone()
{
    if ((m_Filter & 0xff) != D3DX_FILTER_NONE)
        return E_FAIL;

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

/* D3DX_FILTER_POINT: each new pixel is one old pixel. Places in the old image are counted in 1/65536 of a pixel, and the fraction is cut off */
HRESULT CD3DXBlt::BltPoint()
{
    if ((m_Filter & 0xff) != D3DX_FILTER_POINT)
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

            if ((uLast ^ uSrcY) & 0xffff0000) {         /* another old row than the last time */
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
