/* cd3dxlock.cpp: gives the pixels of a surface or a volume to the processor. Microsoft's own part of D3DX; written anew from the library's code. The linker left the class for volumes out of the game. */
#include "cd3dxlock.h"

void D3DXDebugMute(BOOL bMute);         /* d3dx8dbg.cpp: while it is on, Direct3D's messages are not shown */

/* What the memory manager of Direct3D notes about a surface has this bit if the surface can be locked. Our reading: the SDK knows neither the bit nor the place */
#define USAGE_LOCKABLE 0x04000000

CD3DXLockSurface::CD3DXLockSurface()
{
    m_Flags = 0;
    m_pSurface = NULL;
    m_pCopy = NULL;
    m_pDevice = NULL;
}

CD3DXLockSurface::~CD3DXLockSurface()
{
    Unlock();
}

/* Fills pBlt with what the codecs must know about the part pRect of the surface (NULL: all of it). A surface in the graphics card's memory that cannot be locked is copied into an image surface first (unless all
 * of it is to be written over), and the work is done there; Unlock copies it back. pPalette and dwColorKey are only passed on. Returns D3DERR_INVALIDCALL if pRect does not lie within the surface */
HRESULT CD3DXLockSurface::Lock(D3DX_BLT *pBlt, IDirect3DSurface8 *pSurface, const PALETTEENTRY *pPalette, const RECT *pRect, DWORD dwColorKey, DWORD dwFlags)
{
    HRESULT hr;
    D3DSURFACE_DESC Desc;
    D3DLOCKED_RECT Locked;
    RECT Rect;                          /* the part that is meant */
    BOOL bPart;                         /* it is not all of the surface */
    BOOL bDiscard;                      /* everything is written over, so nobody needs what is there now */
    BOOL bCopy;
    IDirect3DSurface8 *pLock;
    IDirect3DBaseTexture8 *pBaseTexture;
    IDirect3DTexture8 *pTexture;

    Unlock();
    pSurface->GetDesc(&Desc);

    if (pRect) {
        Rect = *pRect;
        if (Rect.left < 0 || (UINT) Rect.right > Desc.Width || Rect.left > Rect.right || Rect.top < 0 || (UINT) Rect.bottom > Desc.Height || Rect.top > Rect.bottom)
            return D3DERR_INVALIDCALL;
        bPart = Rect.left != 0 || (UINT) Rect.right != Desc.Width || Rect.top != 0 || (UINT) Rect.bottom != Desc.Height;
        bDiscard = !(dwFlags & LOCK_READONLY) && !bPart;
    } else {
        Rect.left = 0;
        Rect.top = 0;
        Rect.right = Desc.Width;
        Rect.bottom = Desc.Height;
        bPart = FALSE;
        bDiscard = !(dwFlags & LOCK_READONLY);
    }

    /* Can the surface be locked? */
    bCopy = dwFlags & LOCK_COPY;
    if (!bCopy && Desc.Pool == D3DPOOL_DEFAULT && !(Desc.Usage & D3DUSAGE_DYNAMIC)) {
        /* a texture in the card's memory can never be locked; another surface tells it itself */
        D3DXDebugMute(TRUE);
        if (SUCCEEDED(pSurface->GetContainer(IID_IDirect3DBaseTexture8, (void **) &pBaseTexture))) {
            bCopy = TRUE;
            if (pBaseTexture) {
                pBaseTexture->Release();
                pBaseTexture = NULL;
            }
        } else {
            Desc.Usage = ((DWORD *) pSurface)[4];       /* past the interface, into the object behind it */
            bCopy = !(Desc.Usage & USAGE_LOCKABLE);
        }
        D3DXDebugMute(FALSE);
    }

    /* If not, make the copy; what is in the surface goes into it only if somebody needs it */
    if (bCopy) {
        UINT uWidth, uHeight;

        switch (Desc.Format) {
        case D3DFMT_DXT1:
        case D3DFMT_DXT2:
        case D3DFMT_DXT3:
        case D3DFMT_DXT4:
        case D3DFMT_DXT5:               /* whole blocks */
            uWidth = (Desc.Width + 3) & ~3;
            uHeight = (Desc.Height + 3) & ~3;
            break;
        default:
            uWidth = Desc.Width;
            uHeight = Desc.Height;
            break;
        }

        pSurface->GetDevice(&m_pDevice);
        if (FAILED(hr = m_pDevice->CreateImageSurface(uWidth, uHeight, Desc.Format, &m_pCopy)))
            return hr;
        if (!bDiscard) {
            if (FAILED(hr = m_pDevice->CopyRects(pSurface, NULL, 0, m_pCopy, NULL)))
                return hr;
        }
        pLock = m_pCopy;
    } else {
        pLock = pSurface;
    }

    DWORD dwLock;

    if (dwFlags & LOCK_READONLY)
        dwLock = D3DLOCK_NOSYSLOCK | D3DLOCK_READONLY;
    else
        dwLock = D3DLOCK_NOSYSLOCK;

    /* A dynamic surface that is written over whole: with D3DLOCK_DISCARD the driver may give us new memory and need not wait for the card. It is used only if the caller says that he writes all levels of the texture
     * (LOCK_DISCARD), or if there is only this one. The reason must be that it may throw away the other levels too */
    if (bDiscard && !bCopy && (Desc.Usage & D3DUSAGE_DYNAMIC)) {
        if (dwFlags & LOCK_DISCARD) {
            dwLock |= D3DLOCK_DISCARD;
            bPart = FALSE;
        } else {
            D3DXDebugMute(TRUE);
            if (SUCCEEDED(pSurface->GetContainer(IID_IDirect3DTexture8, (void **) &pTexture))) {
                if (pTexture->GetLevelCount() == 1) {
                    dwLock |= D3DLOCK_DISCARD;
                    bPart = FALSE;
                }
                if (pTexture) {
                    pTexture->Release();
                    pTexture = NULL;
                }
            }
            D3DXDebugMute(FALSE);
        }
    }

    RECT LockRect;                      /* the part, made wider until it has whole blocks (DXT) or pairs of pixels (YUV) */

    if (bPart) {
        switch (Desc.Format) {
        case D3DFMT_UYVY:
        case D3DFMT_YUY2:
            LockRect.left = Rect.left & ~1;
            LockRect.right = (Rect.right + 1) & ~1;
            LockRect.top = Rect.top;
            LockRect.bottom = Rect.bottom;
            if ((UINT) LockRect.right > Desc.Width)
                LockRect.right = Desc.Width;
            bPart = LockRect.left != 0 || (UINT) LockRect.right != Desc.Width || LockRect.top != 0 || (UINT) LockRect.bottom != Desc.Height;
            break;

        case D3DFMT_DXT1:
        case D3DFMT_DXT2:
        case D3DFMT_DXT3:
        case D3DFMT_DXT4:
        case D3DFMT_DXT5:
            LockRect.left = Rect.left & ~3;
            LockRect.right = (Rect.right + 3) & ~3;
            LockRect.top = Rect.top & ~3;
            LockRect.bottom = (Rect.bottom + 3) & ~3;
            if (!bCopy) {
                if ((UINT) LockRect.right > Desc.Width)
                    LockRect.right = Desc.Width;
                if ((UINT) LockRect.bottom > Desc.Height)
                    LockRect.bottom = Desc.Height;
                bPart = LockRect.left != 0 || (UINT) LockRect.right != Desc.Width || LockRect.top != 0 || (UINT) LockRect.bottom != Desc.Height;
            } else {
                bPart = LockRect.left != 0 || (UINT) LockRect.right != ((Desc.Width + 3) & ~3) || LockRect.top != 0 || (UINT) LockRect.bottom != ((Desc.Height + 3) & ~3);
            }
            break;

        default:
            LockRect = Rect;
            break;
        }
    }

    if (!bPart) {
        if (FAILED(hr = pLock->LockRect(&Locked, NULL, dwLock)))
            return hr;
    } else {
        if (FAILED(hr = pLock->LockRect(&Locked, &LockRect, dwLock)))
            return hr;
        /* pBits is the corner of LockRect, so the part is counted from there */
        Rect.left -= LockRect.left;
        Rect.right -= LockRect.left;
        Rect.top -= LockRect.top;
        Rect.bottom -= LockRect.top;
    }

    pBlt->pData = Locked.pBits;
    pBlt->Format = Desc.Format;
    pBlt->RowPitch = Locked.Pitch;
    pBlt->SlicePitch = 0;
    pBlt->Whole.Left = 0;
    pBlt->Whole.Top = 0;
    pBlt->Whole.Right = Desc.Width;
    pBlt->Whole.Bottom = Desc.Height;
    pBlt->Whole.Front = 0;
    pBlt->Whole.Back = 1;
    *(RECT *) &pBlt->Box = Rect;
    pBlt->Box.Front = 0;
    pBlt->Box.Back = 1;
    pBlt->bDither = TRUE;
    pBlt->ColorKey = dwColorKey;
    pBlt->pPalette = pPalette;

    m_pSurface = pSurface;
    m_Flags = dwFlags;
    return S_OK;
}

/* Lets go of the surface. If the work was done in a copy, the whole copy goes back into the surface, but for LOCK_READONLY. Does nothing if nothing is locked */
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

/* ---- The same for volumes. There is no way with a copy: a volume in the card's memory that is not dynamic is refused with D3DERR_INVALIDCALL, and LOCK_COPY is not looked at */

CD3DXLockVolume::CD3DXLockVolume()
{
    m_pVolume = NULL;
}

CD3DXLockVolume::~CD3DXLockVolume()
{
    Unlock();
}

HRESULT CD3DXLockVolume::Lock(D3DX_BLT *pBlt, IDirect3DVolume8 *pVolume, const PALETTEENTRY *pPalette, const D3DBOX *pBox, DWORD dwColorKey, DWORD dwFlags)
{
    HRESULT hr;
    D3DVOLUME_DESC Desc;
    D3DLOCKED_BOX Locked;
    D3DBOX Box;                         /* the part that is meant */
    BOOL bPart;                         /* it is not all of the volume */
    BOOL bDiscard;                      /* everything is written over, so nobody needs what is there now */
    IDirect3DVolumeTexture8 *pTexture;

    if (m_pVolume)
        Unlock();
    pVolume->GetDesc(&Desc);

    if (pBox) {
        Box = *pBox;
        if (Box.Right > Desc.Width || Box.Left > Box.Right || Box.Bottom > Desc.Height || Box.Top > Box.Bottom || Box.Back > Desc.Depth || Box.Front > Box.Back)
            return D3DERR_INVALIDCALL;
        bPart = Box.Left != 0 || Box.Right != Desc.Width || Box.Top != 0 || Box.Bottom != Desc.Height || Box.Front != 0 || Box.Back != Desc.Depth;
        bDiscard = !(dwFlags & LOCK_READONLY) && !bPart;
    } else {
        Box.Left = 0;
        Box.Top = 0;
        Box.Right = Desc.Width;
        Box.Bottom = Desc.Height;
        Box.Front = 0;
        Box.Back = Desc.Depth;
        bPart = FALSE;
        bDiscard = !(dwFlags & LOCK_READONLY);
    }

    if (Desc.Pool == D3DPOOL_DEFAULT && !(Desc.Usage & D3DUSAGE_DYNAMIC))
        return D3DERR_INVALIDCALL;

    DWORD dwLock;

    if (dwFlags & LOCK_READONLY)
        dwLock = D3DLOCK_NOSYSLOCK | D3DLOCK_READONLY;
    else
        dwLock = D3DLOCK_NOSYSLOCK;

    /* D3DLOCK_DISCARD as in CD3DXLockSurface::Lock: only if the caller writes all levels, or if there is only this one */
    if (bDiscard && (Desc.Usage & D3DUSAGE_DYNAMIC)) {
        if (dwFlags & LOCK_DISCARD) {
            dwLock |= D3DLOCK_DISCARD;
            bPart = FALSE;
        } else {
            D3DXDebugMute(TRUE);
            if (SUCCEEDED(pVolume->GetContainer(IID_IDirect3DVolumeTexture8, (void **) &pTexture))) {
                if (pTexture->GetLevelCount() == 1) {
                    dwLock |= D3DLOCK_DISCARD;
                    bPart = FALSE;
                }
                if (pTexture) {
                    pTexture->Release();
                    pTexture = NULL;
                }
            }
            D3DXDebugMute(FALSE);
        }
    }

    D3DBOX LockBox;                     /* the part, made wider until it has whole blocks (DXT) or pairs of pixels (YUV) */

    if (bPart) {
        switch (Desc.Format) {
        case D3DFMT_UYVY:
        case D3DFMT_YUY2:
            LockBox.Left = Box.Left & ~1;
            LockBox.Right = (Box.Right + 1) & ~1;
            LockBox.Top = Box.Top;
            LockBox.Bottom = Box.Bottom;
            LockBox.Front = Box.Front;
            LockBox.Back = Box.Back;
            if (LockBox.Right > Desc.Width)
                LockBox.Right = Desc.Width;
            bPart = LockBox.Left != 0 || LockBox.Right != Desc.Width || LockBox.Top != 0 || LockBox.Bottom != Desc.Height || LockBox.Front != 0 || LockBox.Back != Desc.Depth;
            break;

        case D3DFMT_DXT1:
        case D3DFMT_DXT2:
        case D3DFMT_DXT3:
        case D3DFMT_DXT4:
        case D3DFMT_DXT5:
            LockBox.Left = Box.Left & ~3;
            LockBox.Right = (Box.Right + 3) & ~3;
            LockBox.Top = Box.Top & ~3;
            LockBox.Bottom = (Box.Bottom + 3) & ~3;
            LockBox.Front = Box.Front;
            LockBox.Back = Box.Back;
            if (LockBox.Right > Desc.Width)
                LockBox.Right = Desc.Width;
            if (LockBox.Bottom > Desc.Height)
                LockBox.Bottom = Desc.Height;
            bPart = LockBox.Left != 0 || LockBox.Right != Desc.Width || LockBox.Top != 0 || LockBox.Bottom != Desc.Height || LockBox.Front != 0 || LockBox.Back != Desc.Depth;
            break;

        default:
            LockBox = Box;
            break;
        }
    }

    if (!bPart) {
        if (FAILED(hr = pVolume->LockBox(&Locked, NULL, dwLock)))
            return hr;
    } else {
        if (FAILED(hr = pVolume->LockBox(&Locked, &LockBox, dwLock)))
            return hr;
        Box.Left -= LockBox.Left;
        Box.Right -= LockBox.Left;
        Box.Top -= LockBox.Top;
        Box.Bottom -= LockBox.Top;
        Box.Front -= LockBox.Front;
        Box.Back -= LockBox.Front;
    }

    pBlt->pData = Locked.pBits;
    pBlt->Format = Desc.Format;
    pBlt->RowPitch = Locked.RowPitch;
    pBlt->SlicePitch = Locked.SlicePitch;
    pBlt->Whole.Left = 0;
    pBlt->Whole.Top = 0;
    pBlt->Whole.Right = Desc.Width;
    pBlt->Whole.Bottom = Desc.Height;
    pBlt->Whole.Front = 0;
    pBlt->Whole.Back = Desc.Depth;
    pBlt->Box = Box;
    pBlt->bDither = TRUE;
    pBlt->ColorKey = dwColorKey;
    pBlt->pPalette = pPalette;

    m_pVolume = pVolume;
    return S_OK;
}

HRESULT CD3DXLockVolume::Unlock()
{
    if (m_pVolume)
        m_pVolume->UnlockBox();
    m_pVolume = NULL;
    return S_OK;
}
