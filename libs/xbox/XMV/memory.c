/* Sets memory to zero: ZeroMemory as many bytes as asked, the others as many as their name says. The names are ours. The functions for a fixed size
   (MMX, the last one SSE) were most likely hand-written assembly in the original as well. */
#include "decoder.h"

void __fastcall ZeroMemory(void *pWhere, DWORD Bytes)
{
    memset(pWhere, 0, Bytes);
}

__declspec(naked) void __fastcall Zero32(void *pWhere)
{
    __asm {
        pxor    mm0, mm0
        movq    [ecx], mm0
        movq    [ecx + 8], mm0
        movq    [ecx + 16], mm0
        movq    [ecx + 24], mm0
        emms
        ret
    }
}

__declspec(naked) void __fastcall Zero64(void *pWhere)
{
    __asm {
        pxor    mm0, mm0
        movq    [ecx], mm0
        movq    [ecx + 8], mm0
        movq    [ecx + 16], mm0
        movq    [ecx + 24], mm0
        movq    [ecx + 32], mm0
        movq    [ecx + 40], mm0
        movq    [ecx + 48], mm0
        movq    [ecx + 56], mm0
        emms
        ret
    }
}

__declspec(naked) void __fastcall Zero128(void *pWhere)
{
    __asm {
        pxor    mm0, mm0
        movq    [ecx], mm0
        movq    [ecx + 8], mm0
        movq    [ecx + 16], mm0
        movq    [ecx + 24], mm0
        movq    [ecx + 32], mm0
        movq    [ecx + 40], mm0
        movq    [ecx + 48], mm0
        movq    [ecx + 56], mm0
        movq    [ecx + 64], mm0
        movq    [ecx + 72], mm0
        movq    [ecx + 80], mm0
        movq    [ecx + 88], mm0
        movq    [ecx + 96], mm0
        movq    [ecx + 104], mm0
        movq    [ecx + 112], mm0
        movq    [ecx + 120], mm0
        emms
        ret
    }
}

/* pWhere must stand on a 16-byte boundary. */
__declspec(naked) void __fastcall Zero256(void *pWhere)
{
    __asm {
        xorps   xmm0, xmm0
        movaps  [ecx], xmm0
        movaps  [ecx + 16], xmm0
        movaps  [ecx + 32], xmm0
        movaps  [ecx + 48], xmm0
        movaps  [ecx + 64], xmm0
        movaps  [ecx + 80], xmm0
        movaps  [ecx + 96], xmm0
        movaps  [ecx + 112], xmm0
        add     ecx, 128
        movaps  [ecx], xmm0
        movaps  [ecx + 16], xmm0
        movaps  [ecx + 32], xmm0
        movaps  [ecx + 48], xmm0
        movaps  [ecx + 64], xmm0
        movaps  [ecx + 80], xmm0
        movaps  [ecx + 96], xmm0
        movaps  [ecx + 112], xmm0
        emms
        ret
    }
}
