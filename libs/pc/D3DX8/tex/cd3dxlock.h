/* cd3dxlock.h: gives the pixels of a surface or a volume to the processor for as long as D3DX works on them. Lock fills a D3DX_BLT, which the codecs understand; Unlock, or the destructor, writes the pixels back and
 * ends it. One object holds one lock: Lock ends the last one first. The names of the classes and functions are those of d3dx8.lib (cd3dxlock.obj), the names of the members are ours. */
#ifndef CD3DXLOCK_H
#define CD3DXLOCK_H

#include "cd3dxcodec.h"

/* What Lock is told (the names are ours) */
#define LOCK_READONLY 0x00001           /* nothing is written back */
#define LOCK_COPY     0x10000           /* work in a copy, whatever the surface is */
#define LOCK_DISCARD  0x20000           /* the caller writes all of the texture, every level of it, so what is there may be thrown away; D3DXFillTexture and its like say so */

class CD3DXLockSurface {
public:
    DWORD              m_Flags;         /* +0: LOCK_ */
    IDirect3DSurface8 *m_pSurface;      /* +4: the surface that was asked for */
    IDirect3DSurface8 *m_pCopy;         /* +8: a copy in ordinary memory, where the surface itself cannot be locked */
    IDirect3DDevice8  *m_pDevice;       /* +c: the surface's device, which copies between the two; NULL without a copy */

    CD3DXLockSurface();
    ~CD3DXLockSurface();

    HRESULT Lock(D3DX_BLT *pBlt, IDirect3DSurface8 *pSurface, const PALETTEENTRY *pPalette, const RECT *pRect, DWORD dwColorKey, DWORD dwFlags);
    HRESULT Unlock();
};

class CD3DXLockVolume {
public:
    IDirect3DVolume8 *m_pVolume;        /* +0: what is locked; NULL: nothing */

    CD3DXLockVolume();
    ~CD3DXLockVolume();

    HRESULT Lock(D3DX_BLT *pBlt, IDirect3DVolume8 *pVolume, const PALETTEENTRY *pPalette, const D3DBOX *pBox, DWORD dwColorKey, DWORD dwFlags);
    HRESULT Unlock();
};

#endif
