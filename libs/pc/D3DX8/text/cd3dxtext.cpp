/* cd3dxtext.cpp: D3DX's way to write on the screen. DrawTextAW is the heart: it lets Windows draw the text in white on black into a bitmap, takes the brightness of each pixel as its alpha, and draws the bitmap in
 * pieces as sprites. Microsoft's own part of D3DX; written from the library's code. In the game is only s_pList: it draws its texts itself and never asks for a font of D3DX, so the linker threw all functions out;
 * a variable it never throws out. */
#include <malloc.h>
#include <string.h>
#include "cd3dxtext.h"

#define RELEASE(p)      if (p) { (p)->Release(); (p) = NULL; }

CD3DXText *CD3DXText::s_pList;

CD3DXText::CD3DXText()
{
    m_cRef = 1;
    m_pDevice = NULL;
    m_pSprite = NULL;
    m_uTexture = 0;
    for (UINT i = 0; i < TEXT_TEXTURES; i++) {
        m_pTextures[i] = NULL;
        m_pSurfaces[i] = NULL;
    }
    m_bBegun = FALSE;
    m_dwOldState = 0;
    m_dwTextState = 0;
    m_hBitmap = NULL;
    m_hOldBitmap = NULL;
    m_hOldFont = NULL;
    m_hDC = NULL;
    m_pNext = NULL;
}

CD3DXText::~CD3DXText()
{
    if (m_dwOldState)
        m_pDevice->DeleteStateBlock(m_dwOldState);
    if (m_dwTextState)
        m_pDevice->DeleteStateBlock(m_dwTextState);

    for (UINT i = 0; i < TEXT_TEXTURES; i++) {
        RELEASE(m_pSurfaces[i]);
        RELEASE(m_pTextures[i]);
    }
    RELEASE(m_pSprite);
    RELEASE(m_pDevice);

    if (m_hDC && m_hOldFont)
        SelectObject(m_hDC, m_hOldFont);
    if (m_hDC && m_hOldBitmap)
        SelectObject(m_hDC, m_hOldBitmap);
    if (m_hBitmap)
        DeleteObject(m_hBitmap);
    if (m_hDC)
        DeleteDC(m_hDC);

    /* out of the list */
    CD3DXText **ppText = &s_pList;

    while (*ppText && *ppText != this)
        ppText = &(*ppText)->m_pNext;
    if (*ppText)
        *ppText = (*ppText)->m_pNext;
}

void CD3DXText::AddRef()
{
    m_cRef++;
}

/* (The pragma is there only for our compiler: the library calls the function that the compiler makes for `delete` here, ours would write it out. README.md, "Three things to know") */
#pragma inline_depth(0)
void CD3DXText::Release()
{
    if (--m_cRef == 0)
        delete this;
}
#pragma inline_depth()

/* Gives the object of this device: the one that there is, with one reference more, or a new one. (The pragma as at Release) */
#pragma inline_depth(0)
HRESULT CD3DXText::Create(IDirect3DDevice8 *pDevice, CD3DXText **ppText)
{
    HRESULT hr;
    CD3DXText *pText;

    for (pText = s_pList; pText; pText = pText->m_pNext) {
        if (pText->m_pDevice == pDevice) {
            pText->m_cRef++;
            *ppText = pText;
            return S_OK;
        }
    }

    if (!(pText = new CD3DXText()))
        return E_OUTOFMEMORY;
    if (FAILED(hr = pText->Initialize(pDevice))) {
        delete pText;
        return hr;
    }
    *ppText = pText;
    return S_OK;
}
#pragma inline_depth()

/* The second step of making the object: puts it into the list, makes the textures (OnResetDevice), the sprite and the bitmap. If it fails, the destructor takes it out of the list again */
HRESULT CD3DXText::Initialize(IDirect3DDevice8 *pDevice)
{
    HRESULT hr;
    D3DCAPS8 Caps;
    D3DDEVICE_CREATION_PARAMETERS Creation;

    m_pNext = s_pList;
    s_pList = this;

    m_pDevice = pDevice;
    m_pDevice->AddRef();
    m_pDevice->GetDeviceCaps(&Caps);
    m_pDevice->GetCreationParameters(&Creation);        /* nothing here uses them */

    m_bDynamic = Caps.Caps2 & D3DCAPS2_DYNAMICTEXTURES;
    m_Width = 64;                       /* of a texture; OnResetDevice makes it smaller if the card asks for that: 16 x 16 if it has only square ones */
    m_Height = 16;
    m_Format = D3DFMT_A8R8G8B8;
    if (FAILED(hr = OnResetDevice()))
        return hr;
    if (FAILED(hr = D3DXCreateSprite(m_pDevice, &m_pSprite)))
        return hr;

    /* White letters on black, in a bitmap that grows when a text needs more room (DrawTextAW). The height is negative only for the call: that tells Windows to put the top row first */
    memset(&m_BitmapInfo, 0, sizeof(m_BitmapInfo));
    m_BitmapInfo.biSize = sizeof(m_BitmapInfo);
    m_BitmapInfo.biWidth = 256;
    m_BitmapInfo.biHeight = 256;
    m_BitmapInfo.biPlanes = 1;
    m_BitmapInfo.biCompression = BI_RGB;
    m_BitmapInfo.biBitCount = 32;
    m_BitsFormat = D3DFMT_A8R8G8B8;

    if (!(m_hDC = CreateCompatibleDC(NULL)))
        return E_OUTOFMEMORY;

    m_BitmapInfo.biHeight = -m_BitmapInfo.biHeight;
    m_hBitmap = CreateDIBSection(m_hDC, (BITMAPINFO *) &m_BitmapInfo, DIB_RGB_COLORS, &m_pBits, NULL, 0);
    if (!m_hBitmap)
        return E_OUTOFMEMORY;
    m_BitmapInfo.biHeight = -m_BitmapInfo.biHeight;

    SetBkMode(m_hDC, OPAQUE);
    SetBkColor(m_hDC, RGB(0, 0, 0));
    SetTextColor(m_hDC, RGB(255, 255, 255));
    m_hOldBitmap = SelectObject(m_hDC, m_hBitmap);
    return S_OK;
}

/* Sets the states for text and begins the sprite. DrawTextAW does it by itself if the caller has not */
HRESULT CD3DXText::Begin()
{
    if (m_bBegun)
        return D3DERR_INVALIDCALL;

    /* Two blocks with the same state: one to save what was there, the other with what text needs. The sprite sets the rest */
    if (!m_dwOldState || !m_dwTextState) {
        for (UINT i = 0; i < 2; i++) {
            m_pDevice->BeginStateBlock();
            m_pDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
            m_pDevice->EndStateBlock(i == 0 ? &m_dwOldState : &m_dwTextState);
        }
    }

    m_pSprite->Begin();
    m_pDevice->CaptureStateBlock(m_dwOldState);
    m_pDevice->ApplyStateBlock(m_dwTextState);
    m_bBegun = TRUE;
    return S_OK;
}

HRESULT CD3DXText::End()
{
    if (!m_bBegun)
        return D3DERR_INVALIDCALL;

    m_pDevice->ApplyStateBlock(m_dwOldState);
    m_pSprite->End();
    m_bBegun = FALSE;
    return S_OK;
}

/* Draws a text as the function DrawText of Windows does, with the same flags in Format. Returns its height as that function gives it; 0 without a text or a rectangle, or if there is no memory for a larger bitmap. If
 * a texture cannot be written or drawn it stops, but returns the height all the same. With DT_CALCRECT nothing is drawn: *pRect becomes the place that the text would take. pString is Unicode if bUnicode says so */
int CD3DXText::DrawTextAW(HFONT hFont, LPCVOID pString, int Count, LPRECT pRect, DWORD Format, D3DCOLOR Color, BOOL bUnicode)
{
    int iHeight;

    if (!pString)
        return 0;
    if (!pRect)
        return 0;

    UINT uWidth = pRect->right - pRect->left;
    UINT uHeight = pRect->bottom - pRect->top;

    if (bUnicode) {                                     /* Windows 95 and its successors: as in cd3dxfile.cpp */
        OSVERSIONINFOA Version;

        Version.dwOSVersionInfoSize = sizeof(Version);
        GetVersionExA(&Version);
        if (Version.dwPlatformId != VER_PLATFORM_WIN32_NT) {
            int cbString = WideCharToMultiByte(CP_ACP, 0, (LPCWSTR) pString, Count, NULL, 0, NULL, NULL);
            char *psz = (char *) _alloca(cbString);

            WideCharToMultiByte(CP_ACP, 0, (LPCWSTR) pString, Count, psz, cbString, NULL, NULL);
            pString = psz;
            Count = cbString;
            bUnicode = FALSE;
        }
    }

    /* How much room does it take? The font stays selected afterwards, until another is or OnDeleteFont takes it out */
    RECT Text;

    Text.left = 0;
    Text.top = 0;
    Text.right = uWidth;
    Text.bottom = uHeight;

    HGDIOBJ hOldFont = SelectObject(m_hDC, hFont);

    if (!m_hOldFont)
        m_hOldFont = hOldFont;

    if (bUnicode)
        iHeight = DrawTextW(m_hDC, (LPCWSTR) pString, Count, &Text, Format | DT_CALCRECT);
    else
        iHeight = DrawTextA(m_hDC, (LPCSTR) pString, Count, &Text, Format | DT_CALCRECT);

    Text.right -= Text.left;
    Text.bottom -= Text.top;
    Text.left = 0;
    Text.top = 0;

    BOOL bCalcRect = Format & DT_CALCRECT;

    if (!bCalcRect) {
        if (!(Format & DT_NOCLIP) && (UINT) Text.right >= uWidth)
            Text.right = uWidth;
        else
            uWidth = Text.right;
        if (!(Format & DT_NOCLIP) && (UINT) Text.bottom >= uHeight)
            Text.bottom = uHeight;
        else
            uHeight = Text.bottom;
    }

    /* Where does it go? */
    RECT Place;

    if (Format & DT_RIGHT) {
        Place.left = pRect->right - Text.right;
        Place.right = pRect->right;
    } else if (Format & DT_CENTER) {
        Place.left = (pRect->left - Text.right + pRect->right) >> 1;
        Place.right = Place.left + Text.right;
    } else {
        Place.left = pRect->left;
        Place.right = Place.left + Text.right;
    }
    if (Format & DT_BOTTOM) {
        Place.top = pRect->bottom - Text.bottom;
        Place.bottom = pRect->bottom;
    } else if (Format & DT_VCENTER) {
        Place.top = (pRect->top - Text.bottom + pRect->bottom) >> 1;
        Place.bottom = Place.top + Text.bottom;
    } else {
        Place.top = pRect->top;
        Place.bottom = Place.top + Text.bottom;
    }

    if (bCalcRect) {
        *pRect = Place;
        return iHeight;
    }

    /* A larger bitmap if the text does not fit: each side grows by a half until it does. The old one is not kept */
    if (uWidth > (UINT) m_BitmapInfo.biWidth || uHeight > (UINT) m_BitmapInfo.biHeight) {
        BITMAPINFOHEADER BitmapInfo = m_BitmapInfo;
        void *pBits;

        while ((UINT) BitmapInfo.biWidth < uWidth)
            BitmapInfo.biWidth += BitmapInfo.biWidth >> 1;
        while ((UINT) BitmapInfo.biHeight < uHeight)
            BitmapInfo.biHeight += BitmapInfo.biHeight >> 1;

        BitmapInfo.biHeight = -BitmapInfo.biHeight;

        HBITMAP hBitmap = CreateDIBSection(m_hDC, (BITMAPINFO *) &BitmapInfo, DIB_RGB_COLORS, &pBits, NULL, 0);

        if (!hBitmap)
            return 0;
        BitmapInfo.biHeight = -BitmapInfo.biHeight;

        SelectObject(m_hDC, hBitmap);
        DeleteObject(m_hBitmap);
        m_hBitmap = hBitmap;
        m_pBits = pBits;
        m_BitmapInfo.biWidth = BitmapInfo.biWidth;
        m_BitmapInfo.biHeight = BitmapInfo.biHeight;
    }

    /* Clear to black, then draw the letters */
    UINT uPixelBytes = m_BitmapInfo.biBitCount >> 3;
    UINT uPitch = (m_BitmapInfo.biWidth * uPixelBytes + 3) & ~3;
    UINT uRowBytes = uPixelBytes * uWidth;
    BYTE *p = (BYTE *) m_pBits;
    BYTE *pEnd = p + uPitch * uHeight;

    while (p < pEnd) {
        memset(p, 0, uRowBytes);
        p += uPitch;
    }

    if (bUnicode)
        iHeight = DrawTextW(m_hDC, (LPCWSTR) pString, Count, &Text, Format);
    else
        iHeight = DrawTextA(m_hDC, (LPCSTR) pString, Count, &Text, Format);

    /* Make every pixel white, with its old brightness as alpha (its lowest byte, blue, stands for all three: they are the same as long as Windows draws the letters in greys). If the texture has this very format,
     * that is done below, while the pixels are copied */
    if (m_Format != D3DFMT_A8R8G8B8) {
        p = (BYTE *) m_pBits;
        while (p < pEnd) {
            BYTE *pRowEnd = p + uRowBytes;

            while (p < pRowEnd) {
                *(DWORD *) p = (*(DWORD *) p << 24) | 0x00ffffff;
                p += sizeof(DWORD);
            }
            p += uPitch - uRowBytes;
        }
    }

    BOOL bBegun = m_bBegun;

    if (!bBegun)
        Begin();

    /* Piece by piece, each as large as a texture: copy it into the texture whose turn it is, and draw that */
    for (UINT y = 0; y < uHeight; y += m_Height) {
        UINT yEnd = m_Height + y;

        if (yEnd > uHeight)
            yEnd = uHeight;

        for (UINT x = 0; x < uWidth; x += m_Width) {
            UINT xEnd = m_Width + x;
            RECT Src, Dst;

            if (xEnd > uWidth)
                xEnd = uWidth;
            Src.left = x;
            Src.top = y;
            Src.right = xEnd;
            Src.bottom = yEnd;
            Dst.left = 0;
            Dst.top = 0;
            Dst.right = xEnd - x;
            Dst.bottom = yEnd - y;

            if (m_Format != D3DFMT_A8R8G8B8) {
                if (FAILED(D3DXLoadSurfaceFromMemory(m_pSurfaces[m_uTexture], NULL, &Dst, m_pBits, m_BitsFormat, (m_BitmapInfo.biBitCount >> 3) * m_BitmapInfo.biWidth, NULL, &Src, D3DX_FILTER_POINT, 0)))
                    goto Done;
            } else {
                D3DLOCKED_RECT Lock;

                if (m_bDynamic) {
                    if (FAILED(m_pSurfaces[m_uTexture]->LockRect(&Lock, NULL, D3DLOCK_DISCARD | D3DLOCK_NOSYSLOCK)))
                        goto Done;
                } else {
                    if (FAILED(m_pSurfaces[m_uTexture]->LockRect(&Lock, &Dst, D3DLOCK_NOSYSLOCK)))
                        goto Done;
                }

                DWORD *pSrc = (DWORD *) m_pBits + m_BitmapInfo.biWidth * y + x;
                DWORD *pDst = (DWORD *) Lock.pBits;
                DWORD *pDstEnd = (DWORD *) ((BYTE *) pDst + Lock.Pitch * Dst.bottom);

                while (pDst < pDstEnd) {
                    DWORD *pRowEnd = pDst + Dst.right;

                    while (pDst < pRowEnd)
                        *pDst++ = (*pSrc++ << 24) | 0x00ffffff;
                    pSrc += m_BitmapInfo.biWidth - Dst.right;
                    pDst = (DWORD *) ((BYTE *) pDst + Lock.Pitch - Dst.right * sizeof(DWORD));
                }
                m_pSurfaces[m_uTexture]->UnlockRect();
            }

            D3DXVECTOR2 vPlace;

            vPlace.x = (float) (UINT) (Place.left + x);
            vPlace.y = (float) (UINT) (Place.top + y);
            if (FAILED(m_pSprite->Draw(m_pTextures[m_uTexture], &Dst, NULL, NULL, 0.0f, &vPlace, Color)))
                goto Done;

            if (!m_bDynamic)
                m_uTexture = (m_uTexture + 1) % TEXT_TEXTURES;
        }
    }

Done:
    if (!bBegun)
        End();
    return iHeight;
}

/* To be called before the device is reset. Managed textures live through a reset, so only dynamic ones are let go */
HRESULT CD3DXText::OnLostDevice()
{
    if (m_pDevice) {
        if (m_dwOldState) {
            m_pDevice->DeleteStateBlock(m_dwOldState);
            m_dwOldState = 0;
        }
        if (m_dwTextState) {
            m_pDevice->DeleteStateBlock(m_dwTextState);
            m_dwTextState = 0;
        }
    }
    if (m_pSprite)
        m_pSprite->OnLostDevice();
    if (m_bDynamic) {
        for (UINT i = 0; i < TEXT_TEXTURES; i++) {
            RELEASE(m_pSurfaces[i]);
            RELEASE(m_pTextures[i]);
        }
    }
    return S_OK;
}

/* Makes the textures if there are none: one dynamic texture, or TEXT_TEXTURES managed ones that are used in turn. Initialize calls it too */
HRESULT CD3DXText::OnResetDevice()
{
    HRESULT hr;
    DWORD dwUsage;
    D3DPOOL Pool;
    UINT cTextures;

    if (m_pTextures[0])
        return S_OK;

    if (m_bDynamic) {
        dwUsage = D3DUSAGE_DYNAMIC;
        Pool = D3DPOOL_DEFAULT;
        cTextures = 1;
    } else {
        dwUsage = 0;
        Pool = D3DPOOL_MANAGED;
        cTextures = TEXT_TEXTURES;
    }

    if (FAILED(hr = D3DXCheckTextureRequirements(m_pDevice, &m_Width, &m_Height, NULL, dwUsage, &m_Format, Pool)))
        return hr;
    for (UINT i = 0; i < cTextures; i++) {
        if (FAILED(hr = D3DXCreateTexture(m_pDevice, m_Width, m_Height, 1, dwUsage, m_Format, Pool, &m_pTextures[i])))
            return hr;
        if (FAILED(hr = m_pTextures[i]->GetSurfaceLevel(0, &m_pSurfaces[i])))
            return hr;
    }
    return S_OK;
}

/* A font is about to be deleted; Windows does not delete one that is in use */
HRESULT CD3DXText::OnDeleteFont()
{
    if (m_hDC && m_hOldFont) {
        SelectObject(m_hDC, m_hOldFont);
        m_hOldFont = NULL;
    }
    return S_OK;
}
