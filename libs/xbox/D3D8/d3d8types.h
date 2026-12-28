/* Types and numbers of Direct3D that a game sees too: formats, resources, parameters of the device, render states, texture stage states. Where a number is not
   the PC's, it is the one that the chip takes, so that the library can send it on as it is. Names from the reference (D3D/d3d8types.h, D3D/d3dfmt.h) and the
   PC's DirectX 8.1; each value stands in the program or is marked. */
#ifndef D3D8_TYPES_H
#define D3D8_TYPES_H

typedef unsigned long DWORD;
typedef unsigned long ULONG;
typedef unsigned short WORD;
typedef unsigned char BYTE;
typedef unsigned int UINT;
typedef int INT;
typedef int BOOL;
typedef long LONG;
typedef long HRESULT;
typedef float FLOAT;
typedef __int64 LONGLONG;
typedef unsigned __int64 ULONGLONG;
#define WINAPI __stdcall
#define CONST const
#define TRUE 1
#define FALSE 0
#define NULL 0
#define S_OK 0L
#define E_OUTOFMEMORY 0x8007000eL
#define FAILED(hr) ((HRESULT)(hr) < 0)
#define max(a, b) (((a) > (b)) ? (a) : (b))
#define min(a, b) (((a) < (b)) ? (a) : (b))
#define ARRAYSIZE(x) (sizeof(x) / sizeof((x)[0]))
#define NODEFAULT __assume(0)               /* in a switch: no other case can come. The compiler leaves out the test, so another value would run wild */

/* How the pixels of a texture or a surface are kept. LIN formats have ordinary lines. The DXT formats are compressed, in blocks of 4 x 4 pixels. The others here
   are "swizzled": their pixels do not lie line after line but in an order of the chip's own, in which neighbors in both directions lie near each other. An F:
   the depth is a floating number. What each number means to the library: g_TextureFormat in d3dbase.cpp. */
enum D3DFORMAT {
    D3DFMT_L8 = 0x00, D3DFMT_X1R5G5B5 = 0x03, D3DFMT_R5G6B5 = 0x05, D3DFMT_A8R8G8B8 = 0x06, D3DFMT_X8R8G8B8 = 0x07,
    D3DFMT_DXT1 = 0x0c, D3DFMT_DXT2 = 0x0e, D3DFMT_DXT4 = 0x0f,
    D3DFMT_LIN_R5G6B5 = 0x11, D3DFMT_LIN_A8R8G8B8 = 0x12, D3DFMT_LIN_X1R5G5B5 = 0x1c, D3DFMT_LIN_X8R8G8B8 = 0x1e,
    D3DFMT_D24S8 = 0x2a, D3DFMT_F24S8 = 0x2b, D3DFMT_D16 = 0x2c, D3DFMT_F16 = 0x2d,
    D3DFMT_LIN_D24S8 = 0x2e, D3DFMT_LIN_F24S8 = 0x2f, D3DFMT_LIN_D16 = 0x30, D3DFMT_LIN_F16 = 0x31,
    D3DFMT_FORCE_DWORD = 0x7fffffff
};

struct D3DRECT { LONG x1, y1, x2, y2; };
struct RECT { LONG left, top, right, bottom; };
struct POINT { LONG x, y; };

struct D3DMATRIX {
    float _11, _12, _13, _14;
    float _21, _22, _23, _24;
    float _31, _32, _33, _34;
    float _41, _42, _43, _44;
};

struct D3DVIEWPORT8 { DWORD X, Y, Width, Height; float MinZ, MaxZ; };
struct D3DCOLORVALUE { float r, g, b, a; };
struct D3DMATERIAL8 { D3DCOLORVALUE Diffuse, Ambient, Specular, Emissive; float Power; };
struct D3DVECTOR { float x, y, z; };
#define D3DVECTOR_DEFINED
#define D3DLIGHT_POINT 1
#define D3DLIGHT_SPOT 2
#define D3DLIGHT_DIRECTIONAL 3
struct D3DLIGHT8 {
    DWORD Type;
    D3DCOLORVALUE Diffuse, Specular, Ambient;       /* +4, +14, +24 */
    D3DVECTOR Position, Direction;                  /* +34, +40 */
    float Range, Falloff, Attenuation0, Attenuation1, Attenuation2, Theta, Phi;     /* +4c, +50, +54 to +5c, +60, +64 */
};

struct D3DDISPLAYMODE { UINT Width, Height, RefreshRate; DWORD Flags; D3DFORMAT Format; };

/* The head of every resource: textures, surfaces, palettes, buffers for vertices and indices ... */
struct D3DResource {
    DWORD Common;                           /* +0: how often it is held, by the game and by Direct3D, and its kind: D3DCOMMON_ in state.h */
    DWORD Data;                             /* +4: where its bytes are, mostly as the chip counts addresses (D3DADDRESS_MASK in state.h) */
    DWORD Lock;                             /* +8: the number of the mark after which the chip no longer needs it (pusher.cpp); 0 if it does not wait for any */
    ULONG AddRef();
    ULONG Release();
};
/* +c, +10: D3DFORMAT_ and D3DSIZE_ in pixelcont.h. Size is 0 if the sides are powers of two; then Format has them. */
struct D3DPixelContainer : D3DResource { DWORD Format, Size; };
struct D3DBaseTexture : D3DPixelContainer { };
struct D3DTexture : D3DBaseTexture { };
struct D3DSurface : D3DPixelContainer { D3DBaseTexture *Parent; };   /* +14: the texture it is a part of */
struct D3DIndexBuffer : D3DResource { };
struct D3DVertexBuffer : D3DResource { };

struct D3DPRESENT_PARAMETERS {
    UINT BackBufferWidth, BackBufferHeight;
    D3DFORMAT BackBufferFormat;
    UINT BackBufferCount;                   /* +c */
    DWORD MultiSampleType, SwapEffect;      /* +10, +14 */
    void *hDeviceWindow;
    BOOL Windowed, EnableAutoDepthStencil;  /* +1c, +20 */
    D3DFORMAT AutoDepthStencilFormat;       /* +24 */
    DWORD Flags;                            /* +28 */
    UINT FullScreen_RefreshRateInHz, FullScreen_PresentationInterval;     /* +2c, +30 */
    D3DSurface *BufferSurfaces[3];          /* +34 */
    D3DSurface *DepthStencilSurface;        /* +40 */
};

/* A piece of memory that the chip reads in tiles, which is faster. There are eight (CDevice::m_Tiles); Direct3D uses 0 for the back buffer and 1 for the depth
   buffer. */
struct D3DTILE { DWORD Flags; void *pMemory; DWORD Size, Pitch, ZStartTag, ZOffset; };
#define D3DTILE_FLAGS_ZBUFFER 0x00000001
#define D3DTILE_FLAGS_ZCOMPRESS 0x80000000  /* the depths are kept compressed */
#define D3DTILE_FLAGS_Z32BITS 0x04000000    /* 32 bits for each pixel, else 16 */

/* How a texture stage puts two colors together (D3DTSS_COLOROP), and what the colors are (D3DTSS_COLORARG1). Names from the PC's DirectX 8.1; the numbers are
   the program's. */
enum D3DTEXTUREOP {
    D3DTOP_DISABLE = 1, D3DTOP_SELECTARG1, D3DTOP_SELECTARG2, D3DTOP_MODULATE, D3DTOP_MODULATE2X, D3DTOP_MODULATE4X, D3DTOP_ADD, D3DTOP_ADDSIGNED, D3DTOP_ADDSIGNED2X,
    D3DTOP_SUBTRACT, D3DTOP_ADDSMOOTH, D3DTOP_BLENDDIFFUSEALPHA, D3DTOP_BLENDCURRENTALPHA, D3DTOP_BLENDTEXTUREALPHA, D3DTOP_BLENDFACTORALPHA, D3DTOP_BLENDTEXTUREALPHAPM,
    D3DTOP_PREMODULATE, D3DTOP_MODULATEALPHA_ADDCOLOR, D3DTOP_MODULATECOLOR_ADDALPHA, D3DTOP_MODULATEINVALPHA_ADDCOLOR, D3DTOP_MODULATEINVCOLOR_ADDALPHA,
    D3DTOP_DOTPRODUCT3, D3DTOP_MULTIPLYADD, D3DTOP_LERP, D3DTOP_BUMPENVMAP, D3DTOP_BUMPENVMAPLUMINANCE
};
#define D3DTA_SELECTMASK 0x0f
#define D3DTA_DIFFUSE 0
#define D3DTA_CURRENT 1
#define D3DTA_TEXTURE 2
#define D3DTA_TFACTOR 3
#define D3DTA_SPECULAR 4
#define D3DTA_TEMP 5
#define D3DTA_COMPLEMENT 0x10
#define D3DTA_ALPHAREPLICATE 0x20

/* What a pixel shader is made of: no program, but the settings of the chip's combiner steps (pshader.cpp). The words up to PSInputTexture lie in the order of
   the first D3DRS_PS_MAX render states. */
struct D3DPIXELSHADERDEF {
    DWORD PSAlphaInputs[8], PSFinalCombinerInputsABCD, PSFinalCombinerInputsEFG;
    DWORD PSConstant0[8], PSConstant1[8], PSAlphaOutputs[8], PSRGBInputs[8];
    DWORD PSCompareMode, PSFinalCombinerConstant0, PSFinalCombinerConstant1, PSRGBOutputs[8], PSCombinerCount;
    DWORD PSTextureModes, PSDotMapping, PSInputTexture, PSC0Mapping, PSC1Mapping, PSFinalCombinerConstants;     /* +d8 on */
};

/* D3DDevice_Begin and the drawing functions: the shape. The others are in xbox/include/xbox_d3d.h */
#define D3DPT_TRIANGLELIST 5
#define D3DCLEAR_ZBUFFER 0x01
#define D3DCLEAR_STENCIL 0x02
#define D3DCLEAR_TARGET 0xf0
#define D3DTS_PROJECTION 1
#define D3DTEXF_LINEAR 2
#define D3DTEXF_QUINCUNX 4                  /* the last two weigh several pixels of the texture; for the copy of an enlarged back buffer (present.cpp) */
#define D3DTEXF_GAUSSIANCUBIC 5

#define D3DSWAPEFFECT_COPY 3
/* D3DDevice_Swap: which half of a swap is wanted. 0 is a whole one */
#define D3DSWAP_COPY 1                      /* copy the back buffer into the one that will be shown */
#define D3DSWAP_BYPASSCOPY 2                /* make that one the render target, but leave the copying to the game */
#define D3DSWAP_FINISH 4                    /* show it */
/* how many vertical blanks lie between two swaps at least; IMMEDIATE: if the swap comes too late, do not wait for the next one */
#define D3DPRESENT_INTERVAL_ONE 1
#define D3DPRESENT_INTERVAL_TWO 2
#define D3DPRESENT_INTERVAL_THREE 4
#define D3DPRESENT_INTERVAL_IMMEDIATE 0x80000000

/* Render states: places in D3D__RenderState. The rest are in state.h. The numbers are those of 5849; the reference's older version counts otherwise. */
#define D3DRS_PSFINALCOMBINERINPUTSABCD 8
#define D3DRS_PSFINALCOMBINERINPUTSEFG 9
#define D3DRS_PS_MAX 0x39                   /* states below this belong to the pixel shader */
#define D3DRS_SIMPLE_MAX 0x5c               /* states below this go to the chip as they are, one command for each */
#define D3DRS_SPECULARENABLE 0x67
#define D3DRS_POINTSPRITEENABLE 0x76
#define D3DRS_SWAPFILTER 0x7e
#define D3DRS_PRESENTATIONINTERVAL 0x7f
#define D3DRS_PSTEXTUREMODES 0x88
#define D3DRS_ZENABLE 0x8f
#define D3DRS_STENCILENABLE 0x90
#define D3DRS_MULTISAMPLEMODE 0x9a          /* how many samples the chip takes for a pixel */
#define D3DMULTISAMPLEMODE_1X 0
#define D3DMULTISAMPLEMODE_2X 1
#define D3DMULTISAMPLEMODE_4X 2
#define D3DRS_LINEWIDTH 0x9d
#define D3DRS_DXT1NOISEENABLE 0x9f

/* States of a texture stage: places in D3D__TextureState[stage]. The rest are in state.h */
#define D3DTSS_MAGFILTER 3
#define D3DTSS_MINFILTER 4
#define D3DTSS_COLOROP 12
#define D3DTSS_COLORARG0 13
#define D3DTSS_COLORARG1 14
#define D3DTSS_COLORARG2 15
#define D3DTSS_ALPHAOP 16
#define D3DTSS_ALPHAARG0 17
#define D3DTSS_ALPHAARG1 18
#define D3DTSS_ALPHAARG2 19
#define D3DTSS_RESULTARG 20

/* What the game's own functions are told that Direct3D calls at each vertical blank and at each swap (interrupt.cpp). The names are not proven. */
struct D3DVBLANKDATA { DWORD VBlank, Swap, Flags; };
struct D3DSWAPDATA { DWORD Swap, SwapVBlank, MissedVBlanks, TimeUntilSwapVBlank, TimeBetweenSwapVBlanks; };
#define D3DVBLANK_SWAPDONE 1                /* a new frame is shown from now on */
#define D3DVBLANK_SWAPMISSED 2              /* one was due, but the game is not ready */
#endif
