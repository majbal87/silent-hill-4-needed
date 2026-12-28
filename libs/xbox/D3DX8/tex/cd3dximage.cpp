/* cd3dximage.cpp: reads image files that lie in memory. Microsoft's own part of D3DX; written from the program's bytes.
 * Load at the end is the entrance: it tries the kinds of files one after the other (.bmp, .ppm, .dds, .jpg, .png, .tga, and the inside of a .bmp),
 * and the first function that accepts the data fills in the object. Each of them returns an error if the data is not of its kind or is broken. The
 * pixels stay in the file where they lie as needed (m_bFreeData is FALSE then), so the file must live as long as the object. libpng and libjpeg do
 * the work for .png and .jpg.
 * The game gives it only .bmp files (d3dx8tex.cpp). LoadDIB, which reads those, trusts them: it does not check whether the pixels end before the data
 * does. */
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <ctype.h>
#include "png/png.h"
#include "jpeg/jpeglib.h"
#undef TRUE
#undef FALSE
#include "cd3dximage.h"

using namespace D3DX;

#pragma pack(push, 1)
struct BITMAPFILEHEADER {
    WORD  bfType;
    DWORD bfSize;
    WORD  bfReserved1;
    WORD  bfReserved2;
    DWORD bfOffBits;
};
#pragma pack(pop)

struct BITMAPINFOHEADER {
    DWORD biSize;
    LONG  biWidth;
    LONG  biHeight;
    WORD  biPlanes;
    WORD  biBitCount;
    DWORD biCompression;
    DWORD biSizeImage;
    LONG  biXPelsPerMeter;
    LONG  biYPelsPerMeter;
    DWORD biClrUsed;
    DWORD biClrImportant;
};

struct BITMAPV4HEADER : BITMAPINFOHEADER {
    DWORD bV4RedMask;
    DWORD bV4GreenMask;
    DWORD bV4BlueMask;
    DWORD bV4AlphaMask;
    DWORD bV4CSType;
    DWORD bV4Endpoints[9];
    DWORD bV4GammaRed, bV4GammaGreen, bV4GammaBlue;
};

struct RGBQUAD { BYTE rgbBlue, rgbGreen, rgbRed, rgbReserved; };

#define BI_RGB       0
#define BI_RLE8      1
#define BI_RLE4      2
#define BI_BITFIELDS 3

#define BMP_MAGIC    0x4d42         /* "BM" */
#define PALETTE_SIZE 256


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

/* An image of 1, 4, 8, 16, 24 or 32 bits a pixel, as in a .bmp file without its first 14 bytes: a head (BITMAPINFOHEADER), the palette, the pixels.
 * Goes out as P8 (1, 4, 8 bits), as a format of 16 bits or with 32. A positive height means that the lowest row stands first in the file; then the
 * rows are copied in the other order.
 * BI_BITFIELDS: the head has masks that say where red, green, blue and alpha stand; only those of the known formats are taken. */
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

    D3DFORMAT Format;

    switch (pbi->biCompression) {
    case BI_RGB:
    case BI_RLE8:
    case BI_RLE4:
        switch (pbi->biBitCount) {
        case 1:
        case 4:
        case 8:  Format = D3DFMT_P8; break;
        case 16: Format = D3DFMT_X1R5G5B5; break;
        case 24:
        case 32: Format = D3DFMT_X8R8G8B8; break;
        default: return E_FAIL;
        }
        break;

    case BI_BITFIELDS: {
        if (pbi->biSize < sizeof(BITMAPV4HEADER))
            return E_FAIL;

        const BITMAPV4HEADER *pbi4 = (const BITMAPV4HEADER *) pbi;
        DWORD B = pbi4->bV4BlueMask, G = pbi4->bV4GreenMask, R = pbi4->bV4RedMask, A = pbi4->bV4AlphaMask;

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
            else
                return E_FAIL;
            break;

        case 24:
            if (B == 0xff && G == 0xff00 && R == 0xff0000 && A == 0)
                Format = D3DFMT_X8R8G8B8;
            else
                return E_FAIL;
            break;

        case 32:
            if (B == 0xff && G == 0xff00 && R == 0xff0000 && A == 0)
                Format = D3DFMT_X8R8G8B8;
            else if (B == 0xff && G == 0xff00 && R == 0xff0000 && A == 0xff000000)
                Format = D3DFMT_A8R8G8B8;
            else
                return E_FAIL;
            break;

        default:
            return E_FAIL;
        }
        break;
    }

    default:
        return E_NOTIMPL;
    }

    if (Format == D3DFMT_P8) {
        DWORD dwEntries = pbi->biClrUsed;

        if (dwEntries == 0)
            dwEntries = 1 << pbi->biBitCount;

        m_bFreePalette = TRUE;
        m_pPalette = new PALETTEENTRY[PALETTE_SIZE];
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
        for (; dwEntries < PALETTE_SIZE; dwEntries++) {
            m_pPalette[dwEntries].peRed = 0xff;
            m_pPalette[dwEntries].peGreen = 0xff;
            m_pPalette[dwEntries].peBlue = 0xff;
            m_pPalette[dwEntries].peFlags = 0xff;
        }
    }

    /* Bytes of a row: as we keep it, and in the file (there each row fills whole groups of four).
     * BUG (original): for 1 and 4 bits a pixel the width is cut down to whole bytes before it is rounded up. With 1 bit a width of 32n + 1 to 7, and
     * with 4 bits a width of 8n + 1, gets a row that is four bytes too short, and the image comes out slanted */
    DWORD dwRow, dwSrcPitch;

    switch (pbi->biBitCount) {
    case 1:  dwRow = dwWidth; dwSrcPitch = ((dwWidth >> 3) + 3) & ~3; break;
    case 4:  dwRow = dwWidth; dwSrcPitch = ((dwWidth >> 1) + 3) & ~3; break;
    default: dwRow = dwWidth * (pbi->biBitCount >> 3); dwSrcPitch = (dwRow + 3) & ~3; break;
    }

    m_Format = Format;
    m_RowPitch = (dwRow + 3) & ~3;
    m_Rect.left = 0;
    m_Rect.top = 0;
    m_Rect.right = dwWidth;
    m_Rect.bottom = dwHeight;

    if (pbi->biBitCount == 24 && Format == D3DFMT_X8R8G8B8) {
        /* three bytes become four */
        DWORD dwSkip = dwSrcPitch - dwRow;

        m_RowPitch = (dwWidth * 4 + 3) & ~3;
        m_bFreeData = TRUE;
        m_pData = new BYTE[m_RowPitch * dwHeight];
        if (!m_pData)
            return E_OUTOFMEMORY;

        const BYTE *pSrc = (const BYTE *) pbi + dwOffset;
        DWORD *pDst;
        int iPitch;

        if (pbi->biHeight < 0) {
            pDst = (DWORD *) m_pData;
            iPitch = m_RowPitch / 4;
        } else {
            pDst = (DWORD *) ((BYTE *) m_pData + (dwHeight - 1) * m_RowPitch);
            iPitch = -(int) (m_RowPitch / 4);
        }

        for (DWORD y = 0; y < dwHeight; y++) {
            for (DWORD x = 0; x < dwWidth; x++) {
                pDst[x] = (pSrc[2] << 16) | (pSrc[1] << 8) | pSrc[0];
                pSrc += 3;
            }
            pSrc += dwSkip;
            pDst += iPitch;
        }
        return S_OK;
    } else if (pbi->biHeight < 0 && pbi->biBitCount >= 8) {
        /* the top row stands first: the image can stay where it is */
        m_bFreeData = FALSE;
        m_pData = (BYTE *) pbi + dwOffset;
    } else {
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

        /* packed: pairs of bytes. The first is a count, or 0 for one of the four orders below. pLine: the row that is being filled */
        if (pbi->biCompression == BI_RLE4) {
            while (pDst >= pBase) {
                if (pSrc[0] == 0) {
                    switch (pSrc[1]) {
                    case 0:                 /* end of the row */
                        pLine -= m_RowPitch;
                        pDst = pLine;
                        break;
                    case 1:                 /* end of the image */
                        pDst = pBase - m_RowPitch;
                        break;
                    case 2:                 /* go on somewhere else */
                        pDst += pSrc[2] - pSrc[3] * m_RowPitch;
                        pSrc += 2;
                        break;
                    default:                /* pixels as they are. BUG (original): for 5, 9, 13 ... pixels the step is two bytes too short */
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
        } else if (pbi->biCompression == BI_RLE8) {     /* the same with whole bytes */
            while (pDst >= pBase) {
                if (pSrc[0] == 0) {
                    switch (pSrc[1]) {
                    case 0:
                        pLine -= m_RowPitch;
                        pDst = pLine;
                        break;
                    case 1:
                        pDst = pBase - m_RowPitch;
                        break;
                    case 2:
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

/* ---- JPEG: libjpeg does the work; here are the functions that it calls back */

struct d3dx_jpeg_error {
    jpeg_error_mgr pub;
    jmp_buf jmpbuf;                 /* where to go on after an error */
};

struct d3dx_jpeg_source {
    jpeg_source_mgr pub;
    const JOCTET *pData;
    size_t cbData;
};

/* libjpeg calls this after an error and expects that it does not come back: it jumps out of LoadJPG's calls */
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

/* Gives the whole file at once. If the file is cut off and libjpeg asks for more, it gets the same data from the beginning again */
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

/* JPEG, by libjpeg: grey becomes L8, colours become X8R8G8B8. Messages are switched off while the head is read, because Load tries this function on
   files of every kind */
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

    m_bFreeData = TRUE;
    m_Rect.left = 0;
    m_Rect.top = 0;
    m_Rect.right = cinfo.output_width;
    m_Rect.bottom = cinfo.output_height;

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
    BYTE ImageType;             /* +02: TGA_... */
    WORD ColorMapFirst;         /* +03 */
    WORD ColorMapLength;        /* +05 */
    BYTE ColorMapBits;          /* +07 */
    WORD XOrigin;
    WORD YOrigin;
    WORD Width;                 /* +0c */
    WORD Height;                /* +0e */
    BYTE PixelDepth;            /* +10: bits of a pixel */
    BYTE ImageDescriptor;       /* +11: TGA_RIGHT_TO_LEFT, TGA_TOP_DOWN */
};
#pragma pack(pop)

/* ImageType: one of the first three, and TGA_PACKED */
#define TGA_PALETTE  1
#define TGA_COLORS   2
#define TGA_GREY     3
#define TGA_KIND     3              /* the bits of the three */
#define TGA_PACKED   8
/* ImageDescriptor */
#define TGA_RIGHT_TO_LEFT 0x10
#define TGA_TOP_DOWN      0x20
/* the byte in front of a group of a packed file */
#define TGA_RUN      0x80           /* one pixel, repeated */
#define TGA_COUNT    0x7f           /* how many, less one */

/* TGA: a head, a text, a palette, and the pixels in one of four orders, packed or not */
HRESULT CD3DXImage::LoadTGA(const void *pData, DWORD cbData)
{
    if (cbData < sizeof(TGAHEADER))
        return E_FAIL;

    const TGAHEADER *pTga = (const TGAHEADER *) pData;

    if (pTga->ColorMapType & ~1)
        return E_FAIL;
    if (pTga->ImageType & ~(TGA_KIND | TGA_PACKED))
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

    switch (pTga->ImageType & TGA_KIND) {
    case TGA_PALETTE:
        if (!pTga->ColorMapType)
            return E_FAIL;
        if (pTga->PixelDepth != 8)
            return E_FAIL;
        Format = D3DFMT_P8;
        break;

    case TGA_COLORS:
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
    BOOL bTopDown = (pTga->ImageDescriptor & TGA_TOP_DOWN) == TGA_TOP_DOWN;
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

    if (Format == D3DFMT_P8) {
        if (pTga->ColorMapFirst + pTga->ColorMapLength > 256)
            return E_FAIL;

        m_pPalette = new PALETTEENTRY[PALETTE_SIZE];
        if (!m_pPalette)
            return E_OUTOFMEMORY;
        m_bFreePalette = TRUE;
        memset(m_pPalette, 0xff, PALETTE_SIZE * sizeof(PALETTEENTRY));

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
    m_RowPitch *= uBytes;           /* a line of its own: for the compiler and our guess */
    m_Rect.left = 0;
    m_Rect.top = 0;
    m_Rect.right = pTga->Width;
    m_Rect.bottom = pTga->Height;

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
                    bRun = *pb & TGA_RUN;
                    uCount = (*pb & TGA_COUNT) + 1;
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
    return S_OK;
}

/* PPM: three numbers in front (width, height, the number that means full brightness), then red, green, blue of each pixel: as text (P3) or as bytes
 * (P6). # begins a remark, up to the end of its line. Becomes X8R8G8B8. uField says which number comes next: 0 width, 1 height, 2 full brightness, 3
 * to 5 red, green and blue, and then 3 again. The bytes of P6 begin behind the third. BUG (original): a remark that ends with the file, and a P6 file
 * whose last pixel is cut off, take cbData below 0 (it has no sign), and the function reads on behind the data. */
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
            UINT uNumber = 0;

            for (; cbData && !isspace(*pb); pb++, cbData--) {
                if (!isdigit(*pb))
                    return E_FAIL;
                uNumber = uNumber * 10 + (*pb - '0');
            }

            /* gathered in one variable and used from another: with only one the registers of the whole function change */
            UINT uValue = uNumber;

            switch (uField) {
            case 0:
                uWidth = uValue;
                if (0 == uWidth)
                    return E_FAIL;
                break;

            case 1:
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
                m_Rect.left = 0;
                m_Rect.top = 0;
                m_Rect.right = uWidth;
                m_Rect.bottom = uHeight;
                break;

            case 2:
                uMax = uValue;
                if (0 == uMax)
                    return E_FAIL;
                break;

            case 3:
                if (pdw >= pdwEnd)
                    return E_FAIL;
                *pdw = 0xff000000 | ((uValue * 255 / uMax) << 16);
                break;

            case 4:
                *pdw |= (uValue * 255 / uMax) << 8;
                break;

            case 5:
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

/* ---- PNG: libpng does the work */

struct d3dx_png_source {
    const BYTE *pData;
    DWORD cbData;
};

/* libpng's, for reading: the next `length` bytes of the file */
static void d3dx_png_read_fn(png_structp png_ptr, png_bytep data, png_size_t length)
{
    d3dx_png_source *src = (d3dx_png_source *) png_ptr->io_ptr;

    if (length > src->cbData)
        png_error(png_ptr, "read error");

    memcpy(data, src->pData, length);
    src->pData += length;
    src->cbData -= length;
}

/* libpng's, for errors: back to the setjmp in LoadPNG */
static void d3dx_png_error_fn(png_structp png_ptr, png_const_charp message)
{
    longjmp(png_ptr->jmpbuf, 1);
}

static void d3dx_png_warning_fn(png_structp png_ptr, png_const_charp message)
{
}

/* PNG, by libpng: 8 bits for each part of a colour. Grey becomes L8, grey with alpha A8L8, a palette P8, colours X8R8G8B8 or A8R8G8B8. The brightness
 * is corrected for a screen with a gamma of 2.2, if the file says what it was made for */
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

    /* everything to 8 bits */
    if (iBitDepth == 16)
        png_set_strip_16(png_ptr);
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
        }
    }

    if (m_Format == D3DFMT_R8G8B8 || m_Format == D3DFMT_A8R8G8B8)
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
    }

    if (iChannels != png_get_channels(png_ptr, info_ptr))
        goto LFail;

    m_Rect.left = 0;
    m_Rect.top = 0;
    m_Rect.right = dwWidth;
    m_Rect.bottom = dwHeight;
    m_RowPitch = png_get_rowbytes(png_ptr, info_ptr);

    m_pData = new BYTE[m_RowPitch * dwHeight];
    if (!m_pData)
        goto LMemory;
    m_bFreeData = TRUE;

    ppRows = new png_bytep[dwHeight];
    if (!ppRows)
        goto LMemory;

    {
        for (UINT i = 0; i < dwHeight; i++)
            ppRows[i] = (BYTE *) m_pData + m_RowPitch * i;
    }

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

        /* libpng does not change the brightness of a palette by itself */
        if (png_ptr->gamma > 1.0e-6 && png_ptr->screen_gamma > 1.0e-6) {
            double dExponent = 1.0 / (png_ptr->gamma * png_ptr->screen_gamma);

            for (i = 0; i < 256; i++)
                Table[i] = (BYTE) (pow(i * (1.0 / 255.0), dExponent) * 255.0 + 0.5);
        } else {
            for (i = 0; i < 256; i++)
                Table[i] = (BYTE) i;
        }

        m_pPalette = new PALETTEENTRY[PALETTE_SIZE];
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
        for (; i < PALETTE_SIZE; i++) {
            m_pPalette[i].peRed = 0xff;
            m_pPalette[i].peGreen = 0xff;
            m_pPalette[i].peBlue = 0xff;
            m_pPalette[i].peFlags = 0xff;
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
    delete[] ppRows;
    return hr;
}

/* The head of a .dds file, behind the four letters `DDS ` */
struct DDSHEADER {
    DWORD dwSize;
    DWORD dwFlags;
    DWORD dwHeight;             /* +08 */
    DWORD dwWidth;              /* +0c */
    DWORD dwPitch;
    DWORD dwDepth;
    DWORD dwMipMapCount;        /* +18 */
    DWORD dwReserved[11];
    struct {
        DWORD dwSize;
        DWORD dwFlags;          /* +4c */
        DWORD dwFourCC;         /* +50 */
        DWORD dwRGBBitCount;    /* +54 */
        DWORD dwRBitMask;
        DWORD dwGBitMask;       /* +5c */
        DWORD dwBBitMask;
        DWORD dwABitMask;       /* +64 */
    } ddpf;
    DWORD dwCaps;
    DWORD dwCaps2;              /* +6c */
    DWORD dwReserved2[3];
};

#define FOURCC(a, b, c, d) ((DWORD) (a) | ((DWORD) (b) << 8) | ((DWORD) (c) << 16) | ((DWORD) (d) << 24))
#define DDPF_RGB        0x40
#define DDPF_RGBA       0x41
#define DDSCAPS2_FACES  0xfc00                      /* one bit for each face of a cube */

/* DDS: one image or the six faces of a cube, each with its smaller sizes behind it. Nothing is copied: each part becomes an image of its own that
   points into the file. */
HRESULT CD3DXImage::LoadDDS(const void *pData, DWORD cbData)
{
    const BYTE *pb = (const BYTE *) pData;

    if (cbData < sizeof(DWORD))
        return E_FAIL;
    if (*(const DWORD *) pb != FOURCC('D', 'D', 'S', ' '))
        return E_FAIL;
    pb += sizeof(DWORD);
    cbData -= sizeof(DWORD);
    if (cbData < sizeof(DDSHEADER))
        return E_FAIL;

    const DDSHEADER *pdds = (const DDSHEADER *) pb;

    pb += sizeof(DDSHEADER);
    cbData -= sizeof(DDSHEADER);

    m_Rect.left = 0;
    m_Rect.top = 0;
    m_Rect.right = pdds->dwWidth;
    m_Rect.bottom = pdds->dwHeight;

    UINT uFaces, uMips;

    DWORD dwFaces = pdds->dwCaps2 & DDSCAPS2_FACES;       /* a cube has all six faces or none */

    if (dwFaces == DDSCAPS2_FACES)
        uFaces = 6;
    else if (!dwFaces)
        uFaces = 1;
    else
        return E_FAIL;

    uMips = pdds->dwMipMapCount;
    if (!uMips)
        uMips = 1;

    D3DFORMAT Format;

    /* the format by its four letters or by the console's own number; DXT2 and DXT3 have the same number, DXT4 and DXT5 too */
    if (pdds->ddpf.dwFourCC == FOURCC('D', 'X', 'T', '1') || pdds->ddpf.dwFourCC == D3DFMT_DXT1)
        Format = D3DFMT_DXT1;
    else if (pdds->ddpf.dwFourCC == FOURCC('D', 'X', 'T', '2') || pdds->ddpf.dwFourCC == D3DFMT_DXT3)
        Format = D3DFMT_DXT3;
    else if (pdds->ddpf.dwFourCC == FOURCC('D', 'X', 'T', '3') || pdds->ddpf.dwFourCC == D3DFMT_DXT3)
        Format = D3DFMT_DXT3;
    else if (pdds->ddpf.dwFourCC == FOURCC('D', 'X', 'T', '4') || pdds->ddpf.dwFourCC == D3DFMT_DXT5)
        Format = D3DFMT_DXT5;
    else if (pdds->ddpf.dwFourCC == FOURCC('D', 'X', 'T', '5') || pdds->ddpf.dwFourCC == D3DFMT_DXT5)
        Format = D3DFMT_DXT5;
    else if (pdds->ddpf.dwFlags == DDPF_RGBA && pdds->ddpf.dwRGBBitCount == 32 && pdds->ddpf.dwABitMask == 0xff000000)
        Format = D3DFMT_A8R8G8B8;
    else if (pdds->ddpf.dwFlags == DDPF_RGB && pdds->ddpf.dwRGBBitCount == 32)
        Format = D3DFMT_X8R8G8B8;
    else if (pdds->ddpf.dwFlags == DDPF_RGB && pdds->ddpf.dwRGBBitCount == 16 && pdds->ddpf.dwGBitMask == 0x07e0)
        Format = D3DFMT_R5G6B5;
    else if (pdds->ddpf.dwFlags == DDPF_RGB && pdds->ddpf.dwRGBBitCount == 16 && pdds->ddpf.dwGBitMask == 0x03e0)
        Format = D3DFMT_X1R5G5B5;
    else if (pdds->ddpf.dwFlags == DDPF_RGBA && pdds->ddpf.dwRGBBitCount == 16 && pdds->ddpf.dwABitMask == 0x8000)
        Format = D3DFMT_A1R5G5B5;
    else if (pdds->ddpf.dwFlags == DDPF_RGBA && pdds->ddpf.dwRGBBitCount == 16 && pdds->ddpf.dwABitMask == 0xf000)
        Format = D3DFMT_A4R4G4B4;
    else
        return E_FAIL;

    CD3DXImage *pFace, *pMip;

    for (UINT uFace = 0; uFace < uFaces; uFace++) {
        RECT Rect = m_Rect;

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

            UINT uPitch, cbMip;

            switch (Format) {
            case D3DFMT_A1R5G5B5:
            case D3DFMT_X1R5G5B5:
            case D3DFMT_A4R4G4B4:
            case D3DFMT_R5G6B5:
                uPitch = Rect.right * 2;
                cbMip = Rect.bottom * uPitch;
                break;

            case D3DFMT_A8R8G8B8:
            case D3DFMT_X8R8G8B8:
                uPitch = Rect.right * 4;
                cbMip = Rect.bottom * uPitch;
                break;

            case D3DFMT_DXT1:
                uPitch = ((Rect.right + 3) >> 2) * 8;
                cbMip = ((Rect.bottom + 3) >> 2) * uPitch;
                break;

            case D3DFMT_DXT3:
            case D3DFMT_DXT5:
                uPitch = ((Rect.right + 3) >> 2) * 16;
                cbMip = ((Rect.bottom + 3) >> 2) * uPitch;
                break;
            }

            pMip->m_Format = Format;
            pMip->m_pData = (void *) pb;
            pMip->m_RowPitch = uPitch;
            pMip->m_Rect = Rect;
            pMip->m_pPalette = NULL;
            pMip->m_bFreeData = FALSE;
            pMip->m_bFreePalette = FALSE;

            if (cbData < cbMip)
                return E_FAIL;
            pb += cbMip;
            cbData -= cbMip;

            Rect.right = Rect.right == 1 ? 1 : Rect.right >> 1;
            Rect.bottom = Rect.bottom == 1 ? 1 : Rect.bottom >> 1;
        }
    }
    return S_OK;
}

/* BMP: 14 bytes in front (BITMAPFILEHEADER), then the same as LoadDIB takes. bfOffBits, which says where the pixels begin, is not looked at: they
   must stand right behind the palette */
HRESULT CD3DXImage::LoadBMP(const void *pData, DWORD cbData)
{
    const BITMAPFILEHEADER *pbfh = (const BITMAPFILEHEADER *) pData;

    if (cbData >= sizeof(BITMAPFILEHEADER) && pbfh->bfType == BMP_MAGIC && pbfh->bfSize <= cbData)
        return LoadDIB(pbfh + 1, cbData - sizeof(BITMAPFILEHEADER));

    return E_FAIL;
}

/* Tries one kind of file after the other until one fits. pInfo may be NULL; else it gets the size, the format and the number of levels.
   D3DXERR_INVALIDDATA if none fits */
HRESULT CD3DXImage::Load(const void *pData, DWORD cbData, D3DXIMAGE_INFO *pInfo)
{
    HRESULT hr;
    int i;

    for (i = 0; i < D3DXIFF_COUNT; i++) {
        switch (i) {
        case D3DXIFF_BMP: hr = LoadBMP(pData, cbData); break;
        case D3DXIFF_PPM: hr = LoadPPM(pData, cbData); break;
        case D3DXIFF_DDS: hr = LoadDDS(pData, cbData); break;
        case D3DXIFF_JPG: hr = LoadJPG(pData, cbData); break;
        case D3DXIFF_PNG: hr = LoadPNG(pData, cbData); break;
        case D3DXIFF_TGA: hr = LoadTGA(pData, cbData); break;
        case D3DXIFF_DIB: hr = LoadDIB(pData, cbData); break;
        }

        if (SUCCEEDED(hr))
            break;

        /* throw away what the wrong function left behind */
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

    if (i == D3DXIFF_COUNT)
        return D3DXERR_INVALIDDATA;

    if (pInfo) {
        memset(pInfo, 0, sizeof(D3DXIMAGE_INFO));
        pInfo->Width = m_Rect.right;
        pInfo->Height = m_Rect.bottom;
        pInfo->Depth = 1;
        pInfo->MipLevels = 1;
        pInfo->Format = m_Format;

        for (CD3DXImage **pp = &m_pNextMip; *pp; pp = &(*pp)->m_pNextMip)
            pInfo->MipLevels++;
    }
    return S_OK;
}
