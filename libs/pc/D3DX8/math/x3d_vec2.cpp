/* x3d_vec2.cpp: vectors of two numbers, for AMD's 3DNow!. After the library's code; assembly there too (x3d.h says by what signs, and what the instructions do). Whatever the SDK says of the functions without x3d_
 * holds for these */
#include "x3d.h"

/* pOut = (x, y, 0, 1) * M */
__declspec(naked) D3DXVECTOR4 *WINAPI x3d_D3DXVec2Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    __asm {
        femms
        mov       eax, [esp + 8]          ; pV
        mov       edx, [esp + 12]         ; pM
        mov       ecx, [esp + 4]          ; pOut
        movq      mm0, [eax]              ; (x, y)
        movq      mm1, mm0
        punpckldq mm0, mm0                ; (x, x)
        punpckhdq mm1, mm1                ; (y, y)
        movq      mm3, mm0
        pfmul     mm0, [edx]
        movq      mm4, mm1
        pfmul     mm1, [edx + 16]
        pfadd     mm0, [edx + 48]         ; the third row counts nothing (z = 0), the fourth once (w = 1)
        pfmul     mm3, [edx + 8]
        pfmul     mm4, [edx + 24]
        pfadd     mm0, mm1                ; (X, Y)
        pfadd     mm3, [edx + 56]
        pfadd     mm3, mm4                ; (Z, W)
        movq      [ecx], mm0
        movq      [ecx + 8], mm3
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}

/* pOut = (x, y, 0, 0) * M, without its Z and W: a direction, so M's fourth row does not count */
__declspec(naked) D3DXVECTOR2 *WINAPI x3d_D3DXVec2TransformNormal(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    __asm {
        femms
        mov       eax, [esp + 8]          ; pV
        mov       edx, [esp + 12]         ; pM
        mov       ecx, [esp + 4]          ; pOut
        movq      mm0, [eax]
        movq      mm1, mm0
        punpckldq mm0, mm0                ; (x, x)
        punpckhdq mm1, mm1                ; (y, y)
        movq      mm3, mm0                ; nothing uses these two copies: left over from D3DXVec2Transform, and so in the library
        pfmul     mm0, [edx]
        movq      mm4, mm1
        pfmul     mm1, [edx + 16]
        pfadd     mm0, mm1                ; (X, Y)
        movq      [ecx], mm0
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}

/* pOut = (x, y, 0, 1) * M, divided by its W */
__declspec(naked) D3DXVECTOR2 *WINAPI x3d_D3DXVec2TransformCoord(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM)
{
    __asm {
        femms
        mov       eax, [esp + 8]          ; pV
        mov       edx, [esp + 12]         ; pM
        mov       ecx, [esp + 4]          ; pOut
        movq      mm0, [eax]
        movq      mm1, mm0
        punpckldq mm0, mm0                ; (x, x)
        punpckhdq mm1, mm1                ; (y, y)
        movq      mm3, mm0
        pfmul     mm0, [edx]
        movq      mm4, mm1
        pfmul     mm1, [edx + 16]
        pfadd     mm0, [edx + 48]
        pfmul     mm3, [edx + 8]
        pfmul     mm4, [edx + 24]
        pfadd     mm0, mm1                ; (X, Y)
        pfadd     mm3, [edx + 56]
        pfadd     mm3, mm4                ; (Z, W)

        ; 1 / W
        punpckhdq mm3, mm3
        pfrcp     mm4, mm3
        pfrcpit1  mm3, mm4
        pfrcpit2  mm3, mm4
        pfmul     mm0, mm3                ; (X / W, Y / W)
        movq      [ecx], mm0
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}

/* A point on Hermite's curve from pV1 to pV2 with the tangents pT1 and pT2 */
__declspec(naked) D3DXVECTOR2 *WINAPI x3d_D3DXVec2Hermite(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pT1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pT2, FLOAT s)
{
    __asm {
        femms
        movd      mm0, [esp + 24]         ; s
        X3D_HERMITE_WEIGHTS                     ; mm2, mm6, mm1, mm7: the weights of V1, T1, V2, T2
        mov       eax, [esp + 4]          ; pOut
        mov       ecx, [esp + 8]          ; pV1

        ; each weight into both halves
        punpckldq mm1, mm1
        mov       edx, [esp + 12]         ; pT1
        punpckldq mm6, mm6
        punpckldq mm7, mm7
        punpckldq mm2, mm2
        pfmul     mm2, [ecx]
        mov       ecx, [esp + 16]         ; pV2
        pfmul     mm6, [edx]
        mov       edx, [esp + 20]         ; pT2
        pfadd     mm2, mm6
        pfmul     mm1, [ecx]
        pfmul     mm7, [edx]
        pfadd     mm1, mm7
        pfadd     mm2, mm1
        movq      [eax], mm2
        femms
        ret       24
    }
}

/* pOut = V1 + f * (V2 - V1) + g * (V3 - V1) */
__declspec(naked) D3DXVECTOR2 *WINAPI x3d_D3DXVec2BaryCentric(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT f, FLOAT g)
{
    __asm {
        mov       edx, [esp + 12]         ; pV2
        mov       ecx, [esp + 16]         ; pV3
        mov       eax, [esp + 8]          ; pV1
        movd      mm6, [esp + 20]         ; f
        movq      mm0, [edx]
        movq      mm2, [ecx]
        movq      mm4, [eax]
        punpckldq mm6, mm6                ; (f, f)
        movd      mm7, [esp + 24]         ; g
        pfsub     mm0, mm4                ; V2 - V1
        mov       eax, [esp + 4]          ; pOut
        punpckldq mm7, mm7                ; (g, g)
        pfmul     mm0, mm6
        pfsub     mm2, mm4                ; V3 - V1
        pfadd     mm4, mm0
        pfmul     mm2, mm7
        pfadd     mm4, mm2
        movq      [eax], mm4
        femms
        ret       24
    }
}

/* pOut = pV, one unit long. One that is too short becomes 0 */
__declspec(naked) D3DXVECTOR2 *WINAPI x3d_D3DXVec2Normalize(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV)
{
    __asm {
        mov       edx, [esp + 8]          ; pV
        movq      mm0, [edx]
        movq      mm1, mm0
        pfmul     mm0, mm0
        mov       eax, [esp + 4]          ; pOut
        pfacc     mm0, mm0                ; x * x + y * y
        movq      mm2, mm0
        pfrsqrt   mm4, mm0                ; 1 / root, 15 bits of it
        pfcmpgt   mm2, const3dn_FltMin    ; is there a length?
        movq      mm5, mm4
        pfmul     mm4, mm4
        pfrsqit1  mm4, mm0                ; two steps make 24 bits of them
        pand      mm1, mm2                ; too short: the answer is 0, 0
        pfrcpit2  mm4, mm5
        pfmul     mm1, mm4
        movq      [eax], mm1
        femms
        ret       8
    }
}

/* A point on the Catmull-Rom curve from pV1 to pV2; pV0 and pV3 are the points before and after. The result is half of
 *   (-s^3 + 2s^2 - s) V0 + (3s^3 - 5s^2 + 2) V1 + (-3s^3 + 4s^2 + s) V2 + (s^3 - s^2) V3 */
__declspec(naked) D3DXVECTOR2 *WINAPI x3d_D3DXVec2CatmullRom(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV0, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT s)
{
    __asm {
        ; the four weights
        movd      mm0, [esp + 24]         ; s
        movq      mm1, mm0
        punpckldq mm0, mm0
        pfmul     mm0, mm0                ; (s^2, s^2)
        punpckldq mm1, const3dn_1_1       ; (s, 1)
        pfmul     mm0, mm1                ; (s^3, s^2)
        movq      mm3, mm1
        pfmul     mm1, mm1                ; (s^2, 1)
        mov       edx, [esp + 8]          ; pV0
        pxor      mm7, mm7
        pfsub     mm0, mm1                ; (s^3 - s^2, s^2 - 1)
        punpckldq mm1, mm1                ; (s^2, s^2)
        movq      mm4, mm0
        punpckldq mm3, mm3                ; (s, s)
        pfmul     mm0, const3dn_3_2       ; (3s^3 - 3s^2, 2s^2 - 2)
        movq      mm5, mm0
        punpckldq mm0, mm4                ; (3s^3 - 3s^2, s^3 - s^2)
        pxor      mm3, const3dn_SignBitHi ; (s, -s)
        punpckhdq mm5, mm7                ; (2s^2 - 2, 0)
        pfadd     mm1, mm3                ; (s^2 + s, s^2 - s)
        mov       ecx, [esp + 12]         ; pV1
        pfsub     mm1, mm0                ; (weight of V2, weight of V0)
        pfsub     mm0, mm5                ; (weight of V1, weight of V3)
        movq      mm2, mm1

        ; each weight into both halves, times its point
        punpckhdq mm1, mm1
        movq      mm3, mm0
        punpckldq mm0, mm0
        mov       eax, [esp + 16]         ; pV2
        punpckldq mm2, mm2
        pfmul     mm1, [edx]
        punpckhdq mm3, mm3
        pfmul     mm0, [ecx]
        pfmul     mm2, [eax]
        pfadd     mm0, mm1
        mov       edx, [esp + 20]         ; pV3
        pfadd     mm4, mm5                ; nothing uses it; it stands so in the library
        mov       eax, [esp + 4]          ; pOut
        pfadd     mm0, mm2
        pfmul     mm3, [edx]
        pfadd     mm0, mm3
        pfmul     mm0, const3dn_halves
        movq      [eax], mm0
        femms
        ret       24
    }
}
