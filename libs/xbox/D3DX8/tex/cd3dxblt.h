/* cd3dxblt.h: copies an image into another one: into another format, and bigger or smaller if it must be. Use: a D3DX_BLT for each side
 * (cd3dxcodec.h), then CD3DXBlt::Blt with a filter. All colours in between are four floats from 0 to 1 (D3DXCOLOR; for bump maps from -1); the
 * codecs of cd3dxcodec.cpp turn rows of each format into them and back.
 * The names of the class and its functions, TF_Row and TF_SetupTriangle, LF_SetupLinear are those of the PC kit's d3dx8.lib (cd3dxblt.obj). The names
 * of the members are ours; where they lie was read off the program. */
#ifndef CD3DXBLT_H
#define CD3DXBLT_H

#include "cd3dxcodec.h"

/* How the pixels of the new image are made from the old ones, as in the PC kit's d3dx8tex.h; the lowest 16 bits hold one of the five ways */
#define D3DX_FILTER_NONE        1               /* cut off, or fill up with clear black */
#define D3DX_FILTER_POINT       2               /* the nearest pixel */
#define D3DX_FILTER_LINEAR      3               /* between the 2 x 2 (x 2) nearest */
#define D3DX_FILTER_TRIANGLE    4               /* every old pixel goes into every new one that it touches */
#define D3DX_FILTER_BOX         5               /* the mean of 2 x 2 (x 2); only for exactly half the size */
#define D3DX_FILTER_MIRROR_U    0x00010000      /* without these three the filter goes on at the other side of the image (wraps); with them the pixel
                                                   at the edge is repeated */
#define D3DX_FILTER_MIRROR_V    0x00020000
#define D3DX_FILTER_MIRROR_W    0x00040000
#define D3DX_FILTER_DITHER      0x00080000      /* spread the rounding with a pattern of 4 x 4 pixels */
#define D3DX_FILTER_ALL         0x000fffff
#define D3DX_FILTER_WAY         0x000000ff      /* the byte that the functions look at for one of the five (name ours) */

#define D3DERR_INVALIDCALL      ((HRESULT) 0x8876086c)

class CD3DXBlt {
public:
    CD3DXCodec *m_pSrc;         /* +0: only while Blt runs, like the next one */
    CD3DXCodec *m_pDst;         /* +4 */
    DWORD       m_Filter;       /* +8: D3DX_FILTER_... */

    CD3DXBlt();
    ~CD3DXBlt();

    HRESULT Blt(D3DX_BLT *pDst, D3DX_BLT *pSrc, DWORD dwFilter);

protected:
    /* Blt asks one after the other; each says E_FAIL if it is not its case */
    HRESULT BltSame();
    HRESULT BltSame_DXTn();
    HRESULT BltCopy();
    HRESULT BltNone();
    HRESULT BltPoint();
    HRESULT BltBox2D();
    HRESULT BltBox3D();
    HRESULT BltLinear2D();
    HRESULT BltLinear3D();
    HRESULT BltTriangle2D();
    HRESULT BltTriangle3D();

    /* half the size, straight from pixel to pixel */
    HRESULT BltBox2D_A8R8G8B8();
    HRESULT BltBox2D_X8R8G8B8();
    HRESULT BltBox2D_R5G6B5();
    HRESULT BltBox2D_X1R5G5B5();
    HRESULT BltBox2D_A1R5G5B5();
    HRESULT BltBox2D_A4R4G4B4();
    HRESULT BltBox2D_A8();
    HRESULT BltBox2D_A8L8();
};

#endif
