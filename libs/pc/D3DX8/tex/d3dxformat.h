/* d3dxformat.h: what D3DX knows about image formats (the table is in d3dx8tex.cpp). The names of the structure and the functions are those of d3dx8.lib, the names of the members are ours. */
#ifndef D3DXFORMAT_H
#define D3DXFORMAT_H

#include "cd3dxcodec.h"         /* the four formats that only D3DX has */

/* What the numbers of a pixel mean (names ours): colours, a place in a palette, a brightness, the slope of a surface for bump mapping, or a depth */
enum { KIND_RGB, KIND_PALETTE, KIND_LUMINANCE, KIND_BUMP, KIND_DEPTH };

typedef struct _D3DXFORMAT_INFO {
    D3DFORMAT Format;
    int       Kind;
    UINT      Bits;             /* of one pixel */
    union {
        struct {
            UINT LuminanceBits; /* beside a bump map's two directions; 1 and 2 with a few others, where we do not know what it says */
            UINT AlphaBits;
            UINT RedBits;
            UINT GreenBits;
            UINT BlueBits;
        };
        UINT  ChannelBits[5];   /* the same five, one after the other */
    };
    BOOL      bCandidate;       /* D3DXFindClosestDeviceFormat may choose it for another format; FALSE: only if this very format was asked for */
} D3DXFORMAT_INFO;

/* Never NULL: a format that is not in the table gives an entry whose Format is D3DFMT_UNKNOWN */
const D3DXFORMAT_INFO *D3DXGetFormatInfo(D3DFORMAT Format);
D3DFORMAT D3DXFindClosestFormat(const D3DFORMAT *pFormats, const PALETTEENTRY *pPalette, const D3DXFORMAT_INFO *pInfo);
D3DFORMAT D3DXFindClosestExternalFormat(D3DFORMAT Format);

#endif
