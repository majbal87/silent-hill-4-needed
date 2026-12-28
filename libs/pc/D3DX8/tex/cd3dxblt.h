/* cd3dxblt.h: copies an image into another one: into another format, and larger or smaller if it must be. The functions of D3DX that load a surface, a volume or a texture end here.
 * For the PC; after libs/xbox/D3DX8/tex/cd3dxblt.h, which this project wrote from the Xbox program. The names of the class and its functions are those of d3dx8.lib. The names of the members are ours. */
#ifndef CD3DXBLT_H
#define CD3DXBLT_H

#include "cd3dxcodec.h"

#define D3DX_FILTER_ALL         0x000fffff      /* all bits that d3dx8tex.h of the SDK gives a meaning (the name is ours) */

class CD3DXBlt {
public:
    CD3DXCodec *m_pSrc;         /* +0: these two live only during Blt */
    CD3DXCodec *m_pDst;         /* +4 */
    DWORD       m_Filter;       /* +8: D3DX_FILTER_ of the SDK: one kind in the low 8 bits, and flags (MIRROR_, DITHER) */

    CD3DXBlt();
    ~CD3DXBlt();

    HRESULT Blt(D3DX_BLT *pDst, D3DX_BLT *pSrc, DWORD dwFilter);

protected:
    /* Blt tries them in the order Same, Copy, None, Point, Box2D, Box3D, Linear2D, Linear3D, Triangle2D, Triangle3D; each returns E_FAIL if it is not its case. (BltSame calls BltSame_DXTn) */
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

    /* Half the size without the codecs, for two images of the same simple format. BltBox2D calls them; E_NOTIMPL sends it back to the general way */
    HRESULT BltBox2D_R8G8B8();
    HRESULT BltBox2D_A8R8G8B8();
    HRESULT BltBox2D_X8R8G8B8();
    HRESULT BltBox2D_R5G6B5();
    HRESULT BltBox2D_X1R5G5B5();
    HRESULT BltBox2D_A1R5G5B5();
    HRESULT BltBox2D_A4R4G4B4();
    HRESULT BltBox2D_R3G3B2();
    HRESULT BltBox2D_A8();
    HRESULT BltBox2D_A8R3G3B2();
    HRESULT BltBox2D_X4R4G4B4();
    HRESULT BltBox2D_A8P8();
    HRESULT BltBox2D_P8();
    HRESULT BltBox2D_A8L8();
    HRESULT BltBox2D_A4L4();
};

#endif
