/* What the files for states, textures, resources and shaders share: the rest of the render states and texture stage states, the bits of D3D__DirtyFlags, of a
   shader and of a resource, the numbers of a vertex's attributes, and the commands of the chip that set states.
   The names of functions that begin with D3DDevice_, D3DResource_, D3DTexture_ or Direct3D_ come from an open set of byte patterns and from the open table of
   the numbers in .XTLID (libs/README.md, "Names"), and the render states from D3DRS_VERTEXBLEND on are named after them.
   The names of types, members and numbers follow the PC's DirectX 8.1 where that has them. The NV097_ commands, the D3DCOMMON_ bits and the states that only
   the Xbox has carry the names by which they are commonly known; that was written down from general knowledge, and nothing in the program proves it. All others
   are ours, also those of the functions in namespace D3D below. */
#ifndef D3D8_STATE_H
#define D3D8_STATE_H
#include "device.h"
#include "pusher.h"

#define D3D_OK S_OK
#define E_INVALIDARG 0x80070057L

/* The rest of the render states; the ones that d3d8types.h has are not here. Order and numbers: the table of functions at 0x18df18 (g_RenderStateTable), and
   for those below D3DRS_SIMPLE_MAX the chip's commands in g_SimpleRenderState (both in state.cpp). */
#define D3DRS_ALPHABLENDENABLE 0x3b
#define D3DRS_ALPHATESTENABLE 0x3c
#define D3DRS_DITHERENABLE 0x41
#define D3DRS_COLORWRITEENABLE 0x43
#define D3DRS_SWATHWIDTH 0x4c
#define D3DRS_POLYGONOFFSETZSLOPESCALE 0x4d
#define D3DRS_POLYGONOFFSETZOFFSET 0x4e
#define D3DRS_POINTOFFSETENABLE 0x4f
#define D3DRS_WIREFRAMEOFFSETENABLE 0x50
#define D3DRS_SOLIDOFFSETENABLE 0x51
#define D3DRS_DEPTHCLIPCONTROL 0x52
#define D3DRS_STIPPLEENABLE 0x53
#define D3DRS_FOGENABLE 0x5c
#define D3DRS_FOGTABLEMODE 0x5d
#define D3DRS_FOGSTART 0x5e
#define D3DRS_FOGEND 0x5f
#define D3DRS_FOGDENSITY 0x60
#define D3DRS_RANGEFOGENABLE 0x61
#define D3DRS_WRAP0 0x62
#define D3DRS_LIGHTING 0x66
#define D3DRS_LOCALVIEWER 0x68
#define D3DRS_COLORVERTEX 0x69
#define D3DRS_BACKSPECULARMATERIALSOURCE 0x6a
#define D3DRS_BACKDIFFUSEMATERIALSOURCE 0x6b
#define D3DRS_BACKAMBIENTMATERIALSOURCE 0x6c
#define D3DRS_BACKEMISSIVEMATERIALSOURCE 0x6d
#define D3DRS_SPECULARMATERIALSOURCE 0x6e
#define D3DRS_DIFFUSEMATERIALSOURCE 0x6f
#define D3DRS_AMBIENTMATERIALSOURCE 0x70
#define D3DRS_EMISSIVEMATERIALSOURCE 0x71
#define D3DRS_BACKAMBIENT 0x72
#define D3DRS_AMBIENT 0x73
#define D3DRS_POINTSIZE 0x74
#define D3DRS_POINTSIZE_MIN 0x75
#define D3DRS_POINTSCALEENABLE 0x77
#define D3DRS_POINTSCALE_A 0x78
#define D3DRS_POINTSCALE_B 0x79
#define D3DRS_POINTSCALE_C 0x7a
#define D3DRS_POINTSIZE_MAX 0x7b
#define D3DRS_DEFERRED_MAX 0x88             /* states below this are sent to the chip before the next drawing */
#define D3DRS_VERTEXBLEND 0x89
#define D3DRS_FOGCOLOR 0x8a
#define D3DRS_FILLMODE 0x8b
#define D3DRS_BACKFILLMODE 0x8c
#define D3DRS_TWOSIDEDLIGHTING 0x8d
#define D3DRS_NORMALIZENORMALS 0x8e
#define D3DRS_STENCILFAIL 0x91
#define D3DRS_FRONTFACE 0x92
#define D3DRS_CULLMODE 0x93
#define D3DRS_TEXTUREFACTOR 0x94
#define D3DRS_ZBIAS 0x95
#define D3DRS_LOGICOP 0x96
#define D3DRS_EDGEANTIALIAS 0x97
#define D3DRS_MULTISAMPLEANTIALIAS 0x98
#define D3DRS_MULTISAMPLEMASK 0x99
#define D3DRS_MULTISAMPLERENDERTARGETMODE 0x9b
#define D3DRS_SHADOWFUNC 0x9c
#define D3DRS_SAMPLEALPHA 0x9e
#define D3DRS_YUVENABLE 0xa0
#define D3DRS_OCCLUSIONCULLENABLE 0xa1
#define D3DRS_STENCILCULLENABLE 0xa2
#define D3DRS_ROPZCMPALWAYSREAD 0xa3
#define D3DRS_ROPZREAD 0xa4
#define D3DRS_DONOTCULLUNCOMPRESSED 0xa5

#define D3DZB_USEW 2                        /* D3DRS_ZENABLE: the depth buffer holds w, not z */
#define D3DCULL_NONE 0
#define D3DLOGICOP_NONE 0
#define D3DSTENCILOP_KEEP 0x1e00
#define D3DFILL_SOLID 0x1b02
#define D3DCOLORWRITEENABLE_ALL 0x01010101  /* a byte for each of the four channels */
#define D3DCMP_NEVER 0x200                  /* the first of the comparisons */
#define D3DCMP_LESSEQUAL 0x203
#define D3DCMP_ALWAYS 0x207
#define D3DSHADE_GOURAUD 0x1d01
#define D3DBLENDOP_ADD 0x8006
#define D3DFRONT_CW 0x900
#define D3DCULL_CCW 0x901
#define D3DMCS_COLOR1 1                     /* D3DRS_DIFFUSEMATERIALSOURCE and its neighbors: from the diffuse color of the vertex, or from the specular one; 0: from the material */
#define D3DMCS_COLOR2 2

/* Texture stage states */
#define D3DTSS_ADDRESSU 0
#define D3DTSS_ADDRESSV 1
#define D3DTSS_ADDRESSW 2
#define D3DTSS_MIPFILTER 5
#define D3DTSS_MIPMAPLODBIAS 6
#define D3DTSS_MAXMIPLEVEL 7
#define D3DTSS_MAXANISOTROPY 8
#define D3DTSS_COLORKEYOP 9
#define D3DTSS_COLORSIGN 10
#define D3DTSS_ALPHAKILL 11
#define D3DTSS_DEFERRED_TEXTURE_STATE_MAX 12    /* states below this are about how a texture is read, the next about how colors are put together */
#define D3DTSS_TEXTURETRANSFORMFLAGS 21
#define D3DTSS_DEFERRED_MAX 22              /* states below this are sent before the next drawing, the others at once by a function of their own (one for the six BUMPENV states) */
#define D3DTSS_BUMPENVMAT00 22
#define D3DTSS_BUMPENVLOFFSET 27
#define D3DTSS_TEXCOORDINDEX 28
#define D3DTSS_BORDERCOLOR 29
#define D3DTSS_COLORKEYCOLOR 30
#define D3DTSS_TCI_MASK 0xffff0000          /* D3DTSS_TEXCOORDINDEX: what the chip makes the coordinates from; 0: from those of the vertex whose number stands in the lower half */
#define D3DTSS_TCI_CAMERASPACEPOSITION 0x20000
#define D3DTSS_TCI_CAMERASPACENORMAL 0x10000
#define D3DTSS_TCI_CAMERASPACEREFLECTIONVECTOR 0x30000
#define D3DTSS_TCI_OBJECT 0x40000
#define D3DTSS_TCI_SPHERE 0x50000
#define D3DTADDRESS_CLAMP 3

/* D3D__DirtyFlags: more of what must be sent again (names ours, after who sets them). Beside each the function in lazystate.cpp that sends it. */
#define D3DDIRTYFLAG_TEXTURE_STAGES 0x000f  /* a bit for each stage: how its texture is read. LazySetTextureState */
#define D3DDIRTYFLAG_STREAM_FORMATS 0x0010  /* ours: which attributes a vertex has and how it is stored. SetStateVB */
#define D3DDIRTYFLAG_STREAMS_UP 0x0020      /* ours: the same for vertices that the processor sends itself. SetStateUP */
#define D3DDIRTYFLAG_STREAM_OFFSETS 0x0040  /* where the vertices lie. SetStateVB */
#define D3DDIRTYFLAG_STREAMS 0x0070         /* the last three together */
#define D3DDIRTYFLAG_POINTPARAMS 0x0100     /* the size of points. LazySetPointParams */
#define D3DDIRTYFLAG_TRANSFORM_STATE 0x0200 /* the matrices. LazySetTransform */
#define D3DDIRTYFLAG_TEXGEN 0x0400          /* the matrices of texture coordinates. LazySetTextureTransform */
#define D3DDIRTYFLAG_COMBINERS 0x0800       /* how texture and color are put together. UpdateCombiners in combiner.cpp */
#define D3DDIRTYFLAG_FOG 0x2000             /* LazySetFog */
#define D3DDIRTYFLAG_SHADER_STAGE_PROGRAM 0x4000    /* what kind of texture each stage looks up. LazySetShaderStageProgram */
#define D3DDIRTYFLAG_BACK_LIGHTS 0x8000     /* the colors of the lights again, now for the back of surfaces too. LazySetLights */
#define D3DDIRTYFLAG_NO_STREAMS 0x40000000  /* ours: the game sets the addresses of the vertices itself. Nothing in this program sets this bit or the next */
#define D3DDIRTYFLAG_NO_TRANSFORM 0x80000000    /* ours: the game sets the matrices itself */
#define D3DDIRTYFLAG_NOT_TO_SEND (D3DDIRTYFLAG_NO_STREAMS | D3DDIRTYFLAG_NO_TRANSFORM)     /* they stay when the others are cleared */

/* m_StateFlags, three more */
#define STATE_DXT1NOISE 0x0001              /* ours: D3DRS_DXT1NOISEENABLE as the chip has it now */
#define STATE_SHADERVIEWPORT 0x0200         /* ours: D3DSCM_NORESERVEDCONSTANTS, the game keeps the constants for the viewport itself (this game does) */
#define STATE_MULTISAMPLE 0x8000            /* ours: the chip takes several samples for a pixel */

/* The largest value of NV097_SET_LINE_WIDTH and NV097_SET_POINT_SIZE: nine bits, of which three are the fraction. Ours */
#define MAX_WIDTH_IN_EIGHTHS 0x1ff

/* m_ZClipFixed. The names are ours */
#define ZCLIP_FIXED 1                       /* m_ZClipMin and m_ZClipMax are not to be worked out */
#define ZCLIP_SHADER_FIXED 2                /* the other pair */

/* D3DDevice_SetShaderConstantMode. The game's own mode is both bits */
#define D3DSCM_192CONSTANTS 1               /* the game may use all 192 constants, so the chip's own transformation and lighting, which keep their numbers there, are not set */
#define D3DSCM_NORESERVEDCONSTANTS 0x10     /* and also the ones that hold the viewport. The library keeps this bit as STATE_SHADERVIEWPORT, not in m_ShaderConstantMode */

/* VertexShader::Flags; device.h has VERTEXSHADER_PASSTHROUGH */
#define VERTEXSHADER_WRITE 0x0001           /* its program may write constants */
#define VERTEXSHADER_STATE 0x0008           /* ours: a "state shader" (xvss), a program that is started by itself, not for each vertex */
#define VERTEXSHADER_PROGRAM 0x0010         /* it has a program of the game; without it, and without VERTEXSHADER_PASSTHROUGH, the chip transforms and lights by itself */
#define VERTEXSHADER_HASDIFFUSE 0x0400      /* the vertex brings this color; without a program of the game only */
#define VERTEXSHADER_HASSPECULAR 0x0800
#define VERTEXSHADER_HASBACKDIFFUSE 0x1000
#define VERTEXSHADER_HASBACKSPECULAR 0x2000

/* The sixteen attributes of a vertex: places in VertexShader::Slot, and the chip's input registers. Names of the PC's D3DVSDE_ */
#define D3DVSDE_POSITION 0
#define D3DVSDE_BLENDWEIGHT 1
#define D3DVSDE_NORMAL 2
#define D3DVSDE_DIFFUSE 3
#define D3DVSDE_SPECULAR 4
#define D3DVSDE_BACKDIFFUSE 7
#define D3DVSDE_BACKSPECULAR 8
#define D3DVSDE_TEXCOORD0 9
#define D3DVSDE_TEXCOORD3 12

/* VertexSlot::SizeAndType: how many numbers in the upper four bits, what kind in the lower four (g_TypeCount and g_TypeSize in vshader.cpp) */
#define D3DVSDT_FLOAT(count) (((count) << 4) | 2)   /* ours */
#define D3DVSDT_NONE 0x02
#define D3DVSDT_FLOAT3 0x32
#define D3DVSDT_FLOAT4 0x42
#define D3DVSDT_FLOAT2H 0x72                /* three numbers: x, y and w */
#define D3DVSDT_D3DCOLOR 0x40
#define D3DVSDT_NORMPACKED3 0x16            /* three numbers in 32 bits */

/* A vertex format, for a vertex without a declaration (TranslateFvf in vshader.cpp); names and numbers of the PC */
#define D3DFVF_POSITION_MASK 0x00e
#define D3DFVF_XYZ 0x002
#define D3DFVF_XYZRHW 0x004                 /* transformed already */
#define D3DFVF_XYZB1 0x006                  /* with one weight for blending; the next ones with 2, 3 and 4 */
#define D3DFVF_NORMAL 0x010
#define D3DFVF_DIFFUSE 0x040
#define D3DFVF_SPECULAR 0x080
#define D3DFVF_TEXCOUNT_MASK 0xf00
#define D3DFVF_TEXCOUNT_SHIFT 8

/* m_TextureFormatKey: the bits of a texture's Format that decide what kind of lookup its stage does */
#define KEY_CUBEMAP 0x00000004
#define KEY_DIMENSION_MASK 0x000000f0
#define KEY_VOLUME 0x00000030
#define KEY_FORMAT_20 0x00002000            /* ours: the bit 0x20 of the format, which all depth formats have (0x2a to 0x31), and others too */
#define KEY_FORMAT_BITS (KEY_FORMAT_20 | KEY_DIMENSION_MASK | KEY_CUBEMAP)     /* ours: these are taken over from Format */
#define KEY_SHADOW 0x40000000               /* ours: the texture is a depth buffer, for shadows */
#define KEY_NO_TEXTURE 0x80000000           /* ours */

/* D3DResource::Common */
#define D3DCOMMON_REFCOUNT_MASK 0x0000ffff  /* how often the game holds it */
#define D3DCOMMON_TYPE_MASK 0x00070000
#define D3DCOMMON_TYPE_VERTEXBUFFER 0x00000000
#define D3DCOMMON_TYPE_INDEXBUFFER 0x00010000
#define D3DCOMMON_TYPE_PUSHBUFFER 0x00020000
#define D3DCOMMON_TYPE_PALETTE 0x00030000
#define D3DCOMMON_TYPE_TEXTURE 0x00040000
#define D3DCOMMON_TYPE_SURFACE 0x00050000
#define D3DCOMMON_TYPE_FIXUP 0x00060000
#define D3DCOMMON_INTREFCOUNT_MASK 0x00780000   /* how often Direct3D holds it */
#define D3DCOMMON_INTREFCOUNT_1 0x00080000
#define D3DCOMMON_D3DCREATED 0x01000000     /* Direct3D got the memory for it */
#define D3DCOMMON_OWNSDATA 0x80000000       /* ours. Who frees the bytes at Data. A surface: set if it does so itself; a push buffer: set if it does not (D3D_DestroyResource) */
#define D3DPALETTE_COMMON_PALETTESIZE_SHIFT 28      /* the size (0: 256 colors, 1: 128, 2: 64, 3: 32) stands in the two highest bits; so moved down, it is where the chip wants it, in bits 2 and 3 */

enum D3DRESOURCETYPE {
    D3DRTYPE_SURFACE = 1, D3DRTYPE_VOLUME, D3DRTYPE_TEXTURE, D3DRTYPE_VOLUMETEXTURE, D3DRTYPE_CUBETEXTURE, D3DRTYPE_VERTEXBUFFER, D3DRTYPE_INDEXBUFFER, D3DRTYPE_PUSHBUFFER, D3DRTYPE_PALETTE, D3DRTYPE_FIXUP
};

struct D3DPalette : D3DResource { };

/* XMemAlloc and XMemFree: what kind of memory (libs/xbox/XAPILIB/xmem.c takes the number apart). Bit 31: in one piece, for the chip; without it, from the heap.
   Bit 30: filled with zeros. Bits 28 and 29: 3 is written past the processor's cache, in larger pieces ("write-combined"), 2 is ordinary memory. Bits 24 to 27:
   aligned to 2 to the power of this many bytes. The rest says who asks, and nothing reads it. XMemFree looks at bit 31 alone.
   Files that want another kind of memory have a name for it themselves. */
#define MEMORY_D3D_OBJECT 0x24800000        /* ours: from the heap; for the heads of resources, for shaders, and for an index buffer with its bytes */
#define MEMORY_D3D_OBJECT_ZERO 0x64800000   /* ours: the same, filled with zeros */
#define MEMORY_D3D_PICTURE 0xb7800000       /* ours: for textures: write-combined, aligned to 128 bytes */
#define MEMORY_D3D_PICTURE_FREE 0xa1800000  /* ours: gives back anything that is in one piece */
/* The processor sees all memory from 0x80000000 on; the chip counts it from 0. */
#define D3DADDRESS_MASK 0x0fffffff          /* an address of the processor & this: the same place for the chip */
#define D3DADDRESS_CACHED 0x80000000        /* an address of the chip | this: the same place for the processor */

/* Commands of the chip, as in pusher.h: what a command sets is mostly in its name. Where one stands for several (four texture stages, eight lights), the next
   one lies a fixed number of bytes further on. */
#define NV097_TEXTURE_STAGE_STRIDE 64       /* ours: from a NV097_SET_TEXTURE_ command to the same one of the next stage */
#define NV097_SET_SURFACE_CLIP_HORIZONTAL 0x0200
#define NV097_SET_SPECULAR_FOG_CW0 0x0288
#define NV097_SET_CONTROL0 0x0290
#define NV097_SET_CONTROL0_STENCIL_WRITE_ENABLE 0x00000001
#define NV097_SET_CONTROL0_Z_FORMAT_FLOAT 0x00001000    /* the depth buffer holds floating numbers */
#define NV097_SET_CONTROL0_Z_PERSPECTIVE_ENABLE 0x00010000      /* it holds w, not z: D3DZB_USEW */
#define NV097_SET_CONTROL0_TEXTUREPERSPECTIVE 0x00100000
#define NV097_SET_CONTROL0_YUV 0x10000000   /* ours: D3DRS_YUVENABLE; by its name, textures with YUV colors are converted */
#define NV097_SET_COLOR_MATERIAL 0x0298
#define NV097_SET_FOG_COLOR 0x02a8
#define NV097_SET_WINDOW_CLIP_TYPE 0x02b4
#define NV097_SET_WINDOW_CLIP_HORIZONTAL 0x02c0
#define NV097_SET_WINDOW_CLIP_VERTICAL 0x02e0
#define NV097_SET_CULL_FACE_ENABLE 0x0308
#define NV097_SET_LINE_SMOOTH_ENABLE 0x0320
#define NV097_SET_SKIN_MODE 0x0328
#define NV097_SET_STENCIL_OP_FAIL 0x0370
#define NV097_SET_FRONT_POLYGON_MODE 0x038c
#define NV097_SET_CULL_FACE 0x039c          /* which side is left out */
#define NV097_SET_CULL_FACE_FRONT 0x404
#define NV097_SET_CULL_FACE_BACK 0x405
#define NV097_SET_FRONT_FACE 0x03a0
#define NV097_SET_NORMALIZATION_ENABLE 0x03a4
#define NV097_SET_TEXGEN_S 0x03c0           /* how the chip makes a texture coordinate; T and R follow. The next stage 16 bytes further on */
#define NV097_SET_TEXGEN_DISABLE 0          /* ours: from the vertex */
#define NV097_SET_TEXGEN_EYE_LINEAR 0x2400
#define NV097_SET_TEXGEN_OBJECT_LINEAR 0x2401
#define NV097_SET_TEXGEN_NORMAL_MAP 0x8511
#define NV097_SET_TEXGEN_REFLECTION_MAP 0x8512
#define NV097_SET_TEXGEN_PLANE_S 0x0840
#define NV097_SET_FOG_PLANE 0x09d0
#define NV097_SET_VIEWPORT_OFFSET 0x0a20
#define NV097_SET_EYE_POSITION 0x0a50
#define NV097_SET_COMBINER_FACTOR0 0x0a60
#define NV097_SET_COLOR_KEY_COLOR 0x0ae0
#define NV097_SET_VIEWPORT_SCALE 0x0af0
#define NV097_SET_TRANSFORM_PROGRAM 0x0b00
#define NV097_SET_TRANSFORM_CONSTANT 0x0b80
#define NV097_SET_LOGIC_OP_ENABLE 0x17bc
#define NV097_SET_TWO_SIDED_LIGHT_EN 0x17c4
#define NV097_SET_SHADER_CLIP_PLANE_MODE 0x17f8
#define NV097_SET_VERTEX_DATA4UB 0x1940     /* an attribute for all vertices that do not bring it, as a color; + 4 * D3DVSDE_ */
#define NV097_SET_TEXTURE_OFFSET 0x1b00
#define NV097_SET_TEXTURE_CONTROL0 0x1b0c
#define NV097_SET_TEXTURE_CONTROL0_ENABLE 0x40000000
#define NV097_SET_TEXTURE_CONTROL1 0x1b10
#define NV097_SET_TEXTURE_IMAGE_RECT 0x1b1c
#define NV097_SET_TEXTURE_PALETTE 0x1b20
#define NV097_SET_TEXTURE_BORDER_COLOR 0x1b24
#define NV097_SET_TEXTURE_SET_BUMP_ENV_MAT00 0x1b28
#define NV097_SET_ZMIN_MAX_CONTROL 0x1d78
#define NV097_SET_ANTI_ALIASING_CONTROL 0x1d7c      /* D3DRS_MULTISAMPLEMASK in the upper half, D3DRS_SAMPLEALPHA in the lower, and the bit below */
#define NV097_SET_ANTI_ALIASING_CONTROL_ENABLE 1
#define NV097_SET_COMPRESS_ZBUFFER_EN 0x1d80
#define NV097_SET_OCCLUDE_ZSTENCIL_EN 0x1d84
#define NV097_SET_OCCLUDE_ZSTENCIL_EN_OCCLUDE_ZEN 1
#define NV097_SET_OCCLUDE_ZSTENCIL_EN_OCCLUDE_STENCIL_EN 2
#define NV097_SET_SPECULAR_FOG_FACTOR 0x1e20
#define NV097_SET_SHADOW_DEPTH_FUNC 0x1e6c
#define NV097_SET_SHADER_STAGE_PROGRAM 0x1e70
#define NV097_SET_DOT_RGBMAPPING 0x1e74
#define NV097_SET_SHADER_OTHER_STAGE_INPUT 0x1e78
#define OTHER_STAGE_INPUT_PREVIOUS 0x210000 /* ours: a stage that depends on another takes the one in front of it: stage 2 takes 1, stage 3 takes 2 */
#define NV097_SET_TRANSFORM_CONSTANT_LOAD 0x1ea4

namespace D3D {
/* 0x192678: the vertex buffers set with D3DDevice_SetStreamSource, and how many bytes one vertex takes. Nothing in this program sets Offset */
struct Stream { DWORD Stride, Offset; D3DVertexBuffer *pVertexBuffer; };
extern Stream g_Stream[16];
extern float g_VertexShaderConstants[192][4];       /* 0x18f110: a copy of the constants that the chip has for vertex shaders */

extern const BYTE g_TypeSize[];             /* 0x18df94 */
extern const BYTE g_TypeCount[];            /* 0x18df9c */
extern const D3DMATRIX g_IdentityMatrix;    /* 0x18dfa8 */

BOOL WINAPI IsResourceSetInDevice(D3DResource *pResource);
void WINAPI FreePrivateData(D3DResource *pResource);
void WINAPI GetViewportOffsetAndScale(float *pOffset, float *pScale);
PPUSH __fastcall CommonSetPassthroughCombiners(CDevice *pDevice, PPUSH pPush);
void WINAPI CommonSetDebugRegisters();
PPUSH WINAPI PushMatrix(PPUSH pPush, DWORD EncodedMethod, CONST D3DMATRIX *pMatrix);    /* 0x185b80 */
void WINAPI MatrixProduct4x4(D3DMATRIX *pOut, CONST D3DMATRIX *pLeft, CONST D3DMATRIX *pRight);     /* 0x1893f0 */
}

extern "C" {
void WINAPI D3D_DestroyResource(D3DResource *pResource);
void WINAPI D3D_BlockOnResource(D3DResource *pResource);
void WINAPI XMemFree(void *pAddress, DWORD dwAllocAttributes);
void __fastcall D3DDevice_SetRenderState_Simple(DWORD Method, DWORD Value);
void WINAPI D3DDevice_SetRenderState_TextureFactor(DWORD Value);
void WINAPI D3DDevice_SetTextureState_TexCoordIndex(DWORD Stage, DWORD Value);
void WINAPI D3DDevice_SetTextureState_BumpEnv(DWORD Stage, DWORD Type, DWORD Value);
void WINAPI D3DDevice_SetTextureState_BorderColor(DWORD Stage, DWORD Value);
void WINAPI D3DDevice_SetTextureState_ColorKeyColor(DWORD Stage, DWORD Value);
void WINAPI D3DDevice_SetScissors(DWORD Count, BOOL Exclusive, CONST D3DRECT *pRects);
BOOL WINAPI D3DDevice_IsBusy();
}

__forceinline void Push4f(PPUSH pPush, DWORD method, float a, float b, float c, float d)
{
    pPush[0] = PUSHER_METHOD(method, 4);
    *(float *)&pPush[1] = a;                /* not through a volatile pointer, though pPush is one: the order of these stores in the program shows it */
    *(float *)&pPush[2] = b;
    *(float *)&pPush[3] = c;
    *(float *)&pPush[4] = d;
}
inline DWORD Dwordify(float x) { return *(DWORD *)&x; }     /* the bits of a float: render states are all kept as DWORD */

namespace D3D {
/* Direct3D itself holds a resource while it is set in the device, so that it does not go when the game gives it up. The last one who lets go destroys it. */
inline void InternalAddRef(D3DResource *pResource) { pResource->Common += D3DCOMMON_INTREFCOUNT_1; }
inline void InternalRelease(D3DResource *pResource)
{
    if (((pResource->Common -= D3DCOMMON_INTREFCOUNT_1) & (D3DCOMMON_INTREFCOUNT_MASK | D3DCOMMON_REFCOUNT_MASK)) == 0)
        D3D_DestroyResource(pResource);
}
/* The texture that a surface is a part of; NULL if it stands alone or if the resource is no surface. */
__forceinline D3DBaseTexture *GetParent(D3DResource *pResource)
{
    if ((pResource->Common & D3DCOMMON_TYPE_MASK) == D3DCOMMON_TYPE_SURFACE)
        return ((D3DSurface *)pResource)->Parent;
    return NULL;
}
}
#endif
