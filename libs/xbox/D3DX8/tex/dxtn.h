/* dxtn.h: blocks of 4 by 4 pixels as the graphics chip reads them (DXT1, DXT3, DXT5). Each function makes or reads one block; pColor is always 16
 * pixels, row by row. DXT1: 8 bytes, colours only, a pixel can be clear. DXT3: 16 bytes, first four bits of alpha for each pixel, then the colours as
 * in DXT1. DXT5: 16 bytes, first two alphas and three bits for each pixel that say where between them it lies, then the colours.
 * The name of the file is that of the PC kit's d3dx8.lib (dxtn.obj), but what stands in it is another program than the PC's: there a block is made
 * from colours of four floats, here from colours of four bytes. So the names of the functions and of all else are ours. */
#ifndef DXTN_H
#define DXTN_H

/* a colour as Direct3D's A8R8G8B8 has it in memory */
struct DXTCOLOR {
    BYTE b, g, r, a;

    DXTCOLOR() {}
    DXTCOLOR(BYTE bb, BYTE bg, BYTE br) { b = bb; g = bg; r = br; }
    DXTCOLOR(DWORD dw) { *(DWORD *) this = dw; }
};

/* the 8 bytes that all three kinds have for the colours */
struct DXTBLOCK {
    WORD  wColor[2];        /* the ends of a line of colours, 5, 6 and 5 bits */
    DWORD dwBits;           /* two bits for each pixel, the first pixel lowest: 0 the first end, 1 the second, 2 and 3 in between or clear
                               (DecodeColors) */
};

/* the 8 bytes of the colours alone. EncodeColors makes the pixels between the two keys clear; EncodeOpaque makes none clear */
void DecodeColors(const DXTBLOCK *pBlock, DXTCOLOR *pColor);
void EncodeColors(const DXTCOLOR *pColor, DXTBLOCK *pBlock, DXTCOLOR cKeyLow, DXTCOLOR cKeyHigh);
void EncodeOpaque(const DXTCOLOR *pColor, DXTBLOCK *pBlock);

void EncodeDXT1(DXTCOLOR *pColor, DXTBLOCK *pBlock);
void DecodeDXT1(const DXTBLOCK *pBlock, DXTCOLOR *pColor);
void EncodeDXT3(const DXTCOLOR *pColor, BYTE *pBlock);
void DecodeDXT3(const BYTE *pBlock, DXTCOLOR *pColor);
void EncodeDXT5(const DXTCOLOR *pColor, BYTE *pBlock);
void DecodeDXT5(const BYTE *pBlock, DXTCOLOR *pColor);

#endif
