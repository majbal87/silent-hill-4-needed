// XGraphics: brings an image from lines into the order of the graphics chip (XGSwizzleRect) and back (XGUnswizzleRect). The order is explained in
// swizzle.h. Both go the same way: a whole image without gaps goes through one of the six fast copies (SwizzleWhole1 ...). Of a rectangle the whole
// blocks go through the same loops, which stand in the two functions once more, and the edges around them by one pixel or two (SwizzleColumn1 ...,
// SwizzlePairs1 ...).
// A port needs none of the assembly: for every x and y, swizzled[SwizzleU(x) | SwizzleV(y)] = line[y][x] does the same.
// The __asm blocks were most likely hand-written in the original as well: MMX and SSE, which this compiler does not write by itself, with loops set
// on 16-byte lines and rows of nop. What is around them is C++.
// The names here are ours, but for XGIsSwizzledFormat, XGBytesPerPixelFromFormat, XGSwizzleRect, XGUnswizzleRect and the formats.
#include <string.h>
#include "swizzle.h"

// They stand in most of the loops of the original, 28 of them, once 34. Why is not known.
#define NOPS_4 __asm nop __asm nop __asm nop __asm nop
#define NOPS_28 NOPS_4 NOPS_4 NOPS_4 NOPS_4 NOPS_4 NOPS_4 NOPS_4
#define NOPS_6 NOPS_4 __asm nop __asm nop

// The masks of column and row for a flat image, worked out at once. The bits beyond the shorter side all belong to the longer one.
void __stdcall GetMasks(DWORD Width, DWORD Height, DWORD *pMaskU, DWORD *pMaskV)
{
    DWORD LogWidth = Log2(Width);
    DWORD LogHeight = Log2(Height);
    DWORD Shared = (1 << 2 * (LogWidth < LogHeight ? LogWidth : LogHeight)) - 1;
    DWORD Rest = ~Shared;
    DWORD MaskU = LogWidth > LogHeight ? Rest | 0x55555555 : Shared & 0x55555555;
    DWORD MaskV = LogWidth < LogHeight ? Rest | 0xaaaaaaaa : Shared & 0xaaaaaaaa;
    DWORD All = (1 << (LogWidth + LogHeight)) - 1;

    *pMaskU = All & MaskU;
    *pMaskV = All & MaskV;
}

// The six fast copies of a whole image whose lines have no gaps. The number is the bytes of a pixel.
// A block is a few lines high and goes over in one piece, because its pixels lie side by side in the swizzled image: first the four pixels of
// 2 by 2, then the next 2 by 2 ... So the lines are read a register at a time and dealt into each other. ebx and ecx hold column and row
// spread over their masks; taking away a step (the mask without the bits inside a block) carries them to the next block.
// Width and Height must be powers of two. For pixels of 2 and 4 bytes the swizzled image must stand on a 16-byte boundary, and on the way back
// (UnswizzleWhole2 and 4) the image in lines too: movaps and movntps want it.
// This one: 8 by 8 pixels of one byte at a time.
void __stdcall SwizzleWhole1(const void *pSource, void *pDest, DWORD Width, DWORD Height)
{
    DWORD MaskU, MaskV, StepU, StepV;

    GetMasks(Width, Height, &MaskU, &MaskV);
    StepU = MaskU & ~63;
    StepV = MaskV & ~127;

    __asm {
        mov esi, pSource
        mov edi, pDest
        mov edx, Width
        xor ebx, ebx            // the column, spread over MaskU
        xor ecx, ecx            // the row, spread over MaskV
        align 16
    NextBlock:
        movq mm0, [esi]
        movq mm1, [esi + edx]
        add esi, edx
        mov eax, ebx
        movq mm4, [esi + edx]
        movq mm5, [esi + 2*edx]
        or eax, ecx
        movq mm6, mm4
        movq mm2, mm0
        punpckhwd mm6, mm5
        lea esi, [esi + 4*edx]
        punpckhwd mm2, mm1
        punpcklwd mm4, mm5
        movq mm3, [esi]
        movq mm5, [esi + edx]
        movq mm7, [esi + 2*edx]
        sub esi, edx
        punpcklwd mm0, mm1
        movq mm1, [esi]
        movq [edi + eax], mm0
        movq [edi + eax + 8], mm4
        movq [edi + eax + 16], mm2
        movq [edi + eax + 24], mm6
        movq mm0, mm1
        movq mm4, mm5
        punpcklwd mm0, mm3
        punpcklwd mm4, mm7
        punpckhwd mm1, mm3
        punpckhwd mm5, mm7
        movq [edi + eax + 32], mm0
        movq [edi + eax + 40], mm4
        movq [edi + eax + 48], mm1
        movq [edi + eax + 56], mm5
        sub esi, edx
        sub esi, edx
        sub esi, edx
        sub esi, edx
        sub ebx, StepU
        NOPS_28
        add esi, 8
        and ebx, MaskU
        jnz NextBlock
        sub ecx, StepV
        lea esi, [esi + 8*edx]
        sub esi, edx
        and ecx, MaskV
        jnz NextBlock
        emms
    }
}

// The same for pixels of two bytes.
void __stdcall SwizzleWhole2(const void *pSource, void *pDest, DWORD Width, DWORD Height)
{
    DWORD MaskU, MaskV, StepU, StepV;

    GetMasks(Width, Height, &MaskU, &MaskV);
    StepU = MaskU & ~63;
    StepV = MaskV & ~127;

    __asm {
        mov esi, pSource
        mov edi, pDest
        mov edx, Width
        xor ebx, ebx            // the column, spread over MaskU
        xor ecx, ecx            // the row, spread over MaskV
        add edx, edx
        align 16
    NextBlock:
        movups xmm0, [esi]
        movups xmm1, [esi + edx]
        add esi, edx
        mov eax, ebx
        movups xmm4, [esi + edx]
        movups xmm5, [esi + 2*edx]
        or eax, ecx
        movaps xmm6, xmm4
        movaps xmm2, xmm0
        unpckhps xmm6, xmm5
        lea esi, [esi + 4*edx]
        unpckhps xmm2, xmm1
        unpcklps xmm4, xmm5
        movups xmm3, [esi]
        movups xmm5, [esi + edx]
        movups xmm7, [esi + 2*edx]
        sub esi, edx
        unpcklps xmm0, xmm1
        movups xmm1, [esi]
        movntps [edi + 2*eax], xmm0
        movntps [edi + 2*eax + 16], xmm4
        movntps [edi + 2*eax + 32], xmm2
        movntps [edi + 2*eax + 48], xmm6
        movaps xmm0, xmm1
        movaps xmm4, xmm5
        unpcklps xmm0, xmm3
        unpcklps xmm4, xmm7
        unpckhps xmm1, xmm3
        unpckhps xmm5, xmm7
        movntps [edi + 2*eax + 64], xmm0
        movntps [edi + 2*eax + 80], xmm4
        movntps [edi + 2*eax + 96], xmm1
        movntps [edi + 2*eax + 112], xmm5
        sub esi, edx
        sub esi, edx
        sub esi, edx
        sub esi, edx
        sub ebx, StepU
        NOPS_28
        add esi, 16
        and ebx, MaskU
        jnz NextBlock
        sub ecx, StepV
        lea esi, [esi + 8*edx]
        sub esi, edx
        and ecx, MaskV
        jnz NextBlock
    }
}

// Pixels of four bytes: 8 by 4 at a time.
void __stdcall SwizzleWhole4(const void *pSource, void *pDest, DWORD Width, DWORD Height)
{
    DWORD MaskU, MaskV, StepU, StepV;

    GetMasks(Width, Height, &MaskU, &MaskV);
    StepU = MaskU & ~63;
    StepV = MaskV & ~31;

    __asm {
        mov esi, pSource
        mov edi, pDest
        mov edx, Width
        xor ebx, ebx            // the column, spread over MaskU
        xor ecx, ecx            // the row, spread over MaskV
        shl edx, 2
        align 16
    NextBlock:
        mov eax, ebx
        movups xmm0, [esi]
        movups xmm4, [esi + 16]
        movups xmm2, [esi + edx]
        movups xmm6, [esi + edx + 16]
        movaps xmm1, xmm0
        movaps xmm5, xmm4
        lea esi, [esi + 2*edx]
        or eax, ecx
        movlhps xmm0, xmm2
        movhlps xmm2, xmm1
        movlhps xmm4, xmm6
        movhlps xmm6, xmm5
        movups xmm1, [esi]
        movups xmm5, [esi + 16]
        movups xmm3, [esi + edx]
        movups xmm7, [esi + edx + 16]
        movntps [edi + 4*eax], xmm0
        movntps [edi + 4*eax + 16], xmm2
        movntps [edi + 4*eax + 64], xmm4
        movntps [edi + 4*eax + 80], xmm6
        movaps xmm0, xmm1
        movaps xmm4, xmm5
        movlhps xmm1, xmm3
        movhlps xmm3, xmm0
        movlhps xmm5, xmm7
        movhlps xmm7, xmm4
        movntps [edi + 4*eax + 32], xmm1
        movntps [edi + 4*eax + 48], xmm3
        movntps [edi + 4*eax + 96], xmm5
        movntps [edi + 4*eax + 112], xmm7
        sub esi, edx
        sub esi, edx
        NOPS_28
        sub ebx, StepU
        add esi, 32
        and ebx, MaskU
        jnz NextBlock
        sub ecx, StepV
        lea esi, [esi + 4*edx]
        sub esi, edx
        and ecx, MaskV
        jnz NextBlock
    }
}

// And back into lines: 16 by 4 pixels of one byte at a time.
void __stdcall UnswizzleWhole1(const void *pSource, void *pDest, DWORD Width, DWORD Height)
{
    DWORD MaskU, MaskV, StepU, StepV;

    GetMasks(Width, Height, &MaskU, &MaskV);
    StepU = MaskU & ~255;
    StepV = MaskV & ~31;

    __asm {
        mov esi, pSource
        mov edi, pDest
        mov edx, Width
        xor ebx, ebx            // the column, spread over MaskU
        xor ecx, ecx            // the row, spread over MaskV
    NextBlock:
        mov eax, ebx
        sub ebx, StepU
        or eax, ecx
        pshufw mm0, [esi + eax], 0xd8
        pshufw mm2, [esi + eax + 64], 0xd8
        pshufw mm4, [esi + eax + 16], 0xd8
        pshufw mm6, [esi + eax + 80], 0xd8
        movq mm1, mm0
        movq mm3, mm2
        punpckldq mm0, mm4
        punpckhdq mm1, mm4
        punpckldq mm2, mm6
        punpckhdq mm3, mm6
        movq [edi], mm0
        movq [edi + 8], mm2
        movq [edi + edx], mm1
        movq [edi + edx + 8], mm3
        add edi, edx
        pshufw mm4, [esi + eax + 8], 0xd8
        pshufw mm5, [esi + eax + 72], 0xd8
        pshufw mm6, [esi + eax + 24], 0xd8
        pshufw mm7, [esi + eax + 88], 0xd8
        movq mm0, mm4
        movq mm1, mm5
        punpckldq mm0, mm6
        punpckhdq mm4, mm6
        punpckldq mm1, mm7
        punpckhdq mm5, mm7
        movq [edi + edx], mm0
        movq [edi + edx + 8], mm1
        movq [edi + 2*edx], mm4
        movq [edi + 2*edx + 8], mm5
        sub edi, edx
        add edi, 16
        and ebx, MaskU
        jnz NextBlock
        sub ecx, StepV
        lea edi, [edi + 4*edx]
        sub edi, edx
        and ecx, MaskV
        jnz NextBlock
        emms
    }
}

// Pixels of two bytes, 16 by 4.
void __stdcall UnswizzleWhole2(const void *pSource, void *pDest, DWORD Width, DWORD Height)
{
    DWORD MaskU, MaskV, StepU, StepV;

    GetMasks(Width, Height, &MaskU, &MaskV);
    StepU = MaskU & ~255;
    StepV = MaskV & ~31;

    __asm {
        mov esi, pSource
        mov edi, pDest
        mov edx, Width
        xor ebx, ebx            // the column, spread over MaskU
        xor ecx, ecx            // the row, spread over MaskV
        add edx, edx
        align 16
    NextBlock:
        mov eax, ebx
        sub ebx, StepU
        or eax, ecx
        movaps xmm0, [esi + 2*eax]
        movaps xmm4, [esi + 2*eax + 32]
        movaps xmm2, [esi + 2*eax + 128]
        movaps xmm6, [esi + 2*eax + 160]
        movaps xmm1, xmm0
        movaps xmm3, xmm2
        shufps xmm0, xmm4, 0x88
        shufps xmm1, xmm4, 0xdd
        shufps xmm2, xmm6, 0x88
        shufps xmm3, xmm6, 0xdd
        movaps xmm4, [esi + 2*eax + 16]
        movaps xmm6, [esi + 2*eax + 48]
        movaps xmm5, [esi + 2*eax + 144]
        movaps xmm7, [esi + 2*eax + 176]
        movntps [edi], xmm0
        movntps [edi + 16], xmm2
        movntps [edi + edx], xmm1
        movntps [edi + edx + 16], xmm3
        add edi, edx
        movaps xmm0, xmm4
        movaps xmm1, xmm5
        shufps xmm0, xmm6, 0x88
        shufps xmm4, xmm6, 0xdd
        shufps xmm1, xmm7, 0x88
        shufps xmm5, xmm7, 0xdd
        movntps [edi + edx], xmm0
        movntps [edi + edx + 16], xmm1
        movntps [edi + 2*edx], xmm4
        movntps [edi + 2*edx + 16], xmm5
        NOPS_28
        NOPS_6
        sub edi, edx
        add edi, 32
        and ebx, MaskU
        jnz NextBlock
        sub ecx, StepV
        lea edi, [edi + 4*edx]
        sub edi, edx
        and ecx, MaskV
        jnz NextBlock
    }
}

// Pixels of four bytes, 8 by 4.
void __stdcall UnswizzleWhole4(const void *pSource, void *pDest, DWORD Width, DWORD Height)
{
    DWORD MaskU, MaskV, StepU, StepV;

    GetMasks(Width, Height, &MaskU, &MaskV);
    StepU = MaskU & ~63;
    StepV = MaskV & ~31;

    __asm {
        mov esi, pSource
        mov edi, pDest
        mov edx, Width
        xor ebx, ebx            // the column, spread over MaskU
        xor ecx, ecx            // the row, spread over MaskV
        shl edx, 2
    NextBlock:
        mov eax, ebx
        or eax, ecx
        sub ebx, StepU
        movaps xmm0, [esi + 4*eax]
        movaps xmm2, [esi + 4*eax + 16]
        movaps xmm4, [esi + 4*eax + 64]
        movaps xmm6, [esi + 4*eax + 80]
        movaps xmm1, xmm0
        movaps xmm5, xmm4
        movlhps xmm0, xmm2
        movhlps xmm2, xmm1
        movlhps xmm4, xmm6
        movhlps xmm6, xmm5
        movaps xmm1, [esi + 4*eax + 32]
        movaps xmm3, [esi + 4*eax + 48]
        movaps xmm5, [esi + 4*eax + 96]
        movaps xmm7, [esi + 4*eax + 112]
        movntps [edi], xmm0
        movntps [edi + 16], xmm4
        movntps [edi + edx], xmm2
        movntps [edi + edx + 16], xmm6
        add edi, edx
        movaps xmm0, xmm1
        movaps xmm4, xmm5
        movlhps xmm1, xmm3
        movhlps xmm3, xmm0
        movlhps xmm5, xmm7
        movhlps xmm7, xmm4
        movntps [edi + edx], xmm1
        movntps [edi + edx + 16], xmm5
        movntps [edi + 2*edx], xmm3
        movntps [edi + 2*edx + 16], xmm7
        sub edi, edx
        NOPS_28
        add edi, 32
        and ebx, MaskU
        jnz NextBlock
        sub ecx, StepV
        lea edi, [edi + 4*edx]
        sub edi, edx
        and ecx, MaskV
        jnz NextBlock
    }
}

// The image formats of the graphics chip (D3DFORMAT). LIN: line after line, the others with swizzled bits of column and row.
enum D3DFORMAT {
    D3DFMT_L8 = 0x00, D3DFMT_AL8 = 0x01, D3DFMT_A1R5G5B5 = 0x02, D3DFMT_X1R5G5B5 = 0x03, D3DFMT_A4R4G4B4 = 0x04, D3DFMT_R5G6B5 = 0x05,
    D3DFMT_A8R8G8B8 = 0x06, D3DFMT_X8R8G8B8 = 0x07, D3DFMT_P8 = 0x0b, D3DFMT_DXT2 = 0x0e, D3DFMT_DXT4 = 0x0f, D3DFMT_LIN_A1R5G5B5 = 0x10,
    D3DFMT_LIN_R5G6B5 = 0x11, D3DFMT_LIN_A8R8G8B8 = 0x12, D3DFMT_LIN_L8 = 0x13, D3DFMT_LIN_R8B8 = 0x16, D3DFMT_LIN_G8B8 = 0x17, D3DFMT_A8 = 0x19,
    D3DFMT_A8L8 = 0x1a, D3DFMT_LIN_AL8 = 0x1b, D3DFMT_LIN_X1R5G5B5 = 0x1c, D3DFMT_LIN_A4R4G4B4 = 0x1d, D3DFMT_LIN_X8R8G8B8 = 0x1e,
    D3DFMT_LIN_A8 = 0x1f, D3DFMT_LIN_A8L8 = 0x20, D3DFMT_YUY2 = 0x24, D3DFMT_UYVY = 0x25, D3DFMT_R6G5B5 = 0x27, D3DFMT_G8B8 = 0x28,
    D3DFMT_R8B8 = 0x29, D3DFMT_D24S8 = 0x2a, D3DFMT_F24S8 = 0x2b, D3DFMT_D16 = 0x2c, D3DFMT_F16 = 0x2d, D3DFMT_LIN_D24S8 = 0x2e,
    D3DFMT_LIN_F24S8 = 0x2f, D3DFMT_LIN_D16 = 0x30, D3DFMT_LIN_F16 = 0x31, D3DFMT_L16 = 0x32, D3DFMT_V16U16 = 0x33, D3DFMT_LIN_L16 = 0x35,
    D3DFMT_LIN_R6G5B5 = 0x37, D3DFMT_R5G5B5A1 = 0x38, D3DFMT_R4G4B4A4 = 0x39, D3DFMT_A8B8G8R8 = 0x3a, D3DFMT_B8G8R8A8 = 0x3b,
    D3DFMT_R8G8B8A8 = 0x3c, D3DFMT_LIN_R5G5B5A1 = 0x3d, D3DFMT_LIN_R4G4B4A4 = 0x3e, D3DFMT_LIN_A8B8G8R8 = 0x3f, D3DFMT_LIN_B8G8R8A8 = 0x40,
    D3DFMT_LIN_R8G8B8A8 = 0x41
};

// Returns 1 if an image of this format is kept in the swizzled order, 0 if line after line or in blocks (DXT).
extern "C" int __stdcall XGIsSwizzledFormat(D3DFORMAT Format)
{
    switch (Format) {
    case D3DFMT_L8: case D3DFMT_AL8: case D3DFMT_A1R5G5B5: case D3DFMT_X1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_R5G6B5: case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8:
    case D3DFMT_P8: case D3DFMT_A8: case D3DFMT_A8L8:
    case D3DFMT_R6G5B5: case D3DFMT_G8B8: case D3DFMT_R8B8: case D3DFMT_D24S8: case D3DFMT_F24S8: case D3DFMT_D16: case D3DFMT_F16:
    case D3DFMT_L16: case D3DFMT_V16U16:
    case D3DFMT_R5G5B5A1: case D3DFMT_R4G4B4A4: case D3DFMT_A8B8G8R8: case D3DFMT_B8G8R8A8: case D3DFMT_R8G8B8A8:
        return 1;
    }
    return 0;
}

// How many bytes one pixel takes. YUY2 and UYVY keep two pixels in four bytes; the original counts four for them. 0: not known, also for DXT1,
// where a pixel has half a byte.
extern "C" DWORD __stdcall XGBytesPerPixelFromFormat(DWORD Format)
{
    switch (Format) {
    case D3DFMT_A8R8G8B8: case D3DFMT_X8R8G8B8: case D3DFMT_A8B8G8R8: case D3DFMT_B8G8R8A8: case D3DFMT_R8G8B8A8:
    case D3DFMT_LIN_A8R8G8B8: case D3DFMT_LIN_X8R8G8B8: case D3DFMT_LIN_A8B8G8R8: case D3DFMT_LIN_B8G8R8A8: case D3DFMT_LIN_R8G8B8A8:
    case D3DFMT_D24S8: case D3DFMT_F24S8: case D3DFMT_LIN_D24S8: case D3DFMT_LIN_F24S8:
    case D3DFMT_V16U16: case D3DFMT_YUY2: case D3DFMT_UYVY:
        return 4;
    case D3DFMT_R5G6B5: case D3DFMT_R6G5B5: case D3DFMT_X1R5G5B5: case D3DFMT_A1R5G5B5: case D3DFMT_A4R4G4B4: case D3DFMT_R4G4B4A4: case D3DFMT_R5G5B5A1:
    case D3DFMT_LIN_R5G6B5: case D3DFMT_LIN_R6G5B5: case D3DFMT_LIN_X1R5G5B5: case D3DFMT_LIN_A1R5G5B5: case D3DFMT_LIN_A4R4G4B4: case D3DFMT_LIN_R4G4B4A4: case D3DFMT_LIN_R5G5B5A1:
    case D3DFMT_R8B8: case D3DFMT_G8B8: case D3DFMT_A8L8: case D3DFMT_L16: case D3DFMT_LIN_R8B8: case D3DFMT_LIN_G8B8: case D3DFMT_LIN_A8L8: case D3DFMT_LIN_L16:
    case D3DFMT_D16: case D3DFMT_F16: case D3DFMT_LIN_D16: case D3DFMT_LIN_F16:
        return 2;
    case D3DFMT_L8: case D3DFMT_AL8: case D3DFMT_A8: case D3DFMT_P8: case D3DFMT_LIN_L8: case D3DFMT_LIN_AL8: case D3DFMT_LIN_A8:
    case D3DFMT_DXT2: case D3DFMT_DXT4:
        return 1;
    }
    return 0;
}

// The slow copies, for the edges that do not fill a block. Column: one pixel in each line. Pairs: two pixels side by side at once, for an even place
// and width; two such pixels stand side by side in the swizzled image too, so the lowest bit of the masks is left out meanwhile. The Unswizzle ones
// go the other way. The number is the bytes of a pixel.
void __stdcall SwizzleColumn4(SwizzleJob *p)
{
    DWORD u = p->Swizzle.SwizzleU(p->DestX + p->BlockX);
    p->Swizzle.m_v = p->Swizzle.SwizzleV(p->DestY + p->BlockY);
    p->Swizzle.m_u = 0;

    BYTE *pLine = p->pSource + (p->SourceY + p->BlockY) * p->Pitch + (p->SourceX + p->BlockX) * sizeof(DWORD);
    DWORD *pMixed = (DWORD *)p->pDest + u;

    for (DWORD y = p->BlockHeight; y; y--) {
        pMixed[p->Swizzle.m_v] = *(DWORD *)pLine;
        p->Swizzle.IncV();
        pLine += p->Pitch;
    }
}

void __stdcall UnswizzleColumn4(SwizzleJob *p)
{
    DWORD u = p->Swizzle.SwizzleU(p->SourceX + p->BlockX);
    p->Swizzle.m_v = p->Swizzle.SwizzleV(p->SourceY + p->BlockY);
    p->Swizzle.m_u = 0;

    DWORD *pMixed = (DWORD *)p->pSource + u;
    BYTE *pLine = p->pDest + (p->DestY + p->BlockY) * p->Pitch + (p->DestX + p->BlockX) * sizeof(DWORD);

    for (DWORD y = p->BlockHeight; y; y--) {
        *(DWORD *)pLine = pMixed[p->Swizzle.m_v];
        p->Swizzle.IncV();
        pLine += p->Pitch;
    }
}

void __stdcall SwizzlePairs2(SwizzleJob *p)
{
    p->SavedMaskU = p->Swizzle.m_MaskU;
    p->SavedMaskV = p->Swizzle.m_MaskV;

    DWORD u = p->Swizzle.SwizzleU(p->DestX + p->BlockX);
    DWORD v = p->Swizzle.SwizzleV(p->DestY + p->BlockY);
    p->Swizzle.m_MaskU >>= 1;
    p->Swizzle.m_MaskV >>= 1;

    DWORD Gap = p->Pitch - p->BlockWidth * 2;
    DWORD *pLine = (DWORD *)(p->pSource + (p->SourceY + p->BlockY) * p->Pitch + (p->SourceX + p->BlockX) * 2);
    DWORD *pMixed = (DWORD *)p->pDest;
    u >>= 1;
    p->Swizzle.m_v = v >> 1;

    for (DWORD y = p->BlockHeight; y; y--) {
        p->Swizzle.m_u = u;
        for (int x = p->BlockWidth >> 1; x; x--) {
            pMixed[p->Swizzle.Place()] = *pLine++;
            p->Swizzle.IncU();
        }
        p->Swizzle.IncV();
        pLine = (DWORD *)((BYTE *)pLine + Gap);
    }
    p->Swizzle.m_MaskU = p->SavedMaskU;
    p->Swizzle.m_MaskV = p->SavedMaskV;
}

void __stdcall UnswizzlePairs2(SwizzleJob *p)
{
    p->SavedMaskU = p->Swizzle.m_MaskU;
    p->SavedMaskV = p->Swizzle.m_MaskV;

    DWORD u = p->Swizzle.SwizzleU(p->SourceX + p->BlockX);
    DWORD v = p->Swizzle.SwizzleV(p->SourceY + p->BlockY);
    p->Swizzle.m_MaskU >>= 1;
    p->Swizzle.m_MaskV >>= 1;

    DWORD Gap = p->Pitch - p->BlockWidth * 2;
    DWORD *pMixed = (DWORD *)p->pSource;
    DWORD *pLine = (DWORD *)(p->pDest + (p->DestY + p->BlockY) * p->Pitch + (p->DestX + p->BlockX) * 2);
    u >>= 1;
    p->Swizzle.m_v = v >> 1;

    for (DWORD y = p->BlockHeight; y; y--) {
        p->Swizzle.m_u = u;
        for (int x = p->BlockWidth >> 1; x; x--) {
            *pLine++ = pMixed[p->Swizzle.Place()];
            p->Swizzle.IncU();
        }
        p->Swizzle.IncV();
        pLine = (DWORD *)((BYTE *)pLine + Gap);
    }
    p->Swizzle.m_MaskU = p->SavedMaskU;
    p->Swizzle.m_MaskV = p->SavedMaskV;
}

void __stdcall SwizzleColumn2(SwizzleJob *p)
{
    DWORD u = p->Swizzle.SwizzleU(p->DestX + p->BlockX);
    p->Swizzle.m_v = p->Swizzle.SwizzleV(p->DestY + p->BlockY);
    p->Swizzle.m_u = 0;

    BYTE *pLine = p->pSource + (p->SourceY + p->BlockY) * p->Pitch + (p->SourceX + p->BlockX) * sizeof(WORD);
    WORD *pMixed = (WORD *)p->pDest + u;

    for (DWORD y = p->BlockHeight; y; y--) {
        pMixed[p->Swizzle.m_v] = *(WORD *)pLine;
        p->Swizzle.IncV();
        pLine += p->Pitch;
    }
}

void __stdcall UnswizzleColumn2(SwizzleJob *p)
{
    DWORD u = p->Swizzle.SwizzleU(p->SourceX + p->BlockX);
    p->Swizzle.m_v = p->Swizzle.SwizzleV(p->SourceY + p->BlockY);
    p->Swizzle.m_u = 0;

    WORD *pMixed = (WORD *)p->pSource + u;
    BYTE *pLine = p->pDest + (p->DestY + p->BlockY) * p->Pitch + (p->DestX + p->BlockX) * sizeof(WORD);

    for (DWORD y = p->BlockHeight; y; y--) {
        *(WORD *)pLine = pMixed[p->Swizzle.m_v];
        p->Swizzle.IncV();
        pLine += p->Pitch;
    }
}

void __stdcall SwizzlePairs1(SwizzleJob *p)
{
    p->SavedMaskU = p->Swizzle.m_MaskU;
    p->SavedMaskV = p->Swizzle.m_MaskV;

    DWORD u = p->Swizzle.SwizzleU(p->DestX + p->BlockX);
    DWORD v = p->Swizzle.SwizzleV(p->DestY + p->BlockY);
    p->Swizzle.m_MaskU >>= 1;
    p->Swizzle.m_MaskV >>= 1;

    DWORD Gap = p->Pitch - p->BlockWidth * 1;
    WORD *pLine = (WORD *)(p->pSource + (p->SourceY + p->BlockY) * p->Pitch + (p->SourceX + p->BlockX) * 1);
    WORD *pMixed = (WORD *)p->pDest;
    u >>= 1;
    p->Swizzle.m_v = v >> 1;

    for (DWORD y = p->BlockHeight; y; y--) {
        p->Swizzle.m_u = u;
        for (int x = p->BlockWidth >> 1; x; x--) {
            pMixed[p->Swizzle.Place()] = *pLine++;
            p->Swizzle.IncU();
        }
        p->Swizzle.IncV();
        pLine = (WORD *)((BYTE *)pLine + Gap);
    }
    p->Swizzle.m_MaskU = p->SavedMaskU;
    p->Swizzle.m_MaskV = p->SavedMaskV;
}

void __stdcall UnswizzlePairs1(SwizzleJob *p)
{
    p->SavedMaskU = p->Swizzle.m_MaskU;
    p->SavedMaskV = p->Swizzle.m_MaskV;

    DWORD u = p->Swizzle.SwizzleU(p->SourceX + p->BlockX);
    DWORD v = p->Swizzle.SwizzleV(p->SourceY + p->BlockY);
    p->Swizzle.m_MaskU >>= 1;
    p->Swizzle.m_MaskV >>= 1;

    DWORD Gap = p->Pitch - p->BlockWidth * 1;
    WORD *pMixed = (WORD *)p->pSource;
    WORD *pLine = (WORD *)(p->pDest + (p->DestY + p->BlockY) * p->Pitch + (p->DestX + p->BlockX) * 1);
    u >>= 1;
    p->Swizzle.m_v = v >> 1;

    for (DWORD y = p->BlockHeight; y; y--) {
        p->Swizzle.m_u = u;
        for (int x = p->BlockWidth >> 1; x; x--) {
            *pLine++ = pMixed[p->Swizzle.Place()];
            p->Swizzle.IncU();
        }
        p->Swizzle.IncV();
        pLine = (WORD *)((BYTE *)pLine + Gap);
    }
    p->Swizzle.m_MaskU = p->SavedMaskU;
    p->Swizzle.m_MaskV = p->SavedMaskV;
}

void __stdcall SwizzleColumn1(SwizzleJob *p)
{
    DWORD u = p->Swizzle.SwizzleU(p->DestX + p->BlockX);
    p->Swizzle.m_v = p->Swizzle.SwizzleV(p->DestY + p->BlockY);
    p->Swizzle.m_u = 0;

    BYTE *pLine = p->pSource + (p->SourceY + p->BlockY) * p->Pitch + (p->SourceX + p->BlockX) * sizeof(BYTE);
    BYTE *pMixed = (BYTE *)p->pDest + u;

    for (DWORD y = p->BlockHeight; y; y--) {
        pMixed[p->Swizzle.m_v] = *(BYTE *)pLine;
        p->Swizzle.IncV();
        pLine += p->Pitch;
    }
}

void __stdcall UnswizzleColumn1(SwizzleJob *p)
{
    DWORD u = p->Swizzle.SwizzleU(p->SourceX + p->BlockX);
    p->Swizzle.m_v = p->Swizzle.SwizzleV(p->SourceY + p->BlockY);
    p->Swizzle.m_u = 0;

    BYTE *pMixed = (BYTE *)p->pSource + u;
    BYTE *pLine = p->pDest + (p->DestY + p->BlockY) * p->Pitch + (p->DestX + p->BlockX) * sizeof(BYTE);

    for (DWORD y = p->BlockHeight; y; y--) {
        *(BYTE *)pLine = pMixed[p->Swizzle.m_v];
        p->Swizzle.IncV();
        pLine += p->Pitch;
    }
}

struct TwoPoints4 { DWORD a, b; };

void __stdcall SwizzlePairs4(SwizzleJob *p)
{
    p->SavedMaskU = p->Swizzle.m_MaskU;
    p->SavedMaskV = p->Swizzle.m_MaskV;

    DWORD u = p->Swizzle.SwizzleU(p->DestX + p->BlockX);
    DWORD v = p->Swizzle.SwizzleV(p->DestY + p->BlockY);
    p->Swizzle.m_MaskU >>= 1;
    p->Swizzle.m_MaskV >>= 1;

    DWORD Gap = p->Pitch - p->BlockWidth * 4;
    TwoPoints4 *pLine = (TwoPoints4 *)(p->pSource + (p->SourceY + p->BlockY) * p->Pitch + (p->SourceX + p->BlockX) * 4);
    TwoPoints4 *pMixed = (TwoPoints4 *)p->pDest;
    u >>= 1;
    p->Swizzle.m_v = v >> 1;

    for (DWORD y = p->BlockHeight; y; y--) {
        p->Swizzle.m_u = u;
        for (int x = p->BlockWidth >> 1; x; x--) {
            pMixed[p->Swizzle.Place()] = *pLine++;
            p->Swizzle.IncU();
        }
        p->Swizzle.IncV();
        pLine = (TwoPoints4 *)((BYTE *)pLine + Gap);
    }
    p->Swizzle.m_MaskU = p->SavedMaskU;
    p->Swizzle.m_MaskV = p->SavedMaskV;
}

void __stdcall UnswizzlePairs4(SwizzleJob *p)
{
    p->SavedMaskU = p->Swizzle.m_MaskU;
    p->SavedMaskV = p->Swizzle.m_MaskV;

    DWORD u = p->Swizzle.SwizzleU(p->SourceX + p->BlockX);
    DWORD v = p->Swizzle.SwizzleV(p->SourceY + p->BlockY);
    p->Swizzle.m_MaskU >>= 1;
    p->Swizzle.m_MaskV >>= 1;

    DWORD Gap = p->Pitch - p->BlockWidth * 4;
    TwoPoints4 *pMixed = (TwoPoints4 *)p->pSource;
    TwoPoints4 *pLine = (TwoPoints4 *)(p->pDest + (p->DestY + p->BlockY) * p->Pitch + (p->DestX + p->BlockX) * 4);
    u >>= 1;
    p->Swizzle.m_v = v >> 1;

    for (DWORD y = p->BlockHeight; y; y--) {
        p->Swizzle.m_u = u;
        for (int x = p->BlockWidth >> 1; x; x--) {
            *pLine++ = pMixed[p->Swizzle.Place()];
            p->Swizzle.IncU();
        }
        p->Swizzle.IncV();
        pLine = (TwoPoints4 *)((BYTE *)pLine + Gap);
    }
    p->Swizzle.m_MaskU = p->SavedMaskU;
    p->Swizzle.m_MaskV = p->SavedMaskV;
}

// The right one of the three for the bytes of a pixel. In the original these questions stand out in full at every place.
__forceinline void SwizzleColumn(SwizzleJob *p)
{
    if (p->BytesPerPixel == 4)
        SwizzleColumn4(p);
    else if (p->BytesPerPixel == 2)
        SwizzleColumn2(p);
    else
        SwizzleColumn1(p);
}

__forceinline void SwizzlePairs(SwizzleJob *p)
{
    if (p->BytesPerPixel == 4)
        SwizzlePairs4(p);
    else if (p->BytesPerPixel == 2)
        SwizzlePairs2(p);
    else
        SwizzlePairs1(p);
}

__forceinline void UnswizzleColumn(SwizzleJob *p)
{
    if (p->BytesPerPixel == 4)
        UnswizzleColumn4(p);
    else if (p->BytesPerPixel == 2)
        UnswizzleColumn2(p);
    else
        UnswizzleColumn1(p);
}

__forceinline void UnswizzlePairs(SwizzleJob *p)
{
    if (p->BytesPerPixel == 4)
        UnswizzlePairs4(p);
    else if (p->BytesPerPixel == 2)
        UnswizzlePairs2(p);
    else
        UnswizzlePairs1(p);
}

// From lines into the swizzled order. pRect: the part of the source, pPoint: where it goes, both may be missing. Pitch 0: lines without gaps.
// Width and Height are those of the whole swizzled image, powers of two.
// BUG (original): inside a block of 8 by 8 (or 8 by 4) the loops step from line to line by Width and not by Pitch. So a rectangle comes out right
// only if the lines have no gaps and are as wide as the texture, or if it is too small for a whole block. The same in XGUnswizzleRect.
// It does not show in this program: its callers (sf_message.c, specularmapping.c, D3DX8/tex/d3dx8tex.cpp) pass 0 or the pitch of a swizzled surface,
// which has no gaps.
extern "C" void __stdcall XGSwizzleRect(const void *pSource, DWORD Pitch, const RECT *pRect, void *pDest, DWORD Width, DWORD Height, const POINT *pPoint, DWORD BytesPerPixel)
{
    // For pixels of 1, 2 and 4 bytes: the smallest image that the fast copies take, and the size of their blocks less one.
    DWORD MinWidth[3] = { 16, 16, 8 };
    DWORD MinHeight[3] = { 8, 8, 8 };
    DWORD BlockU[3] = { 7, 7, 7 };
    DWORD BlockV[3] = { 7, 7, 3 };

    // So narrow or low that both orders are the same. pRect, pPoint and Pitch are left aside here.
    if (Width <= 2 || Height <= 1) {
        memcpy(pDest, pSource, Width * Height * BytesPerPixel);
        return;
    }

    // The whole image, without gaps between the lines.
    if (!pRect && !pPoint && !Pitch) {
        if (BytesPerPixel == 4) {
            if (Width >= 8 && Height >= 8) {
                SwizzleWhole4(pSource, pDest, Width, Height);
                return;
            }
        } else if (BytesPerPixel == 2) {
            if (Width >= 16 && Height >= 8) {
                SwizzleWhole2(pSource, pDest, Width, Height);
                return;
            }
        } else {
            if (Width >= 16 && Height >= 8) {
                SwizzleWhole1(pSource, pDest, Width, Height);
                return;
            }
        }
    }

    SwizzleJob Job;

    Job.BytesPerPixel = BytesPerPixel;
    Job.TextureHeight = Height;
    Job.TextureWidth = Width;
    if (!pPoint) {
        Job.DestX = 0;
        Job.DestY = 0;
    } else {
        Job.DestX = pPoint->x;
        Job.DestY = pPoint->y;
    }
    Job.pDest = (BYTE *)pDest;
    Job.pSource = (BYTE *)pSource;
    if (!pRect) {
        Job.Height = Height;
        Job.Width = Width;
        Job.SourceX = 0;
        Job.SourceY = 0;
    } else {
        Job.Height = pRect->bottom - pRect->top;
        Job.Width = pRect->right - pRect->left;
        Job.SourceX = pRect->left;
        Job.SourceY = pRect->top;
    }
    Job.Pitch = Pitch ? Pitch : Width * BytesPerPixel;
    Job.Swizzle.Init(Width, Height, 0);
    Job.SavedMaskU = Job.Swizzle.m_MaskU;
    Job.SavedMaskV = Job.Swizzle.m_MaskV;
    if (!Job.Height || !Job.Width)
        return;

    DWORD Kind = BytesPerPixel >> 1;
    DWORD MaskU = BlockU[Kind];
    DWORD MaskV = BlockV[Kind];

    // An odd column at the left and at the right, so that the rest can go by pairs.
    if (Job.DestX & 1) {
        Job.BlockX = 0;
        Job.BlockY = 0;
        Job.BlockWidth = 1;
        Job.BlockHeight = Job.Height;
        SwizzleColumn(&Job);
        Job.SourceX++;
        Job.DestX++;
        Job.Width--;
        if (!Job.Width)
            return;
    }
    if (Job.Width & 1) {
        Job.Width--;
        Job.BlockX = Job.Width;
        Job.BlockY = 0;
        Job.BlockWidth = 1;
        Job.BlockHeight = Job.Height;
        SwizzleColumn(&Job);
        if (!Job.Width)
            return;
    }

    // Is there at least one whole block inside?
    if (((Job.DestX + MaskU) & ~MaskU) < ((Job.DestX + Job.Width) & ~MaskU)
        && ((Job.DestY + MaskV) & ~MaskV) < ((Job.DestY + Job.Height) & ~MaskV)
        && Job.TextureWidth >= MinWidth[Kind] && Job.TextureHeight >= MinHeight[Kind]) {
        // What stands over the blocks: above, below, left, right.
        if (Job.DestY & MaskV) {
            DWORD Edge = (0 - Job.DestY) & MaskV;
            Job.BlockX = 0;
            Job.BlockY = 0;
            Job.BlockWidth = Job.Width;
            Job.BlockHeight = Edge;
            SwizzlePairs(&Job);
            Job.SourceY += Edge;
            Job.DestY += Edge;
            Job.Height -= Edge;
        }
        if (Job.Height & MaskV) {
            DWORD Edge = Job.Height & MaskV;
            Job.Height -= Edge;
            Job.BlockX = 0;
            Job.BlockY = Job.Height;
            Job.BlockWidth = Job.Width;
            Job.BlockHeight = Edge;
            SwizzlePairs(&Job);
        }
        if (Job.DestX & MaskU) {
            DWORD Edge = (0 - Job.DestX) & MaskU;
            Job.BlockX = 0;
            Job.BlockY = 0;
            Job.BlockWidth = Edge;
            Job.BlockHeight = Job.Height;
            SwizzlePairs(&Job);
            Job.SourceX += Edge;
            Job.DestX += Edge;
            Job.Width -= Edge;
        }
        if (Job.Width & MaskU) {
            DWORD Edge = Job.Width & MaskU;
            Job.Width -= Edge;
            Job.BlockX = Job.Width;
            Job.BlockY = 0;
            Job.BlockWidth = Edge;
            Job.BlockHeight = Job.Height;
            SwizzlePairs(&Job);
        }

        // The blocks themselves: the loops of the six fast copies. edx, the step from line to line inside a block, comes from the width of the whole
        // image and not from Pitch (the BUG above); Pitch counts only from one row of blocks to the next. pLine: where the row of blocks began. The
        // loops count Job.Width and Job.Height down, now in blocks.
        if (Job.BytesPerPixel == 4) {
            DWORD StepU = Job.Swizzle.m_MaskU & ~63;
            DWORD StepV = Job.Swizzle.m_MaskV & ~31;
            DWORD u = Job.Swizzle.SwizzleU(Job.DestX);
            DWORD v = Job.Swizzle.SwizzleV(Job.DestY);
            Job.pSource += Job.SourceY * Job.Pitch + Job.SourceX * 4;
            Job.Width >>= 3;
            Job.Height >>= 2;
            DWORD Blocks = Job.Width;
            BYTE *pLine;

            __asm {
                mov esi, Job.pSource
                mov edi, Job.pDest
                mov edx, Job.TextureWidth
                shl edx, 2
                mov ebx, u
                mov ecx, v
                mov pLine, esi
                align 16
            NextBlock4:
                mov eax, ebx
                movups xmm0, [esi]
                movups xmm4, [esi + 16]
                movups xmm2, [esi + edx]
                movups xmm6, [esi + edx + 16]
                movaps xmm1, xmm0
                movaps xmm5, xmm4
                lea esi, [esi + 2*edx]
                or eax, ecx
                movlhps xmm0, xmm2
                movhlps xmm2, xmm1
                movlhps xmm4, xmm6
                movhlps xmm6, xmm5
                movups xmm1, [esi]
                movups xmm5, [esi + 16]
                movups xmm3, [esi + edx]
                movups xmm7, [esi + edx + 16]
                movntps [edi + 4*eax], xmm0
                movntps [edi + 4*eax + 16], xmm2
                movntps [edi + 4*eax + 64], xmm4
                movntps [edi + 4*eax + 80], xmm6
                movaps xmm0, xmm1
                movaps xmm4, xmm5
                movlhps xmm1, xmm3
                movhlps xmm3, xmm0
                movlhps xmm5, xmm7
                movhlps xmm7, xmm4
                movntps [edi + 4*eax + 32], xmm1
                movntps [edi + 4*eax + 48], xmm3
                movntps [edi + 4*eax + 96], xmm5
                movntps [edi + 4*eax + 112], xmm7
                sub esi, edx
                sub esi, edx
                NOPS_28
                sub ebx, StepU
                add esi, 32
                and ebx, Job.Swizzle.m_MaskU
                dec Job.Width
                jnz NextBlock4
                mov esi, Blocks
                mov ebx, u
                mov Job.Width, esi
                mov esi, pLine
                mov eax, Job.Pitch
                sub ecx, StepV
                lea esi, [esi + 4*eax]
                and ecx, Job.Swizzle.m_MaskV
                mov pLine, esi
                dec Job.Height
                jnz NextBlock4
            }
        } else if (Job.BytesPerPixel == 2) {
            DWORD StepU = Job.Swizzle.m_MaskU & ~63;
            DWORD StepV = Job.Swizzle.m_MaskV & ~127;
            DWORD u = Job.Swizzle.SwizzleU(Job.DestX);
            DWORD v = Job.Swizzle.SwizzleV(Job.DestY);
            Job.pSource += Job.SourceY * Job.Pitch + Job.SourceX * 2;
            Job.Width >>= 3;
            Job.Height >>= 3;
            DWORD Blocks = Job.Width;
            BYTE *pLine;

            __asm {
                mov esi, Job.pSource
                mov edi, Job.pDest
                mov edx, Job.TextureWidth
                shl edx, 1
                mov ebx, u
                mov ecx, v
                mov pLine, esi
                align 16
            NextBlock2:
                movups xmm0, [esi]
                movups xmm1, [esi + edx]
                add esi, edx
                mov eax, ebx
                movups xmm4, [esi + edx]
                movups xmm5, [esi + 2*edx]
                or eax, ecx
                movaps xmm2, xmm0
                movaps xmm6, xmm4
                unpckhps xmm6, xmm5
                lea esi, [esi + 4*edx]
                unpckhps xmm2, xmm1
                unpcklps xmm4, xmm5
                movups xmm3, [esi]
                movups xmm5, [esi + edx]
                movups xmm7, [esi + 2*edx]
                sub esi, edx
                unpcklps xmm0, xmm1
                movups xmm1, [esi]
                movntps [edi + 2*eax], xmm0
                movntps [edi + 2*eax + 16], xmm4
                movntps [edi + 2*eax + 32], xmm2
                movntps [edi + 2*eax + 48], xmm6
                movaps xmm0, xmm1
                movaps xmm4, xmm5
                unpcklps xmm0, xmm3
                unpcklps xmm4, xmm7
                unpckhps xmm1, xmm3
                unpckhps xmm5, xmm7
                movntps [edi + 2*eax + 64], xmm0
                movntps [edi + 2*eax + 80], xmm4
                movntps [edi + 2*eax + 96], xmm1
                movntps [edi + 2*eax + 112], xmm5
                sub esi, edx
                sub esi, edx
                sub esi, edx
                sub esi, edx
                sub ebx, StepU
                NOPS_28
                add esi, 16
                and ebx, Job.Swizzle.m_MaskU
                dec Job.Width
                jnz NextBlock2
                mov esi, Blocks
                mov ebx, u
                mov Job.Width, esi
                mov esi, pLine
                mov eax, Job.Pitch
                sub ecx, StepV
                lea esi, [esi + 8*eax]
                and ecx, Job.Swizzle.m_MaskV
                mov pLine, esi
                dec Job.Height
                jnz NextBlock2
            }
        } else {
            DWORD StepU = Job.Swizzle.m_MaskU & ~63;
            DWORD StepV = Job.Swizzle.m_MaskV & ~127;
            DWORD u = Job.Swizzle.SwizzleU(Job.DestX);
            DWORD v = Job.Swizzle.SwizzleV(Job.DestY);
            Job.pSource += Job.SourceY * Job.Pitch + Job.SourceX * Job.BytesPerPixel;
            Job.Width >>= 3;
            Job.Height >>= 3;
            DWORD Blocks = Job.Width;
            BYTE *pLine;

            __asm {
                mov esi, Job.pSource
                mov edi, Job.pDest
                mov edx, Job.TextureWidth
                mov ebx, u
                mov ecx, v
                mov pLine, esi
                align 16
            NextBlock1:
                movq mm0, [esi]
                movq mm1, [esi + edx]
                add esi, edx
                mov eax, ebx
                movq mm4, [esi + edx]
                movq mm5, [esi + 2*edx]
                or eax, ecx
                movq mm2, mm0
                movq mm6, mm4
                punpckhwd mm6, mm5
                lea esi, [esi + 4*edx]
                punpckhwd mm2, mm1
                punpcklwd mm4, mm5
                movq mm3, [esi]
                movq mm5, [esi + edx]
                movq mm7, [esi + 2*edx]
                sub esi, edx
                punpcklwd mm0, mm1
                movq mm1, [esi]
                movq [edi + eax], mm0
                movq [edi + eax + 8], mm4
                movq [edi + eax + 16], mm2
                movq [edi + eax + 24], mm6
                movq mm0, mm1
                movq mm4, mm5
                punpcklwd mm0, mm3
                punpcklwd mm4, mm7
                punpckhwd mm1, mm3
                punpckhwd mm5, mm7
                movq [edi + eax + 32], mm0
                movq [edi + eax + 40], mm4
                movq [edi + eax + 48], mm1
                movq [edi + eax + 56], mm5
                sub esi, edx
                sub esi, edx
                sub esi, edx
                sub esi, edx
                sub ebx, StepU
                NOPS_28
                add esi, 8
                and ebx, Job.Swizzle.m_MaskU
                dec Job.Width
                jnz NextBlock1
                mov eax, Blocks
                mov ebx, u
                mov Job.Width, eax
                mov esi, pLine
                mov eax, Job.Pitch
                sub ecx, StepV
                lea esi, [esi + 8*eax]
                and ecx, Job.Swizzle.m_MaskV
                mov pLine, esi
                dec Job.Height
                jnz NextBlock1
                emms
            }
        }
    } else {
        Job.BlockX = 0;
        Job.BlockY = 0;
        Job.BlockHeight = Job.Height;
        Job.BlockWidth = Job.Width;
        SwizzlePairs(&Job);
    }
}

// The way back: from the swizzled order into lines. Width and Height again belong to the swizzled image, which is the source here; Pitch belongs to
// the lines.
extern "C" void __stdcall XGUnswizzleRect(const void *pSource, DWORD Width, DWORD Height, const RECT *pRect, void *pDest, DWORD Pitch, const POINT *pPoint, DWORD BytesPerPixel)
{
    // For pixels of 1, 2 and 4 bytes: the smallest image that the fast copies take, and the size of their blocks less one.
    DWORD MinWidth[3] = { 16, 16, 8 };
    DWORD MinHeight[3] = { 16, 16, 8 };
    DWORD BlockU[3] = { 15, 15, 7 };
    DWORD BlockV[3] = { 3, 3, 3 };

    // So narrow or low that both orders are the same. pRect, pPoint and Pitch are left aside here.
    if (Width <= 2 || Height <= 1) {
        memcpy(pDest, pSource, Width * Height * BytesPerPixel);
        return;
    }

    // The whole image, without gaps between the lines.
    if (!pRect && !pPoint && !Pitch) {
        if (BytesPerPixel == 4) {
            if (Width >= 8 && Height >= 8) {
                UnswizzleWhole4(pSource, pDest, Width, Height);
                return;
            }
        } else if (BytesPerPixel == 2) {
            if (Width >= 16 && Height >= 16) {
                UnswizzleWhole2(pSource, pDest, Width, Height);
                return;
            }
        } else {
            if (Width >= 16 && Height >= 16) {
                UnswizzleWhole1(pSource, pDest, Width, Height);
                return;
            }
        }
    }

    SwizzleJob Job;

    Job.BytesPerPixel = BytesPerPixel;
    Job.TextureHeight = Height;
    Job.TextureWidth = Width;
    if (!pPoint) {
        Job.DestX = 0;
        Job.DestY = 0;
    } else {
        Job.DestX = pPoint->x;
        Job.DestY = pPoint->y;
    }
    Job.pDest = (BYTE *)pDest;
    Job.pSource = (BYTE *)pSource;
    if (!pRect) {
        Job.Height = Height;
        Job.Width = Width;
        Job.SourceX = 0;
        Job.SourceY = 0;
    } else {
        Job.Height = pRect->bottom - pRect->top;
        Job.Width = pRect->right - pRect->left;
        Job.SourceX = pRect->left;
        Job.SourceY = pRect->top;
    }
    Job.Pitch = Pitch ? Pitch : Width * BytesPerPixel;
    Job.Swizzle.Init(Width, Height, 0);
    Job.SavedMaskU = Job.Swizzle.m_MaskU;
    Job.SavedMaskV = Job.Swizzle.m_MaskV;
    if (!Job.Height || !Job.Width)
        return;

    DWORD Kind = BytesPerPixel >> 1;
    DWORD MaskU = BlockU[Kind];
    DWORD MaskV = BlockV[Kind];

    // An odd column at the left and at the right, so that the rest can go by pairs.
    if (Job.SourceX & 1) {
        Job.BlockX = 0;
        Job.BlockY = 0;
        Job.BlockWidth = 1;
        Job.BlockHeight = Job.Height;
        UnswizzleColumn(&Job);
        Job.SourceX++;
        Job.DestX++;
        Job.Width--;
        if (!Job.Width)
            return;
    }
    if (Job.Width & 1) {
        Job.Width--;
        Job.BlockX = Job.Width;
        Job.BlockY = 0;
        Job.BlockWidth = 1;
        Job.BlockHeight = Job.Height;
        UnswizzleColumn(&Job);
        if (!Job.Width)
            return;
    }

    // Is there at least one whole block inside?
    if (((Job.SourceX + MaskU) & ~MaskU) < ((Job.SourceX + Job.Width) & ~MaskU)
        && ((Job.SourceY + MaskV) & ~MaskV) < ((Job.SourceY + Job.Height) & ~MaskV)
        && Job.TextureWidth >= MinWidth[Kind] && Job.TextureHeight >= MinHeight[Kind]) {
        // What stands over the blocks: above, below, left, right.
        if (Job.SourceY & MaskV) {
            DWORD Edge = (0 - Job.SourceY) & MaskV;
            Job.BlockX = 0;
            Job.BlockY = 0;
            Job.BlockWidth = Job.Width;
            Job.BlockHeight = Edge;
            UnswizzlePairs(&Job);
            Job.SourceY += Edge;
            Job.DestY += Edge;
            Job.Height -= Edge;
        }
        if (Job.Height & MaskV) {
            DWORD Edge = Job.Height & MaskV;
            Job.Height -= Edge;
            Job.BlockX = 0;
            Job.BlockY = Job.Height;
            Job.BlockWidth = Job.Width;
            Job.BlockHeight = Edge;
            UnswizzlePairs(&Job);
        }
        if (Job.SourceX & MaskU) {
            DWORD Edge = (0 - Job.SourceX) & MaskU;
            Job.BlockX = 0;
            Job.BlockY = 0;
            Job.BlockWidth = Edge;
            Job.BlockHeight = Job.Height;
            UnswizzlePairs(&Job);
            Job.SourceX += Edge;
            Job.DestX += Edge;
            Job.Width -= Edge;
        }
        if (Job.Width & MaskU) {
            DWORD Edge = Job.Width & MaskU;
            Job.Width -= Edge;
            Job.BlockX = Job.Width;
            Job.BlockY = 0;
            Job.BlockWidth = Edge;
            Job.BlockHeight = Job.Height;
            UnswizzlePairs(&Job);
        }

        // The blocks themselves: the loops of the six fast copies. edx, the step from line to line inside a block, comes from the width of the whole
        // image and not from Pitch (the BUG above); Pitch counts only from one row of blocks to the next. pLine: where the row of blocks began. The
        // loops count Job.Width and Job.Height down, now in blocks.
        if (Job.BytesPerPixel == 4) {
            DWORD StepU = Job.Swizzle.m_MaskU & ~63;
            DWORD StepV = Job.Swizzle.m_MaskV & ~31;
            DWORD u = Job.Swizzle.SwizzleU(Job.SourceX);
            DWORD v = Job.Swizzle.SwizzleV(Job.SourceY);
            Job.pDest += Job.DestY * Job.Pitch + Job.DestX * 4;
            Job.Width >>= 3;
            Job.Height >>= 2;
            DWORD Blocks = Job.Width;
            BYTE *pLine;

            __asm {
                mov esi, Job.pSource
                mov edi, Job.pDest
                mov edx, Job.TextureWidth
                shl edx, 2
                mov ebx, u
                mov ecx, v
                mov pLine, edi
                align 16
            NextBlock4:
                mov eax, ebx
                or eax, ecx
                sub ebx, StepU
                movaps xmm0, [esi + 4*eax]
                movaps xmm2, [esi + 4*eax + 16]
                movaps xmm4, [esi + 4*eax + 64]
                movaps xmm6, [esi + 4*eax + 80]
                movaps xmm1, xmm0
                movaps xmm5, xmm4
                movlhps xmm0, xmm2
                movhlps xmm2, xmm1
                movlhps xmm4, xmm6
                movhlps xmm6, xmm5
                movaps xmm1, [esi + 4*eax + 32]
                movaps xmm3, [esi + 4*eax + 48]
                movaps xmm5, [esi + 4*eax + 96]
                movaps xmm7, [esi + 4*eax + 112]
                movups [edi], xmm0
                movups [edi + 16], xmm4
                movups [edi + edx], xmm2
                movups [edi + edx + 16], xmm6
                add edi, edx
                movaps xmm0, xmm1
                movaps xmm4, xmm5
                movlhps xmm1, xmm3
                movhlps xmm3, xmm0
                movlhps xmm5, xmm7
                movhlps xmm7, xmm4
                movups [edi + edx], xmm1
                movups [edi + edx + 16], xmm5
                movups [edi + 2*edx], xmm3
                movups [edi + 2*edx + 16], xmm7
                sub edi, edx
                add edi, 32
                and ebx, Job.Swizzle.m_MaskU
                dec Job.Width
                jnz NextBlock4
                mov eax, Blocks
                mov ebx, u
                mov Job.Width, eax
                mov edi, pLine
                mov eax, Job.Pitch
                sub ecx, StepV
                lea edi, [edi + 4*eax]
                and ecx, Job.Swizzle.m_MaskV
                mov pLine, edi
                dec Job.Height
                jnz NextBlock4
            }
        } else if (Job.BytesPerPixel == 2) {
            DWORD StepU = Job.Swizzle.m_MaskU & ~255;
            DWORD StepV = Job.Swizzle.m_MaskV & ~31;
            DWORD u = Job.Swizzle.SwizzleU(Job.SourceX);
            DWORD v = Job.Swizzle.SwizzleV(Job.SourceY);
            Job.pDest += Job.DestY * Job.Pitch + Job.DestX * 2;
            Job.Width >>= 4;
            Job.Height >>= 2;
            DWORD Blocks = Job.Width;
            BYTE *pLine;

            __asm {
                mov esi, Job.pSource
                mov edi, Job.pDest
                mov edx, Job.TextureWidth
                shl edx, 1
                mov ebx, u
                mov ecx, v
                mov pLine, edi
                align 16
            NextBlock2:
                mov eax, ebx
                sub ebx, StepU
                or eax, ecx
                movaps xmm0, [esi + 2*eax]
                movaps xmm4, [esi + 2*eax + 32]
                movaps xmm2, [esi + 2*eax + 128]
                movaps xmm6, [esi + 2*eax + 160]
                movaps xmm1, xmm0
                movaps xmm3, xmm2
                shufps xmm0, xmm4, 0x88
                shufps xmm1, xmm4, 0xdd
                shufps xmm2, xmm6, 0x88
                shufps xmm3, xmm6, 0xdd
                movaps xmm4, [esi + 2*eax + 16]
                movaps xmm6, [esi + 2*eax + 48]
                movaps xmm5, [esi + 2*eax + 144]
                movaps xmm7, [esi + 2*eax + 176]
                movups [edi], xmm0
                movups [edi + 16], xmm2
                movups [edi + edx], xmm1
                movups [edi + edx + 16], xmm3
                add edi, edx
                movaps xmm0, xmm4
                movaps xmm1, xmm5
                shufps xmm0, xmm6, 0x88
                shufps xmm4, xmm6, 0xdd
                shufps xmm1, xmm7, 0x88
                shufps xmm5, xmm7, 0xdd
                movups [edi + edx], xmm0
                movups [edi + edx + 16], xmm1
                movups [edi + 2*edx], xmm4
                movups [edi + 2*edx + 16], xmm5
                sub edi, edx
                add edi, 32
                and ebx, Job.Swizzle.m_MaskU
                dec Job.Width
                jnz NextBlock2
                mov eax, Blocks
                mov ebx, u
                mov Job.Width, eax
                mov edi, pLine
                mov eax, Job.Pitch
                sub ecx, StepV
                lea edi, [edi + 4*eax]
                and ecx, Job.Swizzle.m_MaskV
                mov pLine, edi
                dec Job.Height
                jnz NextBlock2
            }
        } else {
            DWORD StepU = Job.Swizzle.m_MaskU & ~255;
            DWORD StepV = Job.Swizzle.m_MaskV & ~31;
            DWORD u = Job.Swizzle.SwizzleU(Job.SourceX);
            DWORD v = Job.Swizzle.SwizzleV(Job.SourceY);
            Job.pDest += Job.DestY * Job.Pitch + Job.DestX * Job.BytesPerPixel;
            Job.Width >>= 4;
            Job.Height >>= 2;
            DWORD Blocks = Job.Width;
            BYTE *pLine;

            __asm {
                mov esi, Job.pSource
                mov edi, Job.pDest
                mov edx, Job.TextureWidth
                mov ebx, u
                mov ecx, v
                mov pLine, edi
                align 16
            NextBlock1:
                mov eax, ebx
                sub ebx, StepU
                or eax, ecx
                pshufw mm0, [esi + eax], 0xd8
                pshufw mm2, [esi + eax + 64], 0xd8
                pshufw mm4, [esi + eax + 16], 0xd8
                pshufw mm6, [esi + eax + 80], 0xd8
                movq mm1, mm0
                movq mm3, mm2
                punpckldq mm0, mm4
                punpckhdq mm1, mm4
                punpckldq mm2, mm6
                punpckhdq mm3, mm6
                movq [edi], mm0
                movq [edi + 8], mm2
                movq [edi + edx], mm1
                movq [edi + edx + 8], mm3
                add edi, edx
                pshufw mm4, [esi + eax + 8], 0xd8
                pshufw mm5, [esi + eax + 72], 0xd8
                pshufw mm6, [esi + eax + 24], 0xd8
                pshufw mm7, [esi + eax + 88], 0xd8
                movq mm0, mm4
                movq mm1, mm5
                punpckldq mm0, mm6
                punpckhdq mm4, mm6
                punpckldq mm1, mm7
                punpckhdq mm5, mm7
                movq [edi + edx], mm0
                movq [edi + edx + 8], mm1
                movq [edi + 2*edx], mm4
                movq [edi + 2*edx + 8], mm5
                sub edi, edx
                add edi, 16
                and ebx, Job.Swizzle.m_MaskU
                dec Job.Width
                jnz NextBlock1
                mov eax, Blocks
                mov ebx, u
                mov Job.Width, eax
                mov edi, pLine
                mov eax, Job.Pitch
                sub ecx, StepV
                lea edi, [edi + 4*eax]
                and ecx, Job.Swizzle.m_MaskV
                mov pLine, edi
                dec Job.Height
                jnz NextBlock1
                emms
            }
        }
    } else {
        Job.BlockX = 0;
        Job.BlockY = 0;
        Job.BlockHeight = Job.Height;
        Job.BlockWidth = Job.Width;
        UnswizzlePairs(&Job);
    }
}
