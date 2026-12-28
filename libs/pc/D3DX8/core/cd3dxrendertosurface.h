/* cd3dxrendertosurface.h: draws a scene into a surface instead of the screen (ID3DXRenderToSurface of the SDK's d3dx8core.h). It works for a surface that is no render target too: then the scene goes into a
 * render target of our own and is copied. The names of the class and its functions are those of d3dx8.lib (cd3dxrendertosurface.obj), the names of the members are ours. */
#ifndef CD3DXRENDERTOSURFACE_H
#define CD3DXRENDERTOSURFACE_H

#include <windows.h>
#include <d3dx8.h>

class CD3DXRenderToSurface : public ID3DXRenderToSurface {
    ULONG               m_cRef;             /* +04: reference count */
    IDirect3DDevice8   *m_pDevice;          /* +08 */
    D3DXRTS_DESC        m_Desc;             /* +0c: what the surfaces must be like */
    IDirect3DSurface8  *m_pTarget;          /* +20: our own render target, copied afterwards; used if the surface itself is none */
    IDirect3DSurface8  *m_pOldTarget;       /* +24: what the device had before */
    IDirect3DSurface8  *m_pDepth;           /* +28: our own depth buffer; NULL if none was asked for */
    IDirect3DSurface8  *m_pOldDepth;        /* +2c */
    IDirect3DSurface8  *m_pSurface;         /* +30: the caller's surface; not NULL only between BeginScene and EndScene */
    BOOL                m_bDirect;          /* +34: that surface is a render target, so it is drawn into straight away */
    DWORD               m_dwOldState;       /* +38: a state block: the viewport that the device had before */
    D3DVIEWPORT8        m_Viewport;         /* +3c: the one for this scene */

public:
    CD3DXRenderToSurface();
    ~CD3DXRenderToSurface();
    HRESULT Init(IDirect3DDevice8 *pDevice, UINT Width, UINT Height, D3DFORMAT Format, BOOL DepthStencil, D3DFORMAT DepthStencilFormat);

    STDMETHOD(QueryInterface)(REFIID iid, LPVOID *ppv);
    STDMETHOD_(ULONG, AddRef)();
    STDMETHOD_(ULONG, Release)();
    STDMETHOD(GetDevice)(LPDIRECT3DDEVICE8 *ppDevice);
    STDMETHOD(GetDesc)(D3DXRTS_DESC *pDesc);
    STDMETHOD(BeginScene)(LPDIRECT3DSURFACE8 pSurface, CONST D3DVIEWPORT8 *pViewport);
    STDMETHOD(EndScene)();
    STDMETHOD(OnLostDevice)();
    STDMETHOD(OnResetDevice)();
};

#endif
