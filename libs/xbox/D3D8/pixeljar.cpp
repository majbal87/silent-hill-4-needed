// Direct3D, pixeljar.cpp: what the numbers in a texture or a surface mean, and where its levels lie. 0x1888f0 to 0x1892b4. (The two words Format and Size:
// pixelcont.h.)
// The levels (mipmaps) of a texture lie one behind the other, the largest first, each with half the width, height and depth of the one before, but never less
// than 1. A cube has six such rows of levels (faces) one behind the other, each beginning at a multiple of 128 bytes. A surface with ordinary lines has only
// one level.
// The program has IsCompressedD3DFORMAT written in place, though nothing says "inline" (other files call it): the compiler chose. With /Ob1 it could not
// (flags.txt).
// Names: Get2DSurfaceDesc and Lock2DSurface from an open set of byte patterns (libs/README.md, "Names"). The others are ours, or were seen in the reference
// first: which was not written down.
#include "device.h"
#include "state.h"
#include "pixelcont.h"
#include "surface.h"

// The value of NV097_SET_SURFACE_FORMAT, for GetSurfaceFormat
#define SURFACE_FORMAT_WIDTH_SHIFT 16       // the logarithms of the sides, only if swizzled
#define SURFACE_FORMAT_HEIGHT_SHIFT 24
#define SURFACE_FORMAT_Z16 0x10             // what the depth buffer holds
#define SURFACE_FORMAT_Z24S8 0x20
#define SURFACE_FORMAT_X1R5G5B5 1           // and what a pixel of the render target is
#define SURFACE_FORMAT_R5G6B5 3
#define SURFACE_FORMAT_X8R8G8B8 4
#define SURFACE_FORMAT_A8R8G8B8 8
#define SURFACE_FORMAT_B8 9
#define SURFACE_FORMAT_G8B8 10

// The names are ours
#define CUBE_FACES 6
#define CUBE_FACE_BYTES(bytes) (((bytes) + D3DTEXTURE_CUBEFACE_ALIGNMENT - 1) & ~(D3DTEXTURE_CUBEFACE_ALIGNMENT - 1))

namespace D3D {
extern const DWORD g_TilePitches[26];       // stands in d3dbase.cpp

// The number of the lowest bit that is set: the logarithm of a power of two. Most likely assembly in the original as well, by the copy of the argument in
// front; the compiler could also write bsf from C (_BitScanForward), with other bytes.
DWORD __fastcall Log2(DWORD Value)
{
    __asm {
        mov ecx, Value
        bsf eax, ecx
    }
}

// The same kind of pixel, but with ordinary lines. Only for these nine formats; all others stay as they are, also those that have a LIN twin (L8, A8 ...).
D3DFORMAT WINAPI MapToLinearD3DFORMAT(D3DFORMAT Format)
{
    switch ((DWORD)Format) {
    case D3DFMT_A8R8G8B8: return D3DFMT_LIN_A8R8G8B8;
    case D3DFMT_X8R8G8B8: return D3DFMT_LIN_X8R8G8B8;
    case D3DFMT_R5G6B5: return D3DFMT_LIN_R5G6B5;
    case D3DFMT_X1R5G5B5: return D3DFMT_LIN_X1R5G5B5;
    case D3DFMT_A1R5G5B5: return (D3DFORMAT) D3DFMT_LIN_A1R5G5B5;
    case D3DFMT_D16: return D3DFMT_LIN_D16;
    case D3DFMT_D24S8: return D3DFMT_LIN_D24S8;
    case D3DFMT_F16: return D3DFMT_LIN_F16;
    case D3DFMT_F24S8: return D3DFMT_LIN_F24S8;
    default: return Format;
    }
}

// Whether a format is DXT1 to DXT5: these are kept in blocks of 4 x 4 pixels.
bool WINAPI IsCompressedD3DFORMAT(DWORD Format)
{
    bool Is = false;

    switch ((D3DFORMAT)Format) {
    case D3DFMT_DXT1:
    case D3DFMT_DXT2:
    case D3DFMT_DXT4:
        Is = true;
    }
    return Is;
}

// The bits of a pixel, but 15 for X1R5G5B5, which has one that is not used. (X8R8G8B8 counts with all 32.)
DWORD WINAPI GetColorBits(DWORD Format)
{
    if (Format == D3DFMT_X1R5G5B5 || Format == D3DFMT_LIN_X1R5G5B5)
        return 15;
    return BitsPerPixelOfD3DFORMAT(Format);
}

// The smallest pitch in bytes that a tile can have for so many pixels in a line; the plain pitch if the line is too long for any.
DWORD WINAPI CalcTilePitch(DWORD Width, DWORD D3DFormat)
{
    DWORD Pitch = (Width * BitsPerPixelOfD3DFORMAT(D3DFormat) / 8 + 63) & ~63;
    DWORD i;

    for (i = 0; i < ARRAYSIZE(g_TilePitches); i++)
        if (Pitch <= g_TilePitches[i])
            return g_TilePitches[i];
    return Pitch;
}

namespace PixelJar {

// Works out the value of NV097_SET_SURFACE_FORMAT for a render target and a depth buffer (which may be NULL). The bits for anti-aliasing are left out;
// CommonSetMultiSampleModeAndScale (state.cpp) adds them.
DWORD WINAPI GetSurfaceFormat(D3DPixelContainer *pRenderTarget, D3DPixelContainer *pZBuffer)
{
    DWORD Value;
    BOOL IsLinear;

    switch ((DWORD)GetFormat(pRenderTarget)) {
    case D3DFMT_A8R8G8B8: Value = SURFACE_FORMAT_A8R8G8B8; IsLinear = FALSE; break;
    case D3DFMT_LIN_A8R8G8B8: Value = SURFACE_FORMAT_A8R8G8B8; IsLinear = TRUE; break;
    case D3DFMT_X8R8G8B8: Value = SURFACE_FORMAT_X8R8G8B8; IsLinear = FALSE; break;
    case D3DFMT_LIN_X8R8G8B8: Value = SURFACE_FORMAT_X8R8G8B8; IsLinear = TRUE; break;
    case D3DFMT_R5G6B5: Value = SURFACE_FORMAT_R5G6B5; IsLinear = FALSE; break;
    case D3DFMT_LIN_R5G6B5: Value = SURFACE_FORMAT_R5G6B5; IsLinear = TRUE; break;
    case D3DFMT_X1R5G5B5: Value = SURFACE_FORMAT_X1R5G5B5; IsLinear = FALSE; break;
    case D3DFMT_LIN_X1R5G5B5: Value = SURFACE_FORMAT_X1R5G5B5; IsLinear = TRUE; break;
    case D3DFMT_LIN_L8: Value = SURFACE_FORMAT_B8; IsLinear = TRUE; break;
    case D3DFMT_LIN_G8B8: Value = SURFACE_FORMAT_G8B8; IsLinear = TRUE; break;
    default: NODEFAULT;
    }
    if (!IsLinear)
        Value |= NV097_SET_SURFACE_FORMAT_TYPE_SWIZZLE | (GetLogWidth(pRenderTarget) << SURFACE_FORMAT_WIDTH_SHIFT) | (GetLogHeight(pRenderTarget) << SURFACE_FORMAT_HEIGHT_SHIFT);
    else
        Value |= NV097_SET_SURFACE_FORMAT_TYPE_PITCH;

    if (pZBuffer) {
        switch (GetFormat(pZBuffer)) {
        case D3DFMT_D24S8:
        case D3DFMT_F24S8:
        case D3DFMT_LIN_D24S8:
        case D3DFMT_LIN_F24S8:
            return Value | SURFACE_FORMAT_Z24S8;
        case D3DFMT_D16:
        case D3DFMT_F16:
        case D3DFMT_LIN_D16:
        case D3DFMT_LIN_F16:
            return Value | SURFACE_FORMAT_Z16;
        }
    } else {                                // without one a format is named all the same: 24 and 8 bits for a color of 32, else 16
        if (GetBitsPerPixel(pRenderTarget) != 32)
            Value |= SURFACE_FORMAT_Z16;
        else
            Value |= SURFACE_FORMAT_Z24S8;
    }
    return Value;
}

// The largest depth that the depth buffer can hold: 1.0 in the game's numbers becomes this.
void WINAPI GetDepthBufferScale(D3DPixelContainer *pPixels, float *pScale)
{
    switch (GetFormat(pPixels)) {
    case D3DFMT_D16: case D3DFMT_LIN_D16: *pScale = 65535.0f; break;
    case D3DFMT_D24S8: case D3DFMT_LIN_D24S8: *pScale = 16777215.0f; break;
    case D3DFMT_F16: case D3DFMT_LIN_F16: *pScale = 511.9375f; break;
    case D3DFMT_F24S8: case D3DFMT_LIN_F24S8: *pScale = 1.0e30f; break;
    default: NODEFAULT;
    }
}

// Tells the size of a level: width, height and depth in pixels, a line and a slice in bytes. For a compressed format *pRowPitch is that of a row of blocks, and
// a side takes at least the memory of 4 pixels.
void WINAPI GetLevelSize(D3DPixelContainer *pPixels, UINT Level, UINT *pWidth, UINT *pHeight, UINT *pDepth, UINT *pRowPitch, UINT *pSlicePitch)
{
    DWORD Size = pPixels->Size;

    if (!Size) {
        int LogWidth = GetLogWidth(pPixels) - Level;
        int LogHeight = GetLogHeight(pPixels) - Level;
        int LogDepth = (pPixels->Format >> D3DFORMAT_PSIZE_SHIFT) - Level;
        DWORD Bits = GetBitsPerPixel(pPixels);

        *pHeight = 1 << max(LogHeight, 0);
        *pDepth = 1 << max(LogDepth, 0);
        *pWidth = 1 << max(LogWidth, 0);

        D3DFORMAT Format = GetFormat(pPixels);
        int Least = MinimumTextureSizeOfD3DFORMAT(Format);
        LogWidth = max(Least, LogWidth);
        DWORD Width = 1 << LogWidth;
        LogHeight = max(Least, LogHeight);
        DWORD Height = 1 << LogHeight;

        switch (Format) {
        case D3DFMT_DXT1: *pRowPitch = Width * 2; break;
        case D3DFMT_DXT2:
        case D3DFMT_DXT4: *pRowPitch = Width * 4; break;
        default: *pRowPitch = Width * Bits / 8; break;
        }
        *pSlicePitch = Height * Width * Bits / 8;
    } else {
        *pWidth = (Size & D3DSIZE_WIDTH_MASK) + 1;
        *pHeight = ((Size & D3DSIZE_HEIGHT_MASK) >> D3DSIZE_HEIGHT_SHIFT) + 1;
        *pDepth = 1;
        *pRowPitch = PitchFromSize(Size);
        *pSlicePitch = *pHeight * *pRowPitch;
    }
}

// Fills in what D3DSurface_GetDesc and D3DTexture_GetLevelDesc tell the game about a level. Usage is what the format allows (and only for the largest level), not
// what the game asked for when it made the texture.
void WINAPI Get2DSurfaceDesc(D3DPixelContainer *pPixels, UINT Level, D3DSURFACE_DESC *pDesc)
{
    UINT Width, Height, Depth, RowPitch, SlicePitch;

    pDesc->Format = GetFormat(pPixels);
    pDesc->Type = D3DResource_GetType(pPixels);
    pDesc->Usage = 0;
    if (Level == 0) {
        if (g_TextureFormat[GetFormat(pPixels)] & FMT_RENDERTARGET)
            pDesc->Usage = D3DUSAGE_RENDERTARGET;
        else if (g_TextureFormat[GetFormat(pPixels)] & FMT_DEPTHBUFFER)
            pDesc->Usage = D3DUSAGE_DEPTHSTENCIL;
    }
    if (pPixels->Data == D3D__pDevice->m_pFrameBuffer[0]->Data)
        pDesc->MultiSampleType = D3D__pDevice->m_MultiSampleType;
    else
        pDesc->MultiSampleType = D3DMULTISAMPLE_NONE;
    GetLevelSize(pPixels, Level, &Width, &Height, &Depth, &RowPitch, &SlicePitch);
    pDesc->Width = Width;
    pDesc->Height = Height;
    pDesc->Size = SlicePitch;
}

// Finds where a level of a face lies: goes over the whole faces in front of it, then over the larger levels. *pData is the processor's address. *pFormat and
// *pSize are for a surface of its own over the level: the same format, with the sides of the level.
void WINAPI FindSurface(D3DPixelContainer *pPixels, DWORD Face, UINT Level, DWORD *pData, DWORD *pRowPitch, DWORD *pSlicePitch, DWORD *pFormat, DWORD *pSize)
{
    DWORD Data = pPixels->Data | D3DADDRESS_CACHED;
    DWORD Bits = GetBitsPerPixel(pPixels);
    DWORD RowPitch, SlicePitch;
    DWORD Size = pPixels->Size;

    if (!Size) {
        DWORD LogWidth = GetLogWidth(pPixels);
        DWORD LogHeight = GetLogHeight(pPixels);
        DWORD LogDepth = pPixels->Format >> D3DFORMAT_PSIZE_SHIFT;
        DWORD Least = MinimumTextureSizeOfD3DFORMAT(GetFormat(pPixels));

        if (Face) {
            DWORD W = LogWidth, H = LogHeight, D = LogDepth;
            DWORD Levels = (pPixels->Format & D3DFORMAT_MIPMAP_MASK) >> D3DFORMAT_MIPMAP_SHIFT;
            DWORD Bytes = 0;

            while (Levels--) {
                Bytes += (1 << (max(W, Least) + max(H, Least))) * Bits / 8;
                if (W > 0)
                    W--;
                if (H > 0)
                    H--;
                if (D > 0)
                    D--;
            }
            Data += CUBE_FACE_BYTES(Bytes) * Face;
        }
        while (Level--) {
            Data += (1 << (max(LogWidth, Least) + max(LogHeight, Least) + LogDepth)) * Bits / 8;
            if (LogWidth > 0) LogWidth--;
            if (LogHeight > 0) LogHeight--;
            if (LogDepth > 0) LogDepth--;
        }
        DWORD LevelFormat = (pPixels->Format & ~(D3DFORMAT_USIZE_MASK | D3DFORMAT_VSIZE_MASK | (0xf << D3DFORMAT_PSIZE_SHIFT)))
            | (LogWidth << D3DFORMAT_USIZE_SHIFT) | (LogHeight << D3DFORMAT_VSIZE_SHIFT) | (LogDepth << D3DFORMAT_PSIZE_SHIFT);
        LogWidth = max(LogWidth, Least);
        LogHeight = max(LogHeight, Least);
        switch (GetFormat(pPixels)) {
        case D3DFMT_DXT1: RowPitch = (1 << LogWidth) * 2; break;
        case D3DFMT_DXT2:
        case D3DFMT_DXT4: RowPitch = (1 << LogWidth) * 4; break;
        default: RowPitch = (1 << LogWidth) * Bits / 8; break;
        }
        SlicePitch = (1 << (LogWidth + LogHeight)) * Bits / 8;
        *pFormat = LevelFormat;
        *pSize = pPixels->Size;
    } else {
        RowPitch = PitchFromSize(Size);
        SlicePitch = (((Size & D3DSIZE_HEIGHT_MASK) >> D3DSIZE_HEIGHT_SHIFT) + 1) * RowPitch;
        *pFormat = pPixels->Format;
        *pSize = pPixels->Size;
    }
    *pData = Data;
    *pRowPitch = RowPitch;
    *pSlicePitch = SlicePitch;
}

// Gives the processor the address of a level, or of the corner of a rectangle in it, and the pitch. Without D3DLOCK_NOOVERWRITE it first waits until the chip
// no longer needs the texture.
// A rectangle makes sense only with ordinary lines: for a swizzled or compressed format the address comes out wrong, and the program does not check that.
void WINAPI Lock2DSurface(D3DPixelContainer *pPixels, DWORD Face, UINT Level, D3DLOCKED_RECT *pLockedRect, CONST RECT *pRect, DWORD Flags)
{
    DWORD Data, RowPitch, SlicePitch, Format, Size;

    if (!(Flags & D3DLOCK_NOOVERWRITE))
        D3D_BlockOnResource(pPixels);
    FindSurface(pPixels, Face, Level, &Data, &RowPitch, &SlicePitch, &Format, &Size);
    if (Flags & D3DLOCK_TILED)
        Data |= TILED_MEMORY;
    if (pRect)
        Data += pRect->top * RowPitch + pRect->left * GetBitsPerPixel(pPixels) / 8;
    pLockedRect->Pitch = RowPitch;
    pLockedRect->pBits = (void *)Data;
}

// Makes the words Format and Size for a new texture or surface and returns how many bytes it takes. Swizzled and compressed formats must have sides that are
// powers of two (nobody checks it); then Pitch is not used and *pSize becomes 0.
// With ordinary lines there is one level, and Pitch 0 means the smallest multiple of 64.
DWORD WINAPI EncodeFormat(DWORD Width, DWORD Height, DWORD Depth, DWORD Levels, D3DFORMAT Format, DWORD Pitch, BOOL CubeMap, BOOL VolumeMap, DWORD *pFormat, DWORD *pSize)
{
    DWORD Bytes = 0;
    DWORD Bits = BitsPerPixelOfD3DFORMAT(Format);
    DWORD LogWidth, LogHeight, LogDepth, LinearWidth, LinearHeight;

    if (!IsSwizzledD3DFORMAT(Format) && !IsCompressedD3DFORMAT(Format)) {
        LogWidth = LogHeight = LogDepth = 0;
        if (Levels == 0)
            Levels = 1;
        if (Pitch == 0)
            Pitch = (Width * Bits / 8 + D3DTEXTURE_PITCH_ALIGNMENT - 1) & ~(D3DTEXTURE_PITCH_ALIGNMENT - 1);
        LinearWidth = Width;
        LinearHeight = Height;
        Bytes = Height * Pitch;
    } else {
        LogWidth = Log2(Width);
        LogHeight = Log2(Height);
        LogDepth = Log2(Depth);
        LinearWidth = 0;
        LinearHeight = 0;
        DWORD Least = MinimumTextureSizeOfD3DFORMAT(Format);

        if (Levels == 0)
            Levels = max(LogWidth, max(LogHeight, LogDepth)) + 1;

        DWORD W = LogWidth, H = LogHeight, D = LogDepth;
        for (DWORD i = Levels; i; i--) {
            Bytes += (1 << (max(W, Least) + max(H, Least) + D)) * Bits / 8;
            if (W > 0)
                W--;
            if (H > 0)
                H--;
            if (D > 0)
                D--;
        }
        if (CubeMap)
            Bytes = CUBE_FACE_BYTES(Bytes) * CUBE_FACES;
    }
    *pFormat = (D3DFORMAT_BORDERSOURCE_COLOR | D3DFORMAT_DMACHANNEL_A) | (CubeMap ? D3DFORMAT_CUBEMAP : 0) | ((VolumeMap ? 3 : 2) << D3DFORMAT_DIMENSION_SHIFT) | (Format << D3DFORMAT_FORMAT_SHIFT) | (Levels << D3DFORMAT_MIPMAP_SHIFT)
        | (LogWidth << D3DFORMAT_USIZE_SHIFT) | (LogHeight << D3DFORMAT_VSIZE_SHIFT) | (LogDepth << D3DFORMAT_PSIZE_SHIFT);
    if (LinearWidth)
        *pSize = (LinearWidth - 1) | ((LinearHeight - 1) << D3DSIZE_HEIGHT_SHIFT) | ((Pitch / D3DTEXTURE_PITCH_ALIGNMENT - 1) << D3DSIZE_PITCH_SHIFT);
    else
        *pSize = 0;
    return Bytes;
}
}
}
