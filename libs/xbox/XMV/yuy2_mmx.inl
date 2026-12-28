/* One block of a frame (16 by 16 pixels, luma and two chroma planes) into a surface of the format YUY2: four bytes Y U Y V for each two pixels; two
   lines share their chroma. MMX: most likely hand-written assembly in the original as well. The caller does the emms. The name is ours. convert.c
   takes this file in; ConvertToYUY2 stands there. */
#include "xmv_mmx.h"

void __stdcall ConvertBlockToYUY2(const BYTE *pY, const BYTE *pU, const BYTE *pV, int PitchY, int PitchUV, BYTE *pPoints, int PitchPoints)
{
    __asm {
        mov     esi, pY
        mov     edi, pPoints
        mov     ecx, pU
        mov     edx, pV
        mov     eax, 8  /* 8 times two lines */
    NextTwoLines:
        /* the chroma of the 16 pixels, each in its place, zeros where the luma goes: mm4, mm5, mm6, mm7 */
        movq    mm2, [ecx]
        movq    mm3, [edx]
        pxor    mm4, mm4
        pxor    mm6, mm6
        pxor    mm0, mm0
        pxor    mm1, mm1
        punpcklbw mm4, mm2
        punpckhbw mm6, mm2
        movq    mm5, mm4
        movq    mm7, mm6
        punpckhwd mm5, mm0
        punpckhwd mm7, mm0
        punpcklwd mm4, mm0
        punpcklwd mm6, mm0
        pxor    mm2, mm2
        add     ecx, PitchUV
        add     edx, PitchUV
        punpcklbw mm0, mm3
        punpcklwd mm1, mm0
        punpckhwd mm2, mm0
        por     mm4, mm1
        por     mm5, mm2
        movq    mm0, [esi]
        movq    mm1, [esi + 8]
        pxor    mm2, mm2
        punpckhbw mm2, mm3
        pxor    mm3, mm3
        punpcklwd mm3, mm2
        por     mm6, mm3
        pxor    mm3, mm3
        punpckhwd mm3, mm2
        por     mm7, mm3
        add     esi, PitchY
        pxor    mm2, mm2  /* the luma between them, first line */
        movq    mm3, mm0
        punpcklbw mm0, mm2
        por     mm0, mm4
        movq    [edi], mm0
        punpckhbw mm3, mm2
        por     mm3, mm5
        movq    [edi + 8], mm3
        movq    mm3, mm1
        punpcklbw mm1, mm2
        por     mm1, mm6
        movq    [edi + 16], mm1
        punpckhbw mm3, mm2
        por     mm3, mm7
        movq    [edi + 24], mm3
        movq    mm0, [esi]
        movq    mm1, [esi + 8]
        add     edi, PitchPoints
        pxor    mm2, mm2  /* second line */
        movq    mm3, mm0
        punpcklbw mm0, mm2
        por     mm0, mm4
        movq    [edi], mm0
        punpckhbw mm3, mm2
        por     mm3, mm5
        movq    [edi + 8], mm3
        movq    mm3, mm1
        punpcklbw mm1, mm2
        por     mm1, mm6
        movq    [edi + 16], mm1
        punpckhbw mm3, mm2
        por     mm3, mm7
        movq    [edi + 24], mm3
        add     esi, PitchY
        add     edi, PitchPoints
        dec     eax
        jne     NextTwoLines
    }
}
