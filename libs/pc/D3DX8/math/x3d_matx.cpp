/* x3d_matx.cpp: matrices, for AMD's 3DNow!. After the library's code; assembly there too (x3d.h says by what signs, and what the instructions do). Whatever the SDK says of the functions without x3d_ holds for
 * these. Those with _K7 are for the Athlon, which has a few instructions more. The two for cameras (LookAt) are not in the game: the linker left them out */
#include "x3d_inline.h"

/* One row of a product, OUT = R * C: R is the address of a row, C that of a matrix whose columns have been turned into rows */
#define X3D_ROW_TIMES_COLUMNS(OUT, R, C)                                                                     \
    __asm movq      mm0, [R]                /* (x, y) */                                                     \
    __asm movq      mm1, [R + 8]            /* (z, w) */                                                     \
    __asm movq      mm2, mm0                                                                                 \
    __asm movq      mm3, mm1                                                                                 \
    __asm movq      mm4, mm0                                                                                 \
    __asm movq      mm5, mm1                                                                                 \
    __asm pfmul     mm0, [C]                /* with column 1 */                                              \
    __asm pfmul     mm1, [C + 8]                                                                             \
    __asm movq      mm6, mm2                                                                                 \
    __asm movq      mm7, mm3                                                                                 \
    __asm pfmul     mm2, [C + 16]           /* column 2 */                                                   \
    __asm pfmul     mm3, [C + 24]                                                                            \
    __asm pfmul     mm4, [C + 32]           /* column 3 */                                                   \
    __asm pfmul     mm5, [C + 40]                                                                            \
    __asm pfmul     mm6, [C + 48]           /* column 4 */                                                   \
    __asm pfmul     mm7, [C + 56]                                                                            \
    __asm pfacc     mm0, mm2                                                                                 \
    __asm pfacc     mm1, mm3                                                                                 \
    __asm pfacc     mm4, mm6                                                                                 \
    __asm pfacc     mm5, mm7                                                                                 \
    __asm pfadd     mm0, mm1                /* the sums of columns 1 and 2 */                                \
    __asm pfadd     mm4, mm5                /* of columns 3 and 4 */                                         \
    __asm movq      [OUT], mm0                                                                               \
    __asm movq      [OUT + 8], mm4

/* pOut = pM1 * pM2; pOut may be one of them. M2 goes onto the stack with rows and columns changed over, so that each number of the result is one row times one row */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixMultiply(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    __asm {
        femms
        sub       esp, 68
        mov       edx, [esp + 80]         ; pM2
        mov       [esp + 64], ebp
        mov       ebp, esp
        and       esp, -8                 ; an address that can be divided by 8
        X3D_TRANSPOSE_1(esp, edx)
        mov       ecx, [ebp + 76]         ; pM1
        X3D_TRANSPOSE_2(esp, edx)
        mov       eax, [ebp + 72]         ; pOut
        X3D_ROW_TIMES_COLUMNS(eax, ecx, esp)
        X3D_ROW_TIMES_COLUMNS(eax + 16, ecx + 16, esp)
        X3D_ROW_TIMES_COLUMNS(eax + 32, ecx + 32, esp)
        X3D_ROW_TIMES_COLUMNS(eax + 48, ecx + 48, esp)
        mov       esp, ebp
        mov       ebp, [esp + 64]
        add       esp, 68
        femms
        ret       12
    }
}

/* From the last two rows come the six determinants of two numbers, for the columns 1 and 2 E, 1 and 3 C, 1 and 4 D, 2 and 3 F, 2 and 4 A, 3 and 4 B; with the second row they give the cofactors of the first one */
__declspec(naked) FLOAT WINAPI x3d_D3DXMatrixfDeterminant(const D3DXMATRIX *pM)
{
    __asm {
        mov       eax, [esp + 4]          ; pM
        movq      mm2, [eax + 32]         ; (_31, _32)
        movq      mm1, [eax + 40]         ; (_33, _34)
        movq      mm0, [eax + 36]         ; (_32, _33)
        punpckhdq mm1, mm1                ; (_34, _34)
        punpckldq mm2, mm2                ; (_31, _31)
        movq      mm5, [eax + 48]         ; (_41, _42)
        movq      mm4, [eax + 56]         ; (_43, _44)
        movq      mm3, [eax + 52]         ; (_42, _43)
        punpckhdq mm4, mm4                ; (_44, _44)
        punpckldq mm5, mm5                ; (_41, _41)
        pfmul     mm4, mm0
        pfmul     mm1, mm3
        pfsub     mm4, mm1                ; (A, B)
        pfmul     mm2, [eax + 56]
        pfmul     mm5, [eax + 40]
        pfsub     mm2, mm5                ; (C, D)
        pfmul     mm3, [eax + 32]
        pfmul     mm0, [eax + 48]
        pfsub     mm3, mm0                ; (E, F)
        movq      mm0, mm2
        punpckhdq mm0, mm0
        punpckldq mm0, mm4                ; (D, A)
        movq      mm1, mm3
        punpckhdq mm1, mm4                ; (F, B)
        movq      mm5, mm3
        punpckldq mm5, mm2                ; (E, C)
        movq      mm6, [eax + 24]         ; (_23, _24)
        movq      mm7, mm6
        punpckhdq mm6, mm6
        pfmul     mm4, [eax + 16]
        pfmul     mm3, mm6
        pfadd     mm4, mm3                ; (A _21 + E _24, B _22 + F _24)
        movq      mm3, [eax + 20]
        pfmul     mm0, mm3
        pfsub     mm4, mm0                ; the cofactors of (_13, _11)
        movq      mm0, [eax + 16]
        punpckldq mm0, mm0
        movq      mm6, [eax + 8]
        punpckldq mm6, [eax]              ; (_13, _11)
        pfmul     mm4, mm6
        movq      mm6, [eax + 8]
        punpckhdq mm6, [eax]              ; (_14, _12)
        pfmul     mm5, mm7
        pfmul     mm2, mm3
        pfmul     mm1, mm0
        pfadd     mm1, mm5
        pfsub     mm1, mm2                ; the cofactors of (_14, _12), with their signs turned round
        pfmul     mm1, mm6
        pfsub     mm4, mm1                ; the determinant, in two parts
        pfacc     mm4, mm4
        movd      [esp + 4], mm4          ; it goes back as an ordinary float, by way of the argument's place
        femms
        fld       dword ptr [esp + 4]
        ret       4
    }
}

/* The matrix that moves by x, y, z */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixTranslation(D3DXMATRIX *pOut, FLOAT x, FLOAT y, FLOAT z)
{
    __asm {
        mov       eax, [esp + 4]          ; pOut
        femms
        movd      mm4, [esp + 16]         ; z
        movq      mm1, g_const_0_1
        pxor      mm0, mm0
        movq      mm2, g_const_1_0
        movd      mm3, [esp + 8]          ; x
        movd      mm5, [esp + 12]         ; y
        punpckldq mm4, mm2                ; (z, 1)
        punpckldq mm3, mm5                ; (x, y)
        movq      [eax], mm2              ; row 1
        movq      [eax + 8], mm0
        movq      [eax + 16], mm1         ; row 2
        movq      [eax + 24], mm0
        movq      [eax + 32], mm0         ; row 3
        movq      [eax + 40], mm2
        movq      [eax + 48], mm3         ; row 4
        movq      [eax + 56], mm4
        femms
        ret       16
    }
}

/* Throws everything onto a plane, away from a light: with P the plane one unit long and L the light, row i = (P . L) * (row i of the identity) - Pi * L */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixShadow(D3DXMATRIX *pOut, const D3DXVECTOR4 *pLight, const D3DXPLANE *pPlane)
{
    __asm {
        femms
        sub       esp, 20
        mov       [esp + 16], ebp
        mov       ebp, esp
        and       esp, -8                 ; room for a plane on the stack, at an address that can be divided by 8
        mov       ecx, esp
        push      dword ptr [ebp + 32]    ; pPlane
        push      ecx
        call      x3d_D3DXPlaneNormalize
        mov       eax, [ebp + 24]         ; pOut
        mov       ecx, [ebp + 28]         ; pLight
        movq      mm0, [esp]              ; (a, b)
        movq      mm1, [ecx]              ; (Lx, Ly)
        movq      mm6, mm1
        pfmul     mm1, mm0
        movq      mm2, [esp + 8]          ; (c, d)
        movq      mm3, [ecx + 8]          ; (Lz, Lw)
        movq      mm7, mm3
        pfmul     mm3, mm2
        pfadd     mm1, mm3
        pxor      mm0, g_const_nh_nl      ; (-a, -b)
        pxor      mm2, g_const_nh_nl      ; (-c, -d)
        pfacc     mm1, mm1                ; P . L in both halves
        movq      mm4, mm0
        movq      mm5, mm0
        punpckldq mm3, mm1
        psllq     mm1, 32                 ; (0, P . L)
        psrlq     mm3, 32                 ; (P . L, 0)

        ; row 1
        punpckldq mm4, mm4
        punpckldq mm5, mm5
        pfmul     mm4, mm6
        pfmul     mm5, mm7
        pfadd     mm4, mm3
        movq      [eax], mm4
        movq      [eax + 8], mm5

        ; row 2
        movq      mm4, mm0
        movq      mm5, mm0
        punpckhdq mm4, mm4
        punpckhdq mm5, mm5
        pfmul     mm4, mm6
        pfmul     mm5, mm7
        pfadd     mm4, mm1
        movq      [eax + 16], mm4
        movq      [eax + 24], mm5

        ; row 3
        movq      mm4, mm2
        movq      mm5, mm2
        punpckldq mm4, mm4
        punpckldq mm5, mm5
        pfmul     mm4, mm6
        pfmul     mm5, mm7
        pfadd     mm5, mm3
        movq      [eax + 32], mm4
        movq      [eax + 40], mm5

        ; row 4
        movq      mm4, mm2
        movq      mm5, mm2
        punpckhdq mm4, mm4
        punpckhdq mm5, mm5
        pfmul     mm4, mm6
        pfmul     mm5, mm7
        pfadd     mm5, mm1
        movq      [eax + 48], mm4
        movq      [eax + 56], mm5
        mov       esp, ebp
        mov       ebp, [esp + 16]
        add       esp, 20
        femms
        ret       12
    }
}

/* Mirrors at a plane: with P = (a, b, c, d) the plane with a normal one unit long, row i = row i of the identity - 2 Pi * (a, b, c, 0) */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixReflect(D3DXMATRIX *pOut, const D3DXPLANE *pPlane)
{
    __asm {
        femms
        sub       esp, 20
        mov       [esp + 16], ebp
        mov       ebp, esp
        and       esp, -8                 ; room for a plane on the stack, at an address that can be divided by 8
        mov       ecx, esp
        push      dword ptr [ebp + 28]    ; pPlane
        push      ecx
        call      x3d_D3DXPlaneNormalize
        mov       eax, [ebp + 24]         ; pOut
        movq      mm0, [esp]              ; (a, b)
        movq      mm1, [esp + 8]          ; (c, d)
        movq      mm2, mm0
        movq      mm3, mm1
        pfmul     mm0, g_const_n2         ; (-2a, -2b)
        pfmul     mm1, g_const_n2_1       ; (-2c, d)
        movq      mm4, mm2
        movq      mm6, mm2
        punpckldq mm4, mm4                ; (a, a)
        punpckhdq mm6, mm6                ; (b, b)
        movq      mm5, mm4
        movq      mm7, mm6
        psrlq     mm5, 32                 ; (a, 0)
        psrlq     mm7, 32                 ; (b, 0)
        pfmul     mm4, mm0
        pfmul     mm5, mm1                ; (-2ac, 0)
        pfmul     mm6, mm0
        pfmul     mm7, mm1
        pfadd     mm4, g_const_1_0        ; row 1
        pfadd     mm6, g_const_0_1        ; row 2
        movq      [eax], mm4
        movq      [eax + 8], mm5
        movq      [eax + 16], mm6
        movq      [eax + 24], mm7

        ; the same with c and d
        movq      mm4, mm3
        movq      mm6, mm3
        punpckldq mm4, mm4
        punpckhdq mm6, mm6
        movq      mm5, mm4
        movq      mm7, mm6
        psrlq     mm5, 32
        psrlq     mm7, 32
        pfmul     mm4, mm0
        pfmul     mm5, mm1
        pfmul     mm6, mm0
        pfmul     mm7, mm1
        pfadd     mm5, g_const_1_0        ; row 3
        pfadd     mm7, g_const_0_1        ; row 4
        movq      [eax + 32], mm4
        movq      [eax + 40], mm5
        movq      [eax + 48], mm6
        movq      [eax + 56], mm7
        mov       esp, ebp
        mov       ebp, [esp + 16]
        add       esp, 20
        femms
        ret       8
    }
}

/* Turns round the x axis */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationX(D3DXMATRIX *pOut, FLOAT Angle)
{
    __asm {
        push      ebx
        push      esi
        femms
        movd      mm0, [esp + 16]         ; Angle
        call      a_sincos                ; (cosine, sine)
        mov       eax, [esp + 12]         ; pOut
        movq      mm4, mm0
        pxor      mm1, mm1
        movq      mm2, g_const_1_0
        movq      mm3, g_const_0_1
        psrlq     mm4, 32                 ; (sine, 0)
        movq      [eax], mm2              ; row 1
        movq      [eax + 8], mm1
        movd      [eax + 16], mm1         ; row 2: 0, cosine, sine, 0
        movd      [eax + 20], mm0
        movq      [eax + 24], mm4
        pxor      mm4, g_negate_low       ; (-sine, 0)
        movq      [eax + 48], mm1         ; row 4
        movq      [eax + 56], mm3
        movd      [eax + 32], mm1         ; row 3: 0, -sine, cosine, 0
        movd      [eax + 36], mm4
        movd      [eax + 40], mm0
        movd      [eax + 44], mm1
        femms
        pop       esi
        pop       ebx
        ret       8
    }
}

/* Turns round the y axis */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationY(D3DXMATRIX *pOut, FLOAT Angle)
{
    __asm {
        push      ebx
        push      esi
        femms
        movd      mm0, [esp + 16]         ; Angle
        call      a_sincos                ; (cosine, sine)
        mov       eax, [esp + 12]         ; pOut
        movq      mm4, mm0
        pand      mm0, const3dn_dwordLo   ; (cosine, 0)
        pxor      mm1, mm1
        movq      mm2, g_const_1_0
        movq      mm3, g_const_0_1
        psrlq     mm4, 32                 ; (sine, 0)
        movq      [eax + 16], mm3         ; row 2
        movq      [eax + 24], mm1
        movq      [eax + 48], mm1         ; row 4
        movq      [eax + 56], mm3
        movq      [eax + 32], mm4         ; row 3: sine, 0, cosine, 0
        pxor      mm4, g_negate_low       ; (-sine, 0)
        movq      [eax], mm0              ; row 1: cosine, 0, -sine, 0
        movq      [eax + 40], mm0
        movq      [eax + 8], mm4
        femms
        pop       esi
        pop       ebx
        ret       8
    }
}

/* Turns round the z axis */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationZ(D3DXMATRIX *pOut, FLOAT Angle)
{
    __asm {
        push      ebx
        push      esi
        femms
        movd      mm0, [esp + 16]         ; Angle
        call      a_sincos                ; (cosine, sine)
        mov       eax, [esp + 12]         ; pOut
        movq      mm4, mm0
        punpckhdq mm4, mm4
        pxor      mm1, mm1
        movq      mm2, g_const_1_0
        movq      mm3, g_const_0_1
        punpckldq mm4, mm0                ; (sine, cosine)
        pxor      mm4, g_negate_low       ; (-sine, cosine)
        movq      [eax], mm0              ; row 1: cosine, sine, 0, 0
        movq      [eax + 8], mm1
        movq      [eax + 24], mm1
        movq      [eax + 32], mm1         ; row 3
        movq      [eax + 40], mm2
        movq      [eax + 48], mm1         ; row 4
        movq      [eax + 56], mm3
        movq      [eax + 16], mm4         ; row 2: -sine, cosine, 0, 0
        femms
        pop       esi
        pop       ebx
        ret       8
    }
}

/* The matrix that makes things sx, sy, sz times as large */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixScaling(D3DXMATRIX *pOut, FLOAT sx, FLOAT sy, FLOAT sz)
{
    __asm {
        femms
        mov       eax, [esp + 4]          ; pOut
        movd      mm3, [esp + 12]         ; sy
        movq      mm1, g_const_0_1
        movd      mm2, [esp + 8]          ; sx
        pxor      mm0, mm0
        psllq     mm3, 32                 ; (0, sy)
        movd      mm4, [esp + 16]         ; sz
        movq      [eax], mm2
        movq      [eax + 8], mm0
        movq      [eax + 24], mm0
        movq      [eax + 32], mm0
        movq      [eax + 48], mm0
        movq      [eax + 16], mm3
        movq      [eax + 40], mm4
        movq      [eax + 56], mm1
        femms
        ret       16
    }
}

/* pOut = pM with rows and columns changed over; pOut must be another matrix. (The macros X3D_TRANSPOSE_1 and _2 with an instruction between) */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixTranspose(D3DXMATRIX *pOut, const D3DXMATRIX *pM)
{
    __asm {
        mov       edx, [esp + 8]          ; pM
        movq      mm0, [edx]              ; (_11, _12)
        movq      mm1, [edx + 16]         ; (_21, _22)
        movq      mm3, [edx + 40]         ; (_33, _34)
        movq      mm4, [edx + 56]         ; (_43, _44)
        movq      mm2, mm0
        mov       eax, [esp + 4]          ; pOut
        punpckldq mm0, mm1                ; (_11, _21)
        punpckhdq mm2, mm1                ; (_12, _22)
        movq      mm5, mm3
        movq      [eax], mm0
        movq      [eax + 16], mm2
        movq      mm6, [edx + 8]          ; (_13, _14)
        punpckldq mm3, mm4                ; (_33, _43)
        movq      mm7, [edx + 24]         ; (_23, _24)
        movq      mm0, [edx + 32]         ; (_31, _32)
        punpckhdq mm5, mm4                ; (_34, _44)
        movq      mm1, mm6
        movq      [eax + 40], mm3
        movq      [eax + 56], mm5
        punpckldq mm6, mm7                ; (_13, _23)
        movq      mm4, [edx + 48]         ; (_41, _42)
        movq      mm2, mm0
        punpckhdq mm1, mm7                ; (_14, _24)
        movq      [eax + 32], mm6
        punpckhdq mm0, mm4                ; (_32, _42)
        punpckldq mm2, mm4                ; (_31, _41)
        movq      [eax + 48], mm1
        movq      [eax + 24], mm0
        movq      [eax + 8], mm2
        femms
        ret       8
    }
}

/* The identity. The only function here that is not WINAPI: the SDK's own is an inline function in d3dx8math.inl */
__declspec(naked) D3DXMATRIX *x3d_D3DXMatrixIdentity(D3DXMATRIX *pOut)
{
    __asm {
        movd      mm1, dword ptr const3dn_1_N1 ; (1, 0)
        mov       eax, [esp + 4]          ; pOut
        pxor      mm0, mm0
        movq      mm2, mm1
        movq      [eax], mm1
        movq      [eax + 8], mm0
        movq      [eax + 24], mm0
        punpckhdq mm2, mm2
        movq      [eax + 32], mm0
        movq      [eax + 40], mm1
        punpckldq mm2, mm1                ; (0, 1)
        movq      [eax + 48], mm0
        movq      [eax + 16], mm2
        movq      [eax + 56], mm2
        femms
        ret
    }
}

/* The matrix that turns as a quaternion one unit long */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationQuaternion(D3DXMATRIX *pOut, const D3DXQUATERNION *pQ)
{
    __asm {
        mov       eax, [esp + 4]          ; pOut
        mov       ecx, [esp + 8]          ; pQ
        X3D_ROTATION_FROM_QUATERNION(eax, ecx)
        femms
        ret       8
    }
}

__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationQuaternion_K7(D3DXMATRIX *pOut, const D3DXQUATERNION *pQ)
{
    __asm {
        mov       eax, [esp + 4]          ; pOut
        mov       ecx, [esp + 8]          ; pQ
        X3D_ROTATION_FROM_QUATERNION_K7(eax, ecx)
        femms
        ret       8
    }
}

/* OUT = the matrix that makes things V.x, V.y, V.z times as large */
#define X3D_SCALING(OUT, V)                                                                                  \
    __asm movq      mm1, const3dn_0_1                                                                        \
    __asm movq      mm2, [V]                                                                                 \
    __asm movd      mm4, [V + 8]                                                                             \
    __asm pxor      mm5, mm5                                                                                 \
    __asm movq      mm3, mm2                                                                                 \
    __asm punpckldq mm2, mm5                                                                                 \
    __asm movq      mm0, mm5                                                                                 \
    __asm punpckhdq mm5, mm3                                                                                 \
    __asm movq      [OUT], mm2                                                                               \
    __asm movq      [OUT + 8], mm0                                                                           \
    __asm movq      [OUT + 16], mm5                                                                          \
    __asm movq      [OUT + 24], mm0                                                                          \
    __asm movq      [OUT + 32], mm0                                                                          \
    __asm movq      [OUT + 40], mm4                                                                          \
    __asm movq      [OUT + 48], mm0                                                                          \
    __asm movq      [OUT + 56], mm1

/* The last row of the matrix M, which moves, OP = pfadd or pfsub the vector V */
#define X3D_MOVE(M, OP, V)                                                                                   \
    __asm movq      mm0, [M + 48]                                                                            \
    __asm movd      mm1, [M + 56]                                                                            \
    __asm movq      mm2, [V]                                                                                 \
    __asm movd      mm3, [V + 8]                                                                             \
    __asm OP     mm0, mm2                                                                                    \
    __asm OP     mm1, mm3                                                                                    \
    __asm movq      [M + 48], mm0                                                                            \
    __asm movd      [M + 56], mm1

/* pOut = Sc^-1 * Sr^-1 * S * Sr * Sc * Rc^-1 * R * Rc * T: S makes things larger or smaller, seen from the point Sc (pScalingCenter) and along axes that are turned by Sr (pScalingRotation), R turns round the point
 * Rc (pRotationCenter), T moves. Each pointer may be NULL and then does nothing. Without pScaling the first two count nothing. A slip of the
 * library: without pScalingRotation it does not look at pScalingCenter either, so it scales from the origin. On the stack: 0: S, 64: Sr, later R, 128: Sr^-1 */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixTransformation(D3DXMATRIX *pOut, const D3DXVECTOR3 *pScalingCenter, const D3DXQUATERNION *pScalingRotation, const D3DXVECTOR3 *pScaling, const D3DXVECTOR3 *pRotationCenter, const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation)
{
    __asm {
        push      ebp
        mov       ebp, esp
        sub       esp, 192
        mov       edx, [ebp + 20]         ; pScaling
        mov       ecx, [ebp + 16]         ; pScalingRotation
        and       esp, -8                 ; room for three matrices, at an address that can be divided by 8
        test      edx, edx
        mov       eax, [ebp + 8]          ; pOut
        je        no_scaling
        test      ecx, ecx
        je        only_scaling
        X3D_SCALING(esp, edx)
        lea       eax, [esp + 64]
        X3D_ROTATION_FROM_QUATERNION(eax, ecx)  ; Sr
        mov       edx, [ebp + 12]         ; pScalingCenter
        test      edx, edx
        je        no_centre               ; no scaling centre
        X3D_TRANSPOSE_1(esp + 128, esp + 64)    ; Sr^-1
        X3D_TRANSPOSE_2(esp + 128, esp + 64)
        mov       eax, [ebp + 8]          ; pOut

        ; pOut = Sc^-1: the identity with -Sc in the last row
        movq      mm3, [edx]              ; (x, y)
        movd      mm4, [edx + 8]          ; z
        movd      mm1, dword ptr const3dn_1_N1 ; (1, 0)
        pxor      mm0, mm0
        movq      mm2, mm1
        punpckhdq mm2, mm2
        punpckldq mm2, mm1                ; (0, 1)
        movq      [eax], mm1
        movq      [eax + 8], mm0
        movq      [eax + 16], mm2
        movq      [eax + 24], mm0
        movq      [eax + 32], mm0
        movq      [eax + 40], mm1
        pfsub     mm2, mm4                ; (-z, 1)
        pfsub     mm0, mm3                ; (-x, -y)
        movq      [eax + 56], mm2
        movq      [eax + 48], mm0
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 128) ; * Sr^-1
        X3D_MATRIX_MULTIPLY(eax, eax, esp)      ; * S
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 64) ; * Sr

        ; * Sc
        movq      mm0, [edx]
        movq      mm1, [eax + 48]
        movd      mm2, [edx + 8]
        movd      mm3, [eax + 56]
        pfadd     mm0, mm1
        pfadd     mm2, mm3
        movq      [eax + 48], mm0
        movd      [eax + 56], mm2
        jmp       rotation
no_centre:
        mov       eax, [ebp + 8]          ; pOut
        X3D_TRANSPOSE_1(eax, esp + 64)          ; Sr^-1
        X3D_TRANSPOSE_2(eax, esp + 64)
        X3D_MATRIX_MULTIPLY(eax, eax, esp)      ; * S
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 64) ; * Sr
        jmp       rotation
only_scaling:
        X3D_SCALING(eax, edx)
        jmp       rotation
no_scaling:
        ; the identity
        movd      mm1, dword ptr const3dn_1_N1
        pxor      mm0, mm0
        movq      mm2, mm1
        punpckhdq mm2, mm2
        punpckldq mm2, mm1
        movq      [eax], mm1
        movq      [eax + 8], mm0
        movq      [eax + 16], mm2
        movq      [eax + 24], mm0
        movq      [eax + 32], mm0
        movq      [eax + 40], mm1
        movq      [eax + 48], mm0
        movq      [eax + 56], mm2
rotation:
        mov       ecx, [ebp + 28]         ; pRotation
        mov       edx, [ebp + 24]         ; pRotationCenter
        test      ecx, ecx
        je        translation
        X3D_ROTATION_FROM_QUATERNION(esp + 64, ecx) ; R
        test      edx, edx
        je        no_rotation_centre
        X3D_MOVE(eax, pfsub, edx)               ; * Rc^-1
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 64) ; * R
        X3D_MOVE(eax, pfadd, edx)               ; * Rc
        jmp       translation
no_rotation_centre:
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 64) ; * R
translation:
        mov       ecx, [ebp + 32]         ; pTranslation
        test      ecx, ecx
        je        done
        X3D_MOVE(eax, pfadd, ecx)               ; * T
done:
        mov       esp, ebp
        pop       ebp
        femms
        ret       28
    }
}

/* First Roll round z, then Pitch round x, then Yaw round y: by way of the quaternion of the three angles */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationYawPitchRoll(D3DXMATRIX *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll)
{
    __asm {
        sub       esp, 20
        mov       [esp + 16], ebp         ; room for a quaternion on the stack; it is not at an address that can be divided by 8, unless the caller's stack is
        lea       ebp, [esp + 16]
        movq      mm0, g_const_half
        sub       esp, 32
        mov       [esp + 4], ebx          ; a_sincos uses ebx and esi
        mov       [esp], esi
        movq      mm1, mm0
        pfmul     mm0, [ebp + 20]         ; (Roll / 2, whatever stands behind the arguments)
        pfmul     mm1, [ebp + 12]         ; (Yaw / 2, Pitch / 2)
        movq      [esp + 24], mm1
        call      a_sincos
        movq      [esp + 8], mm0
        movq      mm0, [esp + 24]
        punpckhdq mm0, mm0
        call      a_sincos                ; Pitch / 2
        movq      [esp + 16], mm0
        movq      mm0, [esp + 24]
        call      a_sincos                ; Yaw / 2
        movq      mm1, [esp + 8]
        movq      mm2, [esp + 16]
        X3D_QUATERNION_FROM_ANGLES(const3dn_SignBitHi)
        movq      [ebp - 16], mm0         ; the quaternion; after the add below it lies at [esp]
        movq      [ebp - 8], mm3
        mov       esi, [esp]
        mov       ebx, [esp + 4]
        add       esp, 32
        mov       eax, [ebp + 8]          ; pOut
        X3D_ROTATION_FROM_QUATERNION(eax, esp)
        lea       esp, [ebp + 4]
        mov       ebp, [ebp]
        femms
        ret       16
    }
}

/* pOut = S * Rc^-1 * R * Rc * T: S makes things Scaling times as large, R turns round the point Rc (pRotationCenter), T moves. Each pointer may be NULL and then does nothing */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixAffineTransformation(D3DXMATRIX *pOut, FLOAT Scaling, const D3DXVECTOR3 *pRotationCenter, const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation)
{
    __asm {
        mov       eax, [esp + 4]          ; pOut
        movd      mm6, [esp + 8]          ; Scaling
        pxor      mm7, mm7
        mov       edx, [esp + 16]         ; pRotation
        movq      mm5, const3dn_0_1
        mov       ecx, [esp + 12]         ; pRotationCenter
        movq      [eax], mm6              ; the matrix S
        movq      [eax + 8], mm7
        movd      [eax + 16], mm7
        sub       esp, 64
        movd      [eax + 20], mm6
        movq      [eax + 24], mm7
        test      edx, edx                ; the flags last until the jump
        movq      [eax + 32], mm7
        movq      [eax + 40], mm6
        movq      [eax + 48], mm7
        movq      [eax + 56], mm5
        je        translation
        X3D_ROTATION_FROM_QUATERNION(esp, edx)  ; R
        test      ecx, ecx
        je        no_rotation_centre
        X3D_MOVE(eax, pfsub, ecx)               ; * Rc^-1
        X3D_MATRIX_MULTIPLY(eax, eax, esp)      ; * R
        X3D_MOVE(eax, pfadd, ecx)               ; * Rc
        jmp       translation
no_rotation_centre:
        X3D_MATRIX_MULTIPLY(eax, eax, esp)      ; * R
translation:
        mov       edx, [esp + 84]         ; pTranslation
        test      edx, edx
        je        done

        ; * T
        movq      mm0, [edx]
        movd      mm1, [edx + 8]
        movq      mm2, [eax + 48]
        movd      mm3, [eax + 56]
        pfadd     mm0, mm2
        pfadd     mm1, mm3
        movq      [eax + 48], mm0
        movd      [eax + 56], mm1
done:
        add       esp, 64
        femms
        ret       20
    }
}

/* Turns by Angle round pV. With (x, y, z) = pV one unit long, c the cosine, s the sine and k = 1 - c the matrix is
 *   kxx + c, kxy + sz, kxz - sy;   kxy - sz, kyy + c, kyz + sx;   kxz + sy, kyz - sx, kzz + c */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationAxis(D3DXMATRIX *pOut, const D3DXVECTOR3 *pV, FLOAT Angle)
{
    __asm {
        push      ebp
        mov       ebp, esp
        sub       esp, 24
        mov       edx, [ebp + 12]         ; pV
        and       esp, -8                 ; an address that can be divided by 8
        lea       eax, [esp]
        movq      mm0, [edx]
        movd      mm1, [edx + 8]
        mov       [esp + 16], esi         ; a_sincos uses esi and ebx
        mov       [esp + 20], ebx
        movq      [esp], mm0
        movd      [esp + 8], mm1
        push      eax                     ; x3d_D3DXVec3Normalize(v, v), v on the stack
        push      eax
        call      x3d_D3DXVec3Normalize
        movd      mm0, [ebp + 16]         ; Angle
        call      a_cos                   ; (c, s)
        movq      mm7, mm0
        movq      mm1, mm0
        pfsubr    mm0, const3dn_1_1       ; (k, 1 - s)
        punpckhdq mm7, mm7
        movq      mm2, [esp]              ; (x, y)
        movd      mm3, [esp + 8]          ; z
        movq      mm4, mm2
        movq      mm5, mm3
        movd      [esp + 12], mm7
        movq      mm7, mm3
        punpckldq mm3, mm3
        movq      mm6, mm2
        mov       esi, [esp + 16]
        punpckhdq mm2, mm3                ; (y, z)
        pfmul     mm3, mm4                ; (xz, yz)
        punpckldq mm0, mm0                ; (k, k)
        pfmul     mm2, mm4                ; (xy, yz)
        punpckldq mm1, mm1                ; (c, c)
        pfmul     mm2, mm0                ; (kxy, kyz)
        mov       eax, [ebp + 8]          ; pOut
        pfmul     mm3, mm0                ; (kxz, kyz)
        pfmul     mm4, mm4
        pfmul     mm5, mm5
        pfmul     mm4, mm0                ; (kxx, kyy)
        mov       ebx, [esp + 20]
        pfmul     mm5, mm0                ; kzz
        pfadd     mm4, mm1                ; (_11, _22)
        pfadd     mm5, mm1                ; (_33, c)
        movd      mm1, [esp + 12]
        pxor      mm0, mm0
        punpckldq mm1, mm1
        pfmul     mm6, mm1                ; (sx, sy)
        punpckldq mm5, mm0                ; (_33, 0)
        pfmul     mm7, mm1                ; sz
        movq      [eax + 48], mm0
        punpckldq mm7, mm6                ; (sz, sx)
        movq      mm1, mm2
        punpckhdq mm6, mm6                ; (sy, sy)
        movq      [eax + 40], mm5
        pfsub     mm2, mm7                ; (_21, _32)
        pfadd     mm1, mm7                ; (_12, _23)
        movq      mm7, mm3
        pfsub     mm3, mm6                ; _13
        movq      mm5, mm4
        punpckldq mm4, mm1                ; (_11, _12)
        punpckldq mm3, mm0                ; (_13, 0)
        punpckhdq mm1, mm0                ; (_23, 0)
        movq      [eax], mm4
        punpckldq mm7, mm7                ; (kxz, kxz)
        movq      [eax + 8], mm3
        punpckhdq mm0, const3dn_1_1       ; (0, 1)
        pfadd     mm7, mm6                ; kxz + sy
        movq      [eax + 24], mm1
        punpckhdq mm5, mm5                ; (_22, _22)
        movq      [eax + 56], mm0
        punpckhdq mm7, mm2                ; (_31, _32)
        punpckldq mm2, mm5                ; (_21, _22)
        movq      [eax + 32], mm7
        movq      [eax + 16], mm2
        mov       esp, ebp
        pop       ebp
        femms
        ret       12
    }
}

/* (mm4, mm5) = A x B, as (x, y) and (z, z). The vectors are registers, (x, y) and (z, ?); mm7 must be g_negate_high. Uses mm6 */
#define X3D_CROSS(AXY, AZ, BXY, BZ)                                                                          \
    __asm movq      mm4, BZ                                                                                  \
    __asm movq      mm5, AXY                                                                                 \
    __asm punpckhdq mm5, BXY                                                                                 \
    __asm punpckldq mm4, AZ                                                                                  \
    __asm pfmul     mm4, mm5                /* (Ay Bz, Az By) */                                             \
    __asm pxor      mm4, mm7                                                                                 \
    __asm movq      mm5, AZ                                                                                  \
    __asm movq      mm6, BXY                                                                                 \
    __asm punpckldq mm5, AXY                                                                                 \
    __asm punpckldq mm6, BZ                                                                                  \
    __asm pfmul     mm5, mm6                /* (Az Bx, Ax Bz) */                                             \
    __asm pxor      mm5, mm7                                                                                 \
    __asm pfacc     mm4, mm5                /* (x, y) = (Ay Bz - Az By, Az Bx - Ax Bz) */                    \
    __asm movq      mm5, BXY                                                                                 \
    __asm movq      mm6, BXY                                                                                 \
    __asm punpckldq mm6, mm5                                                                                 \
    __asm punpckhdq mm5, mm6                                                                                 \
    __asm pfmul     mm5, AXY                /* (Ax By, Ay Bx) */                                             \
    __asm pxor      mm5, mm7                                                                                 \
    __asm pfacc     mm5, mm5                /* z = Ax By - Ay Bx */

/* The two cameras differ only in the direction of z. Comes in with (mm0, mm1) = the way along z, ecx = pEye, edx = pUp
 * X = pUp x Z and Y = Z x X, each one unit long, are the columns of the matrix, -(X . Eye), -(Y . Eye), -(Z . Eye) its last row */
#define X3D_LOOK_AT_REST                                                                                     \
    X3D_NORMALIZE(mm0, mm1)                                                                                  \
    __asm movq      mm2, [edx]              /* (mm2, mm3) = Up */                                            \
    __asm movd      mm3, [edx + 8]                                                                           \
    __asm movq      mm7, g_negate_high                                                                       \
    X3D_CROSS(mm2, mm3, mm0, mm1)                                                                            \
    __asm movq      mm2, mm4                /* (mm2, mm3) = X */                                             \
    __asm movq      mm3, mm5                                                                                 \
    X3D_NORMALIZE(mm2, mm3)                                                                                  \
    __asm mov       eax, [esp + 4]                                                                           \
    __asm mov       ecx, [esp + 8]                                                                           \
    __asm movq      mm7, g_negate_high                                                                       \
    X3D_CROSS(mm0, mm1, mm2, mm3)           /* (mm4, mm5) = Y */                                             \
    __asm movq      mm6, mm2                                                                                 \
    __asm punpckldq mm6, mm4                /* (Xx, Yx) */                                                   \
    __asm movq      mm7, mm0                                                                                 \
    __asm pand      mm7, const3dn_dwordLo   /* (Zx, 0) */                                                    \
    __asm movq      [eax], mm6                                                                               \
    __asm movq      [eax + 8], mm7                                                                           \
    __asm movq      mm6, mm2                                                                                 \
    __asm punpckhdq mm6, mm4                /* (Xy, Yy) */                                                   \
    __asm movq      mm7, mm0                                                                                 \
    __asm psrlq     mm7, 32                 /* (Zy, 0) */                                                    \
    __asm movq      [eax + 16], mm6                                                                          \
    __asm movq      [eax + 24], mm7                                                                          \
    __asm movq      mm6, mm3                                                                                 \
    __asm punpckldq mm6, mm5                /* (Xz, Yz) */                                                   \
    __asm pand      mm1, const3dn_dwordLo   /* (Zz, 0) */                                                    \
    __asm movq      [eax + 32], mm6                                                                          \
    __asm movq      [eax + 40], mm1                                                                          \
    __asm movq      mm6, [ecx]              /* Eye */                                                        \
    __asm movd      mm7, [ecx + 8]                                                                           \
    __asm pfmul     mm2, mm6                                                                                 \
    __asm pfmul     mm3, mm7                                                                                 \
    __asm pfacc     mm2, mm2                                                                                 \
    __asm pfadd     mm2, mm3                /* X . Eye */                                                    \
    __asm pfmul     mm4, mm6                                                                                 \
    __asm pfmul     mm5, mm7                                                                                 \
    __asm pfacc     mm4, mm4                                                                                 \
    __asm pfadd     mm4, mm5                /* Y . Eye */                                                    \
    __asm pfmul     mm0, mm6                                                                                 \
    __asm pfmul     mm1, mm7                                                                                 \
    __asm pfacc     mm0, mm0                                                                                 \
    __asm pfadd     mm0, mm1                /* Z . Eye */                                                    \
    __asm punpckldq mm2, mm4                                                                                 \
    __asm punpckldq mm0, g_const_1_0        /* (Z . Eye, 1) */                                               \
    __asm pxor      mm2, g_const_nh_nl                                                                       \
    __asm pxor      mm0, g_negate_low                                                                        \
    __asm movq      [eax + 48], mm2                                                                          \
    __asm movq      [eax + 56], mm0

/* The camera at pEye looks to pAt; z points away from it (the left hand) */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixLookAtLH(D3DXMATRIX *pOut, const D3DXVECTOR3 *pEye, const D3DXVECTOR3 *pAt, const D3DXVECTOR3 *pUp)
{
    __asm {
        femms
        mov       eax, [esp + 12]         ; pAt
        mov       ecx, [esp + 8]          ; pEye
        movq      mm0, [eax]
        movd      mm1, [eax + 8]
        pfsub     mm0, [ecx]              ; pAt - pEye
        movd      mm2, [ecx + 8]
        mov       edx, [esp + 16]         ; pUp
        pfsub     mm1, mm2
        X3D_LOOK_AT_REST
        femms
        ret       16
    }
}

/* The same with z towards the camera (the right hand) */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixLookAtRH(D3DXMATRIX *pOut, const D3DXVECTOR3 *pEye, const D3DXVECTOR3 *pAt, const D3DXVECTOR3 *pUp)
{
    __asm {
        femms
        mov       eax, [esp + 12]         ; pAt
        mov       ecx, [esp + 8]          ; pEye
        movq      mm0, [eax]
        movd      mm1, [eax + 8]
        pfsubr    mm0, [ecx]              ; pEye - pAt
        movd      mm2, [ecx + 8]
        mov       edx, [esp + 16]         ; pUp
        pfsubr    mm1, mm2
        X3D_LOOK_AT_REST
        femms
        ret       16
    }
}

/* D3DXMatrixTransformation with two things done as only the Athlon can: the rotations, and the halves of a register changed over with one instruction. All else is the same */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixTransformation_K7(D3DXMATRIX *pOut, const D3DXVECTOR3 *pScalingCenter, const D3DXQUATERNION *pScalingRotation, const D3DXVECTOR3 *pScaling, const D3DXVECTOR3 *pRotationCenter, const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation)
{
    __asm {
        push      ebp
        mov       ebp, esp
        sub       esp, 192
        mov       edx, [ebp + 20]         ; pScaling
        mov       ecx, [ebp + 16]         ; pScalingRotation
        and       esp, -8
        test      edx, edx
        mov       eax, [ebp + 8]          ; pOut
        je        no_scaling
        test      ecx, ecx
        je        only_scaling
        X3D_SCALING(esp, edx)
        lea       eax, [esp + 64]
        X3D_ROTATION_FROM_QUATERNION_K7(eax, ecx) ; Sr
        mov       edx, [ebp + 12]         ; pScalingCenter
        test      edx, edx
        je        no_centre
        X3D_TRANSPOSE_1(esp + 128, esp + 64)    ; Sr^-1
        X3D_TRANSPOSE_2(esp + 128, esp + 64)
        mov       eax, [ebp + 8]          ; pOut

        ; pOut = Sc^-1: the identity with -Sc in the last row
        movq      mm3, [edx]
        movd      mm4, [edx + 8]
        movd      mm1, dword ptr const3dn_1_N1 ; (1, 0)
        pxor      mm0, mm0
        pswapd    mm2, mm1                ; (0, 1)
        movq      [eax], mm1
        movq      [eax + 8], mm0
        movq      [eax + 16], mm2
        movq      [eax + 24], mm0
        movq      [eax + 32], mm0
        movq      [eax + 40], mm1
        pfsub     mm2, mm4
        pfsub     mm0, mm3
        movq      [eax + 56], mm2
        movq      [eax + 48], mm0
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 128) ; * Sr^-1
        X3D_MATRIX_MULTIPLY(eax, eax, esp)      ; * S
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 64) ; * Sr

        ; * Sc
        movq      mm0, [edx]
        movq      mm1, [eax + 48]
        movd      mm2, [edx + 8]
        movd      mm3, [eax + 56]
        pfadd     mm0, mm1
        pfadd     mm2, mm3
        movq      [eax + 48], mm0
        movd      [eax + 56], mm2
        jmp       rotation
no_centre:
        mov       eax, [ebp + 8]          ; pOut
        X3D_TRANSPOSE_1(eax, esp + 64)          ; Sr^-1
        X3D_TRANSPOSE_2(eax, esp + 64)
        X3D_MATRIX_MULTIPLY(eax, eax, esp)      ; * S
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 64) ; * Sr
        jmp       rotation
only_scaling:
        X3D_SCALING(eax, edx)
        jmp       rotation
no_scaling:
        ; the identity
        movd      mm1, dword ptr const3dn_1_N1
        pxor      mm0, mm0
        pswapd    mm2, mm1
        movq      [eax], mm1
        movq      [eax + 8], mm0
        movq      [eax + 16], mm2
        movq      [eax + 24], mm0
        movq      [eax + 32], mm0
        movq      [eax + 40], mm1
        movq      [eax + 48], mm0
        movq      [eax + 56], mm2
rotation:
        mov       ecx, [ebp + 28]         ; pRotation
        mov       edx, [ebp + 24]         ; pRotationCenter
        test      ecx, ecx
        je        translation
        X3D_ROTATION_FROM_QUATERNION_K7(esp + 64, ecx) ; R
        test      edx, edx
        je        no_rotation_centre
        X3D_MOVE(eax, pfsub, edx)               ; * Rc^-1
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 64) ; * R
        X3D_MOVE(eax, pfadd, edx)               ; * Rc
        jmp       translation
no_rotation_centre:
        X3D_MATRIX_MULTIPLY(eax, eax, esp + 64) ; * R
translation:
        mov       ecx, [ebp + 32]         ; pTranslation
        test      ecx, ecx
        je        done
        X3D_MOVE(eax, pfadd, ecx)               ; * T
done:
        mov       esp, ebp
        pop       ebp
        femms
        ret       28
    }
}

/* The way of x3d_D3DXMatrixInverse_inline (x3d_inline.h; the names of the steps are there), with the Athlon's instructions. The four pairs of pairs of cofactors are at [esp]. If the determinant is 0, pOut stays
 * as it is and the answer is 0xffffffff, not NULL as the SDK says */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixInverse_K7(D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM)
{
    __asm {
        mov       edx, [esp + 12]         ; pM
        sub       esp, 64

        ; the determinants of the columns 1 and 2
        movq      mm1, [edx + 16]
        movq      mm2, [edx + 32]
        pswapd    mm5, mm1                ; (M22, M21)
        movq      mm3, [edx + 48]
        pswapd    mm4, mm2                ; (M32, M31)
        movq      mm0, [edx]
        pswapd    mm6, mm3                ; (M42, M41)
        pswapd    mm7, mm2                ; (M32, M31)
        pfmul     mm5, mm0                ; (M11 M22, M12 M21)
        pfmul     mm4, mm0                ; (M11 M32, M12 M31)
        pfmul     mm6, mm0                ; (M11 M42, M12 M41)
        pswapd    mm0, mm3                ; (M42, M41)
        pfmul     mm7, mm1                ; (M21 M32, M22 M31)
        pfnacc    mm5, mm4                ; (d12, d13)
        pfmul     mm1, mm0                ; (M21 M42, M22 M41)
        pfmul     mm2, mm0                ; (M31 M42, M32 M41)
        pfnacc    mm6, mm7                ; (d14, d23)
        pfnacc    mm1, mm2                ; (d24, d34)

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
        movq      [esp + 8], mm2          ; d23 r4 + d34 r2 - d24 r3
        movq      mm2, mm5
        punpckhdq mm3, mm3
        punpckhdq mm2, mm2
        pfmul     mm3, [edx + 8]
        pfmul     mm2, mm0
        pfmul     mm4, mm7
        pfsub     mm2, mm4
        pfadd     mm2, mm3
        movq      [esp + 24], mm2         ; d13 r4 - d14 r3 + d34 r1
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
        movq      [esp + 40], mm0         ; d12 r4 + d24 r1 - d14 r2
        punpckhdq mm5, mm5
        punpckhdq mm6, mm6
        pfmul     mm2, mm7
        pfmul     mm5, [edx + 24]
        movq      mm0, [edx + 8]
        pfmul     mm6, [edx + 8]
        pfsub     mm2, mm5
        pfadd     mm2, mm6
        movq      [esp + 56], mm2         ; d12 r3 - d13 r2 + d23 r1

        ; the determinants of the columns 3 and 4; mm0 has row 1 already
        movq      mm1, [edx + 24]
        movq      mm2, [edx + 40]
        movq      mm3, [edx + 56]
        pswapd    mm5, mm1
        pswapd    mm4, mm2
        pfmul     mm5, mm0
        pswapd    mm6, mm3
        pfmul     mm4, mm0
        pswapd    mm7, mm2
        pfmul     mm6, mm0
        pswapd    mm0, mm3
        pfnacc    mm5, mm4                ; (d12, d13)
        pfmul     mm7, mm1
        pfmul     mm1, mm0
        pfmul     mm2, mm0
        pfnacc    mm6, mm7                ; (d14, d23)
        pfnacc    mm1, mm2                ; (d24, d34)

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
        movq      [esp], mm2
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
        movq      [esp + 16], mm2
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
        movq      [esp + 32], mm0
        punpckhdq mm5, mm5
        punpckhdq mm6, mm6
        pfmul     mm2, mm7
        pfmul     mm5, [edx + 16]
        pfmul     mm6, [edx]
        pfsub     mm2, mm5
        pfadd     mm2, mm6
        movq      [esp + 48], mm2

        ; the determinant = M11 c1 - M21 c2 + M31 c3 - M41 c4; ci is the high half of the first pair with row i left out
        punpckhdq mm0, mm2                ; (c3, c4)
        punpckldq mm7, mm4                ; (M31, M41)
        movq      mm3, [edx]
        movq      mm1, [esp]
        punpckldq mm3, [edx + 16]         ; (M11, M21)
        punpckhdq mm1, [esp + 16]         ; (c1, c2)
        pfmul     mm0, mm7
        pfmul     mm3, mm1
        pfnacc    mm0, mm3
        mov       eax, [esp + 72]         ; pDeterminant
        pfacc     mm0, mm0                ; the determinant
        test      eax, eax                ; the flags last until the jump
        movq      mm4, mm0
        je        divide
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
        pswapd    mm1, mm0                ; (-1, 1) / determinant
        jne       done
        mov       eax, [esp + 68]         ; pOut
        X3D_INVERSE_COLUMNS(eax, esp)
        X3D_INVERSE_COLUMNS(eax + 8, esp + 32)
done:
        femms
        add       esp, 64
        ret       12
    }
}

/* pOut = pM1 * pM2 with rows and columns changed over; pOut may be one of them. M2 goes onto the stack with rows and columns changed over; its rows there times M1's rows are the rows of the result.
 * If pOut is M1, they are kept on the stack until M1 is not needed any more */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixMultiplyTranspose(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    __asm {
        femms
        sub       esp, 68
        mov       edx, [esp + 80]         ; pM2
        mov       [esp + 64], ebp
        mov       ebp, esp
        and       esp, -8                 ; an address that can be divided by 8
        X3D_TRANSPOSE_1(esp, edx)
        mov       ecx, [ebp + 76]         ; pM1
        cmp       ecx, [ebp + 72]         ; pOut; the flags last until the jump
        X3D_TRANSPOSE_2(esp, edx)
        je        in_place
        mov       eax, [ebp + 72]         ; pOut
        X3D_ROW_TIMES_COLUMNS(eax, esp, ecx)
        X3D_ROW_TIMES_COLUMNS(eax + 16, esp + 16, ecx)
        X3D_ROW_TIMES_COLUMNS(eax + 32, esp + 32, ecx)
        X3D_ROW_TIMES_COLUMNS(eax + 48, esp + 48, ecx)
        mov       esp, ebp
        mov       ebp, [esp + 64]
        add       esp, 68
        femms
        ret       12
in_place:
        mov       eax, [ebp + 72]         ; pOut
        X3D_ROW_TIMES_COLUMNS(esp, esp, ecx)    ; each over the row that it came from
        X3D_ROW_TIMES_COLUMNS(esp + 16, esp + 16, ecx)
        X3D_ROW_TIMES_COLUMNS(esp + 32, esp + 32, ecx)
        X3D_ROW_TIMES_COLUMNS(eax + 48, esp + 48, ecx) ; the last one can go to its place
        movq      mm0, [esp]
        movq      mm1, [esp + 8]
        movq      mm2, [esp + 16]
        movq      mm3, [esp + 24]
        movq      mm4, [esp + 32]
        movq      mm5, [esp + 40]
        movq      [eax], mm0
        movq      [eax + 8], mm1
        movq      [eax + 16], mm2
        movq      [eax + 24], mm3
        movq      [eax + 32], mm4
        movq      [eax + 40], mm5
        mov       esp, ebp
        mov       ebp, [esp + 64]
        add       esp, 68
        femms
        ret       12
    }
}

/* pOut = the inverse of pM. If there is none, pOut stays as it is, and it is still pOut that comes back, not NULL as the SDK says: a slip of the library */
__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixInverse(D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM)
{
    __asm {
        femms
        push      dword ptr [esp + 12]    ; the three arguments again, each time the last one
        push      dword ptr [esp + 12]    ; pDeterminant
        push      dword ptr [esp + 12]    ; pOut
        call      x3d_D3DXMatrixInverse_inline
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}
