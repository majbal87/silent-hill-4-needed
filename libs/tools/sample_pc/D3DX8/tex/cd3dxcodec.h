/* cd3dxcodec.h: one side of a copy, and the class that reads and writes one picture format. For the PC; after libs/xbox/D3DX8/tex/cd3dxcodec.h, which this project wrote from the Xbox program.
 * The names of the classes and functions are those of d3dx8.lib. The names of the members are ours; where they lie was read off the library's code. Types of Direct3D come from the DirectX 8.1 SDK. */
#ifndef CD3DXCODEC_H
#define CD3DXCODEC_H

#include <windows.h>
#include <d3dx8.h>

/* One side of a copy: a picture in memory and the part of it that is meant */
struct D3DX_BLT {
    void       *pData;          /* +00 */
    D3DFORMAT   Format;         /* +04 */
    UINT        RowPitch;       /* +08 */
    UINT        SlicePitch;     /* +0c */
    D3DBOX      Whole;          /* +10: the whole picture; DXT looks whether it is smaller than a block */
    D3DBOX      Box;            /* +28 */
    BOOL        bDither;        /* +40 */
    DWORD       ColorKey;       /* +44: this colour becomes clear; 0: none */
    const PALETTEENTRY *pPalette;       /* +48 */
};

enum { CODEC_RGB = 1, CODEC_P = 2, CODEC_BUMP = 3 };    /* what the numbers of a point mean (names ours) */

class CD3DXCodec {
public:
    D3DFORMAT    m_Format;          /* +0004 */
    int          m_Type;            /* +0008 */
    BOOL         m_bLinear;         /* +000c: each point has its own bytes (not so with DXT and YUV) */
    BOOL         m_bColorKey;       /* +0010 */
    BOOL         m_bPalette;        /* +0014 */
    BYTE        *m_pData;           /* +0018 */
    D3DXCOLOR    m_ColorKey;        /* +001c */
    const float *m_pfDither;        /* +002c */
    D3DXCOLOR    m_Palette[256];    /* +0030 */
    D3DBOX       m_Box;             /* +1030 */
    DWORD        m_unknown_1048[2]; /* +1048: two numbers that the Xbox's class does not have; the constructor sets them to 0 */
    UINT         m_RowPitch;        /* +1050 */
    UINT         m_SlicePitch;      /* +1054 */
    UINT         m_Width;           /* +1058 */
    UINT         m_Height;          /* +105c */
    UINT         m_Depth;           /* +1060 */
    UINT         m_RowBytes;        /* +1064 */
    UINT         m_PointBytes;      /* +1068 */

    static CD3DXCodec *Create(D3DX_BLT *pBlt);     /* the codec for the format of pBlt; NULL if there is none or no memory */
    HRESULT ConvertFrom(CD3DXCodec *pSrc);          /* makes this one ready to take colours from that one, if their kinds go together */

    virtual ~CD3DXCodec() {}
    virtual void Decode(UINT y, UINT z, D3DXCOLOR *pColor) {}
    virtual void Encode(UINT y, UINT z, D3DXCOLOR *pColor) {}

protected:
    CD3DXCodec(D3DX_BLT *pBlt, UINT uBits, DWORD dwType);
    void ColorKey(D3DXCOLOR *pColor);
};

#endif
