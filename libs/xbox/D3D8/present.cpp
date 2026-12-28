// Direct3D, present.cpp: shows the finished frame (D3DDevice_Swap). There are two ways, chosen when the device is made (STATE_COPYSWAP):
// - "flip": the back buffer becomes the shown one and the other way round. Only the addresses in the surfaces change places (SwapFlip). This game uses this
//   way: it has one back buffer and no multisampling.
// - "copy": the back buffer is larger than the shown one, or is to keep its contents. It is drawn into the shown one as a texture on one triangle, smaller and
//   filtered (SwapCopy); all states that this needs are saved before and put back afterwards.
// In both the chip itself reports when the frame is ready, with a software method; the interrupt then shows the buffer in the right vertical blank
// (interrupt.cpp).
// The processor never gets further ahead than the frame before the last one (SwapStart).
// Eleven of the twelve functions are text of the reference, changed where the program differs; the last one, which draws a texture into a buffer, is written
// from the program.
// (The reference is the decompilation of Jet Set Radio Future: libs/README.md, "Where the text comes from".)
#include "device.h"
#include "pusher.h"
#include "pixelcont.h"
#include "state.h"

#define g_pDevice D3D__pDevice

namespace D3D {

// The states of the first texture stage for the copy: (state, value). The color is that of the texture alone, read plainly and not beyond its edge.
extern const __declspec(selectany) DWORD g_AntiAliasedTextureStates[22] = {
    D3DTSS_COLOROP, D3DTOP_SELECTARG1,
    D3DTSS_COLORARG1, D3DTA_TEXTURE,
    D3DTSS_ALPHAOP, D3DTOP_DISABLE,
    D3DTSS_TEXCOORDINDEX, 0,
    D3DTSS_ADDRESSU, D3DTADDRESS_CLAMP,
    D3DTSS_ADDRESSV, D3DTADDRESS_CLAMP,
    D3DTSS_COLORKEYOP, 0,
    D3DTSS_COLORSIGN, 0,
    D3DTSS_ALPHAKILL, 0,
    D3DTSS_MINFILTER, D3DTEXF_LINEAR,       // SwapSetState then sets D3DRS_SWAPFILTER for both
    D3DTSS_MAGFILTER, D3DTEXF_LINEAR,
};
#define g_AntiAliasedTextureStatesCount 11

// The render states for drawing the copy: (state, value). Everything is off that could change a pixel or leave it out, but for dithering.
extern const __declspec(selectany) DWORD g_AntiAliasedRenderStates[40] = {
    D3DRS_FILLMODE, D3DFILL_SOLID,
    D3DRS_BACKFILLMODE, D3DFILL_SOLID,
    D3DRS_CULLMODE, D3DCULL_NONE,
    D3DRS_DITHERENABLE, TRUE,
    D3DRS_ALPHATESTENABLE, FALSE,
    D3DRS_ALPHABLENDENABLE, FALSE,
    D3DRS_FOGENABLE, FALSE,
    D3DRS_EDGEANTIALIAS, FALSE,
    D3DRS_STENCILENABLE, FALSE,
    D3DRS_LIGHTING, FALSE,
    D3DRS_MULTISAMPLEMASK, 0xffffffff,
    D3DRS_LOGICOP, D3DLOGICOP_NONE,
    D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_ALL,
    D3DRS_YUVENABLE, FALSE,
    D3DRS_SPECULARENABLE, FALSE,
    D3DRS_ZBIAS, 0,
    D3DRS_MULTISAMPLERENDERTARGETMODE, 0,
    D3DRS_STIPPLEENABLE, FALSE,
    D3DRS_SOLIDOFFSETENABLE, FALSE,
    D3DRS_SWATHWIDTH, 0xf,
};
#define g_AntiAliasedRenderStatesCount 20

// The vertex program for the copy, two instructions: position = v0, texture coordinate 0 = v9. How it was read: g_PassthroughProgramFogW in vshader.cpp.
extern const __declspec(selectany) DWORD g_SwapVertexShader[8] = {      // ours
    0x00000000, 0x0020001b, 0x0836106c, 0x2070f800,
    0x00000000, 0x0020121b, 0x0836106c, 0x2070f849,
};

// What the copy changes, as it was before.
struct SwapSavedState {
    PixelShader *pPixelShader;
    DWORD VertexShaderHandle;               // saved, but never read
    DWORD Stage1ColorOp;
    DWORD PSTextureModes;
    DWORD RenderState[g_AntiAliasedRenderStatesCount];
    DWORD TextureState[g_AntiAliasedTextureStatesCount];
    DWORD PixelShaderState[D3DRS_PS_MAX];   // this and PSTextureModes only if there is a pixel shader
};

// Sets a state unless it has the value already. A "pure" device does not remember the simple states: for one of them the value is always set, but cannot be put
// back afterwards (Restore).
__forceinline void SwapSetRenderState(LONG State, DWORD Value, BOOL Restore)
{
    BOOL saved = (State >= D3DRS_SIMPLE_MAX) || !(g_pDevice->m_StateFlags & STATE_PUREDEVICE);

    if (Restore && !saved)
        return;
    if (saved && Value == D3D__RenderState[State])
        return;
    D3DDevice_SetRenderStateNotInline(State, Value);
}

__forceinline void SwapSetTextureState(DWORD Stage, DWORD Type, DWORD Value)
{
    if (Value == D3D__TextureState[Stage][Type])
        return;
    D3DDevice_SetTextureStageStateNotInline(Stage, Type, Value);
}

// The value of the software method with which a swap ends: where the buffer is and when to show it (NVX_FLIP_IMMEDIATE in pusher.h). An interval of 0 counts as
// D3DPRESENT_INTERVAL_ONE.
__forceinline DWORD SwapFlipValue(DWORD Address)        // ours
{
    DWORD Interval = D3D__RenderState[D3DRS_PRESENTATIONINTERVAL];

    if (Interval == 0)
        Interval = D3DPRESENT_INTERVAL_ONE;
    if (Interval & D3DPRESENT_INTERVAL_ONE)
        Address |= 1;                       // so many vertical blanks (FLIP_INTERVAL_MASK)
    if (Interval & D3DPRESENT_INTERVAL_TWO)
        Address |= 2;
    if (Interval & D3DPRESENT_INTERVAL_THREE)
        Address |= 3;
    if (Interval & D3DPRESENT_INTERVAL_IMMEDIATE)
        Address |= FLIP_NO_WAIT;
    return (Address << NVX_SHIFT) | NVX_FLIP_IMMEDIATE;
}

// Saves the states that SwapSetState will change, out of the library's copy.
static void SwapSaveState(SwapSavedState *pSave)
{
    DWORD i;
    CDevice *pDevice = g_pDevice;

    pSave->pPixelShader = pDevice->m_pPixelShader;
    pSave->VertexShaderHandle = pDevice->m_VertexShaderHandle;
    pSave->Stage1ColorOp = D3D__TextureState[1][D3DTSS_COLOROP];
    for (i = 0; i < g_AntiAliasedRenderStatesCount; i++)
        pSave->RenderState[i] = D3D__RenderState[g_AntiAliasedRenderStates[2 * i]];
    for (i = 0; i < g_AntiAliasedTextureStatesCount; i++)
        pSave->TextureState[i] = D3D__TextureState[0][g_AntiAliasedTextureStates[2 * i]];
    if (pSave->pPixelShader) {
        for (i = 0; i < D3DRS_PS_MAX; i++)
            pSave->PixelShaderState[i] = D3D__RenderState[i];
        pSave->PSTextureModes = D3D__RenderState[D3DRS_PSTEXTUREMODES];
    }
}

// The very first flip after the mode was chosen (CMiniport::SetVideoMode): only now the television is switched to it, so that nothing half drawn is seen. The
// kernel does it in several steps, one in each vertical blank.
static void SwapFirstFlip(CDevice *pDevice)
{
    DWORD DisplayMode = pDevice->m_Miniport.m_DisplayMode;
    DWORD Format = pDevice->m_Miniport.m_Format;
    DWORD Pitch = pDevice->m_Miniport.m_SurfacePitch;
    void *RegisterBase = pDevice->m_Miniport.m_RegisterBase;
    void *SavedDataAddress;
    ULONG Step;
    ULONG Field;

    KickOffAndWaitForIdle();

    // If the buffer holds one field alone, the kernel gets half the pitch. HalDacSetStart (mpscan.cpp) counts with the same half.
    if (pDevice->m_Miniport.m_CurrentAvInfo & AV_FLAGS_FIELD)
        Pitch /= 2;

    DWORD flipAddress = pDevice->m_pFrameBuffer[1]->Data;
    Step = 0;
    do {
        D3DDevice_BlockUntilVerticalBlank();
        Step = AvSetDisplayMode(RegisterBase, Step, DisplayMode, Format, Pitch, flipAddress);
    } while (Step);

    if (pDevice->m_Miniport.m_CurrentAvInfo & AV_FLAGS_FIELD)
        AvSendTVEncoderOption(pDevice->m_Miniport.m_RegisterBase, AV_OPTION_FLICKER_FILTER, 0, NULL);

    // Which field is shown now? The count of vertical blanks must be odd when the field is even, and the other way round.
    AvSendTVEncoderOption(pDevice->m_Miniport.m_RegisterBase, AV_OPTION_GUESS_FIELD, 0, &Field);
    if ((pDevice->m_Miniport.m_VBlankCount & 1) == (Field & 1))
        pDevice->m_Miniport.m_VBlankCount++;

    // The next call of these two must really set something.
    g_FlickerFilterSet = FALSE;
    g_SoftDisplayFilterSet = FALSE;

    pDevice->m_Miniport.FirstFlip();

    // Frees the buffer that was kept, and shown, while the console started this program.
    SavedDataAddress = AvGetSavedDataAddress();
    if (SavedDataAddress != NULL) {
        ULONG AllocSize = MmQueryAllocationSize(SavedDataAddress);
        MmPersistContiguousMemory(SavedDataAddress, AllocSize, FALSE);
        MmFreeContiguousMemory(SavedDataAddress);
        AvSetSavedDataAddress(NULL);
    }

    AvSendTVEncoderOption(RegisterBase, AV_OPTION_BLANK_SCREEN, FALSE, NULL);
    pDevice->m_Miniport.m_FirstFlip = FALSE;
}

// Sets all that SwapCopyBlt needs, but for the render target and the texture.
static void SwapSetState()
{
    DWORD i;
    CDevice *pDevice = g_pDevice;

    for (i = 0; i < g_AntiAliasedRenderStatesCount; i++)
        SwapSetRenderState(g_AntiAliasedRenderStates[2 * i], g_AntiAliasedRenderStates[2 * i + 1], FALSE);
    for (i = 0; i < g_AntiAliasedTextureStatesCount; i++)
        SwapSetTextureState(0, g_AntiAliasedTextureStates[2 * i], g_AntiAliasedTextureStates[2 * i + 1]);

    D3DDevice_SetPixelShader(0);

    DWORD filter = D3D__RenderState[D3DRS_SWAPFILTER];
    SwapSetTextureState(0, D3DTSS_MINFILTER, filter);
    SwapSetTextureState(0, D3DTSS_MAGFILTER, filter);
    SwapSetTextureState(1, D3DTSS_COLOROP, D3DTOP_DISABLE);

    SetState();
    LoadVertexShaderProgram(g_SwapVertexShader, ARRAYSIZE(g_SwapVertexShader));

    PPUSH pPush = pDevice->StartPush();
    Push2(pPush, NV097_SET_TRANSFORM_EXECUTION_MODE, TRANSFORM_MODE_PROGRAM, FALSE);
    Push1(pPush + 3, NV097_SET_TRANSFORM_PROGRAM_START, 0);
    Push2f(pPush + 5, NV097_SET_CLIP_MIN, 0.0f, 16777215.0f);        // the largest depth of all formats without floating numbers
    pDevice->EndPush(pPush + 8);
}

// Puts back what SwapSetState changed. A pure device has no copy of the vertex program and of the pixel shader's render states: there the pixel shader is set
// as it was made, and the game must load its vertex program again itself.
static void SwapRestoreState(SwapSavedState *pSave)
{
    DWORD i;
    CDevice *pDevice = g_pDevice;

    D3DDevice_SetPixelShader((DWORD)pSave->pPixelShader);
    BOOL pure = pDevice->m_StateFlags & STATE_PUREDEVICE;

    SwapSetTextureState(1, D3DTSS_COLOROP, pSave->Stage1ColorOp);
    for (i = 0; i < g_AntiAliasedRenderStatesCount; i++)
        SwapSetRenderState(g_AntiAliasedRenderStates[2 * i], pSave->RenderState[i], TRUE);
    for (i = 0; i < g_AntiAliasedTextureStatesCount; i++)
        SwapSetTextureState(0, g_AntiAliasedTextureStates[2 * i], pSave->TextureState[i]);

    if (!pure) {
        if (pSave->pPixelShader) {
            for (i = 0; i < D3DRS_PS_MAX; i++) {
                // A shader without a final combiner of its own must not set the two states for it: LazySetFog sets them.
                if (pSave->pPixelShader->pPSDef->PSFinalCombinerInputsABCD || pSave->pPixelShader->pPSDef->PSFinalCombinerInputsEFG ||
                    i < D3DRS_PSFINALCOMBINERINPUTSABCD || i > D3DRS_PSFINALCOMBINERINPUTSEFG)
                    D3DDevice_SetRenderStateNotInline(i, pSave->PixelShaderState[i]);
            }
            D3DDevice_SetRenderStateNotInline(D3DRS_PSTEXTUREMODES, pSave->PSTextureModes);
        }
        LoadVertexShaderProgram(pDevice->m_VertexShaderProgramSlots[0], ARRAYSIZE(g_SwapVertexShader));     // the two instructions that were overwritten
    }

    PPUSH pPush = pDevice->StartPush();
    if (!(pDevice->m_pVertexShader->Flags & (VERTEXSHADER_PASSTHROUGH | VERTEXSHADER_PROGRAM))) {
        Push1(pPush, NV097_SET_TRANSFORM_EXECUTION_MODE, TRANSFORM_MODE_FIXED);
        pPush += 2;
    } else {
        Push2(pPush, NV097_SET_TRANSFORM_EXECUTION_MODE, TRANSFORM_MODE_PROGRAM, pDevice->m_pVertexShader->Flags & VERTEXSHADER_WRITE);
        Push1(pPush + 3, NV097_SET_TRANSFORM_PROGRAM_START, pDevice->m_VertexShaderStart);
        pPush += 5;
    }
    pDevice->EndPush(CommonSetViewport(pDevice, pPush));
}

// Remembers the game's render target, depth buffer, textures and viewport, and holds them so that none goes meanwhile.
static void SwapSaveSurfaces(CDevice *pDevice)
{
    pDevice->m_pSaveRenderTarget = pDevice->m_pRenderTarget;
    pDevice->m_pSaveRenderTarget->AddRef();
    pDevice->m_pSaveZBuffer = pDevice->m_pZBuffer;
    if (pDevice->m_pSaveZBuffer)
        pDevice->m_pSaveZBuffer->AddRef();
    for (DWORD i = 0; i < 4; i++) {
        pDevice->m_pSaveTexture[i] = pDevice->m_Textures[i];
        if (pDevice->m_pSaveTexture[i])
            pDevice->m_pSaveTexture[i]->AddRef();
    }
    pDevice->m_SaveViewport = pDevice->m_Viewport;      // SetRenderTarget will change it
}

static void SwapRestoreSurfaces(CDevice *pDevice)
{
    D3DDevice_SetRenderTarget(pDevice->m_pSaveRenderTarget, pDevice->m_pSaveZBuffer);
    D3DDevice_SetViewport(&pDevice->m_SaveViewport);
    pDevice->m_pSaveRenderTarget->Release();
    if (pDevice->m_pSaveZBuffer)
        pDevice->m_pSaveZBuffer->Release();
    for (DWORD i = 0; i < 4; i++) {
        D3DDevice_SetTexture(i, pDevice->m_pSaveTexture[i]);
        if (pDevice->m_pSaveTexture[i])
            pDevice->m_pSaveTexture[i]->Release();
    }
}

// Draws the texture of stage 0, m_AntiAliasScaleX by Y times as large, over the whole render target. It is a triangle four times as wide and high as the
// target, so that the target lies in it whole; the rest is cut off.
static void SwapCopyBlt(CDevice *pDevice)
{
    FLOAT xScale = pDevice->m_AntiAliasScaleX;
    FLOAT yScale = pDevice->m_AntiAliasScaleY;
    DWORD width = PixelJar::GetWidth(pDevice->m_pRenderTarget);
    DWORD height = PixelJar::GetHeight(pDevice->m_pRenderTarget);
    DWORD filter = D3D__TextureState[0][D3DTSS_MINFILTER];
    FLOAT uAdjust = 0.0f;
    FLOAT vAdjust = 0.0f;

    if (filter == D3DTEXF_QUINCUNX || filter == D3DTEXF_GAUSSIANCUBIC) {
        if (xScale == 2.0f)
            uAdjust = 0.5f;
        if (yScale == 2.0f)
            vAdjust = 0.5f;
    }

    D3DDevice_Begin(D3DPT_TRIANGLELIST);
    D3DDevice_SetVertexData2f(D3DVSDE_TEXCOORD0, uAdjust, vAdjust);
    D3DDevice_SetVertexData2f(D3DVSDE_POSITION, 0.0f, 0.0f);
    D3DDevice_SetVertexData2f(D3DVSDE_TEXCOORD0, uAdjust + 4.0f * (width * xScale), vAdjust);
    D3DDevice_SetVertexData2f(D3DVSDE_POSITION, 4.0f * width, 0.0f);
    D3DDevice_SetVertexData2f(D3DVSDE_TEXCOORD0, uAdjust, vAdjust + 4.0f * (height * yScale));
    D3DDevice_SetVertexData2f(D3DVSDE_POSITION, 0.0f, 4.0f * height);
    D3DDevice_End();
}

// The swap by copying. Flags may ask for a half of it: with D3DSWAP_COPY or D3DSWAP_BYPASSCOPY the shown buffer becomes the render target and the back buffer
// the texture of stage 0, and with the first the copy is drawn; with D3DSWAP_FINISH everything is put back and, if there are three buffers, the new one is
// shown. With two buffers the chip waits for the vertical blank and copies into the very buffer that is shown.
static void SwapCopy(CDevice *pDevice, DWORD Flags)
{
    PPUSH pPush;
    SwapSavedState savedState;

    if (Flags & (D3DSWAP_COPY | D3DSWAP_BYPASSCOPY)) {
        // With three buffers the copy goes into the one that is not shown.
        if (pDevice->m_FrameBufferCount == 3) {
            D3DSurface *pBuffer1 = pDevice->m_pFrameBuffer[1];
            D3DSurface *pBuffer2 = pDevice->m_pFrameBuffer[2];
            DWORD OldData = pBuffer2->Data;
            DWORD OldLock = pBuffer2->Lock;

            pBuffer2->Data = pBuffer1->Data;
            pBuffer2->Lock = pBuffer1->Lock;
            pBuffer1->Data = OldData;
            pBuffer1->Lock = OldLock;
        }

        SwapSaveSurfaces(pDevice);
        D3DDevice_SetRenderTarget(pDevice->m_pFrameBuffer[1], NULL);
        D3DDevice_SetTexture(0, (D3DBaseTexture *)pDevice->m_pFrameBuffer[0]);
        D3DDevice_SetTexture(1, NULL);
        D3DDevice_SetTexture(2, NULL);
        D3DDevice_SetTexture(3, NULL);
        if (Flags & D3DSWAP_COPY) {
            SwapSaveState(&savedState);
            SwapSetState();
        }

        pPush = pDevice->StartPush();
        if (pDevice->m_FrameBufferCount < 3) {
            if (D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] != D3DPRESENT_INTERVAL_IMMEDIATE) {
                Push1(pPush, NV097_WAIT_FOR_IDLE, 0);
                pPush += 2;
            }
            Push1(pPush, NV097_NO_OPERATION, SwapFlipValue(pDevice->m_pFrameBuffer[1]->Data));
            Push1(pPush + 2, NV097_FLIP_INCREMENT_WRITE, 0);
            Push1(pPush + 4, NV097_NO_OPERATION, 0);
            Push1(pPush + 6, NV097_FLIP_STALL, 0);
            pPush += 8;
        } else {
            Push1(pPush, NV097_FLIP_INCREMENT_WRITE, 0);
            Push1(pPush + 2, NV097_NO_OPERATION, 0);
            Push1(pPush + 4, NV097_FLIP_STALL, 0);
            pPush += 6;
        }
        pDevice->EndPush(pPush);
    }

    if (Flags & D3DSWAP_COPY) {
        SwapCopyBlt(pDevice);
        SwapRestoreState(&savedState);
    }

    if (Flags & D3DSWAP_FINISH) {
        SwapRestoreSurfaces(pDevice);
        if (pDevice->m_FrameBufferCount == 3) {
            pPush = pDevice->StartPush();
            Push1(pPush, NV097_WAIT_FOR_IDLE, 0);
            Push1(pPush + 2, NV097_NO_OPERATION, SwapFlipValue(pDevice->m_pFrameBuffer[1]->Data));
            pDevice->EndPush(pPush + 4);
        }
    }
}

// The swap by exchange. The surfaces keep their places in m_pFrameBuffer, but their addresses go round: the back buffer (0) hands its address to the shown one
// (1), and gets that of the last one.
// Then the chip is told: when everything is drawn, show the buffer (software method); count on, wait until the new back buffer is no longer shown, and draw
// into it from now on.
static void SwapFlip(CDevice *pDevice)
{
    DWORD i = pDevice->m_FrameBufferCount - 1;
    D3DSurface *pBufferThis = pDevice->m_pFrameBuffer[i];
    DWORD OldData = pBufferThis->Data;
    DWORD OldLock = pBufferThis->Lock;

    do {
        D3DSurface *pBufferNext = pDevice->m_pFrameBuffer[i - 1];

        pBufferThis->Data = pBufferNext->Data;
        pBufferThis->Lock = pBufferNext->Lock;
        pBufferThis = pBufferNext;
    } while (--i != 0);
    pBufferThis->Data = OldData;
    pBufferThis->Lock = OldLock;

    PPUSH pPush = pDevice->StartPush();
    DWORD flipAddress = pDevice->m_pFrameBuffer[1]->Data;

    Push1(pPush, NV097_WAIT_FOR_IDLE, 0);
    Push1(pPush + 2, NV097_NO_OPERATION, SwapFlipValue(flipAddress));
    Push1(pPush + 4, NV097_FLIP_INCREMENT_WRITE, 0);
    Push1(pPush + 6, NV097_NO_OPERATION, 0);
    pPush += 8;

    // If the game draws into something else now, the wait can come later: SetRenderTarget sends it when the back buffer is the target again.
    if (pDevice->m_pRenderTarget == pDevice->m_pFrameBuffer[0] || D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] == D3DPRESENT_INTERVAL_IMMEDIATE) {
        Push1(pPush, NV097_FLIP_STALL, 0);
        pPush += 2;
    } else {
        pDevice->m_StateFlags |= STATE_FLIPSTALLPENDING;
    }

    Push1(pPush, NV097_SET_SURFACE_COLOR_OFFSET, pDevice->m_pFrameBuffer[0]->Data);
    pDevice->EndPush(pPush + 2);
}

// The end of both ways: a mark, for SwapStart of the swap after the next.
static void SwapFinish(CDevice *pDevice)
{
    pDevice->RecordSurfaceWritePush(pDevice->m_pFrameBuffer[1]);
    pDevice->m_SwapTime[pDevice->m_SwapCount & 1] = SetFence(0);
    if (pDevice->m_Miniport.m_FirstFlip)
        SwapFirstFlip(pDevice);
}

// The beginning of both ways: tells the chip of all commands of the frame, and waits if the game is too far ahead.
__forceinline void SwapStart(CDevice *pDevice)
{
    SetFence(0);

    // The game may not be further ahead of the chip than this: the frame before the last one must be finished.
    DWORD blockTime = pDevice->m_SwapTime[(pDevice->m_SwapCount - 1) & 1];
    if (blockTime != 0)
        BlockOnTime(blockTime, BLOCK_FOR_SWAP);
    pDevice->m_SwapCount++;
}

void WINAPI CaptureBeforeSwap();            // ours: 0x187f50
void WINAPI CaptureAfterSwap();             // ours: 0x188380

// Ends a frame and shows it. Flags: D3DSWAP_; 0 is a whole swap, and the game asks for nothing else. Returns how many swaps there have been.
// It returns before the frame is shown, and mostly before the chip has drawn it. Afterwards the lights are sent again with the next drawing; the program does
// not say why.
extern "C" DWORD WINAPI D3DDevice_Swap(DWORD Flags)
{
    CDevice *pDevice = g_pDevice;

    if (pDevice->m_CaptureCommand || pDevice->m_CaptureFlags)
        CaptureBeforeSwap();

    if (Flags == 0)
        Flags = D3DSWAP_COPY | D3DSWAP_FINISH;

    if (pDevice->m_StateFlags & STATE_COPYSWAP) {
        if (Flags & (D3DSWAP_COPY | D3DSWAP_BYPASSCOPY))
            SwapStart(pDevice);
        SwapCopy(pDevice, Flags);
        if (Flags & D3DSWAP_FINISH)
            SwapFinish(pDevice);
    } else if (Flags & D3DSWAP_FINISH) {
        SwapStart(pDevice);
        SwapFlip(pDevice);
        SwapFinish(pDevice);
    }

    if (Flags & D3DSWAP_FINISH) {
        D3D__DirtyFlags |= D3DDIRTYFLAG_ALL_LIGHTING;
        if (pDevice->m_CaptureCommand || pDevice->m_CaptureFlags)
            CaptureAfterSwap();
    }
    return pDevice->m_SwapCount;
}

// Draws a texture into a surface, smaller by Scale and filtered, with the means of the copying swap. For the tool that films the game (CapturePicture in
// capture.cpp).
void WINAPI CopyFiltered(D3DSurface *pRenderTarget, D3DBaseTexture *pTexture, FLOAT Scale)     // ours
{
    CDevice *pDevice = g_pDevice;
    SwapSavedState savedState;

    SwapSaveSurfaces(pDevice);
    D3DDevice_SetRenderTarget(pRenderTarget, NULL);
    D3DDevice_SetTexture(0, pTexture);
    SwapSaveState(&savedState);
    SwapSetState();

    FLOAT OldScaleX = pDevice->m_AntiAliasScaleX;
    FLOAT OldScaleY = pDevice->m_AntiAliasScaleY;
    DWORD OldFilter = D3D__TextureState[0][D3DTSS_MINFILTER];

    pDevice->m_AntiAliasScaleX = Scale;
    pDevice->m_AntiAliasScaleY = Scale;
    D3D__TextureState[0][D3DTSS_MINFILTER] = D3DTEXF_GAUSSIANCUBIC;
    SwapCopyBlt(pDevice);
    pDevice->m_AntiAliasScaleX = OldScaleX;
    pDevice->m_AntiAliasScaleY = OldScaleY;
    D3D__TextureState[0][D3DTSS_MINFILTER] = OldFilter;

    SwapRestoreState(&savedState);
    SwapRestoreSurfaces(pDevice);
}

}
