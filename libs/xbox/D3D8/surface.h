/* What pixeljar.cpp and surface.cpp have for the files around them: sizes, levels and memory of textures and surfaces. A "face" is one side of a cube texture
   (0 for all others), a "level" one of its mipmaps (0 is the largest).
   D3DSURFACE_DESC, D3DLOCKED_RECT and the numbers of D3DLOCK_ are the PC's (DirectX 8.1), with the Xbox's Size; Get2DSurfaceDesc and Lock2DSurface come from an
   open set of byte patterns (libs/README.md, "Names"); the other names are ours. */
#ifndef D3D8_SURFACE_H
#define D3D8_SURFACE_H
#include "device.h"
#include "pixelcont.h"

#define D3DFMT_A1R5G5B5 0x02
#define D3DFMT_LIN_A1R5G5B5 0x10
#define D3DFMT_LIN_L8 0x13
#define D3DFMT_LIN_G8B8 0x17

/* D3DPixelContainer::Format, more of it (pixelcont.h has the rest) */
#define D3DFORMAT_DMACHANNEL_A 0x00000001   /* which of the two stretches of memory for textures it lies in (InitializeKelvin in dxgcreate.cpp); both are the whole memory */
#define D3DFORMAT_CUBEMAP 0x00000004
#define D3DFORMAT_BORDERSOURCE_COLOR 0x00000008     /* the chip takes the border's color from a register, not from the texture */
#define D3DFORMAT_DIMENSION_SHIFT 4
#define D3DFORMAT_DIMENSION_MASK 0x000000f0
#define D3DFORMAT_DIMENSION_2D 0x00000020
#define D3DFORMAT_MIPMAP_MASK 0x000f0000    /* the number of levels */
#define D3DFORMAT_MIPMAP_SHIFT 16
#define D3DFORMAT_PSIZE_SHIFT 28            /* the logarithm of the depth */
#define D3DTEXTURE_CUBEFACE_ALIGNMENT 128   /* each face of a cube begins at a multiple of this */

#define D3DUSAGE_RENDERTARGET 1
#define D3DUSAGE_DEPTHSTENCIL 2
#define D3DMULTISAMPLE_NONE 0x11
/* The Flags of the functions that give out an address */
#define D3DLOCK_NOFLUSH 0x10                /* vertex buffers: NV097_BREAK_VERTEX_BUFFER_CACHE is not needed */
#define D3DLOCK_READONLY 0x80               /* the caller will not write. Only for vertex buffers and palettes */
#define D3DLOCK_NOOVERWRITE 0x20            /* do not wait: the caller knows that the chip is not at work on what he will change */
#define D3DLOCK_TILED 0x40                  /* give the address at which the processor too sees the memory through its tile */
#define TILED_MEMORY 0xf0000000

struct D3DSURFACE_DESC { D3DFORMAT Format; DWORD Type, Usage; UINT Size; DWORD MultiSampleType; UINT Width, Height; };
struct D3DLOCKED_RECT { INT Pitch; void *pBits; };

extern "C" DWORD WINAPI D3DResource_GetType(D3DResource *pResource);
extern "C" void WINAPI D3D_BlockOnResource(D3DResource *pResource);

namespace D3D {
DWORD __fastcall Log2(DWORD Value);         /* of a power of two; it is the number of the lowest bit that is set */
D3DFORMAT WINAPI MapToLinearD3DFORMAT(D3DFORMAT Format);
DWORD WINAPI GetColorBits(DWORD Format);
void WINAPI InitializeSurface(D3DSurface *pSurface, DWORD Format, DWORD Size, void *pData);

namespace PixelJar {
/* The size of one level of a texture, and the bytes of one line and of one slice (a 2D texture has one slice). */
void WINAPI GetLevelSize(D3DPixelContainer *pPixels, UINT Level, UINT *pWidth, UINT *pHeight, UINT *pDepth, UINT *pRowPitch, UINT *pSlicePitch);
void WINAPI Get2DSurfaceDesc(D3DPixelContainer *pPixels, UINT Level, D3DSURFACE_DESC *pDesc);
/* Where one level of one face lies, and the words Format and Size for a surface of its own over it. */
void WINAPI FindSurface(D3DPixelContainer *pPixels, DWORD Face, UINT Level, DWORD *pData, DWORD *pRowPitch, DWORD *pSlicePitch, DWORD *pFormat, DWORD *pSize);
void WINAPI Lock2DSurface(D3DPixelContainer *pPixels, DWORD Face, UINT Level, D3DLOCKED_RECT *pLockedRect, CONST RECT *pRect, DWORD Flags);
/* Makes the words Format and Size for a new texture or surface; returns how many bytes it takes. Pitch 0: the smallest that is allowed. Levels 0: all. */
DWORD WINAPI EncodeFormat(DWORD Width, DWORD Height, DWORD Depth, DWORD Levels, D3DFORMAT Format, DWORD Pitch, BOOL CubeMap, BOOL VolumeMap, DWORD *pFormat, DWORD *pSize);
}
}
#endif
