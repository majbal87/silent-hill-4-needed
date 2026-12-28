/* cd3dxrendertoenvmap.h: draws the surroundings of a point into an environment map: a cube texture, or one or two flat textures that stand for it (ID3DXRenderToEnvMap of the SDK's d3dx8core.h). For the flat ones
 * each side of the cube is drawn into a texture of its own first, and that is then bent into the flat texture with a mesh.
 * How it is used: one of BeginCube, BeginSphere, BeginHemisphere and BeginParabolic; then for each of the six sides Face, and the caller draws the scene as seen in that direction; at last End.
 * The names of the class and its functions are those of d3dx8.lib (cd3dxrendertoenvmap.obj), the names of the members and of the two structures are ours. */
#ifndef CD3DXRENDERTOENVMAP_H
#define CD3DXRENDERTOENVMAP_H

#include <windows.h>
#include <d3dx8.h>

/* What is being drawn (m_Type) */
#define ENVMAP_NONE         0
#define ENVMAP_CUBE         1
#define ENVMAP_SPHERE       2           /* one texture: a mirroring ball */
#define ENVMAP_HEMISPHERE   3           /* two: the half in front and the half behind, each looked at along its axis from far away */
#define ENVMAP_PARABOLIC    4           /* two: as they look in a mirror in the shape of a parabola */
#define ENVMAP_TYPES        5

/* The part of a mesh that shows one side of the cube */
struct ENVMAP_SIDE {
    UINT uFirstVertex;                  /* +0 */
    UINT cVertices;                     /* +4 */
    UINT uFirstIndex;                   /* +8 */
    UINT cIndices;                      /* +c */
};

struct ENVMAP_MESH {
    IDirect3DVertexBuffer8 *pVertices;  /* +00 */
    IDirect3DIndexBuffer8  *pIndices;   /* +04 */
    ENVMAP_SIDE             Sides[6];   /* +08 */
};

class CD3DXRenderToEnvMap : public ID3DXRenderToEnvMap {
    ULONG                   m_cRef;                 /* +004: reference count */
    IDirect3DDevice8       *m_pDevice;              /* +008 */
    D3DXRTE_DESC            m_Desc;                 /* +00c */
    UINT                    m_MipLevels;            /* +01c */
    IDirect3DSurface8      *m_pTarget;              /* +020: our own render target for a side, copied afterwards; used if the texture itself is none */
    IDirect3DSurface8      *m_pDepth;               /* +024 */
    IDirect3DSurface8      *m_pOldTarget;           /* +028: what the device had before */
    IDirect3DSurface8      *m_pOldDepth;            /* +02c */
    IDirect3DTexture8      *m_pSide;                /* +030: our own: one side of the cube, before it is bent */
    IDirect3DCubeTexture8  *m_pCubeTexture;         /* +034: what is wanted: a cube, */
    IDirect3DTexture8      *m_pTextures[2];         /* +038: or flat ones */
    IDirect3DSurface8      *m_pTargets[2];          /* +040: as m_pTarget, for the flat ones */
    BOOL                    m_bDirect[2];           /* +048: the flat texture can be drawn into */
    ENVMAP_MESH             m_Meshes[ENVMAP_TYPES][2];      /* +050 */
    DWORD                   m_Type;                 /* +460 */
    D3DCUBEMAP_FACES        m_Face;                 /* +464: the side that is being drawn */
    BOOL                    m_bScene;               /* +468: between BeginScene and EndScene */
    BOOL                    m_bSideDirect;          /* +46c: the cube, or m_pSide, can be drawn into */
    DWORD                   m_dwOldState;           /* +470: a state block: viewport and depth test of the device as they were before Begin */
    D3DVIEWPORT8            m_Viewport;             /* +474 */
    DWORD                   m_dwOldRenderState;     /* +48c: a state block: the device's states as they were before Render */
    DWORD                   m_dwRenderState;        /* +490: a state block: the states that Render needs */

public:
    CD3DXRenderToEnvMap();
    ~CD3DXRenderToEnvMap();
    HRESULT Init(IDirect3DDevice8 *pDevice, UINT Size, UINT MipLevels, D3DFORMAT Format, BOOL DepthStencil, D3DFORMAT DepthStencilFormat);

    HRESULT Begin();
    HRESULT BeginScene(D3DCUBEMAP_FACES Face);
    HRESULT EndScene();
    HRESULT Render(D3DCUBEMAP_FACES Face);
    HRESULT Setup();
    void Project(D3DXVECTOR3 *pOut, D3DXVECTOR3 *pV, UINT Type, UINT uTexture);

    STDMETHOD(QueryInterface)(REFIID iid, LPVOID *ppv);
    STDMETHOD_(ULONG, AddRef)();
    STDMETHOD_(ULONG, Release)();
    STDMETHOD(GetDevice)(LPDIRECT3DDEVICE8 *ppDevice);
    STDMETHOD(GetDesc)(D3DXRTE_DESC *pDesc);
    STDMETHOD(BeginCube)(LPDIRECT3DCUBETEXTURE8 pCubeTex);
    STDMETHOD(BeginSphere)(LPDIRECT3DTEXTURE8 pTex);
    STDMETHOD(BeginHemisphere)(LPDIRECT3DTEXTURE8 pTexZPos, LPDIRECT3DTEXTURE8 pTexZNeg);
    STDMETHOD(BeginParabolic)(LPDIRECT3DTEXTURE8 pTexZPos, LPDIRECT3DTEXTURE8 pTexZNeg);
    STDMETHOD(Face)(D3DCUBEMAP_FACES Face);
    STDMETHOD(End)();
    STDMETHOD(OnLostDevice)();
    STDMETHOD(OnResetDevice)();
};

#endif
