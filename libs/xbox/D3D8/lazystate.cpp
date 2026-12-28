// Direct3D, lazystate.cpp: what was set since the last drawing goes to the chip when something is drawn.
// The drawing functions (draw.cpp) enter here: CDevice::SetStateVB for vertices in vertex buffers, CDevice::SetStateUP for vertices that the processor sends,
// SetState for all others. SetState looks at the bits of D3D__DirtyFlags one after the other and calls the function for each; the first two then describe the
// vertices to the chip.
// Matrices and the material are sent only if the chip is to transform by itself: not with a vertex shader of the game or with transformed vertices, and not
// with D3DSCM_192CONSTANTS, which this game sets.
// Names from an open set of byte patterns (libs/README.md, "Names"): LazySetPointParams (D3D_LazySetPointParams there), CDevice::SetStateVB,
// CDevice::SetStateUP. The others are ours.
#include "device.h"
#include "state.h"
#include "d3dmath.h"

#define NV097_SET_LIGHT_CONTROL 0x0294
#define NV097_SET_LIGHT_CONTROL_LOCALEYE 0x10000        // D3DRS_LOCALVIEWER. The other two bits that are set below were not looked up
// NV097_SET_SPECULAR_FOG_CW0, two words: the final combiner, see LazySetFog
#define FINAL_COMBINER_A_SHIFT 24           // ours, for all of this: where the inputs A to D stand in the first word, and E, F and G in the second
#define FINAL_COMBINER_B_SHIFT 16
#define FINAL_COMBINER_C_SHIFT 8
#define FINAL_COMBINER_G_SHIFT 8
#define FINAL_COMBINER_FOG 0x03             // the inputs: the color of the fog, with alpha how much is not fog
#define FINAL_COMBINER_R0 0x0c              // the color that the combiner steps have made
#define FINAL_COMBINER_R0_PLUS_SPECULAR 0x0e
#define FINAL_COMBINER_ALPHA 0x10           // the alpha of it, not the color
#define FINAL_COMBINER_CLAMP_SUM 0x80       // no more than 1 for color + specular
#define FINAL_COMBINER_CW1 ((FINAL_COMBINER_R0 | FINAL_COMBINER_ALPHA) << FINAL_COMBINER_G_SHIFT | FINAL_COMBINER_CLAMP_SUM)
#define NV097_SET_FOG_MODE 0x029c
#define NV097_SET_FOG_GEN_MODE 0x02a0
#define NV097_SET_FOG_ENABLE 0x02a4
#define NV097_SET_LIGHTING_ENABLE 0x0314
#define NV097_SET_POINT_PARAMS_ENABLE 0x0318
#define NV097_SET_MATERIAL_EMISSION 0x03a8
#define NV097_SET_MATERIAL_ALPHA 0x03b4
#define NV097_SET_LIGHT_ENABLE_MASK 0x03bc
#define NV097_SET_TEXTURE_MATRIX_ENABLE 0x0420
#define NV097_SET_POINT_SIZE 0x043c
#define NV097_SET_MODEL_VIEW_MATRIX 0x0480
#define NV097_SET_INVERSE_MODEL_VIEW_MATRIX 0x0580
#define NV097_SET_COMPOSITE_MATRIX 0x0680
#define NV097_SET_TEXTURE_MATRIX 0x06c0
#define NV097_SET_FOG_PARAMS 0x09c0
#define NV097_SET_SPECULAR_PARAMS 0x09e0
#define NV097_SET_SCENE_AMBIENT_COLOR 0x0a10
#define NV097_SET_POINT_PARAMS 0x0a30
#define NV097_SET_BACK_LIGHT_AMBIENT_COLOR 0x0c00
#define NV097_SET_LIGHT_AMBIENT_COLOR 0x1000
#define NV097_SET_LIGHT_LOCAL_RANGE 0x1024
#define NV097_SET_LIGHT_INFINITE_HALF_VECTOR 0x1028
#define NV097_SET_LIGHT_SPOT_FALLOFF 0x1040
#define NV097_SET_LIGHT_LOCAL_POSITION 0x105c
#define NV097_SET_VERTEX_DATA_ARRAY_OFFSET 0x1720
#define NV097_SET_VERTEX_DATA_ARRAY_FORMAT 0x1760
#define NV097_SET_BACK_SCENE_AMBIENT_COLOR 0x17a0
#define NV097_SET_BACK_MATERIAL_ALPHA 0x17ac
#define NV097_SET_BACK_MATERIAL_EMISSION 0x17b0
#define NV097_SET_TEXTURE_ADDRESS 0x1b08
#define NV097_SET_TEXTURE_FILTER 0x1b14
#define NV097_SET_SPECULAR_PARAMS_BACK 0x1e28

// From a light to the next, for its commands and for those of its back
#define LIGHT_STRIDE 128                    // ours
#define BACK_LIGHT_STRIDE 64                // ours

#define FOG_GEN_MODE_SPECULAR_ALPHA 0       // NV097_SET_FOG_GEN_MODE: what the fog is counted from. The names are ours, after the states that lead to each
#define FOG_GEN_MODE_RANGE 1                // D3DRS_RANGEFOGENABLE: the distance
#define FOG_GEN_MODE_DEPTH 2                // the depth
#define FOG_MODE_LINEAR 0x2601
#define FOG_MODE_EXP 0x0800
#define FOG_MODE_EXP2 0x0801
#define D3DFOG_NONE 0
#define D3DFOG_EXP 1
#define D3DFOG_LINEAR 3

/* What a texture stage does (D3DRS_PSTEXTUREMODES), five bits for each */
#define PS_TEXTUREMODES_NONE 0x00
#define PS_TEXTUREMODES_PROJECT2D 0x01
#define PS_TEXTUREMODES_PROJECT3D 0x02
#define PS_TEXTUREMODES_CUBEMAP 0x03
#define PS_TEXTUREMODES_PASSTHRU 0x04
#define PS_TEXTUREMODES_CLIPPLANE 0x05
#define PS_TEXTUREMODES_BUMPENVMAP 0x06
#define PS_TEXTUREMODES_BUMPENVMAP_LUM 0x07
#define PS_TEXTUREMODES_DOT_ZW 0x0a
#define PS_TEXTUREMODES_DOT_STR_3D 0x0d
#define PS_TEXTUREMODES_DOT_STR_CUBE 0x0e
#define PS_TEXTUREMODES_DOTPRODUCT 0x11

/* NV097_SET_TEXTURE_CONTROL0: the lowest bits are D3DTSS_COLORKEYOP and D3DTSS_ALPHAKILL as they are; the names are ours */
#define TEXTURE_CONTROL0_ANISOTROPY_SHIFT 4
#define TEXTURE_CONTROL0_LAST_LEVEL 0x3ffc0 // the farthest mipmap level that may be taken: no limit
#define TEXTURE_CONTROL0_FIRST_LEVEL_SHIFT 26       // the nearest: D3DTSS_MAXMIPLEVEL

/* NV097_SET_TEXTURE_FILTER; the names are ours */
#define TEXTURE_FILTER_BIAS_MASK 0x1fff     // what is added to the mipmap level, with eight bits of fraction
#define TEXTURE_FILTER_QUINCUNX 0x2000      // which pixels the convolution weighs; it is set even if there is none
#define TEXTURE_FILTER_GAUSSIAN 0x4000
#define TEXTURE_FILTER_MIN_CONVOLUTION 0x70000      // the filter for smaller; the others are in g_MinFilter
#define TEXTURE_FILTER_MAG_SHIFT 24         // the filter for larger: D3DTEXF_POINT, LINEAR, or
#define TEXTURE_FILTER_MAG_CONVOLUTION 4
#define TEXTURE_FILTER_SIGNED_BUMP 0xc0000000       // two of the four channels are signed numbers: the shifts that a bump map holds

#define D3DTEXF_POINT 1
#define D3DTEXF_ANISOTROPIC 3
#define D3DTTFF_COUNT_MASK 0xff             // D3DTSS_TEXTURETRANSFORMFLAGS: how many numbers come out of the matrix; 0: no matrix
#define D3DTTFF_PROJECTED 0x100             // the last of them divides the others

#define D3DTS_VIEW 0
#define D3DTS_TEXTURE0 2
#define D3DTS_WORLD 6

/* D3DRS_..MATERIALSOURCE as LazySetLights hands them on (NV097_SET_COLOR_MATERIAL), two bits for each; those for the back stand eight bits higher. The names
   are ours */
#define MATERIAL_EMISSIVE_FROM_VERTEX 0x03
#define MATERIAL_AMBIENT_FROM_VERTEX 0x0c
#define MATERIAL_DIFFUSE_FROM_VERTEX 0x30
#define MATERIAL_SPECULAR_FROM_VERTEX 0xc0
#define MATERIAL_ALL_COLOR1 0x55            // D3DMCS_COLOR1 at each of the four places
#define MATERIAL_ALL_COLOR2 0xaa            // D3DMCS_COLOR2
#define MATERIAL_BACK_SHIFT 8

namespace D3D {
// Which value of the vertex goes into which register of the chip (name ours); the second row is for a program of the game. In the first one places 9 to 12 are
// the texture coordinates of the four stages, and D3DDevice_SetTextureState_TexCoordIndex changes them.
BYTE g_VertexSlotMap[2][16] = {
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 },
    { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15 }
};
// How the chip makes a texture smaller (name ours; bits of NV097_SET_TEXTURE_FILTER): by D3DTSS_MINFILTER - 1 (point, linear) and D3DTSS_MIPFILTER (none,
// point, linear).
extern const DWORD g_MinFilter[2][3] = {
    { 0x00010000, 0x00030000, 0x00050000 },
    { 0x00020000, 0x00040000, 0x00060000 }
};
// Two numbers that stand behind that table, among Direct3D's own constants, while the numbers which the compiler takes out of the instructions stand in .rdata:
// so they had a name in the original. The names are ours.
extern const float g_MaxPointSize = 64.0f;              // 0x18e280: how many pixels wide a point may be
extern const float g_FogScaleWithoutRange = 8192.0f;    // 0x18e284: what stands for 1 / (end - start) when the fog ends where it starts
DWORD WINAPI UpdateCombiners(CDevice *pDevice, DWORD DirtyFlags);

inline float Floatify(DWORD x) { return *(float *)&x; }
// Whether a program transforms the vertices, be it of the game or the small one for transformed vertices; else the chip does it.
__forceinline BOOL HasShader(CDevice *pDevice) { return pDevice->m_pVertexShader->Flags & (VERTEXSHADER_PASSTHROUGH | VERTEXSHADER_PROGRAM); }

__forceinline void Push1f(PPUSH pPush, DWORD Method, float a)
{
    pPush[0] = PUSHER_METHOD(Method, 1);
    *(float *)&pPush[1] = a;
}

// Which colors of the material come from the vertex: D3DMCS_ for each of the four kinds, two bits each, first those of the back (MATERIAL_ above).
DWORD WINAPI GetColorMaterial()
{
    DWORD ColorMaterial = 0;

    if (D3D__RenderState[D3DRS_COLORVERTEX]) {
        ColorMaterial = D3D__RenderState[D3DRS_BACKSPECULARMATERIALSOURCE];
        ColorMaterial = (ColorMaterial << 2) | D3D__RenderState[D3DRS_BACKDIFFUSEMATERIALSOURCE];
        ColorMaterial = (ColorMaterial << 2) | D3D__RenderState[D3DRS_BACKAMBIENTMATERIALSOURCE];
        ColorMaterial = (ColorMaterial << 2) | D3D__RenderState[D3DRS_BACKEMISSIVEMATERIALSOURCE];
        ColorMaterial = (ColorMaterial << 2) | D3D__RenderState[D3DRS_SPECULARMATERIALSOURCE];
        ColorMaterial = (ColorMaterial << 2) | D3D__RenderState[D3DRS_DIFFUSEMATERIALSOURCE];
        ColorMaterial = (ColorMaterial << 2) | D3D__RenderState[D3DRS_AMBIENTMATERIALSOURCE];
        ColorMaterial = (ColorMaterial << 2) | D3D__RenderState[D3DRS_EMISSIVEMATERIALSOURCE];

        VertexShader *p = D3D__pDevice->m_pVertexShader;

        if (!(p->Flags & VERTEXSHADER_HASDIFFUSE))             // a color that the vertex does not have cannot be used
            ColorMaterial &= ~MATERIAL_ALL_COLOR1;
        if (!(p->Flags & VERTEXSHADER_HASSPECULAR))
            ColorMaterial &= ~MATERIAL_ALL_COLOR2;
        if (!(p->Flags & VERTEXSHADER_HASBACKDIFFUSE))
            ColorMaterial &= ~(MATERIAL_ALL_COLOR1 << MATERIAL_BACK_SHIFT);
        if (!(p->Flags & VERTEXSHADER_HASBACKSPECULAR))
            ColorMaterial &= ~(MATERIAL_ALL_COLOR2 << MATERIAL_BACK_SHIFT);
    }
    return ColorMaterial;
}

// The eight values of NV097_SET_POINT_PARAMS.
__forceinline void SetPointParams(PPUSH pPush, float ScaleA, float ScaleB, float ScaleC, float RangeR, float RangeG, float RangeB, float Offset, float Min)
{
    *(float *)&pPush[0] = ScaleA;
    *(float *)&pPush[1] = ScaleB;
    *(float *)&pPush[2] = ScaleC;
    *(float *)&pPush[3] = RangeR;
    *(float *)&pPush[4] = RangeG;
    *(float *)&pPush[5] = RangeB;
    *(float *)&pPush[6] = Offset;
    *(float *)&pPush[7] = Min;
}

// The size of points: one for all, or with D3DRS_POINTSCALEENABLE smaller with the distance, by the three factors of Direct3D's formula (height of the viewport
// * size / sqrt(A + B * d + C * d * d)). The chip has a formula of its own, into which these are brought.
void WINAPI LazySetPointParams(CDevice *pDevice)
{
    PPUSH pPush = pDevice->StartPush();
    float SizeMin = Floatify(D3D__RenderState[D3DRS_POINTSIZE_MIN]);
    float SizeMax = Floatify(D3D__RenderState[D3DRS_POINTSIZE_MAX]);
    float Size = Floatify(D3D__RenderState[D3DRS_POINTSIZE]);
    DWORD Enable = D3D__RenderState[D3DRS_POINTSCALEENABLE];

    if (!Enable) {
        Size *= pDevice->m_SuperSampleScale;
        if (Size < SizeMin)
            Size = SizeMin;
        if (Size > SizeMax)
            Size = SizeMax;
        if (Size > g_MaxPointSize)
            Size = g_MaxPointSize;
    } else {                                // smaller with the distance
        float A = Floatify(D3D__RenderState[D3DRS_POINTSCALE_A]);
        float B = Floatify(D3D__RenderState[D3DRS_POINTSCALE_B]);
        float C = Floatify(D3D__RenderState[D3DRS_POINTSCALE_C]);
        float Delta = SizeMax - SizeMin;
        float Factor = (float)pDevice->m_Viewport.Height;

        Factor *= Size;                     // the factor in three steps, with a command in between: for the compiler and our guess
        PushCount(pPush, NV097_SET_POINT_PARAMS, 8);
        Factor = Delta / Factor;

        float Square = Factor * Factor;

        SetPointParams(pPush + 1, A * Square, B * Square, C * Square, Delta, Delta, Delta, -(SizeMin / Delta), SizeMin);
        pPush += 9;
    }

    Push2(pPush, NV097_SET_POINT_PARAMS_ENABLE, Enable, D3D__RenderState[D3DRS_POINTSPRITEENABLE]);

    DWORD Width = Round(Size * 8.0f);       // three bits are the fraction

    if (Width > MAX_WIDTH_IN_EIGHTHS)
        Width = MAX_WIDTH_IN_EIGHTHS;
    Push1(pPush + 3, NV097_SET_POINT_SIZE, Width);
    pDevice->EndPush(pPush + 5);
}

// What kind of lookup a stage does if no pixel shader says so: by the kind of its texture, or a shifted lookup if the stage in front of it (ColorOp) holds a
// bump map. That these two are macros is for the compiler and our guess: as inline functions they give other bytes.
#define FIXED_TEXTURE_MODE(Mode, TextureKey, ColorOp)                                       \
{                                                                                           \
    DWORD Key = (TextureKey);                                                               \
                                                                                            \
    Mode = PS_TEXTUREMODES_PROJECT2D;                                                       \
    if (Key & KEY_NO_TEXTURE)                                                               \
        Mode = PS_TEXTUREMODES_NONE;                                                        \
    else if ((ColorOp) == D3DTOP_BUMPENVMAP)                                                \
        Mode = PS_TEXTUREMODES_BUMPENVMAP;                                                  \
    else if ((ColorOp) == D3DTOP_BUMPENVMAPLUMINANCE)                                       \
        Mode = PS_TEXTUREMODES_BUMPENVMAP_LUM;                                              \
    else if (Key & KEY_CUBEMAP)                                                             \
        Mode = PS_TEXTUREMODES_CUBEMAP;                                                     \
    else if ((Key & KEY_SHADOW) || (Key & KEY_DIMENSION_MASK) == KEY_VOLUME)                \
        Mode = PS_TEXTUREMODES_PROJECT3D;                                                   \
}

// Fits what the pixel shader says to the texture that is really set: none, a cube, one with depth, or a flat one. The kinds that need no texture stay as they are.
#define ADJUST_TEXTURE_MODE(Mode, TextureKey, ShaderMode)                                   \
{                                                                                           \
    DWORD Key = (TextureKey);                                                               \
                                                                                            \
    Mode = (ShaderMode);                                                                    \
    if ((Key & KEY_NO_TEXTURE) && Mode != PS_TEXTUREMODES_PASSTHRU && Mode != PS_TEXTUREMODES_CLIPPLANE \
        && Mode != PS_TEXTUREMODES_DOT_ZW && Mode != PS_TEXTUREMODES_DOTPRODUCT)            \
        Mode = PS_TEXTUREMODES_NONE;                                                        \
    else if (Mode >= PS_TEXTUREMODES_PROJECT2D && Mode <= PS_TEXTUREMODES_CUBEMAP) {        \
        if (Key & KEY_CUBEMAP)                                                              \
            Mode = PS_TEXTUREMODES_CUBEMAP;                                                 \
        else if ((Key & KEY_SHADOW) || (Key & KEY_DIMENSION_MASK) == KEY_VOLUME)            \
            Mode = PS_TEXTUREMODES_PROJECT3D;                                               \
        else                                                                                \
            Mode = PS_TEXTUREMODES_PROJECT2D;                                               \
    } else if (Mode == PS_TEXTUREMODES_DOT_STR_3D || Mode == PS_TEXTUREMODES_DOT_STR_CUBE)  \
        Mode = (Key & KEY_CUBEMAP) ? PS_TEXTUREMODES_DOT_STR_CUBE : PS_TEXTUREMODES_DOT_STR_3D; \
}

// Tells the chip what kind of lookup each stage does, five bits for each, stage 0 lowest.
void WINAPI LazySetShaderStageProgram(CDevice *pDevice)
{
    DWORD Modes, Mode, Sum;

    if (!pDevice->m_pPixelShader) {
        FIXED_TEXTURE_MODE(Mode, pDevice->m_TextureFormatKey[3], D3D__TextureState[2][D3DTSS_COLOROP]);
        Sum = Mode;
        FIXED_TEXTURE_MODE(Mode, pDevice->m_TextureFormatKey[2], D3D__TextureState[1][D3DTSS_COLOROP]);
        Sum = (Sum << 5) | Mode;
        FIXED_TEXTURE_MODE(Mode, pDevice->m_TextureFormatKey[1], D3D__TextureState[0][D3DTSS_COLOROP]);
        Sum = (Sum << 5) | Mode;
        FIXED_TEXTURE_MODE(Mode, pDevice->m_TextureFormatKey[0], D3DTOP_DISABLE);
        Modes = (Sum << 5) | Mode;
    } else {
        Modes = pDevice->m_PSTextureModes;
        if (pDevice->m_AdjustTextureModes) {
            ADJUST_TEXTURE_MODE(Mode, pDevice->m_TextureFormatKey[3], (Modes >> 15) & 0x1f);
            Sum = Mode;
            ADJUST_TEXTURE_MODE(Mode, pDevice->m_TextureFormatKey[2], (Modes >> 10) & 0x1f);
            Sum = (Sum << 5) | Mode;
            ADJUST_TEXTURE_MODE(Mode, pDevice->m_TextureFormatKey[1], (Modes >> 5) & 0x1f);
            Sum = (Sum << 5) | Mode;
            ADJUST_TEXTURE_MODE(Mode, pDevice->m_TextureFormatKey[0], Modes & 0x1f);
            Modes = (Sum << 5) | Mode;
        }
    }

    PPUSH pPush = pDevice->StartPush();
    Push1(pPush, NV097_SET_SHADER_STAGE_PROGRAM, Modes);
    pDevice->EndPush(pPush + 2);
}

// How each stage reads its texture: what lies beyond the edge, filters, the choice of the mipmap level. Only the stages whose bit is set
// (D3DDIRTYFLAG_TEXTURE_STAGES).
void WINAPI LazySetTextureState(CDevice *pDevice, DWORD DirtyFlags)
{
    for (DWORD Stage = 0; Stage < 4; Stage++, DirtyFlags >>= 1) {
        if (!(DirtyFlags & 1))
            continue;

        DWORD *pState = D3D__TextureState[Stage];
        DWORD Address = (((pState[D3DTSS_ADDRESSW] << 8) | pState[D3DTSS_ADDRESSV]) << 8) | D3D__RenderState[D3DRS_WRAP0 + (pState[D3DTSS_TEXCOORDINDEX] & ~D3DTSS_TCI_MASK)] | pState[D3DTSS_ADDRESSU];
        DWORD Control = (pState[D3DTSS_MAXMIPLEVEL] << TEXTURE_CONTROL0_FIRST_LEVEL_SHIFT) | pState[D3DTSS_ALPHAKILL] | pState[D3DTSS_COLORKEYOP] | TEXTURE_CONTROL0_LAST_LEVEL;

        if (pDevice->m_Textures[Stage])
            Control |= NV097_SET_TEXTURE_CONTROL0_ENABLE;

        DWORD Min = pState[D3DTSS_MINFILTER];
        DWORD Mag = pState[D3DTSS_MAGFILTER];
        DWORD Kernel = TEXTURE_FILTER_QUINCUNX;

        // The two filters are given apart, but anisotropy and convolution (quincunx, Gaussian) go for both if one asks for it; convolution comes first.
        if (Min >= D3DTEXF_ANISOTROPIC || Mag >= D3DTEXF_ANISOTROPIC) {
            if (Min > D3DTEXF_ANISOTROPIC || Mag > D3DTEXF_ANISOTROPIC) {
                if (Min == D3DTEXF_GAUSSIANCUBIC || Mag == D3DTEXF_GAUSSIANCUBIC)
                    Kernel = TEXTURE_FILTER_GAUSSIAN;
                Kernel |= TEXTURE_FILTER_MIN_CONVOLUTION;
                Min = D3DTEXF_LINEAR;
                Mag = TEXTURE_FILTER_MAG_CONVOLUTION;
            } else {
                DWORD Level = pState[D3DTSS_MAXANISOTROPY];

                if (Level == 0) {
                    Min = D3DTEXF_POINT;
                    Mag = D3DTEXF_POINT;
                } else {
                    Level--;
                    Min = D3DTEXF_LINEAR;
                    Mag = D3DTEXF_LINEAR;
                }
                Control |= Level << TEXTURE_CONTROL0_ANISOTROPY_SHIFT;
            }
        }
        pDevice->m_TextureControl0[Stage] = Control | NV097_SET_TEXTURE_CONTROL0_ENABLE;        // for SetTexture, when a texture comes to a stage that had none

        LONG Bias = Round((Floatify(pState[D3DTSS_MIPMAPLODBIAS]) + pDevice->m_SuperSampleLODBias) * 256.0f);

        if (Bias < -4096)
            Bias = -4096;
        else if (Bias > 4095)
            Bias = 4095;

        DWORD ColorSign = (pState[D3DTSS_COLOROP] >= D3DTOP_BUMPENVMAP) ? TEXTURE_FILTER_SIGNED_BUMP : pState[D3DTSS_COLORSIGN];
        DWORD Filter = (Bias & TEXTURE_FILTER_BIAS_MASK) | g_MinFilter[Min - 1][pState[D3DTSS_MIPFILTER]] | (Mag << TEXTURE_FILTER_MAG_SHIFT) | ColorSign | Kernel;

        PPUSH pPush = pDevice->StartPush();
        Push2(pPush, NV097_SET_TEXTURE_ADDRESS + Stage * NV097_TEXTURE_STAGE_STRIDE, Address, Control);
        Push1(pPush + 3, NV097_SET_TEXTURE_FILTER + Stage * NV097_TEXTURE_STAGE_STRIDE, Filter);
        pDevice->EndPush(pPush + 5);
    }
}

// Fog, and the final combiner, which mixes it in. Out of the distance the chip works out a factor f, 1 for no fog and 0 for nothing but fog, by the mode and
// two numbers: a sum and what the distance is multiplied with.
// The final combiner, as it is commonly described, makes the color of a pixel as A * B + (1 - A) * C + D and its alpha as G. With fog A is f, B the color and C
// the color of the fog; without it only D is used, and that is the color. With D3DRS_SPECULARENABLE the specular color is added to the color before. If the
// pixel shader has a final combiner of its own, this one is left alone.
// If D3DRS_FOGTABLEMODE is off, f comes from the vertex: the alpha of its specular color.
void WINAPI LazySetFog(CDevice *pDevice)
{
    CommonSetPassthroughProgram(pDevice);

    if (D3D__RenderState[D3DRS_FOGENABLE]) {
        DWORD TableMode = D3D__RenderState[D3DRS_FOGTABLEMODE];
        float Start = Floatify(D3D__RenderState[D3DRS_FOGSTART]);
        float End = Floatify(D3D__RenderState[D3DRS_FOGEND]);
        float Density = Floatify(D3D__RenderState[D3DRS_FOGDENSITY]);
        DWORD GenMode = D3D__RenderState[D3DRS_RANGEFOGENABLE] ? FOG_GEN_MODE_RANGE : FOG_GEN_MODE_DEPTH;
        DWORD FogMode;

        if (TableMode == D3DFOG_NONE) {
            End = 1.0f;                     // from here on End is what is added and Start what the distance is multiplied with. One variable for two jobs: for the compiler and our guess
            Start = 1.0f;
            FogMode = FOG_MODE_LINEAR;
            GenMode = FOG_GEN_MODE_SPECULAR_ALPHA;
        } else if (TableMode == D3DFOG_LINEAR) {
            float OneOverRange;             // f = (End - distance) / (End - Start); the chip takes 1 away from the sum

            if (End != Start)
                OneOverRange = 1.0f / (End - Start);
            else
                OneOverRange = g_FogScaleWithoutRange;
            End = 1.0f + End * OneOverRange;
            Start = -OneOverRange;
            FogMode = FOG_MODE_LINEAR;
        } else {
            End = 1.5f;                     // for the exponential kinds; the factors bring the density into the form of the chip's table
            if (TableMode == D3DFOG_EXP) {
                Start = Density * -0.0901680737f;
                FogMode = FOG_MODE_EXP;
            } else {
                Start = Density * -0.21233003f;
                FogMode = FOG_MODE_EXP2;
            }
        }

        PPUSH pPush = pDevice->StartPush();
        Push2(pPush, NV097_SET_FOG_GEN_MODE, GenMode, TRUE);
        Push1(pPush + 3, NV097_SET_FOG_MODE, FogMode);
        PushCount(pPush + 5, NV097_SET_FOG_PARAMS, 3);
        *(float *)&pPush[6] = End;
        *(float *)&pPush[7] = Start;
        *(float *)&pPush[8] = 0.0f;
        if (pDevice->m_pPixelShader && pDevice->m_PixelShaderFinalCombiner) {
            pDevice->EndPush(pPush + 9);
        } else {
            Push2(pPush + 9, NV097_SET_SPECULAR_FOG_CW0, D3D__RenderState[D3DRS_SPECULARENABLE]
                      ? ((FINAL_COMBINER_FOG | FINAL_COMBINER_ALPHA) << FINAL_COMBINER_A_SHIFT) | (FINAL_COMBINER_R0_PLUS_SPECULAR << FINAL_COMBINER_B_SHIFT) | (FINAL_COMBINER_FOG << FINAL_COMBINER_C_SHIFT)
                      : ((FINAL_COMBINER_FOG | FINAL_COMBINER_ALPHA) << FINAL_COMBINER_A_SHIFT) | (FINAL_COMBINER_R0 << FINAL_COMBINER_B_SHIFT) | (FINAL_COMBINER_FOG << FINAL_COMBINER_C_SHIFT),
                  FINAL_COMBINER_CW1);
            pDevice->EndPush(pPush + 12);
        }
    } else {
        PPUSH pPush = pDevice->StartPush();

        Push1(pPush, NV097_SET_FOG_ENABLE, FALSE);
        if (pDevice->m_pPixelShader && pDevice->m_PixelShaderFinalCombiner) {
            pDevice->EndPush(pPush + 2);
        } else {
            Push2(pPush + 2, NV097_SET_SPECULAR_FOG_CW0, D3D__RenderState[D3DRS_SPECULARENABLE] ? FINAL_COMBINER_R0_PLUS_SPECULAR : FINAL_COMBINER_R0, FINAL_COMBINER_CW1);     // D stands in the lowest byte
            pDevice->EndPush(pPush + 5);
        }
    }
}

// One row of a matrix as the chip wants it: that makes one number of the result.
__forceinline void SetRow(PPUSH pPush, float a, float b, float c, float d)
{
    *(float *)&pPush[0] = a;
    *(float *)&pPush[1] = b;
    *(float *)&pPush[2] = c;
    *(float *)&pPush[3] = d;
}

// The matrices for texture coordinates. How many numbers go in and come out decides which rows and columns of the game's matrix mean something; the chip always
// wants a full one.
// In Direct3D a coordinate of two numbers u, v goes in as (u, v, 1), so the third row of the matrix is what is added; the chip takes it as (u, v, 0, 1). And
// where Direct3D divides by the last number that comes out, the chip always divides by the fourth. So columns and rows are moved to the right place, and what
// is not wanted becomes 0.
void WINAPI LazySetTextureTransform(CDevice *pDevice)
{
    if (HasShader(pDevice) || (pDevice->m_ShaderConstantMode & ~D3DSCM_NORESERVEDCONSTANTS) == D3DSCM_192CONSTANTS)
        return;

    for (DWORD Stage = 0; Stage < 4; Stage++) {
        DWORD TransformFlags = D3D__TextureState[Stage][D3DTSS_TEXTURETRANSFORMFLAGS];
        PPUSH pPush = pDevice->StartPush();

        if (!TransformFlags) {
            Push1(pPush, NV097_SET_TEXTURE_MATRIX_ENABLE + Stage * 4, FALSE);
            pDevice->EndPush(pPush + 2);
            continue;
        }

        DWORD State = D3D__TextureState[Stage][D3DTSS_TEXCOORDINDEX];
        CONST D3DMATRIX *m = &pDevice->m_Transform[D3DTS_TEXTURE0 + Stage];
        DWORD TexGen = State & D3DTSS_TCI_MASK;
        DWORD InCount;

        if (TexGen) {                       // made by the chip, not from the vertex
            InCount = 3;
        } else {
            DWORD Index = State & ~D3DTSS_TCI_MASK;

            InCount = (pDevice->m_pVertexShader->Dimensionality >> (Index * 8)) & 0xff;
            if (!InCount)
                InCount = 2;
        }

        DWORD OutCount = TransformFlags & D3DTTFF_COUNT_MASK;
        DWORD Kind = (InCount << 8) | (OutCount << 4) | ((TransformFlags & D3DTTFF_PROJECTED) >> 8);

        Push1(pPush, NV097_SET_TEXTURE_MATRIX_ENABLE + Stage * 4, TRUE);
        PushCount(pPush + 2, NV097_SET_TEXTURE_MATRIX + Stage * 64, 16);

        PPUSH pNext = pPush + 19;           // a variable of its own: for the compiler and our guess

        switch (Kind) {                     // the three digits: numbers in, numbers out, and whether the last one divides the others
        case 0x220:
            SetRow(pPush + 3, m->_11, m->_21, 0.0f, m->_31);
            SetRow(pPush + 7, m->_12, m->_22, 0.0f, m->_32);
            SetRow(pPush + 11, 0.0f, 0.0f, 0.0f, 0.0f);
            SetRow(pPush + 15, 0.0f, 0.0f, 0.0f, 1.0f);
            break;
        case 0x230:
            SetRow(pPush + 3, m->_11, m->_21, 0.0f, m->_31);
            SetRow(pPush + 7, m->_12, m->_22, 0.0f, m->_32);
            SetRow(pPush + 11, m->_13, m->_23, 0.0f, m->_33);
            SetRow(pPush + 15, 0.0f, 0.0f, 0.0f, 1.0f);
            break;
        case 0x231:
            SetRow(pPush + 3, m->_11, m->_21, 0.0f, m->_31);
            SetRow(pPush + 7, m->_12, m->_22, 0.0f, m->_32);
            SetRow(pPush + 11, 0.0f, 0.0f, 0.0f, 0.0f);
            SetRow(pPush + 15, m->_13, m->_23, 0.0f, m->_33);
            break;
        case 0x241:
            SetRow(pPush + 3, m->_11, m->_21, 0.0f, m->_31);
            SetRow(pPush + 7, m->_12, m->_22, 0.0f, m->_32);
            SetRow(pPush + 11, m->_13, m->_23, 0.0f, m->_33);
            SetRow(pPush + 15, m->_14, m->_24, 0.0f, m->_34);
            break;
        case 0x320:
            SetRow(pPush + 3, m->_11, m->_21, m->_31, m->_41);
            SetRow(pPush + 7, m->_12, m->_22, m->_32, m->_42);
            SetRow(pPush + 11, 0.0f, 0.0f, 0.0f, 0.0f);
            SetRow(pPush + 15, 0.0f, 0.0f, 0.0f, 1.0f);
            break;
        case 0x330:
            SetRow(pPush + 3, m->_11, m->_21, m->_31, m->_41);
            SetRow(pPush + 7, m->_12, m->_22, m->_32, m->_42);
            SetRow(pPush + 11, m->_13, m->_23, m->_33, m->_43);
            SetRow(pPush + 15, 0.0f, 0.0f, 0.0f, 1.0f);
            break;
        case 0x331:
            SetRow(pPush + 3, m->_11, m->_21, m->_31, m->_41);
            SetRow(pPush + 7, m->_12, m->_22, m->_32, m->_42);
            SetRow(pPush + 11, 0.0f, 0.0f, 0.0f, 0.0f);
            SetRow(pPush + 15, m->_13, m->_23, m->_33, m->_43);
            break;
        case 0x341:
            SetRow(pPush + 3, m->_11, m->_21, m->_31, m->_41);
            SetRow(pPush + 7, m->_12, m->_22, m->_32, m->_42);
            SetRow(pPush + 11, m->_13, m->_23, m->_33, m->_43);
            SetRow(pPush + 15, m->_14, m->_24, m->_34, m->_44);
            break;
        default:
            NODEFAULT;
        }
        pDevice->EndPush(pNext);
    }
}

// Pushes the colors of a light: ambient, diffuse, specular. Each is multiplied with that of the material here, unless the vertex brings it instead; then the
// chip multiplies. With two-sided lighting once more for the back, with the second material. Returns the place behind the commands, like the next two
// functions.
static PPUSH WINAPI SetLightColors(PPUSH pPush, LIGHT *pLight, DWORD ColorMaterial, DWORD Index)
{
    CDevice *pDevice = D3D__pDevice;
    D3DMATERIAL8 *pMaterial = &pDevice->m_Materials[0];
    DWORD Back = D3D__RenderState[D3DRS_TWOSIDEDLIGHTING];

    PushCount(pPush, NV097_SET_LIGHT_AMBIENT_COLOR + Index * LIGHT_STRIDE, 9);
    for (;;) {
        if (!(ColorMaterial & MATERIAL_AMBIENT_FROM_VERTEX)) {
            *(float *)&pPush[1] = pMaterial->Ambient.r * pLight->Ambient.r;
            *(float *)&pPush[2] = pMaterial->Ambient.g * pLight->Ambient.g;
            *(float *)&pPush[3] = pMaterial->Ambient.b * pLight->Ambient.b;
        } else {
            *(float *)&pPush[1] = pLight->Ambient.r;
            *(float *)&pPush[2] = pLight->Ambient.g;
            *(float *)&pPush[3] = pLight->Ambient.b;
        }
        if (!(ColorMaterial & MATERIAL_DIFFUSE_FROM_VERTEX)) {
            *(float *)&pPush[4] = pMaterial->Diffuse.r * pLight->Diffuse.r;
            *(float *)&pPush[5] = pMaterial->Diffuse.g * pLight->Diffuse.g;
            *(float *)&pPush[6] = pMaterial->Diffuse.b * pLight->Diffuse.b;
        } else {
            *(float *)&pPush[4] = pLight->Diffuse.r;
            *(float *)&pPush[5] = pLight->Diffuse.g;
            *(float *)&pPush[6] = pLight->Diffuse.b;
        }
        if (!(ColorMaterial & MATERIAL_SPECULAR_FROM_VERTEX)) {
            *(float *)&pPush[7] = pMaterial->Specular.r * pLight->Specular.r;
            *(float *)&pPush[8] = pMaterial->Specular.g * pLight->Specular.g;
            *(float *)&pPush[9] = pMaterial->Specular.b * pLight->Specular.b;
        } else {
            *(float *)&pPush[7] = pLight->Specular.r;
            *(float *)&pPush[8] = pLight->Specular.g;
            *(float *)&pPush[9] = pLight->Specular.b;
        }
        pPush += 10;
        if (!Back--)
            break;
        PushCount(pPush, NV097_SET_BACK_LIGHT_AMBIENT_COLOR + Index * BACK_LIGHT_STRIDE, 9);
        ColorMaterial >>= MATERIAL_BACK_SHIFT;
        pMaterial = &pDevice->m_Materials[1];
    }
    return pPush;
}

// Pushes the light that is everywhere (D3DRS_AMBIENT, times the ambient color of the material), what the material gives off by itself (emissive), and the alpha
// of the material.
// The chip has two places: "scene ambient", which is added as it is, and "emission", which is the factor for a color from the vertex. So what goes where
// depends on which of the two colors the vertex brings.
static PPUSH WINAPI SetMaterialColors(PPUSH pPush, DWORD ColorMaterial)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD Back = D3D__RenderState[D3DRS_TWOSIDEDLIGHTING];
    DWORD Color = D3D__RenderState[D3DRS_AMBIENT];
    D3DMATERIAL8 *pMaterial = &pDevice->m_Materials[0];
    DWORD SceneMethod = PUSHER_METHOD(NV097_SET_SCENE_AMBIENT_COLOR, 3);
    DWORD EmissionMethod = PUSHER_METHOD(NV097_SET_MATERIAL_EMISSION, 3);
    DWORD AlphaMethod = PUSHER_METHOD(NV097_SET_MATERIAL_ALPHA, 1);

    for (;;) {                              // a line for each step with r, g and b, here and below: for the compiler and our guess
        float r = (float)((Color >> 16) & 0xff);
        r *= (1.0f / 255.0f);
        float g = (float)((Color >> 8) & 0xff);
        g *= (1.0f / 255.0f);
        float b = (float)(Color & 0xff);
        b *= (1.0f / 255.0f);
        float EmissionR, EmissionG, EmissionB;

        if (ColorMaterial & MATERIAL_AMBIENT_FROM_VERTEX) {
            EmissionR = r;
            EmissionG = g;
            EmissionB = b;
            r = pMaterial->Emissive.r;
            g = pMaterial->Emissive.g;
            b = pMaterial->Emissive.b;
        } else if (ColorMaterial & MATERIAL_EMISSIVE_FROM_VERTEX) {
            r *= pMaterial->Ambient.r;
            g *= pMaterial->Ambient.g;
            b *= pMaterial->Ambient.b;
            EmissionR = 1.0f;
            EmissionG = 1.0f;
            EmissionB = 1.0f;
        } else {
            r *= pMaterial->Ambient.r;
            r += pMaterial->Emissive.r;
            g *= pMaterial->Ambient.g;
            g += pMaterial->Emissive.g;
            b *= pMaterial->Ambient.b;
            b += pMaterial->Emissive.b;
            EmissionR = 0.0f;
            EmissionG = 0.0f;
            EmissionB = 0.0f;
        }

        pPush[0] = SceneMethod;
        *(float *)&pPush[1] = r;
        *(float *)&pPush[2] = g;
        *(float *)&pPush[3] = b;
        pPush[4] = EmissionMethod;
        *(float *)&pPush[5] = EmissionR;
        *(float *)&pPush[6] = EmissionG;
        *(float *)&pPush[7] = EmissionB;
        pPush[8] = AlphaMethod;
        *(float *)&pPush[9] = pMaterial->Diffuse.a;
        pPush += 10;
        if (!Back--)
            break;
        ColorMaterial >>= MATERIAL_BACK_SHIFT;
        pMaterial = &pDevice->m_Materials[1];
        SceneMethod = PUSHER_METHOD(NV097_SET_BACK_SCENE_AMBIENT_COLOR, 3);
        EmissionMethod = PUSHER_METHOD(NV097_SET_BACK_MATERIAL_EMISSION, 3);
        AlphaMethod = PUSHER_METHOD(NV097_SET_BACK_MATERIAL_ALPHA, 1);
        Color = D3D__RenderState[D3DRS_BACKAMBIENT];
    }
    return pPush;
}

// Pushes the six numbers by which the chip works out a highlight, for the power of the material: three for the power itself and three for half of it
// (SpecularParameters in math.cpp). The same for the back.
static PPUSH WINAPI SetMaterialPower(PPUSH pPush)
{
    CDevice *pDevice = D3D__pDevice;
    DWORD Back = D3D__RenderState[D3DRS_TWOSIDEDLIGHTING];
    float Power = pDevice->m_Materials[0].Power;
    float Bias, Slope, Rest, HalfBias, HalfSlope, HalfRest;

    PushCount(pPush, NV097_SET_SPECULAR_PARAMS, 6);
    SpecularParameters(Power, &Bias, &Slope);
    Rest = 1.0f + Bias - Slope;
    SpecularParameters(Power * 0.5f, &HalfBias, &HalfSlope);
    HalfRest = 1.0f + HalfBias - HalfSlope;
    *(float *)&pPush[1] = Bias;
    *(float *)&pPush[2] = Slope;
    *(float *)&pPush[3] = Rest;
    *(float *)&pPush[4] = HalfBias;
    *(float *)&pPush[5] = HalfSlope;
    *(float *)&pPush[6] = HalfRest;
    pPush += 7;
    // The same for the back, but its numbers are stored through a volatile pointer, and the command in front of them is not. Nobody would write that: it is for
    // the compiler and our guess. In the program the last number of the back is stored last, that of the front earlier; without volatile the compiler puts both
    // early. What the original had here is not known.
    while (Back--) {
        volatile float *pFloats = (volatile float *)pPush;

        Power = pDevice->m_Materials[1].Power;
        *(DWORD *)&pPush[0] = PUSHER_METHOD(NV097_SET_SPECULAR_PARAMS_BACK, 6);
        SpecularParameters(Power, &Bias, &Slope);
        Rest = 1.0f + Bias - Slope;
        SpecularParameters(Power * 0.5f, &HalfBias, &HalfSlope);
        HalfRest = 1.0f + HalfBias - HalfSlope;
        pFloats[1] = Bias;
        pFloats[2] = Slope;
        pFloats[3] = Rest;
        pFloats[4] = HalfBias;
        pFloats[5] = HalfSlope;
        pFloats[6] = HalfRest;
        pPush += 7;
    }
    return pPush;
}

// Lighting by the chip: whether there is any, the material, and those lights whose bit in DirtyFlags is set. The chip wants everything in camera space, so the
// directions and positions go through the view matrix.
// With a program for the vertices, with D3DSCM_192CONSTANTS or with D3DRS_LIGHTING off, lighting is switched off; the specular color of the vertex can still be
// used. The mask of the lights that are on is sent all the same (and the lights themselves, but nothing in this program switches one on).
void WINAPI LazySetLights(CDevice *pDevice, DWORD DirtyFlags)
{
    PPUSH pPush = pDevice->StartPush();

    if (DirtyFlags & D3DDIRTYFLAG_LIGHTS) {
        BOOL Specular = D3D__RenderState[D3DRS_SPECULARENABLE] || (pDevice->m_StateFlags & STATE_STAGESUSESPECULAR);

        if (!HasShader(pDevice) && D3D__RenderState[D3DRS_LIGHTING] && (pDevice->m_ShaderConstantMode & ~D3DSCM_NORESERVEDCONSTANTS) != D3DSCM_192CONSTANTS) {
            DWORD Control = 1;

            if (Specular) {
                if (D3D__RenderState[D3DRS_LOCALVIEWER] && pDevice->m_LightEnableMask)
                    Control = NV097_SET_LIGHT_CONTROL_LOCALEYE | 1;
                pPush = SetMaterialPower(pPush);
            }
            Push1(pPush, NV097_SET_LIGHT_CONTROL, Control);
            Push1(pPush + 2, NV097_SET_LIGHTING_ENABLE, TRUE);
            Push1(pPush + 4, NV097_SET_SPECULAR_ENABLE, TRUE);

            DWORD ColorMaterial = GetColorMaterial();

            pDevice->m_ColorMaterial = ColorMaterial;
            Push1(pPush + 6, NV097_SET_COLOR_MATERIAL, ColorMaterial);
            pPush = SetMaterialColors(pPush + 8, ColorMaterial);
        } else {
            Push1(pPush, NV097_SET_LIGHTING_ENABLE, FALSE);
            Push1(pPush + 2, NV097_SET_SPECULAR_ENABLE, Specular);
            Push1(pPush + 4, NV097_SET_LIGHT_CONTROL, 0x20001);
            pPush += 6;
        }
    }

    if (DirtyFlags & (D3DDIRTYFLAG_EACH_LIGHT | D3DDIRTYFLAG_BACK_LIGHTS)) {
        DWORD ColorMaterial = pDevice->m_ColorMaterial;

        Push1(pPush, NV097_SET_LIGHT_ENABLE_MASK, pDevice->m_LightEnableMask);
        pPush += 2;
        for (DWORD Index = 0; Index < 8; Index++) {
            LIGHT *pLight = pDevice->m_pEnabledLights[Index];
            D3DVECTOR Direction, Half, Position;

            if (!pLight)
                continue;
            if (!(DirtyFlags & (D3DDIRTYFLAG_LIGHT0 << Index))) {
                if (DirtyFlags & D3DDIRTYFLAG_BACK_LIGHTS) {        // the light is the same, but its colors are wanted for the back too
                    pDevice->EndPush(pPush);
                    pPush = SetLightColors(pDevice->StartPush(), pLight, ColorMaterial, Index);
                }
                continue;
            }

            pDevice->EndPush(pPush);        // and StartPush again: all lights together might need more room than one StartPush gives
            pPush = SetLightColors(pDevice->StartPush(), pLight, ColorMaterial, Index);
            if (pLight->Type == D3DLIGHT_DIRECTIONAL) {
                TransformVector(&Direction, &pLight->WorldDirection, 0.0f, &pDevice->m_Transform[D3DTS_VIEW]);
                Normalize(&Direction);
                // The half vector, between the light and the eye: the eye looks along z, so the direction to it is (0, 0, -1).
                Half.x = Direction.x;
                Half.y = Direction.y;
                Half.z = Direction.z - 1.0f;
                Normalize(&Half);
                Push1f(pPush, NV097_SET_LIGHT_LOCAL_RANGE + Index * LIGHT_STRIDE, 1e30f);
                PushCount(pPush + 2, NV097_SET_LIGHT_INFINITE_HALF_VECTOR + Index * LIGHT_STRIDE, 6);
                *(float *)&pPush[3] = Half.x;
                *(float *)&pPush[4] = Half.y;
                *(float *)&pPush[5] = Half.z;
                *(float *)&pPush[6] = Direction.x;
                *(float *)&pPush[7] = Direction.y;
                *(float *)&pPush[8] = Direction.z;
                pPush += 9;
            } else {
                Push1f(pPush, NV097_SET_LIGHT_LOCAL_RANGE + Index * LIGHT_STRIDE, pLight->Range);
                TransformVector(&Position, &pLight->Position, 1.0f, &pDevice->m_Transform[D3DTS_VIEW]);
                PushCount(pPush + 2, NV097_SET_LIGHT_LOCAL_POSITION + Index * LIGHT_STRIDE, 6);
                *(float *)&pPush[3] = Position.x;
                *(float *)&pPush[4] = Position.y;
                *(float *)&pPush[5] = Position.z;
                *(float *)&pPush[6] = pLight->Attenuation0;
                *(float *)&pPush[7] = pLight->Attenuation1;
                *(float *)&pPush[8] = pLight->Attenuation2;
                pPush += 9;
                if (pLight->Type == D3DLIGHT_SPOT) {
                    TransformVector(&Direction, &pLight->WorldDirection, 0.0f, &pDevice->m_Transform[D3DTS_VIEW]);

                    float Scale = InverseSqrt(Direction.x * Direction.x + Direction.y * Direction.y + Direction.z * Direction.z) * pLight->SpotScale;

                    PushCount(pPush, NV097_SET_LIGHT_SPOT_FALLOFF + Index * LIGHT_STRIDE, 7);
                    *(float *)&pPush[1] = pLight->SpotFalloff.x;
                    *(float *)&pPush[2] = pLight->SpotFalloff.y;
                    *(float *)&pPush[3] = pLight->SpotFalloff.z;
                    *(float *)&pPush[4] = Direction.x * Scale;
                    *(float *)&pPush[5] = Direction.y * Scale;
                    *(float *)&pPush[6] = Direction.z * Scale;
                    *(float *)&pPush[7] = pLight->SpotOffset;
                    pPush += 8;
                }
            }
        }
    }
    pDevice->EndPush(pPush);
}

// The matrices for the chip's own transformation: from the model to the camera (for lighting; its inverse for the normals) and from the model to pixels and
// depth (the "composite" matrix). With D3DRS_VERTEXBLEND up to four matrices can move a vertex: then four are sent that lead from the model to the camera, with
// their inverses if these are wanted, and the composite matrix leads from the camera to the pixels only.
void WINAPI LazySetTransform(CDevice *pDevice, DWORD DirtyFlags)
{
    __declspec(align(16)) D3DMATRIX ModelView, OtherModelView, Composite, Inverse, OtherInverse;

    if ((DirtyFlags & D3DDIRTYFLAG_NO_TRANSFORM) || HasShader(pDevice) || (pDevice->m_ShaderConstantMode & ~D3DSCM_NORESERVEDCONSTANTS) == D3DSCM_192CONSTANTS)
        return;

    PPUSH pPush = pDevice->StartPush();

    MatrixProduct4x4(&ModelView, &pDevice->m_Transform[D3DTS_WORLD], &pDevice->m_Transform[D3DTS_VIEW]);
    PushMatrix(pPush, PUSHER_METHOD(NV097_SET_MODEL_VIEW_MATRIX, 16), &ModelView);
    pPush += 17;
    if (pDevice->m_TexGenReflection || D3D__RenderState[D3DRS_LIGHTING]) {
        InvertMatrix(&Inverse, &ModelView, !D3D__RenderState[D3DRS_NORMALIZENORMALS]);
        PushCount(pPush, NV097_SET_INVERSE_MODEL_VIEW_MATRIX, 12);
        memcpy((void *)&pPush[1], &Inverse, 12 * sizeof(DWORD));
        pPush += 13;
    }

    if (!D3D__RenderState[D3DRS_VERTEXBLEND]) {
        MatrixProduct4x4(&Composite, &ModelView, &pDevice->m_ProjectionViewportTransform);
        PushMatrix(pPush, PUSHER_METHOD(NV097_SET_COMPOSITE_MATRIX, 16), &Composite);
        pPush += 17;
    } else {                                // several matrices: those of the others too
        PushMatrix(pPush, PUSHER_METHOD(NV097_SET_COMPOSITE_MATRIX, 16), &pDevice->m_ProjectionViewportTransform);
        pDevice->EndPush(pPush + 17);
        pPush = pDevice->StartPush();
        for (DWORD i = 1; i < 4; i++) {
            MatrixProduct4x4(&OtherModelView, &pDevice->m_Transform[D3DTS_WORLD + i], &pDevice->m_Transform[D3DTS_VIEW]);
            PushMatrix(pPush, PUSHER_METHOD(NV097_SET_MODEL_VIEW_MATRIX + i * 64, 16), &OtherModelView);
            pPush += 17;
            if (pDevice->m_TexGenReflection || D3D__RenderState[D3DRS_LIGHTING]) {
                InvertMatrix(&OtherInverse, &OtherModelView, !D3D__RenderState[D3DRS_NORMALIZENORMALS]);
                PushCount(pPush, NV097_SET_INVERSE_MODEL_VIEW_MATRIX + i * 64, 12);
                memcpy((void *)&pPush[1], &OtherInverse, 12 * sizeof(DWORD));
                pPush += 13;
            }
        }
    }
    pDevice->EndPush(pPush);
}

// Sends everything that has changed since the last drawing, but for the streams. UpdateCombiners may set more bits, so it comes before the functions for these.
void WINAPI SetState()
{
    CDevice *pDevice = D3D__pDevice;
    DWORD DirtyFlags = D3D__DirtyFlags;

    if (DirtyFlags & D3DDIRTYFLAG_POINTPARAMS)
        LazySetPointParams(pDevice);
    if (DirtyFlags & D3DDIRTYFLAG_COMBINERS)
        DirtyFlags = UpdateCombiners(pDevice, DirtyFlags);
    if (DirtyFlags & D3DDIRTYFLAG_SHADER_STAGE_PROGRAM)
        LazySetShaderStageProgram(pDevice);
    if (DirtyFlags & D3DDIRTYFLAG_TEXTURE_STAGES)
        LazySetTextureState(pDevice, DirtyFlags);
    if (DirtyFlags & D3DDIRTYFLAG_FOG)
        LazySetFog(pDevice);
    if (DirtyFlags & D3DDIRTYFLAG_TEXGEN)
        LazySetTextureTransform(pDevice);
    if (DirtyFlags & D3DDIRTYFLAG_ALL_LIGHTING)
        LazySetLights(pDevice, DirtyFlags);
    if (DirtyFlags & D3DDIRTYFLAG_TRANSFORM_STATE)
        LazySetTransform(pDevice, DirtyFlags);
    D3D__DirtyFlags = DirtyFlags & (D3DDIRTYFLAG_NOT_TO_SEND | D3DDIRTYFLAG_STREAMS);
}

// Before a drawing with vertices that the chip reads itself: sends the states, then for each of the chip's sixteen input registers where its attribute lies and
// in what form. pMap says which attribute goes into which register.
// IndexBase is what the game wants added to each index; the chip is not told, but its addresses are moved on by so many vertices. So another base means that
// all addresses are sent again.
void CDevice::SetStateVB(DWORD IndexBase)
{
    DWORD DirtyFlags = D3D__DirtyFlags;

    D3D__DirtyFlags = DirtyFlags & ~(D3DDIRTYFLAG_STREAM_FORMATS | D3DDIRTYFLAG_STREAM_OFFSETS);
    if (DirtyFlags & ~(D3DDIRTYFLAG_NOT_TO_SEND | D3DDIRTYFLAG_STREAMS))
        SetState();

    if (!(DirtyFlags & D3DDIRTYFLAG_NO_STREAMS) && ((DirtyFlags & D3DDIRTYFLAG_STREAM_OFFSETS) || m_IndexBaseSet != IndexBase)) {
        VertexShader *pVertexShader = m_pVertexShader;

        m_IndexBaseSet = IndexBase;

        BYTE *pMap = &g_VertexSlotMap[0][pVertexShader->Flags & VERTEXSHADER_PROGRAM];      // the flag is 16, so it chooses the second row
        PPUSH pPush = StartPush();
        DWORD i;

        if (DirtyFlags & D3DDIRTYFLAG_STREAM_FORMATS) {
            *pPush++ = PUSHER_METHOD(NV097_SET_VERTEX_DATA_ARRAY_FORMAT, 16);
            for (i = 0; i < 16; i++) {
                DWORD Slot = pMap[i];

                *pPush++ = (g_Stream[pVertexShader->Slot[Slot].StreamNumber].Stride << 8) + pVertexShader->Slot[Slot].SizeAndType;
            }
        }

        // The same twice; the first is spared a multiplication.
        if (IndexBase == 0) {
            for (i = 0; i < 16; i++) {
                DWORD Slot = pMap[i];

                if (pVertexShader->Slot[Slot].SizeAndType != D3DVSDT_NONE) {
                    Stream *pStream = &g_Stream[pVertexShader->Slot[Slot].StreamNumber];

                    if (pStream->pVertexBuffer) {
                        Push1(pPush, NV097_SET_VERTEX_DATA_ARRAY_OFFSET + i * 4, pStream->pVertexBuffer->Data + pVertexShader->Slot[Slot].Offset + pStream->Offset);
                        pPush += 2;
                    }
                }
            }
        } else {
            for (i = 0; i < 16; i++) {
                DWORD Slot = pMap[i];

                if (pVertexShader->Slot[Slot].SizeAndType != D3DVSDT_NONE) {
                    Stream *pStream = &g_Stream[pVertexShader->Slot[Slot].StreamNumber];

                    if (pStream->pVertexBuffer) {
                        Push1(pPush, NV097_SET_VERTEX_DATA_ARRAY_OFFSET + i * 4, pStream->Stride * IndexBase + pStream->pVertexBuffer->Data + pVertexShader->Slot[Slot].Offset + pStream->Offset);
                        pPush += 2;
                    }
                }
            }
        }
        EndPush(pPush);
    }
}

// Before a drawing with vertices that the processor sends itself: sends the states, then the form of each attribute, without an address. The attributes go to
// the chip in the order of its registers, but in the game's vertex there may be gaps, or another order. So it works out m_VertexRuns: runs of words that lie
// together, each with the way (it may go back) to the next one; D3DDevice_DrawVerticesUP copies by them.
// All this only if the shader or the streams have changed since the last such drawing. The next SetStateVB must then send everything about the streams again.
void CDevice::SetStateUP()
{
    if (D3D__DirtyFlags & ~(D3DDIRTYFLAG_NOT_TO_SEND | D3DDIRTYFLAG_STREAMS))
        SetState();

    if (D3D__DirtyFlags & D3DDIRTYFLAG_STREAMS_UP) {
        D3D__DirtyFlags = (D3D__DirtyFlags & ~D3DDIRTYFLAG_STREAMS_UP) | D3DDIRTYFLAG_STREAM_FORMATS | D3DDIRTYFLAG_STREAM_OFFSETS;

        VertexShader *pVertexShader = m_pVertexShader;
        BYTE *pMap = &g_VertexSlotMap[0][pVertexShader->Flags & VERTEXSHADER_PROGRAM];
        DWORD RunCount = 0, VertexDwords = 0;
        LONG FirstOffset, End = 0;
        PPUSH pPush = StartPush();

        *pPush++ = PUSHER_METHOD(NV097_SET_VERTEX_DATA_ARRAY_FORMAT, 16);
        for (DWORD i = 0; i < 16; i++) {
            DWORD Slot = pMap[i];
            DWORD SizeAndType = pVertexShader->Slot[Slot].SizeAndType;

            *pPush++ = SizeAndType;
            if (SizeAndType != D3DVSDT_NONE) {
                DWORD Dwords = ((DWORD)g_TypeCount[(SizeAndType >> 4) & 15] * g_TypeSize[SizeAndType & 15] + 3) >> 2;
                LONG Offset = pVertexShader->Slot[Slot].Offset;

                if (RunCount == 0) {
                    FirstOffset = Offset;
                    m_VertexRuns[0].Dwords = Dwords;
                    RunCount = 1;
                } else {
                    LONG Gap = Offset - End;

                    if (Gap == 0) {
                        m_VertexRuns[RunCount - 1].Dwords += Dwords;
                    } else {
                        m_VertexRuns[RunCount - 1].Skip = Gap;
                        m_VertexRuns[RunCount].Dwords = Dwords;
                        RunCount++;
                    }
                }
                VertexDwords += Dwords;
                End = Offset + Dwords * 4;
            }
        }
        EndPush(pPush);
        m_VertexDwords = VertexDwords;
        m_VertexRunCount = RunCount;
        m_FirstRunOffset = FirstOffset;
        m_LastRunSkip = FirstOffset - End;
    }
}
}
