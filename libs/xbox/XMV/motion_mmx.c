/* Moves a square of 8 by 8 pixels from the frame before into the new one, also by half and quarter pixels; three pairs of routines.
   MMX: most likely hand-written assembly in the original as well (the last four test in C which way applies). The names are ours.
   MoveSquare, MoveSquareRounded    a pixel that falls between others is the mean of its two or four neighbours; the first rounds halves up, the
                                    second down. The decoder changes between the two with each moved picture (m_RoundDown)
   MoveSquareAdd, MoveSquareRoundedAdd    the same two, and the 64 differences that the film gives for the square are added
   MoveSquareFine, MoveSquareFineAdd    a better filter over four neighbours, and quarter pixels
   All take: the source and its bytes per line, the same of the destination, and whether to move by half a pixel to the right (HalfX) and down
   (HalfY). The whole pixels of the motion are already in pSource. DecodeMovedSquare in blocks.c calls them, and it has seen to it that the pixels
   around the square can be read: one line and column before it and two behind it. */
#include "xmv_mmx.h"

/* eight times the same number */
const __int64 g_Bytes2 = 0x0202020202020202, g_Bytes3 = 0x0303030303030303, g_Bytes63 = 0x3f3f3f3f3f3f3f3f, g_Bytes1 = 0x0101010101010101, g_Bytes127 = 0x7f7f7f7f7f7f7f7f;
/* four times the same number */
const __int64 g_Words2 = 0x0002000200020002, g_Words1 = 0x0001000100010001, g_Words8 = 0x0008000800080008, g_Words9 = 0x0009000900090009;

/* The routines without differences were written for squares of any place and of 8 or 16 pixels, but the program has them only with these numbers. So
   each has a loop for 16 pixels that never runs. */
#define SIZE 8
#define NEXT_X 1                    /* the neighbour to the right is one pixel further, */
#define NEXT_Y 1                    /* the one below one line further; -1 would take the left one and the one above */

/* Eight pixels at once: the mean of two neighbours each, rounded up. Into mm0. */
#define MEAN_OF_TWO(One, Other) \
    __asm movq mm0, One \
    __asm movq mm1, Other \
    __asm pavgb mm0, mm1

/* The same, rounded down: half of each, and 1 more where both were odd. mm6: the lowest bit of each byte, mm7: the lower seven. */
#define MEAN_OF_TWO_DOWN(One, Other) \
    __asm movq mm0, One \
    __asm movq mm1, Other \
    __asm movq mm5, mm0 \
    __asm pand mm5, mm1 \
    __asm psrlw mm0, 1 \
    __asm psrlw mm1, 1 \
    __asm pand mm5, mm6 \
    __asm pand mm0, mm7 \
    __asm pand mm1, mm7 \
    __asm paddw mm0, mm5 \
    __asm paddw mm0, mm1

/* A line of eight pixels at esi for the mean of four: mm0 = the mean of each two neighbours, mm4 = the sum of their lowest two bits. mm6: these two
   bits of each byte. */
#define FIRST_LINE_OF_FOUR \
    __asm movq mm0, [esi] \
    __asm movq mm1, [esi + 1] \
    __asm movq mm4, mm0 \
    __asm pand mm4, mm6 \
    __asm pxor mm0, mm4 \
    __asm movq mm5, mm1 \
    __asm pand mm5, mm6 \
    __asm pxor mm1, mm5 \
    __asm paddw mm4, mm5 \
    __asm pavgb mm0, mm1

/* The next line (edx further), and the mean of both: the two lowest bits are added apart, with 2 for the rounding. Leaves this line's half in mm0 and
   mm4, for the line after it. */
#define MEAN_OF_FOUR \
    __asm movq mm1, [esi + edx] \
    __asm movq mm3, [esi + edx + 1] \
    __asm movq mm7, mm1 \
    __asm pand mm7, mm6 \
    __asm pxor mm1, mm7 \
    __asm movq mm5, mm3 \
    __asm pand mm5, mm6 \
    __asm pxor mm3, mm5 \
    __asm paddw mm7, mm5 \
    __asm paddw mm4, mm7 \
    __asm paddw mm4, g_Bytes2 \
    __asm psrlw mm4, 2 \
    __asm pand mm4, mm6 \
    __asm pavgb mm1, mm3 \
    __asm movq mm2, mm1 \
    __asm pavgb mm0, mm1 \
    __asm paddw mm0, mm4 \
    __asm movq [edi], mm0 \
    __asm movq mm0, mm2 \
    __asm movq mm4, mm7

/* The mean of four, rounded down (1 is added, not 2). A quarter of each is taken, and the sum of the lowest two bits apart. mm6: the lowest two bits
   of each byte, mm7: the lower six. */
#define MEAN_OF_FOUR_DOWN(One, Right, Below, RightBelow) \
    __asm movq mm0, One \
    __asm movq mm4, mm0 \
    __asm pand mm4, mm6 \
    __asm movq mm1, Right \
    __asm movq mm5, mm1 \
    __asm pand mm5, mm6 \
    __asm paddw mm4, mm5 \
    __asm movq mm2, Below \
    __asm movq mm5, mm2 \
    __asm pand mm5, mm6 \
    __asm paddw mm4, mm5 \
    __asm movq mm3, RightBelow \
    __asm movq mm5, mm3 \
    __asm pand mm5, mm6 \
    __asm paddw mm4, mm5 \
    __asm paddw mm4, g_Bytes1 \
    __asm psrlw mm4, 2 \
    __asm pand mm4, mm6 \
    __asm psrlw mm0, 2 \
    __asm pand mm0, mm7 \
    __asm psrlw mm1, 2 \
    __asm pand mm1, mm7 \
    __asm paddw mm0, mm1 \
    __asm psrlw mm2, 2 \
    __asm pand mm2, mm7 \
    __asm paddw mm0, mm2 \
    __asm psrlw mm3, 2 \
    __asm pand mm3, mm7 \
    __asm paddw mm0, mm3 \
    __asm paddw mm0, mm4

/* Halves are rounded up. */
void __stdcall MoveSquare(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY)
{
    __asm {
        cmp     HalfY, 0
        jne     Down
        cmp     HalfX, 0
        jne     Right

        mov     esi, pSource  /* by whole pixels: a copy */
        mov     edi, pDestination
        mov     eax, PitchSource
        mov     ebx, PitchDestination
        mov     ecx, SIZE
        cmp     ecx, 16
        je      Copy16
    Copy8:
        movq    mm0, [esi]
        add     esi, eax
        movq    [edi], mm0
        add     edi, ebx
        dec     ecx
        jne     Copy8
        jmp     Done
    Copy16:
        movq    mm0, [esi]
        movq    [edi], mm0
        movq    mm0, [esi + 8]
        add     esi, eax
        movq    [edi + 8], mm0
        add     edi, ebx
        dec     ecx
        jne     Copy16
        jmp     EndOfRight

    Right:
        mov     esi, pSource
        mov     edi, pDestination
        mov     edx, NEXT_X
        mov     eax, PitchSource
        mov     ebx, PitchDestination
        movq    mm7, g_Bytes127  /* these two are for the way of MoveSquareRounded; pavgb does not need them */
        movq    mm6, g_Bytes1
        mov     ecx, SIZE
        cmp     ecx, 16
        je      Right16
    Right8:
        MEAN_OF_TWO([esi], [esi + edx])
        movq    [edi], mm0
        add     esi, eax
        add     edi, ebx
        dec     ecx
        jne     Right8
        jmp     Done
    Right16:
        MEAN_OF_TWO([esi], [esi + edx])
        movq    [edi], mm0
        MEAN_OF_TWO([esi + 8], [esi + edx + 8])
        movq    [edi + 8], mm0
        add     esi, eax
        add     edi, ebx
        dec     ecx
        jne     Right16
    EndOfRight:
        jmp     Done

    Down:
        cmp     HalfX, 0
        jne     RightAndDown
        mov     esi, pSource
        mov     edi, pDestination
        mov     eax, PitchSource
        mov     edx, NEXT_Y
        imul    edx, eax
        mov     eax, PitchSource
        mov     ebx, PitchDestination
        movq    mm7, g_Bytes127
        movq    mm6, g_Bytes1
        mov     ecx, SIZE
        cmp     ecx, 16
        je      Down16
    Down8:
        MEAN_OF_TWO([esi], [esi + edx])
        movq    [edi], mm0
        add     esi, eax
        add     edi, ebx
        dec     ecx
        jne     Down8
        jmp     Done
    Down16:
        MEAN_OF_TWO([esi], [esi + edx])
        movq    [edi], mm0
        MEAN_OF_TWO([esi + 8], [esi + edx + 8])
        movq    [edi + 8], mm0
        add     esi, eax
        add     edi, ebx
        dec     ecx
        jne     Down16
        jmp     Done

    RightAndDown:
        push    eax  /* room for three values: the frame, the source, the destination */
        push    eax
        push    eax
        push    eax
        mov     esi, pSource
        mov     edi, pDestination
        mov     eax, NEXT_X
        cmp     eax, -1
        jne     NotLeft
        dec     esi
    NotLeft:
        mov     eax, NEXT_Y
        mov     edx, PitchSource
        cmp     eax, -1
        jne     NotAbove
        sub     esi, edx
    NotAbove:
        mov     [esp + 8], esi
        mov     [esp + 12], edi
        movq    mm7, g_Bytes63
        movq    mm6, g_Bytes3
        mov     ecx, PitchSource
        mov     ebx, PitchDestination
        mov     [esp + 4], ebp  /* ebp counts the lines from here on: no name of a variable works until it is back */
        mov     ebp, SIZE
        FIRST_LINE_OF_FOUR
    Both8:
        MEAN_OF_FOUR
        add     esi, ecx
        add     edi, ebx
        dec     ebp
        jne     Both8
        mov     ebp, [esp + 4]
        mov     ebp, SIZE
        cmp     ebp, 16
        jne     EndOfBoth
        mov     esi, [esp + 8]  /* the other eight columns */
        add     esi, 8
        mov     edi, [esp + 12]
        add     edi, 8
        FIRST_LINE_OF_FOUR
    Both16:
        MEAN_OF_FOUR
        add     esi, ecx
        add     edi, ebx
        dec     ebp
        jne     Both16
    EndOfBoth:
        mov     ebp, [esp + 4]
        pop     eax
        pop     eax
        pop     eax
        pop     eax
    Done:
        emms
    }
}

/* Halves are rounded down, in spite of the name. */
void __stdcall MoveSquareRounded(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY)
{
    __asm {
        cmp     HalfY, 0
        jne     Down
        cmp     HalfX, 0
        jne     Right

        mov     esi, pSource  /* by whole pixels: a copy */
        mov     edi, pDestination
        mov     eax, PitchSource
        mov     ebx, PitchDestination
        mov     ecx, SIZE
        cmp     ecx, 16
        je      Copy16
    Copy8:
        movq    mm0, [esi]
        add     esi, eax
        movq    [edi], mm0
        add     edi, ebx
        dec     ecx
        jne     Copy8
        jmp     Done
    Copy16:
        movq    mm0, [esi]
        movq    [edi], mm0
        movq    mm0, [esi + 8]
        add     esi, eax
        movq    [edi + 8], mm0
        add     edi, ebx
        dec     ecx
        jne     Copy16
        jmp     EndOfRight

    Right:
        mov     esi, pSource
        mov     edi, pDestination
        mov     edx, NEXT_X
        mov     eax, PitchSource
        mov     ebx, PitchDestination
        movq    mm7, g_Bytes127
        movq    mm6, g_Bytes1
        mov     ecx, SIZE
        cmp     ecx, 16
        je      Right16
    Right8:
        MEAN_OF_TWO_DOWN([esi], [esi + edx])
        movq    [edi], mm0
        add     esi, eax
        add     edi, ebx
        dec     ecx
        jne     Right8
        jmp     Done
    Right16:
        MEAN_OF_TWO_DOWN([esi], [esi + edx])
        movq    [edi], mm0
        MEAN_OF_TWO_DOWN([esi + 8], [esi + edx + 8])
        movq    [edi + 8], mm0
        add     esi, eax
        add     edi, ebx
        dec     ecx
        jne     Right16
    EndOfRight:
        jmp     Done

    Down:
        cmp     HalfX, 0
        jne     RightAndDown
        mov     esi, pSource
        mov     edi, pDestination
        mov     eax, PitchSource
        mov     edx, NEXT_Y
        imul    edx, eax
        mov     eax, PitchSource
        mov     ebx, PitchDestination
        movq    mm7, g_Bytes127
        movq    mm6, g_Bytes1
        mov     ecx, SIZE
        cmp     ecx, 16
        je      Down16
    Down8:
        MEAN_OF_TWO_DOWN([esi], [esi + edx])
        movq    [edi], mm0
        add     esi, eax
        add     edi, ebx
        dec     ecx
        jne     Down8
        jmp     Done
    Down16:
        MEAN_OF_TWO_DOWN([esi], [esi + edx])
        movq    [edi], mm0
        MEAN_OF_TWO_DOWN([esi + 8], [esi + edx + 8])
        movq    [edi + 8], mm0
        add     esi, eax
        add     edi, ebx
        dec     ecx
        jne     Down16
        jmp     Done

    RightAndDown:
        mov     esi, pSource
        mov     edi, pDestination
        mov     eax, NEXT_X
        cmp     eax, -1
        jne     NotLeft
        dec     esi
    NotLeft:
        movq    mm7, g_Bytes63
        movq    mm6, g_Bytes3
        mov     eax, PitchSource
        mov     edx, NEXT_Y
        imul    edx, eax
        mov     ecx, PitchSource
        mov     ebx, PitchDestination
        push    ebp  /* ebp counts the lines from here on */
        mov     ebp, SIZE
        cmp     ebp, 16
        je      Both16
    Both8:
        MEAN_OF_FOUR_DOWN([esi], [esi + 1], [esi + edx], [esi + edx + 1])
        movq    [edi], mm0
        add     esi, ecx
        add     edi, ebx
        dec     ebp
        jne     Both8
        pop     ebp
        jmp     Done
    Both16:
        MEAN_OF_FOUR_DOWN([esi], [esi + 1], [esi + edx], [esi + edx + 1])
        movq    [edi], mm0
        MEAN_OF_FOUR_DOWN([esi + 8], [esi + 9], [esi + edx + 8], [esi + edx + 9])
        movq    [edi + 8], mm0
        add     esi, ecx
        add     edi, ebx
        dec     ebp
        jne     Both16
        pop     ebp
    Done:
        emms
    }
}

/* From here on mm7 is 0: with it bytes are widened to words. */

/* Eight pixels at ebx and the eight differences at edx: the pixels of a line that only moves by whole pixels, to eax. */
#define COPY_AND_ADD \
    __asm movq mm0, [ebx] \
    __asm movq mm1, [edx] \
    __asm movq mm2, mm0 \
    __asm punpcklbw mm2, mm7 \
    __asm paddw mm1, mm2 \
    __asm packuswb mm1, mm7 \
    __asm movd dword ptr [eax], mm1 \
    __asm movq mm1, [edx + 8] \
    __asm punpckhbw mm0, mm7 \
    __asm paddw mm1, mm0 \
    __asm packuswb mm1, mm7 \
    __asm movd dword ptr [eax + 4], mm1

/* The mean of two neighbours each, plus the differences. ROUND_LEFT and ROUND_RIGHT add the rounding, or nothing. */
#define MEAN_OF_TWO_AND_ADD(One, Other, ROUND_LEFT, ROUND_RIGHT) \
    __asm movq mm0, One \
    __asm movq mm1, Other \
    __asm movq mm2, mm0 \
    __asm movq mm3, mm1 \
    __asm punpcklbw mm2, mm7 \
    __asm punpcklbw mm3, mm7 \
    __asm paddw mm2, mm3 \
    ROUND_LEFT \
    __asm psrlw mm2, 1 \
    __asm movq mm3, [edx] \
    __asm paddw mm2, mm3 \
    __asm packuswb mm2, mm7 \
    __asm movd dword ptr [eax], mm2 \
    __asm punpckhbw mm0, mm7 \
    __asm punpckhbw mm1, mm7 \
    __asm paddw mm0, mm1 \
    ROUND_RIGHT \
    __asm psrlw mm0, 1 \
    __asm movq mm1, [edx + 8] \
    __asm paddw mm0, mm1 \
    __asm packuswb mm0, mm7 \
    __asm movd dword ptr [eax + 4], mm0
#define UP_LEFT __asm paddw mm2, mm6
#define UP_RIGHT __asm paddw mm0, mm6

/* The mean of four neighbours, plus the differences. Next: the register that holds the bytes of a line; Rounding: four times 2 (up) or 1 (down). */
#define MEAN_OF_FOUR_AND_ADD(Next, Rounding) \
    __asm movq mm0, [ebx] \
    __asm movq mm1, [ebx + 1] \
    __asm movq mm2, [ebx + Next] \
    __asm movq mm3, [ebx + Next + 1] \
    __asm movq mm4, mm0 \
    __asm movq mm5, mm1 \
    __asm movq mm6, mm2 \
    __asm punpcklbw mm4, mm7 \
    __asm punpcklbw mm5, mm7 \
    __asm punpcklbw mm6, mm7 \
    __asm paddw mm4, mm5 \
    __asm paddw mm4, mm6 \
    __asm movq mm5, mm3 \
    __asm punpcklbw mm5, mm7 \
    __asm paddw mm4, mm5 \
    __asm paddw mm4, Rounding \
    __asm psrlw mm4, 2 \
    __asm movq mm6, [edx] \
    __asm pxor mm7, mm7 \
    __asm paddw mm4, mm6 \
    __asm packuswb mm4, mm7 \
    __asm movd dword ptr [eax], mm4 \
    __asm punpckhbw mm0, mm7 \
    __asm punpckhbw mm1, mm7 \
    __asm punpckhbw mm2, mm7 \
    __asm punpckhbw mm3, mm7 \
    __asm paddw mm0, mm1 \
    __asm paddw mm0, mm2 \
    __asm paddw mm0, mm3 \
    __asm paddw mm0, Rounding \
    __asm psrlw mm0, 2 \
    __asm movq mm1, [edx + 8] \
    __asm pxor mm7, mm7 \
    __asm paddw mm0, mm1 \
    __asm packuswb mm0, mm7 \
    __asm movd dword ptr [eax + 4], mm0

/* MoveSquare with the differences; the sum is held between 0 and 255. */
void __stdcall MoveSquareAdd(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY, short *pDifference)
{
    if (HalfY == 0) {
        if (HalfX == 0) {
            __asm {
                mov     eax, pDestination
                mov     ebx, pSource
                mov     ecx, 8
                mov     edx, pDifference
                mov     esi, PitchDestination
                mov     edi, PitchSource
                pxor    mm7, mm7
            NextLine:
                COPY_AND_ADD
                add     ebx, edi
                add     eax, esi
                add     edx, 16
                dec     ecx
                jne     NextLine
                emms
            }
        } else {
            __asm {
                mov     eax, pDestination
                mov     ebx, pSource
                mov     ecx, 8
                mov     edx, pDifference
                mov     esi, PitchDestination
                mov     edi, PitchSource
                movq    mm6, g_Words1
                pxor    mm7, mm7
            NextLineRight:
                MEAN_OF_TWO_AND_ADD([ebx], [ebx + 1], UP_LEFT, UP_RIGHT)
                add     ebx, edi
                add     eax, esi
                add     edx, 16
                dec     ecx
                jne     NextLineRight
                emms
            }
        }
    } else {
        if (HalfX == 0) {
            __asm {
                mov     eax, pDestination
                mov     ebx, pSource
                mov     ecx, 8
                mov     edx, pDifference
                mov     esi, PitchDestination
                mov     edi, PitchSource
                movq    mm6, g_Words1
                pxor    mm7, mm7
            NextLineDown:
                MEAN_OF_TWO_AND_ADD([ebx], [ebx + edi], UP_LEFT, UP_RIGHT)
                add     ebx, edi
                add     eax, esi
                add     edx, 16
                dec     ecx
                jne     NextLineDown
                emms
            }
        } else {
            __asm {
                mov     eax, pDestination
                mov     ebx, pSource
                mov     ecx, 8
                mov     edx, pDifference
                mov     esi, PitchDestination
                mov     edi, PitchSource
                pxor    mm7, mm7
            NextLineBoth:
                MEAN_OF_FOUR_AND_ADD(edi, g_Words2)
                add     ebx, edi
                add     eax, esi
                add     edx, 16
                dec     ecx
                jne     NextLineBoth
                emms
            }
        }
    }
}

/* MoveSquareRounded with the differences. */
void __stdcall MoveSquareRoundedAdd(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY, short *pDifference)
{
    if (HalfY == 0) {
        if (HalfX == 0) {
            __asm {
                mov     eax, pDestination
                mov     ebx, pSource
                mov     ecx, 8
                mov     edx, pDifference
                mov     esi, PitchSource
                mov     edi, PitchDestination
                pxor    mm7, mm7
            NextLine:
                COPY_AND_ADD
                add     ebx, esi
                add     eax, edi
                add     edx, 16
                dec     ecx
                jne     NextLine
                emms
            }
        } else {
            __asm {
                mov     eax, pDestination
                mov     ebx, pSource
                mov     ecx, 8
                mov     edx, pDifference
                mov     esi, PitchSource
                mov     edi, PitchDestination
                pxor    mm7, mm7
            NextLineRight:
                MEAN_OF_TWO_AND_ADD([ebx], [ebx + 1], , )
                add     ebx, esi
                add     eax, edi
                add     edx, 16
                dec     ecx
                jne     NextLineRight
                emms
            }
        }
    } else {
        if (HalfX == 0) {
            __asm {
                mov     eax, pDestination
                mov     ebx, pSource
                mov     ecx, 8
                mov     edx, pDifference
                mov     esi, PitchSource
                mov     edi, PitchDestination
                pxor    mm7, mm7
            NextLineDown:
                MEAN_OF_TWO_AND_ADD([ebx], [ebx + esi], , )
                add     ebx, esi
                add     eax, edi
                add     edx, 16
                dec     ecx
                jne     NextLineDown
                emms
            }
        } else {
            __asm {
                mov     eax, pDestination
                mov     ebx, pSource
                mov     ecx, 8
                mov     edx, pDifference
                mov     esi, PitchSource
                mov     edi, PitchDestination
                pxor    mm7, mm7
            NextLineBoth:
                MEAN_OF_FOUR_AND_ADD(esi, g_Words1)
                add     ebx, esi
                add     eax, edi
                add     edx, 16
                dec     ecx
                jne     NextLineBoth
                emms
            }
        }
    }
}

/* Eight pixels that lie half way between the second and the third of four neighbours: (9 * (second + third) - (first + fourth) + 8) / 16. Into mm0;
   mm1 to mm5 are used. */
#define HALF_WAY(First, Second, Third, Fourth) \
    __asm movq mm0, Second \
    __asm movq mm2, Third \
    __asm movq mm1, mm0 \
    __asm movq mm3, mm2 \
    __asm punpcklbw mm0, mm7 \
    __asm punpcklbw mm2, mm7 \
    __asm movq mm4, First \
    __asm movq mm5, mm4 \
    __asm paddw mm0, mm2 \
    __asm punpckhbw mm1, mm7 \
    __asm movq mm2, g_Words9 \
    __asm punpckhbw mm3, mm7 \
    __asm pmullw mm0, mm2 \
    __asm paddw mm1, mm3 \
    __asm pmullw mm1, mm2 \
    __asm punpcklbw mm4, mm7 \
    __asm punpckhbw mm5, mm7 \
    __asm movq mm2, Fourth \
    __asm movq mm3, mm2 \
    __asm punpcklbw mm2, mm7 \
    __asm punpckhbw mm3, mm7 \
    __asm paddw mm2, mm4 \
    __asm paddw mm3, mm5 \
    __asm movq mm5, g_Words8 \
    __asm psubw mm0, mm2 \
    __asm psubw mm1, mm3 \
    __asm paddw mm0, mm5 \
    __asm paddw mm1, mm5 \
    __asm psraw mm0, 4 \
    __asm psraw mm1, 4 \
    __asm packuswb mm0, mm1

/* The eight pixels in mm0 plus the eight differences at Where, to edi. */
#define ADD_AND_WRITE(Where, WhereNext) \
    __asm movq mm1, Where \
    __asm movq mm2, mm0 \
    __asm punpcklbw mm0, mm7 \
    __asm paddw mm1, mm0 \
    __asm movq mm3, WhereNext \
    __asm punpckhbw mm2, mm7 \
    __asm paddw mm3, mm2 \
    __asm packuswb mm1, mm3 \
    __asm movq [edi], mm1

/* Where the square lies half way in both directions, a first loop makes 11 lines that are half way to the right (the line above, 8, and two below), 8
   bytes each, and a second one goes half way down in them. HalfX and Quarter together say how far to the right, in quarter pixels (2 and 1). For one
   and three quarters the mean of the two nearest pixels or half-way pixels is taken (pavgb). Without HalfX and HalfY this one copies and does not
   look at Quarter; MoveSquareFineAdd does. */
void __stdcall MoveSquareFine(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY, int Quarter)
{
    BYTE Buffer[11 * 8 + 16];
    BYTE *pBetween = (BYTE *)(((DWORD)Buffer + 15) & ~15);
    const BYTE *pFirst;             /* where the filter begins: a line above the square, or a pixel to the right of its first, or both */
    const BYTE *pBelow;             /* the line two below */
    int i;

    if (HalfY == 0) {
        if (HalfX == 0) {
            for (i = 0; i < 8; i++) {
                ((DWORD *)pDestination)[0] = ((DWORD *)pSource)[0];
                ((DWORD *)pDestination)[1] = ((DWORD *)pSource)[1];
                pSource += PitchSource;
                pDestination += PitchDestination;
            }
        } else {
            pFirst = pSource + 1;
            if (Quarter == 0) {
                __asm {
                    mov     esi, pFirst
                    mov     edi, pDestination
                    mov     ebx, PitchSource
                    mov     edx, PitchDestination
                    mov     ecx, 8
                    pxor    mm7, mm7
                NextLineRight:
                    HALF_WAY([esi - 2], [esi - 1], [esi], [esi + 1])
                    movq    [edi], mm0
                    add     esi, ebx
                    add     edi, edx
                    dec     ecx
                    jne     NextLineRight
                    emms
                }
            } else {
                __asm {
                    mov     esi, pFirst
                    mov     edi, pDestination
                    mov     ebx, PitchSource
                    mov     edx, PitchDestination
                    mov     ecx, 8
                    pxor    mm7, mm7
                NextLineRightQuarter:
                    HALF_WAY([esi - 2], [esi - 1], [esi], [esi + 1])
                    movq    mm1, [esi]
                    pavgb   mm0, mm1
                    movq    [edi], mm0
                    add     esi, ebx
                    add     edi, edx
                    dec     ecx
                    jne     NextLineRightQuarter
                    emms
                }
            }
        }
    } else {
        if (HalfX == 0) {
            pSource += PitchSource;
            pBelow = pSource + PitchSource;
            pFirst = pSource - 2 * PitchSource;
            if (Quarter == 0) {
                __asm {
                    mov     esi, pFirst
                    mov     eax, pBelow
                    mov     edi, pDestination
                    mov     ebx, PitchSource
                    mov     edx, PitchDestination
                    mov     ecx, 8
                    pxor    mm7, mm7
                NextLineDown:
                    HALF_WAY([esi], [esi + ebx], [esi + 2*ebx], [eax])
                    movq    [edi], mm0
                    add     esi, ebx
                    add     eax, ebx
                    add     edi, edx
                    dec     ecx
                    jne     NextLineDown
                    emms
                }
            } else {  /* the mean of the pixel that is half way in both directions and the one that is half way down */
                __asm {
                    mov     esi, pFirst
                    mov     edi, pBetween
                    mov     edx, PitchSource
                    mov     ecx, 11
                    pxor    mm7, mm7
                NextLineBetween:
                    HALF_WAY([esi - 1], [esi], [esi + 1], [esi + 2])
                    movq    [edi], mm0
                    add     esi, edx
                    add     edi, 8
                    dec     ecx
                    jne     NextLineBetween
                    mov     esi, pBetween
                    mov     edi, pDestination
                    mov     ecx, 8
                    mov     eax, pFirst
                    mov     ebx, pBelow
                NextLineDownQuarter:
                    HALF_WAY([esi], [esi + 8], [esi + 16], [esi + 24])
                    movq    mm6, mm0
                    HALF_WAY([eax], [eax + edx], [eax + 2*edx], [ebx])
                    pavgb   mm0, mm6
                    movq    [edi], mm0
                    add     esi, 8
                    add     eax, edx
                    add     ebx, edx
                    add     edi, PitchDestination
                    dec     ecx
                    jne     NextLineDownQuarter
                    emms
                }
            }
        } else {
            pSource += PitchSource + 1;
            pBelow = pSource + PitchSource;
            pFirst = pSource - 2 * PitchSource;
            if (Quarter == 0) {
                __asm {
                    mov     esi, pFirst
                    mov     edi, pBetween
                    mov     edx, PitchSource
                    mov     ecx, 11
                    pxor    mm7, mm7
                NextLineBetweenBoth:
                    HALF_WAY([esi - 2], [esi - 1], [esi], [esi + 1])
                    movq    [edi], mm0
                    add     esi, edx
                    add     edi, 8
                    dec     ecx
                    jne     NextLineBetweenBoth
                    mov     esi, pBetween
                    mov     edi, pDestination
                    mov     edx, PitchDestination
                    mov     ecx, 8
                NextLineBoth:
                    HALF_WAY([esi], [esi + 8], [esi + 16], [esi + 24])
                    movq    [edi], mm0
                    add     esi, 8
                    add     edi, edx
                    dec     ecx
                    jne     NextLineBoth
                    emms
                }
            } else {
                __asm {
                    mov     esi, pFirst
                    mov     edi, pBetween
                    mov     edx, PitchSource
                    mov     ecx, 11
                    pxor    mm7, mm7
                NextLineBetweenBothQuarter:
                    HALF_WAY([esi - 2], [esi - 1], [esi], [esi + 1])
                    movq    [edi], mm0
                    add     esi, edx
                    add     edi, 8
                    dec     ecx
                    jne     NextLineBetweenBothQuarter
                    mov     esi, pBetween
                    mov     edi, pDestination
                    mov     ecx, 8
                    mov     eax, pFirst
                    mov     ebx, pBelow
                NextLineBothQuarter:
                    HALF_WAY([esi], [esi + 8], [esi + 16], [esi + 24])
                    movq    mm6, mm0
                    HALF_WAY([eax], [eax + edx], [eax + 2*edx], [ebx])
                    pavgb   mm0, mm6
                    movq    [edi], mm0
                    add     esi, 8
                    add     eax, edx
                    add     ebx, edx
                    add     edi, PitchDestination
                    dec     ecx
                    jne     NextLineBothQuarter
                    emms
                }
            }
        }
    }
}

/* The same, and the 64 differences are added. */
void __stdcall MoveSquareFineAdd(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY, int Quarter, short *pDifference)
{
    BYTE Buffer[11 * 8 + 16];
    BYTE *pBetween = (BYTE *)(((DWORD)Buffer + 15) & ~15);
    const BYTE *pFirst;             /* where the filter begins: a line above the square, or a pixel to the right of its first, or both */
    const BYTE *pBelow;             /* the line two below */
    int Lines;

    if (HalfY == 0) {
        if (HalfX == 0) {
            if (Quarter == 0) {
                __asm {
                    mov     esi, pDifference
                    mov     edx, pSource
                    mov     edi, pDestination
                    mov     ecx, 8
                    pxor    mm7, mm7
                    mov     eax, PitchSource
                    mov     ebx, PitchDestination
                NextLine:
                    movq    mm0, [edx]
                    ADD_AND_WRITE([esi], [esi + 8])
                    add     esi, 16
                    add     edx, eax
                    add     edi, ebx
                    dec     ecx
                    jne     NextLine
                    emms
                }
            } else {
                __asm {
                    mov     esi, pSource
                    mov     edi, pDestination
                    mov     edx, pDifference
                    mov     ecx, 8
                    mov     eax, PitchSource
                    mov     ebx, PitchDestination
                    pxor    mm7, mm7
                NextLineQuarter:
                    HALF_WAY([esi - 1], [esi], [esi + 1], [esi + 2])
                    movq    mm1, [esi]
                    pavgb   mm0, mm1
                    ADD_AND_WRITE([edx], [edx + 8])
                    add     esi, eax
                    add     edi, ebx
                    add     edx, 16
                    dec     ecx
                    jne     NextLineQuarter
                    emms
                }
            }
        } else {
            if (Quarter == 0) {
                __asm {
                    mov     esi, pSource
                    mov     edi, pDestination
                    mov     edx, pDifference
                    mov     ecx, 8
                    mov     eax, PitchSource
                    mov     ebx, PitchDestination
                    pxor    mm7, mm7
                NextLineRight:
                    HALF_WAY([esi - 1], [esi], [esi + 1], [esi + 2])
                    ADD_AND_WRITE([edx], [edx + 8])
                    add     esi, eax
                    add     edi, ebx
                    add     edx, 16
                    dec     ecx
                    jne     NextLineRight
                    emms
                }
            } else {
                __asm {
                    mov     esi, pSource
                    mov     edi, pDestination
                    mov     edx, pDifference
                    mov     ecx, 8
                    mov     eax, PitchSource
                    mov     ebx, PitchDestination
                    pxor    mm7, mm7
                NextLineRightQuarter:
                    HALF_WAY([esi - 1], [esi], [esi + 1], [esi + 2])
                    movq    mm1, [esi + 1]
                    pavgb   mm0, mm1
                    ADD_AND_WRITE([edx], [edx + 8])
                    add     esi, eax
                    add     edi, ebx
                    add     edx, 16
                    dec     ecx
                    jne     NextLineRightQuarter
                    emms
                }
            }
        }
    } else {
        if (HalfX == 0) {
            if (Quarter == 0) {
                pFirst = pSource - PitchSource;
                pBelow = pSource + 2 * PitchSource;
                __asm {
                    mov     esi, pFirst
                    mov     eax, pBelow
                    mov     edi, pDestination
                    mov     ebx, pDifference
                    mov     edx, PitchSource
                    mov     ecx, 8
                    pxor    mm7, mm7
                NextLineDown:
                    HALF_WAY([esi], [esi + edx], [esi + 2*edx], [eax])
                    ADD_AND_WRITE([ebx], [ebx + 8])
                    add     esi, edx
                    add     eax, edx
                    add     edi, PitchDestination
                    add     ebx, 16
                    dec     ecx
                    jne     NextLineDown
                    emms
                }
            } else {
                Lines = 8;
                pSource += PitchSource;
                pBelow = pSource + PitchSource;
                pFirst = pSource - 2 * PitchSource;
                __asm {
                    mov     esi, pFirst
                    mov     edi, pBetween
                    mov     edx, PitchSource
                    mov     ecx, 11
                    pxor    mm7, mm7
                NextLineBetween:
                    HALF_WAY([esi - 1], [esi], [esi + 1], [esi + 2])
                    movq    [edi], mm0
                    add     esi, edx
                    add     edi, 8
                    dec     ecx
                    jne     NextLineBetween
                    mov     esi, pBetween
                    mov     edi, pDestination
                    mov     ecx, pDifference
                    mov     eax, pFirst
                    mov     ebx, pBelow
                NextLineDownQuarter:
                    HALF_WAY([esi], [esi + 8], [esi + 16], [esi + 24])
                    movq    mm6, mm0
                    HALF_WAY([eax], [eax + edx], [eax + 2*edx], [ebx])
                    pavgb   mm0, mm6
                    ADD_AND_WRITE([ecx], [ecx + 8])
                    add     ecx, 16
                    add     esi, 8
                    add     eax, edx
                    add     ebx, edx
                    add     edi, PitchDestination
                    dec     Lines
                    jne     NextLineDownQuarter
                    emms
                }
            }
        } else {
            if (Quarter == 0) {
                pFirst = pSource - PitchSource;
                __asm {
                    mov     esi, pFirst
                    mov     edi, pBetween
                    mov     edx, PitchSource
                    mov     ecx, 11
                    pxor    mm7, mm7
                NextLineBetweenBoth:
                    HALF_WAY([esi - 1], [esi], [esi + 1], [esi + 2])
                    movq    [edi], mm0
                    add     esi, edx
                    add     edi, 8
                    dec     ecx
                    jne     NextLineBetweenBoth
                    mov     esi, pBetween
                    mov     edi, pDestination
                    mov     ebx, pDifference
                    mov     edx, PitchDestination
                    mov     ecx, 8
                NextLineBoth:
                    HALF_WAY([esi], [esi + 8], [esi + 16], [esi + 24])
                    ADD_AND_WRITE([ebx], [ebx + 8])
                    add     ebx, 16
                    add     esi, 8
                    add     edi, edx
                    dec     ecx
                    jne     NextLineBoth
                    emms
                }
            } else {
                Lines = 8;
                pSource += PitchSource + 1;
                pBelow = pSource + PitchSource;
                pFirst = pSource - 2 * PitchSource;
                __asm {
                    mov     esi, pFirst
                    mov     edi, pBetween
                    mov     edx, PitchSource
                    mov     ecx, 11
                    pxor    mm7, mm7
                NextLineBetweenBothQuarter:
                    HALF_WAY([esi - 2], [esi - 1], [esi], [esi + 1])
                    movq    [edi], mm0
                    add     esi, edx
                    add     edi, 8
                    dec     ecx
                    jne     NextLineBetweenBothQuarter
                    mov     esi, pBetween
                    mov     edi, pDestination
                    mov     ecx, pDifference
                    mov     eax, pFirst
                    mov     ebx, pBelow
                NextLineBothQuarter:
                    HALF_WAY([esi], [esi + 8], [esi + 16], [esi + 24])
                    movq    mm6, mm0
                    HALF_WAY([eax], [eax + edx], [eax + 2*edx], [ebx])
                    pavgb   mm0, mm6
                    ADD_AND_WRITE([ecx], [ecx + 8])
                    add     ecx, 16
                    add     esi, 8
                    add     eax, edx
                    add     ebx, edx
                    add     edi, PitchDestination
                    dec     Lines
                    jne     NextLineBothQuarter
                    emms
                }
            }
        }
    }
}
