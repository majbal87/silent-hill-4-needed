// Direct3D, direct3d.cpp (name ours): what is asked of Direct3D before there is a device, and the making of the device. There is one adapter (0) of one kind
// (D3DDEVTYPE_HAL), so most of the questions have a fixed answer.
// The names are those of the PC's functions; which stands where: the open table of the numbers in .XTLID and an open set of byte patterns (libs/README.md,
// "Names"). The numbers of the errors are the PC's too.
#include "state.h"
#include "pixelcont.h"
#include "surface.h"
using namespace D3D;

#define D3DERR_INVALIDCALL 0x8876086cL
#define D3DERR_INVALIDDEVICE 0x8876086bL
#define D3DERR_NOTAVAILABLE 0x8876086aL
#define D3DADAPTER_DEFAULT 0
#define D3DDEVTYPE_HAL 1
#define D3DCREATE_PUREDEVICE 0x10
#define DEFAULT_PUSH_BUFFER_SIZE (512 * 1024)       // ours
#define DEFAULT_KICK_OFF_SIZE (32 * 1024)   // ours

struct D3DADAPTER_IDENTIFIER8 {
    char Driver[512], Description[512];
    DWORD DriverVersionLowPart, DriverVersionHighPart;
    DWORD VendorId, DeviceId, SubSysId, Revision;
    BYTE DeviceIdentifier[16];
    DWORD WHQLLevel;
};
struct D3DCAPS8;

namespace D3D {
extern const D3DADAPTER_IDENTIFIER8 g_AdapterIdentifier = { "Xbox driver", "Xbox NV2A" };      // ours
extern DWORD g_KickOffSize;                 // the names are those of pusher.cpp
extern DWORD g_PushBufferSize;
}

extern "C" void WINAPI D3DDevice_GetDeviceCaps(void *pCaps);

extern "C" HRESULT WINAPI Direct3D_GetAdapterIdentifier(UINT Adapter, DWORD Flags, D3DADAPTER_IDENTIFIER8 *pIdentifier)
{
    if (Adapter != D3DADAPTER_DEFAULT)
        return D3DERR_INVALIDCALL;
    *pIdentifier = g_AdapterIdentifier;
    return S_OK;
}

extern "C" HRESULT WINAPI Direct3D_GetDeviceCaps(UINT Adapter, DWORD DeviceType, void *pCaps)
{
    if (Adapter != D3DADAPTER_DEFAULT)
        return D3DERR_INVALIDCALL;
    if (DeviceType != D3DDEVTYPE_HAL)
        return D3DERR_INVALIDDEVICE;
    D3DDevice_GetDeviceCaps(pCaps);
    return S_OK;
}

// What the television shows. Before there is a device: all zeros, and still S_OK.
extern "C" HRESULT WINAPI Direct3D_GetAdapterDisplayMode(UINT Adapter, D3DDISPLAYMODE *pMode)
{
    if (Adapter != D3DADAPTER_DEFAULT)
        return D3DERR_INVALIDCALL;

    CDevice *pDevice = D3D__pDevice;
    if (!pDevice) {
        memset(pMode, 0, sizeof *pMode);
        return S_OK;
    }
    pMode->Width = PixelJar::GetWidth(pDevice->m_pFrameBuffer[1]);
    pMode->Height = PixelJar::GetHeight(pDevice->m_pFrameBuffer[1]);
    pMode->RefreshRate = pDevice->m_Miniport.GetRefreshRate();
    pMode->Format = PixelJar::GetFormat(pDevice->m_pFrameBuffer[1]);
    pMode->Flags = CMiniport::GetPresentFlagsFromAvInfo(pDevice->m_Miniport.m_CurrentAvInfo);
    return S_OK;
}

// Whether a texture, a render target or a depth buffer (Usage) can have the format CheckFormat while the display has AdapterFormat. RType is not looked at.
extern "C" HRESULT WINAPI Direct3D_CheckDeviceFormat(UINT Adapter, DWORD DeviceType, D3DFORMAT AdapterFormat, DWORD Usage, DWORD RType, D3DFORMAT CheckFormat)
{
    if (Adapter != D3DADAPTER_DEFAULT)
        return D3DERR_INVALIDCALL;
    if (DeviceType != D3DDEVTYPE_HAL)
        return D3DERR_INVALIDDEVICE;
    if (!(g_TextureFormat[AdapterFormat] & FMT_RENDERTARGET))
        return D3DERR_NOTAVAILABLE;
    if (Usage & D3DUSAGE_DEPTHSTENCIL) {
        if (!(g_TextureFormat[CheckFormat] & FMT_DEPTHBUFFER))
            return D3DERR_NOTAVAILABLE;
    } else if (Usage & D3DUSAGE_RENDERTARGET) {
        if (!(g_TextureFormat[CheckFormat] & FMT_RENDERTARGET))
            return D3DERR_NOTAVAILABLE;
    } else {
        if (!(g_TextureFormat[CheckFormat] & FMT_BITSPERPIXEL))
            return D3DERR_NOTAVAILABLE;
    }
    return S_OK;
}

// The size of the push buffer, and after how many bytes the chip is told of new commands. It must be called before CreateDevice.
extern "C" void WINAPI Direct3D_SetPushBufferSize(DWORD PushBufferSize, DWORD KickOffSize)
{
    g_PushBufferSize = PushBufferSize;
    g_KickOffSize = KickOffSize;
}

// Makes the device (CDevice::Init in dxgcreate.cpp). Of BehaviorFlags only D3DCREATE_PUREDEVICE counts. If something fails, everything is undone and
// D3D__pDevice is NULL again. *ppReturnedDeviceInterface gets the address of g_Device, but the functions of the library take no device.
extern "C" HRESULT WINAPI Direct3D_CreateDevice(UINT Adapter, DWORD DeviceType, void *hFocusWindow, DWORD BehaviorFlags, D3DPRESENT_PARAMETERS *pPresentationParameters, CDevice **ppReturnedDeviceInterface)
{
    if (g_PushBufferSize == 0)
        g_PushBufferSize = DEFAULT_PUSH_BUFFER_SIZE;
    if (g_KickOffSize == 0)
        g_KickOffSize = DEFAULT_KICK_OFF_SIZE;

    CDevice *pDevice = &g_Device;
    D3D__pDevice = pDevice;
    pDevice->m_Unknown938 = 1;
    pDevice->m_StateFlags |= BehaviorFlags & D3DCREATE_PUREDEVICE;

    HRESULT hr = pDevice->Init(pPresentationParameters);
    if (FAILED(hr)) {
        pDevice->UnInit();
        if (ppReturnedDeviceInterface)
            *ppReturnedDeviceInterface = NULL;
        D3D__pDevice = NULL;
        memset(pDevice, 0, sizeof(CDevice));
        return hr;
    }
    if (ppReturnedDeviceInterface)
        *ppReturnedDeviceInterface = pDevice;
    return S_OK;
}
