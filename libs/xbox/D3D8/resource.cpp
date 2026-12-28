// Direct3D, resource.cpp (name ours): how long textures, buffers and the like live. The game and Direct3D itself count apart how often they hold one, both in
// D3DResource::Common: the game with AddRef and Release, Direct3D while the resource is set in the device.
// When both counts are 0 the resource is destroyed. A surface that is part of a texture holds the texture once for each of the two kinds, as long as it is held
// itself.
#include "state.h"
#include "surface.h"

namespace D3D {

struct IUnknown { virtual HRESULT WINAPI QueryInterface(void *riid, void **ppvObject) = 0; virtual ULONG WINAPI AddRef() = 0; virtual ULONG WINAPI Release() = 0; };

// What a game has hung on a resource with SetPrivateData. That function is not in this program, so the list is always empty. The names are ours, after the PC's
// function.
struct PrivateData {
    PrivateData *pNext;
    D3DResource *pResource;                 // +4: whose it is
    BYTE Guid[16];
    DWORD Size;                             // +18
    DWORD Flags;                            // +1c
    IUnknown *pUnknown;                     // +20: from here on the data
};
#define D3DSPD_IUNKNOWN 0x00000001          // the data is a pointer to an object that is held

extern PrivateData *g_pPrivateData;
}
using namespace D3D;

// Takes everything that belongs to a resource out of the list.
void WINAPI D3D::FreePrivateData(D3DResource *pResource)
{
    PrivateData **ppLink = &g_pPrivateData;
    PrivateData *pEntry = g_pPrivateData;

    while (pEntry != NULL) {
        if (pEntry->pResource == pResource) {
            *ppLink = pEntry->pNext;
            if (pEntry->Flags & D3DSPD_IUNKNOWN)
                pEntry->pUnknown->Release();
            XMemFree(pEntry, MEMORY_D3D_OBJECT);
            pEntry = *ppLink;
        } else {
            ppLink = &pEntry->pNext;
            pEntry = pEntry->pNext;
        }
    }
}

// Frees a resource: waits until the chip no longer needs it, then frees its bytes, if they are its own, and its head. A surface without bytes of its own does
// not wait. The bytes of an index buffer lie behind its head and go with it.
extern "C" void WINAPI D3D_DestroyResource(D3DResource *pResource)
{
    DWORD Type = pResource->Common & D3DCOMMON_TYPE_MASK;

    if (Type != D3DCOMMON_TYPE_SURFACE || (pResource->Common & D3DCOMMON_OWNSDATA))
        D3D_BlockOnResource(pResource);
    FreePrivateData(pResource);

    if (Type == D3DCOMMON_TYPE_SURFACE) {
        if (pResource->Common & D3DCOMMON_OWNSDATA)
            XMemFree((void *)(pResource->Data | D3DADDRESS_CACHED), MEMORY_D3D_PICTURE_FREE);
    } else if (Type == D3DCOMMON_TYPE_PUSHBUFFER) {
        if (!(pResource->Common & D3DCOMMON_OWNSDATA))
            XMemFree((void *)pResource->Data, MEMORY_D3D_PICTURE_FREE);
    } else if (Type != D3DCOMMON_TYPE_INDEXBUFFER && Type != D3DCOMMON_TYPE_FIXUP) {
        XMemFree((void *)(pResource->Data | D3DADDRESS_CACHED), MEMORY_D3D_PICTURE_FREE);
    }
    XMemFree(pResource, MEMORY_D3D_OBJECT);
}

// Whether the chip has not yet come to a mark. Both numbers are taken as distances back from the mark that comes next, so it does no harm when they run over.
inline BOOL IsPending(CDevice *pDevice, DWORD Time)
{
    DWORD GpuTime = *pDevice->m_pGpuTime;

    return pDevice->m_CpuTime - Time < pDevice->m_CpuTime - GpuTime;
}

// Whether Direct3D holds the resource or, for a surface, the texture it is a part of.
__forceinline BOOL IsSetInDevice(D3DResource *pResource)
{
    if (pResource->Common & D3DCOMMON_INTREFCOUNT_MASK)
        return TRUE;

    D3DBaseTexture *pParent = GetParent(pResource);
    if (pParent && (pParent->Common & D3DCOMMON_INTREFCOUNT_MASK))
        return TRUE;
    return FALSE;
}

BOOL WINAPI D3D::IsResourceSetInDevice(D3DResource *pResource) { return IsSetInDevice(pResource); }

// Direct3D itself holds a surface, and with the first time the texture it is a part of.
void WINAPI D3D::InternalAddRefSurface(D3DSurface *pSurface)
{
    if (!(pSurface->Common & D3DCOMMON_INTREFCOUNT_MASK)) {
        D3DBaseTexture *pParent = GetParent(pSurface);

        if (pParent)
            InternalAddRef(pParent);
    }
    InternalAddRef(pSurface);
}

// The game holds a resource once more, or (the next function) once less. Both return the game's count.
extern "C" ULONG WINAPI D3DResource_AddRef(D3DResource *pThis)
{
    if (!(pThis->Common & D3DCOMMON_REFCOUNT_MASK)) {
        D3DBaseTexture *pParent = GetParent(pThis);

        if (pParent)
            D3DResource_AddRef(pParent);
    }
    return ++pThis->Common & D3DCOMMON_REFCOUNT_MASK;
}

extern "C" ULONG WINAPI D3DResource_Release(D3DResource *pThis)
{
    if ((pThis->Common & D3DCOMMON_REFCOUNT_MASK) == 1) {
        D3DBaseTexture *pParent = GetParent(pThis);

        if (pParent)
            D3DResource_Release(pParent);
        if (!(pThis->Common & D3DCOMMON_INTREFCOUNT_MASK)) {
            D3D_DestroyResource(pThis);
            return 0;
        }
    }
    return --pThis->Common & D3DCOMMON_REFCOUNT_MASK;
}

// What kind of resource it is, as a D3DRTYPE_. A texture and a surface are told apart further by their format.
extern "C" DWORD WINAPI D3DResource_GetType(D3DResource *pThis)
{
    D3DPixelContainer *pPixels = (D3DPixelContainer *)pThis;

    switch (pThis->Common & D3DCOMMON_TYPE_MASK) {
    case D3DCOMMON_TYPE_VERTEXBUFFER:
        return D3DRTYPE_VERTEXBUFFER;
    case D3DCOMMON_TYPE_INDEXBUFFER:
        return D3DRTYPE_INDEXBUFFER;
    case D3DCOMMON_TYPE_PUSHBUFFER:
        return D3DRTYPE_PUSHBUFFER;
    case D3DCOMMON_TYPE_PALETTE:
        return D3DRTYPE_PALETTE;
    case D3DCOMMON_TYPE_TEXTURE:
        if (pPixels->Format & D3DFORMAT_CUBEMAP)
            return D3DRTYPE_CUBETEXTURE;
        else if ((pPixels->Format & D3DFORMAT_DIMENSION_MASK) > D3DFORMAT_DIMENSION_2D)
            return D3DRTYPE_VOLUMETEXTURE;
        else
            return D3DRTYPE_TEXTURE;
    case D3DCOMMON_TYPE_SURFACE:
        if ((pPixels->Format & D3DFORMAT_DIMENSION_MASK) > D3DFORMAT_DIMENSION_2D)
            return D3DRTYPE_VOLUME;
        else
            return D3DRTYPE_SURFACE;
    case D3DCOMMON_TYPE_FIXUP:
        return D3DRTYPE_FIXUP;
    default:
        NODEFAULT;
    }
}

// Whether the chip may still need a resource, that is, whether D3DResource_BlockUntilNotBusy would wait. A resource that is set in the device always counts as busy.
extern "C" BOOL WINAPI D3DResource_IsBusy(D3DResource *pThis)
{
    CDevice *pDevice = D3D__pDevice;
    D3DBaseTexture *pParent = GetParent(pThis);

    if (pParent) {
        if (IsSetInDevice(pThis))
            return TRUE;
        pThis = pParent;
    }
    if (IsSetInDevice(pThis))
        return TRUE;

    BOOL Busy;
    if (pThis->Lock && IsPending(pDevice, pThis->Lock)) {
        Busy = TRUE;
    } else {
        Busy = FALSE;
        pThis->Lock = 0;                    // so that nobody has to ask again
    }
    return Busy;
}

extern "C" void WINAPI D3DResource_BlockUntilNotBusy(D3DResource *pThis)
{
    D3D_BlockOnResource(pThis);
}

// The counterpart of InternalAddRefSurface.
void WINAPI D3D::InternalReleaseSurface(D3DSurface *pSurface)
{
    if ((pSurface->Common & D3DCOMMON_INTREFCOUNT_MASK) == D3DCOMMON_INTREFCOUNT_1) {
        D3DBaseTexture *pParent = GetParent(pSurface);

        if (pParent)
            InternalRelease(pParent);
        if (!(pSurface->Common & D3DCOMMON_REFCOUNT_MASK)) {
            D3D_DestroyResource(pSurface);
            return;
        }
    }
    pSurface->Common -= D3DCOMMON_INTREFCOUNT_1;
}
