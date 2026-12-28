/* cd3dxcodec.h: one small class for each image format. Decode turns a row of an image into colours of four floats, Encode turns them back. So any format can become any other, and most of CD3DXBlt need not
 * know which formats there are. CD3DXCodec::Create chooses the class; y and z of Decode and Encode count from the corner of the box that D3DX_BLT gives. For the PC; after libs/xbox/D3DX8/tex/cd3dxcodec.h,
 * which this project wrote from the Xbox program. The PC knows more formats, looks after images with signed numbers (bump maps) and keeps DXT blocks otherwise.
 * The names of the classes and functions are those of d3dx8.lib (cd3dxcodec.obj). The names of the members are ours; where they lie was read off the library's code. Types of Direct3D come from the
 * DirectX 8.1 SDK. */
#ifndef CD3DXCODEC_H
#define CD3DXCODEC_H

#include <windows.h>
#include <d3dx8.h>

/* One side of a copy: an image in memory and the part of it that is meant. CD3DXLockSurface and CD3DXLockVolume fill it for surfaces and volumes */
struct D3DX_BLT {
    void       *pData;          /* +00 */
    D3DFORMAT   Format;         /* +04 */
    UINT        RowPitch;       /* +08: bytes from one row to the next (DXT: to the next row of blocks) */
    UINT        SlicePitch;     /* +0c: bytes from one slice of a volume to the next */
    D3DBOX      Whole;          /* +10: the whole image; DXT looks whether it is smaller than a block */
    D3DBOX      Box;            /* +28: the part that is meant */
    BOOL        bDither;        /* +40: add a pattern when colours are cut down to fewer bits, so that no bands show */
    DWORD       ColorKey;       /* +44: this colour becomes clear; 0: none */
    const PALETTEENTRY *pPalette;       /* +48 */
};

/* Formats that only D3DX knows: 16 bits for each number, as PNG files have them. The names of the classes are the library's; that these four numbers are written as characters is our reading */
#define D3DFMT_D3DX_L16             ((D3DFORMAT) MAKEFOURCC(' ', 'L', '1', '6'))
#define D3DFMT_D3DX_A16L16          ((D3DFORMAT) MAKEFOURCC('A', 'L', '1', '6'))
#define D3DFMT_D3DX_R16G16B16       ((D3DFORMAT) MAKEFOURCC(' ', 'R', '1', '6'))
#define D3DFMT_D3DX_A16R16G16B16    ((D3DFORMAT) MAKEFOURCC('A', 'R', '1', '6'))

/* What the numbers of a colour mean (names ours) */
enum {
    CODEC_RGB = 1,              /* all from 0 to 1 */
    CODEC_BUMP = 2,             /* r, g and b with a sign, from -1 to 1; a from 0 to 1 */
    CODEC_SIGNED = 3            /* all four with a sign */
};

class CD3DXCodec {
public:
    D3DFORMAT    m_Format;          /* +0004 */
    DWORD        m_Type;            /* +0008: CODEC_RGB, CODEC_BUMP or CODEC_SIGNED */
    BOOL         m_bLinear;         /* +000c: each pixel has its own bytes (not so with DXT and YUV) */
    BOOL         m_bColorKey;       /* +0010: there is a key: Decode makes this colour clear */
    BOOL         m_bPalette;        /* +0014 */
    BYTE        *m_pData;           /* +0018: if m_bLinear: the first pixel of the box; else the whole image */
    D3DXCOLOR    m_ColorKey;        /* +001c */
    const float *m_pfDither;        /* +002c: the pattern: 4 rows of 8 numbers */
    D3DXCOLOR    m_Palette[256];    /* +0030 */
    D3DBOX       m_Box;             /* +1030: the part that is meant; if m_bLinear it begins at 0, 0, 0 */
    DWORD        m_SrcType;         /* +1048: what kind of colours Encode gets, if they are of another kind than ours; 0: they are of our kind */
    D3DXCOLOR   *m_pConverted;      /* +104c: a row, where Convert puts such colours as ours */
    UINT         m_RowPitch;        /* +1050 */
    UINT         m_SlicePitch;      /* +1054 */
    UINT         m_Width;           /* +1058: of the box */
    UINT         m_Height;          /* +105c */
    UINT         m_Depth;           /* +1060 */
    UINT         m_RowBytes;        /* +1064: bytes of a row of the box, without what lies up to the next one */
    UINT         m_PixelBytes;      /* +1068: 0 for DXT and YUV */

    static CD3DXCodec *Create(D3DX_BLT *pBlt);      /* the codec for the format of pBlt; NULL if there is none or no memory */
    HRESULT ConvertFrom(CD3DXCodec *pSrc);          /* makes this one ready to take colours that pSrc decoded */

    virtual ~CD3DXCodec();
    virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor);
    virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor);

protected:
    CD3DXCodec(D3DX_BLT *pBlt, UINT uBits, DWORD dwType);

    virtual void QuantizeColorKey();                /* makes the key what a pixel of that colour looks like when it has gone through the format */
    void ColorKey(D3DXCOLOR *pColor);               /* makes the pixels of a decoded row clear that have the colour of the key */
    D3DXCOLOR *Convert(D3DXCOLOR *pColor);          /* gives a row in the numbers that m_Type wants (m_pConverted) */
};

/* The formats in which each pixel has its own bytes: a class for each that only differs in Decode and Encode. The name says the bits from the highest to the lowest: in A1R5G5B5 blue has the lowest five */
#define CODEC(name, bits, type)                                                             \
    class CD3DXCodec_##name : public CD3DXCodec {                                           \
    public:                                                                                 \
        CD3DXCodec_##name(D3DX_BLT *pBlt) : CD3DXCodec(pBlt, bits, type) {}                 \
        virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor);                             \
        virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor);                             \
    };

CODEC(R8G8B8,           24, CODEC_RGB)
CODEC(A8R8G8B8,         32, CODEC_RGB)
CODEC(X8R8G8B8,         32, CODEC_RGB)
CODEC(R5G6B5,           16, CODEC_RGB)
CODEC(X1R5G5B5,         16, CODEC_RGB)
CODEC(A1R5G5B5,         16, CODEC_RGB)
CODEC(A4R4G4B4,         16, CODEC_RGB)
CODEC(R3G3B2,            8, CODEC_RGB)
CODEC(A8,                8, CODEC_RGB)
CODEC(A8R3G3B2,         16, CODEC_RGB)
CODEC(X4R4G4B4,         16, CODEC_RGB)
CODEC(A2B10G10R10,      32, CODEC_RGB)
CODEC(G16R16,           32, CODEC_RGB)
CODEC(A8P8,             16, CODEC_RGB)
CODEC(P8,                8, CODEC_RGB)
CODEC(L8,                8, CODEC_RGB)
CODEC(A8L8,             16, CODEC_RGB)
CODEC(A4L4,              8, CODEC_RGB)
CODEC(V8U8,             16, CODEC_BUMP)
CODEC(L6V5U5,           16, CODEC_BUMP)
CODEC(X8L8V8U8,         32, CODEC_BUMP)
CODEC(Q8W8V8U8,         32, CODEC_SIGNED)
CODEC(V16U16,           32, CODEC_BUMP)
CODEC(W11V11U10,        32, CODEC_BUMP)
CODEC(A2W10V10U10,      32, CODEC_BUMP)
CODEC(D16_LOCKABLE,     16, CODEC_RGB)
CODEC(D3DX_L16,         16, CODEC_RGB)
CODEC(D3DX_A16L16,      32, CODEC_RGB)
CODEC(D3DX_R16G16B16,   48, CODEC_RGB)
CODEC(D3DX_A16R16G16B16, 64, CODEC_RGB)

/* YUY2 and UYVY: two pixels share their colour, so a pixel has no bytes of its own. The codec keeps the last row as colours: Fetch fills it, Commit writes it back. */
class CD3DXCodecYUV : public CD3DXCodec {
public:
    D3DXCOLOR   *m_pCache;          /* +106c */
    D3DBOX       m_CacheBox;        /* +1070: the part of the image that is in it; Left and Right even */
    UINT         m_CacheWidth;      /* +1088 */
    BOOL         m_bDirty;          /* +108c: not written back yet */
    BOOL         m_bCacheOK;        /* +1090: there was memory for it */
    UINT         m_uShiftY;         /* +1094: where the brightness stands in the 16 bits of a pixel */
    UINT         m_uShiftUV;        /* +1098: and where the colour stands */

    CD3DXCodecYUV(D3DX_BLT *pBlt);
    virtual ~CD3DXCodecYUV();

    HRESULT Commit();
    HRESULT Fetch(UINT y, UINT z, BOOL bRead);

    virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor);
    virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor);

protected:
    virtual void QuantizeColorKey();
};

class CD3DXCodec_UYVY : public CD3DXCodecYUV { public: CD3DXCodec_UYVY(D3DX_BLT *pBlt) : CD3DXCodecYUV(pBlt) {} };
class CD3DXCodec_YUY2 : public CD3DXCodecYUV { public: CD3DXCodec_YUY2(D3DX_BLT *pBlt) : CD3DXCodecYUV(pBlt) {} };

/* DXT: blocks of 4 by 4 pixels. Reading keeps one row of blocks as colours. For writing, each row of blocks collects its pixels in a piece of memory of its own until all four rows are there; only then
 * is it turned into blocks, so nothing is made into a block twice */
typedef HRESULT (*DXTDECODE)(D3DXCOLOR *pColor, const BYTE *pBlock);
typedef HRESULT (*DXTENCODE)(BYTE *pBlock, const D3DXCOLOR *pColor);

class CD3DXCodecDXT : public CD3DXCodec {
public:
    struct ROW {                    /* a row of blocks that is being written */
        DWORD      dwDone;          /* a bit for each of its four rows of pixels: it is there */
        D3DXCOLOR *pColor;          /* 16 colours for each block; NULL: not begun, or finished */
    };

    float        m_fAlphaMax;       /* +106c: the greatest number that alpha has in the block, and 1 divided by it */
    float        m_fAlphaScale;     /* +1070 */
    BOOL         m_bSmall;          /* +1074: the whole image is narrower or lower than a block, so its pixels are repeated in the block */
    UINT         m_uMaskX;          /* +1078: which column of the block is meant: x & mask */
    UINT         m_uMaskY;          /* +107c: which row of the block is meant: y & mask */
    UINT         m_uBlock;          /* +1080: bytes of a block */
    DXTDECODE    m_pfnDecode;       /* +1084 */
    DXTENCODE    m_pfnEncode;       /* +1088 */
    D3DBOX       m_BlockBox;        /* +108c: the box, wider: its sides on borders of blocks */
    UINT         m_uBlocksX;        /* +10a4: how many blocks that is */
    UINT         m_uBlocksY;        /* +10a8 */
    UINT         m_uBlocksZ;        /* +10ac */
    UINT         m_uReadY;          /* +10b0: the row of blocks that is in m_pRead, by its first row of pixels; -1: none */
    UINT         m_uReadZ;          /* +10b4 */
    D3DXCOLOR   *m_pRead;           /* +10b8: that row, decoded: 16 colours for each block */
    UINT         m_cRows;           /* +10bc: how many rows of blocks are being written */
    ROW         *m_pRows;           /* +10c0: all rows of blocks */

    CD3DXCodecDXT(D3DX_BLT *pBlt);
    virtual ~CD3DXCodecDXT();

    virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor);
    virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor);

protected:
    virtual void QuantizeColorKey();
};

class CD3DXCodec_DXT1 : public CD3DXCodecDXT { public: CD3DXCodec_DXT1(D3DX_BLT *pBlt) : CD3DXCodecDXT(pBlt) {} };
class CD3DXCodec_DXT2 : public CD3DXCodecDXT { public: CD3DXCodec_DXT2(D3DX_BLT *pBlt) : CD3DXCodecDXT(pBlt) {} };
class CD3DXCodec_DXT3 : public CD3DXCodecDXT { public: CD3DXCodec_DXT3(D3DX_BLT *pBlt) : CD3DXCodecDXT(pBlt) {} };
class CD3DXCodec_DXT4 : public CD3DXCodecDXT { public: CD3DXCodec_DXT4(D3DX_BLT *pBlt) : CD3DXCodecDXT(pBlt) {} };
class CD3DXCodec_DXT5 : public CD3DXCodecDXT { public: CD3DXCodec_DXT5(D3DX_BLT *pBlt) : CD3DXCodecDXT(pBlt) {} };

#endif
