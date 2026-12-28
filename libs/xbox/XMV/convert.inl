/* The two routines for one format of the surface: 32-bit pixels, with alpha 255 (WITH_ALPHA) or with 0 in its place. convert.c takes this file twice;
   in the program both stand in full. CONVERT_BLOCK and CONVERT_PICTURE are their names. */

/* One block of a frame (16 by 16 pixels, luma and two chroma planes), as red, green and blue; each value of U and V serves 2 by 2 pixels, without a
   filter between them. MMX and SSE: most likely hand-written assembly in the original as well. The part FourPoints is reached by a jump and goes back
   through an address in ebx, which no compiler does. The caller sets beforehand: mm4 = 0; mm5, mm6, mm7 and xmm4 to xmm7 = the numbers that
   CONVERT_PICTURE lists. */
void __stdcall CONVERT_BLOCK(const BYTE *pY, const BYTE *pU, const BYTE *pV, int PitchY, int PitchUV, BYTE *pPoints, int PitchPoints)
{
    __asm {
        mov     esi, pY
        mov     edi, pPoints
        mov     ecx, pU
        mov     edx, pV
        mov     eax, 16  /* 8 times two lines, each in two halves */
    NextHalf:
        movd    mm0, dword ptr [ecx]  /* four pixels of U; the first two as floats, each twice, into xmm1 */
        punpcklbw mm0, mm4
        movq    mm3, mm0
        punpcklwd mm0, mm4
        paddd   mm0, mm6
        cvtpi2ps xmm1, mm0
        shufps  xmm1, xmm1, 0x50
        movd    mm0, dword ptr [edx]  /* the same of V, into xmm2 */
        punpcklbw mm0, mm4
        movq    mm1, mm0
        punpcklwd mm0, mm4
        paddd   mm0, mm6
        cvtpi2ps xmm2, mm0
        shufps  xmm2, xmm2, 0x50
        punpckhwd mm3, mm1  /* the other two of both wait in mm3 */

        movd    mm0, dword ptr [esi]  /* upper line, pixels 0 to 3 */
        mov     ebx, offset Done0
        jmp     FourPoints
    Done0:
        movq    qword ptr [edi], mm0
        movq    qword ptr [edi + 8], mm1

        mov     ebx, PitchY  /* lower line, pixels 0 to 3 */
        movd    mm0, dword ptr [esi + ebx]
        mov     ebx, offset Done1
        jmp     FourPoints
    Done1:
        mov     ebx, PitchPoints
        movq    qword ptr [edi + ebx], mm0
        movq    qword ptr [edi + ebx + 8], mm1

        movq    mm0, mm3  /* the other two of U */
        pslld   mm0, 16
        psrld   mm0, 16
        paddd   mm0, mm6
        cvtpi2ps xmm1, mm0
        shufps  xmm1, xmm1, 0x50
        psrld   mm3, 16  /* and of V */
        paddd   mm3, mm6
        cvtpi2ps xmm2, mm3
        shufps  xmm2, xmm2, 0x50

        movd    mm0, dword ptr [esi + 4]  /* upper line, pixels 4 to 7 */
        mov     ebx, offset Done2
        jmp     FourPoints
    Done2:
        movq    qword ptr [edi + 16], mm0
        movq    qword ptr [edi + 24], mm1

        mov     ebx, PitchY  /* lower line, pixels 4 to 7 */
        movd    mm0, dword ptr [esi + ebx + 4]
        mov     ebx, offset Done3
        jmp     FourPoints
    Done3:
        mov     ebx, PitchPoints
        movq    qword ptr [edi + ebx + 16], mm0
        movq    qword ptr [edi + ebx + 24], mm1

        dec     eax
        jz      Finished
        mov     ebx, eax
        and     ebx, 1
        jz      NextLines
        add     edi, 32  /* the right half of the same two lines */
        add     esi, 8
        add     ecx, 4
        add     edx, 4
        jmp     NextHalf
    NextLines:
        mov     ebx, PitchPoints
        lea     edi, [edi + ebx * 2 - 32]
        mov     ebx, PitchY
        lea     esi, [esi + ebx * 2 - 8]
        mov     ebx, PitchUV
        lea     ecx, [ecx + ebx - 4]
        lea     edx, [edx + ebx - 4]
        jmp     NextHalf

/* In: mm0 four pixels of luma, xmm1 U, xmm2 V, ebx where to go back to. Out: mm0 and mm1, two pixels each (blue lowest, then green, red, alpha) */
    FourPoints:
        punpcklbw mm0, mm4
        paddw   mm0, mm7
        pshufw  mm1, mm0, 0xfa
        pshufw  mm0, mm0, 0x50
        pmaddwd mm0, mm5
        pmaddwd mm1, mm5
        cvtpi2ps xmm0, mm0
        cvtpi2ps xmm3, mm1
        shufps  xmm0, xmm3, 0x44  /* luma of the four pixels */

        movaps  xmm3, xmm1  /* blue. With alpha: 255, made by shifting the -16 of mm7 */
        mulps   xmm3, xmm4
        addps   xmm3, xmm0
#ifdef WITH_ALPHA
        movq    mm0, mm7
        pslld   mm0, 20
        cvtps2pi mm2, xmm3
        psrad   mm2, 15
        packssdw mm2, mm4
        packuswb mm2, mm4
        punpcklbw mm2, mm4
        punpcklwd mm2, mm4
        por     mm0, mm2
        movq    mm1, mm7
        pslld   mm1, 20
        shufps  xmm3, xmm3, 0x2e
        cvtps2pi mm2, xmm3
        psrad   mm2, 15
        packssdw mm2, mm4
        packuswb mm2, mm4
        punpcklbw mm2, mm4
        punpcklwd mm2, mm4
        por     mm1, mm2
#else
        cvtps2pi mm0, xmm3
        psrad   mm0, 15
        packssdw mm0, mm4
        packuswb mm0, mm4
        punpcklbw mm0, mm4
        punpcklwd mm0, mm4
        shufps  xmm3, xmm3, 0x2e
        cvtps2pi mm1, xmm3
        psrad   mm1, 15
        packssdw mm1, mm4
        packuswb mm1, mm4
        punpcklbw mm1, mm4
        punpcklwd mm1, mm4
#endif

        movaps  xmm3, xmm2  /* red */
        mulps   xmm3, xmm7
        addps   xmm3, xmm0
        cvtps2pi mm2, xmm3
        psrad   mm2, 15
        packssdw mm2, mm4
        packuswb mm2, mm4
        punpcklbw mm2, mm4
        punpcklwd mm2, mm4
        psllq   mm2, 16
        por     mm0, mm2
        shufps  xmm3, xmm3, 0x2e
        cvtps2pi mm2, xmm3
        psrad   mm2, 15
        packssdw mm2, mm4
        packuswb mm2, mm4
        punpcklbw mm2, mm4
        punpcklwd mm2, mm4
        psllq   mm2, 16
        por     mm1, mm2

        movaps  xmm3, xmm2  /* green */
        mulps   xmm3, xmm5
        addps   xmm0, xmm3
        movaps  xmm3, xmm1
        mulps   xmm3, xmm6
        addps   xmm0, xmm3
        cvtps2pi mm2, xmm0
        psrad   mm2, 15
        packssdw mm2, mm4
        packuswb mm2, mm4
        punpcklbw mm2, mm4
        punpcklwd mm2, mm4
        psllq   mm2, 8
        por     mm0, mm2
        shufps  xmm0, xmm0, 0x2e
        cvtps2pi mm2, xmm0
        psrad   mm2, 15
        packssdw mm2, mm4
        packuswb mm2, mm4
        punpcklbw mm2, mm4
        punpcklwd mm2, mm4
        psllq   mm2, 8
        por     mm1, mm2
        jmp     ebx

    Finished:
    }
}

/* A whole frame. It consists of whole blocks; what lies right of Width and below Height is not written. pPoints: the surface, PitchPoints bytes for
   each line. With y = 1.164 * (Y - 16): red = y + 1.596 * (V - 128), green = y - 0.813 * (V - 128) - 0.391 * (U - 128), blue = y + 2.018 * (U - 128):
   the usual factors for video (BT.601), times 32768. */
void __stdcall CONVERT_PICTURE(DWORD BlocksPerRow, DWORD BlockRows, const BYTE *pY, const BYTE *pU, const BYTE *pV, DWORD Width, DWORD Height, BYTE *pPoints, int PitchPoints)
{
    DWORD PitchY = BlocksPerRow * 16;
    DWORD PitchUV = BlocksPerRow * 8;
    DWORD CutRight = PitchY - Width;
    DWORD CutBottom = BlockRows * 16 - Height;
    int NextRow = PitchPoints - BlocksPerRow * 64;

    DWORD Brightness[2] = { 0x400054fb, 0x400054fb };   /* 38139, that is 1.164 times 32768, is too large for a signed 16-bit number. So it stands in
                                                           two parts, 0x54fb and 0x4000, whose products pmaddwd adds */
    DWORD Middle[2] = { -128, -128 };
    DWORD Black[2] = { 0xfff0fff0, 0xfff0fff0 };        /* four times -16 */
    /* The next ones are floats, written as their bits: the program sets them as whole numbers. They are 32768 times the factor */
    DWORD BlueFromU[4] = { 0x47812700, 0x47812700, 0x47812700, 0x47812700 };        /*  66126 */
    DWORD GreenFromV[4] = { 0xc6d02000, 0xc6d02000, 0xc6d02000, 0xc6d02000 };       /* -26640 */
    DWORD GreenFromU[4] = { 0xc6483000, 0xc6483000, 0xc6483000, 0xc6483000 };       /* -12812 */
    DWORD RedFromV[4] = { 0x474c4a00, 0x474c4a00, 0x474c4a00, 0x474c4a00 };         /*  52298 */

    DWORD Points[256];
    DWORD x, y, Columns, Lines;

    __asm {
        pxor    mm4, mm4
        movq    mm5, Brightness
        movq    mm6, Middle
        movq    mm7, Black
        movups  xmm4, BlueFromU
        movups  xmm5, GreenFromV
        movups  xmm6, GreenFromU
        movups  xmm7, RedFromV
    }

    while (BlockRows) {
        BlockRows--;
        for (x = BlocksPerRow; x;) {
            x--;
            if ((!x && CutRight) || (!BlockRows && CutBottom)) {        /* only a part of this block is wanted */
                CONVERT_BLOCK(pY, pU, pV, PitchY, PitchUV, (BYTE *)Points, 64);

                Columns = 16;
                Lines = 16;
                if (!x)
                    Columns -= CutRight;
                if (!BlockRows)
                    Lines -= CutBottom;
                for (y = 0; y < Lines; y++)
                    memcpy(pPoints + y * PitchPoints, Points + y * 16, Columns * 4);
            } else {
                CONVERT_BLOCK(pY, pU, pV, PitchY, PitchUV, pPoints, PitchPoints);
            }
            pY += 16;
            pU += 8;
            pV += 8;
            pPoints += 64;
        }
        pY += PitchY * 15;
        pU += PitchUV * 7;
        pV += PitchUV * 7;
        pPoints += PitchPoints * 15 + NextRow;
    }

    __asm emms
}
