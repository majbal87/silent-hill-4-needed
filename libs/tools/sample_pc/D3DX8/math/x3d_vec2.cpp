/* x3d_vec2.cpp: vectors of two numbers with AMD's 3DNow! instructions, which work on two floats at a time. After the library's code (AMD wrote this part for Microsoft, by the folder psgp\x3d in the
 * library's records). Written by hand in the original too: the functions have no frame, fetch the same argument twice, and this compiler never writes 3DNow! by itself. Begun: one function of seven. */
#include <windows.h>
#include <mmintrin.h>
#include <d3dx8.h>

extern const __m64 const3dn_FltMin;     /* the smallest length whose reciprocal is still a number, twice */

__declspec(naked) D3DXVECTOR2 *WINAPI x3d_D3DXVec2Normalize(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV)
{
    __asm {
        mov     edx, [esp + 8]
        movq    mm0, [edx]
        movq    mm1, mm0
        pfmul   mm0, mm0
        mov     eax, [esp + 4]
        pfacc   mm0, mm0                ; x * x + y * y
        movq    mm2, mm0
        pfrsqrt mm4, mm0                ; 1 / root, 15 bits of it
        pfcmpgt mm2, const3dn_FltMin
        movq    mm5, mm4
        pfmul   mm4, mm4
        pfrsqit1 mm4, mm0               ; two steps make 24 bits of them
        pand    mm1, mm2                ; too short: the answer is 0, 0
        pfrcpit2 mm4, mm5
        pfmul   mm1, mm4
        movq    [eax], mm1
        femms
        ret     8
    }
}
