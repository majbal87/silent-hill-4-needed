/* What a texture or a surface says about itself: how the two words Format and Size of a D3DPixelContainer are divided, and small functions that read them. If
   Size is 0, the sides are powers of two and Format has their logarithms; else Size has width, height and pitch, each less one. pixeljar.cpp has the larger
   functions. Names from the reference (D3D/pixelcont.h). */
#ifndef D3D8_PIXELCONT_H
#define D3D8_PIXELCONT_H
#include "device.h"
namespace D3D {
#define FMT_BITSPERPIXEL 0x3c               /* in g_TextureFormat: the bits of one pixel, or 0 if there is no such format. All sizes are multiples of 4, so the two bits below are free */
#define FMT_SWIZZLED 0x01                   /* in g_TextureFormat: the pixels lie in the chip's own order (D3DFORMAT in d3d8types.h) */
#define FMT_RENDERTARGET 0x80               /* in g_TextureFormat: the chip can draw into it */
#define FMT_DEPTHBUFFER 0x40                /* in g_TextureFormat: it can be a depth buffer */
#define FMT_LINEAR 0x02                     /* in g_TextureFormat: line after line */
#define D3DFORMAT_FORMAT_MASK 0xff00        /* Format: the D3DFORMAT */
#define D3DFORMAT_FORMAT_SHIFT 8
#define D3DFORMAT_USIZE_MASK 0xf00000       /* the logarithm of the width, and below of the height */
#define D3DFORMAT_USIZE_SHIFT 20
#define D3DFORMAT_VSIZE_MASK 0xf000000
#define D3DFORMAT_VSIZE_SHIFT 24
#define D3DSIZE_WIDTH_MASK 0xfff
#define D3DSIZE_HEIGHT_MASK 0xfff000
#define D3DSIZE_HEIGHT_SHIFT 12
#define D3DSIZE_PITCH_MASK 0xff000000
#define D3DSIZE_PITCH_SHIFT 24
#define D3DTEXTURE_PITCH_ALIGNMENT 64       /* the pitch (the bytes from one line to the next) is a multiple of this, and Size counts it so */

extern const BYTE g_TextureFormat[];        /* FMT_ for each D3DFORMAT, in d3dbase.cpp */
bool WINAPI IsCompressedD3DFORMAT(DWORD Format);
inline DWORD BitsPerPixelOfD3DFORMAT(DWORD Format) { return g_TextureFormat[Format] & FMT_BITSPERPIXEL; }
inline BOOL IsSwizzledD3DFORMAT(DWORD Format) { return g_TextureFormat[Format] & FMT_SWIZZLED; }
/* A logarithm: a compressed format is kept in blocks of 4 x 4 pixels, so no side takes less memory than 4. */
inline DWORD MinimumTextureSizeOfD3DFORMAT(DWORD Format) { return IsCompressedD3DFORMAT(Format) ? 2 : 0; }

namespace PixelJar {
inline D3DFORMAT GetFormat(D3DPixelContainer *p) { return (D3DFORMAT)((p->Format & D3DFORMAT_FORMAT_MASK) >> D3DFORMAT_FORMAT_SHIFT); }
inline DWORD GetLogWidth(D3DPixelContainer *p) { return (p->Format & D3DFORMAT_USIZE_MASK) >> D3DFORMAT_USIZE_SHIFT; }
inline DWORD GetLogHeight(D3DPixelContainer *p) { return (p->Format & D3DFORMAT_VSIZE_MASK) >> D3DFORMAT_VSIZE_SHIFT; }
inline DWORD GetBitsPerPixel(D3DPixelContainer *p) { return BitsPerPixelOfD3DFORMAT(GetFormat(p)); }
__forceinline DWORD PitchFromSize(DWORD Size) { return (((Size & D3DSIZE_PITCH_MASK) >> D3DSIZE_PITCH_SHIFT) + 1) * D3DTEXTURE_PITCH_ALIGNMENT; }
inline DWORD GetLinearPitch(D3DPixelContainer *p) { return PitchFromSize(p->Size); }
inline DWORD GetLinearWidth(D3DPixelContainer *p) { return (p->Size & D3DSIZE_WIDTH_MASK) + 1; }
inline DWORD GetLinearHeight(D3DPixelContainer *p) { return ((p->Size & D3DSIZE_HEIGHT_MASK) >> D3DSIZE_HEIGHT_SHIFT) + 1; }
__forceinline DWORD GetWidth(D3DPixelContainer *p)
{
    if (!p->Size)
        return 1 << GetLogWidth(p);
    else
        return GetLinearWidth(p);
}
__forceinline DWORD GetHeight(D3DPixelContainer *p)
{
    if (!p->Size)
        return 1 << GetLogHeight(p);
    else
        return GetLinearHeight(p);
}
/* The pitch in bytes. For a compressed format it is that of a row of blocks, four lines of pixels. In the header and inline: the compiler writes it in place in
   SetRenderTarget (inside a loop) and calls it everywhere else (0x180400), also in SetRenderTarget itself; each file that calls it brings a copy, and the
   linker keeps one. And capture.cpp keeps a surface's Size in a register over the calls, so the compiler had seen there that GetPitch writes nothing. */
inline DWORD WINAPI GetPitch(D3DPixelContainer *pPixels)
{
    DWORD Size = pPixels->Size;

    if (!Size) {
        DWORD Width = 1 << GetLogWidth(pPixels);

        switch (GetFormat(pPixels)) {
        case D3DFMT_DXT1:
            return Width * 2;
        case D3DFMT_DXT2:
        case D3DFMT_DXT4:
            return Width * 4;
        default:
            return Width * GetBitsPerPixel(pPixels) / 8;
        }
    } else {
        return GetLinearPitch(pPixels);
    }
}
DWORD WINAPI GetSlice(D3DPixelContainer *pPixels);          /* the bytes of the largest level */
DWORD WINAPI GetSurfaceFormat(D3DPixelContainer *pRenderTarget, D3DPixelContainer *pZBuffer);      /* the value of NV097_SET_SURFACE_FORMAT */
void WINAPI GetDepthBufferScale(D3DPixelContainer *pPixels, float *pScale);         /* the largest depth that it can hold */
}
}
#endif
