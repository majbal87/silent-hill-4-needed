/* x3d_vec4.cpp: vectors of four numbers, for AMD's 3DNow!. After the library's code; assembly there too (x3d.h says by what signs, and what the instructions do). Whatever the SDK says of the functions without x3d_
 * holds for these */
#include "x3d.h"

/* pOut = V * M */
__declspec(naked) D3DXVECTOR4 *WINAPI x3d_D3DXVec4Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV, const D3DXMATRIX *pM)
{
    __asm {
        femms
        mov       eax, [esp + 4]          ; pOut
        mov       edx, [esp + 12]         ; pM
        mov       ecx, [esp + 8]          ; pV
        movq      mm0, [ecx]
        movq      mm1, mm0
        punpckldq mm0, mm0                ; (x, x)
        punpckhdq mm1, mm1                ; (y, y)
        movq      mm2, [ecx + 8]
        movq      mm3, mm2
        punpckldq mm2, mm2                ; (z, z)
        punpckhdq mm3, mm3                ; (w, w)
        movq      mm4, mm0
        pfmul     mm0, [edx]              ; M's rows times x, y, z, w: first halves in mm0 to mm3, second halves in mm4 to mm7
        movq      mm5, mm1
        pfmul     mm1, [edx + 16]
        movq      mm6, mm2
        pfmul     mm2, [edx + 32]
        movq      mm7, mm3
        pfmul     mm3, [edx + 48]
        pfadd     mm0, mm1
        pfmul     mm4, [edx + 8]
        pfadd     mm2, mm3
        pfmul     mm5, [edx + 24]
        pfmul     mm6, [edx + 40]
        pfmul     mm7, [edx + 56]
        pfadd     mm0, mm2                ; (X, Y)
        pfadd     mm4, mm5
        pfadd     mm6, mm7
        pfadd     mm4, mm6                ; (Z, W)
        movq      [eax], mm0
        movq      [eax + 8], mm4
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}

/* pOut = pV, one unit long. One that is too short becomes 0 */
__declspec(naked) D3DXVECTOR4 *WINAPI x3d_D3DXVec4Normalize(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV)
{
    __asm {
        femms
        mov       ecx, [esp + 8]          ; pV
        movq      mm0, [ecx]              ; (x, y)
        movq      mm1, mm0
        movq      mm2, [ecx + 8]          ; (z, w)
        movq      mm3, mm2
        pfmul     mm0, mm0
        pfmul     mm2, mm2
        pfadd     mm0, mm2
        pfacc     mm0, mm0                ; x * x + y * y + z * z + w * w
        mov       eax, [esp + 4]          ; pOut
        movq      mm5, mm0
        pfrsqrt   mm4, mm0                ; 1 / length, 15 bits of it
        pfcmpgt   mm5, const3dn_FltMin    ; is there a length?
        movq      mm2, mm4
        pfmul     mm2, mm4
        pfrsqit1  mm0, mm2                ; two steps make 24 bits of them
        pand      mm1, mm5                ; too short: the answer is 0
        pand      mm3, mm5
        pfrcpit2  mm0, mm4
        pfmul     mm1, mm0
        pfmul     mm3, mm0
        movq      [eax], mm1
        movq      [eax + 8], mm3
        femms
        ret       8
    }
}

/* The vector that is perpendicular to U, V and W (pV1, pV2, pV3) in four dimensions. It takes the six products of two that V and W give,
 *   A = Vx Wy - Vy Wx   B = Vx Wz - Vz Wx   C = Vx Ww - Vw Wx   D = Vy Wz - Vz Wy   E = Vy Ww - Vw Wy   F = Vz Ww - Vw Wz
 * and then   X = F Uy - E Uz + D Uw   Y = -F Ux + C Uz - B Uw   Z = E Ux - C Uy + A Uw   W = -D Ux + B Uy - A Uz */
__declspec(naked) D3DXVECTOR4 *WINAPI x3d_D3DXVec4Cross(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3)
{
    __asm {
        push      ebx                     ; the third argument register; so all arguments stand 4 further away
        femms
        mov       ebx, [esp + 12]         ; pV1
        mov       ecx, [esp + 16]         ; pV2
        mov       edx, [esp + 20]         ; pV3
        mov       eax, [esp + 8]          ; pOut
        movq      mm0, [ecx]              ; (Vx, Vy)
        movq      mm1, [edx]              ; (Wx, Wy)
        movq      mm2, [ecx + 8]          ; (Vz, Vw)
        movq      mm3, [edx + 8]          ; (Wz, Ww)
        movq      mm4, mm3
        movq      mm6, mm2
        punpckhdq mm4, mm4                ; (Ww, Ww)
        punpckhdq mm6, mm6                ; (Vw, Vw)
        movq      mm5, mm2
        movq      mm7, mm3
        punpckldq mm5, mm5
        punpckldq mm7, mm7
        punpckhdq mm5, mm0                ; (Vz, Vy)
        punpckhdq mm7, mm1                ; (Wz, Wy)
        pfmul     mm4, mm5
        pfmul     mm6, mm7
        pfsub     mm4, mm6                ; (F, E)

        ; D and C
        movq      mm5, mm0
        punpckhdq mm5, mm2                ; (Vy, Vw)
        movq      mm6, mm3
        punpckldq mm6, mm1                ; (Wz, Wx)
        pfmul     mm5, mm6
        movq      mm6, mm1
        punpckhdq mm6, mm3                ; (Wy, Ww)
        movq      mm7, mm2
        punpckldq mm7, mm0                ; (Vz, Vx)
        pfmul     mm6, mm7
        pfsub     mm5, mm6                ; (D, -C)

        ; B and A
        movq      mm6, mm1
        punpckldq mm6, mm6                ; (Wx, Wx)
        punpckldq mm2, mm2
        punpckhdq mm2, mm0                ; (Vz, Vy)
        punpckldq mm3, mm3
        punpckldq mm0, mm0                ; (Vx, Vx)
        pfmul     mm6, mm2
        punpckhdq mm3, mm1                ; (Wz, Wy)
        pfmul     mm0, mm3
        pfsub     mm6, mm0                ; (-B, -A)

        ; X and Y
        movq      mm0, [ebx]              ; (Ux, Uy)
        movq      mm1, [ebx + 8]          ; (Uz, Uw)
        movq      mm7, g_negate_high
        movq      mm2, mm4
        movq      mm3, mm0
        punpckldq mm2, mm2
        punpckldq mm3, mm3
        pxor      mm2, mm7                ; (F, -F)
        punpckhdq mm0, mm3                ; (Uy, Ux)
        pfmul     mm2, mm0                ; (F Uy, -F Ux)
        movq      mm0, mm7
        movq      mm3, mm4
        movq      mm7, mm5
        punpckhdq mm3, mm3
        punpckhdq mm7, mm7
        punpckldq mm3, mm5                ; (E, D)
        punpckldq mm7, mm6                ; (-C, -B)
        pfmul     mm3, mm1
        pfmul     mm7, mm1
        pxor      mm3, mm0                ; (E Uz, -D Uw)
        pxor      mm7, mm0                ; (-C Uz, B Uw)
        pfacc     mm3, mm7                ; (E Uz - D Uw, -C Uz + B Uw)
        movq      mm7, mm0
        movq      mm0, [ebx]
        pfsub     mm2, mm3
        movq      [eax], mm2              ; X, Y

        ; Z and W
        punpckhdq mm4, mm5
        pxor      mm4, mm7                ; (E, C)
        movq      mm2, mm5
        psrlq     mm7, 32                 ; now it turns the low half round
        punpckldq mm2, mm6
        pxor      mm2, mm7                ; (-D, -B)
        punpckhdq mm6, mm6
        movq      mm3, mm1
        punpckldq mm3, mm3
        pxor      mm6, mm7                ; (A, -A)
        punpckhdq mm1, mm3                ; (Uw, Uz)
        psllq     mm7, 32                 ; and the high one again
        pfmul     mm4, mm0
        pfmul     mm2, mm0
        pfmul     mm1, mm6
        pxor      mm4, mm7                ; (E Ux, -C Uy)
        pxor      mm2, mm7                ; (-D Ux, B Uy)
        pfacc     mm4, mm2                ; (E Ux - C Uy, -D Ux + B Uy)
        pfadd     mm1, mm4
        movq      [eax + 8], mm1          ; Z, W
        femms
        pop       ebx
        ret       16
    }
}

/* pOut = V1 + f * (V2 - V1) + g * (V3 - V1) */
__declspec(naked) D3DXVECTOR4 *WINAPI x3d_D3DXVec4BaryCentric(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT f, FLOAT g)
{
    __asm {
        mov       edx, [esp + 12]         ; pV2
        mov       ecx, [esp + 16]         ; pV3
        mov       eax, [esp + 8]          ; pV1
        movq      mm0, [edx]
        movq      mm1, [edx + 8]
        movq      mm2, [ecx]
        movq      mm3, [ecx + 8]
        movq      mm4, [eax]
        movq      mm5, [eax + 8]
        movd      mm6, [esp + 20]         ; f
        movd      mm7, [esp + 24]         ; g
        pfsub     mm0, mm4                ; V2 - V1
        pfsub     mm1, mm5
        mov       eax, [esp + 4]          ; pOut
        pfsub     mm2, mm4                ; V3 - V1
        pfsub     mm3, mm5
        punpckldq mm6, mm6                ; (f, f)
        punpckldq mm7, mm7                ; (g, g)
        pfmul     mm0, mm6
        pfmul     mm1, mm6
        pfmul     mm2, mm7
        pfadd     mm0, mm4
        pfmul     mm3, mm7
        pfadd     mm1, mm5
        pfadd     mm0, mm2
        pfadd     mm1, mm3
        movq      [eax], mm0
        movq      [eax + 8], mm1
        femms
        ret       24
    }
}

/* A point on Hermite's curve from pV1 to pV2 with the tangents pT1 and pT2 */
__declspec(naked) D3DXVECTOR4 *WINAPI x3d_D3DXVec4Hermite(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pT1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pT2, FLOAT s)
{
    __asm {
        femms
        movd      mm0, [esp + 24]         ; s
        X3D_HERMITE_WEIGHTS                     ; mm2, mm6, mm1, mm7: the weights of V1, T1, V2, T2
        mov       eax, [esp + 20]         ; pT2
        mov       ecx, [esp + 16]         ; pV2
        mov       edx, [esp + 12]         ; pT1

        ; each weight into both halves, times its point: first halves in mm7, mm1, mm6, mm2, second halves in mm5, mm0, mm4, mm3
        punpckldq mm7, mm7
        punpckldq mm1, mm1
        punpckldq mm6, mm6
        punpckldq mm2, mm2
        movq      mm5, mm7
        pfmul     mm7, [eax]
        movq      mm0, mm1
        pfmul     mm1, [ecx]
        pfmul     mm5, [eax + 8]
        pfmul     mm0, [ecx + 8]
        mov       ecx, [esp + 8]          ; pV1
        mov       eax, [esp + 4]          ; pOut
        movq      mm4, mm6
        pfmul     mm6, [edx]
        movq      mm3, mm2
        pfmul     mm2, [ecx]
        pfmul     mm4, [edx + 8]
        pfmul     mm3, [ecx + 8]

        ; the sums
        pfadd     mm1, mm7
        pfadd     mm0, mm5
        pfadd     mm2, mm6
        pfadd     mm3, mm4
        pfadd     mm1, mm2
        pfadd     mm0, mm3
        movq      [eax], mm1
        movq      [eax + 8], mm0
        femms
        ret       24
    }
}

/* A point on the Catmull-Rom curve from pV1 to pV2; pV0 and pV3 are the points before and after. The weights and their steps are those of x3d_D3DXVec2CatmullRom */
__declspec(naked) D3DXVECTOR4 *WINAPI x3d_D3DXVec4CatmullRom(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV0, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT s)
{
    __asm {
        ; the four weights
        movd      mm0, [esp + 24]         ; s
        mov       edx, [esp + 8]          ; pV0
        movq      mm1, mm0
        punpckldq mm0, mm0                ; (s, s)
        pfmul     mm0, mm0
        punpckldq mm1, const3dn_1_1       ; (s, 1)
        pfmul     mm0, mm1                ; (s^3, s^2)
        movq      mm3, mm1
        pfmul     mm1, mm1
        pxor      mm7, mm7
        pfsub     mm0, mm1                ; (s^3 - s^2, s^2 - 1)
        punpckldq mm1, mm1
        movq      mm4, mm0
        punpckldq mm3, mm3
        pfmul     mm0, const3dn_3_2       ; (3s^3 - 3s^2, 2s^2 - 2)
        movq      mm5, mm0
        punpckldq mm0, mm4                ; (3s^3 - 3s^2, s^3 - s^2)
        pxor      mm3, const3dn_SignBitHi ; (s, -s)
        punpckhdq mm5, mm7
        pfadd     mm1, mm3
        pfsub     mm1, mm0                ; (weight of V2, weight of V0)
        mov       ecx, [esp + 12]         ; pV1
        pfsub     mm0, mm5                ; (weight of V1, weight of V3)
        movq      mm2, mm1

        ; each weight into both halves, times its point: first halves in mm1, mm0, mm2, mm3, second halves in mm4, mm5, mm6, mm7
        punpckhdq mm1, mm1
        movq      mm3, mm0
        punpckldq mm0, mm0
        mov       eax, [esp + 16]         ; pV2
        punpckldq mm2, mm2
        movq      mm4, mm1
        pfmul     mm1, [edx]
        punpckhdq mm3, mm3
        movq      mm5, mm0
        pfmul     mm0, [ecx]
        movq      mm6, mm2
        pfmul     mm2, [eax]
        movq      mm7, mm3
        pfmul     mm4, [edx + 8]
        mov       edx, [esp + 20]         ; pV3
        pfmul     mm5, [ecx + 8]
        pfadd     mm0, mm1
        pfmul     mm6, [eax + 8]
        mov       eax, [esp + 4]          ; pOut
        pfadd     mm4, mm5
        pfadd     mm0, mm2
        pfmul     mm3, [edx]
        movq      mm1, const3dn_halves    ; all this was twice the result
        pfadd     mm0, mm3
        pfmul     mm7, [edx + 8]
        pfadd     mm4, mm6
        pfmul     mm0, mm1
        pfadd     mm4, mm7
        movq      [eax], mm0
        pfmul     mm4, mm1
        movq      [eax + 8], mm4
        femms
        ret       24
    }
}
