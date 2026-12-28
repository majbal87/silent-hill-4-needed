/* cd3dxblt.h: copies a picture into another one: into another format, and bigger or smaller if it must be. For the PC; after libs/xbox/D3DX8/tex/cd3dxblt.h, which this project wrote from the
 * Xbox program. The names of the class and its functions are those of d3dx8.lib. The names of the members are ours. */
#ifndef CD3DXBLT_H
#define CD3DXBLT_H

#include "cd3dxcodec.h"

#define D3DX_FILTER_ALL         0x000fffff      /* all bits that d3dx8tex.h of the SDK gives a meaning (the name is ours) */

class CD3DXBlt {
public:
    CD3DXCodec *m_pSrc;         /* +0 */
    CD3DXCodec *m_pDst;         /* +4 */
    DWORD       m_Filter;       /* +8 */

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

    /* half the size, straight from point to point */
    HRESULT BltBox2D_R8G8B8();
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
