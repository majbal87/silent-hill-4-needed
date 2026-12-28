// Direct3D, state.cpp: the settings for drawing. There are three kinds of render state, told apart by their number:
// - "simple", below D3DRS_SIMPLE_MAX: the value goes to the chip as it is, with the command from g_SimpleRenderState;
// - "deferred", below D3DRS_DEFERRED_MAX: only noted down, with a bit in D3D__DirtyFlags, and sent before the next drawing (lazystate.cpp), because several of
//   them make up one command;
// - all others have a function of their own here, D3DDevice_SetRenderState_..., which sends commands at once and mostly has to work something out.
// D3D__RenderState holds the values of all. The states of the texture stages are divided in the same way, but none is simple. The game's own code
// (xbox/include/xbox_d3d.h) sorts the states itself: it writes the two arrays and the bits, and calls this file only for simple states
// (D3DDevice_SetRenderState_Simple) and for those with a function of their own. Only the "NotInline" functions take any state by its number.
// In the functions for one state nothing is said where the state, by its name, just goes to the chip.
#include "state.h"
#include "pixelcont.h"
#include "miniport.h"

namespace D3D {

inline float Floatify(DWORD x) { return *(float *)&x; }      // render states that are floats are kept by their bits

// How much is added to the choice of the mipmap level if the frame is drawn larger or smaller than the game thinks. The index is twice m_SuperSampleScale.
extern const __declspec(selectany) float g_SuperSampleLODBiasTable[] = { 0.0f, -1.0f, 0.0f, 0.585f, 1.0f, 1.322f, 1.585f };     // ours: the base-2 logarithm of half the index

extern "C" {
void WINAPI D3DDevice_SetRenderState_PSTextureModes(DWORD Value);
void WINAPI D3DDevice_SetRenderState_VertexBlend(DWORD Value);
void WINAPI D3DDevice_SetRenderState_FogColor(DWORD Value);
void WINAPI D3DDevice_SetRenderState_FillMode(DWORD Value);
void WINAPI D3DDevice_SetRenderState_BackFillMode(DWORD Value);
void WINAPI D3DDevice_SetRenderState_TwoSidedLighting(DWORD Value);
void WINAPI D3DDevice_SetRenderState_NormalizeNormals(DWORD Value);
void WINAPI D3DDevice_SetRenderState_ZEnable(DWORD Value);
void WINAPI D3DDevice_SetRenderState_StencilEnable(DWORD Value);
void WINAPI D3DDevice_SetRenderState_StencilFail(DWORD Value);
void WINAPI D3DDevice_SetRenderState_FrontFace(DWORD Value);
void WINAPI D3DDevice_SetRenderState_CullMode(DWORD Value);
void WINAPI D3DDevice_SetRenderState_ZBias(DWORD Value);
void WINAPI D3DDevice_SetRenderState_LogicOp(DWORD Value);
void WINAPI D3DDevice_SetRenderState_EdgeAntiAlias(DWORD Value);
void WINAPI D3DDevice_SetRenderState_MultiSampleAntiAlias(DWORD Value);
void WINAPI D3DDevice_SetRenderState_MultiSampleMask(DWORD Value);
void WINAPI D3DDevice_SetRenderState_MultiSampleMode(DWORD Value);
void WINAPI D3DDevice_SetRenderState_MultiSampleRenderTargetMode(DWORD Value);
void WINAPI D3DDevice_SetRenderState_ShadowFunc(DWORD Value);
void WINAPI D3DDevice_SetRenderState_LineWidth(DWORD Value);
void WINAPI D3DDevice_SetRenderState_SampleAlpha(DWORD Value);
void WINAPI D3DDevice_SetRenderState_YuvEnable(DWORD Value);
void WINAPI D3DDevice_SetRenderState_OcclusionCullEnable(DWORD Value);
void WINAPI D3DDevice_SetRenderState_StencilCullEnable(DWORD Value);
void WINAPI D3DDevice_SetRenderState_RopZCmpAlwaysRead(DWORD Value);
void WINAPI D3DDevice_SetRenderState_RopZRead(DWORD Value);
void WINAPI D3DDevice_SetRenderState_DoNotCullUncompressed(DWORD Value);
}

// The functions of the states from D3DRS_PSTEXTUREMODES (D3DRS_DEFERRED_MAX) on, in the order of their numbers.
typedef void (WINAPI *PFNRENDERSTATE)(DWORD Value);
extern const __declspec(selectany) PFNRENDERSTATE g_RenderStateTable[] = {       // ours
    D3DDevice_SetRenderState_PSTextureModes,
    D3DDevice_SetRenderState_VertexBlend,
    D3DDevice_SetRenderState_FogColor,
    D3DDevice_SetRenderState_FillMode,
    D3DDevice_SetRenderState_BackFillMode,
    D3DDevice_SetRenderState_TwoSidedLighting,
    D3DDevice_SetRenderState_NormalizeNormals,
    D3DDevice_SetRenderState_ZEnable,
    D3DDevice_SetRenderState_StencilEnable,
    D3DDevice_SetRenderState_StencilFail,
    D3DDevice_SetRenderState_FrontFace,
    D3DDevice_SetRenderState_CullMode,
    D3DDevice_SetRenderState_TextureFactor,
    D3DDevice_SetRenderState_ZBias,
    D3DDevice_SetRenderState_LogicOp,
    D3DDevice_SetRenderState_EdgeAntiAlias,
    D3DDevice_SetRenderState_MultiSampleAntiAlias,
    D3DDevice_SetRenderState_MultiSampleMask,
    D3DDevice_SetRenderState_MultiSampleMode,
    D3DDevice_SetRenderState_MultiSampleRenderTargetMode,
    D3DDevice_SetRenderState_ShadowFunc,
    D3DDevice_SetRenderState_LineWidth,
    D3DDevice_SetRenderState_SampleAlpha,
    D3DDevice_SetRenderState_Dxt1NoiseEnable,
    D3DDevice_SetRenderState_YuvEnable,
    D3DDevice_SetRenderState_OcclusionCullEnable,
    D3DDevice_SetRenderState_StencilCullEnable,
    D3DDevice_SetRenderState_RopZCmpAlwaysRead,
    D3DDevice_SetRenderState_RopZRead,
    D3DDevice_SetRenderState_DoNotCullUncompressed,
};

// The three tables are constants of the program's common part, not of the part that Direct3D's other tables stand in (segments.h). Their names are ours.
#pragma const_seg()
// Which part must be sent again when a texture stage state below D3DTSS_DEFERRED_MAX changes. The first twelve and D3DTSS_COLOROP are never read here:
// D3DDevice_SetTextureStageStateNotInline sees to them itself.
extern const DWORD g_TextureStateDirty[D3DTSS_DEFERRED_MAX] = {
    // ADDRESSU, ADDRESSV, ADDRESSW, MAGFILTER
    D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES,
    // MINFILTER, MIPFILTER, MIPMAPLODBIAS, MAXMIPLEVEL
    D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES,
    // MAXANISOTROPY, COLORKEYOP, COLORSIGN, ALPHAKILL
    D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES,
    // COLOROP, COLORARG0, COLORARG1, COLORARG2
    D3DDIRTYFLAG_COMBINERS, D3DDIRTYFLAG_COMBINERS, D3DDIRTYFLAG_COMBINERS, D3DDIRTYFLAG_COMBINERS,
    // ALPHAOP, ALPHAARG0, ALPHAARG1, ALPHAARG2, RESULTARG
    D3DDIRTYFLAG_COMBINERS, D3DDIRTYFLAG_COMBINERS, D3DDIRTYFLAG_COMBINERS, D3DDIRTYFLAG_COMBINERS, D3DDIRTYFLAG_COMBINERS,
    // TEXTURETRANSFORMFLAGS
    D3DDIRTYFLAG_TEXGEN,
};
// The same for the render states from D3DRS_SIMPLE_MAX to D3DRS_DEFERRED_MAX.
extern const DWORD g_RenderStateDirty[D3DRS_DEFERRED_MAX - D3DRS_SIMPLE_MAX] = {
    // 0x5c: FOGENABLE, FOGTABLEMODE, FOGSTART, FOGEND, FOGDENSITY, RANGEFOGENABLE
    D3DDIRTYFLAG_FOG, D3DDIRTYFLAG_FOG, D3DDIRTYFLAG_FOG, D3DDIRTYFLAG_FOG, D3DDIRTYFLAG_FOG, D3DDIRTYFLAG_FOG,
    // 0x62: WRAP0 to WRAP3
    D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES, D3DDIRTYFLAG_TEXTURE_STAGES,
    // 0x66: LIGHTING, SPECULARENABLE, LOCALVIEWER, COLORVERTEX
    D3DDIRTYFLAG_LIGHTS | D3DDIRTYFLAG_TRANSFORM_STATE, D3DDIRTYFLAG_FOG | D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS,
    // 0x6a: where the colors of the back come from: specular, diffuse, ambient, emissive
    D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS,
    // 0x6e: and those of the front
    D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS,
    // 0x72: BACKAMBIENT, AMBIENT
    D3DDIRTYFLAG_LIGHTS, D3DDIRTYFLAG_LIGHTS,
    // 0x74: POINTSIZE, POINTSIZE_MIN, POINTSPRITEENABLE
    D3DDIRTYFLAG_POINTPARAMS, D3DDIRTYFLAG_POINTPARAMS, D3DDIRTYFLAG_COMBINERS | D3DDIRTYFLAG_POINTPARAMS,
    // 0x77: POINTSCALEENABLE, POINTSCALE_A, POINTSCALE_B, POINTSCALE_C, POINTSIZE_MAX
    D3DDIRTYFLAG_POINTPARAMS, D3DDIRTYFLAG_POINTPARAMS, D3DDIRTYFLAG_POINTPARAMS, D3DDIRTYFLAG_POINTPARAMS, D3DDIRTYFLAG_POINTPARAMS,
    // 0x7c to 0x87: nothing is sent, D3D__RenderState alone keeps them (0x7e is SWAPFILTER, 0x7f PRESENTATIONINTERVAL)
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
// The first word of the chip's command, with one value, for each render state below D3DRS_SIMPLE_MAX. The states without a command of their own have
// NV097_SET_COLOR_CLEAR_VALUE (0x1d90), which does no harm: D3DDevice_Clear sets it again each time.
#define SIMPLE(Method) PUSHER_METHOD(Method, 1)
extern const DWORD g_SimpleRenderState[D3DRS_SIMPLE_MAX] = {
    SIMPLE(0x0260), SIMPLE(0x0264), SIMPLE(0x0268), SIMPLE(0x026c), SIMPLE(0x0270), SIMPLE(0x0274), SIMPLE(0x0278), SIMPLE(0x027c),   // 0x00: PSALPHAINPUTS0 to 7
    SIMPLE(0x0288), SIMPLE(0x028c),                                                                                                   // 0x08: PSFINALCOMBINERINPUTSABCD, EFG
    SIMPLE(0x0a60), SIMPLE(0x0a64), SIMPLE(0x0a68), SIMPLE(0x0a6c), SIMPLE(0x0a70), SIMPLE(0x0a74), SIMPLE(0x0a78), SIMPLE(0x0a7c),   // 0x0a: PSCONSTANT0_0 to 7
    SIMPLE(0x0a80), SIMPLE(0x0a84), SIMPLE(0x0a88), SIMPLE(0x0a8c), SIMPLE(0x0a90), SIMPLE(0x0a94), SIMPLE(0x0a98), SIMPLE(0x0a9c),   // 0x12: PSCONSTANT1_0 to 7
    SIMPLE(0x0aa0), SIMPLE(0x0aa4), SIMPLE(0x0aa8), SIMPLE(0x0aac), SIMPLE(0x0ab0), SIMPLE(0x0ab4), SIMPLE(0x0ab8), SIMPLE(0x0abc),   // 0x1a: PSALPHAOUTPUTS0 to 7
    SIMPLE(0x0ac0), SIMPLE(0x0ac4), SIMPLE(0x0ac8), SIMPLE(0x0acc), SIMPLE(0x0ad0), SIMPLE(0x0ad4), SIMPLE(0x0ad8), SIMPLE(0x0adc),   // 0x22: PSRGBINPUTS0 to 7
    SIMPLE(0x17f8),                                                                                                                   // 0x2a: PSCOMPAREMODE
    SIMPLE(0x1e20), SIMPLE(0x1e24),                                                                                                   // 0x2b: PSFINALCOMBINERCONSTANT0, 1
    SIMPLE(0x1e40), SIMPLE(0x1e44), SIMPLE(0x1e48), SIMPLE(0x1e4c), SIMPLE(0x1e50), SIMPLE(0x1e54), SIMPLE(0x1e58), SIMPLE(0x1e5c),   // 0x2d: PSRGBOUTPUTS0 to 7
    SIMPLE(0x1e60),                                                                                                                   // 0x35: PSCOMBINERCOUNT
    SIMPLE(0x1d90),                                                                                                                   // 0x36: not used
    SIMPLE(0x1e74), SIMPLE(0x1e78),                                                                                                   // 0x37: PSDOTMAPPING, PSINPUTTEXTURE
    SIMPLE(0x0354), SIMPLE(0x033c), SIMPLE(0x0304), SIMPLE(0x0300), SIMPLE(0x0340),                                                   // 0x39: ZFUNC, ALPHAFUNC, ALPHABLENDENABLE, ALPHATESTENABLE, ALPHAREF
    SIMPLE(0x0344), SIMPLE(0x0348), SIMPLE(0x035c), SIMPLE(0x0310), SIMPLE(0x037c),                                                   // 0x3e: SRCBLEND, DESTBLEND, ZWRITEENABLE, DITHERENABLE, SHADEMODE
    SIMPLE(0x0358), SIMPLE(0x0374), SIMPLE(0x0378), SIMPLE(0x0364),                                                                   // 0x43: COLORWRITEENABLE, STENCILZFAIL, STENCILPASS, STENCILFUNC
    SIMPLE(0x0368), SIMPLE(0x036c), SIMPLE(0x0360),                                                                                   // 0x47: STENCILREF, STENCILMASK, STENCILWRITEMASK
    SIMPLE(0x0350), SIMPLE(0x034c), SIMPLE(0x09f8),                                                                                   // 0x4a: BLENDOP, BLENDCOLOR, SWATHWIDTH
    SIMPLE(0x0384), SIMPLE(0x0388),                                                                                                   // 0x4d: POLYGONOFFSETZSLOPESCALE, POLYGONOFFSETZOFFSET
    SIMPLE(0x0330), SIMPLE(0x0334), SIMPLE(0x0338),                                                                                   // 0x4f: POINTOFFSETENABLE, WIREFRAMEOFFSETENABLE, SOLIDOFFSETENABLE
    SIMPLE(0x1d78), SIMPLE(0x147c),                                                                                                   // 0x52: DEPTHCLIPCONTROL, STIPPLEENABLE
    SIMPLE(0x1d90), SIMPLE(0x1d90), SIMPLE(0x1d90), SIMPLE(0x1d90), SIMPLE(0x1d90), SIMPLE(0x1d90), SIMPLE(0x1d90), SIMPLE(0x1d90),   // 0x54: not used
};
#undef SIMPLE
#pragma const_seg("D3D_RD")
extern BYTE g_VertexSlotMap[2][16];         // 0x32ee44, in lazystate.cpp
#define VERTEXSLOT_TEXTURE0 9               // ours: the texture coordinates of the first stage

// What kind of lookup each texture stage does for the pixel shader (PS_TEXTUREMODES_ in lazystate.cpp).
extern "C" void WINAPI D3DDevice_SetRenderState_PSTextureModes(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    pDevice->m_PSTextureModes = Value;
    D3D__DirtyFlags |= D3DDIRTYFLAG_SHADER_STAGE_PROGRAM;
    D3D__RenderState[D3DRS_PSTEXTUREMODES] = Value;
}

// Sends one command with one value. Method is the whole first word (from g_SimpleRenderState), not a state's number, and D3D__RenderState is left to the
// caller. The arguments come in ecx and edx.
// Most likely hand-written in the original as well: the loop back to the top and the two registers that are kept over the call are not what the compiler makes.
extern "C" __declspec(naked) void __fastcall D3DDevice_SetRenderState_Simple(DWORD Method, DWORD Value)
{
    __asm {
    Again:
        mov eax, [g_Device]CDevice.m_pPush
        add eax, 8
        cmp eax, [g_Device]CDevice.m_pPushLimit
        jae NoRoom
        mov [g_Device]CDevice.m_pPush, eax
        mov [eax - 8], ecx
        mov [eax - 4], edx
        ret
    NoRoom:
        push edx
        push ecx
        call D3DDevice_MakeSpace
        pop ecx
        pop edx
        jmp Again
    }
}

// Sets any render state by its number.
// "noinline" is our guess, for the bytes: without it the compiler writes the function in place in D3DDevice_SetRenderState_ZBias, whose arguments are known
// numbers, and the program calls it there.
// Its name says that it is not to be written in place. (Either of the two in a file of its own gives the same bytes, but in the program both stand in the
// middle of this file's functions.)
extern "C" __declspec(noinline) void WINAPI D3DDevice_SetRenderStateNotInline(DWORD State, DWORD Value)
{
    if ((int)State < D3DRS_SIMPLE_MAX) {
        D3DDevice_SetRenderState_Simple(g_SimpleRenderState[State], Value);
        D3D__RenderState[State] = Value;
    } else if ((int)State < D3DRS_DEFERRED_MAX) {
        D3D__DirtyFlags |= g_RenderStateDirty[State - D3DRS_SIMPLE_MAX];
        D3D__RenderState[State] = Value;
    } else {
        g_RenderStateTable[State - D3DRS_DEFERRED_MAX](Value);
    }
}

// Whether the chip takes several samples for a pixel now. Then everything that is drawn is moved by half a pixel.
__forceinline BOOL IsMultiSampling(CDevice *pDevice) { return (pDevice->m_StateFlags & STATE_MULTISAMPLE) && D3D__RenderState[D3DRS_MULTISAMPLEANTIALIAS]; }

// The viewport as an offset and a scale for x, y, z: position in pixels and depth = offset + scale * position / w, where x and y go from -1 to 1 (y upwards)
// and z from 0 to 1. The chip or a vertex shader works with them. The fourth numbers are 0.
void WINAPI GetViewportOffsetAndScale(float *pOffset, float *pScale)
{
    CDevice *pDevice = D3D__pDevice;
    float X = pDevice->m_Viewport.X * pDevice->m_SuperSampleScaleX + pDevice->m_ScreenSpaceOffsetX;
    float Y = pDevice->m_Viewport.Y * pDevice->m_SuperSampleScaleY + pDevice->m_ScreenSpaceOffsetY;

    if (IsMultiSampling(pDevice)) {
        X -= 0.5f;
        Y -= 0.5f;
    }

    float ScaleX = pDevice->m_Viewport.Width * pDevice->m_SuperSampleScaleX * 0.5f;
    float ScaleY = pDevice->m_Viewport.Height * pDevice->m_SuperSampleScaleY * -0.5f;
    float OffsetY = -ScaleY;
    float ScaleZ = (pDevice->m_Viewport.MaxZ - pDevice->m_Viewport.MinZ) * pDevice->m_ZScale;
    float OffsetZ = pDevice->m_Viewport.MinZ * pDevice->m_ZScale;

    pOffset[0] = ScaleX + X;
    pOffset[1] = OffsetY + Y;
    pOffset[2] = OffsetZ;
    pOffset[3] = 0.0f;
    pScale[0] = ScaleX;
    pScale[1] = ScaleY;
    pScale[2] = ScaleZ;
    pScale[3] = 0.0f;
}

// Works out m_ProjectionViewportTransform again: the projection, then the viewport as a matrix. For a depth buffer that holds w, everything is multiplied by
// one factor, so that w runs from 0 to the largest depth; that changes no position.
// The offset of the viewport (its X and Y) is not in it; CommonSetViewport sends that apart.
extern "C" void WINAPI D3D_UpdateProjectionViewportTransform()
{
    CDevice *pDevice = D3D__pDevice;
    float ScaleX = pDevice->m_Viewport.Width * pDevice->m_SuperSampleScaleX * 0.5f;
    float OffsetX = ScaleX;
    float ScaleY = pDevice->m_Viewport.Height * pDevice->m_SuperSampleScaleY * -0.5f;
    float OffsetY = -ScaleY;
    float ScaleZ = (pDevice->m_Viewport.MaxZ - pDevice->m_Viewport.MinZ) * pDevice->m_ZScale;
    float OffsetZ = pDevice->m_ZScale * pDevice->m_Viewport.MinZ;
    float ScaleW;

    if (D3D__RenderState[D3DRS_ZENABLE] == D3DZB_USEW) {
        ScaleW = pDevice->m_InverseWFar * pDevice->m_ZScale;
        ScaleX *= ScaleW;
        ScaleY *= ScaleW;
        ScaleZ *= ScaleW;
        OffsetX *= ScaleW;
        OffsetY *= ScaleW;
        OffsetZ *= ScaleW;
    } else {
        ScaleW = 1.0f;
    }

    __declspec(align(16)) D3DMATRIX Viewport;
    memset(&Viewport, 0, sizeof Viewport);
    Viewport._11 = ScaleX;
    Viewport._22 = ScaleY;
    Viewport._33 = ScaleZ;
    Viewport._41 = OffsetX;
    Viewport._42 = OffsetY;
    Viewport._43 = OffsetZ;
    Viewport._44 = ScaleW;
    MatrixProduct4x4(&pDevice->m_ProjectionViewportTransform, &pDevice->m_Transform[D3DTS_PROJECTION], &Viewport);
    D3D__DirtyFlags |= D3DDIRTYFLAG_TRANSFORM_STATE;
}

extern "C" void WINAPI D3DDevice_SetRenderState_EdgeAntiAlias(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push2(pPush, NV097_SET_LINE_SMOOTH_ENABLE, Value, Value);       // lines, and the edges of triangles
    pDevice->EndPush(pPush + 3);
    D3D__RenderState[D3DRS_EDGEANTIALIAS] = Value;
}

// How a texel of a depth texture is compared for shadows. Value is a D3DCMP_; for this command the chip counts them from 0.
extern "C" void WINAPI D3DDevice_SetRenderState_ShadowFunc(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_SHADOW_DEPTH_FUNC, Value - D3DCMP_NEVER);
    pDevice->EndPush(pPush + 2);
    D3D__RenderState[D3DRS_SHADOWFUNC] = Value;
}

extern "C" void WINAPI D3DDevice_SetRenderState_FogColor(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    // Here the chip wants red in the lowest byte and blue in the third, the other way round than in a D3DCOLOR.
    Push1(pPush, NV097_SET_FOG_COLOR, ((Value >> 16) & 0xff) | ((Value & 0xff) << 16) | (Value & 0xff00ff00));
    pDevice->EndPush(pPush + 2);
    D3D__RenderState[D3DRS_FOGCOLOR] = Value;
}

// Value: D3DCULL_NONE or the winding (0x900 or 0x901) of the triangles that are left out. The chip wants to know instead whether the front or the back is left
// out, so the answer depends on D3DRS_FRONTFACE.
extern "C" void WINAPI D3DDevice_SetRenderState_CullMode(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    if (Value == D3DCULL_NONE) {
        Push1(pPush, NV097_SET_CULL_FACE_ENABLE, FALSE);
        pPush += 2;
    } else {
        Push1(pPush, NV097_SET_CULL_FACE_ENABLE, TRUE);
        Push1(pPush + 2, NV097_SET_CULL_FACE, NV097_SET_CULL_FACE_FRONT + (Value != D3D__RenderState[D3DRS_FRONTFACE]));    // + 1: the back
        pPush += 4;
    }
    pDevice->EndPush(pPush);
    D3D__RenderState[D3DRS_CULLMODE] = Value;
}

// Which winding (D3DFRONT_CW or 0x901) is the front of a triangle. What is left out by D3DRS_CULLMODE must then be said again.
extern "C" void WINAPI D3DDevice_SetRenderState_FrontFace(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_FRONT_FACE, Value);
    pDevice->EndPush(pPush + 2);
    D3D__RenderState[D3DRS_FRONTFACE] = Value;
    D3DDevice_SetRenderState_CullMode(D3D__RenderState[D3DRS_CULLMODE]);
}

extern "C" void WINAPI D3DDevice_SetRenderState_NormalizeNormals(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_NORMALIZATION_ENABLE, Value);
    pDevice->EndPush(pPush + 2);
    D3D__DirtyFlags |= D3DDIRTYFLAG_TRANSFORM_STATE;
    D3D__RenderState[D3DRS_NORMALIZENORMALS] = Value;
}

// The color D3DTA_TFACTOR. A pixel shader has constants of its own in these places, so with one it is only noted down; D3DDevice_SetPixelShader(0) sends it then.
extern "C" void WINAPI D3DDevice_SetRenderState_TextureFactor(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    if (!pDevice->m_pPixelShader) {
        PPUSH pPush = pDevice->StartPush();

        PushCount(pPush, NV097_SET_COMBINER_FACTOR0, 16);           // two for each of the eight steps
        pPush++;
        DWORD i = 16;
        do {
            *pPush++ = Value;
        } while (--i);
        pDevice->EndPush(pPush);
    }
    D3D__RenderState[D3DRS_TEXTUREFACTOR] = Value;
}

// Value: the bits of a float, in pixels of the game.
extern "C" void WINAPI D3DDevice_SetRenderState_LineWidth(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD width = Round(Floatify(Value) * pDevice->m_SuperSampleScale * 8.0f);      // three bits are the fraction

    if (width > MAX_WIDTH_IN_EIGHTHS)
        width = MAX_WIDTH_IN_EIGHTHS;

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_LINE_WIDTH, width);
    pDevice->EndPush(pPush + 2);
    D3D__RenderState[D3DRS_LINEWIDTH] = Value;
}

// Some noise that hides the steps between the few colors of a DXT1 texture (a guess from the name). Only for a render target with 32 bits, so SetRenderTarget
// calls it again. No command does this: the processor changes the chip's inner memory when the chip has come so far (ServiceSoftwareMethod in interrupt.cpp).
extern "C" void WINAPI D3DDevice_SetRenderState_Dxt1NoiseEnable(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD Enable = 0;

    if (BitsPerPixelOfD3DFORMAT(PixelJar::GetFormat(pDevice->m_pRenderTarget)) == 32)
        Enable = Value;
    if (Enable != (pDevice->m_StateFlags & STATE_DXT1NOISE)) {
        pDevice->m_StateFlags ^= STATE_DXT1NOISE;

        PPUSH pPush = pDevice->StartPush();
        Push1(pPush, NV097_WAIT_FOR_IDLE, 0);
        Push1(pPush + 2, NV097_NO_OPERATION, NVX_DXT1_NOISE_ENABLE | (Enable << NVX_SHIFT));
        pDevice->EndPush(pPush + 4);
    }
    D3D__RenderState[D3DRS_DXT1NOISEENABLE] = Value;
}

// Brings what is drawn nearer by Value steps of the depth buffer, and by a quarter of that for each unit of its slope.
extern "C" void WINAPI D3DDevice_SetRenderState_ZBias(DWORD Value)
{
    BOOL Enable = (Value != 0);
    float Bias = -(float)Value;

    D3DDevice_SetRenderStateNotInline(D3DRS_POLYGONOFFSETZSLOPESCALE, Dwordify(Bias * 0.25f));
    D3DDevice_SetRenderStateNotInline(D3DRS_POLYGONOFFSETZOFFSET, Dwordify(Bias));
    D3DDevice_SetRenderStateNotInline(D3DRS_POINTOFFSETENABLE, Enable);
    D3DDevice_SetRenderStateNotInline(D3DRS_WIREFRAMEOFFSETENABLE, Enable);
    D3DDevice_SetRenderStateNotInline(D3DRS_SOLIDOFFSETENABLE, Enable);
    D3D__RenderState[D3DRS_ZBIAS] = Value;
}

extern "C" void WINAPI D3DDevice_SetRenderState_LogicOp(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    if (Value == D3DLOGICOP_NONE) {
        Push1(pPush, NV097_SET_LOGIC_OP_ENABLE, FALSE);
        pPush += 2;
    } else {
        Push2(pPush, NV097_SET_LOGIC_OP_ENABLE, TRUE, Value);
        pPush += 3;
    }
    pDevice->EndPush(pPush);
    D3D__RenderState[D3DRS_LOGICOP] = Value;
}

// Front and back go to the chip together. The back has a mode of its own only with two-sided lighting.
__forceinline void CommonSetFillMode(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();
    DWORD BackFillMode = D3D__RenderState[D3DRS_TWOSIDEDLIGHTING] ? D3D__RenderState[D3DRS_BACKFILLMODE] : Value;

    Push2(pPush, NV097_SET_FRONT_POLYGON_MODE, Value, BackFillMode);
    pDevice->EndPush(pPush + 3);
    D3D__RenderState[D3DRS_FILLMODE] = Value;
}

extern "C" void WINAPI D3DDevice_SetRenderState_FillMode(DWORD Value)
{
    CommonSetFillMode(Value);
}

extern "C" void WINAPI D3DDevice_SetRenderState_BackFillMode(DWORD Value)
{
    D3D__RenderState[D3DRS_BACKFILLMODE] = Value;
    CommonSetFillMode(D3D__RenderState[D3DRS_FILLMODE]);
}

// The back of a triangle is lit too, with a material and an ambient light of its own; for that it needs the lights' colors once more (SetLightColors in
// lazystate.cpp).
extern "C" void WINAPI D3DDevice_SetRenderState_TwoSidedLighting(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_TWO_SIDED_LIGHT_EN, Value);
    pDevice->EndPush(pPush + 2);
    if (Value)
        D3D__DirtyFlags |= D3DDIRTYFLAG_LIGHTS | D3DDIRTYFLAG_BACK_LIGHTS;
    D3D__RenderState[D3DRS_TWOSIDEDLIGHTING] = Value;
    CommonSetFillMode(D3D__RenderState[D3DRS_FILLMODE]);
}

// Whether one matrix moves a vertex (0) or several do, for the chip's own transformation; LazySetTransform sends the matrices. What the other values say about
// their number is left to the chip.
extern "C" void WINAPI D3DDevice_SetRenderState_VertexBlend(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__DirtyFlags |= D3DDIRTYFLAG_TRANSFORM_STATE;

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_SKIN_MODE, Value);
    pDevice->EndPush(pPush + 2);
    D3D__RenderState[D3DRS_VERTEXBLEND] = Value;
}

// Where the coordinates of a texture stage come from: Value is the number of a coordinate of the vertex, or D3DTSS_TCI_, then the chip works them out.
// g_VertexSlotMap says which attribute of the vertex goes into which register; in the second case this stage goes back to the coordinate with its own number,
// and that is 0, 0, 0, 1 for a vertex that does not bring it.
extern "C" void WINAPI D3DDevice_SetTextureState_TexCoordIndex(DWORD Stage, DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__TextureState[Stage][D3DTSS_TEXCOORDINDEX] = Value;

    DWORD Generator = 0;
    BOOL Reflection = FALSE;
    DWORD Index = Value;
    PPUSH pPush = pDevice->StartPush();
    DWORD Tci = Value & D3DTSS_TCI_MASK;

    if (Tci) {
        Push1(pPush, NV097_SET_VERTEX_DATA4UB + (D3DVSDE_TEXCOORD0 + Stage) * 4, 0xff000000);       // the coordinate of the vertex itself is 0, 0, 0, 1
        pPush += 2;
        Index = Stage;
        switch (Tci) {
        case D3DTSS_TCI_CAMERASPACENORMAL:
            Reflection = TRUE;
            Generator = NV097_SET_TEXGEN_NORMAL_MAP;
            break;
        case D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR:
            Reflection = TRUE;
            Generator = NV097_SET_TEXGEN_REFLECTION_MAP;
            break;
        case D3DTSS_TCI_CAMERASPACEPOSITION:
            Generator = NV097_SET_TEXGEN_EYE_LINEAR;
            break;
        case D3DTSS_TCI_OBJECT:
            Generator = NV097_SET_TEXGEN_OBJECT_LINEAR;
            break;
        default:
            NODEFAULT;
        }
    }
    g_VertexSlotMap[0][VERTEXSLOT_TEXTURE0 + Stage] = (BYTE)(Index + VERTEXSLOT_TEXTURE0);
    Push3(pPush, NV097_SET_TEXGEN_S + Stage * 16, Generator, Generator, Generator);
    pDevice->EndPush(pPush + 4);

    // For normals and reflections the chip needs the inverse matrix, which LazySetTransform sends only then or for lighting.
    if (pDevice->m_TexGenReflection == 0 && Reflection)
        D3D__DirtyFlags |= D3DDIRTYFLAG_TRANSFORM_STATE;
    pDevice->m_TexGenReflection = (pDevice->m_TexGenReflection & ~(1 << Stage)) | (Reflection << Stage);
    D3D__DirtyFlags |= D3DDIRTYFLAG_TEXTURE_STAGES | D3DDIRTYFLAG_STREAMS | D3DDIRTYFLAG_TEXGEN;
}

// The numbers for D3DTOP_BUMPENVMAP: a matrix of four, then scale and offset of the brightness. Type: D3DTSS_BUMPENVMAT00 to D3DTSS_BUMPENVLOFFSET.
extern "C" void WINAPI D3DDevice_SetTextureState_BumpEnv(DWORD Stage, DWORD Type, DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD HardwareStage = pDevice->m_pPixelShader ? Stage : Stage + 1;     // without a pixel shader the game's stage shifts the lookup of the next one, and the chip wants the numbers there

    if (HardwareStage & 3) {                // stage 0 and a stage 4 cannot be shifted
        PPUSH pPush = pDevice->StartPush();

        Push1(pPush, NV097_SET_TEXTURE_SET_BUMP_ENV_MAT00 + HardwareStage * NV097_TEXTURE_STAGE_STRIDE + (Type - D3DTSS_BUMPENVMAT00) * 4, Value);
        pDevice->EndPush(pPush + 2);
    }
    D3D__TextureState[Stage][Type] = Value;
}

extern "C" void WINAPI D3DDevice_SetTextureState_BorderColor(DWORD Stage, DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_TEXTURE_BORDER_COLOR + Stage * NV097_TEXTURE_STAGE_STRIDE, Value);
    pDevice->EndPush(pPush + 2);
    D3D__TextureState[Stage][D3DTSS_BORDERCOLOR] = Value;
}

extern "C" void WINAPI D3DDevice_SetTextureState_ColorKeyColor(DWORD Stage, DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_COLOR_KEY_COLOR + Stage * 4, Value);
    pDevice->EndPush(pPush + 2);
    D3D__TextureState[Stage][D3DTSS_COLORKEYCOLOR] = Value;
}

// Sets any state of a texture stage by its number.
extern "C" void WINAPI D3DDevice_SetTextureStageStateNotInline(DWORD Stage, DWORD Type, DWORD Value)
{
    if ((int)Type < D3DTSS_DEFERRED_TEXTURE_STATE_MAX) {
        D3D__DirtyFlags |= 1 << Stage;
        D3D__TextureState[Stage][Type] = Value;
    } else if (Type == D3DTSS_COLOROP) {
        // The two operations that shift the lookup of the next texture change what kind of lookup it is, and more.
        D3D__DirtyFlags |= (Value >= D3DTOP_BUMPENVMAP) ? (D3DDIRTYFLAG_SHADER_STAGE_PROGRAM | D3DDIRTYFLAG_COMBINERS | D3DDIRTYFLAG_TEXTURE_STAGES) : D3DDIRTYFLAG_COMBINERS;
        D3D__TextureState[Stage][D3DTSS_COLOROP] = Value;
    } else if ((int)Type < D3DTSS_DEFERRED_MAX) {
        D3D__DirtyFlags |= g_TextureStateDirty[Type];
        D3D__TextureState[Stage][Type] = Value;
    } else if (Type == D3DTSS_TEXCOORDINDEX) {
        D3DDevice_SetTextureState_TexCoordIndex(Stage, Value);
    } else if (Type == D3DTSS_BORDERCOLOR) {
        D3DDevice_SetTextureState_BorderColor(Stage, Value);
    } else if (Type == D3DTSS_COLORKEYCOLOR) {
        D3DDevice_SetTextureState_ColorKeyColor(Stage, Value);
    } else if ((int)Type <= D3DTSS_BUMPENVLOFFSET) {
        D3DDevice_SetTextureState_BumpEnv(Stage, Type, Value);
    }
}

// Pushes the numbers for D3DTOP_BUMPENVMAP (D3DTSS_BUMPENVMAT00 and the five behind it) again for the chip's stages 1 to 3: needed when a pixel shader is set or
// taken away, for then they come from other stages of the game (D3DDevice_SetTextureState_BumpEnv). Returns the place behind them.
// The name is ours and misleads: it has nothing to do with combiners.
PPUSH __fastcall CommonSetPassthroughCombiners(CDevice *pDevice, PPUSH pPush)
{
    DWORD Stage = (pDevice->m_pPixelShader != NULL);

    for (DWORD i = 1; i <= 3; i++) {
        PushCount(pPush, NV097_SET_TEXTURE_SET_BUMP_ENV_MAT00 + i * NV097_TEXTURE_STAGE_STRIDE, 6);
        memcpy((void *)&pPush[1], &D3D__TextureState[Stage][D3DTSS_BUMPENVMAT00], 6 * sizeof(DWORD));
        pPush += 7;
        Stage++;
    }
    return pPush;
}

// Pushes the viewport and the nearest and farthest depth that is drawn. The caller has called StartPush and calls EndPush with what is returned.
// If a program transforms the vertices, it needs offset and scale (it reads them from two constants, into which these two commands write); not if the game
// keeps these constants itself. Without a program the scale is already in the matrix (D3D_UpdateProjectionViewportTransform), and only the offset is sent.
PPUSH __fastcall CommonSetViewport(CDevice *pDevice, PPUSH pPush)
{
    float ZClipMin, ZClipMax;

    if (pDevice->m_pVertexShader->Flags & (VERTEXSHADER_PROGRAM | VERTEXSHADER_PASSTHROUGH)) {
        float Offset[4], Scale[4];

        GetViewportOffsetAndScale(Offset, Scale);
        if (!(pDevice->m_StateFlags & STATE_SHADERVIEWPORT)) {
            Push4f(pPush, NV097_SET_VIEWPORT_OFFSET, Offset[0], Offset[1], Offset[2], Offset[3]);
            Push4f(pPush + 5, NV097_SET_VIEWPORT_SCALE, Scale[0], Scale[1], Scale[2], Scale[3]);
            pPush += 10;
        }
        if (!(pDevice->m_ZClipFixed & ZCLIP_SHADER_FIXED)) {
            if (D3D__RenderState[D3DRS_ZENABLE] == D3DZB_USEW) {
                pDevice->m_ZClipMinShader = pDevice->m_InverseWFar * pDevice->m_WNear * pDevice->m_ZScale;
                pDevice->m_ZClipMaxShader = pDevice->m_ZScale;
            } else {
                pDevice->m_ZClipMinShader = 0.0f;
                pDevice->m_ZClipMaxShader = pDevice->m_ZScale;
            }
        }
        ZClipMax = pDevice->m_ZClipMaxShader;
        ZClipMin = pDevice->m_ZClipMinShader;
    } else {
        float X = pDevice->m_Viewport.X * pDevice->m_SuperSampleScaleX + pDevice->m_ScreenSpaceOffsetX;
        float Y = pDevice->m_Viewport.Y * pDevice->m_SuperSampleScaleY + pDevice->m_ScreenSpaceOffsetY;

        if (IsMultiSampling(pDevice)) {
            X -= 0.5f;
            Y -= 0.5f;
        }
        Push4f(pPush, NV097_SET_VIEWPORT_OFFSET, X, Y, 0.0f, 0.0f);
        pPush += 5;
        if (!(pDevice->m_ZClipFixed & ZCLIP_FIXED)) {
            if (D3D__RenderState[D3DRS_ZENABLE] == D3DZB_USEW) {
                pDevice->m_ZClipMin = pDevice->m_InverseWFar * pDevice->m_WNear * pDevice->m_ZScale;
                pDevice->m_ZClipMax = pDevice->m_ZScale;
            } else {
                pDevice->m_ZClipMin = pDevice->m_Viewport.MinZ * pDevice->m_ZScale;
                pDevice->m_ZClipMax = pDevice->m_Viewport.MaxZ * pDevice->m_ZScale;
            }
        }
        ZClipMax = pDevice->m_ZClipMax;
        ZClipMin = pDevice->m_ZClipMin;
    }
    Push2f(pPush, NV097_SET_CLIP_MIN, ZClipMin, ZClipMax);
    return pPush + 3;
}

// Pushes NV097_SET_CONTROL0: what kind of depth buffer there is, and YUV textures.
PPUSH __fastcall CommonSetControl0(CDevice *pDevice, PPUSH pPush)
{
    DWORD Control = NV097_SET_CONTROL0_TEXTUREPERSPECTIVE | NV097_SET_CONTROL0_STENCIL_WRITE_ENABLE;

    if (D3D__RenderState[D3DRS_YUVENABLE])
        Control |= NV097_SET_CONTROL0_YUV;
    if (D3D__RenderState[D3DRS_ZENABLE] == D3DZB_USEW)
        Control |= NV097_SET_CONTROL0_Z_PERSPECTIVE_ENABLE;
    if (pDevice->m_pZBuffer) {
        D3DFORMAT Format = PixelJar::GetFormat(pDevice->m_pZBuffer);

        if (Format == D3DFMT_F16 || Format == D3DFMT_F24S8 || Format == D3DFMT_LIN_F16 || Format == D3DFMT_LIN_F24S8)
            Control |= NV097_SET_CONTROL0_Z_FORMAT_FLOAT;
    }
    Push1(pPush, NV097_SET_CONTROL0, Control);
    return pPush + 2;
}

#define SWITCH_DONOTCULLUNCOMPRESSED 0x8    // ours, in NV_PGRAPH_SWITCHES_0
#define SWITCH_ROPZCMPALWAYSREAD 0x00100000 // ours, these in NV_PGRAPH_SWITCHES_1
#define SWITCH_ROPZREAD 0x08000000
#define SWITCH_10000000 0x10000000          // ours: always off

// Three render states are switches in registers of the chip that no command reaches. So the processor writes them, when the chip has come so far: the software
// method NVX_SET_REGISTER takes the register's address from the clear value for depth and the value from the one for color. m_GraphicsDebug0 and 1 hold all
// that stands in the two registers.
void WINAPI CommonSetDebugRegisters()
{
    CDevice *pDevice = D3D__pDevice;

    pDevice->m_Miniport.m_GraphicsDebug0 &= ~SWITCH_DONOTCULLUNCOMPRESSED;
    if (D3D__RenderState[D3DRS_DONOTCULLUNCOMPRESSED])
        pDevice->m_Miniport.m_GraphicsDebug0 |= SWITCH_DONOTCULLUNCOMPRESSED;
    pDevice->m_Miniport.m_GraphicsDebug1 &= ~(SWITCH_10000000 | SWITCH_ROPZREAD | SWITCH_ROPZCMPALWAYSREAD);
    if (D3D__RenderState[D3DRS_ROPZCMPALWAYSREAD])
        pDevice->m_Miniport.m_GraphicsDebug1 |= SWITCH_ROPZCMPALWAYSREAD;
    if (D3D__RenderState[D3DRS_ROPZREAD])
        pDevice->m_Miniport.m_GraphicsDebug1 |= SWITCH_ROPZREAD;

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_WAIT_FOR_IDLE, 0);
    Push2(pPush + 2, NV097_SET_ZSTENCIL_CLEAR_VALUE, NV_PGRAPH_SWITCHES_0, pDevice->m_Miniport.m_GraphicsDebug0);
    Push1(pPush + 5, NV097_NO_OPERATION, NVX_SET_REGISTER);
    Push2(pPush + 7, NV097_SET_ZSTENCIL_CLEAR_VALUE, NV_PGRAPH_SWITCHES_1, pDevice->m_Miniport.m_GraphicsDebug1);
    Push1(pPush + 10, NV097_NO_OPERATION, NVX_SET_REGISTER);
    pDevice->EndPush(pPush + 12);
}

// Which of the samples of a pixel are written, and whether its alpha has a say in that.
inline void CommonSetAntiAliasingControl(CDevice *pDevice)
{
    DWORD Control = (D3D__RenderState[D3DRS_MULTISAMPLEMASK] << 16) | D3D__RenderState[D3DRS_SAMPLEALPHA];

    if (IsMultiSampling(pDevice))
        Control |= NV097_SET_ANTI_ALIASING_CONTROL_ENABLE;

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_ANTI_ALIASING_CONTROL, Control);
    pDevice->EndPush(pPush + 2);
}

#define NV097_SET_SURFACE_FORMAT_ANTI_ALIASING_CENTER_CORNER_2 0x1000
#define NV097_SET_SURFACE_FORMAT_ANTI_ALIASING_SQUARE_OFFSET_4 0x2000

// Works out how many samples a pixel has, how large the drawn part of the render target is and what the scales are, and sends all that depends on it, down to
// the viewport.
// The back buffer may be larger than the shown one (m_AntiAliasScaleX and Y), and the game does not know: the scale makes its pixels larger. With several
// samples the chip fills 2 or 4 pixels of the buffer for each that it draws, so there the scale is only half as large in x (and in y with 4). Other render
// targets have no scale, and a state of their own for the samples. pViewport goes to D3DDevice_SetViewport.
void __fastcall CommonSetMultiSampleModeAndScale(CDevice *pDevice, CONST D3DVIEWPORT8 *pViewport)
{
    D3DSurface *pTarget = pDevice->m_pRenderTarget;
    float ScaleX, ScaleY;
    DWORD Width, Height;
    DWORD Mode;

    if (pTarget == pDevice->m_pFrameBuffer[0]) {
        float AntiAliasScaleX = pDevice->m_AntiAliasScaleX;
        float AntiAliasScaleY = pDevice->m_AntiAliasScaleY;

        Mode = D3D__RenderState[D3DRS_MULTISAMPLEMODE];
        Width = Round(PixelJar::GetWidth(pDevice->m_pFrameBuffer[1]) * AntiAliasScaleX);
        Height = Round(PixelJar::GetHeight(pDevice->m_pFrameBuffer[1]) * AntiAliasScaleY);
        ScaleX = AntiAliasScaleX;
        ScaleY = AntiAliasScaleY;
        Width = min(Width, PixelJar::GetWidth(pDevice->m_pFrameBuffer[0]));
        Height = min(Height, PixelJar::GetHeight(pDevice->m_pFrameBuffer[0]));
    } else {
        ScaleX = 1.0f;
        ScaleY = 1.0f;
        Mode = D3D__RenderState[D3DRS_MULTISAMPLERENDERTARGETMODE];
        DWORD TargetWidth = PixelJar::GetWidth(pTarget);
        Width = TargetWidth;
        DWORD TargetHeight = PixelJar::GetHeight(pTarget);
        Height = TargetHeight;
    }

    DWORD SurfaceFormat = pDevice->m_SurfaceFormat;

    pDevice->m_StateFlags &= ~STATE_MULTISAMPLE;
    if (Mode != 0 && !(SurfaceFormat & NV097_SET_SURFACE_FORMAT_TYPE_SWIZZLE)) {
        pDevice->m_StateFlags |= STATE_MULTISAMPLE;
        ScaleX *= 0.5f;
        Width = (Width + 1) / 2;
        if (Mode == D3DMULTISAMPLEMODE_4X) {
            ScaleY *= 0.5f;
            Height = (Height + 1) / 2;
            SurfaceFormat |= NV097_SET_SURFACE_FORMAT_ANTI_ALIASING_SQUARE_OFFSET_4;
        } else {
            SurfaceFormat |= NV097_SET_SURFACE_FORMAT_ANTI_ALIASING_CENTER_CORNER_2;
        }
    }
    pDevice->m_ClipWidth = Width;
    pDevice->m_ClipHeight = Height;
    pDevice->m_SuperSampleScaleX = ScaleX;
    pDevice->m_SuperSampleScaleY = ScaleY;

    float Scale = min(ScaleX, ScaleY);
    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_SURFACE_FORMAT, SurfaceFormat);
    pPush += 2;
    if (pDevice->m_SuperSampleScale != Scale) {
        pDevice->m_SuperSampleScale = Scale;
        pDevice->m_SuperSampleLODBias = g_SuperSampleLODBiasTable[Round(Scale * 2.0f)];
        D3D__DirtyFlags |= D3DDIRTYFLAG_TEXTURE_STAGES | D3DDIRTYFLAG_POINTPARAMS;

        DWORD LineWidth = Round(Floatify(D3D__RenderState[D3DRS_LINEWIDTH]) * Scale * 8.0f);
        if (LineWidth > MAX_WIDTH_IN_EIGHTHS)
            LineWidth = MAX_WIDTH_IN_EIGHTHS;
        Push1(pPush, NV097_SET_LINE_WIDTH, LineWidth);
        pPush += 2;
    }
    pDevice->EndPush(pPush);

    CommonSetAntiAliasingControl(pDevice);
    if (pDevice->m_pVertexShader->Flags & VERTEXSHADER_PASSTHROUGH)
        CommonSetPassthroughProgram(pDevice);
    D3DDevice_SetViewport(pViewport);
}

// Value: 0, 1 or D3DZB_USEW. Without a depth buffer the test stays off whatever is asked. Going to w or back changes the matrix, the program for transformed
// vertices, the kind of depth buffer and the clipping.
extern "C" void WINAPI D3DDevice_SetRenderState_ZEnable(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;
    PPUSH pPush = pDevice->StartPush();

    Push1(pPush, NV097_SET_DEPTH_TEST_ENABLE, Value != 0 && pDevice->m_pZBuffer != NULL);
    Push1(pPush + 2, NV097_SET_ZMIN_MAX_CONTROL, D3D__RenderState[D3DRS_DEPTHCLIPCONTROL]);
    pDevice->EndPush(pPush + 4);

    DWORD Old = D3D__RenderState[D3DRS_ZENABLE];
    D3D__RenderState[D3DRS_ZENABLE] = Value;
    if (Old == D3DZB_USEW || Value == D3DZB_USEW) {
        D3D_UpdateProjectionViewportTransform();
        CommonSetPassthroughProgram(pDevice);
        pPush = pDevice->StartPush();
        pPush = CommonSetControl0(pDevice, pPush);
        pPush = CommonSetViewport(pDevice, pPush);
        pDevice->EndPush(pPush);
    }
}

// Whether the chip may leave out whole groups of pixels that cannot be seen: by their depth, or by their stencil. The first not if a pixel that fails the
// stencil test must still change the stencil.
__forceinline PPUSH CommonSetOcclusionCull(PPUSH pPush)
{
    DWORD Enable = 0;

    if (D3D__RenderState[D3DRS_STENCILCULLENABLE])
        Enable |= NV097_SET_OCCLUDE_ZSTENCIL_EN_OCCLUDE_STENCIL_EN;
    if (D3D__RenderState[D3DRS_OCCLUSIONCULLENABLE] && (!D3D__RenderState[D3DRS_STENCILENABLE] || D3D__RenderState[D3DRS_STENCILFAIL] == D3DSTENCILOP_KEEP))
        Enable |= NV097_SET_OCCLUDE_ZSTENCIL_EN_OCCLUDE_ZEN;
    Push1(pPush, NV097_SET_OCCLUDE_ZSTENCIL_EN, Enable);
    return pPush + 2;
}

// This and the next state also decide whether hidden pixels may be left out early (CommonSetOcclusionCull), so that is sent again.
extern "C" void WINAPI D3DDevice_SetRenderState_StencilEnable(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_STENCILENABLE] = Value;

    PPUSH pPush = CommonSetOcclusionCull(pDevice->StartPush());
    Push1(pPush, NV097_SET_STENCIL_TEST_ENABLE, Value && pDevice->m_pZBuffer != NULL);
    pDevice->EndPush(pPush + 2);
}

extern "C" void WINAPI D3DDevice_SetRenderState_StencilFail(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_STENCILFAIL] = Value;

    PPUSH pPush = CommonSetOcclusionCull(pDevice->StartPush());
    Push1(pPush, NV097_SET_STENCIL_OP_FAIL, Value);
    pDevice->EndPush(pPush + 2);
}

extern "C" void WINAPI D3DDevice_SetRenderState_YuvEnable(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_YUVENABLE] = Value;
    pDevice->EndPush(CommonSetControl0(pDevice, pDevice->StartPush()));
}

extern "C" void WINAPI D3DDevice_SetRenderState_OcclusionCullEnable(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_OCCLUSIONCULLENABLE] = Value;
    pDevice->EndPush(CommonSetOcclusionCull(pDevice->StartPush()));
}

extern "C" void WINAPI D3DDevice_SetRenderState_StencilCullEnable(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_STENCILCULLENABLE] = Value;
    pDevice->EndPush(CommonSetOcclusionCull(pDevice->StartPush()));
}

extern "C" void WINAPI D3DDevice_SetRenderState_RopZCmpAlwaysRead(DWORD Value)
{
    D3D__RenderState[D3DRS_ROPZCMPALWAYSREAD] = Value;
    CommonSetDebugRegisters();
}

extern "C" void WINAPI D3DDevice_SetRenderState_RopZRead(DWORD Value)
{
    D3D__RenderState[D3DRS_ROPZREAD] = Value;
    CommonSetDebugRegisters();
}

extern "C" void WINAPI D3DDevice_SetRenderState_DoNotCullUncompressed(DWORD Value)
{
    D3D__RenderState[D3DRS_DONOTCULLUNCOMPRESSED] = Value;
    CommonSetDebugRegisters();
}

// This one is for the back buffer, the next for all other render targets. Value: D3DMULTISAMPLEMODE_.
extern "C" void WINAPI D3DDevice_SetRenderState_MultiSampleMode(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_MULTISAMPLEMODE] = Value;
    if (pDevice->m_pRenderTarget == pDevice->m_pFrameBuffer[0])
        CommonSetMultiSampleModeAndScale(pDevice, NULL);
}

extern "C" void WINAPI D3DDevice_SetRenderState_MultiSampleRenderTargetMode(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_MULTISAMPLERENDERTARGETMODE] = Value;
    if (pDevice->m_pRenderTarget != pDevice->m_pFrameBuffer[0])
        CommonSetMultiSampleModeAndScale(pDevice, NULL);
}

// Switches the taking of several samples off for a while, without another buffer. Everything moves by half a pixel then (IsMultiSampling).
extern "C" void WINAPI D3DDevice_SetRenderState_MultiSampleAntiAlias(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_MULTISAMPLEANTIALIAS] = Value;
    CommonSetPassthroughProgram(pDevice);
    CommonSetAntiAliasingControl(pDevice);
    pDevice->EndPush(CommonSetViewport(pDevice, pDevice->StartPush()));
}

extern "C" void WINAPI D3DDevice_SetRenderState_MultiSampleMask(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_MULTISAMPLEMASK] = Value;
    CommonSetAntiAliasingControl(pDevice);
}

extern "C" void WINAPI D3DDevice_SetRenderState_SampleAlpha(DWORD Value)
{
    CDevice *pDevice = D3D__pDevice;

    D3D__RenderState[D3DRS_SAMPLEALPHA] = Value;
    CommonSetAntiAliasingControl(pDevice);
}
}
