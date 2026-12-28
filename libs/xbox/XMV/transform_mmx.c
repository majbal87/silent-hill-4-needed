/* From the numbers of a square to its pixels: the inverse cosine transform (inverse DCT) of 8 by 8, in two routines. TransformKeySquare writes the
   pixels of a square that stands for itself; Transform8x8 gives the differences of a square that is added to a prediction.
   MMX: most likely hand-written assembly in the original as well. The names are ours.
   The way of calculating is the usual one with whole numbers. With Wn = 2048 * sqrt(2) * cos(n * pi / 16), rounded:
   W1 = 2841, W2 = 2676, W3 = 2408, W5 = 1609, W6 = 1108, W7 = 565, and 181 / 256 for the square root of one half.
   Both routines go over the square in one direction, put the result turned over into a store of words, and go over that in the other direction;
   always two rows at once, each number 32 bits wide. */
#include "xmv_mmx.h"

/* two times the same 32 bits */
const __int64 g_Round8 = 0x0000008000000080;    /* one half, before 8 bits are cut off */
const __int64 g_181 = 0x000000b5000000b5;
const __int64 g_Low15 = 0x00007fff00007fff;
/* For the turn of two numbers a and b: pmaddwd with the pairs (a, a + b) or (b, a + b) needs one multiplication less. The low word of each is for the
   single number, the high word for the sum. */
const __int64 g_Turn62 = 0x0454f1380454f138;    /* -(W2 + W6), W6 */
const __int64 g_Turn26 = 0x0454062004540620;    /*   W2 - W6 , W6 */
const __int64 g_Turn35 = 0x0968f04f0968f04f;    /* -(W3 + W5), W3 */
const __int64 g_Turn53 = 0x0968fce10968fce1;    /* -(W3 - W5), W3 */
const __int64 g_Turn71 = 0x0235f2b20235f2b2;    /* -(W1 + W7), W7 */
const __int64 g_Turn17 = 0x023508e4023508e4;    /*   W1 - W7 , W7 */

/* Two numbers of 32 bits in Which times 181 / 256. pmaddwd multiplies only 16 bits, so the lower 15 bits and the rest go apart. Ends with the
   rounding still in Last. */
#define TIMES_181(Which, Last) \
    __asm pmaddwd mm0, mm1 \
    __asm psrld Which, 15 \
    __asm pmaddwd Which, mm1 \
    __asm pslld Which, 15 \
    __asm paddd Which, mm0 \
    __asm movq Last, g_Round8 \
    __asm paddd Which, Last \
    __asm psrad Which, 8
#define MM5_AND_MM4_TIMES_181 \
    __asm movq mm0, mm5 \
    __asm pand mm0, g_Low15 \
    __asm movq mm1, g_181 \
    TIMES_181(mm5, mm0) \
    __asm movq mm0, mm4 \
    __asm pand mm0, g_Low15 \
    TIMES_181(mm4, mm1)

/* The end of the first direction, for two rows at once. In: mm0 = number 0 and mm1 = number 4, both scaled; mm3 and mm2 = the turned 2 and 6; mm6,
   mm7, mm5 and [edi + 4] = the four sums of the odd ones. Writes 16 words to edi: eight of the one row, eight of the other. */
#define FINISH_TWO_ROWS \
    __asm movq mm4, mm0 \
    __asm psubd mm0, mm1 \
    __asm paddd mm1, mm4 \
    __asm movq mm4, mm1 \
    __asm psubd mm1, mm3 \
    __asm paddd mm3, mm4 \
    __asm movq mm4, mm0 \
    __asm psubd mm0, mm2 \
    __asm paddd mm2, mm4 \
    __asm movq mm4, mm3             /* 0 and 7 */ \
    __asm psubd mm3, mm6 \
    __asm paddd mm6, mm4 \
    __asm psrad mm3, 8 \
    __asm psrad mm6, 8 \
    __asm movq mm4, mm2             /* 1 and 6 */ \
    __asm psubd mm2, mm5 \
    __asm paddd mm5, mm4 \
    __asm psrad mm2, 8 \
    __asm psrad mm5, 8 \
    __asm movq mm4, mm6 \
    __asm punpckldq mm6, mm5 \
    __asm punpckhdq mm4, mm5 \
    __asm packssdw mm6, mm6 \
    __asm movq mm5, mm2 \
    __asm punpckldq mm2, mm3 \
    __asm movd dword ptr [edi], mm6 \
    __asm punpckhdq mm5, mm3 \
    __asm packssdw mm5, mm5 \
    __asm movd dword ptr [edi + 28], mm5 \
    __asm packssdw mm2, mm4 \
    __asm movq mm4, [edi + 4] \
    __asm movq [edi + 12], mm2 \
    __asm movq mm2, mm0             /* 2 and 5 */ \
    __asm psubd mm0, mm4 \
    __asm paddd mm4, mm2 \
    __asm psrad mm0, 8 \
    __asm psrad mm4, 8 \
    __asm movq mm2, mm1             /* 3 and 4 */ \
    __asm psubd mm1, mm7 \
    __asm paddd mm7, mm2 \
    __asm psrad mm1, 8 \
    __asm psrad mm7, 8 \
    __asm movq mm2, mm4 \
    __asm punpckldq mm4, mm7 \
    __asm punpckhdq mm2, mm7 \
    __asm movq mm7, mm1 \
    __asm punpckldq mm1, mm0 \
    __asm punpckhdq mm7, mm0 \
    __asm packssdw mm4, mm1 \
    __asm movq [edi + 4], mm4 \
    __asm packssdw mm2, mm7 \
    __asm inc ecx \
    __asm movq [edi + 20], mm2 \
    __asm lea edi, [edi + 32]

/* The middle of the second direction. In: mm4 to mm7 = the turned odd numbers, mm3 and mm2 = the turned 2 and 6. Number0 and Number4: where these two
   stand. Out: mm6 = the result 0 (as words), mm3 = 7; mm4, mm2, mm0 and mm7, mm5, Keep = what the results 1 to 6 are made from. */
#define MIDDLE_OF_COLUMNS(Number0, Number4) \
    __asm movq mm0, mm4 \
    __asm psubd mm4, mm6 \
    __asm paddd mm6, mm0 \
    __asm movq mm0, mm5 \
    __asm psubd mm5, mm7 \
    __asm paddd mm7, mm0 \
    __asm movq mm0, mm4 \
    __asm psubd mm4, mm5 \
    __asm paddd mm5, mm0 \
    MM5_AND_MM4_TIMES_181 \
    __asm movq Keep, mm4 \
    __asm pslld mm1, 6              /* 128 becomes 8192, one half before 14 bits are cut off */ \
    __asm movd mm0, dword ptr Number0 \
    __asm punpcklwd mm0, mm0 \
    __asm pslld mm0, 16 \
    __asm psrad mm0, 8 \
    __asm paddd mm0, mm1 \
    __asm movd mm4, dword ptr Number4 \
    __asm punpcklwd mm4, mm4 \
    __asm pslld mm4, 16 \
    __asm psrad mm4, 8 \
    __asm movq mm1, mm0 \
    __asm psubd mm0, mm4 \
    __asm paddd mm4, mm1 \
    __asm movq mm1, mm4 \
    __asm psubd mm4, mm3 \
    __asm paddd mm3, mm1 \
    __asm movq mm1, mm0 \
    __asm psubd mm0, mm2 \
    __asm paddd mm2, mm1 \
    __asm movq mm1, mm3 \
    __asm psubd mm3, mm6 \
    __asm psrad mm3, 14 \
    __asm paddd mm6, mm1 \
    __asm psrad mm6, 14 \
    __asm packssdw mm6, mm6

/* The square of a block that stands for itself: 64 numbers of 32 bits, column by column. The result is held between 0 and 255 and written as pixels
   at once. Pitch: of pNew. */
void __stdcall TransformKeySquare(BYTE *pNew, int Pitch, int *pSquare)
{
    BYTE Buffer[256 + 32];
    __int64 Keep;
    BYTE *pBetween = (BYTE *)(((DWORD)Buffer + 32) & ~31);

    __asm {
        mov     esi, pSquare
        mov     edi, pBetween
        mov     ecx, -4  /* four times two rows; the places below are 32 bytes too high for that */
        xor     ebx, ebx
    NextTwoRows:
        lea     eax, [esi + 8*ecx]
        pcmpeqb mm0, mm0
        psrld   mm0, 16  /* the low word of each number */

        movq    mm4, [eax + 40h]  /* number 1; with 7 as pairs (1, 1 + 7) and (7, 1 + 7) */
        movq    mm1, mm4
        movq    mm5, [eax + 100h]  /* number 7 */
        paddd   mm1, mm5
        pslld   mm1, 16
        pand    mm4, mm0
        pand    mm5, mm0
        por     mm5, mm1
        por     mm4, mm1
        movq    mm1, g_Turn17
        pmaddwd mm4, mm1
        movq    mm1, g_Turn71
        pmaddwd mm5, mm1

        movq    mm6, [eax + 0c0h]  /* number 5 */
        movq    mm1, mm6
        movq    mm7, [eax + 80h]  /* number 3 */
        paddd   mm1, mm7
        pslld   mm1, 16
        pand    mm6, mm0
        pand    mm7, mm0
        por     mm6, mm1
        por     mm7, mm1
        movq    mm1, g_Turn53
        pmaddwd mm6, mm1
        movq    mm1, g_Turn35
        pmaddwd mm7, mm1

        movq    mm3, [eax + 60h]  /* number 2 */
        movq    mm1, mm3
        movq    mm2, [eax + 0e0h]  /* number 6 */
        paddd   mm1, mm2
        pslld   mm1, 16
        pand    mm3, mm0
        pand    mm2, mm0
        por     mm3, mm1
        por     mm2, mm1
        movq    mm1, g_Turn26
        pmaddwd mm3, mm1
        movq    mm1, g_Turn62
        pmaddwd mm2, mm1

        movq    mm0, mm6  /* sums and differences of the odd ones */
        paddd   mm6, mm4
        psubd   mm4, mm0
        movq    mm0, mm7
        paddd   mm7, mm5
        psubd   mm5, mm0
        movq    mm0, mm5
        paddd   mm5, mm4
        psubd   mm4, mm0
        MM5_AND_MM4_TIMES_181

        movq    mm0, [esi + 8*ecx + 20h]  /* number 0, times 2048 and rounded */
        lea     eax, [esi + 8*ecx]
        movq    [edi + 4], mm4
        pslld   mm0, 16
        psrad   mm0, 5
        movq    mm1, g_Round8
        paddd   mm0, mm1
        movq    mm1, [eax + 0a0h]  /* number 4 */
        pslld   mm1, 16
        psrad   mm1, 5
        FINISH_TWO_ROWS
        jl      NextTwoRows

        xor     ecx, ecx
        mov     esi, pBetween
        mov     edi, pNew
        mov     edx, Pitch
    NextTwoColumns:
        pcmpeqb mm1, mm1
        psrld   mm1, 31
        pslld   mm1, 2  /* 4: one half before 3 bits are cut off */
        movd    mm4, dword ptr [esi + 2*ecx + 10h]
        movd    mm5, dword ptr [esi + 2*ecx + 70h]
        movq    mm0, mm4
        paddw   mm0, mm5
        punpcklwd mm4, mm0
        punpcklwd mm5, mm0
        movq    mm0, g_Turn17
        pmaddwd mm4, mm0
        paddd   mm4, mm1
        movq    mm0, g_Turn71
        pmaddwd mm5, mm0
        paddd   mm5, mm1
        psrad   mm4, 3
        psrad   mm5, 3
        movd    mm6, dword ptr [esi + 2*ecx + 50h]
        movd    mm7, dword ptr [esi + 2*ecx + 30h]
        movq    mm0, mm6
        paddw   mm0, mm7
        punpcklwd mm6, mm0
        punpcklwd mm7, mm0
        movq    mm0, g_Turn53
        pmaddwd mm6, mm0
        paddd   mm6, mm1
        movq    mm0, g_Turn35
        pmaddwd mm7, mm0
        paddd   mm7, mm1
        psrad   mm6, 3
        psrad   mm7, 3
        movd    mm2, dword ptr [esi + 2*ecx + 60h]
        movd    mm3, dword ptr [esi + 2*ecx + 20h]
        movq    mm0, mm2
        paddw   mm0, mm3
        punpcklwd mm2, mm0
        punpcklwd mm3, mm0
        movq    mm0, g_Turn62
        pmaddwd mm2, mm0
        paddd   mm2, mm1
        movq    mm0, g_Turn26
        pmaddwd mm3, mm0
        paddd   mm3, mm1
        psrad   mm2, 3
        psrad   mm3, 3
        MIDDLE_OF_COLUMNS([esi + 2*ecx], [esi + 2*ecx + 40h])
        packuswb mm6, mm6
        movd    eax, mm6
        mov     word ptr [edi], ax  /* line 0 */
        lea     ebx, [edi + 8*edx]
        sub     ebx, edx
        packssdw mm3, mm3
        packuswb mm3, mm3
        movd    eax, mm3
        mov     word ptr [ebx], ax  /* line 7 */
        movq    mm6, Keep
        movq    mm1, mm4
        psubd   mm4, mm7
        psrad   mm4, 14
        paddd   mm7, mm1
        psrad   mm7, 14
        packssdw mm4, mm4
        packuswb mm4, mm4
        movd    eax, mm4
        mov     word ptr [edi + 4*edx], ax  /* line 4 */
        lea     ebx, [edi + 2*edx]
        packssdw mm7, mm7
        packuswb mm7, mm7
        movd    eax, mm7
        mov     word ptr [ebx + edx], ax  /* line 3 */
        movq    mm1, mm2
        psubd   mm2, mm5
        psrad   mm2, 14
        paddd   mm5, mm1
        psrad   mm5, 14
        lea     ebx, [ebx + 2*edx]
        packssdw mm2, mm2
        packuswb mm2, mm2
        movd    eax, mm2
        mov     word ptr [ebx + 2*edx], ax  /* line 6 */
        packssdw mm5, mm5
        packuswb mm5, mm5
        movd    eax, mm5
        mov     word ptr [edi + edx], ax  /* line 1 */
        movq    mm3, mm0
        psubd   mm0, mm6
        psrad   mm0, 14
        paddd   mm6, mm3
        psrad   mm6, 14
        packssdw mm0, mm0
        packuswb mm0, mm0
        movd    eax, mm0
        mov     word ptr [ebx + edx], ax  /* line 5 */
        packssdw mm6, mm6
        packuswb mm6, mm6
        movd    eax, mm6
        mov     word ptr [edi + 2*edx], ax  /* line 2 */
        add     edi, 2
        add     ecx, 2
        cmp     ecx, 8
        jne     NextTwoColumns
        emms
    }
}

/* The odd numbers and 2 and 6 for the second direction in Transform8x8, multiplied and with 3 bits cut off: mm4 to mm7, mm3 and mm2. */
#define BEGIN_COLUMNS(Number1, Number7, Number5, Number3, Number6, Number2) \
    __asm movd mm4, dword ptr Number1 \
    __asm pcmpeqb mm1, mm1 \
    __asm psrld mm1, 31 \
    __asm movd mm5, dword ptr Number7 \
    __asm pslld mm1, 2 \
    __asm movq mm0, mm4 \
    __asm paddw mm0, mm5 \
    __asm punpcklwd mm4, mm0 \
    __asm punpcklwd mm5, mm0 \
    __asm movq mm0, g_Turn17 \
    __asm pmaddwd mm4, mm0 \
    __asm paddd mm4, mm1 \
    __asm movq mm0, g_Turn71 \
    __asm pmaddwd mm5, mm0 \
    __asm movd mm6, dword ptr Number5 \
    __asm paddd mm5, mm1 \
    __asm psrad mm4, 3 \
    __asm movd mm7, dword ptr Number3 \
    __asm psrad mm5, 3 \
    __asm movq mm0, mm6 \
    __asm paddw mm0, mm7 \
    __asm punpcklwd mm6, mm0 \
    __asm punpcklwd mm7, mm0 \
    __asm movq mm0, g_Turn53 \
    __asm pmaddwd mm6, mm0 \
    __asm paddd mm6, mm1 \
    __asm movq mm0, g_Turn35 \
    __asm pmaddwd mm7, mm0 \
    __asm movd mm2, dword ptr Number6 \
    __asm paddd mm7, mm1 \
    __asm psrad mm6, 3 \
    __asm movd mm3, dword ptr Number2 \
    __asm psrad mm7, 3 \
    __asm movq mm0, mm2 \
    __asm paddw mm0, mm3 \
    __asm punpcklwd mm2, mm0 \
    __asm punpcklwd mm3, mm0 \
    __asm movq mm0, g_Turn62 \
    __asm pmaddwd mm2, mm0 \
    __asm paddd mm2, mm1 \
    __asm movq mm0, g_Turn26 \
    __asm pmaddwd mm3, mm0 \
    __asm paddd mm3, mm1 \
    __asm psrad mm2, 3 \
    __asm psrad mm3, 3

/* The square of differences of a block that is made from the frame before: 64 words in, 64 words out.
   The numbers are held column by column as in the other routine, the differences line by line.
   Lines: one bit for each line, the first one lowest: it has more than its first number (ReadSquare gives this). The bits are looked at in pairs.
   Two lines without more need no first direction, only a copy; if no line has more, all columns of the result are alike, and the second direction is
   done once and repeated. */
void __stdcall Transform8x8(short *pOut, short *pIn, DWORD Lines)
{
    BYTE Buffer[192];
    __int64 Keep;
    BYTE *pBetween = Buffer;

    __asm {
        mov     esi, pIn
        mov     edi, pBetween
        mov     ecx, -4  /* four times two lines */
        xor     ebx, ebx  /* stays 0 as long as no line has more than its first number */
    NextTwoRows:
        mov     eax, Lines
        shr     Lines, 2
        and     eax, 3
        test    eax, eax
        jne     HasMore
        movd    mm2, dword ptr [esi + 4*ecx + 10h]  /* the first number of each, times 8, eight times */
        psllw   mm2, 3
        punpcklwd mm2, mm2
        movq    mm1, mm2
        punpckldq mm2, mm2
        movq    [edi], mm2
        punpckhdq mm1, mm1
        movq    [edi + 8], mm2
        psrlq   mm0, 32  /* nobody reads mm0 after this */
        movq    [edi + 16], mm1
        inc     ecx
        movq    [edi + 24], mm1
        lea     edi, [edi + 32]
        jge     SecondDirection
        jmp     NextTwoRows
    HasMore:
        lea     eax, [esi + 4*ecx]
        movq    mm4, [eax + 20h]  /* number 1 */
        movq    mm5, [eax + 80h]  /* number 7 */
        movq    mm6, [eax + 60h]  /* number 5 */
        movq    mm7, [eax + 40h]  /* number 3 */
        movq    mm3, [eax + 30h]  /* number 2 */
        movq    mm2, [eax + 70h]  /* number 6 */
        mov     ebx, esi
        movq    mm0, mm4
        paddw   mm0, mm5
        punpcklwd mm4, mm0
        punpcklwd mm5, mm0
        movq    mm1, g_Turn17
        movq    mm0, mm6
        pmaddwd mm4, mm1
        movq    mm1, g_Turn71
        paddw   mm0, mm7
        punpcklwd mm6, mm0
        pmaddwd mm5, mm1
        punpcklwd mm7, mm0
        movq    mm1, g_Turn53
        movq    mm0, mm3
        pmaddwd mm6, mm1
        movq    mm1, g_Turn35
        paddw   mm0, mm2
        punpcklwd mm3, mm0
        pmaddwd mm7, mm1
        punpcklwd mm2, mm0
        movq    mm1, g_Turn26
        pmaddwd mm3, mm1
        movq    mm0, mm6
        movq    mm1, g_Turn62
        paddd   mm6, mm4
        pmaddwd mm2, mm1
        psubd   mm4, mm0
        movq    mm0, mm7
        paddd   mm7, mm5
        psubd   mm5, mm0
        movq    mm0, mm5
        paddd   mm5, mm4
        psubd   mm4, mm0
        MM5_AND_MM4_TIMES_181

        movd    mm0, dword ptr [esi + 4*ecx + 10h]  /* number 0 */
        lea     eax, [esi + 4*ecx]
        movq    [edi + 4], mm4
        punpcklwd mm0, mm0
        pslld   mm0, 16
        psrad   mm0, 5
        movq    mm1, g_Round8
        paddd   mm0, mm1
        movd    mm1, dword ptr [eax + 50h]  /* number 4 */
        punpcklwd mm1, mm1
        pslld   mm1, 16
        psrad   mm1, 5
        FINISH_TWO_ROWS
        jl      NextTwoRows

    SecondDirection:
        test    ebx, ebx
        je      OnlyFirst
        xor     ecx, ecx
    NextTwoColumns:
        mov     esi, pBetween
        mov     edi, pOut
        lea     edi, [edi + 2*ecx]
        mov     edx, 16
        BEGIN_COLUMNS([esi + 2*ecx + 10h], [esi + 2*ecx + 70h], [esi + 2*ecx + 50h], [esi + 2*ecx + 30h], [esi + 2*ecx + 60h], [esi + 2*ecx + 20h])
        MIDDLE_OF_COLUMNS([esi + 2*ecx], [esi + 2*ecx + 40h])
        movd    dword ptr [edi], mm6  /* line 0 */
        lea     ebx, [edi + 8*edx]
        sub     ebx, edx
        packssdw mm3, mm3
        movd    dword ptr [ebx], mm3  /* line 7 */
        movq    mm6, Keep
        movq    mm1, mm4
        psubd   mm4, mm7
        psrad   mm4, 14
        paddd   mm7, mm1
        psrad   mm7, 14
        packssdw mm4, mm4
        movd    dword ptr [edi + 4*edx], mm4  /* line 4 */
        lea     ebx, [edi + 2*edx]
        movq    mm1, mm2
        packssdw mm7, mm7
        movd    dword ptr [ebx + edx], mm7  /* line 3 */
        psubd   mm2, mm5
        psrad   mm2, 14
        paddd   mm5, mm1
        psrad   mm5, 14
        lea     ebx, [ebx + 2*edx]
        packssdw mm2, mm2
        movd    dword ptr [ebx + 2*edx], mm2  /* line 6 */
        movq    mm3, mm0
        psubd   mm0, mm6
        packssdw mm5, mm5
        movd    dword ptr [edi + edx], mm5  /* line 1 */
        psrad   mm0, 14
        paddd   mm6, mm3
        psrad   mm6, 14
        packssdw mm0, mm0
        movd    dword ptr [ebx + edx], mm0  /* line 5 */
        add     ecx, 2
        cmp     ecx, 8
        packssdw mm6, mm6
        movd    dword ptr [edi + 2*edx], mm6  /* line 2 */
        jne     NextTwoColumns
        jmp     Done

    OnlyFirst:  /* all columns are alike: two of them are worked out, and each line is that value eight times */
        mov     esi, pBetween
        mov     edi, pOut
        mov     edx, 16
        BEGIN_COLUMNS([esi + 10h], [esi + 70h], [esi + 50h], [esi + 30h], [esi + 60h], [esi + 20h])
        MIDDLE_OF_COLUMNS([esi], [esi + 40h])
        movq    [edi], mm6
        lea     ebx, [edi + 8*edx]
        sub     ebx, edx
        movq    [edi + 8], mm6
        packssdw mm3, mm3
        movq    [ebx], mm3
        movq    mm6, Keep
        movq    mm1, mm4
        movq    [ebx + 8], mm3
        psubd   mm4, mm7
        psrad   mm4, 14
        paddd   mm7, mm1
        psrad   mm7, 14
        packssdw mm4, mm4
        movq    [edi + 4*edx], mm4
        lea     ebx, [edi + 2*edx]
        movq    mm1, mm2
        movq    [edi + 4*edx + 8], mm4
        psubd   mm2, mm5
        packssdw mm7, mm7
        movq    [ebx + edx], mm7
        psrad   mm2, 14
        paddd   mm5, mm1
        movq    [ebx + edx + 8], mm7
        psrad   mm5, 14
        lea     ebx, [ebx + 2*edx]
        packssdw mm2, mm2
        movq    [ebx + 2*edx], mm2
        packssdw mm5, mm5
        movq    [ebx + 2*edx + 8], mm2
        movq    mm3, mm0
        psubd   mm0, mm6
        movq    [edi + edx], mm5
        psrad   mm0, 14
        paddd   mm6, mm3
        movq    [edi + edx + 8], mm5
        psrad   mm6, 14
        packssdw mm0, mm0
        movq    [ebx + edx], mm0
        movq    [ebx + edx + 8], mm0
        packssdw mm6, mm6
        movq    [edi + 2*edx], mm6
        movq    [edi + 2*edx + 8], mm6
    Done:
        emms
    }
}
