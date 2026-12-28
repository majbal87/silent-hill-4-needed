/* One helper of otherkey.c for the squares of 8 by 8 pixels. The name is ours. */
#include "segments.h"

/* Adds one value, dc, to the 64 differences of a square and writes them as pixels, held between 0 and 255: for a square whose prediction is the same
   everywhere. Pitch: of pDestination. MMX: most likely hand-written assembly in the original as well: the compiler does not make such code from plain
   C. */
void __stdcall AddDCToBlock(int dc, short *pSource, unsigned char *pDestination, int Pitch)
{
    __asm {
        mov ecx, 8
        movd mm1, dc
        punpcklwd mm1, mm1
        punpcklwd mm1, mm1
        mov eax, Pitch
        mov edx, pDestination
        mov ebx, pSource
    NextLine:
        movq mm2, [ebx]
        paddw mm2, mm1
        movq mm3, [ebx + 8]
        paddw mm3, mm1
        packuswb mm2, mm3
        movq [edx], mm2
        add edx, eax
        add ebx, 16
        dec ecx
        jne NextLine
        emms
    }
}
