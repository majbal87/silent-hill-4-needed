/* cd3dxsprite.cpp: flat images on the screen. Begin saves the device's states and sets those for sprites, Draw and DrawTransform draw one rectangle, End puts the old states back. A Draw outside of Begin and End
 * does both by itself. There are two ways to give the corners to the device (m_bScreen): already in screen coordinates, or in pixels, which a world matrix of ours turns into -1 .. 1.
 * Microsoft's own part of D3DX; written from the library's code. Nothing of it is in the game: only code that the linker removed asks for it. */
#include <string.h>
#include <math.h>
#include "cd3dxsprite.h"

/* A corner of the rectangle: the first for screen coordinates (m_bScreen), the second for a device that transforms. The names of the two structures are the library's */
struct SPRITE_TLVERTEX {
    D3DXVECTOR4 Position;
    D3DCOLOR    Color;
    D3DXVECTOR2 Texture;
};

struct SPRITE_VERTEX {
    D3DXVECTOR3 Position;
    D3DCOLOR    Color;
    D3DXVECTOR2 Texture;
};

#define SPRITE_TLVERTEX_FVF     (D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1)
#define SPRITE_VERTEX_FVF       (D3DFVF_XYZ | D3DFVF_DIFFUSE | D3DFVF_TEX1)

CD3DXSprite::CD3DXSprite()
{
    m_cRef = 1;
    m_pDevice = NULL;
    m_bBegun = FALSE;
    m_dwOldState = 0;
    m_dwSpriteState = 0;
}

CD3DXSprite::~CD3DXSprite()
{
    if (m_pDevice) {
        if (m_dwSpriteState)
            m_pDevice->DeleteStateBlock(m_dwSpriteState);
        if (m_dwOldState)
            m_pDevice->DeleteStateBlock(m_dwOldState);
        m_pDevice->Release();
    }
}

STDMETHODIMP CD3DXSprite::QueryInterface(REFIID iid, LPVOID *ppv)
{
    if (IsEqualIID(iid, IID_ID3DXSprite))
        *ppv = (ID3DXSprite *) this;
    else if (IsEqualIID(iid, IID_IUnknown))
        *ppv = (IUnknown *) this;
    else
        return E_NOINTERFACE;

    AddRef();
    return S_OK;
}

STDMETHODIMP_(ULONG) CD3DXSprite::AddRef()
{
    return ++m_cRef;
}

/* (The pragma is there only for our compiler: the library calls the function that the compiler makes for `delete` here, ours would write it out. README.md, "Three things to know") */
#pragma inline_depth(0)
STDMETHODIMP_(ULONG) CD3DXSprite::Release()
{
    if (--m_cRef == 0) {
        delete this;
        return 0;
    }
    return m_cRef;
}
#pragma inline_depth()

/* The second step of making a sprite (D3DXCreateSprite): asks the device what it can do. Screen coordinates are used where the driver clips such corners itself, and on a pure device */
HRESULT CD3DXSprite::Initialize(IDirect3DDevice8 *pDevice)
{
    D3DCAPS8 Caps;
    D3DDEVICE_CREATION_PARAMETERS Creation;

    if (!pDevice)
        return D3DERR_INVALIDCALL;

    m_pDevice = pDevice;
    m_pDevice->AddRef();
    m_pDevice->GetDeviceCaps(&Caps);
    m_pDevice->GetCreationParameters(&Creation);

    m_bScreen = (Caps.PrimitiveMiscCaps & D3DPMISCCAPS_CLIPTLVERTS) || (Creation.BehaviorFlags & D3DCREATE_PUREDEVICE);
    m_bBlend = (Caps.SrcBlendCaps & D3DPBLENDCAPS_SRCALPHA) && (Caps.DestBlendCaps & D3DPBLENDCAPS_INVSRCALPHA);
    return S_OK;
}

STDMETHODIMP CD3DXSprite::GetDevice(LPDIRECT3DDEVICE8 *ppDevice)
{
    if (!ppDevice)
        return D3DERR_INVALIDCALL;
    *ppDevice = m_pDevice;
    m_pDevice->AddRef();
    return S_OK;
}

/* Saves the device's states and sets those for sprites. Returns E_FAIL if there was a Begin without an End. The two state blocks are recorded at the first call, and again after OnLostDevice */
STDMETHODIMP CD3DXSprite::Begin()
{
    if (m_bBegun)
        return E_FAIL;

    if (!m_dwOldState) {
        /* The same states are recorded twice. Block 0 (m_dwOldState) is only a list of what to save: CaptureStateBlock below fills it with the device's own values. So it also has the world matrix, the texture and
         * the vertex stream, which Begin and Draw change. Block 1 (m_dwSpriteState) has the values for sprites */
        for (UINT i = 0; i < 2; i++) {
            m_pDevice->BeginStateBlock();
            m_pDevice->SetVertexShader(m_bScreen ? SPRITE_TLVERTEX_FVF : SPRITE_VERTEX_FVF);

            if (!m_bScreen) {
                D3DXMATRIX mIdentity;

                D3DXMatrixIdentity(&mIdentity);
                m_pDevice->SetTransform(D3DTS_VIEW, &mIdentity);
                m_pDevice->SetTransform(D3DTS_PROJECTION, &mIdentity);
                if (i == 0)
                    m_pDevice->SetTransform(D3DTS_WORLD, &mIdentity);
            }

            m_pDevice->SetRenderState(D3DRS_ZENABLE, FALSE);
            m_pDevice->SetRenderState(D3DRS_FILLMODE, D3DFILL_SOLID);
            m_pDevice->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
            m_pDevice->SetRenderState(D3DRS_WRAP0, 0);
            m_pDevice->SetRenderState(D3DRS_CLIPPING, TRUE);
            m_pDevice->SetRenderState(D3DRS_VERTEXBLEND, D3DVBF_DISABLE);
            m_pDevice->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
            m_pDevice->SetRenderState(D3DRS_PATCHSEGMENTS, 1);
            m_pDevice->SetRenderState(D3DRS_INDEXEDVERTEXBLENDENABLE, FALSE);
            if (!m_bScreen) {
                m_pDevice->SetRenderState(D3DRS_FOGENABLE, FALSE);
                m_pDevice->SetRenderState(D3DRS_SPECULARENABLE, FALSE);
                m_pDevice->SetRenderState(D3DRS_STENCILENABLE, FALSE);
                m_pDevice->SetRenderState(D3DRS_LIGHTING, FALSE);
                m_pDevice->SetRenderState(D3DRS_DIFFUSEMATERIALSOURCE, D3DMCS_COLOR1);
            }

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
            m_pDevice->SetTextureStageState(0, D3DTSS_MIPFILTER, D3DTEXF_NONE);
            m_pDevice->SetTextureStageState(0, D3DTSS_TEXCOORDINDEX, 0);
            m_pDevice->SetTextureStageState(0, D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP);
            m_pDevice->SetTextureStageState(0, D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP);
            m_pDevice->SetTextureStageState(0, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);

            if (m_bBlend) {
                m_pDevice->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
                m_pDevice->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
                m_pDevice->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
                m_pDevice->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
            } else {
                /* cannot blend: a pixel is drawn or not, by whether its alpha is at least 127 of 255 */
                m_pDevice->SetRenderState(D3DRS_ALPHATESTENABLE, TRUE);
                m_pDevice->SetRenderState(D3DRS_ALPHAFUNC, D3DCMP_GREATEREQUAL);
                m_pDevice->SetRenderState(D3DRS_ALPHAREF, 0x7f);
            }

            if (i == 0) {
                m_pDevice->SetTexture(0, NULL);
                m_pDevice->SetStreamSource(0, NULL, 0);
            }
            m_pDevice->EndStateBlock(i ? &m_dwSpriteState : &m_dwOldState);
        }
    }

    m_pDevice->CaptureStateBlock(m_dwOldState);
    m_pDevice->ApplyStateBlock(m_dwSpriteState);

    /* A world matrix from pixels (y down) to -1 .. 1 (y up). It moves everything by half a pixel to the left and up, because Direct3D 8 puts whole screen coordinates on the centres of pixels */
    if (!m_bScreen) {
        D3DVIEWPORT8 Viewport;
        D3DXMATRIX mWorld;

        m_pDevice->GetViewport(&Viewport);

        float fWidth = 1.0f / Viewport.Width;
        float fHeight = 1.0f / Viewport.Height;

        memset(mWorld, 0, sizeof(mWorld));
        mWorld._11 = fWidth * 2.0f;
        mWorld._41 = -fWidth - 1.0f;
        mWorld._22 = fHeight * -2.0f;
        mWorld._42 = fHeight + 1.0f;
        mWorld._44 = 1.0f;
        m_pDevice->SetTransform(D3DTS_WORLD, &mWorld);
    }

    m_bBegun = TRUE;
    return S_OK;
}

/* Draws the sprite scaled, turned round pRotationCenter and moved by pTranslation; each of these pointers, and pSrcRect, may be NULL. Rotation is in radians, positive is counter-clockwise on the screen. Only the
 * values that are given are filled in; the others are not looked at */
STDMETHODIMP CD3DXSprite::Draw(LPDIRECT3DTEXTURE8 pSrcTexture, CONST RECT *pSrcRect, CONST D3DXVECTOR2 *pScaling, CONST D3DXVECTOR2 *pRotationCenter, FLOAT Rotation, CONST D3DXVECTOR2 *pTranslation, D3DCOLOR Color)
{
    D3DXMATRIX mTransform;
    D3DXVECTOR3 vScaling, vRotationCenter, vTranslation;
    D3DXQUATERNION qRotation;

    if (pScaling) {
        vScaling.x = pScaling->x;
        vScaling.y = pScaling->y;
        vScaling.z = 1.0f;
    }
    if (pRotationCenter) {
        vRotationCenter.x = pRotationCenter->x;
        vRotationCenter.y = pRotationCenter->y;
        vRotationCenter.z = 0.0f;
    }
    if (Rotation != 0.0f) {
        qRotation.x = 0.0f;
        qRotation.y = 0.0f;
        qRotation.z = sinf(Rotation * -0.5f);
        qRotation.w = cosf(Rotation * -0.5f);
    }
    if (pTranslation) {
        vTranslation.x = pTranslation->x;
        vTranslation.y = pTranslation->y;
        vTranslation.z = 0.0f;
    }

    D3DXMatrixTransformation(&mTransform, NULL, NULL, pScaling ? &vScaling : NULL, pRotationCenter ? &vRotationCenter : NULL, Rotation != 0.0f ? &qRotation : NULL, pTranslation ? &vTranslation : NULL);
    return DrawTransform(pSrcTexture, pSrcRect, &mTransform, Color);
}

/* Draws the part pSrcRect of a texture (NULL: all of it). The rectangle has the size of that part in pixels, with its upper left corner at 0, 0, and pTransform (NULL: none) takes it to its place on the screen.
 * The texture's colours are multiplied by Color */
STDMETHODIMP CD3DXSprite::DrawTransform(LPDIRECT3DTEXTURE8 pSrcTexture, CONST RECT *pSrcRect, CONST D3DXMATRIX *pTransform, D3DCOLOR Color)
{
    HRESULT hr;
    D3DSURFACE_DESC Desc;
    RECT Rect;

    if (!pSrcTexture)
        return D3DERR_INVALIDCALL;

    pSrcTexture->GetLevelDesc(0, &Desc);
    if (pSrcRect) {
        Rect = *pSrcRect;
        if (Rect.left < 0 || Rect.left > Rect.right || Rect.left > (int) Desc.Width || Rect.top < 0 || Rect.top > Rect.bottom || Rect.top > (int) Desc.Height)
            return D3DERR_INVALIDCALL;
    } else {
        Rect.left = 0;
        Rect.top = 0;
        Rect.right = Desc.Width;
        Rect.bottom = Desc.Height;
    }

    /* Blending (or the alpha test) is switched on only if Color is not solid or the texture has one of these formats, which can have alpha. DXT1, which can have clear pixels too, and A2B10G10R10 are not among
     * them */
    BOOL bAlpha = (Color & 0xff000000) != 0xff000000;

    if (!bAlpha) {
        switch (Desc.Format) {
        case D3DFMT_A8R8G8B8:
        case D3DFMT_A1R5G5B5:
        case D3DFMT_A4R4G4B4:
        case D3DFMT_A8:
        case D3DFMT_A8R3G3B2:
        case D3DFMT_A8P8:
        case D3DFMT_P8:
        case D3DFMT_A8L8:
        case D3DFMT_A4L4:
        case D3DFMT_DXT2:
        case D3DFMT_DXT3:
        case D3DFMT_DXT4:
        case D3DFMT_DXT5:
            bAlpha = TRUE;
            break;
        }
    }

    BOOL bBegun = m_bBegun;

    if (!bBegun) {
        if (FAILED(hr = Begin()))
            return hr;
    }

    m_pDevice->SetTexture(0, pSrcTexture);
    m_pDevice->SetRenderState(m_bBlend ? D3DRS_ALPHABLENDENABLE : D3DRS_ALPHATESTENABLE, bAlpha);

    float fWidth = (float) (Rect.right - Rect.left);
    float fHeight = (float) (Rect.bottom - Rect.top);
    float fU = 1.0f / Desc.Width;
    float fV = 1.0f / Desc.Height;
    float u0 = Rect.left * fU;
    float u1 = Rect.right * fU;
    float v0 = Rect.top * fV;
    float v1 = Rect.bottom * fV;

    if (m_bScreen) {
        SPRITE_TLVERTEX Corners[4];

        Corners[0].Position = D3DXVECTOR4(0.0f, 0.0f, 0.0f, 1.0f);
        Corners[0].Color = Color;
        Corners[0].Texture = D3DXVECTOR2(u0, v0);
        Corners[1].Position = D3DXVECTOR4(0.0f, fHeight, 0.0f, 1.0f);
        Corners[1].Color = Color;
        Corners[1].Texture = D3DXVECTOR2(u0, v1);
        Corners[2].Position = D3DXVECTOR4(fWidth, fHeight, 0.0f, 1.0f);
        Corners[2].Color = Color;
        Corners[2].Texture = D3DXVECTOR2(u1, v1);
        Corners[3].Position = D3DXVECTOR4(fWidth, 0.0f, 0.0f, 1.0f);
        Corners[3].Color = Color;
        Corners[3].Texture = D3DXVECTOR2(u1, v0);

        /* D3DXVec3TransformCoord writes x, y and z only. The half pixel as in Begin */
        for (UINT i = 0; i < 4; i++) {
            if (pTransform)
                D3DXVec3TransformCoord((D3DXVECTOR3 *) &Corners[i].Position, (D3DXVECTOR3 *) &Corners[i].Position, pTransform);
            Corners[i].Position.x -= 0.5f;
            Corners[i].Position.y -= 0.5f;
            Corners[i].Position.z = 0.0f;
            Corners[i].Position.w = 1.0f;
        }
        m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, Corners, sizeof(SPRITE_TLVERTEX));
    } else {
        SPRITE_VERTEX Corners[4];

        Corners[0].Position = D3DXVECTOR3(0.0f, 0.0f, 0.0f);
        Corners[0].Color = Color;
        Corners[0].Texture = D3DXVECTOR2(u0, v0);
        Corners[1].Position = D3DXVECTOR3(0.0f, fHeight, 0.0f);
        Corners[1].Color = Color;
        Corners[1].Texture = D3DXVECTOR2(u0, v1);
        Corners[2].Position = D3DXVECTOR3(fWidth, fHeight, 0.0f);
        Corners[2].Color = Color;
        Corners[2].Texture = D3DXVECTOR2(u1, v1);
        Corners[3].Position = D3DXVECTOR3(fWidth, 0.0f, 0.0f);
        Corners[3].Color = Color;
        Corners[3].Texture = D3DXVECTOR2(u1, v0);

        if (pTransform) {
            for (UINT i = 0; i < 4; i++)
                D3DXVec3TransformCoord(&Corners[i].Position, &Corners[i].Position, pTransform);
        }
        m_pDevice->DrawPrimitiveUP(D3DPT_TRIANGLEFAN, 2, Corners, sizeof(SPRITE_VERTEX));
    }

    if (!bBegun) {
        if (FAILED(hr = End()))
            return hr;
    }
    return S_OK;
}

/* Puts back the states that Begin saved. Returns E_FAIL without a Begin */
STDMETHODIMP CD3DXSprite::End()
{
    if (!m_bBegun)
        return E_FAIL;

    m_pDevice->ApplyStateBlock(m_dwOldState);
    m_bBegun = FALSE;
    return S_OK;
}

/* To be called before the device is reset: state blocks do not live through a reset. Begin records them again, so OnResetDevice has nothing to do */
STDMETHODIMP CD3DXSprite::OnLostDevice()
{
    if (m_pDevice) {
        if (m_dwSpriteState) {
            m_pDevice->DeleteStateBlock(m_dwSpriteState);
            m_dwSpriteState = 0;
        }
        if (m_dwOldState) {
            m_pDevice->DeleteStateBlock(m_dwOldState);
            m_dwOldState = 0;
        }
    }
    return S_OK;
}

STDMETHODIMP CD3DXSprite::OnResetDevice()
{
    return S_OK;
}
