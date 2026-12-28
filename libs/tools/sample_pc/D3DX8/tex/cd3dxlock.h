/* cd3dxlock.h: gives the points of a surface to the processor for as long as D3DX works on them. The names of the classes and functions are those of d3dx8.lib (cd3dxlock.obj), the names of the
 * members are ours. */
#ifndef CD3DXLOCK_H
#define CD3DXLOCK_H

#include "cd3dxcodec.h"

#define LOCK_READONLY 1                 /* nothing is written back (the name is ours) */

class CD3DXLockSurface {
public:
    DWORD              m_Flags;         /* +0 */
    IDirect3DSurface8 *m_pSurface;      /* +4: the surface that was asked for */
    IDirect3DSurface8 *m_pCopy;         /* +8: a copy in ordinary memory, where the surface itself cannot be locked */
    IDirect3DDevice8  *m_pDevice;       /* +c */

    CD3DXLockSurface();
    ~CD3DXLockSurface();

    HRESULT Lock(D3DX_BLT *pBlt, IDirect3DSurface8 *pSurface, const PALETTEENTRY *pPalette, const RECT *pRect, DWORD dwColorKey, DWORD dwFlags);
    HRESULT Unlock();
};

#endif
