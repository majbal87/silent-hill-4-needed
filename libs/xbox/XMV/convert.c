/* Puts a finished frame into the surface that the caller gave, in the pixel format of that surface: ShowPicture at the end is the entrance, called by
   XMVDecoder_GetNextFrame. There is one routine for each format: YUY2, and 32 bits with or without alpha (made from convert.inl). A surface of the
   game must have one of the three.
   The routines go block by block, because their MMX code always writes 16 by 16 pixels; a block that is cut off by Width or Height goes through a
   buffer. The names are ours. */
#include "decoder.h"
#include "yuy2_mmx.inl"

/* A whole frame. It consists of whole blocks; what lies right of Width and below Height is not written. pPoints: the surface, PitchPoints bytes for
   each line, 2 bytes for each pixel. */
void __stdcall ConvertToYUY2(DWORD BlocksPerRow, DWORD BlockRows, const BYTE *pY, const BYTE *pU, const BYTE *pV, DWORD Width, DWORD Height, BYTE *pPoints, int PitchPoints)
{
    DWORD PitchY = BlocksPerRow * 16;
    DWORD PitchUV = BlocksPerRow * 8;
    DWORD CutRight = PitchY - Width;
    DWORD CutBottom = BlockRows * 16 - Height;
    int NextRow = PitchPoints - BlocksPerRow * 32;
    BYTE Block[16 * 16 * 2];
    DWORD x, y, Columns, Lines;

    while (BlockRows) {
        BlockRows--;
        for (x = BlocksPerRow; x;) {
            x--;
            if ((!x && CutRight) || (!BlockRows && CutBottom)) {        /* only a part of this block is wanted */
                ConvertBlockToYUY2(pY, pU, pV, PitchY, PitchUV, Block, 32);

                Columns = 16;
                Lines = 16;
                if (!x)
                    Columns -= CutRight;
                if (!BlockRows)
                    Lines -= CutBottom;

                for (y = 0; y < Lines; y++)
                    memcpy(pPoints + y * PitchPoints, Block + y * 32, Columns * 2);

            } else {
                ConvertBlockToYUY2(pY, pU, pV, PitchY, PitchUV, pPoints, PitchPoints);
            }
            pY += 16;
            pU += 8;
            pV += 8;
            pPoints += 32;
        }
        pY += PitchY * 15;
        pU += PitchUV * 7;
        pV += PitchUV * 7;
        pPoints += PitchPoints * 15 + NextRow;
    }
    __asm emms
}

#define CONVERT_BLOCK ConvertBlockToX8R8G8B8
#define CONVERT_PICTURE ConvertToX8R8G8B8
#include "convert.inl"
#undef CONVERT_BLOCK
#undef CONVERT_PICTURE

#define WITH_ALPHA
#define CONVERT_BLOCK ConvertBlockToA8R8G8B8
#define CONVERT_PICTURE ConvertToA8R8G8B8
#include "convert.inl"

typedef struct { DWORD Format, Type, Usage, Size, MultiSampleType, Width, Height; } D3DSURFACE_DESC;
typedef struct { int Pitch; void *pBits; } D3DLOCKED_RECT;
long __stdcall D3DSurface_GetDesc(struct D3DSurface *pThis, D3DSURFACE_DESC *pDesc);
long __stdcall D3DSurface_LockRect(struct D3DSurface *pThis, D3DLOCKED_RECT *pLockedRect, const void *pRect, DWORD Flags);

#define D3DLOCK_TILED 0x40          /* give the address at which the processor sees the memory through its tile (D3D8/surface.h) */
#define D3DFMT_LIN_A8R8G8B8 0x12
#define D3DFMT_LIN_X8R8G8B8 0x1e
#define D3DFMT_YUY2 0x24            /* the last two names were seen in the reference, src/XDK/D3D/d3dfmt.h (libs/README.md) */

/* The newest frame (m_pOldY and the next two) into a surface. A surface of another format stays as it is, and nobody is told. It is not unlocked: the
   program has no function for that. */
void __stdcall ShowPicture(XMVDecoder *pDecoder, struct D3DSurface *pSurface)
{
    D3DSURFACE_DESC Desc;
    D3DLOCKED_RECT Locked;

    D3DSurface_GetDesc(pSurface, &Desc);
    D3DSurface_LockRect(pSurface, &Locked, 0, D3DLOCK_TILED);

    switch (Desc.Format) {
    case D3DFMT_YUY2:
        ConvertToYUY2(pDecoder->m_BlocksPerRow, pDecoder->m_BlockRows, pDecoder->m_pOldY, pDecoder->m_pOldU, pDecoder->m_pOldV, pDecoder->m_Width, pDecoder->m_Height, Locked.pBits, Locked.Pitch);
        break;
    case D3DFMT_LIN_X8R8G8B8:
        ConvertToX8R8G8B8(pDecoder->m_BlocksPerRow, pDecoder->m_BlockRows, pDecoder->m_pOldY, pDecoder->m_pOldU, pDecoder->m_pOldV, pDecoder->m_Width, pDecoder->m_Height, Locked.pBits, Locked.Pitch);
        break;
    case D3DFMT_LIN_A8R8G8B8:
        ConvertToA8R8G8B8(pDecoder->m_BlocksPerRow, pDecoder->m_BlockRows, pDecoder->m_pOldY, pDecoder->m_pOldU, pDecoder->m_pOldV, pDecoder->m_Width, pDecoder->m_Height, Locked.pBits, Locked.Pitch);
        break;
    }
}
