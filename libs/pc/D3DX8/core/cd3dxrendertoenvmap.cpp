/* cd3dxrendertoenvmap.cpp: draws the surroundings of a point into a cube texture or flat ones (the header says how it is used). Face ends the scene of the last side (EndScene) and begins that of the next
 * (BeginScene). For flat textures EndScene also calls Render, which draws the finished side with a mesh into its place in them; Setup makes these meshes when they are first needed.
 * Microsoft's own part of D3DX; written from the library's code. Nothing of it is in the game: only code that the linker removed asks for it. */
#include <string.h>
#include <math.h>
#include "cd3dxrendertoenvmap.h"

#define RELEASE(p)      if (p) { (p)->Release(); (p) = NULL; }

/* A corner of the meshes that bend a side into a flat texture */
struct ENVMAP_VERTEX {
    D3DXVECTOR3 Position;
    D3DCOLOR    Color;
    D3DXVECTOR2 Texture;
};

#define ENVMAP_VERTEX_FVF   (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1)

CD3DXRenderToEnvMap::CD3DXRenderToEnvMap()
{
    m_cRef = 1;
    m_pDevice = NULL;
    m_pTarget = NULL;
    m_pDepth = NULL;
    m_pOldTarget = NULL;
    m_pOldDepth = NULL;
    m_pCubeTexture = NULL;
    m_pSide = NULL;
    for (UINT i = 0; i < 2; i++) {
        m_pTextures[i] = NULL;
        m_pTargets[i] = NULL;
    }
    memset(m_Meshes, 0, sizeof(m_Meshes));
    m_Type = ENVMAP_NONE;
    m_dwOldState = 0;
    m_dwOldRenderState = 0;
    m_dwRenderState = 0;
    m_bScene = FALSE;
}

CD3DXRenderToEnvMap::~CD3DXRenderToEnvMap()
{
    OnLostDevice();
    RELEASE(m_pDevice);
}

/* Notes what is wanted. Size, mip levels and format are first changed to what the device can do, so GetDesc may give other values than were asked for */
HRESULT CD3DXRenderToEnvMap::Init(IDirect3DDevice8 *pDevice, UINT Size, UINT MipLevels, D3DFORMAT Format, BOOL DepthStencil, D3DFORMAT DepthStencilFormat)
{
    if (!pDevice)
        return D3DERR_INVALIDCALL;

    m_pDevice = pDevice;
    m_pDevice->AddRef();
    m_Desc.Size = Size;
    m_MipLevels = MipLevels;
    m_Desc.Format = Format;
    m_Desc.DepthStencil = DepthStencil;
    m_Desc.DepthStencilFormat = DepthStencilFormat;
    D3DXCheckTextureRequirements(m_pDevice, &m_Desc.Size, &m_Desc.Size, &m_MipLevels, 0, &m_Desc.Format, D3DPOOL_DEFAULT);

    m_Viewport.X = 0;
    m_Viewport.Y = 0;
    m_Viewport.Width = m_Desc.Size;
    m_Viewport.Height = m_Desc.Size;
    m_Viewport.MinZ = 0.0f;
    m_Viewport.MaxZ = 1.0f;
    return S_OK;
}

/* ---- One side of the cube (called by Face and End, below) */

/* The common part of the four Begin... below: saves the device's viewport, depth test, render target and depth buffer. End gives them back */
HRESULT CD3DXRenderToEnvMap::Begin()
{
    if (!m_dwOldState) {
        m_pDevice->BeginStateBlock();
        m_pDevice->SetViewport(&m_Viewport);
        m_pDevice->SetRenderState(D3DRS_ZENABLE, m_Desc.DepthStencil);
        m_pDevice->EndStateBlock(&m_dwOldState);
    }
    m_pDevice->CaptureStateBlock(m_dwOldState);
    m_pDevice->GetRenderTarget(&m_pOldTarget);
    m_pDevice->GetDepthStencilSurface(&m_pOldDepth);
    return S_OK;
}

/* Begins the scene for one side. It is drawn straight into the cube's side, or into m_pSide for the flat textures; if these are no render targets, into m_pTarget, which EndScene copies */
HRESULT CD3DXRenderToEnvMap::BeginScene(D3DCUBEMAP_FACES Face)
{
    HRESULT hr;
    IDirect3DSurface8 *pSurface = NULL;
    D3DSURFACE_DESC Desc;

    if (m_Type == ENVMAP_CUBE) {
        m_pCubeTexture->GetLevelDesc(0, &Desc);
    } else {
        if (!m_pSide) {
            if (FAILED(m_pDevice->CreateTexture(m_Desc.Size, m_Desc.Size, m_MipLevels, D3DUSAGE_RENDERTARGET, m_Desc.Format, D3DPOOL_DEFAULT, &m_pSide))) {
                if (FAILED(hr = m_pDevice->CreateTexture(m_Desc.Size, m_Desc.Size, m_MipLevels, 0, m_Desc.Format, D3DPOOL_DEFAULT, &m_pSide)))
                    return hr;
            }
        }
        m_pSide->GetLevelDesc(0, &Desc);
    }

    m_bSideDirect = Desc.Usage & D3DUSAGE_RENDERTARGET;
    if (!m_bSideDirect) {
        if (!m_pTarget) {
            if (FAILED(hr = m_pDevice->CreateRenderTarget(m_Desc.Size, m_Desc.Size, m_Desc.Format, D3DMULTISAMPLE_NONE, TRUE, &m_pTarget)))
                return hr;
        }
        pSurface = m_pTarget;
    } else if (m_Type == ENVMAP_CUBE) {
        m_pCubeTexture->GetCubeMapSurface(Face, 0, &pSurface);
    } else {
        m_pSide->GetSurfaceLevel(0, &pSurface);
    }

    if (!m_pDepth && m_Desc.DepthStencil) {
        if (FAILED(hr = m_pDevice->CreateDepthStencilSurface(m_Desc.Size, m_Desc.Size, m_Desc.DepthStencilFormat, D3DMULTISAMPLE_NONE, &m_pDepth)))
            return hr;
    }

    m_pDevice->SetRenderTarget(pSurface, m_pDepth);
    m_pDevice->SetViewport(&m_Viewport);
    if (m_bSideDirect)
        pSurface->Release();            /* the device holds it now; m_pTarget is kept for the next side */

    if (FAILED(hr = m_pDevice->BeginScene()))
        return hr;
    m_Face = Face;
    m_bScene = TRUE;
    return S_OK;
}

/* Ends the scene of the side that is being drawn and brings it where it belongs. Does nothing if there is none: so Face can call it before the first side */
HRESULT CD3DXRenderToEnvMap::EndScene()
{
    HRESULT hr;

    if (m_bScene) {
        if (FAILED(hr = m_pDevice->EndScene()))
            return hr;

        if (!m_bSideDirect) {
            IDirect3DSurface8 *pSurface;

            if (m_Type == ENVMAP_CUBE)
                hr = m_pCubeTexture->GetCubeMapSurface(m_Face, 0, &pSurface);
            else
                hr = m_pSide->GetSurfaceLevel(0, &pSurface);
            if (FAILED(hr))
                return hr;
            m_pDevice->CopyRects(m_pTarget, NULL, 0, pSurface, NULL);
            pSurface->Release();
        }

        if (m_Type != ENVMAP_CUBE) {
            if (m_MipLevels > 1)
                D3DXFilterTexture(m_pSide, NULL, 0, D3DX_DEFAULT);
            if (FAILED(hr = Render(m_Face)))
                return hr;
        }
        m_bScene = FALSE;
    }
    return S_OK;
}

/* ---- The object */

STDMETHODIMP CD3DXRenderToEnvMap::QueryInterface(REFIID iid, LPVOID *ppv)
{
    *ppv = NULL;
    if (iid == IID_IUnknown)
        *ppv = (IUnknown *) this;
    else if (iid == IID_ID3DXRenderToEnvMap)
        *ppv = (ID3DXRenderToEnvMap *) this;
    else
        return E_NOINTERFACE;

    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) CD3DXRenderToEnvMap::AddRef()
{
    return ++m_cRef;
}

/* (The pragma is there only for our compiler: the library calls the function that the compiler makes for `delete` here, ours would write it out. README.md, "Three things to know") */
#pragma inline_depth(0)
STDMETHODIMP_(ULONG) CD3DXRenderToEnvMap::Release()
{
    ULONG cRef = m_cRef--;

    if (cRef == 1)
        delete this;
    return cRef - 1;
}
#pragma inline_depth()

STDMETHODIMP CD3DXRenderToEnvMap::GetDevice(LPDIRECT3DDEVICE8 *ppDevice)
{
    if (!ppDevice)
        return D3DERR_INVALIDCALL;
    *ppDevice = m_pDevice;
    m_pDevice->AddRef();
    return S_OK;
}

STDMETHODIMP CD3DXRenderToEnvMap::GetDesc(D3DXRTE_DESC *pDesc)
{
    if (!pDesc)
        return D3DERR_INVALIDCALL;
    *pDesc = m_Desc;
    return S_OK;
}

/* The four ways to begin. Each takes textures of exactly the size and format that GetDesc gives, and fails if another Begin... has had no End yet (BeginCube with another error than the rest) */
STDMETHODIMP CD3DXRenderToEnvMap::BeginCube(LPDIRECT3DCUBETEXTURE8 pCubeTex)
{
    HRESULT hr;
    D3DSURFACE_DESC Desc;

    if (!pCubeTex)
        return D3DERR_INVALIDCALL;
    if (m_Type != ENVMAP_NONE)
        return D3DERR_INVALIDCALL;

    pCubeTex->GetLevelDesc(0, &Desc);
    if (Desc.Format != m_Desc.Format || Desc.Width != m_Desc.Size || Desc.Height != m_Desc.Size)
        return D3DERR_INVALIDCALL;

    if (FAILED(hr = Begin()))
        return hr;
    m_pCubeTexture = pCubeTex;
    pCubeTex->AddRef();
    m_Type = ENVMAP_CUBE;
    return S_OK;
}

STDMETHODIMP CD3DXRenderToEnvMap::BeginSphere(LPDIRECT3DTEXTURE8 pTex)
{
    HRESULT hr;
    D3DSURFACE_DESC Desc;

    if (!pTex)
        return D3DERR_INVALIDCALL;
    if (m_Type != ENVMAP_NONE)
        return E_FAIL;

    pTex->GetLevelDesc(0, &Desc);
    if (Desc.Format != m_Desc.Format || Desc.Width != m_Desc.Size || Desc.Height != m_Desc.Size)
        return D3DERR_INVALIDCALL;
    m_bDirect[0] = Desc.Usage & D3DUSAGE_RENDERTARGET;

    if (FAILED(hr = Begin()))
        return hr;
    m_pTextures[0] = pTex;
    pTex->AddRef();
    m_pTextures[1] = NULL;
    m_Type = ENVMAP_SPHERE;
    return S_OK;
}

/* One of the two textures may be NULL */
STDMETHODIMP CD3DXRenderToEnvMap::BeginHemisphere(LPDIRECT3DTEXTURE8 pTexZPos, LPDIRECT3DTEXTURE8 pTexZNeg)
{
    HRESULT hr;
    D3DSURFACE_DESC Desc;

    if (!pTexZPos && !pTexZNeg)
        return D3DERR_INVALIDCALL;
    if (m_Type != ENVMAP_NONE)
        return E_FAIL;

    if (pTexZPos) {
        pTexZPos->GetLevelDesc(0, &Desc);
        if (Desc.Format != m_Desc.Format)
            return D3DERR_INVALIDCALL;
        if (Desc.Width != m_Desc.Size || Desc.Height != m_Desc.Size)
            return D3DERR_INVALIDCALL;
        m_bDirect[0] = Desc.Usage & D3DUSAGE_RENDERTARGET;
    }
    if (pTexZNeg) {
        pTexZNeg->GetLevelDesc(0, &Desc);
        if (Desc.Format != m_Desc.Format)
            return D3DERR_INVALIDCALL;
        if (Desc.Width != m_Desc.Size || Desc.Height != m_Desc.Size)
            return D3DERR_INVALIDCALL;
        m_bDirect[1] = Desc.Usage & D3DUSAGE_RENDERTARGET;
    }

    if (FAILED(hr = Begin()))
        return hr;
    m_pTextures[0] = pTexZPos;
    m_pTextures[1] = pTexZNeg;
    if (m_pTextures[0])
        m_pTextures[0]->AddRef();
    if (m_pTextures[1])
        m_pTextures[1]->AddRef();
    m_Type = ENVMAP_HEMISPHERE;
    return S_OK;
}

STDMETHODIMP CD3DXRenderToEnvMap::BeginParabolic(LPDIRECT3DTEXTURE8 pTexZPos, LPDIRECT3DTEXTURE8 pTexZNeg)
{
    HRESULT hr;
    D3DSURFACE_DESC Desc;

    if (!pTexZPos && !pTexZNeg)
        return D3DERR_INVALIDCALL;
    if (m_Type != ENVMAP_NONE)
        return E_FAIL;

    if (pTexZPos) {
        pTexZPos->GetLevelDesc(0, &Desc);
        if (Desc.Format != m_Desc.Format)
            return D3DERR_INVALIDCALL;
        if (Desc.Width != m_Desc.Size || Desc.Height != m_Desc.Size)
            return D3DERR_INVALIDCALL;
        m_bDirect[0] = Desc.Usage & D3DUSAGE_RENDERTARGET;
    }
    if (pTexZNeg) {
        pTexZNeg->GetLevelDesc(0, &Desc);
        if (Desc.Format != m_Desc.Format)
            return D3DERR_INVALIDCALL;
        if (Desc.Width != m_Desc.Size || Desc.Height != m_Desc.Size)
            return D3DERR_INVALIDCALL;
        m_bDirect[1] = Desc.Usage & D3DUSAGE_RENDERTARGET;
    }

    if (FAILED(hr = Begin()))
        return hr;
    m_pTextures[0] = pTexZPos;
    m_pTextures[1] = pTexZNeg;
    if (m_pTextures[0])
        m_pTextures[0]->AddRef();
    if (m_pTextures[1])
        m_pTextures[1]->AddRef();
    m_Type = ENVMAP_PARABOLIC;
    return S_OK;
}

/* Finishes the last side and begins the next one. The caller then draws the scene as seen in that direction */
STDMETHODIMP CD3DXRenderToEnvMap::Face(D3DCUBEMAP_FACES Face)
{
    HRESULT hr;

    if (FAILED(hr = EndScene()))
        return hr;
    if (FAILED(hr = BeginScene(Face)))
        return hr;
    return S_OK;
}

/* Finishes the last side, gives the device its old target and states back, and copies the flat textures that could not be drawn into */
STDMETHODIMP CD3DXRenderToEnvMap::End()
{
    HRESULT hr;

    if (FAILED(hr = EndScene()))
        return hr;

    m_pDevice->SetRenderTarget(m_pOldTarget, m_pOldDepth);
    m_pDevice->ApplyStateBlock(m_dwOldState);
    RELEASE(m_pOldTarget);
    RELEASE(m_pOldDepth);

    if (m_Type == ENVMAP_CUBE) {
        RELEASE(m_pCubeTexture);
    } else {
        for (UINT i = 0; i < 2; i++) {
            if (m_pTextures[i]) {
                if (!m_bDirect[i] && m_pTargets[i]) {
                    IDirect3DSurface8 *pSurface;

                    m_pTextures[i]->GetSurfaceLevel(0, &pSurface);
                    m_pDevice->CopyRects(m_pTargets[i], NULL, 0, pSurface, NULL);
                    RELEASE(pSurface);
                }
                RELEASE(m_pTextures[i]);
            }
        }
    }
    m_Type = ENVMAP_NONE;
    return S_OK;
}

/* To be called before the device is reset: lets go of all surfaces, state blocks and meshes. They are made again when they are needed, so OnResetDevice has nothing to do */
STDMETHODIMP CD3DXRenderToEnvMap::OnLostDevice()
{
    UINT i, j;

    if (m_pDevice) {
        if (m_dwOldState) {
            m_pDevice->DeleteStateBlock(m_dwOldState);
            m_dwOldState = 0;
        }
        if (m_dwOldRenderState) {
            m_pDevice->DeleteStateBlock(m_dwOldRenderState);
            m_dwOldRenderState = 0;
        }
        if (m_dwRenderState) {
            m_pDevice->DeleteStateBlock(m_dwRenderState);
            m_dwRenderState = 0;
        }
    }
    RELEASE(m_pTarget);
    RELEASE(m_pDepth);
    RELEASE(m_pOldTarget);
    RELEASE(m_pOldDepth);
    RELEASE(m_pCubeTexture);
    RELEASE(m_pSide);
    for (i = 0; i < 2; i++) {
        RELEASE(m_pTextures[i]);
        RELEASE(m_pTargets[i]);
    }
    for (i = 0; i < ENVMAP_TYPES; i++) {
        for (j = 0; j < 2; j++) {
            RELEASE(m_Meshes[i][j].pVertices);
            RELEASE(m_Meshes[i][j].pIndices);
        }
    }
    return S_OK;
}

STDMETHODIMP CD3DXRenderToEnvMap::OnResetDevice()
{
    return S_OK;
}

/* ---- The flat textures */

/* Bends the finished side in m_pSide into the flat textures: draws the part of each mesh that shows this side, with m_pSide as its texture. Six calls, one for each side, fill the textures */
HRESULT CD3DXRenderToEnvMap::Render(D3DCUBEMAP_FACES Face)
{
    HRESULT hr;
    UINT i;
    DWORD Type = m_Type;

    if (!m_Meshes[Type][0].pVertices) {
        if (FAILED(hr = Setup()))
            return hr;
    }

    /* The same states are recorded twice, as in Begin of cd3dxsprite.cpp: once as a list of what to save, once with the values for this drawing */
    if (!m_dwOldRenderState || !m_dwRenderState) {
        for (i = 0; i < 2; i++) {
            m_pDevice->BeginStateBlock();
            m_pDevice->SetVertexShader(ENVMAP_VERTEX_FVF);
            m_pDevice->SetPixelShader(0);
            m_pDevice->SetViewport(&m_Viewport);

            /* -1 .. 1 fills the whole target, moved by half a pixel because Direct3D 8 puts whole screen coordinates on the centres of pixels */
            D3DXMATRIX m;
            float fHalf = 1.0f / m_Desc.Size;

            D3DXMatrixOrthoOffCenterRH(&m, fHalf - 1.0f, fHalf + 1.0f, -1.0f - fHalf, 1.0f - fHalf, 0.0f, 2.0f);
            m_pDevice->SetTransform(D3DTS_PROJECTION, &m);
            D3DXMatrixLookAtRH(&m, &D3DXVECTOR3(0.0f, 0.0f, 1.0f), &D3DXVECTOR3(0.0f, 0.0f, 0.0f), &D3DXVECTOR3(0.0f, 1.0f, 0.0f));
            m_pDevice->SetTransform(D3DTS_VIEW, &m);
            D3DXMatrixIdentity(&m);
            m_pDevice->SetTransform(D3DTS_WORLD, &m);

            m_pDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
            m_pDevice->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
            m_pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            m_pDevice->SetRenderState(D3DRS_WRAP0, 0);
            m_pDevice->SetRenderState(D3DRS_CLIPPING, TRUE);
            m_pDevice->SetRenderState(D3DRS_VERTEXBLEND, D3DVBF_DISABLE);
            m_pDevice->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
            m_pDevice->SetRenderState(D3DRS_PATCHSEGMENTS, 1);
            m_pDevice->SetRenderState(D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE);
            m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
            m_pDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
            m_pDevice->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
            m_pDevice->SetRenderState(D3DRS_STENCILENABLE, FALSE);
            m_pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
            m_pDevice->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);

            m_pDevice->SetTextureStageState(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
            m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
            m_pDevice->SetTextureStageState(0, D3DTSS_COLORARG2, D3DTA_DIFFUSE);
            m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAOP, D3DTOP_MODULATE);
            m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG1, D3DTA_TEXTURE);
            m_pDevice->SetTextureStageState(0, D3DTSS_ALPHAARG2, D3DTA_DIFFUSE);
            m_pDevice->SetTextureStageState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);
            m_pDevice->SetTextureStageState(1, D3DTSS_ALPHAOP, D3DTOP_DISABLE);
            m_pDevice->SetTextureStageState(0, D3DTSS_MAGFILTER, D3DTEXF_LINEAR);
            m_pDevice->SetTextureStageState(0, D3DTSS_MINFILTER, D3DTEXF_LINEAR);
            m_pDevice->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_LINEAR);
            m_pDevice->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            m_pDevice->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            m_pDevice->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            m_pDevice->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);

            if (!i) {
                m_pDevice->SetTexture(0, NULL);
                m_pDevice->SetStreamSource(0, NULL, 0);
                m_pDevice->SetIndices(NULL, 0);
            }
            m_pDevice->EndStateBlock(i ? &m_dwRenderState : &m_dwOldRenderState);
        }
    }

    m_pDevice->CaptureStateBlock(m_dwOldRenderState);
    m_pDevice->ApplyStateBlock(m_dwRenderState);

    for (i = 0; i < 2; i++) {
        if (m_pTextures[i]) {
            ENVMAP_MESH *pMesh = &m_Meshes[Type][i];
            ENVMAP_SIDE *pSide = &pMesh->Sides[Face];

            if (pSide->cIndices) {
                if (m_bDirect[i]) {
                    IDirect3DSurface8 *pSurface;

                    m_pTextures[i]->GetSurfaceLevel(0, &pSurface);
                    m_pDevice->SetRenderTarget(pSurface, NULL);
                    RELEASE(pSurface);
                } else {
                    if (!m_pTargets[i]) {
                        if (FAILED(hr = m_pDevice->CreateRenderTarget(m_Desc.Size, m_Desc.Size, m_Desc.Format, D3DMULTISAMPLE_NONE, TRUE, &m_pTargets[i])))
                            goto Done;
                    }
                    m_pDevice->SetRenderTarget(m_pTargets[i], NULL);
                }

                m_pDevice->SetViewport(&m_Viewport);
                m_pDevice->SetStreamSource(0, pMesh->pVertices, sizeof(ENVMAP_VERTEX));
                m_pDevice->SetIndices(pMesh->pIndices, 0);
                m_pDevice->SetTexture(0, m_pSide);
                m_pDevice->BeginScene();
                m_pDevice->DrawIndexedPrimitive(D3DPT_TRIANGLELIST, pSide->uFirstVertex, pSide->cVertices, pSide->uFirstIndex, pSide->cIndices / 3);
                m_pDevice->EndScene();
            }
        }
    }
    hr = S_OK;

Done:
    m_pDevice->ApplyStateBlock(m_dwOldRenderState);
    return hr;
}

/* Where a direction (pV, a vector of length 1) is found in a flat texture: pOut->x and y from -1 to 1, z the depth in the mesh. uTexture 0 is the half with positive z, 1 the other.
 * (This z is turned round against the cube's: Setup puts the side POSITIVE_Z at z = -1)
 *   sphere        the place on a mirroring ball where the eye, looking along the z axis, sees this direction
 *   hemisphere    x and y as they are
 *   paraboloid    x and y divided by 1 + |z| on the half that belongs to the texture: the reflection in a parabola */
void CD3DXRenderToEnvMap::Project(D3DXVECTOR3 *pOut, D3DXVECTOR3 *pV, UINT Type, UINT uTexture)
{
    float f;

    switch (Type) {
    case ENVMAP_SPHERE:
        pOut->z = sqrtf(pV->z * 0.5f + 0.5f);
        f = 0.5f / pOut->z;
        pOut->x = pV->x * f;
        pOut->y = pV->y * f;
        break;
    case ENVMAP_HEMISPHERE:
        if (uTexture == 0) {
            pOut->x = pV->x;
            pOut->y = pV->y;
            pOut->z = pV->z;
        } else {
            pOut->x = pV->x;
            pOut->y = pV->y;
            pOut->z = -pV->z;
        }
        break;
    case ENVMAP_PARABOLIC:
        if (uTexture == 0) {
            f = 0.5f / ((pV->z + 1.0f) * 0.5f);
            pOut->x = pV->x * f;
            pOut->y = pV->y * f;
            pOut->z = pV->z;
        } else {
            f = 0.5f / (0.5f - pV->z * 0.5f);
            pOut->x = pV->x * f;
            pOut->y = pV->y * f;
            pOut->z = -pV->z;
        }
        break;
    }
}

/* Makes the meshes for the flat textures of this type: one for each texture, with a part for each side of the cube. All goes twice, first to count and then to write.
 *
 * A side is a square. A point on it is found from the middles of its edges and its own middle: (from Edge0 to Edge1 by u) + (from Edge2 to Edge3 by v) - Middle. Each side is divided into SIDE_STEPS times
 * SIDE_STEPS squares; of these only those are made that the texture shows, and some more, so that the meshes reach over the rim: one square beyond the side's middle line (7, 9) for the hemisphere, four (4, 12) for
 * the paraboloid. What lies over the rim is pushed out of the image (hemisphere) or gets alpha 0 (paraboloid). The side that the ball shows all along its rim has its own mesh: rings round the middle.
 *
 * NOT EQUAL to the library's code, so this text is not proven: 3,887 bytes against 3,892, at two places. In the rings, where vAt and vTexture are mixed out of vRim and the middle, the library multiplies the share by
 * the difference and ours the difference by the share (a few instructions). And at the end of the grid the library works out (6 * v1 - 6 * v0) * (u1 - u0), and ours 6 * ((v1 - v0) * (u1 - u0)). Everything else is
 * equal. By reading both do the same; ours was never run. The game does not have this function: the linker left it out. Tried: some 5,000 wordings of the sum and 1,700 of the mixing. If 6 * v1 and 6 * v0 go through
 * an array, the compiler does the sum in the library's way, but in other registers; what the original had there we do not know */
#define SIDE_STEPS 16

HRESULT CD3DXRenderToEnvMap::Setup()
{
    HRESULT hr;
    DWORD Type = m_Type;
    UINT cTextures = Type == ENVMAP_SPHERE ? 1 : 2;

    for (UINT uTexture = 0; uTexture < cTextures; uTexture++) {
        ENVMAP_VERTEX *pVertex = NULL;
        WORD *pIndex = NULL;

        for (UINT uPass = 0; uPass < 2; uPass++) {
            UINT uVertex = 0;
            UINT uIndex = 0;

            for (UINT uSide = 0; uSide < 6; uSide++) {
                D3DXVECTOR3 vEdge0, vEdge1, vEdge2, vEdge3, vMiddle;
                UINT u0, u1, v0, v1;                /* the squares from, to */
                UINT uShape;                        /* 0: a grid. 1: rings round the middle */
                UINT u, v;

                if (uPass > 0) {
                    m_Meshes[Type][uTexture].Sides[uSide].uFirstVertex = uVertex;
                    m_Meshes[Type][uTexture].Sides[uSide].uFirstIndex = uIndex;
                }

                switch (uSide) {
                case D3DCUBEMAP_FACE_POSITIVE_X:
                    vEdge0 = D3DXVECTOR3(1.0f, 0.0f, 1.0f);
                    vEdge1 = D3DXVECTOR3(1.0f, 0.0f, -1.0f);
                    vEdge2 = D3DXVECTOR3(1.0f, -1.0f, 0.0f);
                    vEdge3 = D3DXVECTOR3(1.0f, 1.0f, 0.0f);
                    vMiddle = D3DXVECTOR3(1.0f, 0.0f, 0.0f);
                    break;
                case D3DCUBEMAP_FACE_NEGATIVE_X:
                    vEdge0 = D3DXVECTOR3(-1.0f, 0.0f, -1.0f);
                    vEdge1 = D3DXVECTOR3(-1.0f, 0.0f, 1.0f);
                    vEdge2 = D3DXVECTOR3(-1.0f, -1.0f, 0.0f);
                    vEdge3 = D3DXVECTOR3(-1.0f, 1.0f, 0.0f);
                    vMiddle = D3DXVECTOR3(-1.0f, 0.0f, 0.0f);
                    break;
                case D3DCUBEMAP_FACE_POSITIVE_Y:
                    vEdge0 = D3DXVECTOR3(1.0f, 1.0f, 0.0f);
                    vEdge1 = D3DXVECTOR3(-1.0f, 1.0f, 0.0f);
                    vEdge2 = D3DXVECTOR3(0.0f, 1.0f, -1.0f);
                    vEdge3 = D3DXVECTOR3(0.0f, 1.0f, 1.0f);
                    vMiddle = D3DXVECTOR3(0.0f, 1.0f, 0.0f);
                    break;
                case D3DCUBEMAP_FACE_NEGATIVE_Y:
                    vEdge0 = D3DXVECTOR3(1.0f, -1.0f, 0.0f);
                    vEdge1 = D3DXVECTOR3(-1.0f, -1.0f, 0.0f);
                    vEdge2 = D3DXVECTOR3(0.0f, -1.0f, 1.0f);
                    vEdge3 = D3DXVECTOR3(0.0f, -1.0f, -1.0f);
                    vMiddle = D3DXVECTOR3(0.0f, -1.0f, 0.0f);
                    break;
                case D3DCUBEMAP_FACE_POSITIVE_Z:
                    vEdge0 = D3DXVECTOR3(1.0f, 0.0f, -1.0f);
                    vEdge1 = D3DXVECTOR3(-1.0f, 0.0f, -1.0f);
                    vEdge2 = D3DXVECTOR3(0.0f, -1.0f, -1.0f);
                    vEdge3 = D3DXVECTOR3(0.0f, 1.0f, -1.0f);
                    vMiddle = D3DXVECTOR3(0.0f, 0.0f, -1.0f);
                    break;
                case D3DCUBEMAP_FACE_NEGATIVE_Z:
                    vEdge0 = D3DXVECTOR3(-1.0f, 0.0f, 1.0f);
                    vEdge1 = D3DXVECTOR3(1.0f, 0.0f, 1.0f);
                    vEdge2 = D3DXVECTOR3(0.0f, -1.0f, 1.0f);
                    vEdge3 = D3DXVECTOR3(0.0f, 1.0f, 1.0f);
                    vMiddle = D3DXVECTOR3(0.0f, 0.0f, 1.0f);
                    break;
                }

                /* Which part of the side does the texture need? The ball sees all; of the others each sees what lies on its half, and a little more */
                switch (Type) {
                case ENVMAP_SPHERE:
                    uShape = uSide == D3DCUBEMAP_FACE_POSITIVE_Z;
                    u0 = 0;
                    u1 = SIDE_STEPS;
                    v0 = 0;
                    v1 = SIDE_STEPS;
                    break;
                case ENVMAP_HEMISPHERE:
                    uShape = 0;
                    switch (uTexture) {
                    case 0:
                        u0 = vEdge0.z < 0.0f ? 7 : 0;
                        u1 = vEdge1.z < 0.0f ? 9 : SIDE_STEPS;
                        v0 = vEdge2.z < 0.0f ? 7 : 0;
                        v1 = vEdge3.z < 0.0f ? 9 : SIDE_STEPS;
                        break;
                    case 1:
                        u0 = vEdge0.z > 0.0f ? 7 : 0;
                        u1 = vEdge1.z > 0.0f ? 9 : SIDE_STEPS;
                        v0 = vEdge2.z > 0.0f ? 7 : 0;
                        v1 = vEdge3.z > 0.0f ? 9 : SIDE_STEPS;
                        break;
                    }
                    break;
                case ENVMAP_PARABOLIC:
                    uShape = 0;
                    switch (uTexture) {
                    case 0:
                        if (uSide == D3DCUBEMAP_FACE_POSITIVE_Z) {
                            v1 = v0 = u1 = u0 = 0;
                        } else {
                            u0 = vEdge0.z < 0.0f ? 4 : 0;
                            u1 = vEdge1.z < 0.0f ? 12 : SIDE_STEPS;
                            v0 = vEdge2.z < 0.0f ? 4 : 0;
                            v1 = vEdge3.z < 0.0f ? 12 : SIDE_STEPS;
                        }
                        break;
                    case 1:
                        if (uSide == D3DCUBEMAP_FACE_NEGATIVE_Z) {
                            v1 = v0 = u1 = u0 = 0;
                        } else {
                            u0 = vEdge0.z > 0.0f ? 4 : 0;
                            u1 = vEdge1.z > 0.0f ? 12 : SIDE_STEPS;
                            v0 = vEdge2.z > 0.0f ? 4 : 0;
                            v1 = vEdge3.z > 0.0f ? 12 : SIDE_STEPS;
                        }
                        break;
                    }
                    break;
                }

                if (v0 != v1 && u0 != u1) {
                    switch (uShape) {
                    case 0:
                        if (uPass > 0) {
                            for (v = v0; v <= v1; v++) {
                                D3DXVECTOR2 vAt;                /* on the side, from 0 to 1 */
                                D3DXVECTOR3 vU, vV;

                                vAt.y = v * (1.0f / SIDE_STEPS);
                                D3DXVec3Lerp(&vV, &vEdge2, &vEdge3, vAt.y);
                                for (u = u0; u <= u1; u++) {
                                    D3DXVECTOR3 vPoint;

                                    vAt.x = u * (1.0f / SIDE_STEPS);
                                    D3DXVec3Lerp(&vU, &vEdge0, &vEdge1, vAt.x);
                                    D3DXVec3Normalize(&vPoint, &(vU + vV - vMiddle));
                                    Project(&pVertex->Position, &vPoint, Type, uTexture);
                                    pVertex->Color = 0xffffffff;
                                    pVertex->Texture.x = 1.0f - vAt.x;
                                    pVertex->Texture.y = 1.0f - vAt.y;

                                    /* belongs to the other half */
                                    if ((vPoint.z < 0.0f && uTexture == 0) || (vPoint.z > 0.0f && uTexture == 1)) {
                                        if (Type == ENVMAP_PARABOLIC)
                                            pVertex->Color = 0x00ffffff;
                                        if (Type == ENVMAP_HEMISPHERE)
                                            pVertex->Position *= 2.0f;
                                    }
                                    pVertex++;
                                }
                            }
                            for (v = v0; v < v1; v++) {
                                for (u = u0; u < u1; u++) {
                                    pIndex[0] = (WORD) uVertex + (WORD) ((v - v0) * (u1 - u0 + 1) + (u - u0));
                                    pIndex[1] = pIndex[0] + (WORD) (u1 - u0 + 1);
                                    pIndex[2] = pIndex[0] + 1;
                                    pIndex[3] = pIndex[2];
                                    pIndex[4] = pIndex[1];
                                    pIndex[5] = pIndex[1] + 1;
                                    pIndex += 6;
                                }
                            }
                        }
                        uVertex += (v1 - v0 + 1) * (u1 - u0 + 1);
                        uIndex += 6 * (v1 - v0) * (u1 - u0);
                        break;

                    case 1:
                        if (uPass > 0) {
                            u1 >>= 1;           /* (so the buffers have more room than is used) */
                            for (UINT uEdge = 0; uEdge < 4; uEdge++) {
                                D3DXVECTOR2 vFrom, vTo;

                                switch (uEdge) {
                                case 0: vFrom = D3DXVECTOR2(0.0f, 0.0f); vTo = D3DXVECTOR2(1.0f, 0.0f); break;
                                case 1: vFrom = D3DXVECTOR2(1.0f, 0.0f); vTo = D3DXVECTOR2(1.0f, 1.0f); break;
                                case 2: vFrom = D3DXVECTOR2(1.0f, 1.0f); vTo = D3DXVECTOR2(0.0f, 1.0f); break;
                                case 3: vFrom = D3DXVECTOR2(0.0f, 1.0f); vTo = D3DXVECTOR2(0.0f, 0.0f); break;
                                }

                                for (v = 0; v <= v1; v++) {
                                    D3DXVECTOR2 vRim;
                                    D3DXVECTOR3 vU, vV;

                                    D3DXVec2Lerp(&vRim, &vFrom, &vTo, v * (1.0f / SIDE_STEPS));
                                    for (u = 0; u < u1; u++) {
                                        D3DXVECTOR2 vAt, vTexture;
                                        D3DXVECTOR3 vPoint;
                                        float f = (float) u / (float) (u1 - 1);

                                        /* the innermost ring stays a little away from the middle: there the ball has no direction */
                                        D3DXVec2Lerp(&vAt, &vRim, &D3DXVECTOR2(0.5f, 0.5f), f * 0.99f);
                                        D3DXVec3Lerp(&vU, &vEdge0, &vEdge1, vAt.x);
                                        D3DXVec3Lerp(&vV, &vEdge2, &vEdge3, vAt.y);
                                        D3DXVec2Lerp(&vTexture, &vRim, &D3DXVECTOR2(0.5f, 0.5f), f);
                                        D3DXVec3Normalize(&vPoint, &(vU + vV - vMiddle));
                                        Project(&pVertex->Position, &vPoint, Type, uTexture);
                                        pVertex->Color = 0xffffffff;
                                        pVertex->Texture.x = 1.0f - vTexture.x;
                                        pVertex->Texture.y = 1.0f - vTexture.y;
                                        pVertex++;
                                    }

                                    D3DXVec3Lerp(&vU, &vEdge0, &vEdge1, vRim.x);
                                    D3DXVec3Lerp(&vV, &vEdge2, &vEdge3, vRim.y);
                                    pVertex->Position = vU + vV - vMiddle;
                                    pVertex->Color = 0xffffffff;
                                    pVertex->Texture.x = 0.5f;
                                    pVertex->Texture.y = 0.5f;
                                    pVertex++;
                                }
                                for (v = 0; v < v1; v++) {
                                    for (u = 0; u < u1; u++) {
                                        pIndex[0] = (WORD) uVertex + (WORD) ((uEdge * (v1 + 1) + v) * (u1 + 1) + u);
                                        pIndex[1] = pIndex[0] + (WORD) (u1 + 1);
                                        pIndex[2] = pIndex[0] + 1;
                                        pIndex[3] = pIndex[2];
                                        pIndex[4] = pIndex[1];
                                        pIndex[5] = pIndex[1] + 1;
                                        pIndex += 6;
                                    }
                                }
                            }
                        }
                        uVertex += 4 * (v1 + 1) * (u1 + 1);
                        uIndex += 4 * v1 * u1 * 6;
                        break;
                    }
                }

                if (uPass > 0) {
                    m_Meshes[Type][uTexture].Sides[uSide].cVertices = uVertex - m_Meshes[Type][uTexture].Sides[uSide].uFirstVertex;
                    m_Meshes[Type][uTexture].Sides[uSide].cIndices = uIndex - m_Meshes[Type][uTexture].Sides[uSide].uFirstIndex;
                }
            }

            switch (uPass) {
            case 0:
                if (FAILED(hr = m_pDevice->CreateVertexBuffer(uVertex * sizeof(ENVMAP_VERTEX), D3DUSAGE_WRITEONLY, ENVMAP_VERTEX_FVF, D3DPOOL_MANAGED, &m_Meshes[Type][uTexture].pVertices)))
                    return hr;
                if (FAILED(hr = m_Meshes[Type][uTexture].pVertices->Lock(0, 0, (BYTE **) &pVertex, 0)))
                    return hr;
                if (FAILED(hr = m_pDevice->CreateIndexBuffer(uIndex * sizeof(WORD), D3DUSAGE_WRITEONLY, D3DFMT_INDEX16, D3DPOOL_MANAGED, &m_Meshes[Type][uTexture].pIndices)))
                    return hr;
                if (FAILED(hr = m_Meshes[Type][uTexture].pIndices->Lock(0, 0, (BYTE **) &pIndex, 0)))
                    return hr;
                break;
            case 1:
                m_Meshes[Type][uTexture].pVertices->Unlock();
                m_Meshes[Type][uTexture].pIndices->Unlock();
                break;
            }
        }
    }
    return S_OK;
}
