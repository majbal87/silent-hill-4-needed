/* cd3dxlock.cpp: gives the points of a surface to the processor. Microsoft's own part of D3DX; written anew from the library's code. Begun: CD3DXLockSurface::Lock and the class for volumes are
 * still to be written. */
#include "cd3dxlock.h"

CD3DXLockSurface::CD3DXLockSurface()
{
    m_Flags = 0;
    m_pSurface = NULL;
    m_pCopy = NULL;
    m_pDevice = NULL;
}

/* Lets go of the surface. If the work was done in a copy, the copy goes back into the surface */
HRESULT CD3DXLockSurface::Unlock()
{
    if (m_pCopy)
        m_pCopy->UnlockRect();
    else if (m_pSurface)
        m_pSurface->UnlockRect();

    if (m_pSurface && m_pCopy && m_pDevice && !(m_Flags & LOCK_READONLY))
        m_pDevice->CopyRects(m_pCopy, NULL, 0, m_pSurface, NULL);

    if (m_pCopy) {
        m_pCopy->Release();
        m_pCopy = NULL;
    }
    if (m_pDevice) {
        m_pDevice->Release();
        m_pDevice = NULL;
    }
    m_pSurface = NULL;
    return S_OK;
}

CD3DXLockSurface::~CD3DXLockSurface()
{
    Unlock();
}
