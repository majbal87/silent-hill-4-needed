// Direct3D, d3dbase.cpp: the functions of the device that set something and are neither drawing nor simple states: transforms, render target and depth buffer,
// viewport and scissors, textures, palettes, indices, tiles; also CopyRects, Reset, and what the game can ask (caps, display mode, buffers).
// Most of them note the new thing down in the device, push the commands for it or set a bit in D3D__DirtyFlags, and see to it that the old and the new resource
// are held or let go.
// Ten of them are text of the reference, changed where the program differs: GetDeviceCaps, SetTransform, BlockUntilVerticalBlank, SetFlickerFilter,
// SetSoftDisplayFilter, GetSlice, Reset, SetRenderTarget, GetBackBuffer2, CopyRects. Which one of GetPitch, GetDisplayMode and KickPushBuffer is too was not
// written down. The others are written from the program.
// (The reference is the decompilation of Jet Set Radio Future: libs/README.md, "Where the text comes from".)
#include "device.h"
#include "pusher.h"
#include "pixelcont.h"
#include "state.h"
#include "miniport.h"
#include "surface.h"

namespace D3D {

#define FMT_32BPP 0x20                      // bits per pixel, FMT_BITSPERPIXEL in pixelcont.h
#define FMT_16BPP 0x10
#define FMT_8BPP 0x08
#define FMT_4BPP 0x04

// What each D3DFORMAT is. Behind each line: the number, then its names. 0: there is no format with this number.
extern const BYTE g_TextureFormat[] =
{
    FMT_8BPP  |                    FMT_SWIZZLED,  // 00 L8
    FMT_8BPP  |                    FMT_SWIZZLED,  // 01 AL8
    FMT_16BPP |                    FMT_SWIZZLED,  // 02 A1R5G5B5
    FMT_16BPP | FMT_RENDERTARGET | FMT_SWIZZLED,  // 03 X1R5G5B5
    FMT_16BPP |                    FMT_SWIZZLED,  // 04 A4R4G4B4
    FMT_16BPP | FMT_RENDERTARGET | FMT_SWIZZLED,  // 05 R5G6B5
    FMT_32BPP | FMT_RENDERTARGET | FMT_SWIZZLED,  // 06 A8R8G8B8
    FMT_32BPP | FMT_RENDERTARGET | FMT_SWIZZLED,  // 07 X8R8G8B8 / X8L8V8U8
    0,  // 08
    0,  // 09
    0,  // 0a
    FMT_8BPP  |                    FMT_SWIZZLED,  // 0b P8
    FMT_4BPP,  // 0c DXT1
    0,  // 0d
    FMT_8BPP,  // 0e DXT2 / DXT3
    FMT_8BPP,  // 0f DXT4 / DXT5
    FMT_16BPP |                    FMT_LINEAR,  // 10 LIN_A1R5G5B5
    FMT_16BPP | FMT_RENDERTARGET | FMT_LINEAR,  // 11 LIN_R5G6B5
    FMT_32BPP | FMT_RENDERTARGET | FMT_LINEAR,  // 12 LIN_A8R8G8B8
    FMT_8BPP  | FMT_RENDERTARGET | FMT_LINEAR,  // 13 LIN_L8
    0,  // 14
    0,  // 15
    FMT_16BPP |                    FMT_LINEAR,  // 16 LIN_R8B8
    FMT_16BPP | FMT_RENDERTARGET | FMT_LINEAR,  // 17 LIN_G8B8
    0,  // 18
    FMT_8BPP  |                    FMT_SWIZZLED,  // 19 A8
    FMT_16BPP |                    FMT_SWIZZLED,  // 1a A8L8
    FMT_8BPP  |                    FMT_LINEAR,  // 1b LIN_AL8
    FMT_16BPP | FMT_RENDERTARGET | FMT_LINEAR,  // 1c LIN_X1R5G5B5
    FMT_16BPP |                    FMT_LINEAR,  // 1d LIN_A4R4G4B4
    FMT_32BPP | FMT_RENDERTARGET | FMT_LINEAR,  // 1e LIN_X8R8G8B8
    FMT_8BPP  |                    FMT_LINEAR,  // 1f LIN_A8
    FMT_16BPP |                    FMT_LINEAR,  // 20 LIN_A8L8
    0,  // 21
    0,  // 22
    0,  // 23
    FMT_16BPP | FMT_LINEAR,  // 24 UYVY
    FMT_16BPP | FMT_LINEAR,  // 25 YUY2
    0,  // 26
    FMT_16BPP |                    FMT_SWIZZLED,  // 27 R6G5B5 / L6V5U5
    FMT_16BPP |                    FMT_SWIZZLED,  // 28 G8B8 / V8U8
    FMT_16BPP |                    FMT_SWIZZLED,  // 29 R8B8
    FMT_32BPP | FMT_DEPTHBUFFER |  FMT_SWIZZLED,  // 2a D24S8
    FMT_32BPP | FMT_DEPTHBUFFER |  FMT_SWIZZLED,  // 2b F24S8
    FMT_16BPP | FMT_DEPTHBUFFER |  FMT_SWIZZLED,  // 2c D16_LOCKABLE / D16
    FMT_16BPP | FMT_DEPTHBUFFER |  FMT_SWIZZLED,  // 2d F16
    FMT_32BPP | FMT_DEPTHBUFFER |  FMT_LINEAR,  // 2e LIN_D24S8
    FMT_32BPP | FMT_DEPTHBUFFER |  FMT_LINEAR,  // 2f LIN_F24S8
    FMT_16BPP | FMT_DEPTHBUFFER |  FMT_LINEAR,  // 30 LIN_D16
    FMT_16BPP | FMT_DEPTHBUFFER |  FMT_LINEAR,  // 31 LIN_F16
    FMT_16BPP |                    FMT_SWIZZLED,  // 32 L16
    FMT_32BPP |                    FMT_SWIZZLED,  // 33 V16U16
    0,  // 34
    FMT_16BPP |                    FMT_LINEAR,  // 35 LIN_L16
    0,  // 36
    FMT_16BPP |                    FMT_LINEAR,  // 37 LIN_R6G5B5
    FMT_16BPP |                    FMT_SWIZZLED,  // 38 R5G5B5A1
    FMT_16BPP |                    FMT_SWIZZLED,  // 39 R4G4B4A4
    FMT_32BPP |                    FMT_SWIZZLED,  // 3a A8B8G8R8 / Q8W8V8U8
    FMT_32BPP |                    FMT_SWIZZLED,  // 3b B8G8R8A8
    FMT_32BPP |                    FMT_SWIZZLED,  // 3c R8G8B8A8
    FMT_16BPP |                    FMT_LINEAR,  // 3d LIN_R5G5B5A1
    FMT_16BPP |                    FMT_LINEAR,  // 3e LIN_R4G4B4A4
    FMT_32BPP |                    FMT_LINEAR,  // 3f LIN_A8B8G8R8
    FMT_32BPP |                    FMT_LINEAR,  // 40 LIN_B8G8R8A8
    FMT_32BPP |                    FMT_LINEAR,  // 41 LIN_R8G8B8A8
};

// The whole render target, however large it is: D3DDevice_SetViewport cuts it down.
extern const D3DVIEWPORT8 g_FullViewport = { 0, 0, 0x7fffffff, 0x7fffffff, 0.0f, 1.0f };     // ours

// Half a pixel and a little more. It is added to every position (D3DDevice_SetScreenSpaceOffset), presumably because the chip and Direct3D do not agree where in
// a pixel its middle lies.
extern const float KELVIN_BORDER = 0.53125f;

// How far outside the render target, in pixels, the corner of a triangle may lie. Nothing in this program reads them.
extern const float KELVIN_CAPS_GUARD_BAND_LEFT = -1.0e8f;
extern const float KELVIN_CAPS_GUARD_BAND_TOP = -1.0e8f;
extern const float KELVIN_CAPS_GUARD_BAND_RIGHT = 1.0e8f;
extern const float KELVIN_CAPS_GUARD_BAND_BOTTOM = 1.0e8f;

// The pitches, in bytes, that a tile can have (CalcTilePitch in pixeljar.cpp).
extern const DWORD g_TilePitches[26] = {
    0x200, 0x300, 0x400, 0x500, 0x600, 0x700, 0x800, 0xa00, 0xc00, 0xe00, 0x1000, 0x1400, 0x1800,
    0x1c00, 0x2000, 0x2800, 0x3000, 0x3800, 0x4000, 0x5000, 0x6000, 0x7000, 0x8000, 0xa000, 0xc000, 0xe000
};

// What the chip can do. The members are those of the PC kit (d3d8caps.h); so are the names of the bits behind the numbers.
struct D3DCAPS8 {
    DWORD DeviceType, AdapterOrdinal;
    DWORD Caps, Caps2, Caps3, PresentationIntervals, CursorCaps;
    DWORD DevCaps, PrimitiveMiscCaps, RasterCaps, ZCmpCaps, SrcBlendCaps, DestBlendCaps, AlphaCmpCaps, ShadeCaps;
    DWORD TextureCaps, TextureFilterCaps, CubeTextureFilterCaps, VolumeTextureFilterCaps, TextureAddressCaps, VolumeTextureAddressCaps;
    DWORD LineCaps;
    DWORD MaxTextureWidth, MaxTextureHeight, MaxVolumeExtent, MaxTextureRepeat, MaxTextureAspectRatio, MaxAnisotropy;
    float MaxVertexW, GuardBandLeft, GuardBandTop, GuardBandRight, GuardBandBottom, ExtentsAdjust;
    DWORD StencilCaps, FVFCaps, TextureOpCaps, MaxTextureBlendStages, MaxSimultaneousTextures;
    DWORD VertexProcessingCaps, MaxActiveLights, MaxUserClipPlanes, MaxVertexBlendMatrices, MaxVertexBlendMatrixIndex;
    float MaxPointSize;
    DWORD MaxPrimitiveCount, MaxVertexIndex, MaxStreams, MaxStreamStride;
    DWORD VertexShaderVersion, MaxVertexShaderConst, PixelShaderVersion;
    float MaxPixelShaderValue;
};

// Not const: the program has it among its variables, though nobody writes to it.
D3DCAPS8 g_DeviceCaps = {
    1, 0,                   // the chip itself (D3DDEVTYPE_HAL), the only one there is
    0x00020000,             // Caps: READ_SCANLINE
    0, 0,
    0x80000007,             // PresentationIntervals: ONE, TWO, THREE, IMMEDIATE
    0,
    0x007bbef0,             // DevCaps: all but TEXTURESYSTEMMEMORY, SEPARATETEXTUREMEMORIES, RTPATCHHANDLEZERO and NPATCHES
    0x00000cf2,             // PrimitiveMiscCaps: MASKZ, CULLNONE, CULLCW, CULLCCW, COLORWRITEENABLE, TSSARGTEMP, BLENDOP
    0x00377101,             // RasterCaps: DITHER, FOGTABLE, ANTIALIASEDGES, MIPMAPLODBIAS, ZBIAS, FOGRANGE, ANISOTROPY, WBUFFER, WFOG, ZFOG
    0x000000ff,             // ZCmpCaps: all
    0x00001fff, 0x00001fff, // SrcBlendCaps, DestBlendCaps: all
    0x000000ff,             // AlphaCmpCaps: all
    0x00084208,             // ShadeCaps: COLORGOURAUDRGB, SPECULARGOURAUDRGB, ALPHAGOURAUDBLEND, FOGGOURAUD
    0x0007ec87,             // TextureCaps: PERSPECTIVE, POW2, ALPHA, ALPHAPALETTE, PROJECTED, CUBEMAP, VOLUMEMAP, MIPMAP, MIPVOLUMEMAP, MIPCUBEMAP, CUBEMAP_POW2, VOLUMEMAP_POW2
    0x1f030700, 0x1f030700, // TextureFilterCaps, CubeTextureFilterCaps: all
    0x03030300,             // VolumeTextureFilterCaps: MINFPOINT, MINFLINEAR, MIPFPOINT, MIPFLINEAR, MAGFPOINT, MAGFLINEAR
    0x00000017, 0x00000017, // TextureAddressCaps, VolumeTextureAddressCaps: WRAP, MIRROR, CLAMP, INDEPENDENTUV
    0x0000001f,             // LineCaps: all
    4096, 4096, 512,        // the largest texture and the largest side of one with depth
    8192, 0, 4,             // MaxTextureRepeat, MaxTextureAspectRatio (0: any), MaxAnisotropy
    1.0e10f,                // MaxVertexW
    -1.0e8f, -1.0e8f, 1.0e8f, 1.0e8f,        // the guard band, as in KELVIN_CAPS_GUARD_BAND_LEFT and its three neighbours
    0.0f,                   // ExtentsAdjust
    0x000000ff,             // StencilCaps: all
    0x00080004,             // FVFCaps: DONOTSTRIPELEMENTS, 4 texture coordinates
    0x00ffffff,             // TextureOpCaps: all but MULTIPLYADD and LERP
    4, 4,                   // texture stages, textures at the same time
    0x000000bb,             // VertexProcessingCaps: all but TWEENING
    8, 0, 4, 0,             // lights, clip planes, matrices for one vertex, matrices with an index
    64.0f,                  // MaxPointSize
    0xffff, 0xffff,         // MaxPrimitiveCount, MaxVertexIndex
    16, 255,                // MaxStreams, MaxStreamStride
    0xffff0101, 96,         // vertex shaders 1.1 with 96 constants
    0xffff0101, 1.0f        // pixel shaders 1.1
};

// There is only one Direct3D and nobody looks into it; any pointer that is not zero will do.
extern "C" void WINAPI D3DDevice_GetDirect3D(void **ppD3D8)         // the name is a guess: D3DX asks for it in front of the caps and the display mode, as on the PC
{
    *ppD3D8 = (void *)1;
}

extern "C" void WINAPI D3DDevice_GetDeviceCaps(D3DCAPS8 *pCaps)
{
    *pCaps = g_DeviceCaps;
}

// What must be sent again when a matrix changes.
extern const DWORD g_TransformDirtyTable[10] = {
    D3DDIRTYFLAG_EACH_LIGHT | D3DDIRTYFLAG_TRANSFORM_STATE,     // the view: the chip gets the lights in camera space, so each of them too
    D3DDIRTYFLAG_TRANSFORM_STATE,                               // the projection
    D3DDIRTYFLAG_TEXGEN, D3DDIRTYFLAG_TEXGEN, D3DDIRTYFLAG_TEXGEN, D3DDIRTYFLAG_TEXGEN,     // the texture stages
    D3DDIRTYFLAG_TRANSFORM_STATE, D3DDIRTYFLAG_TRANSFORM_STATE, D3DDIRTYFLAG_TRANSFORM_STATE, D3DDIRTYFLAG_TRANSFORM_STATE,     // the world, four of them
};

// Sets one of the ten matrices (State: 0 the view, D3DTS_PROJECTION, 2 to 5 the texture stages, 6 to 9 the world). They are sent only if the chip transforms by
// itself (lazystate.cpp). But what is read out of the projection here counts with any shader: the depths for a depth buffer that holds w, and for vertices that
// are transformed already whether their fog is counted from z or w.
extern "C" void WINAPI D3DDevice_SetTransform(DWORD State, CONST D3DMATRIX *pMatrix)
{
    CDevice *pDevice = D3D__pDevice;

    pDevice->m_Transform[State] = *pMatrix;
    D3D__DirtyFlags |= g_TransformDirtyTable[State];

    if (State == D3DTS_PROJECTION) {
        // Reads the w of the nearest and of the farthest point out of the matrix: w where z / w is 0 and 1.
        if (pMatrix->_33 == pMatrix->_34 || pMatrix->_33 == 0.0f) {
            pDevice->m_WNear = 0.0f;
            pDevice->m_WFar = 1.0f;
        } else {
            pDevice->m_WNear = pMatrix->_44 - pMatrix->_43 / pMatrix->_33 * pMatrix->_34;
            pDevice->m_WFar = (pMatrix->_44 - pMatrix->_43) / (pMatrix->_33 - pMatrix->_34) * pMatrix->_34 + pMatrix->_44;
        }
        pDevice->m_InverseWFar = 1.0f / pDevice->m_WFar;

        // Without perspective w is 1 everywhere, so the fog is counted from z.
        pDevice->m_StateFlags &= ~STATE_FOGSOURCEZ;
        if (pMatrix->_14 == 0.0f && pMatrix->_24 == 0.0f && pMatrix->_34 == 0.0f && pMatrix->_44 == 1.0f)
            pDevice->m_StateFlags |= STATE_FOGSOURCEZ;

        D3D_UpdateProjectionViewportTransform();
        CommonSetPassthroughProgram(pDevice);
    }
}

extern "C" void WINAPI D3DDevice_BlockUntilIdle()
{
    KickOffAndWaitForIdle();
}

// Tells the chip to read everything that has been written so far. Without this call it learns of new commands only when a piece of the push buffer is full
// (D3D_MakeRequestedSpace) or at the next mark.
extern "C" void WINAPI D3DDevice_KickPushBuffer()
{
    D3D__pDevice->KickOff();
}

// Puts the thread to sleep until the next vertical blank.
extern "C" void WINAPI D3DDevice_BlockUntilVerticalBlank()
{
    CDevice *pDevice = D3D__pDevice;

    pDevice->m_Miniport.m_VerticalBlankEvent.SignalState = 0;
    KeWaitForSingleObject(&pDevice->m_Miniport.m_VerticalBlankEvent, UserRequest, UserMode, FALSE, NULL);
}

// The two filters of the television encoder, against flickering thin lines and to make the image softer. It is told only what changes. CDevice::Init sets 5.
extern "C" void WINAPI D3DDevice_SetFlickerFilter(DWORD Filter)
{
    CDevice *pDevice = D3D__pDevice;

    if (!g_FlickerFilterSet || g_FlickerFilterValue != Filter) {
        AvSendTVEncoderOption(pDevice->m_Miniport.m_RegisterBase, AV_OPTION_FLICKER_FILTER, Filter, NULL);
        g_FlickerFilterSet = TRUE;
        g_FlickerFilterValue = Filter;
    }
}

extern "C" void WINAPI D3DDevice_SetSoftDisplayFilter(BOOL Enable)
{
    CDevice *pDevice = D3D__pDevice;

    if (!g_SoftDisplayFilterSet || g_SoftDisplayFilterValue != !!Enable) {
        AvSendTVEncoderOption(pDevice->m_Miniport.m_RegisterBase, AV_OPTION_ENABLE_LUMA_FILTER, Enable, NULL);
        g_SoftDisplayFilterSet = TRUE;
        g_SoftDisplayFilterValue = !!Enable;
    }
}

// Frames or fields in a second, 50 or 60: those that the timer makes (m_VBlankTime), or those of the television.
inline DWORD CMiniport::GetRefreshRate()
{
    if (m_VBlankTime != 0) {
        if (m_VBlankTime == VBLANK_TIME_50HZ)
            return 50;
        else
            return 60;
    }
    return (m_CurrentAvInfo & AV_FLAGS_60HZ) ? 60 : 50;
}

// How many bytes the largest level of a texture or a surface takes; of a texture with depth, one slice of it.
DWORD WINAPI PixelJar::GetSlice(D3DPixelContainer *pPixels)
{
    DWORD Size = pPixels->Size;
    DWORD BitsPerPixel = GetBitsPerPixel(pPixels);
    DWORD LogMin = MinimumTextureSizeOfD3DFORMAT(GetFormat(pPixels));

    if (!Size) {
        DWORD LogWidth = max(LogMin, GetLogWidth(pPixels));
        DWORD LogHeight = max(LogMin, GetLogHeight(pPixels));

        return (1 << (LogWidth + LogHeight)) * BitsPerPixel / 8;
    } else {
        return PitchFromSize(Size) * (((Size & D3DSIZE_HEIGHT_MASK) >> D3DSIZE_HEIGHT_SHIFT) + 1);
    }
}

// Tells what the television shows, by the buffer that is shown. Flags are D3DPRESENTFLAG_ (mpmode.cpp).
extern "C" void WINAPI D3DDevice_GetDisplayMode(D3DDISPLAYMODE *pMode)
{
    CDevice *pDevice = D3D__pDevice;

    pMode->Width = PixelJar::GetWidth(pDevice->m_pFrameBuffer[1]);
    pMode->Height = PixelJar::GetHeight(pDevice->m_pFrameBuffer[1]);
    pMode->RefreshRate = pDevice->m_Miniport.GetRefreshRate();
    pMode->Flags = CMiniport::GetPresentFlagsFromAvInfo(pDevice->m_Miniport.m_CurrentAvInfo);
    pMode->Format = PixelJar::GetFormat(pDevice->m_pFrameBuffer[1]);
}

// Makes the buffers again with other parameters and sets the new mode. The other states of drawing stay as they are. Returns an error if there is not enough
// memory (then the device has no buffers any more) or no such mode.
extern "C" HRESULT WINAPI D3DDevice_Reset(D3DPRESENT_PARAMETERS *pPresentationParams)
{
    CDevice *pDevice = D3D__pDevice;
    HRESULT hr;

    // Everything asked for must be drawn and shown before the buffers go.
    KickOffAndWaitForIdle();
    while (pDevice->m_Miniport.IsFlipPending())
        ;

    pDevice->FreeFrameBuffers();
    hr = pDevice->InitializeFrameBuffers(pPresentationParams);
    if (FAILED(hr)) {
        pDevice->FreeFrameBuffers();
        return hr;
    }

    hr = pDevice->m_Miniport.SetVideoMode(pPresentationParams->BackBufferWidth, pPresentationParams->BackBufferHeight, pPresentationParams->FullScreen_RefreshRateInHz,
                                          pPresentationParams->Flags, pPresentationParams->BackBufferFormat, pPresentationParams->FullScreen_PresentationInterval,
                                          PixelJar::GetPitch(pDevice->m_pFrameBuffer[1]));
    if (FAILED(hr))
        return hr;

    D3DDevice_SetRenderTarget(pDevice->m_pFrameBuffer[0], pDevice->m_pAutoDepthBuffer);
    D3DDevice_Clear(0, NULL, D3DCLEAR_STENCIL | D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
    return S_OK;
}

// Says into which surface and which depth buffer the chip draws. pRenderTarget NULL: the same as before; pZBuffer NULL: no depth buffer. The viewport becomes
// the whole surface.
// Everything that depends on the size or the format is worked out again: how many samples a pixel has, the scales, viewport and scissors, the largest depth.
extern "C" void WINAPI D3DDevice_SetRenderTarget(D3DSurface *pRenderTarget, D3DSurface *pZBuffer)
{
    CDevice *pDevice = D3D__pDevice;

    if (pRenderTarget == NULL)
        pRenderTarget = pDevice->m_pRenderTarget;
    InternalAddRefSurface(pRenderTarget);
    if (pDevice->m_pRenderTarget) {
        pDevice->RecordSurfaceWritePush(pDevice->m_pRenderTarget);
        InternalReleaseSurface(pDevice->m_pRenderTarget);
    }
    pDevice->m_pRenderTarget = pRenderTarget;

    if (pDevice->m_pZBuffer) {
        pDevice->RecordSurfaceWritePush(pDevice->m_pZBuffer);
        InternalReleaseSurface(pDevice->m_pZBuffer);
    }
    pDevice->m_pZBuffer = pZBuffer;
    if (pZBuffer) {
        InternalAddRefSurface(pZBuffer);
        PixelJar::GetDepthBufferScale(pZBuffer, &pDevice->m_ZScale);
        pDevice->m_ZPitch = PixelJar::GetPitch(pZBuffer);
    }

    PPUSH pPush = pDevice->StartPush();
    DWORD colorOffset = pRenderTarget->Data;
    DWORD Zoffset = (pZBuffer != NULL) ? pZBuffer->Data : 0;

    // The pitches and the two addresses are sent twice, each with waits around it. The program does not say why; perhaps the chip is not sure to take them the
    // first time.
    for (DWORD iterations = 0; iterations < 2; iterations++) {
        Push1(pPush, NV097_NO_OPERATION, 0);
        Push1(pPush + 2, NV097_SET_SURFACE_PITCH, (pDevice->m_ZPitch << 16) | (PixelJar::GetPitch(pRenderTarget) & 0xffff));
        Push1(pPush + 4, NV097_NO_OPERATION, 0);
        Push1(pPush + 6, NV097_WAIT_FOR_IDLE, 0);
        pPush += 8;

        Push1(pPush, NV097_NO_OPERATION, 0);
        Push1(pPush + 2, NV097_SET_SURFACE_COLOR_OFFSET, colorOffset);
        Push1(pPush + 4, NV097_NO_OPERATION, 0);
        Push1(pPush + 6, NV097_WAIT_FOR_IDLE, 0);
        pPush += 8;

        Push1(pPush, NV097_NO_OPERATION, 0);
        Push1(pPush + 2, NV097_SET_SURFACE_ZETA_OFFSET, Zoffset);
        Push1(pPush + 4, NV097_NO_OPERATION, 0);
        Push1(pPush + 6, NV097_WAIT_FOR_IDLE, 0);
        pPush += 8;
    }

    pPush = CommonSetControl0(pDevice, pPush);
    Push1(pPush, NV097_SET_DEPTH_TEST_ENABLE, D3D__RenderState[D3DRS_ZENABLE] != 0 && pDevice->m_pZBuffer != NULL);
    Push1(pPush + 2, NV097_SET_STENCIL_TEST_ENABLE, D3D__RenderState[D3DRS_STENCILENABLE] && pDevice->m_pZBuffer != NULL);
    pPush += 4;

    // The last swap left out the wait for the flip because something else was the target (SwapFlip in present.cpp). Now the back buffer is needed, so it must
    // be free.
    if ((pDevice->m_StateFlags & STATE_FLIPSTALLPENDING) && pRenderTarget == pDevice->m_pFrameBuffer[0]) {
        pDevice->m_StateFlags &= ~STATE_FLIPSTALLPENDING;
        Push1(pPush, NV097_FLIP_STALL, 0);
        pPush += 2;
    }
    pDevice->EndPush(pPush);

    pDevice->m_SurfaceFormat = PixelJar::GetSurfaceFormat(pRenderTarget, pZBuffer);
    CommonSetMultiSampleModeAndScale(pDevice, &g_FullViewport);
    D3DDevice_SetRenderState_Dxt1NoiseEnable(D3D__RenderState[D3DRS_DXT1NOISEENABLE]);
}

// Gives out a buffer: -1 is the one that is shown, 0 the one that is drawn to, any other number the third (there must be one). The caller holds it from now on
// and must release it; the same goes for the other functions here that return a surface.
extern "C" D3DSurface *WINAPI D3DDevice_GetBackBuffer2(INT BackBuffer)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD index;

    if (BackBuffer == -1)
        index = 1;
    else if (BackBuffer == 0)
        index = 0;
    else
        index = 2;

    D3DSurface *pBackBuffer = pDevice->m_pFrameBuffer[index];
    pBackBuffer->AddRef();
    return pBackBuffer;
}

// Lets the chip copy Count rectangles; from which surface to which, D3DDevice_CopyRects has told it before.
static __forceinline void GPUCopyVideoRectangle(DWORD Count, CONST RECT *pRect, CONST POINT *pPoint)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD i = 0;

    while (Count--) {
        PPUSH pPush = pDevice->StartPush();
        CONST RECT *pSource = &pRect[i];
        DWORD SourcePoint = (pSource->top << 16) | (pSource->left & 0xffff);
        DWORD DestPoint = (pPoint->y << 16) | (pPoint->x & 0xffff);
        LONG h = pSource->bottom - pSource->top;
        LONG w = pSource->right - pSource->left;
        DWORD Size = (h << 16) ^ (w & 0xffff);
        pPush[0] = PUSHER_METHOD_SUBCH(SUBCH_RECTCOPY, NV05F_CONTROL_POINT_IN, 3);
        pPush[1] = SourcePoint;
        pPush[2] = DestPoint;
        pPush[3] = Size;
        pDevice->EndPush(pPush + 4);
        i++;
        pPoint++;
    }
}

// Copies rectangles from one surface to another of the same format; the chip does it, in its place in the push buffer. No rectangles: the whole surface. No
// points: to the same place.
// A swizzled or compressed surface has no lines that a rectangle could be cut out of, so it is always copied whole, as rows of plain bytes.
// BUG (original): in that case the size is written into the caller's own array of rectangles, if there is one.
extern "C" void WINAPI D3DDevice_CopyRects(D3DSurface *pSourceSurface, CONST RECT *pSourceRectsArray, UINT cRects, D3DSurface *pDestinationSurface, CONST POINT *pDestPointsArray)
{
    const DWORD MaxRectangles = 1;          // 16 in the older version
    RECT Rectangles[MaxRectangles];
    POINT Points[MaxRectangles];
    DWORD SwizzledColumns;
    DWORD SwizzledRows;
    DWORD BytesPerPixel = PixelJar::GetBitsPerPixel(pSourceSurface) / 8;
    DWORD SourcePitch = PixelJar::GetPitch(pSourceSurface);
    DWORD DestPitch = PixelJar::GetPitch(pDestinationSurface);
    BOOL IsSwizzledFormat = IsSwizzledD3DFORMAT(PixelJar::GetFormat(pSourceSurface)) || IsCompressedD3DFORMAT(PixelJar::GetFormat(pSourceSurface));
    CDevice *pDevice = D3D__pDevice;
    DWORD CopyRectColorFormat = pDevice->m_CopyRectColorFormat;

    if (cRects == 0)
        cRects = 1;                         // the whole surface

    if (IsSwizzledFormat) {
        DWORD Slice = PixelJar::GetSlice(pSourceSurface);

        if (Slice <= 8128) {                // one row; else rows of 4096 bytes. That 8128 is the longest row that the chip can copy is a guess
            SourcePitch = (Slice + D3DTEXTURE_PITCH_ALIGNMENT - 1) & ~(D3DTEXTURE_PITCH_ALIGNMENT - 1);
            DestPitch = SourcePitch;
            SwizzledColumns = Slice;
            SwizzledRows = 1;
        } else {
            SourcePitch = 4096;
            DestPitch = 4096;
            SwizzledColumns = 4096;
            SwizzledRows = Slice / 4096;
        }
        if (CopyRectColorFormat == 0)
            BytesPerPixel = 1;
        else
            SwizzledColumns /= BytesPerPixel;
    }

    DWORD ColorFormat;
    if (CopyRectColorFormat == 0) {
        switch (BytesPerPixel) {
        default:
            ColorFormat = NV062_COLOR_FORMAT_32BITS;
            break;
        case 2:
            ColorFormat = NV062_COLOR_FORMAT_16BITS;
            break;
        case 1:
            ColorFormat = NV062_COLOR_FORMAT_8BITS;
            break;
        }
    } else {
        ColorFormat = CopyRectColorFormat;
    }

    PPUSH pPush = pDevice->StartPush();
    DWORD DestOffset = pDestinationSurface->Data;
    DWORD SourceOffset = pSourceSurface->Data;
    pPush[0] = PUSHER_METHOD_SUBCH(SUBCH_RECTCOPYSURFACES, NV062_SET_OFFSET_SOURCE, 2);
    pPush[1] = SourceOffset;
    pPush[2] = DestOffset;
    pPush[3] = PUSHER_METHOD_SUBCH(SUBCH_RECTCOPYSURFACES, NV062_SET_COLOR_FORMAT, 2);
    pPush[4] = ColorFormat;
    pPush[5] = (SourcePitch & 0xffff) | (DestPitch << 16);
    pDevice->EndPush(pPush + 6);

    do {
        RECT *pRectangles;
        POINT *pPoints;
        DWORD RectangleCount = (cRects <= MaxRectangles) ? cRects : MaxRectangles;
        DWORD i;

        cRects -= RectangleCount;
        if (pSourceRectsArray) {
            pRectangles = (RECT *)pSourceRectsArray;
            pSourceRectsArray += MaxRectangles;
        } else {
            pRectangles = Rectangles;
            for (i = 0; i < RectangleCount; i++) {
                Rectangles[i].top = 0;
                Rectangles[i].bottom = PixelJar::GetHeight(pSourceSurface);
                Rectangles[i].left = 0;
                Rectangles[i].right = PixelJar::GetWidth(pSourceSurface);
            }
        }
        if (pDestPointsArray) {
            pPoints = (POINT *)pDestPointsArray;
            pDestPointsArray += MaxRectangles;
        } else {
            pPoints = Points;
            for (i = 0; i < RectangleCount; i++) {
                Points[i].x = pRectangles[i].left;
                Points[i].y = pRectangles[i].top;
            }
        }
        if (IsSwizzledFormat) {
            for (i = 0; i < RectangleCount; i++) {
                pRectangles[i].left = 0;
                pRectangles[i].top = 0;
                pRectangles[i].right = SwizzledColumns;
                pRectangles[i].bottom = SwizzledRows;
            }
        }
        GPUCopyVideoRectangle(RectangleCount, pRectangles, pPoints);
    } while (cRects);

    pDevice->RecordSurfaceWritePush(pSourceSurface);
    pDevice->RecordSurfaceWritePush(pDestinationSurface);
}

extern "C" D3DSurface *WINAPI D3DDevice_GetRenderTarget2()
{
    D3DSurface *pRenderTarget = D3D__pDevice->m_pRenderTarget;

    if (pRenderTarget)
        pRenderTarget->AddRef();
    return pRenderTarget;
}

extern "C" D3DSurface *WINAPI D3DDevice_GetDepthStencilSurface2()
{
    D3DSurface *pZBuffer = D3D__pDevice->m_pZBuffer;

    if (!pZBuffer)
        return NULL;
    pZBuffer->AddRef();
    return pZBuffer;
}

// Says which part of the render target is drawn to, and which part of the depths is used. NULL: the same as before, but everything that depends on it is worked
// out again. It also takes the scissors away.
extern "C" void WINAPI D3DDevice_SetViewport(CONST D3DVIEWPORT8 *pViewport)
{
    CDevice *pDevice = D3D__pDevice;

    if (pViewport) {
        D3DSurface *pTarget;

        // The game counts in the pixels of the buffer that is shown; the back buffer may be larger, and is then drawn to with a scale.
        if (pDevice->m_pRenderTarget == pDevice->m_pFrameBuffer[0])
            pTarget = pDevice->m_pFrameBuffer[1];
        else
            pTarget = pDevice->m_pRenderTarget;

        DWORD X1 = max(pViewport->X, 0);
        DWORD Y1 = max(pViewport->Y, 0);
        DWORD X2 = min(pViewport->X + pViewport->Width, PixelJar::GetWidth(pTarget));
        DWORD Y2 = min(pViewport->Y + pViewport->Height, PixelJar::GetHeight(pTarget));

        if ((DWORD)Round(X2 * pDevice->m_SuperSampleScaleX) > pDevice->m_ClipWidth)
            X2 = FloatToLong(pDevice->m_ClipWidth / pDevice->m_SuperSampleScaleX);
        if ((DWORD)Round(Y2 * pDevice->m_SuperSampleScaleY) > pDevice->m_ClipHeight)
            Y2 = FloatToLong(pDevice->m_ClipHeight / pDevice->m_SuperSampleScaleY);

        pDevice->m_Viewport.X = X1;
        pDevice->m_Viewport.Y = Y1;
        pDevice->m_Viewport.Width = X2 - X1;
        pDevice->m_Viewport.Height = Y2 - Y1;
        pDevice->m_Viewport.MinZ = pViewport->MinZ;
        pDevice->m_Viewport.MaxZ = pViewport->MaxZ;
        D3D__DirtyFlags |= D3DDIRTYFLAG_POINTPARAMS;
    }
    D3DDevice_SetScissors(0, FALSE, NULL);
    D3D_UpdateProjectionViewportTransform();
    pDevice->EndPush(CommonSetViewport(pDevice, pDevice->StartPush()));
}

// Sets the texture of a stage; NULL: none. The address, the format and, for one with lines, the size go to the chip at once. If the kind of texture is another
// one now (m_TextureFormatKey), what kind of lookup the stage does is sent before the next drawing.
extern "C" void WINAPI D3DDevice_SetTexture(DWORD Stage, D3DBaseTexture *pTexture)
{
    CDevice *pDevice = D3D__pDevice;
    D3DBaseTexture *pOldTexture = pDevice->m_Textures[Stage];
    PPUSH pPush;

    if (pOldTexture) {
        pOldTexture->Lock = pDevice->m_CpuTime;
        InternalRelease(pOldTexture);
    }
    pDevice->m_Textures[Stage] = pTexture;
    if (!pTexture) {
        pPush = pDevice->StartPush();
        Push1(pPush, NV097_SET_TEXTURE_CONTROL0 + Stage * NV097_TEXTURE_STAGE_STRIDE, 0);       // the stage is off
        pDevice->EndPush(pPush + 2);
        pDevice->m_TextureFormatKey[Stage] = KEY_NO_TEXTURE;
        D3D__DirtyFlags |= D3DDIRTYFLAG_COMBINERS | D3DDIRTYFLAG_SHADER_STAGE_PROGRAM;
        return;
    }

    InternalAddRef(pTexture);
    pPush = pDevice->StartPush();
    Push2(pPush, NV097_SET_TEXTURE_OFFSET + Stage * NV097_TEXTURE_STAGE_STRIDE, pTexture->Data, pTexture->Format);
    pPush += 3;

    if (pTexture->Size) {                   // a texture with ordinary lines
        DWORD Width = PixelJar::GetLinearWidth(pTexture);
        DWORD Height = PixelJar::GetLinearHeight(pTexture);
        DWORD Pitch = PixelJar::GetLinearPitch(pTexture);

        Push1(pPush, NV097_SET_TEXTURE_CONTROL1 + Stage * NV097_TEXTURE_STAGE_STRIDE, Pitch << 16);
        Push1(pPush + 2, NV097_SET_TEXTURE_IMAGE_RECT + Stage * NV097_TEXTURE_STAGE_STRIDE, (Width << 16) | Height);
        pPush += 4;
    }

    DWORD Format = pTexture->Format;
    // The key that is kept never has KEY_FORMAT_20 (below), so for a format with that bit the two always differ, and the stage is set up again each time.
    DWORD Key = Format & KEY_FORMAT_BITS;
    if (pDevice->m_TextureFormatKey[Stage] != Key) {
        if (Key & KEY_FORMAT_20) {
            DWORD D3DFormat = Format & D3DFORMAT_FORMAT_MASK;

            Key &= ~KEY_FORMAT_20;
            if (D3DFormat >= (D3DFMT_D24S8 << D3DFORMAT_FORMAT_SHIFT) && D3DFormat <= (D3DFMT_LIN_F16 << D3DFORMAT_FORMAT_SHIFT))
                Key |= KEY_SHADOW;          // a depth format
        }
        pDevice->m_TextureFormatKey[Stage] = Key;
        D3D__DirtyFlags |= D3DDIRTYFLAG_SHADER_STAGE_PROGRAM;
        if (!pOldTexture) {                 // the stage was off
            Push1(pPush, NV097_SET_TEXTURE_CONTROL0 + Stage * NV097_TEXTURE_STAGE_STRIDE, pDevice->m_TextureControl0[Stage]);
            pPush += 2;
            D3D__DirtyFlags |= D3DDIRTYFLAG_COMBINERS;
        }
    }
    pDevice->EndPush(pPush);
}

// Sets the colors for a texture with palette (D3DFMT_P8) in a stage; NULL: none, but the chip is not told.
extern "C" void WINAPI D3DDevice_SetPalette(DWORD Stage, D3DPalette *pPalette)
{
    CDevice *pDevice = D3D__pDevice;

    if (pDevice->m_Palettes[Stage]) {
        pDevice->m_Palettes[Stage]->Lock = pDevice->m_CpuTime;
        InternalRelease(pDevice->m_Palettes[Stage]);
    }
    pDevice->m_Palettes[Stage] = pPalette;
    if (pPalette) {
        InternalAddRef(pPalette);

        DWORD Size = pPalette->Common >> D3DPALETTE_COMMON_PALETTESIZE_SHIFT;
        PPUSH pPush = pDevice->StartPush();
        Push1(pPush, NV097_SET_TEXTURE_PALETTE + Stage * NV097_TEXTURE_STAGE_STRIDE, pPalette->Data | Size);
        pDevice->EndPush(pPush + 2);
    }
}

// Sets the index buffer, and what is added to every index. The chip is not told: the caller of D3DDevice_DrawIndexedVertices hands on the indices himself (this
// game always from D3D__IndexData), and the base is used there.
extern "C" void WINAPI D3DDevice_SetIndices(D3DIndexBuffer *pIndexData, UINT BaseVertexIndex)
{
    CDevice *pDevice = D3D__pDevice;

    if (pIndexData) {
        InternalAddRef(pIndexData);
        D3D__IndexData = (WORD *)pIndexData->Data;
    } else {
        D3D__IndexData = NULL;
    }
    if (pDevice->m_pIndexBuffer)
        InternalRelease(pDevice->m_pIndexBuffer);
    pDevice->m_pIndexBuffer = pIndexData;
    pDevice->m_IndexBase = BaseVertexIndex;
}

#define NV_REG(Address) (*(volatile DWORD *)(pRegisters + (Address)))

// Whether the chip still has something to do of what it has been told to read (KickOff): commands that are not read, or a drawing that is not finished.
extern "C" BOOL WINAPI D3DDevice_IsBusy()
{
    BYTE *pRegisters = D3D__pDevice->m_NvBase;

    DWORD Put = NV_REG(NV_PFIFO_CACHE1_DMA_PUT);
    if (Put != NV_REG(NV_PFIFO_CACHE1_DMA_GET))
        return TRUE;

    DWORD Status = NV_REG(NV_PGRAPH_STATUS);
    return Status != 0;
}

// The names of this structure and its values are not in the reference and not proven.
struct D3DFIELD_STATUS { DWORD Field; DWORD VBlankCount; };
#define D3DFIELD_ODD 1
#define D3DFIELD_EVEN 2
#define D3DFIELD_PROGRESSIVE 3

// Which field the television shows now, and how many vertical blanks there have been.
extern "C" void WINAPI D3DDevice_GetDisplayFieldStatus(D3DFIELD_STATUS *pFieldStatus)
{
    CDevice *pDevice = D3D__pDevice;

    pFieldStatus->VBlankCount = pDevice->m_Miniport.m_VBlankCount;
    if (pDevice->m_Miniport.m_CurrentAvInfo & (AV_FLAGS_INTERLACED | AV_FLAGS_FIELD))
        pFieldStatus->Field = pDevice->m_Miniport.m_OddField == 0 ? D3DFIELD_EVEN : D3DFIELD_ODD;
    else
        pFieldStatus->Field = D3DFIELD_PROGRESSIVE;
}

// Tells the chip that a piece of memory is read in tiles, or (pTile NULL, or without memory) no longer is. "NoWait": CMiniport::SetTile waits only for the
// commands that PFIFO has; those that it has not been told of are not looked at.
extern "C" void WINAPI D3D_SetTileNoWait(DWORD Index, CONST D3DTILE *pTile)
{
    CDevice *pDevice = D3D__pDevice;

    if (pTile && pTile->pMemory) {
        D3DTILE Tile = *pTile;

        if (!(Tile.Flags & D3DTILE_FLAGS_ZCOMPRESS)) {
            Tile.ZOffset = 0;
            Tile.ZStartTag = 0;
        }
        pDevice->m_Tiles[Index] = Tile;
        pDevice->m_Miniport.SetTile(Index, (DWORD)Tile.pMemory & D3DADDRESS_MASK, Tile.Size, Tile.Pitch, Tile.Flags, Tile.ZStartTag, Tile.ZOffset);
    } else {
        pDevice->m_Miniport.ClearTile(Index, pDevice->m_Tiles[Index].ZOffset);
        memset(&pDevice->m_Tiles[Index], 0, sizeof(D3DTILE));
    }
}

// Draws only inside some rectangles (eight at most), or with Exclusive only outside of them. Count 0: the viewport is the only border.
// The chip has two ways to cut off: one rectangle for the surface, and eight windows. A single rectangle, or the viewport, goes into the first; else the first
// is the whole surface and the windows do it.
extern "C" void WINAPI D3DDevice_SetScissors(DWORD Count, BOOL Exclusive, CONST D3DRECT *pRects)
{
    CDevice *pDevice = D3D__pDevice;
    float ScaleX = pDevice->m_SuperSampleScaleX;
    float ScaleY = pDevice->m_SuperSampleScaleY;
    PPUSH pPush = pDevice->StartPush();

    PPUSH pNext;
    DWORD X, Y, Width, Height;

    if (Count == 0) {
        X = Round(pDevice->m_Viewport.X * ScaleX);
        Y = Round(pDevice->m_Viewport.Y * ScaleY);
        Width = Round(pDevice->m_Viewport.Width * ScaleX);
        Height = Round(pDevice->m_Viewport.Height * ScaleY);
    } else if (Count == 1 && !Exclusive) {
        X = Round(pRects->x1 * ScaleX);
        Y = Round(pRects->y1 * ScaleY);
        Width = Round(pRects->x2 * ScaleX) - X;
        Height = Round(pRects->y2 * ScaleY) - Y;
    } else {
        Push2(pPush, NV097_SET_SURFACE_CLIP_HORIZONTAL, pDevice->m_ClipWidth << 16, pDevice->m_ClipHeight << 16);
        Push1(pPush + 3, NV097_SET_WINDOW_CLIP_TYPE, Exclusive);

        CONST D3DRECT *pRect = pRects;
        pNext = pPush + 5;
        for (DWORD i = 0; i < Count; i++) {
            Push1(pNext, NV097_SET_WINDOW_CLIP_HORIZONTAL + i * 4, Round(pRect->x1 * ScaleX) | ((Round(pRect->x2 * ScaleX) - 1) << 16));
            Push1(pNext + 2, NV097_SET_WINDOW_CLIP_VERTICAL + i * 4, Round(pRect->y1 * ScaleY) | ((Round(pRect->y2 * ScaleY) - 1) << 16));
            pNext += 4;
            pRect++;
        }
        goto Done;
    }

    // One rectangle, or the viewport. The first window is opened as wide as the surface.
    Push2(pPush, NV097_SET_SURFACE_CLIP_HORIZONTAL, (Width << 16) | X, (Height << 16) | Y);
    Push1(pPush + 3, NV097_SET_WINDOW_CLIP_TYPE, FALSE);
    Push1(pPush + 5, NV097_SET_WINDOW_CLIP_HORIZONTAL, pDevice->m_ClipWidth << 16);
    Push1(pPush + 7, NV097_SET_WINDOW_CLIP_VERTICAL, pDevice->m_ClipHeight << 16);
    pNext = pPush + 9;

Done:
    pDevice->EndPush(pNext);
    memcpy(pDevice->m_Scissors, pRects, Count * sizeof(D3DRECT));
    pDevice->m_ScissorCount = Count;
    pDevice->m_ScissorExclusive = Exclusive;
}

// Shifts everything that is drawn from now on by x and y pixels.
extern "C" void WINAPI D3DDevice_SetScreenSpaceOffset(float x, float y)
{
    CDevice *pDevice = D3D__pDevice;

    pDevice->m_ScreenSpaceOffsetX = x + KELVIN_BORDER;
    pDevice->m_ScreenSpaceOffsetY = y + KELVIN_BORDER;
    CommonSetPassthroughProgram(pDevice);
    pDevice->EndPush(CommonSetViewport(pDevice, pDevice->StartPush()));
}

// What a tool on another computer can ask for: CDevice::Init (0x18a9fb) hands the address of DebugGet to the kernel's debugger, if there is one. The names are
// ours, read off what each number gives back.
#define DEBUGGET_KIND_MASK 0xff000000
#define DEBUGGET_RENDERSTATE 0x89000000     // + the number of the state
#define DEBUGGET_TEXTURESTATE 0x8a000000    // + the stage in bits 8 to 23, the state in the lowest byte
#define DEBUGGET_PALETTE 0x8b000000         // + the stage: the number of colors, then the colors
#define DEBUGGET_WAIT 0x87000001            // no question: waits until the chip has done everything
#define DEBUGGET_SHOWN_BUFFER 0x88000001    // from here on pointers to surfaces and textures
#define DEBUGGET_BACK_BUFFER 0x88000002
#define DEBUGGET_THIRD_BUFFER 0x88000003
#define DEBUGGET_DEPTH_BUFFER 0x88000004
#define DEBUGGET_TEXTURE0 0x88000005
#define DEBUGGET_TILE0 0x88000009           // a whole D3DTILE
#define DEBUGGET_GAMMARAMP 0x88000011       // a whole D3DGAMMARAMP
#define DEBUGGET_PUSH 0x88000012            // m_pPush
#define DEBUGGET_RENDER_TARGET 0x88000013
#define DEBUGGET_UNKNOWN 0x88000014

extern "C" {
DWORD WINAPI D3DPalette_GetSize(D3DPalette *pPalette);
DWORD *WINAPI D3DPalette_Lock2(D3DPalette *pPalette, DWORD Flags);
}

// Writes the answer to *pData; the caller must have room for it. Returns E_INVALIDARG for what it does not know.
HRESULT __cdecl DebugGet(DWORD What, DWORD *pData)
{
    CDevice *pDevice = D3D__pDevice;

    if ((What & DEBUGGET_KIND_MASK) == DEBUGGET_RENDERSTATE) {
        *pData = D3D__RenderState[What & 0xffffff];
        return S_OK;
    }
    if ((What & DEBUGGET_KIND_MASK) == DEBUGGET_TEXTURESTATE) {
        DWORD Type = What & 0xff;
        DWORD Stage = (What >> 8) & 0xffff;

        if (Stage < 4 && Type < 32) {
            *pData = D3D__TextureState[Stage][Type];
            return S_OK;
        }
        return E_INVALIDARG;
    }
    if ((What & DEBUGGET_KIND_MASK) == DEBUGGET_PALETTE) {
        DWORD Stage = What & 0xff;

        if (Stage < 4) {
            D3DPalette *pPalette = pDevice->m_Palettes[Stage];

            if (pPalette) {
                int Size = D3DPalette_GetSize(pPalette);

                if (Size <= 3) {
                    *pData = 1 << (8 - Size);           // 256 colors, 128, 64 or 32
                    CONST DWORD *pColors = D3DPalette_Lock2(pPalette, D3DLOCK_READONLY);
                    memcpy(pData + 1, pColors, *pData * sizeof(DWORD));
                    return S_OK;
                }
            }
        }
        return E_INVALIDARG;
    }
    switch (What) {
    case DEBUGGET_WAIT:
        pDevice->KickOffAndWait();
        return S_OK;
    case DEBUGGET_SHOWN_BUFFER:
        *pData = (DWORD)pDevice->m_pFrameBuffer[1];
        return S_OK;
    case DEBUGGET_BACK_BUFFER:
        *pData = (DWORD)pDevice->m_pFrameBuffer[0];
        return S_OK;
    case DEBUGGET_THIRD_BUFFER:
        *pData = (DWORD)pDevice->m_pFrameBuffer[2];
        return S_OK;
    case DEBUGGET_DEPTH_BUFFER:
        *pData = (DWORD)pDevice->m_pZBuffer;
        return S_OK;
    case DEBUGGET_TEXTURE0:
    case DEBUGGET_TEXTURE0 + 1:
    case DEBUGGET_TEXTURE0 + 2:
    case DEBUGGET_TEXTURE0 + 3:
        *pData = (DWORD)pDevice->m_Textures[What - DEBUGGET_TEXTURE0];
        return S_OK;
    case DEBUGGET_TILE0:
    case DEBUGGET_TILE0 + 1:
    case DEBUGGET_TILE0 + 2:
    case DEBUGGET_TILE0 + 3:
    case DEBUGGET_TILE0 + 4:
    case DEBUGGET_TILE0 + 5:
    case DEBUGGET_TILE0 + 6:
    case DEBUGGET_TILE0 + 7:
        *(D3DTILE *)pData = pDevice->m_Tiles[What - DEBUGGET_TILE0];
        return S_OK;
    case DEBUGGET_GAMMARAMP:
        *(D3DGAMMARAMP *)pData = pDevice->m_Miniport.m_GammaRamp[pDevice->m_Miniport.m_GammaRampIndex];
        return S_OK;
    case DEBUGGET_PUSH:
        *pData = (DWORD)pDevice->m_pPush;
        return S_OK;
    case DEBUGGET_RENDER_TARGET:
        *pData = (DWORD)pDevice->m_pRenderTarget;
        return S_OK;
    case DEBUGGET_UNKNOWN:
        *pData = pDevice->m_Unknown1c1c;
        return S_OK;
    }
    return E_INVALIDARG;
}

// There is only one Direct3D and nobody looks into it. The name is that of the PC's function; the game calls it first of all.
extern "C" void *WINAPI Direct3DCreate8(UINT SDKVersion)
{
    return (void *)1;
}

// What the television encoder was last told (D3DDevice_SetFlickerFilter, D3DDevice_SetSoftDisplayFilter). ..Set is 0 if it must be told again whatever the
// value is: at the start and after the mode was changed (SwapFirstFlip).
BOOL g_SoftDisplayFilterValue;
DWORD g_FlickerFilterValue;
BOOL g_SoftDisplayFilterSet;
BOOL g_FlickerFilterSet;
}
