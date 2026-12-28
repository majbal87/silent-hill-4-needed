/* cd3dxtext.h: what stands behind D3DX's fonts (core/cd3dxfont.h): Windows draws the text into a bitmap in memory, and pieces of it are copied into small textures and drawn as sprites. There is one such object
 * for each device, and all fonts share it. The names of the class, its functions and s_pList are those of d3dx8.lib (cd3dxtext.obj), the names of the other members are ours. */
#ifndef CD3DXTEXT_H
#define CD3DXTEXT_H

#include <windows.h>
#include <d3dx8.h>

#define TEXT_TEXTURES 8                 /* so many are used in turn, so that the card need not wait for the one that it still draws */

class CD3DXText {
protected:
    ULONG               m_cRef;                         /* +00: reference count: how many fonts use it */
    IDirect3DDevice8   *m_pDevice;                      /* +04 */
    UINT                m_uTexture;                     /* +08: the one of the textures whose turn it is */
    ID3DXSprite        *m_pSprite;                      /* +0c: draws the pieces */
    IDirect3DTexture8  *m_pTextures[TEXT_TEXTURES];     /* +10 */
    IDirect3DSurface8  *m_pSurfaces[TEXT_TEXTURES];     /* +30: their level 0 */
    BOOL                m_bDynamic;                     /* +50: the card has dynamic textures, made to be written often: then one is enough */
    D3DFORMAT           m_Format;                       /* +54 */
    UINT                m_Width;                        /* +58: of one texture */
    UINT                m_Height;                       /* +5c */
    BOOL                m_bBegun;                       /* +60: between Begin and End */
    DWORD               m_dwOldState;                   /* +64: a state block: the device's depth test as it was before Begin */
    DWORD               m_dwTextState;                  /* +68: a state block: the depth test for text (off) */
    HDC                 m_hDC;                          /* +6c: with it Windows draws into the bitmap */
    BITMAPINFOHEADER    m_BitmapInfo;                   /* +70: the bitmap that Windows draws into */
    HBITMAP             m_hBitmap;                      /* +98 */
    HGDIOBJ             m_hOldBitmap;                   /* +9c: what m_hDC had selected before, to be put back at the end */
    void               *m_pBits;                        /* +a0: the bitmap's pixels */
    D3DFORMAT           m_BitsFormat;                   /* +a4: and their format */
    HGDIOBJ             m_hOldFont;                     /* +a8: the font that m_hDC had before the first of ours */
    CD3DXText          *m_pNext;                        /* +ac: the object of another device */

    static CD3DXText *s_pList;                          /* the first of all, by its name */

    CD3DXText();
    ~CD3DXText();
    HRESULT Initialize(IDirect3DDevice8 *pDevice);

public:
    static HRESULT Create(IDirect3DDevice8 *pDevice, CD3DXText **ppText);

    void AddRef();
    void Release();

    HRESULT Begin();
    HRESULT End();
    int DrawTextAW(HFONT hFont, LPCVOID pString, int Count, LPRECT pRect, DWORD Format, D3DCOLOR Color, BOOL bUnicode);

    HRESULT OnLostDevice();
    HRESULT OnResetDevice();
    HRESULT OnDeleteFont();
};

#endif
