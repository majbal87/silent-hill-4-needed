/* cd3dxcodec.h: one small class for each image format. Decode turns a row of the image into colours of four floats, Encode turns them back.
 * The names of the classes and their functions are those of the PC kit's d3dx8.lib (cd3dxcodec.obj). The names of the members are ours; where they
 * lie was read off the program.
 * A row is asked for by y and z, counted from the box of the D3DX_BLT. Most formats have a fixed number of bytes for each pixel and need no more than
 * Decode and Encode. Where pixels share bytes (YUV and DXT) the codec keeps the last rows as colours and writes them back when another one is asked
 * for, or when it is deleted: so an image is complete only after the delete. */
#ifndef CD3DXCODEC_H
#define CD3DXCODEC_H

#include "cd3dximage.h"
#include "d3dxcolor.h"

struct D3DBOX { UINT Left, Top, Right, Bottom, Front, Back; };

/* One side of a copy: an image in memory and the part of it that is meant */
struct D3DX_BLT {
    void       *pData;          /* +00 */
    D3DFORMAT   Format;         /* +04 */
    UINT        RowPitch;       /* +08 */
    UINT        SlicePitch;     /* +0c */
    D3DBOX      Whole;          /* +10: the whole image; only DXT looks at it, whether it is 1 or 2 pixels wide or high */
    D3DBOX      Box;            /* +28 */
    BOOL        bDither;        /* +40 */
    DWORD       ColorKey;       /* +44: this colour becomes clear; 0: none */
    const PALETTEENTRY *pPalette;       /* +48 */
};

enum { CODEC_RGB = 1, CODEC_P = 2, CODEC_BUMP = 3 };    /* what the numbers of a pixel mean (names ours) */

class CD3DXCodec {
public:
    D3DFORMAT    m_Format;          /* +0004 */
    int          m_Type;            /* +0008: CODEC_...; CODEC_P becomes CODEC_RGB in the constructor */
    BOOL         m_bLinear;         /* +000c: each pixel has its own bytes (not so with DXT and YUV) */
    BOOL         m_bColorKey;       /* +0010: m_ColorKey counts */
    BOOL         m_bPalette;        /* +0014 */
    BYTE        *m_pData;           /* +0018: with m_bLinear the first pixel of the box, else of the whole image */
    D3DXCOLOR    m_ColorKey;        /* +001c */
    const float *m_pfDither;        /* +002c: 4 rows of 8: what is added before a colour is cut down */
    D3DXCOLOR    m_Palette[256];    /* +0030 */
    D3DBOX       m_Box;             /* +1030 */
    UINT         m_RowPitch;        /* +1048 */
    UINT         m_SlicePitch;      /* +104c */
    UINT         m_Width;           /* +1050: of the box, like the next two */
    UINT         m_Height;          /* +1054 */
    UINT         m_Depth;           /* +1058 */
    UINT         m_RowBytes;        /* +105c */
    UINT         m_PointBytes;      /* +1060 */

    static CD3DXCodec *Create(D3DX_BLT *pBlt);     /* the codec for the format of pBlt; NULL if there is none or no memory */

    virtual ~CD3DXCodec() {}
    virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor) {}
    virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor) {}

protected:
    CD3DXCodec(D3DX_BLT *pBlt, UINT uBits, DWORD dwType);
    void ColorKey(D3DXCOLOR *pColor);               /* makes the pixels of a row that have the colour key clear black */
};

#define CODEC(name, bits, type)                                                             \
    class CD3DXCodec_##name : public CD3DXCodec {                                           \
    public:                                                                                 \
        CD3DXCodec_##name(D3DX_BLT *pBlt);                                                  \
        virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor);                             \
        virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor);                             \
    };                                                                                      \
    inline CD3DXCodec_##name::CD3DXCodec_##name(D3DX_BLT *pBlt) : CD3DXCodec(pBlt, bits, type) {}

CODEC(R8G8B8,   24, CODEC_RGB)
CODEC(A8R8G8B8, 32, CODEC_RGB)
CODEC(X8R8G8B8, 32, CODEC_RGB)
CODEC(R5G6B5,   16, CODEC_RGB)
CODEC(X1R5G5B5, 16, CODEC_RGB)
CODEC(A1R5G5B5, 16, CODEC_RGB)
CODEC(A4R4G4B4, 16, CODEC_RGB)
CODEC(A8,        8, CODEC_RGB)
CODEC(P8,        8, CODEC_P)
CODEC(L8,        8, CODEC_RGB)

CODEC(A8L8,     16, CODEC_RGB)

/* The formats for bump maps: numbers with a sign. Their Decode stands in the class itself (the program has these four in front of everything else of
 * the file); it asks for no colour key. */
#define CODEC_SIGNED(name, bits, type)                                                      \
    class CD3DXCodec_##name : public CD3DXCodec {                                           \
    public:                                                                                 \
        CD3DXCodec_##name(D3DX_BLT *pBlt) : CD3DXCodec(pBlt, bits, CODEC_BUMP) {}           \
        virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor);                             \
        virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor)                              \
        {                                                                                   \
            const type *p = (const type *) (m_pData + y * m_RowPitch + z * m_SlicePitch);   \
            const type *pEnd = p + m_Width;                                                 \
                                                                                            \
            while (p < pEnd) {

#define CODEC_SIGNED_END                                                                    \
                p++;                                                                        \
                pColor++;                                                                   \
            }                                                                               \
        }                                                                                   \
    };

CODEC_SIGNED(V8U8, 16, WORD)
                pColor->r = (signed char) (*p     ) * (1.0f / 128.0f);
                pColor->g = (signed char) (*p >> 8) * (1.0f / 128.0f);
                pColor->b = 0.0f;
                pColor->a = 1.0f;
CODEC_SIGNED_END

CODEC_SIGNED(L6V5U5, 16, WORD)
                signed char u = (signed char) *p, v = (signed char) (*p >> 5);

                u <<= 3; u >>= 3;           /* the highest of the five bits is the sign */
                v <<= 3; v >>= 3;
                pColor->r = u * (1.0f / 16.0f);
                pColor->g = v * (1.0f / 16.0f);
                pColor->b = 0.0f;
                pColor->a = (*p >> 10) * (1.0f / 63.0f);
CODEC_SIGNED_END

CODEC_SIGNED(Q8W8V8U8, 32, DWORD)
                pColor->r = ((const signed char *) p)[0] * (1.0f / 128.0f);
                pColor->g = ((const signed char *) p)[1] * (1.0f / 128.0f);
                pColor->b = ((const signed char *) p)[2] * (1.0f / 128.0f);
                pColor->a = ((const signed char *) p)[3] * (1.0f / 128.0f);
CODEC_SIGNED_END

CODEC_SIGNED(V16U16, 32, DWORD)
                pColor->r = (short) (*p      ) * (1.0f / 32768.0f);
                pColor->g = (short) (*p >> 16) * (1.0f / 32768.0f);
                pColor->b = 0.0f;
                pColor->a = 1.0f;
CODEC_SIGNED_END

/* YUY2 and UYVY: two pixels share their colour, so a pixel has no bytes of its own. The codec keeps the last row as colours: Fetch fills it, Commit
   writes it back. */
class CD3DXCodecYUV : public CD3DXCodec {
public:
    D3DXCOLOR   *m_pCache;          /* +1064 */
    D3DBOX       m_CacheBox;        /* +1068: the part of the image that is in it; Left and Right even */
    UINT         m_CacheWidth;      /* +1080 */
    BOOL         m_bDirty;          /* +1084: not written back yet */
    BOOL         m_bCacheOK;        /* +1088: there was memory for it */
    UINT         m_uShiftY;         /* +108c: how far up the brightness (Y) stands in the 16 bits of a pixel */
    UINT         m_uShiftUV;        /* +1090: the same for the byte of U (left pixel) or V (right one) */

    CD3DXCodecYUV(D3DX_BLT *pBlt);
    virtual ~CD3DXCodecYUV() { Commit(); delete[] m_pCache; }

    HRESULT Commit();
    HRESULT Fetch(UINT y, UINT z, BOOL bRead);

    virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor);
    virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor);
};

class CD3DXCodec_UYVY : public CD3DXCodecYUV { public: CD3DXCodec_UYVY(D3DX_BLT *pBlt) : CD3DXCodecYUV(pBlt) {} };
class CD3DXCodec_YUY2 : public CD3DXCodecYUV { public: CD3DXCodec_YUY2(D3DX_BLT *pBlt) : CD3DXCodecYUV(pBlt) {} };

/* DXT: blocks of 4 by 4 pixels. The codec keeps four rows as colours */
class CD3DXCodecDXT : public CD3DXCodec {
public:
    D3DXCOLOR   *m_pCache[4];       /* +1064: a row each */
    D3DBOX       m_CacheBox;        /* +1074: the part of the image that is in them; Left, Right and Top on borders of blocks */
    UINT         m_CacheWidth;      /* +108c */
    BOOL         m_bDirty;          /* +1090: not written back yet */
    BOOL         m_bCacheOK;        /* +1094: there was memory for them */
    BOOL         m_bSmall;          /* +1098: the whole image is only 1 or 2 pixels wide or high, so its pixels are repeated in the block */
    UINT         m_uMaskX;          /* +109c: with m_bSmall: which of the four columns (rows) of the block a pixel is taken from */
    UINT         m_uMaskY;          /* +10a0 */
    UINT         m_uLastTop;        /* +10a4: the lowest row of blocks that was asked for so far */

    CD3DXCodecDXT(D3DX_BLT *pBlt);
    virtual ~CD3DXCodecDXT()
    {
        Commit();
        for (UINT i = 0; i < 4; i++)
            delete[] m_pCache[i];
    }

    HRESULT Commit();
    HRESULT Fetch(UINT y, UINT z, BOOL bRead);

    virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor);
    virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor);
};

class CD3DXCodec_DXT1 : public CD3DXCodecDXT { public: CD3DXCodec_DXT1(D3DX_BLT *pBlt) : CD3DXCodecDXT(pBlt) {} };
class CD3DXCodec_DXT3 : public CD3DXCodecDXT { public: CD3DXCodec_DXT3(D3DX_BLT *pBlt) : CD3DXCodecDXT(pBlt) {} };
class CD3DXCodec_DXT5 : public CD3DXCodecDXT { public: CD3DXCodec_DXT5(D3DX_BLT *pBlt) : CD3DXCodecDXT(pBlt) {} };

#endif
