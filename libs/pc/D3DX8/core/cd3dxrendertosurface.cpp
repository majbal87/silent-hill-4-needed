/* cd3dxrendertosurface.cpp: draws a scene into a surface instead of the screen. BeginScene changes the device's render target and depth buffer, the caller draws, EndScene copies the result if it must and puts
 * the old ones back. Microsoft's own part of D3DX; written from the library's code. Nothing of it is in the game: only code that the linker removed asks for it. */
#include "cd3dxrendertosurface.h"

#define RELEASE(p)      if (p) { (p)->Release(); (p) = NULL; }

CD3DXRenderToSurface::CD3DXRenderToSurface()
{
    m_cRef = 1;
    m_pDevice = NULL;
    m_pTarget = NULL;
    m_pOldTarget = NULL;
    m_pDepth = NULL;
    m_pOldDepth = NULL;
    m_pSurface = NULL;
    m_dwOldState = 0;
}

CD3DXRenderToSurface::~CD3DXRenderToSurface()
{
    OnLostDevice();
    RELEASE(m_pDevice);
}

/* Only notes what is wanted. The surfaces are made in BeginScene, when they are needed */
HRESULT CD3DXRenderToSurface::Init(IDirect3DDevice8 *pDevice, UINT Width, UINT Height, D3DFORMAT Format, BOOL DepthStencil, D3DFORMAT DepthStencilFormat)
{
    if (!pDevice)
        return D3DERR_INVALIDCALL;
    if (m_pDevice)
        return E_FAIL;

    m_pDevice = pDevice;
    m_pDevice->AddRef();
    m_Desc.Width = Width;
    m_Desc.Height = Height;
    m_Desc.Format = Format;
    m_Desc.DepthStencil = DepthStencil;
    m_Desc.DepthStencilFormat = DepthStencilFormat;
    return S_OK;
}

STDMETHODIMP CD3DXRenderToSurface::QueryInterface(REFIID iid, LPVOID *ppv)
{
    *ppv = NULL;
    if (iid == IID_IUnknown)
        *ppv = (IUnknown *) this;
    else if (iid == IID_ID3DXRenderToSurface)
        *ppv = (ID3DXRenderToSurface *) this;
    else
        return E_NOINTERFACE;

    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) CD3DXRenderToSurface::AddRef()
{
    return ++m_cRef;
}

/* (The pragma is there only for our compiler: the library calls the function that the compiler makes for `delete` here, ours would write it out. README.md, "Three things to know") */
#pragma inline_depth(0)
STDMETHODIMP_(ULONG) CD3DXRenderToSurface::Release()
{
    ULONG cRef = m_cRef--;

    if (cRef == 1)
        delete this;
    return cRef - 1;
}
#pragma inline_depth()

STDMETHODIMP CD3DXRenderToSurface::GetDevice(LPDIRECT3DDEVICE8 *ppDevice)
{
    if (!ppDevice)
        return D3DERR_INVALIDCALL;
    *ppDevice = m_pDevice;
    m_pDevice->AddRef();
    return S_OK;
}

STDMETHODIMP CD3DXRenderToSurface::GetDesc(D3DXRTS_DESC *pDesc)
{
    if (!pDesc)
        return D3DERR_INVALIDCALL;
    *pDesc = m_Desc;
    return S_OK;
}

/* Begins a scene that ends up in pSurface, which must have exactly the size and format that Init was told. pViewport: the part to draw into; NULL: all of it. Calls the device's own BeginScene too, so it must
 * not be called inside of another scene. On an error the device keeps its old target, or gets it back */
STDMETHODIMP CD3DXRenderToSurface::BeginScene(LPDIRECT3DSURFACE8 pSurface, CONST D3DVIEWPORT8 *pViewport)
{
    HRESULT hr;
    D3DSURFACE_DESC Desc;

    if (!pSurface)
        return D3DERR_INVALIDCALL;
    if (m_pSurface)
        return E_FAIL;

    pSurface->GetDesc(&Desc);
    if (Desc.Format != m_Desc.Format || Desc.Width != m_Desc.Width || Desc.Height != m_Desc.Height)
        return E_FAIL;

    m_bDirect = Desc.Usage & D3DUSAGE_RENDERTARGET;
    if (pViewport) {
        m_Viewport = *pViewport;
        if (m_Viewport.X + m_Viewport.Width > m_Desc.Width || m_Viewport.Y + m_Viewport.Height > m_Desc.Height)
            return D3DERR_INVALIDCALL;
    } else {
        m_Viewport.X = 0;
        m_Viewport.Y = 0;
        m_Viewport.Width = m_Desc.Width;
        m_Viewport.Height = m_Desc.Height;
        m_Viewport.MinZ = 0.0f;
        m_Viewport.MaxZ = 1.0f;
    }

    /* Make what is missing: at the first scene, and again after OnLostDevice */
    if (!m_pTarget && !m_bDirect) {
        if (FAILED(hr = m_pDevice->CreateRenderTarget(m_Desc.Width, m_Desc.Height, m_Desc.Format, D3DMULTISAMPLE_NONE, TRUE, &m_pTarget)))
            return hr;
    }
    if (!m_pDepth && m_Desc.DepthStencil) {
        if (FAILED(hr = m_pDevice->CreateDepthStencilSurface(m_Desc.Width, m_Desc.Height, m_Desc.DepthStencilFormat, D3DMULTISAMPLE_NONE, &m_pDepth)))
            return hr;
    }
    if (!m_dwOldState) {
        m_pDevice->BeginStateBlock();
        m_pDevice->SetViewport(&m_Viewport);
        m_pDevice->EndStateBlock(&m_dwOldState);
    }

    RELEASE(m_pOldTarget);
    RELEASE(m_pOldDepth);
    m_pDevice->CaptureStateBlock(m_dwOldState);
    m_pDevice->GetRenderTarget(&m_pOldTarget);
    m_pDevice->GetDepthStencilSurface(&m_pOldDepth);

    if (FAILED(hr = m_pDevice->SetRenderTarget(m_bDirect ? pSurface : m_pTarget, m_pDepth)))
        return hr;
    if (FAILED(hr = m_pDevice->SetViewport(&m_Viewport))) {
        m_pDevice->SetRenderTarget(m_pOldTarget, m_pOldDepth);
        RELEASE(m_pOldTarget);
        RELEASE(m_pOldDepth);
        return hr;
    }
    if (FAILED(hr = m_pDevice->BeginScene())) {
        m_pDevice->SetRenderTarget(m_pOldTarget, m_pOldDepth);
        m_pDevice->ApplyStateBlock(m_dwOldState);
        RELEASE(m_pOldTarget);
        RELEASE(m_pOldDepth);
        return hr;
    }

    m_pSurface = pSurface;
    pSurface->AddRef();
    return S_OK;
}

/* Ends the scene, copies it into the caller's surface if it was drawn into ours, and gives the device its old target, depth buffer and viewport back */
STDMETHODIMP CD3DXRenderToSurface::EndScene()
{
    if (!m_pSurface)
        return E_FAIL;

    m_pDevice->EndScene();
    if (!m_bDirect) {
        RECT Rect;

        Rect.left = m_Viewport.X;
        Rect.top = m_Viewport.Y;
        Rect.right = m_Viewport.X + m_Viewport.Width;
        Rect.bottom = m_Viewport.Y + m_Viewport.Height;
        /* only the viewport, to the same place: the first two numbers of a RECT are its upper left corner, a POINT */
        m_pDevice->CopyRects(m_pTarget, &Rect, 1, m_pSurface, (const POINT *) &Rect);
    }

    m_pDevice->SetRenderTarget(m_pOldTarget, m_pOldDepth);
    m_pDevice->ApplyStateBlock(m_dwOldState);
    RELEASE(m_pOldTarget);
    RELEASE(m_pOldDepth);
    RELEASE(m_pSurface);
    return S_OK;
}

/* To be called before the device is reset: lets go of everything that would not live through it. BeginScene makes it again, so OnResetDevice has nothing to do */
STDMETHODIMP CD3DXRenderToSurface::OnLostDevice()
{
    RELEASE(m_pTarget);
    RELEASE(m_pOldTarget);
    RELEASE(m_pDepth);
    RELEASE(m_pOldDepth);
    RELEASE(m_pSurface);
    if (m_dwOldState) {
        m_pDevice->DeleteStateBlock(m_dwOldState);
        m_dwOldState = 0;
    }
    return S_OK;
}

STDMETHODIMP CD3DXRenderToSurface::OnResetDevice()
{
    return S_OK;
}
