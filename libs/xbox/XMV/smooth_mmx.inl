/* Smooths the edge between two squares, so that one does not see the squares in the frame.
   MMX: most likely hand-written assembly in the original as well. The names are ours. smooth.c takes this file in: the callers stand there, and they
   count on edx being left alone by SmoothAcross. Both do the same with the eight pixels v0 to v7 that lie across the edge (which is between v3 and
   v4):
     a = (2 v2 - 5 v3 + 5 v4 - 2 v5 + 4) / 8    how rough it is at the edge
     b and c, the same from v0 to v3 and from v4 to v7: how rough it is on the two sides
     if |a| is below the limit and one side is smoother than the edge, v3 and v4 move towards each other by 5/8 of (|a| - the smallest), at most by
     half of their distance. */
#include "xmv_mmx.h"

const __int64 g_Words4 = 0x0004000400040004, g_Words5 = 0x0005000500050005;

/* An edge that lies across the frame, four pixels at once. pEdge: the first line below the edge; Points: how long the edge is, in pixels.
   A shift to the right by 16 fills a word with its sign; xor with that and then minus that gives the number without its sign, or gives the sign back. */
void __stdcall SmoothAcross(BYTE *pEdge, int Pitch, int Limit, int Points)
{
    pEdge -= 3 * Pitch;             /* the line of v1 */
    Points >>= 2;
    __asm {
        mov     eax, Pitch
        mov     esi, pEdge
        mov     ecx, Points
        mov     ebx, eax
        neg     ebx
    NextFourPoints:
        lea     edi, [esi + 4*eax]
        add     edi, eax  /* the line of v6 */
        pxor    mm7, mm7
        movq    mm6, g_Words5
        movq    mm5, g_Words4
        movd    mm0, dword ptr [esi + ebx]  /* v0 */
        punpcklbw mm0, mm7
        paddw   mm0, mm0
        movd    mm1, dword ptr [esi]  /* v1 */
        punpcklbw mm1, mm7
        pmullw  mm1, mm6
        psubw   mm0, mm1
        movd    mm1, dword ptr [esi + eax]  /* v2 */
        punpcklbw mm1, mm7
        movq    mm2, mm1
        pmullw  mm1, mm6
        paddw   mm0, mm1
        movd    mm1, dword ptr [esi + 2*eax]  /* v3 */
        punpcklbw mm1, mm7
        psubw   mm0, mm1
        psubw   mm0, mm1
        paddw   mm0, mm5
        psraw   mm0, 3  /* b */
        paddw   mm2, mm2
        pmullw  mm1, mm6
        psubw   mm2, mm1
        movd    mm1, dword ptr [edi + 2*ebx]  /* v4 */
        punpcklbw mm1, mm7
        movq    mm3, mm1
        pmullw  mm1, mm6
        paddw   mm1, mm2
        movd    mm2, dword ptr [edi + ebx]  /* v5 */
        punpcklbw mm2, mm7
        psubw   mm1, mm2
        psubw   mm1, mm2
        paddw   mm1, mm5
        psraw   mm1, 3  /* a */
        paddw   mm3, mm3
        pmullw  mm2, mm6
        psubw   mm3, mm2
        movd    mm2, dword ptr [edi]  /* v6 */
        punpcklbw mm2, mm7
        pmullw  mm2, mm6
        paddw   mm2, mm3
        movd    mm3, dword ptr [edi + eax]  /* v7 */
        punpcklbw mm3, mm7
        psubw   mm2, mm3
        psubw   mm2, mm3
        paddw   mm2, mm5
        psraw   mm2, 3  /* c */

        movq    mm5, mm1
        psraw   mm5, 16  /* the sign of a */
        movq    mm3, mm0  /* |b| */
        psraw   mm3, 16
        pxor    mm0, mm3
        psubw   mm0, mm3
        movq    mm3, mm1  /* mm4 = |a| */
        movq    mm4, mm1
        psraw   mm3, 16
        pxor    mm4, mm3
        psubw   mm4, mm3
        movq    mm3, mm2  /* |c| */
        psraw   mm3, 16
        pxor    mm2, mm3
        psubw   mm2, mm3
        movq    mm3, mm4  /* the smallest of the three */
        pcmpgtw mm3, mm0
        pand    mm0, mm3
        pandn   mm3, mm4
        por     mm0, mm3
        movq    mm3, mm2
        pcmpgtw mm3, mm0
        pand    mm0, mm3
        pandn   mm3, mm2
        por     mm0, mm3
        pxor    mm0, mm5  /* with the sign of a */
        psubw   mm0, mm5
        movd    mm5, Limit
        punpcklwd mm5, mm5
        punpckldq mm5, mm5
        movq    mm6, mm5
        pcmpgtw mm6, mm4  /* where |a| is below the limit */

        psubw   mm0, mm1  /* 5/8 of (the smallest - a), towards 0 */
        pmullw  mm0, g_Words5
        movq    mm5, mm0
        psraw   mm5, 16
        pxor    mm0, mm5
        psubw   mm0, mm5
        psraw   mm0, 3
        pxor    mm0, mm5
        psubw   mm0, mm5

        movd    mm3, dword ptr [esi + 2*eax]  /* half of v3 - v4; v3 stays in mm4, v4 in mm7 */
        punpcklbw mm3, mm7
        movq    mm4, mm3
        movd    mm2, dword ptr [edi + 2*ebx]
        punpcklbw mm2, mm7
        movq    mm7, mm2
        psubw   mm3, mm2
        pxor    mm3, mm5
        psubw   mm3, mm5
        psraw   mm3, 1
        pxor    mm3, mm5
        psubw   mm3, mm5
        movq    mm5, mm3  /* both as seen from the sign of v3 - v4 */
        psraw   mm5, 16
        pxor    mm3, mm5
        psubw   mm3, mm5
        pxor    mm0, mm5
        psubw   mm0, mm5
        movq    mm2, mm3  /* not more than that half */
        pcmpgtw mm2, mm0
        pand    mm0, mm2
        pandn   mm2, mm3
        por     mm0, mm2
        pxor    mm2, mm2  /* not below 0 */
        pcmpgtw mm2, mm0
        pandn   mm2, mm0
        pxor    mm2, mm5
        psubw   mm2, mm5
        pand    mm2, mm6
        psubw   mm4, mm2  /* the new v3 and v4 */
        paddw   mm7, mm2
        packuswb mm4, mm4
        movd    dword ptr [esi + 2*eax], mm4
        packuswb mm7, mm7
        movd    dword ptr [edi + 2*ebx], mm7
        add     esi, 4
        dec     ecx
        jne     NextFourPoints
        emms
    }
}

/* An edge that goes down the frame, line by line. pEdge: five pixels to the left of the edge; Lines: how long the edge is. */
void __stdcall SmoothAlong(BYTE *pEdge, int Pitch, int Limit, int Lines)
{
    __int64 TwoLessFive = 0xfffb0002fffb0002;               /*  2, -5,  2, -5 */
    __int64 FiveLessTwo = 0xfffe0005fffe0005;               /*  5, -2,  5, -2 */
    __int64 AllFour = 0xfffe0005fffb0002;                   /*  2, -5,  5, -2 */
    __int64 Fours = 0x0000000400000004, Fives = 0x0000000500000005;

    __asm {
        mov     esi, pEdge
        mov     edi, Lines
        mov     eax, Pitch
        pxor    mm7, mm7
    NextLine:
        movzx   ecx, [esi + 4]  /* v3 */
        mov     eax, ecx
        movzx   ebx, [esi + 5]  /* v4 */
        movq    mm0, [esi + 1]  /* v0 to v7 */
        movq    mm5, TwoLessFive
        movq    mm6, FiveLessTwo
        movq    mm1, mm0
        punpcklbw mm1, mm7
        pmaddwd mm1, mm5
        movq    mm2, mm0
        psrlq   mm2, 16
        punpcklbw mm2, mm7
        movq    mm3, mm2
        pmaddwd mm2, mm6
        paddd   mm1, mm2
        paddd   mm1, Fours
        psrad   mm1, 3  /* b, a */
        pxor    mm6, mm6
        pcmpgtb mm6, mm1  /* the signs; this compares single bytes, further down it is pcmpgtd */
        pxor    mm1, mm6
        psubd   mm1, mm6
        movq    mm4, mm1
        psrlq   mm1, 32
        movd    edx, mm1
        cmp     edx, Limit  /* |a| */
        jge     LeaveIt
        sub     eax, ebx  /* half of |v3 - v4|; edx keeps the sign */
        cdq
        xor     eax, edx
        sub     eax, edx
        shr     eax, 1
        test    eax, eax
        je      LeaveIt
        movq    mm3, mm0
        punpckhbw mm3, mm7
        pmaddwd mm3, AllFour  /* c */
        movq    mm2, mm3
        psrlq   mm2, 32
        paddd   mm3, mm2
        paddd   mm3, Fours
        psrad   mm3, 3
        movq    mm2, mm1
        pxor    mm5, mm5  /* |c| */
        pcmpgtd mm5, mm3
        pxor    mm3, mm5
        psubd   mm3, mm5
        movq    mm5, mm2  /* the smallest of the three */
        pcmpgtd mm5, mm3
        pand    mm3, mm5
        pandn   mm5, mm2
        por     mm3, mm5
        movq    mm5, mm4
        pcmpgtd mm5, mm3
        pand    mm3, mm5
        pandn   mm5, mm4
        por     mm3, mm5
        psubd   mm3, mm1
        pxor    mm4, mm4
        pcmpgtd mm4, mm3
        pxor    mm3, mm4
        psubd   mm3, mm4
        pmaddwd mm3, Fives  /* 5/8 of (the smallest - |a|), towards 0 */
        psrad   mm3, 3
        pxor    mm3, mm4
        psubd   mm3, mm4
        psrlq   mm6, 32  /* turned by the sign of a and by that of v3 - v4 */
        pxor    mm3, mm6
        psubd   mm3, mm6
        movd    mm5, edx
        pxor    mm3, mm5
        psubd   mm3, mm5
        movd    mm0, eax  /* not more than the half, not below 0 */
        movq    mm1, mm0
        pcmpgtd mm1, mm3
        pand    mm3, mm1
        pandn   mm1, mm0
        por     mm3, mm1
        pxor    mm1, mm1
        pcmpgtd mm1, mm3
        pandn   mm1, mm3
        pxor    mm1, mm5
        psubd   mm1, mm5
        movd    eax, mm1
        sub     ecx, eax  /* the new v3 and v4 */
        add     ebx, eax
        mov     [esi + 4], cl
        mov     [esi + 5], bl
    LeaveIt:
        mov     eax, Pitch
        add     esi, eax
        dec     edi
        jne     NextLine
        emms
    }
}
