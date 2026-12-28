/* Smooths the edges between the squares of a finished frame (a deblocking filter), if the film says so (m_SmoothEdges); the films of the game do not.
   SmoothEdges is the entrance and goes over one plane after the other, row by row; the frame's own border is left alone. blocks.c calls it;
   otherkey.c has a filter of its own.
   The names are ours. The two routines that work on the pixels are in smooth_mmx.inl; the compiler must see them here, because it uses what it knows
   of them: SmoothAcross leaves edx alone. */
#include "xmv_mmx.h"
#include "smooth_mmx.inl"

/* The edges of one row of squares in a plane of chroma: the one between this row and the row above, and those between the squares. First: the row
   above has no edge above it, so its edges down the frame were left to this call. Last: this row goes down to the end of the frame. */
void __stdcall SmoothRowUV(BYTE *pRow, int Pitch, DWORD Quant, int Squares, BOOL First, BOOL Last)
{
    int Lines = 8;
    int Above = -4;
    BYTE *pDown, *pNext;
    int i;

    if (First) {
        Lines = 12;
        Above = -8;
    }
    if (Last)
        Lines += 4;
    pDown = pRow + Above * Pitch + 3;       /* the first edge down the frame is in front of pixel 8, and SmoothAlong wants the place five pixels to
                                               its left */

    SmoothAcross(pRow, Pitch, Quant, 4);
    pNext = pRow + 4;
    for (i = 0; i < Squares - 1; i++) {
        SmoothAcross(pNext, Pitch, Quant, 8);
        pNext += 8;
        SmoothAlong(pDown, Pitch, Quant, Lines);
        pDown += 8;
    }
    SmoothAcross(pNext, Pitch, Quant, 4);
}

/* The same for the luma: a row of blocks has two rows of squares. */
void __stdcall SmoothRowY(BYTE *pRow, int Pitch, DWORD Quant, int Blocks, BOOL First, BOOL Last)
{
    BYTE *pSecond = pRow + Pitch * 8;
    BYTE *pDown, *pNext;
    int Lines = 16;
    int i;

    if (Last)
        Lines = 20;

    SmoothAcross(pRow, Pitch, Quant, 4);
    pNext = pRow + 4;
    SmoothAcross(pSecond, Pitch, Quant, 4);
    pSecond += 4;
    pDown = pRow - Pitch * 4 + 3;
    for (i = 0; i < Blocks - 1; i++) {
        SmoothAcross(pNext, Pitch, Quant, 16);
        pNext += 16;
        SmoothAcross(pSecond, Pitch, Quant, 16);
        pSecond += 16;
        SmoothAlong(pDown, Pitch, Quant, Lines);
        SmoothAlong(pDown + 8, Pitch, Quant, Lines);
        pDown += 16;
    }
    SmoothAcross(pNext, Pitch, Quant, 12);
    SmoothAcross(pSecond, Pitch, Quant, 12);
}

/* Smooths all three planes in place. Quant: the quantiser of the frame, which is the limit of the filter: a coarser film has harder edges. */
void __stdcall SmoothEdges(BYTE *pY, BYTE *pU, BYTE *pV, DWORD Quant, int BlocksPerRow, int BlockRows)
{
    int PitchY = BlocksPerRow * 16;
    int PitchUV = BlocksPerRow * 8;
    BYTE *pRow;
    int i;
    int Lines = BlockRows * 16 - 16;        /* the length of the edge that the last call for the luma smooths */

    BlockRows--;
    Lines += 4;                             /* the program too takes 16 away and adds 4; in one line the compiler makes 12 of it. That a line stood
                                               between the two is our guess */
    /* the luma: the first row of blocks has only the edge in its middle, so the routine for one row of squares does it */
    SmoothRowUV(pY + BlocksPerRow * 128, PitchY, Quant, BlocksPerRow * 2, 1, 0);
    pRow = pY + PitchY * 16;
    for (i = 1; i < BlockRows; i++) {
        SmoothRowY(pRow, PitchY, Quant, BlocksPerRow, 0, 0);
        pRow += PitchY * 16;
    }
    SmoothRowY(pRow, PitchY, Quant, BlocksPerRow, 0, 1);
    SmoothAlong(pY + PitchY * 13 - 13, PitchY, Quant, Lines);       /* the last edge of each line, 8 pixels before the right border: SmoothRowY leaves
                                                                       it out. From line 12 on */

    /* the chroma */
    SmoothRowUV(pU + PitchUV * 8, PitchUV, Quant, BlocksPerRow, 1, 0);
    pRow = pU + PitchUV * 16;
    for (i = 2; i < BlockRows; i++) {
        SmoothRowUV(pRow, PitchUV, Quant, BlocksPerRow, 0, 0);
        pRow += PitchUV * 8;
    }
    SmoothRowUV(pRow, PitchUV, Quant, BlocksPerRow, 0, 1);

    SmoothRowUV(pV + PitchUV * 8, PitchUV, Quant, BlocksPerRow, 1, 0);
    pRow = pV + PitchUV * 16;
    for (i = 2; i < BlockRows; i++) {
        SmoothRowUV(pRow, PitchUV, Quant, BlocksPerRow, 0, 0);
        pRow += PitchUV * 8;
    }
    SmoothRowUV(pRow, PitchUV, Quant, BlocksPerRow, 0, 1);
}
