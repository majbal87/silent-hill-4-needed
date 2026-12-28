/* x3d_inline.h: three functions for AMD's 3DNow! that the library's files write into others or call: the inverse of a matrix, a point times a matrix, a matrix times a matrix. After the library's code; assembly
 * there too (x3d.h says by what signs, and what the instructions do). They stood in a header there as well: two files have the first one, and with precompiled headers the order of the functions in x3d_vec3.obj
 * comes out only so. The file's name is ours */
#ifndef X3D_INLINE_H
#define X3D_INLINE_H
#include "x3d.h"

/* The determinants of two numbers each that two columns of a matrix give. In: mm0, mm1, mm2 = these columns in the rows 1, 2, 3, and R4 the address of the same place in row 4.
 * With dij = Mi1 Mj2 - Mi2 Mj1 (for the columns 3 and 4: Mi3 Mj4 - Mi4 Mj3) the result is mm5 = (d12, d13), mm6 = (d14, d23), mm1 = (d24, d34) */
#define X3D_MINORS(R4)                                                                                       \
    __asm movq      mm4, mm0                                                                                 \
    __asm movq      mm5, mm0                                                                                 \
    __asm movq      mm6, mm1                                                                                 \
    __asm movq      mm7, mm1                                                                                 \
    __asm punpckhdq mm4, mm4                /* (M12, M12) */                                                 \
    __asm punpckldq mm6, mm2                /* (M21, M31) */                                                 \
    __asm punpckldq mm5, mm5                /* (M11, M11) */                                                 \
    __asm punpckhdq mm7, mm2                /* (M22, M32) */                                                 \
    __asm pfmul     mm4, mm6                                                                                 \
    __asm pfmul     mm5, mm7                                                                                 \
    __asm movq      mm3, [R4]                                                                                \
    __asm movq      mm7, mm0                                                                                 \
    __asm pfsub     mm5, mm4                /* (d12, d13) */                                                 \
    __asm punpckldq mm0, mm1                /* (M11, M21) */                                                 \
    __asm punpckhdq mm7, mm1                /* (M12, M22) */                                                 \
    __asm movq      mm6, mm3                                                                                 \
    __asm movq      mm4, mm3                                                                                 \
    __asm punpckhdq mm3, mm3                /* (M42, M42) */                                                 \
    __asm punpckhdq mm6, mm2                /* (M42, M32) */                                                 \
    __asm punpckldq mm4, mm2                /* (M41, M31) */                                                 \
    __asm punpckhdq mm1, mm2                /* (M22, M32) */                                                 \
    __asm pfmul     mm6, mm0                                                                                 \
    __asm punpckhdq mm0, mm4                /* (M21, M31) */                                                 \
    __asm pfmul     mm7, mm4                                                                                 \
    __asm punpckldq mm4, mm4                /* (M41, M41) */                                                 \
    __asm pfmul     mm0, mm3                                                                                 \
    __asm pfmul     mm1, mm4                                                                                 \
    __asm pfsub     mm6, mm7                /* (d14, d23) */                                                 \
    __asm pfsubr    mm1, mm0                /* (d24, d34) */

/* By cofactors, but always two at a time: the determinants of the columns 1 and 2 (X3D_MINORS) give the cofactors of the columns 3 and 4, four pairs, and those of the columns 3 and 4 give the cofactors of 1 and 2.
 * The determinant follows from the first column. Below r1 to r4 are halves of the rows.
 * If the determinant is 0, pOut stays as it is, and the answer is not NULL as the SDK says but 0xffffffff, the result of the comparison. So in the library; x3d_D3DXMatrixInverse does not hand it on */
inline D3DXMATRIX *WINAPI x3d_D3DXMatrixInverse_inline(D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM)
{
    D3DXMATRIX *pResult;
    FLOAT Cof[16];                      /* four pairs of pairs: row i + 1 of it has the cofactors of the columns 1, 2, 3, 4 when row i + 1 of pM is left out, still without signs */

    __asm {
        mov       edx, pM
        movq      mm0, [edx]
        movq      mm1, [edx + 16]
        movq      mm2, [edx + 32]
        X3D_MINORS(edx + 48)                    ; of the columns 1 and 2

        ; the cofactors of the columns 3 and 4
        movq      mm0, [edx + 56]         ; r4
        movq      mm2, mm6
        movq      mm4, mm1
        movq      mm7, [edx + 40]         ; r3
        punpckhdq mm2, mm2
        movq      mm3, mm1
        punpckhdq mm4, mm4
        pfmul     mm2, mm0
        punpckldq mm3, mm3
        pfmul     mm4, [edx + 24]
        pfmul     mm3, mm7
        pfadd     mm2, mm4
        movq      mm4, mm6
        pfsub     mm2, mm3
        movq      mm3, mm1
        punpckldq mm4, mm4
        movq      [Cof + 8], mm2          ; d23 r4 + d34 r2 - d24 r3
        movq      mm2, mm5
        punpckhdq mm3, mm3
        punpckhdq mm2, mm2
        pfmul     mm3, [edx + 8]
        pfmul     mm2, mm0
        pfmul     mm4, mm7
        pfsub     mm2, mm4
        pfadd     mm2, mm3
        movq      [Cof + 24], mm2         ; d13 r4 - d14 r3 + d34 r1
        movq      mm2, mm5
        movq      mm3, mm6
        punpckldq mm1, mm1
        punpckldq mm2, mm2
        punpckldq mm3, mm3
        pfmul     mm1, [edx + 8]
        pfmul     mm0, mm2
        pfmul     mm3, [edx + 24]
        pfadd     mm0, mm1
        pfsub     mm0, mm3
        movq      [Cof + 40], mm0         ; d12 r4 + d24 r1 - d14 r2
        punpckhdq mm5, mm5
        punpckhdq mm6, mm6
        pfmul     mm2, mm7
        pfmul     mm5, [edx + 24]
        pfmul     mm6, [edx + 8]
        pfsub     mm2, mm5
        pfadd     mm2, mm6
        movq      [Cof + 56], mm2         ; d12 r3 - d13 r2 + d23 r1
        movq      mm0, [edx + 8]
        movq      mm1, [edx + 24]
        movq      mm2, [edx + 40]
        X3D_MINORS(edx + 56)                    ; of the columns 3 and 4

        ; the cofactors of the columns 1 and 2, in the same way
        movq      mm0, [edx + 48]
        movq      mm4, mm1
        movq      mm3, mm1
        movq      mm7, [edx + 32]
        movq      mm2, mm6
        punpckhdq mm4, mm4
        punpckldq mm3, mm3
        punpckhdq mm2, mm2
        pfmul     mm4, [edx + 16]
        pfmul     mm2, mm0
        pfmul     mm3, mm7
        pfadd     mm2, mm4
        pfsub     mm2, mm3
        movq      [Cof], mm2
        movq      mm3, mm1
        movq      mm4, mm6
        movq      mm2, mm5
        punpckhdq mm3, mm3
        punpckldq mm4, mm4
        punpckhdq mm2, mm2
        pfmul     mm3, [edx]
        pfmul     mm2, mm0
        pfmul     mm4, mm7
        pfsub     mm2, mm4
        pfadd     mm2, mm3
        movq      [Cof + 16], mm2
        movq      mm4, mm0
        movq      mm2, mm5
        movq      mm3, mm6
        punpckldq mm1, mm1
        punpckldq mm2, mm2
        punpckldq mm3, mm3
        pfmul     mm1, [edx]
        pfmul     mm0, mm2
        pfmul     mm3, [edx + 16]
        pfadd     mm0, mm1
        pfsub     mm0, mm3
        movq      [Cof + 32], mm0
        punpckhdq mm5, mm5
        punpckhdq mm6, mm6
        pfmul     mm2, mm7
        pfmul     mm5, [edx + 16]
        pfmul     mm6, [edx]
        pfsub     mm2, mm5
        pfadd     mm2, mm6
        movq      [Cof + 48], mm2

        ; the determinant = M11 c1 - M21 c2 + M31 c3 - M41 c4; ci is the high half of the first pair with row i left out
        punpckldq mm7, mm4                ; (M31, M41)
        movq      mm3, [edx]
        punpckhdq mm0, mm2                ; (c3, c4)
        pfmul     mm7, const3dn_1_N1
        movq      mm1, [Cof]
        punpckldq mm3, [edx + 16]         ; (M11, M21)
        punpckhdq mm1, [Cof + 16]         ; (c1, c2)
        pfmul     mm3, const3dn_1_N1
        pfmul     mm0, mm7
        pfmul     mm3, mm1
        pfadd     mm0, mm3
        mov       eax, pDeterminant
        pfacc     mm0, mm0                ; the determinant
        test      eax, eax
        movq      mm4, mm0
        je        divide                  ; nobody wants it
        movd      [eax], mm0
divide:
        ; 1 / determinant; and is the determinant 0?
        pfrcp     mm1, mm0
        pxor      mm3, mm3
        punpckldq mm0, mm0
        pfcmpeq   mm3, mm4
        pfrcpit1  mm0, mm1
        pfrcpit2  mm0, mm1
        movd      eax, mm3                ; 0xffffffff if it is 0
        pfmul     mm0, const3dn_1_N1      ; (1, -1) / determinant
        test      eax, eax
        movq      mm1, mm0
        punpckldq mm2, mm1                ; mm1 = (-1, 1) / determinant
        punpckhdq mm1, mm2
        jne       done
        mov       eax, pOut
        X3D_INVERSE_COLUMNS(eax, Cof)
        X3D_INVERSE_COLUMNS(eax + 8, Cof + 32)
done:
        mov       pResult, eax
    }
    return pResult;
}

/* pOut = (x, y, z, 1) * M, divided by its W. Without the suffix it is the function of the table, x3d_vec3.cpp; Project and Unproject there call this one */
inline __declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXVec3TransformCoord_inline(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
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
        movd      mm2, [eax + 8]
        punpckldq mm2, mm2                ; (z, z)
        movq      mm3, mm0
        pfmul     mm0, [edx]
        movq      mm4, mm1
        pfmul     mm1, [edx + 16]
        movq      mm5, mm2
        pfmul     mm2, [edx + 32]
        pfadd     mm0, [edx + 48]
        pfmul     mm3, [edx + 8]
        pfadd     mm1, mm2
        pfmul     mm4, [edx + 24]
        pfmul     mm5, [edx + 40]
        pfadd     mm3, [edx + 56]
        pfadd     mm0, mm1                ; (X, Y)
        pfadd     mm4, mm5
        pfadd     mm3, mm4                ; (Z, W)

        ; 1 / W
        movq      mm5, mm3
        punpckhdq mm5, mm5
        pfrcp     mm4, mm5
        pfrcpit1  mm5, mm4
        pfrcpit2  mm5, mm4
        pfmul     mm0, mm5
        pfmul     mm3, mm5
        movq      [ecx], mm0
        movd      [ecx + 8], mm3
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}

/* The two lines #pragma are there for our compiler (13.00.9466) only. It looks into this function, finds that no argument is used by its name, and believes that nobody reads what the pointers lead to. So it throws
 * away the identity that x3d_D3DXVec3Project makes, which is wrong. The library's compiler, a little older, kept it. No byte of this function depends on it. That the original did without them is our guess */
#pragma optimize("g", off)

/* pOut = M1 * M2. pOut may be M1, but not M2. The function of the table, x3d_D3DXMatrixMultiply, goes another way and may write over both */
inline __declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixMultiply_inline(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    __asm {
        mov       ecx, [esp + 8]          ; pM1
        mov       edx, [esp + 12]         ; pM2
        mov       eax, [esp + 4]          ; pOut
        X3D_MATRIX_MULTIPLY(eax, ecx, edx)
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}

#pragma optimize("g", on)

#endif
