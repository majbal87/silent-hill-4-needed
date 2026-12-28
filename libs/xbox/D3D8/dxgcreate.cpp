// Direct3D, dxgcreate.cpp: makes the device and takes it down again. 0x189bc0 to 0x18abdb. Direct3D_CreateDevice (direct3d.cpp) calls CDevice::Init and, if
// that fails, CDevice::UnInit; D3DDevice_Reset calls the two functions for the frame buffers.
// Init goes in this order: memory for what the chip writes back, the push buffer, the chip itself (CMiniport::InitHardware), the objects that commands can
// name, the first commands, the frame buffers, the television's mode, all states, and a depth buffer that is cleared.
// CDevice::FreeFrameBuffers and InitializeFrameBuffers are named after an open set of byte patterns (libs/README.md, "Names"); all other names are ours.
#include "device.h"
#include "pusher.h"
#include "pixelcont.h"
#include "state.h"
#include "surface.h"
#include "miniport.h"

// MultiSampleType: how much larger a frame is drawn than it is shown, and with which filter the swap makes it smaller again. The names are ours. The game
// passes MULTISAMPLE_NONE.
#define MULTISAMPLE_NONE 0x0011
#define MULTISAMPLE_WIDTH(type) (((type) >> 4) & 0xf)
#define MULTISAMPLE_HEIGHT(type) ((type) & 0xf)
#define MULTISAMPLE_QUINCUNX 0x0100
#define MULTISAMPLE_GAUSSIAN 0x0200
#define MULTISAMPLE_BY_CHIP 0x1000          // the chip takes several samples for each pixel by itself ...
#define MULTISAMPLE_BY_SIZE 0x2000          // ... or everything is drawn larger
#define MULTISAMPLE_FORMAT_MASK 0xf0000     // another format for the back buffer than for the shown one
#define MULTISAMPLE_FORMAT_X1R5G5B5 0x10000
#define MULTISAMPLE_FORMAT_R5G6B5 0x20000
#define MULTISAMPLE_FORMAT_X8R8G8B8 0x30000
#define MULTISAMPLE_FORMAT_A8R8G8B8 0x40000
#define GPU_MEMORY 0xbe800000               // for XMemAlloc (state.h): for frame buffers: in one piece, written past the cache, aligned to 16 KB
#define TILE_SIZE_MASK 0x3fff               // a tile's size is a multiple of 16 KB
#define WIDTH_WITHOUT_TILES 1920            // a frame that is drawn 1920 pixels wide is kept without tiles

#define MEMORY_D3D_NOTIFIERS 0xac800000     // for XMemAlloc (state.h): in one piece, aligned to 4 KB, ordinary memory otherwise
#define NOTIFIER_BYTES 0x20                 // ours: each of the three parts of it
#define MEMORY_FOR_ALL_OBJECTS 0x07ffafff   // the last byte of the memory that the chip may use
#define AVOID_THE_CACHE __asm wbinvd        // write everything back, so that the chip reads what the processor wrote. This compiler has no other way to say it

// The numbers by which commands name the objects that Init makes (OBJECTINFO::Handle). The first eleven are stretches of memory, the others draw or copy, or
// keep a setting for one that does; the last stands where an object could be named and none is wanted.
#define DMA_NOTIFY 2
#define DMA_ALL_A 3
#define DMA_TO_MEMORY 4
#define DMA_FROM_MEMORY 5
#define DMA_PUSHBUFFER 6
#define DMA_SEMAPHORE_COPY 7
#define DMA_GPU_TIME 8
#define DMA_COLOR 9
#define DMA_ZETA 10
#define DMA_COPY 11
#define DMA_REPORT 12
#define OBJECT_KELVIN 0x0d
#define OBJECT_MEMORY_FORMAT 0x0e
#define OBJECT_BLIT 0x10
#define OBJECT_SURFACES 0x11
#define OBJECT_PATTERN 0x12
#define OBJECT_COLOR_KEY 0x13
#define OBJECT_ROP 0x14
#define OBJECT_BETA 0x15
#define OBJECT_BETA4 0x16
#define OBJECT_CLIP 0x18
#define OBJECT_NULL 0x19

// The first commands to an object say which stretches of memory it works with.
#define NV097_SET_CONTEXT_DMA_NOTIFIES 0x0180
#define NV097_SET_CONTEXT_DMA_STATE 0x0190
#define NV097_SET_CONTEXT_DMA_REPORT 0x01a8
#define NV097_SET_FLAT_SHADE_OP 0x09fc      // which corner gives a triangle its color with flat shading; 1: the first, as in Direct3D
#define NV097_SET_EDGE_FLAG 0x16bc
#define NV097_SET_SEMAPHORE_OFFSET 0x1d6c
#define NV097_SET_SHADOW_ZSLOPE_THRESHOLD 0x1e68
#define NVX_SET_OBJECT 0x0000               // puts an object behind a subchannel; further commands on the subchannel are for it
#define NVX_SET_CONTEXT_DMA_NOTIFY 0x0180
#define NV09F_SET_CONTEXT_COLOR_KEY 0x0184
#define NV09F_SET_OPERATION 0x02fc
#define NV062_SET_CONTEXT_DMA_IMAGE_SOURCE 0x0184
#define SUBCH_KELVIN 0
#define SUBCH_MEMORY_FORMAT 1
#define SUBCH_PATTERN 5
#define SRCCOPY_OPERATION 3                 // copy the pixels as they are
#define D3DDIRTYFLAG_EVERYTHING 0xff7f7f    // ours: all bits up to the lights but D3DDIRTYFLAG_BACK_LIGHTS, and 0x80, which nobody uses
#define START_OF_MEMORY ((DWORD *)0x80000000)
#define D3DRS_MAX 0xa6                      // the number of render states
#define STATE_SET_ELSEWHERE 0xdeadbeef      // ours
#define FLOAT_1 0x3f800000                  // ours: the bits of 1.0f and of 64.0f
#define FLOAT_64 0x42800000

extern "C" {
void WINAPI D3DDevice_SetShaderConstantMode(DWORD Mode);
void WINAPI D3DDevice_SetTransform(DWORD State, CONST D3DMATRIX *pMatrix);
void WINAPI D3DDevice_SetScreenSpaceOffset(float x, float y);
void WINAPI D3DDevice_SetVertexShader(DWORD Handle);
void WINAPI D3DDevice_SetFlickerFilter(DWORD Filter);
void WINAPI D3DDevice_SetSoftDisplayFilter(BOOL Enable);
}

namespace D3D {
void WINAPI ShortDelay();                   // 0x185b30
HRESULT __cdecl DebugGet(DWORD What, DWORD *pValue);        // 0x181650
extern VertexShader g_SelectedFixedFunctionShader;          // 0x192850
extern VertexShader g_PassthroughShader;    // 0x192738, ours: Init alone uses it
extern void *g_NvBase;                      // 0x18fd1c

// The size of the push buffer, and after how many bytes the chip is told of new commands (names ours). 0: Direct3D_CreateDevice takes its own numbers. Only
// direct3d.cpp and pusher.cpp use them; they stand here because the program has them behind the variables of capture.cpp and in front of the one of
// interrupt.cpp, and its files lie in this order.
DWORD g_KickOffSize;                        // 0x1929a8
DWORD g_PushBufferSize;                     // 0x1929ac

// What a texture stage is set to at first, one byte for each state (D3DTSS_).
extern const BYTE g_InitialTextureStates[32] = {
    1, 1, 1,                                // ADDRESSU, ADDRESSV, ADDRESSW: repeat the texture
    1, 1, 0,                                // MAGFILTER, MINFILTER: D3DTEXF_POINT; MIPFILTER: none
    0, 0, 1, 0, 0, 0,                       // MIPMAPLODBIAS, MAXMIPLEVEL, MAXANISOTROPY, COLORKEYOP, COLORSIGN, ALPHAKILL
    D3DTOP_DISABLE, D3DTA_CURRENT, D3DTA_TEXTURE, D3DTA_CURRENT,        // COLOROP, COLORARG0, COLORARG1, COLORARG2
    D3DTOP_DISABLE, D3DTA_CURRENT, D3DTA_TEXTURE, D3DTA_CURRENT,        // ALPHAOP, ALPHAARG0, ALPHAARG1, ALPHAARG2
    D3DTA_CURRENT,                          // RESULTARG
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0         // TEXTURETRANSFORMFLAGS, the six BUMPENV states, TEXCOORDINDEX (InitializeStates sets it), BORDERCOLOR, COLORKEYCOLOR; the last is not used
};

// And the render states from D3DRS_PS_MAX on. STATE_SET_ELSEWHERE: InitializeStates leaves these three out, InitializeFrameBuffers sets them.
extern const DWORD g_InitialRenderStates[D3DRS_MAX - D3DRS_PS_MAX] = {
    D3DCMP_LESSEQUAL, D3DCMP_ALWAYS, FALSE, FALSE, 0,               // 0x39: ZFUNC, ALPHAFUNC, ALPHABLENDENABLE, ALPHATESTENABLE, ALPHAREF
    1, 0, TRUE, FALSE, D3DSHADE_GOURAUD,                            // 0x3e: SRCBLEND (one), DESTBLEND (zero), ZWRITEENABLE, DITHERENABLE, SHADEMODE
    D3DCOLORWRITEENABLE_ALL, D3DSTENCILOP_KEEP, D3DSTENCILOP_KEEP, D3DCMP_ALWAYS,       // 0x43: COLORWRITEENABLE, STENCILZFAIL, STENCILPASS, STENCILFUNC
    0, 0xffffffff, 0xffffffff,                                      // 0x47: STENCILREF, STENCILMASK, STENCILWRITEMASK
    D3DBLENDOP_ADD, 0, 4,                                           // 0x4a: BLENDOP, BLENDCOLOR, SWATHWIDTH
    0, 0, FALSE, FALSE, FALSE,                                      // 0x4d: POLYGONOFFSETZSLOPESCALE, POLYGONOFFSETZOFFSET, POINT-, WIREFRAME-, SOLIDOFFSETENABLE
    1, FALSE, 0, 0, 0, 0, 0, 0, 0, 0,                               // 0x52: DEPTHCLIPCONTROL, STIPPLEENABLE; 0x54 to 0x5b are not used
    FALSE, 0, 0, FLOAT_1, FLOAT_1, FALSE,                           // 0x5c: FOGENABLE, FOGTABLEMODE, FOGSTART, FOGEND, FOGDENSITY, RANGEFOGENABLE
    0, 0, 0, 0,                                                     // 0x62: WRAP0 to WRAP3
    TRUE, FALSE, TRUE, TRUE,                                        // 0x66: LIGHTING, SPECULARENABLE, LOCALVIEWER, COLORVERTEX
    D3DMCS_COLOR2, D3DMCS_COLOR1, 0, 0,                             // 0x6a: where the colors of the back come from: specular, diffuse, ambient, emissive
    D3DMCS_COLOR2, D3DMCS_COLOR1, 0, 0,                             // 0x6e: and those of the front
    0, 0,                                                           // 0x72: BACKAMBIENT, AMBIENT
    FLOAT_1, 0, FALSE,                                              // 0x74: POINTSIZE, POINTSIZE_MIN, POINTSPRITEENABLE
    FALSE, FLOAT_1, 0, 0, FLOAT_64,                                 // 0x77: POINTSCALEENABLE, POINTSCALE_A, POINTSCALE_B, POINTSCALE_C, POINTSIZE_MAX
    0, FLOAT_1, STATE_SET_ELSEWHERE, STATE_SET_ELSEWHERE,           // 0x7c: two that only D3D__RenderState has, SWAPFILTER, PRESENTATIONINTERVAL
    0, 0, 0, 0, 0, 0, 0, 0,                                         // 0x80: not known
    0, 0, 0, D3DFILL_SOLID, D3DFILL_SOLID, FALSE, FALSE,            // 0x88: PSTEXTUREMODES, VERTEXBLEND, FOGCOLOR, FILLMODE, BACKFILLMODE, TWOSIDEDLIGHTING, NORMALIZENORMALS
    D3DZB_USEW, FALSE, D3DSTENCILOP_KEEP,                           // 0x8f: ZENABLE (InitializeStates sets it again), STENCILENABLE, STENCILFAIL
    D3DFRONT_CW, D3DCULL_CCW, 0xffffffff,                           // 0x92: FRONTFACE, CULLMODE, TEXTUREFACTOR
    0, D3DLOGICOP_NONE, FALSE,                                      // 0x95: ZBIAS, LOGICOP, EDGEANTIALIAS
    TRUE, 0xffffffff, STATE_SET_ELSEWHERE, 0,                       // 0x98: MULTISAMPLEANTIALIAS, MULTISAMPLEMASK, MULTISAMPLEMODE, MULTISAMPLERENDERTARGETMODE
    D3DCMP_NEVER, FLOAT_1, 0, TRUE, FALSE,                          // 0x9c: SHADOWFUNC, LINEWIDTH, SAMPLEALPHA, DXT1NOISEENABLE, YUVENABLE
    TRUE, TRUE, FALSE, FALSE, FALSE                                 // 0xa1: OCCLUSIONCULLENABLE, STENCILCULLENABLE, ROPZCMPALWAYSREAD, ROPZREAD, DONOTCULLUNCOMPRESSED
};

// What the program on another computer that watches the game wants to know (the names are ours).
struct DEBUGGERBLOCK {
    ULONG *pVBlankFlipCount;                /* +0 */
    ULONG *pSwapCount;
    D3DSurface *pFrontBuffer;               /* +8 */
    CMiniport *pMiniport;
    DWORD Unknown10;                        /* +10 */
    DWORD *pCaptureCommand;
    void **ppCaptureBuffer;                 /* +18 */
    HRESULT (__cdecl *pDebugGet)(DWORD, DWORD *);
    DWORD Magic;                            /* +20 */
};
#define DEBUGGER_BLOCK_READY 0xabcdef00     // ours: in Magic, when the rest is filled in
struct KERNELDEBUGGER { DWORD Unknown[8]; DEBUGGERBLOCK *pDirect3D; };

// It hangs on the kernel's block for the processor. NULL if there is none.
__forceinline KERNELDEBUGGER *GetKernelDebugger()
{
    __asm {                                 // assembly in the original too, our inference: C could also read fs (__readfsdword), but then the bytes are others
        mov eax, fs:[20h]
        mov eax, [eax + 250h]
    }
}

// Ours. Whether two places in the push buffer are the same; one may be the processor's address and the other the chip's.
inline BOOL IsSamePlace(DWORD a, DWORD b) { return (a & D3DADDRESS_MASK) == (b & D3DADDRESS_MASK); }

// Tells the 3D object which stretches of memory it works with (for notifications, textures, vertices, the render target, the depth buffer, the marks and
// reports), and sets the few things that no render state has.
static void InitializeKelvin()
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push3(pPush, NV097_SET_CONTEXT_DMA_NOTIFIES, DMA_NOTIFY, DMA_ALL_A, DMA_ALL_A);
    PushCount(pPush + 4, NV097_SET_CONTEXT_DMA_STATE, 6);
    pPush[5] = DMA_TO_MEMORY;
    pPush[6] = DMA_COLOR;
    pPush[7] = DMA_ZETA;
    pPush[8] = DMA_ALL_A;
    pPush[9] = DMA_ALL_A;
    pPush[10] = DMA_GPU_TIME;
    Push1(pPush + 11, NV097_SET_CONTEXT_DMA_REPORT, DMA_REPORT);
    Push1(pPush + 13, NV097_SET_SEMAPHORE_OFFSET, 0);
    pDevice->EndPush(pPush + 15);

    pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_FLAT_SHADE_OP, 1);
    Push4f(pPush + 2, NV097_SET_EYE_POSITION, 0.0f, 0.0f, 0.0f, 1.0f);
    Push1(pPush + 7, NV097_SET_EDGE_FLAG, 1);
    Push1(pPush + 9, NV097_SET_SHADER_OTHER_STAGE_INPUT, OTHER_STAGE_INPUT_PREVIOUS);
    Push1(pPush + 11, NV097_SET_COMPRESS_ZBUFFER_EN, 1);
    Push1(pPush + 13, NV097_SET_SHADOW_ZSLOPE_THRESHOLD, 0x7f800000);       // infinity
    pDevice->EndPush(pPush + 15);
    D3DDevice_SetShaderConstantMode(0);
}

// The first commands: puts an object behind each of the five subchannels that Direct3D uses, and sets up the copying of rectangles (D3DDevice_CopyRects).
static void InitializeObjects()
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    pPush[0] = PUSHER_METHOD_SUBCH(SUBCH_KELVIN, NVX_SET_OBJECT, 1);
    pPush[1] = OBJECT_KELVIN;
    pPush[2] = PUSHER_METHOD_SUBCH(SUBCH_MEMORY_FORMAT, NVX_SET_OBJECT, 1);
    pPush[3] = OBJECT_MEMORY_FORMAT;
    pPush[4] = PUSHER_METHOD_SUBCH(SUBCH_RECTCOPY, NVX_SET_OBJECT, 1);
    pPush[5] = OBJECT_BLIT;
    pPush[6] = PUSHER_METHOD_SUBCH(SUBCH_RECTCOPYSURFACES, NVX_SET_OBJECT, 1);
    pPush[7] = OBJECT_SURFACES;
    pPush[8] = PUSHER_METHOD_SUBCH(SUBCH_PATTERN, NVX_SET_OBJECT, 1);
    pPush[9] = OBJECT_PATTERN;
    pPush += 10;

    pPush[0] = PUSHER_METHOD_SUBCH(SUBCH_MEMORY_FORMAT, NVX_SET_CONTEXT_DMA_NOTIFY, 1);
    pPush[1] = DMA_SEMAPHORE_COPY;
    pPush[2] = PUSHER_METHOD_SUBCH(SUBCH_RECTCOPY, NV09F_SET_OPERATION, 1);
    pPush[3] = SRCCOPY_OPERATION;
    memset(pDevice->m_CopyRectRop, 0, sizeof(pDevice->m_CopyRectRop));
    memset(&pDevice->m_CopyRectColorFormat, 0, 0x20);                       // the members up to m_CopyRectRop
    pDevice->m_CopyRectColorFormat = 0;
    pDevice->m_CopyRectOperation = SRCCOPY_OPERATION;
    pPush[4] = PUSHER_METHOD_SUBCH(SUBCH_RECTCOPYSURFACES, NV062_SET_CONTEXT_DMA_IMAGE_SOURCE, 2);
    pPush[5] = DMA_ALL_A;
    pPush[6] = DMA_COPY;
    pPush += 7;

    pPush[0] = PUSHER_METHOD_SUBCH(SUBCH_RECTCOPY, NV09F_SET_CONTEXT_COLOR_KEY, 7);     // color key, clip, pattern, raster operation, two kinds of blending: none; and the surfaces
    pPush[1] = OBJECT_NULL;
    pPush[2] = OBJECT_NULL;
    pPush[3] = OBJECT_NULL;
    pPush[4] = OBJECT_NULL;
    pPush[5] = OBJECT_NULL;
    pPush[6] = OBJECT_NULL;
    pPush[7] = OBJECT_SURFACES;
    pDevice->EndPush(pPush + 8);
    InitializeKelvin();
}

// Sets all transforms, texture stage states and render states for the first time (but not the render states of the pixel shader and the three that
// InitializeFrameBuffers has set), all by functions that a game could call too, so that the chip and the library's copy agree. Stage 0 shows its texture times
// the color of the vertex.
static void InitializeStates()
{
    CDevice *pDevice = D3D__pDevice;
    DWORD i, Stage;

    for (i = 0; i < 10; i++)
        D3DDevice_SetTransform(i, &g_IdentityMatrix);
    for (i = D3DRS_PS_MAX; i < D3DRS_MAX; i++)
        if (i != D3DRS_MULTISAMPLEMODE && i != D3DRS_SWAPFILTER && i != D3DRS_PRESENTATIONINTERVAL)
            D3DDevice_SetRenderStateNotInline(i, g_InitialRenderStates[i - D3DRS_PS_MAX]);
    D3DDevice_SetRenderStateNotInline(D3DRS_ZENABLE, pDevice->m_pAutoDepthBuffer != NULL);
    for (Stage = 0; Stage < 4; Stage++) {
        for (i = 0; i < 32; i++)
            D3DDevice_SetTextureStageStateNotInline(Stage, i, g_InitialTextureStates[i]);
        D3DDevice_SetTextureStageStateNotInline(Stage, D3DTSS_TEXCOORDINDEX, Stage);
        D3DDevice_SetTexture(Stage, NULL);
    }
    D3DDevice_SetTextureStageStateNotInline(0, D3DTSS_COLOROP, D3DTOP_MODULATE);
    D3DDevice_SetTextureStageStateNotInline(0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
    D3DDevice_SetScreenSpaceOffset(0.0f, 0.0f);
}

// Lets go of the frame buffers and the depth buffer, and frees the memory that InitializeFrameBuffers got for them. The caller has waited for the chip. The
// screen goes dark, unless a buffer is kept for the next program (AvGetSavedDataAddress).
void CDevice::FreeFrameBuffers()
{
    DWORD i;

    if (!AvGetSavedDataAddress())
        AvSendTVEncoderOption(m_Miniport.m_RegisterBase, AV_OPTION_BLANK_SCREEN, TRUE, NULL);
    if (m_pRenderTarget) {
        RecordSurfaceWritePush(m_pRenderTarget);
        InternalReleaseSurface(m_pRenderTarget);
        m_pRenderTarget = NULL;
    }
    if (m_pZBuffer) {
        RecordSurfaceWritePush(m_pZBuffer);
        InternalReleaseSurface(m_pZBuffer);
        m_pZBuffer = NULL;
    }
    for (i = 0; i < m_FrameBufferCount; i++) {
        if (m_pFrameBuffer[i]) {
            m_pFrameBuffer[i]->Release();
            m_pFrameBuffer[i] = NULL;
        }
    }
    if (m_pAutoDepthBuffer) {
        m_pAutoDepthBuffer->Release();
        m_pAutoDepthBuffer = NULL;
    }
    if (m_pAutoDepthBufferBase) {
        D3D_SetTileNoWait(1, NULL);
        XMemFree(m_pAutoDepthBufferBase, MEMORY_D3D_PICTURE_FREE);
        m_pAutoDepthBufferBase = NULL;
    }
    if (m_pFrameBufferBase) {
        D3D_SetTileNoWait(0, NULL);
        XMemFree(m_pFrameBufferBase, MEMORY_D3D_PICTURE_FREE);
        m_pFrameBufferBase = NULL;
    }
    if (m_pCopyBufferBase) {
        XMemFree(m_pCopyBufferBase, MEMORY_D3D_PICTURE_FREE);
        m_pCopyBufferBase = NULL;
    }
}

// Makes the frame buffers and the depth buffer that the parameters ask for, or takes those that the game brings (BufferSurfaces). Its own always have ordinary
// lines, not swizzled.
// Without STATE_COPYSWAP all frame buffers are alike and lie in one piece of memory. With it there is one back buffer, as much larger as MultiSampleType says,
// and the shown ones lie apart. The piece with the back buffer becomes tile 0, the depth buffer tile 1: for that their size must be a multiple of both the
// pitch and 16 KB. Returns E_OUTOFMEMORY if there is not enough memory; FreeFrameBuffers must then be called.
HRESULT CDevice::InitializeFrameBuffers(D3DPRESENT_PARAMETERS *pPresentationParameters)
{
    DWORD EncodedFormat;
    DWORD EncodedSize;
    DWORD Pitch;
    DWORD SurfaceSize;
    DWORD AllocSize;
    DWORD i;
    BYTE *pData;
    D3DTILE Tile;
    BOOL CopySwap;
    DWORD BackBufferCount = max(1, pPresentationParameters->BackBufferCount);
    D3DFORMAT BackBufferFormat = MapToLinearD3DFORMAT(pPresentationParameters->BackBufferFormat);
    D3DFORMAT DepthFormat = MapToLinearD3DFORMAT(pPresentationParameters->AutoDepthStencilFormat);
    DWORD Width = pPresentationParameters->BackBufferWidth;
    DWORD Height = pPresentationParameters->BackBufferHeight;

    D3D__RenderState[D3DRS_PRESENTATIONINTERVAL] = pPresentationParameters->FullScreen_PresentationInterval;
    m_SwapEffect = pPresentationParameters->SwapEffect;
    DWORD FrameBufferCount = BackBufferCount + 1;
    m_FrameBufferCount = FrameBufferCount;

    m_StateFlags &= ~STATE_COPYSWAP;
    CopySwap = FALSE;
    if ((pPresentationParameters->MultiSampleType & (MULTISAMPLE_BY_CHIP | MULTISAMPLE_BY_SIZE)) || pPresentationParameters->SwapEffect == D3DSWAPEFFECT_COPY) {
        CopySwap = TRUE;
        m_StateFlags |= STATE_COPYSWAP;
    }

    DWORD MultiSampleType = pPresentationParameters->MultiSampleType;
    if (MultiSampleType == 0)
        MultiSampleType = MULTISAMPLE_NONE;
    m_MultiSampleType = MultiSampleType;

    DWORD xScale = MULTISAMPLE_WIDTH(MultiSampleType);
    DWORD yScale = MULTISAMPLE_HEIGHT(MultiSampleType);
    m_AntiAliasScaleX = (float)xScale;
    m_AntiAliasScaleY = (float)yScale;

    DWORD MultiSampleMode = D3DMULTISAMPLEMODE_1X;
    if (MultiSampleType & MULTISAMPLE_BY_CHIP) {
        MultiSampleMode = D3DMULTISAMPLEMODE_4X;
        if ((MultiSampleType & 0xff) == 0x21)       // twice as wide, as high as it is shown
            MultiSampleMode = D3DMULTISAMPLEMODE_2X;
    }
    DWORD SwapFilter = D3DTEXF_LINEAR;
    if (MultiSampleType & MULTISAMPLE_QUINCUNX)
        SwapFilter = D3DTEXF_QUINCUNX;
    else if (MultiSampleType & MULTISAMPLE_GAUSSIAN)
        SwapFilter = D3DTEXF_GAUSSIANCUBIC;
    D3D__RenderState[D3DRS_MULTISAMPLEMODE] = MultiSampleMode;
    D3D__RenderState[D3DRS_SWAPFILTER] = SwapFilter;

    if (pPresentationParameters->BufferSurfaces[0]) {
        // The game brings its own memory.
        for (i = 0; i < FrameBufferCount; i++) {
            m_BufferSurfaces[i] = *pPresentationParameters->BufferSurfaces[i];
            m_pFrameBuffer[i] = &m_BufferSurfaces[i];
        }
        if (pPresentationParameters->DepthStencilSurface) {
            m_DepthStencilSurface = *pPresentationParameters->DepthStencilSurface;
            m_pAutoDepthBuffer = &m_DepthStencilSurface;
        }
    } else {
        D3DFORMAT DrawFormat = BackBufferFormat;

        switch (pPresentationParameters->MultiSampleType & MULTISAMPLE_FORMAT_MASK) {
        case MULTISAMPLE_FORMAT_R5G6B5:
            DrawFormat = D3DFMT_LIN_R5G6B5;
            break;
        case MULTISAMPLE_FORMAT_X1R5G5B5:
            DrawFormat = D3DFMT_LIN_X1R5G5B5;
            break;
        case MULTISAMPLE_FORMAT_X8R8G8B8:
            DrawFormat = D3DFMT_LIN_X8R8G8B8;
            break;
        case MULTISAMPLE_FORMAT_A8R8G8B8:
            DrawFormat = D3DFMT_LIN_A8R8G8B8;
            break;
        }

        DWORD DrawWidth = Width * xScale;
        DWORD DrawHeight = Height * yScale;

        // The buffers that are drawn to, or all of them if they are only exchanged.
        Pitch = CalcTilePitch(DrawWidth, DrawFormat);
        SurfaceSize = PixelJar::EncodeFormat(DrawWidth, DrawHeight, 1, 1, DrawFormat, Pitch, FALSE, FALSE, &EncodedFormat, &EncodedSize);
        DWORD Count = CopySwap ? 1 : FrameBufferCount;
        AllocSize = (Count * SurfaceSize + Pitch - 1) / Pitch * Pitch;
        while (AllocSize & TILE_SIZE_MASK)
            AllocSize += Pitch;
        pData = (BYTE *)XMemAlloc(AllocSize, GPU_MEMORY);
        if (!pData)
            return E_OUTOFMEMORY;
        m_pFrameBufferBase = pData;
        for (i = 0; i < Count; i++) {
            m_pFrameBuffer[i] = &m_BufferSurfaces[i];
            InitializeSurface(m_pFrameBuffer[i], EncodedFormat, EncodedSize, pData);
            pData += SurfaceSize;
        }
        if (DrawWidth != WIDTH_WITHOUT_TILES) {
            memset(&Tile, 0, sizeof(Tile));
            Tile.pMemory = m_pFrameBufferBase;
            Tile.Size = AllocSize;
            Tile.Pitch = PixelJar::GetPitch(m_pFrameBuffer[0]);
            D3D_SetTileNoWait(0, &Tile);
        }

        // The buffers that are shown, if a swap copies into them.
        if (CopySwap) {
            SurfaceSize = PixelJar::EncodeFormat(Width, Height, 1, 1, BackBufferFormat, 0, FALSE, FALSE, &EncodedFormat, &EncodedSize);
            pData = (BYTE *)XMemAlloc(SurfaceSize * BackBufferCount, GPU_MEMORY);
            if (!pData)
                return E_OUTOFMEMORY;
            m_pCopyBufferBase = pData;
            for (i = 1; i <= BackBufferCount; i++) {
                m_pFrameBuffer[i] = &m_BufferSurfaces[i];
                InitializeSurface(m_pFrameBuffer[i], EncodedFormat, EncodedSize, pData);
                pData += SurfaceSize;
            }
        }

        if (pPresentationParameters->EnableAutoDepthStencil) {
            Pitch = CalcTilePitch(DrawWidth, DepthFormat);
            SurfaceSize = PixelJar::EncodeFormat(DrawWidth, DrawHeight, 1, 1, DepthFormat, Pitch, FALSE, FALSE, &EncodedFormat, &EncodedSize);
            AllocSize = (SurfaceSize + Pitch - 1) / Pitch * Pitch;
            while (AllocSize & TILE_SIZE_MASK)
                AllocSize += Pitch;
            pData = (BYTE *)XMemAlloc(AllocSize, GPU_MEMORY);
            if (!pData)
                return E_OUTOFMEMORY;
            m_pAutoDepthBufferBase = pData;
            m_pAutoDepthBuffer = &m_DepthStencilSurface;
            InitializeSurface(m_pAutoDepthBuffer, EncodedFormat, EncodedSize, pData);
            if (DrawWidth != WIDTH_WITHOUT_TILES) {
                memset(&Tile, 0, sizeof(Tile));
                Tile.Flags = D3DTILE_FLAGS_ZCOMPRESS | D3DTILE_FLAGS_ZBUFFER;
                Tile.pMemory = pData;
                Tile.Size = AllocSize;
                Tile.Pitch = PixelJar::GetPitch(m_pAutoDepthBuffer);
                if (BitsPerPixelOfD3DFORMAT(DepthFormat) == 32)
                    Tile.Flags = D3DTILE_FLAGS_ZCOMPRESS | D3DTILE_FLAGS_ZBUFFER | D3DTILE_FLAGS_Z32BITS;
                D3D_SetTileNoWait(1, &Tile);
            }
        }
    }

    for (i = 0; i < m_FrameBufferCount; i++)
        m_pFrameBuffer[i]->AddRef();
    if (m_pAutoDepthBuffer)
        m_pAutoDepthBuffer->AddRef();

    // Which buffer is shown, which is drawn to, and how many there are: with this the chip counts at each flip.
    PPUSH pPush = StartPush();
    Push3(pPush, NV097_SET_FLIP_READ, 0, 1, m_FrameBufferCount);
    EndPush(pPush + 4);
    return S_OK;
}

// Sets everything up (the order stands at the top of the file). If it fails half way, the caller calls UnInit.
HRESULT CDevice::Init(D3DPRESENT_PARAMETERS *pParams)
{
    HRESULT hr;
    DWORD *p = (DWORD *)XMemAlloc(3 * NOTIFIER_BYTES, MEMORY_D3D_NOTIFIERS);     // what the chip writes back

    m_pNotifierMemory = p;
    if (!p)
        return E_OUTOFMEMORY;
    m_pGpuTime = p;
    m_pNotifiers = (DWORD *)((BYTE *)m_pGpuTime + NOTIFIER_BYTES);
    m_pSemaphore = (DWORD *)((BYTE *)m_pNotifiers + NOTIFIER_BYTES);
    memset(m_pNotifiers, 0, 2 * NOTIFIER_BYTES);
    hr = InitializePushBuffer();
    if (FAILED(hr))
        return hr;
    D3D__DirtyFlags |= D3DDIRTYFLAG_EVERYTHING;
    m_ZPitch = 64;
    m_Miniport.InitHardware();

    // THESE 22 NAMES ARE FOR THE COMPILER, found by a search and our guess: it lays such variables out by a number that it makes from each name, and with other
    // names the places on the stack are others.
    // They tell roughly what each object is, but odd words in them (Worker, Unit, Info) have no meaning; the constants beside them in the calls below say what
    // each one is.
    OBJECTINFO TextureAView, ReadDmaObject, WriteInfo, DmaColorBufferObject, DmaZBuffer, CopyTargetAccess, AreaNotifiers, SemaphoreArea, DmaToAllMemory, GpuTimeContext, CtxDmaCommands;
    OBJECTINFO ThreeDPart, MemCopyGrObject, BlitGrObject, Surface2DWorker, PatternContextUnit, Key, UnitRop, InfoBeta1, BetaFourWorker, ClipRectangleClass, NothingObj;
    void *pChannel;
    CMiniport *pMiniport = &m_Miniport;

    // The stretches of memory. Most are the whole memory, once to be read, once to be written, or both.
    pMiniport->CreateCtxDmaObject(DMA_ALL_A, NV01_CONTEXT_DMA_IN_MEMORY, NULL, MEMORY_FOR_ALL_OBJECTS, &TextureAView);
    pMiniport->CreateCtxDmaObject(DMA_FROM_MEMORY, NV01_CONTEXT_DMA_FROM_MEMORY, NULL, MEMORY_FOR_ALL_OBJECTS, &ReadDmaObject);
    pMiniport->CreateCtxDmaObject(DMA_TO_MEMORY, NV01_CONTEXT_DMA_TO_MEMORY, NULL, MEMORY_FOR_ALL_OBJECTS, &WriteInfo);
    pMiniport->CreateCtxDmaObject(DMA_COLOR, NV01_CONTEXT_DMA_IN_MEMORY, NULL, MEMORY_FOR_ALL_OBJECTS, &DmaColorBufferObject);
    m_DmaColor = DmaColorBufferObject.Instance;
    pMiniport->CreateCtxDmaObject(DMA_ZETA, NV01_CONTEXT_DMA_IN_MEMORY, NULL, MEMORY_FOR_ALL_OBJECTS, &DmaZBuffer);
    m_DmaZeta = DmaZBuffer.Instance;
    pMiniport->CreateCtxDmaObject(DMA_COPY, NV01_CONTEXT_DMA_IN_MEMORY, NULL, MEMORY_FOR_ALL_OBJECTS, &CopyTargetAccess);
    m_DmaCopy = CopyTargetAccess.Instance;
    pMiniport->CreateCtxDmaObject(DMA_NOTIFY, NV01_CONTEXT_DMA_TO_MEMORY, m_pNotifiers, NOTIFIER_BYTES - 1, &AreaNotifiers);
    pMiniport->CreateCtxDmaObject(DMA_SEMAPHORE_COPY, NV01_CONTEXT_DMA_IN_MEMORY, m_pSemaphore, NOTIFIER_BYTES - 1, &SemaphoreArea);
    pMiniport->CreateCtxDmaObject(DMA_REPORT, NV01_CONTEXT_DMA_IN_MEMORY, (void *)0x80000000, 0x10000000, &DmaToAllMemory);
    pMiniport->CreateCtxDmaObject(DMA_GPU_TIME, NV01_CONTEXT_DMA_IN_MEMORY, (void *)m_pGpuTime, NOTIFIER_BYTES, &GpuTimeContext);
    pMiniport->CreateCtxDmaObject(DMA_PUSHBUFFER, NV01_CONTEXT_DMA_FROM_MEMORY, NULL, MEMORY_FOR_ALL_OBJECTS, &CtxDmaCommands);

    // The channel, and for it the numbers of all these stretches. Then the objects that take commands.
    pMiniport->OpenChannel(0x206e, NULL, &CtxDmaCommands, 0, &pChannel);
    pMiniport->BindToChannel(&CtxDmaCommands);
    pMiniport->BindToChannel(&DmaToAllMemory);
    pMiniport->BindToChannel(&AreaNotifiers);
    pMiniport->BindToChannel(&SemaphoreArea);
    pMiniport->BindToChannel(&WriteInfo);
    pMiniport->BindToChannel(&ReadDmaObject);
    pMiniport->BindToChannel(&TextureAView);
    pMiniport->BindToChannel(&DmaColorBufferObject);
    pMiniport->BindToChannel(&DmaZBuffer);
    pMiniport->BindToChannel(&CopyTargetAccess);
    pMiniport->BindToChannel(&GpuTimeContext);
    pMiniport->CreateGrObject(OBJECT_KELVIN, NV20_KELVIN_PRIMITIVE, &ThreeDPart);
    pMiniport->CreateGrObject(OBJECT_MEMORY_FORMAT, NV03_MEMORY_TO_MEMORY_FORMAT, &MemCopyGrObject);
    pMiniport->CreateGrObject(OBJECT_BLIT, NV15_IMAGE_BLIT, &BlitGrObject);
    pMiniport->CreateGrObject(OBJECT_SURFACES, NV10_CONTEXT_SURFACES_2D, &Surface2DWorker);
    pMiniport->CreateGrObject(OBJECT_PATTERN, NV04_CONTEXT_PATTERN, &PatternContextUnit);
    pMiniport->CreateGrObject(OBJECT_COLOR_KEY, NV04_CONTEXT_COLOR_KEY, &Key);
    pMiniport->CreateGrObject(OBJECT_ROP, NV03_CONTEXT_ROP, &UnitRop);
    pMiniport->CreateGrObject(OBJECT_BETA, NV01_CONTEXT_BETA, &InfoBeta1);
    pMiniport->CreateGrObject(OBJECT_BETA4, NV04_CONTEXT_BETA, &BetaFourWorker);
    pMiniport->CreateGrObject(OBJECT_CLIP, NV01_CONTEXT_CLIP_RECTANGLE, &ClipRectangleClass);
    pMiniport->CreateGrObject(OBJECT_NULL, NV1_NULL, &NothingObj);
    m_NvBase = (BYTE *)pMiniport->m_RegisterBase;
    m_pChannel = (CHANNEL *)pChannel;
    g_NvBase = m_NvBase;

    // PFIFO begins to read at address 0 (its Get is 0). So a jump to the push buffer is put there, until the chip has followed it. Afterwards the word is made
    // useless, so that nobody takes it for something.
    *START_OF_MEMORY = ((DWORD)m_pPushBase & D3DADDRESS_MASK) + PUSH_JUMP;
    AVOID_THE_CACHE
    KickOff();
    while (!IsSamePlace(m_pChannel->Get, (DWORD)m_pPush))
        ShortDelay();
    *START_OF_MEMORY = 0xdeadbeef;
    InitializeObjects();
    hr = InitializeFrameBuffers(pParams);
    if (FAILED(hr))
        return hr;
    hr = pMiniport->SetVideoMode(pParams->BackBufferWidth, pParams->BackBufferHeight, pParams->FullScreen_RefreshRateInHz, pParams->Flags, pParams->BackBufferFormat, pParams->FullScreen_PresentationInterval, PixelJar::GetPitch(m_pFrameBuffer[1]));
    if (FAILED(hr))
        return hr;
    SetFence(0);
    while (D3DDevice_IsBusy())
        ;
    m_pVertexShader = &g_SelectedFixedFunctionShader;
    // Two formats one after the other, so that the second is a change of kind and everything for it is sent.
    D3DDevice_SetVertexShader(D3DFVF_XYZRHW);
    D3DDevice_SetVertexShader(D3DFVF_XYZ);
    memset(&g_PassthroughShader, 0, sizeof(g_PassthroughShader));
    g_PassthroughShader.Flags = VERTEXSHADER_PROGRAM;
    D3DDevice_SetRenderTarget(m_pFrameBuffer[0], m_pAutoDepthBuffer);
    InitializeStates();
    D3DDevice_Clear(0, NULL, D3DCLEAR_ZBUFFER | D3DCLEAR_STENCIL, 0, 1.0f, 0);

    // On a developer's console: tells the debugger where to look (capture.cpp, DebugGet in d3dbase.cpp).
    KERNELDEBUGGER *pDebugger = GetKernelDebugger();

    if (pDebugger) {
        DEBUGGERBLOCK *pBlock = pDebugger->pDirect3D;

        if (pBlock) {
            pBlock->pVBlankFlipCount = &m_Miniport.m_VBlankFlipCount;
            pBlock->pSwapCount = &m_SwapCount;
            pBlock->pFrontBuffer = m_pFrameBuffer[1];
            pBlock->pMiniport = &m_Miniport;
            pBlock->pCaptureCommand = &m_CaptureCommand;
            pBlock->ppCaptureBuffer = &m_pCaptureBuffer;
            pBlock->pDebugGet = DebugGet;
            pBlock->Magic = DEBUGGER_BLOCK_READY;
        }
    }
    D3DDevice_SetFlickerFilter(5);
    D3DDevice_SetSoftDisplayFilter(FALSE);
    return S_OK;
}

// Undoes what Init did, as far as it had come. The chip must stop reading the push buffer before it is freed: it is sent back to the beginning and waits there,
// for Put is the same place.
void CDevice::UnInit()
{
    DWORD i;

    if (m_pPush) {
        KickOffAndWaitForIdle();
        *m_pPush = ((DWORD)m_pPushBase & D3DADDRESS_MASK) + PUSH_JUMP;
        m_pPush = m_pPushBase;
        KickOff();
        while (!IsSamePlace(m_pChannel->Get, (DWORD)m_pPushBase))
            ShortDelay();
    }
    while (m_Miniport.IsFlipPending())
        ;
    FreeFrameBuffers();
    FreePushBuffer();
    if (m_pIndexBuffer)
        InternalRelease(m_pIndexBuffer);
    for (i = 0; i < 4; i++) {
        if (m_Textures[i])
            InternalRelease(m_Textures[i]);
        if (m_Palettes[i])
            InternalRelease((D3DResource *)m_Palettes[i]);
    }
    for (i = 0; i < 16; i++)
        if (g_Stream[i].pVertexBuffer)
            InternalRelease(g_Stream[i].pVertexBuffer);
    for (i = 0; i < 64; i++)
        if (m_pCaptureTextures[i])
            XMemFree(m_pCaptureTextures[i], MEMORY_D3D_PICTURE_FREE);
    if (m_pNotifierMemory)
        XMemFree(m_pNotifierMemory, MEMORY_D3D_PICTURE_FREE);
    if (m_pUnknown7a4)
        XMemFree(m_pUnknown7a4, MEMORY_D3D_OBJECT);
    if (m_Miniport.m_RegisterBase) {
        REG_WR32(m_Miniport.m_RegisterBase, NV_PMC_INTR_EN_0, 0);
        m_Miniport.ShutdownEngines();
    }
    memset(g_Stream, 0, sizeof(g_Stream));
}
}
