/* cd3dxsprite.h: flat images on the screen (ID3DXSprite of the SDK's d3dx8core.h). A sprite is a rectangle out of a texture, drawn as two triangles with places given in pixels of the screen. CD3DXText draws its
 * letters with it. The names of the class and its functions are those of d3dx8.lib (cd3dxsprite.obj), the names of the members are ours. */
#ifndef CD3DXSPRITE_H
#define CD3DXSPRITE_H

#include <windows.h>
#include <d3dx8.h>

class CD3DXSprite : public ID3DXSprite {
    ULONG             m_cRef;           /* +04 */
    IDirect3DDevice8 *m_pDevice;        /* +08 */
    BOOL              m_bBegun;         /* +0c: between Begin and End */
    DWORD             m_dwOldState;     /* +10: a state block: the device's states as they were before Begin */
    DWORD             m_dwSpriteState;  /* +14: a state block: the states that sprites need */
    BOOL              m_bBlend;         /* +18: the card can blend by alpha; otherwise the alpha test decides whether a pixel is drawn */
    BOOL              m_bScreen;        /* +1c: the corners are given to the device in screen coordinates (D3DFVF_XYZRHW); otherwise it transforms them */

public:
    CD3DXSprite();
    ~CD3DXSprite();
    HRESULT Initialize(IDirect3DDevice8 *pDevice);

    STDMETHOD(QueryInterface)(REFIID iid, LPVOID *ppv);
    STDMETHOD_(ULONG, AddRef)();
    STDMETHOD_(ULONG, Release)();
    STDMETHOD(GetDevice)(LPDIRECT3DDEVICE8 *ppDevice);
    STDMETHOD(Begin)();
    STDMETHOD(Draw)(LPDIRECT3DTEXTURE8 pSrcTexture, CONST RECT *pSrcRect, CONST D3DXVECTOR2 *pScaling, CONST D3DXVECTOR2 *pRotationCenter, FLOAT Rotation, CONST D3DXVECTOR2 *pTranslation, D3DCOLOR Color);
    STDMETHOD(DrawTransform)(LPDIRECT3DTEXTURE8 pSrcTexture, CONST RECT *pSrcRect, CONST D3DXMATRIX *pTransform, D3DCOLOR Color);
    STDMETHOD(End)();
    STDMETHOD(OnLostDevice)();
    STDMETHOD(OnResetDevice)();
};

#endif
