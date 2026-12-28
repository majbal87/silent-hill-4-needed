/* x3d_plane.cpp: planes, a * x + b * y + c * z + d = 0, for AMD's 3DNow!. After the library's code; assembly there too (x3d.h says by what signs, and what the instructions do). Whatever the SDK says of the
 * functions without x3d_ holds for these. The last two, for colours, are not in the game: the linker left them out */
#include "x3d.h"

/* The plane through a point, with its normal: d = -(point . normal) */
__declspec(naked) D3DXPLANE *WINAPI x3d_D3DXPlaneFromPointNormal(D3DXPLANE *pOut, const D3DXVECTOR3 *pPoint, const D3DXVECTOR3 *pNormal)
{
    __asm {
        femms
        mov       eax, [esp + 4]          ; pOut
        mov       edx, [esp + 12]         ; pNormal
        mov       ecx, [esp + 8]          ; pPoint
        movq      mm0, [edx]              ; (a, b)
        movd      mm1, [edx + 8]          ; c
        movq      mm2, [ecx]
        movd      mm3, [ecx + 8]
        pfmul     mm2, mm0
        pfmul     mm3, mm1
        pfacc     mm2, mm2
        pfadd     mm2, mm3                ; point . normal
        movq      [eax], mm0
        pxor      mm2, g_negate_low       ; d
        movd      [eax + 8], mm1
        movd      [eax + 12], mm2
        femms
        ret       12
    }
}

/* The plane through three points. Its normal is P x Q with P = V1 - V2 and Q = V1 - V3, made one unit long */
__declspec(naked) D3DXPLANE *WINAPI x3d_D3DXPlaneFromPoints(D3DXPLANE *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3)
{
    __asm {
        femms
        mov       eax, [esp + 12]         ; pV2
        mov       ecx, [esp + 16]         ; pV3
        mov       edx, [esp + 8]          ; pV1
        movq      mm3, g_negate_high
        movq      mm0, [edx]              ; (V1x, V1y)
        movd      mm1, [edx + 8]          ; V1z
        movq      mm2, mm1
        movq      mm4, mm0
        movd      mm6, [ecx + 8]
        punpckldq mm1, mm1
        punpckldq mm6, [eax + 8]          ; (V3z, V2z)
        pfsub     mm0, [eax]              ; (Px, Py)
        pfsub     mm1, mm6                ; (Qz, Pz)
        pfsub     mm4, [ecx]              ; (Qx, Qy)
        pxor      mm7, mm7
        pfsub     mm7, mm4                ; (-Qx, -Qy)
        movq      mm5, mm0
        punpckhdq mm0, mm7                ; (Py, -Qy)
        pfmul     mm0, mm1                ; (Py Qz, -Pz Qy)
        movq      mm6, mm7
        punpckldq mm6, mm1                ; (-Qx, Qz)
        punpckhdq mm1, mm3
        punpckldq mm1, mm5                ; (Pz, Px)
        pfmul     mm1, mm6                ; (-Pz Qx, Px Qz)
        pfacc     mm0, mm1
        pxor      mm0, mm3                ; (a, b) = (Py Qz - Pz Qy, Pz Qx - Px Qz)
        movq      mm1, mm4
        punpckldq mm4, mm7
        punpckhdq mm1, mm4                ; (Qy, -Qx)
        pfmul     mm1, mm5
        pfacc     mm1, mm1                ; c = Px Qy - Py Qx
        X3D_NORMALIZE(mm0, mm1)
        mov       eax, [esp + 4]          ; pOut
        movq      mm4, mm0
        movq      mm5, mm1

        ; d = -(V1 . normal)
        pfmul     mm0, [edx]
        pfmul     mm1, mm2
        pfacc     mm0, mm0
        pfadd     mm0, mm1
        punpckldq mm5, mm0
        pxor      mm5, mm3                ; (c, d)
        movq      [eax], mm4
        movq      [eax + 8], mm5
        femms
        ret       16
    }
}

/* Where the line through V1 and V2 goes through the plane, N . x + d = 0. NULL if it runs beside it */
__declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXPlaneIntersectLine(D3DXVECTOR3 *pOut, const D3DXPLANE *pP, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2)
{
    __asm {
        ; N . V1 and N . V2; the low half of a sum has x and z, the high half y
        mov       eax, [esp + 8]          ; pP
        mov       edx, [esp + 16]         ; pV2
        movq      mm0, [eax]              ; (a, b)
        movq      mm1, [eax + 8]          ; (c, d)
        mov       ecx, [esp + 12]         ; pV1
        movq      mm4, [edx]
        movd      mm5, [edx + 8]
        movq      mm3, mm1
        movq      mm2, mm0
        movq      mm6, [ecx]
        pfmul     mm2, mm4
        pfmul     mm3, mm5
        movd      mm7, [ecx + 8]
        movq      mm4, mm0
        pfadd     mm2, mm3
        movq      mm5, mm1
        pfmul     mm4, mm6
        pfmul     mm5, mm7
        pfadd     mm4, mm5
        pxor      mm3, mm3
        pfsub     mm4, mm2                ; N . V1 - N . V2, in two parts
        punpckldq mm7, const3dn_1_N1      ; (V1z, 1)
        movq      mm2, mm0
        pfacc     mm4, mm4                ; N . (V1 - V2)
        pfcmpeq   mm3, mm4                ; is it 0?
        movd      eax, mm3
        test      eax, eax
        pfrcp     mm5, mm4                ; it can as well divide meanwhile
        mov       eax, [esp + 4]          ; pOut
        movq      mm3, mm1
        pfmul     mm2, mm6
        je        crosses                 ; the flags are still those of the test
        xor       eax, eax
        femms
        ret       16
crosses:
        ; t = (N . V1 + d) / (N . (V1 - V2)), then V1 + t * (V2 - V1)
        pfmul     mm3, mm7
        pfrcpit1  mm4, mm5
        pfadd     mm2, mm3                ; N . V1 + d, in two parts
        movq      mm3, [edx]
        pfrcpit2  mm4, mm5
        pfacc     mm2, mm2
        movd      mm5, [edx + 8]
        pfsub     mm3, mm6
        pfmul     mm2, mm4                ; t
        pfsub     mm5, mm7
        pfmul     mm3, mm2
        pfmul     mm5, mm2
        pfadd     mm3, mm6
        pfadd     mm5, mm7
        movq      [eax], mm3
        movd      [eax + 8], mm5
        femms
        ret       16
    }
}

/* pOut = pP with a normal one unit long; d shrinks or grows with it. A normal that is too short makes everything 0 */
__declspec(naked) D3DXPLANE *WINAPI x3d_D3DXPlaneNormalize(D3DXPLANE *pOut, const D3DXPLANE *pP)
{
    __asm {
        mov       edx, [esp + 8]          ; pP
        movq      mm0, [edx]              ; (a, b)
        movq      mm2, [edx + 8]          ; (c, d)
        movq      mm1, mm0
        movq      mm3, mm2
        pand      mm2, const3dn_dwordLo   ; d does not count for the length
        pfmul     mm0, mm0
        pfmul     mm2, mm2
        pfadd     mm0, mm2
        pfacc     mm0, mm0                ; a * a + b * b + c * c
        movq      mm5, mm0
        pfrsqrt   mm4, mm0                ; 1 / length, 15 bits of it
        pfcmpgt   mm5, const3dn_FltMin    ; is there a length?
        movq      mm2, mm4
        pfmul     mm2, mm4
        pfrsqit1  mm0, mm2                ; two steps make 24 bits of them
        mov       eax, [esp + 4]          ; pOut
        pand      mm1, mm5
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

/* pOut = pP * M, as if the plane were a vector of four */
__declspec(naked) D3DXPLANE *WINAPI x3d_D3DXPlaneTransform(D3DXPLANE *pOut, const D3DXPLANE *pP, const D3DXMATRIX *pM)
{
    __asm {
        femms
        mov       ecx, [esp + 8]          ; pP
        mov       edx, [esp + 12]         ; pM
        movq      mm0, [ecx]
        movq      mm1, mm0
        punpckldq mm0, mm0                ; (a, a)
        punpckhdq mm1, mm1                ; (b, b)
        movq      mm2, [ecx + 8]
        movq      mm3, mm2
        punpckldq mm2, mm2                ; (c, c)
        punpckhdq mm3, mm3                ; (d, d)
        movq      mm4, mm0
        pfmul     mm0, [edx]              ; M's rows times a, b, c, d: first halves in mm0 to mm3, second halves in mm4 to mm7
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
        mov       eax, [esp + 4]          ; pOut
        pfmul     mm6, [edx + 40]
        pfmul     mm7, [edx + 56]
        pfadd     mm0, mm2
        pfadd     mm4, mm5
        pfadd     mm6, mm7
        pfadd     mm4, mm6
        movq      [eax], mm0
        movq      [eax + 8], mm4
        femms
        ret       12
    }
}

/* Each of red, green and blue moves away from the middle grey: 0.5 + c * (C - 0.5). Alpha stays */
__declspec(naked) D3DXCOLOR *WINAPI x3d_D3DXColorAdjustContrast(D3DXCOLOR *pOut, const D3DXCOLOR *pC, FLOAT c)
{
    __asm {
        femms
        mov       eax, [esp + 4]          ; pOut
        mov       ecx, [esp + 8]          ; pC
        movq      mm0, [ecx]              ; (r, g)
        movq      mm1, [ecx + 8]          ; (b, a)
        movq      mm2, g_const_half
        movd      mm3, [esp + 12]         ; c
        movq      mm5, mm3
        punpckldq mm3, mm3                ; (c, c)
        movq      mm4, mm2
        pfsub     mm0, mm2
        psrlq     mm4, 32                 ; (0.5, 0)
        por       mm5, g_const_0_1        ; (c, 1)
        pfsub     mm1, mm4
        pfmul     mm0, mm3
        pfmul     mm1, mm5
        pfadd     mm0, mm2
        pfadd     mm1, mm4
        movq      [eax], mm0
        movq      [eax + 8], mm1
        femms
        ret       12
    }
}

/* Each of red, green and blue moves away from the grey that is as bright: grey + s * (C - grey), grey = 0.2125 r + 0.7154 g + 0.0721 b. Alpha stays */
__declspec(naked) D3DXCOLOR *WINAPI x3d_D3DXColorAdjustSaturation(D3DXCOLOR *pOut, const D3DXCOLOR *pC, FLOAT s)
{
    __asm {
        femms
        mov       eax, [esp + 4]          ; pOut
        mov       ecx, [esp + 8]          ; pC
        movq      mm0, [ecx]              ; (r, g)
        movq      mm6, mm0
        movq      mm1, [ecx + 8]          ; (b, a)
        movq      mm7, mm1
        movd      mm2, [esp + 12]         ; s
        movq      mm3, mm2
        pfmul     mm0, g_const_colRG
        pfmul     mm1, g_const_colB0
        pfadd     mm0, mm1
        pfacc     mm0, mm0                ; (grey, grey)
        punpckldq mm2, mm2                ; (s, s)
        por       mm3, g_const_0_1        ; (s, 1)
        movq      mm1, mm0
        psrlq     mm1, 32                 ; (grey, 0)
        pfsub     mm6, mm0
        pfsub     mm7, mm1
        pfmul     mm6, mm2
        pfmul     mm7, mm3
        pfadd     mm6, mm0
        pfadd     mm7, mm1
        movq      [eax], mm6
        movq      [eax + 8], mm7
        femms
        ret       12
    }
}
