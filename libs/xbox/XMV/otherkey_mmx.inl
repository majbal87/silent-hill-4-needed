/* For the second kind of key picture: squares that are predicted from the pixels along their upper and left edge. PredictEdges and MixEdges together
   make WAY_MIX, MeanAdd makes WAY_DOWN with the differences added, and MeasureEdges tells DecodeOtherSquare how much the pixels around a square differ.
   MMX: most likely hand-written assembly in the original as well. The names are ours. otherkey.c takes this file in: the callers stand there, and
   they count on what registers these leave alone. pAbove is the line above the square (8 pixels and 4 or more to the right of them), pLeft points
   behind the column on its left, which the caller has copied so that it stands upwards: pLeft[-1] is the uppermost pixel. */
#include "xmv_mmx.h"

/* For each pixel of the square: how much the line above and the column on the left count, in 65536ths. By line and column of the square. */
short g_Weights[8][8][2] = {
    { { 640, 640 }, { 669, 480 }, { 708, 354 }, { 748, 257 }, { 792, 198 }, { 760, 143 }, { 808, 101 }, { 772, 72 } },
    { { 480, 669 }, { 537, 537 }, { 598, 416 }, { 661, 316 }, { 719, 250 }, { 707, 185 }, { 768, 134 }, { 745, 97 } },
    { { 354, 708 }, { 416, 598 }, { 488, 488 }, { 564, 388 }, { 634, 317 }, { 642, 241 }, { 716, 179 }, { 706, 132 } },
    { { 257, 748 }, { 316, 661 }, { 388, 564 }, { 469, 469 }, { 543, 395 }, { 571, 311 }, { 655, 238 }, { 660, 180 } },
    { { 198, 792 }, { 250, 719 }, { 317, 634 }, { 395, 543 }, { 469, 469 }, { 507, 380 }, { 597, 299 }, { 616, 231 } },
    { { 161, 855 }, { 206, 788 }, { 266, 710 }, { 340, 623 }, { 411, 548 }, { 455, 455 }, { 548, 366 }, { 576, 288 } },
    { { 122, 972 }, { 159, 914 }, { 211, 842 }, { 276, 758 }, { 341, 682 }, { 389, 584 }, { 483, 483 }, { 520, 390 } },
    { { 110, 1172 }, { 144, 1107 }, { 193, 1028 }, { 254, 932 }, { 317, 846 }, { 366, 731 }, { 458, 611 }, { 499, 499 } },
};

/* Smooths both edges for MixEdges. Each pixel becomes the sum of all pixels of its edge, with less weight the further they are: 1 for itself, 165/256
   for the next one, and half of that for each two further. Before[n] holds what pixels 2n - 2 and 2n - 1 and those before them give, After[n] what 2n
   and 2n + 1 and those after them give, each for both edges. pAcross, pDown: 16 times the sums, for the line and the column. A value is also written
   before the first and after the eighth. */
void __stdcall PredictEdges(const BYTE *pAbove, const BYTE *pLeft, short *pAcross, short *pDown)
{
    __int64 Before[5], After[5];
    short Above[16], Left[16];
    short *pAboveWords = Above, *pLeftWords = Left;
    __int64 *pBefore = Before, *pAfter = After;

    Before[0] = 0;

    __asm {
        mov     esi, pAboveWords
        mov     edi, pLeftWords
        mov     edx, pAbove
        pxor    mm0, mm0
        movq    mm1, [edx]
        movq    mm2, mm1
        punpcklbw mm1, mm0
        movq    [esi], mm1
        punpckhbw mm2, mm0
        movq    [esi + 8], mm2
        movd    mm1, dword ptr [edx + 8]
        punpcklbw mm1, mm0
        movq    [esi + 16], mm1
        mov     edx, pLeft  /* the column stands upwards in memory: turn it round */
        mov     eax, [edx - 4]
        mov     ebx, [edx - 8]
        bswap   eax
        bswap   ebx
        movd    mm1, eax
        movd    mm2, ebx
        punpcklbw mm1, mm0
        punpcklbw mm2, mm0
        movq    [edi], mm1
        movq    [edi + 8], mm2
        mov     edx, pBefore
        mov     ecx, pAfter

        movd    mm2, dword ptr [esi]  /* pixels 0 and 1 of both edges: the column in the low half, the line in the high half */
        movd    mm1, dword ptr [edi]
        punpckldq mm1, mm2
        psllw   mm1, 4  /* 16 times */
        movq    mm7, mm1
        movq    [edx + 8], mm1
        psraw   mm1, 1
        movd    mm2, dword ptr [esi + 4]  /* 2 and 3 */
        movd    mm6, dword ptr [edi + 4]
        punpckldq mm6, mm2
        psllw   mm6, 4
        paddw   mm1, mm6
        movq    [edx + 16], mm1
        psraw   mm1, 1
        movd    mm2, dword ptr [esi + 8]  /* 4 and 5 */
        movd    mm5, dword ptr [edi + 8]
        punpckldq mm5, mm2
        psllw   mm5, 4
        paddw   mm1, mm5
        movq    [edx + 24], mm1
        psraw   mm1, 1
        movd    mm2, dword ptr [esi + 12]  /* 6 and 7 */
        movd    mm4, dword ptr [edi + 12]
        punpckldq mm4, mm2
        psllw   mm4, 4
        paddw   mm1, mm4
        movq    mm2, mm4
        movq    [edx + 32], mm1
        psraw   mm2, 1  /* and back from the end */
        paddw   mm5, mm2
        movq    [ecx + 16], mm5
        psraw   mm5, 1
        paddw   mm6, mm5
        movq    [ecx + 8], mm6
        psraw   mm6, 1
        paddw   mm7, mm6
        movq    [ecx], mm7
        movd    mm2, dword ptr [esi + 16]  /* 8 to 11: only the line above goes that far */
        pxor    mm1, mm1
        punpckldq mm1, mm2
        psllw   mm1, 3
        paddw   mm4, mm1
        movq    [ecx + 24], mm4
        psllw   mm1, 1
        movd    mm2, dword ptr [esi + 20]
        pxor    mm4, mm4
        punpckldq mm4, mm2
        psllw   mm4, 3
        paddw   mm1, mm4
        movq    [ecx + 32], mm1

        mov     eax, 0800080h
        movd    mm3, eax
        punpcklwd mm3, mm0  /* twice 128, one half before 8 bits are cut off; also tells the even words from the odd ones */
        xor     ebx, ebx
        mov     esi, pDown
        mov     edi, pAcross
    NextTwo:
        movq    mm7, [ecx + 8*ebx]
        movq    mm6, [edx + 8*ebx]
        movq    mm5, mm7
        movq    mm4, mm6
        paddw   mm7, mm6
        movq    mm6, mm7
        punpcklwd mm7, mm0
        punpckhwd mm6, mm0
        movq    mm1, mm7  /* times 165 = 1 + 4 + 16 + 16 + 128 */
        movq    mm2, mm6
        pslld   mm1, 2
        pslld   mm2, 2
        paddd   mm7, mm1
        paddd   mm6, mm2
        pslld   mm1, 2
        pslld   mm2, 2
        paddd   mm7, mm1
        paddd   mm6, mm2
        paddd   mm7, mm1
        paddd   mm6, mm2
        paddd   mm7, mm1
        paddd   mm6, mm2
        pslld   mm1, 3
        pslld   mm2, 3
        paddd   mm7, mm1
        paddd   mm6, mm2
        paddd   mm7, mm3
        paddd   mm6, mm3
        psrad   mm7, 8
        psrad   mm6, 8
        packssdw mm7, mm6
        movq    mm1, mm3  /* the even words: After + Before / 2, the odd ones: Before + After / 2 */
        movq    mm6, mm5
        pcmpgtw mm1, mm0
        pand    mm6, mm1
        movq    mm2, mm1
        pandn   mm2, mm4
        por     mm6, mm2
        movq    mm2, mm1
        pand    mm4, mm1
        pandn   mm1, mm5
        por     mm1, mm4
        psraw   mm1, 1
        paddw   mm6, mm1
        movq    mm5, mm6  /* and these change places */
        psrlq   mm5, 16
        pand    mm5, mm2
        psllq   mm6, 16
        pandn   mm2, mm6
        por     mm2, mm5
        paddw   mm7, mm2
        movd    dword ptr [esi + 4*ebx - 2], mm7  /* pixels 2n - 1 and 2n: begins one before the first and ends one after the last */
        psrlq   mm7, 32
        movd    dword ptr [edi + 4*ebx - 2], mm7
        inc     ebx
        cmp     ebx, 5
        jl      NextTwo
        emms
    }
}

/* Makes the square from the two smoothed edges. */
void __stdcall MixEdges(const short *pAcross, const short *pDown, BYTE *pNew, int Pitch)
{
    const short *pWeights = &g_Weights[0][0][0];

    __asm {
        mov     eax, 32768  /* one half before 16 bits are cut off */
        movd    mm7, eax
        punpckldq mm7, mm7
        xor     ecx, ecx
        pxor    mm0, mm0
        mov     edi, pAcross
        mov     esi, pWeights
        mov     edx, pNew
    NextLine:
        mov     eax, pDown
        mov     ax, [eax + 2*ecx]
        movd    mm2, eax
        punpcklwd mm2, mm2  /* the one value of the column for this line */
        movq    mm1, [esi]
        movd    mm3, dword ptr [edi]
        punpcklwd mm3, mm2  /* above, left, above, left */
        pmaddwd mm3, mm1
        paddd   mm3, mm7
        psrad   mm3, 16
        movq    mm1, [esi + 8]
        movd    mm4, dword ptr [edi + 4]
        punpcklwd mm4, mm2
        pmaddwd mm4, mm1
        paddd   mm4, mm7
        psrad   mm4, 16
        packssdw mm3, mm4
        packuswb mm3, mm3
        movd    dword ptr [edx], mm3
        movq    mm1, [esi + 16]
        movd    mm3, dword ptr [edi + 8]
        punpcklwd mm3, mm2
        pmaddwd mm3, mm1
        paddd   mm3, mm7
        psrad   mm3, 16
        movq    mm1, [esi + 24]
        movd    mm4, dword ptr [edi + 12]
        punpcklwd mm4, mm2
        pmaddwd mm4, mm1
        paddd   mm4, mm7
        psrad   mm4, 16
        packssdw mm3, mm4
        packuswb mm3, mm3
        movd    dword ptr [edx + 4], mm3
        add     esi, 32
        add     edx, Pitch
        inc     ecx
        cmp     ecx, 8
        jne     NextLine
        emms
    }
}

/* What the pixels along both edges are like: the distance from the darkest to the brightest, and their sum, which is added to *pSum. pLeft: the
   lowest of the eight. */
void __stdcall MeasureEdges(const BYTE *pAbove, const BYTE *pLeft, int *pRange, int *pSum)
{
    int Sum, Range;

    __asm {
        pxor    mm0, mm0
        mov     esi, pAbove
        mov     edi, pLeft
        mov     eax, 080808080h
        movd    mm7, eax  /* 128 is taken off, because MMX only compares numbers with a sign */
        punpcklbw mm7, mm7
        movq    mm1, [esi]
        movq    mm2, [edi]
        psubb   mm1, mm7
        psubb   mm2, mm7
        movq    mm3, mm1
        movq    mm4, mm2
        movq    mm5, mm3
        pcmpgtb mm1, mm2  /* pixel by pixel: the greater one into mm5, the smaller one into mm4 */
        movq    mm7, mm1
        pand    mm5, mm1
        pand    mm4, mm1
        pandn   mm1, mm2
        pandn   mm7, mm3
        por     mm5, mm1
        por     mm4, mm7
        pxor    mm6, mm6
        pcmpeqb mm6, mm6
        pxor    mm1, mm1
        psubb   mm1, mm4
        paddb   mm1, mm6  /* -1 - the smaller one: from here on the greatest is wanted of both */
        movq    mm4, mm1
        punpckldq mm4, mm5
        punpckhdq mm1, mm5
        movq    mm7, mm1
        pcmpgtb mm7, mm4
        pand    mm1, mm7
        pandn   mm7, mm4
        por     mm1, mm7
        movq    mm7, mm1  /* the greatest of four, of two, of one */
        psrld   mm1, 16
        movq    mm4, mm1
        pcmpgtb mm4, mm7
        pand    mm1, mm4
        pandn   mm4, mm7
        por     mm1, mm4
        movq    mm7, mm1
        psrld   mm1, 8
        movq    mm4, mm1
        pcmpgtb mm4, mm7
        pand    mm1, mm4
        pandn   mm4, mm7
        por     mm1, mm4
        pslld   mm1, 24
        psrad   mm1, 24
        movq    mm4, mm1
        psrlq   mm4, 32
        paddd   mm1, mm4
        movd    ebx, mm1
        inc     ebx  /* greatest + (-1 - smallest) + 1 */
        mov     Range, ebx
        movd    mm7, eax  /* the sum of the 16 pixels */
        punpcklbw mm7, mm7
        paddb   mm2, mm7
        paddb   mm3, mm7
        movq    mm1, mm3
        punpcklbw mm1, mm0
        punpckhbw mm3, mm0
        paddw   mm3, mm1
        movq    mm1, mm2
        punpcklbw mm1, mm0
        punpckhbw mm2, mm0
        paddw   mm2, mm1
        paddw   mm2, mm3
        movq    mm3, mm2
        psrlq   mm3, 32
        paddw   mm2, mm3
        movq    mm3, mm2
        psrlq   mm3, 16
        paddw   mm2, mm3
        movd    eax, mm2
        shl     eax, 16
        shr     eax, 16
        mov     Sum, eax
        emms
    }
    *pSum += Sum;
    *pRange = Range;
}

/* As MixEdges, and the 64 differences are added. pAbove and pLeft are not used. */
void __stdcall MixEdgesAdd(const BYTE *pAbove, const BYTE *pLeft, const short *pAcross, const short *pDown, const short *pDifference, BYTE *pNew, int Pitch)
{
    const short *pWeights = &g_Weights[0][0][0];

    __asm {
        mov     eax, 32768
        movd    mm7, eax
        punpckldq mm7, mm7
        xor     ecx, ecx
        pxor    mm0, mm0
        mov     edi, pAcross
        mov     esi, pWeights
        mov     edx, pNew
        mov     ebx, pDifference
    NextLine:
        mov     eax, pDown
        mov     ax, [eax + 2*ecx]
        movd    mm2, eax
        punpcklwd mm2, mm2
        movq    mm5, [ebx]
        movq    mm1, [esi]
        movd    mm3, dword ptr [edi]
        punpcklwd mm3, mm2
        pmaddwd mm3, mm1
        paddd   mm3, mm7
        psrad   mm3, 16
        movq    mm1, [esi + 8]
        movd    mm4, dword ptr [edi + 4]
        punpcklwd mm4, mm2
        pmaddwd mm4, mm1
        paddd   mm4, mm7
        psrad   mm4, 16
        packssdw mm3, mm4
        paddw   mm3, mm5
        packuswb mm3, mm3
        movd    dword ptr [edx], mm3
        movq    mm5, [ebx + 8]
        movq    mm1, [esi + 16]
        movd    mm3, dword ptr [edi + 8]
        punpcklwd mm3, mm2
        pmaddwd mm3, mm1
        paddd   mm3, mm7
        psrad   mm3, 16
        movq    mm1, [esi + 24]
        movd    mm4, dword ptr [edi + 12]
        punpcklwd mm4, mm2
        pmaddwd mm4, mm1
        paddd   mm4, mm7
        psrad   mm4, 16
        packssdw mm3, mm4
        paddw   mm3, mm5
        packuswb mm3, mm3
        movd    dword ptr [edx + 4], mm3
        add     esi, 32
        add     ebx, 16
        add     edx, Pitch
        inc     ecx
        cmp     ecx, 8
        jne     NextLine
        emms
    }
}

/* All eight lines are the mean of the two lines above the square, plus the differences. */
void __stdcall MeanAdd(const BYTE *pAbove, const short *pDifference, BYTE *pNew, int Pitch)
{
    __asm {
        mov     esi, pAbove
        pxor    mm0, mm0
        pcmpeqw mm5, mm5  /* four times -1: taking it off adds 1 */
        movq    mm7, [esi]
        movq    mm1, [esi + 16]  /* the line above that; the caller keeps the two 16 bytes apart */
        movq    mm6, mm7
        movq    mm2, mm1
        punpcklbw mm7, mm0
        punpcklbw mm1, mm0
        punpckhbw mm6, mm0
        paddw   mm7, mm1
        punpckhbw mm2, mm0
        psubw   mm7, mm5
        paddw   mm6, mm2
        psraw   mm7, 1
        psubw   mm6, mm5
        mov     ecx, 4
        psraw   mm6, 1
        mov     eax, Pitch
        mov     edx, pNew
        mov     ebx, pDifference
    NextTwoLines:
        movq    mm2, [ebx]
        paddw   mm2, mm7
        movq    mm3, [ebx + 8]
        paddw   mm3, mm6
        packuswb mm2, mm3
        movq    [edx], mm2
        add     edx, eax
        movq    mm2, [ebx + 16]
        paddw   mm2, mm7
        movq    mm3, [ebx + 24]
        paddw   mm3, mm6
        packuswb mm2, mm3
        movq    [edx], mm2
        add     ebx, 32
        add     edx, eax
        dec     ecx
        jne     NextTwoLines
        emms
    }
}
