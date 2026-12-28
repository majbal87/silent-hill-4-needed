/* x3d_quat.cpp: quaternions, for AMD's 3DNow!. After the library's code; assembly there too (x3d.h says by what signs, and what the instructions do). Whatever the SDK says of the functions without x3d_ holds for
 * these. a_sin and its sisters use ebx and esi without saving them, so every function here that calls one saves these two. x3d_D3DXQuaternionExp_K7 is not in the game: the linker left it out */
#include "x3d.h"

static const __m64 const3dn_NegQuarters = { 0xbe800000be800000 };           /* (-0.25, -0.25) */

/* pOut = pQ1 * pQ2: first the turn pQ1, then pQ2. With a = Q1 and b = Q2:
 *   x = aw bx + ax bw + az by - ay bz     y = aw by + ay bw + ax bz - az bx     z = aw bz + az bw + ay bx - ax by     w = aw bw - ax bx - ay by - az bz */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionMultiply(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2)
{
    __asm {
        mov       edx, [esp + 12]         ; pQ2
        mov       eax, [esp + 8]          ; pQ1
        movq      mm2, [edx]              ; (bx, by)
        movq      mm3, [edx + 8]          ; (bz, bw)
        movq      mm4, mm2
        movq      mm5, mm3
        movq      mm0, [eax]              ; (ax, ay)
        punpckhdq mm4, mm2
        punpckhdq mm5, mm3
        movq      mm1, [eax + 8]          ; (az, aw)
        punpckldq mm4, mm2                ; (by, bx)
        punpckldq mm5, mm3                ; (bw, bz)
        mov       eax, [esp + 4]          ; pOut
        movq      mm6, mm4
        movq      mm7, mm5
        pfmul     mm2, mm1                ; (bx az, by aw)
        pxor      mm5, const3dn_SignBitLo
        pfmul     mm3, mm0                ; (bz ax, bw ay)
        pxor      mm2, const3dn_SignBitLo ; (-bx az, by aw)
        pfmul     mm5, mm0                ; (-bw ax, bz ay)
        pfmul     mm4, mm1                ; (by az, bx aw)
        pfadd     mm2, mm3                ; (the parts of y)
        movq      mm3, [edx]
        pfsub     mm4, mm5                ; (the parts of x)
        movq      mm5, [edx + 8]
        pfmul     mm7, mm1                ; (bw az, bz aw)
        pxor      mm6, const3dn_SignBitLo
        pfacc     mm4, mm2                ; x, y
        pfmul     mm6, mm0                ; (-by ax, bx ay)
        pxor      mm5, const3dn_SignBitLo
        pfmul     mm3, mm0                ; (bx ax, by ay)
        movq      [eax], mm4
        pfmul     mm5, mm1                ; (-bz az, bw aw)
        pfadd     mm6, mm7                ; (the parts of z)
        pfsub     mm5, mm3                ; (the parts of w)
        pfacc     mm6, mm5                ; z, w
        movq      [eax + 8], mm6
        femms
        ret       12
    }
}

/* pOut = pQ, one unit long. One that is too short becomes 0 */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionNormalize(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    __asm {
        mov       edx, [esp + 8]          ; pQ
        movq      mm0, [edx]              ; (x, y)
        movq      mm2, [edx + 8]          ; (z, w)
        movq      mm1, mm0
        pfmul     mm0, mm0
        movq      mm3, mm2
        pfmul     mm2, mm2
        pfadd     mm0, mm2
        mov       eax, [esp + 4]          ; pOut
        pfacc     mm0, mm0                ; x * x + y * y + z * z + w * w
        movq      mm5, mm0
        pfrsqrt   mm4, mm0                ; 1 / length, 15 bits of it
        pfcmpgt   mm5, const3dn_FltMin    ; is there a length?
        movq      mm2, mm4
        pfmul     mm2, mm4
        pfrsqit1  mm0, mm2                ; two steps make 24 bits of them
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

/* The axis and the angle of a turn; each may be NULL if nobody wants it. The axis is one unit long only if pQ was. An angle is 2 * acos(w). Without a length: the x axis and 0 */
__declspec(naked) void WINAPI x3d_D3DXQuaternionToAxisAngle(const D3DXQUATERNION *pQ, D3DXVECTOR3 *pAxis, FLOAT *pAngle)
{
    __asm {
        sub       esp, 8
        mov       ecx, [esp + 12]         ; pQ
        movq      mm7, const3dn_FltMin
        movq      mm5, [ecx]              ; (x, y)
        movq      mm1, [ecx + 8]          ; (z, w)
        movq      mm2, mm5
        pfmul     mm5, mm5
        movq      mm0, mm1
        mov       edx, [esp + 16]         ; pAxis
        pfmul     mm1, mm1
        pfadd     mm5, mm1
        mov       [esp], ebx
        pfacc     mm5, mm5                ; x * x + y * y + z * z + w * w
        pfcmpge   mm7, mm5                ; too short?
        mov       [esp + 4], esi
        pfrsqrt   mm1, mm5                ; 1 / length, 15 bits of it
        movd      eax, mm7
        test      eax, eax
        movq      mm4, mm1
        mov       ecx, [esp + 20]         ; pAngle
        jne       nothing
        test      edx, edx                ; the flags last until the jump below
        pfmul     mm1, mm1
        je        angle                   ; no axis wanted
        pfrsqit1  mm1, mm5
        pfrcpit2  mm1, mm4                ; 1 / length
        pfmul     mm2, mm1
        pfmul     mm1, mm0
        movq      [edx], mm2
        movd      [edx + 8], mm1
angle:
        test      ecx, ecx
        je        done
        punpckhdq mm0, mm0                ; w
        call      a_acos
        mov       ecx, [esp + 20]
        pfmul     mm0, const3dn_2_2
        movd      [ecx], mm0
        jmp       done
nothing:
        ; no turn: the x axis, 0
        test      edx, edx
        pxor      mm1, mm1
        je        noaxis
        movq      mm0, const3dn_1_N1
        movq      [edx + 4], mm1          ; y = z = 0
        movd      [edx], mm0              ; x = 1
noaxis:
        test      ecx, ecx
        je        done
        movd      [ecx], mm1              ; 0
done:
        mov       ebx, [esp]
        mov       esi, [esp + 4]
        add       esp, 8
        femms
        ret       12
    }
}

/* The parts that the two versions of D3DXQuaternionRotationMatrix share. X3D_DIAGONAL: edx = M. The four 16-bit words of mm6 then say, 0 or 0xffff, from the lowest: 0 >= _11 + _22 + _33, _11 >= _22,
 * _22 >= _33, _11 >= _33. The sums for the four cases are in mm0 (w), mm1 (x), mm2 (y) and mm3 (z), each in the low half, without the 1 that belongs to them; mm5 = (_31, _32) */
#define X3D_DIAGONAL                                                                                         \
    __asm movq      mm0, [edx]              /* (_11, _12) */                                                 \
    __asm pxor      mm6, mm6                                                                                 \
    __asm movd      mm4, [edx + 20]         /* _22 */                                                        \
    __asm movq      mm1, mm0                                                                                 \
    __asm movq      mm2, mm0                                                                                 \
    __asm movq      mm3, mm0                                                                                 \
    __asm pfadd     mm0, mm4                                                                                 \
    __asm movd      mm5, [edx + 40]         /* _33 */                                                        \
    __asm pfsub     mm1, mm4                                                                                 \
    __asm pfsubr    mm2, mm4                                                                                 \
    __asm pfsubr    mm3, mm5                                                                                 \
    __asm pfadd     mm0, mm5                /* _11 + _22 + _33 */                                            \
    __asm pfsub     mm1, mm5                /* (_11 - _22 - _33, _12) */                                     \
    __asm pfsub     mm2, mm5                /* (_22 - _11 - _33, -_12) */                                    \
    __asm movq      mm5, [edx + 32]         /* (_31, _32) */                                                 \
    __asm pfsub     mm3, mm4                /* _33 - _11 - _22 */                                            \
    __asm punpckldq mm0, mm2                                                                                 \
    __asm movq      mm7, mm2                                                                                 \
    __asm punpckldq mm6, mm1                                                                                 \
    __asm punpckldq mm7, mm1                                                                                 \
    __asm punpckldq mm3, mm3                                                                                 \
    __asm pfcmpge   mm6, mm0                /* (0 >= _11 + _22 + _33, _11 >= _22) */                         \
    __asm pfcmpge   mm7, mm3                /* (_22 >= _33, _11 >= _33) */                                   \
    __asm packssdw  mm6, mm7

#define X3D_W_GREATEST                                                                                       \
    __asm pfadd     mm0, const3dn_1_N1      /* 4 w w */                                                      \
    __asm movd      mm3, [edx + 24]         /* _23 */                                                        \
    __asm movd      mm7, [edx + 8]          /* _13 */                                                        \
    __asm pfrsqrt   mm4, mm0                                                                                 \
    __asm punpckldq mm3, mm5                /* (_23, _31) */                                                 \
    __asm punpckldq mm7, mm7                                                                                 \
    __asm movq      mm2, mm4                                                                                 \
    __asm punpckldq mm0, mm0                                                                                 \
    __asm pfmul     mm4, mm4                                                                                 \
    __asm punpckhdq mm5, mm7                /* (_32, _13) */                                                 \
    __asm movd      mm6, [edx + 16]         /* _21 */                                                        \
    __asm pfrsqit1  mm4, mm0                /* 1 / root, sharpened */                                        \
    __asm punpckhdq mm1, mm1                /* _12 */                                                        \
    __asm pfsub     mm3, mm5                /* (_23 - _32, _31 - _13) */                                     \
    __asm pfrcpit2  mm4, mm2                                                                                 \
    __asm pfsub     mm1, mm6                /* _12 - _21 */                                                  \
    __asm pfmul     mm4, const3dn_halves    /* 0.5 / root = 1 / (4 w) */                                     \
    __asm mov       eax, [esp + 4]                                                                           \
    __asm pfmul     mm0, mm4                /* w */                                                          \
    __asm pfmul     mm1, mm4                /* z */                                                          \
    __asm pfmul     mm3, mm4                /* (x, y) */                                                     \
    __asm punpckldq mm1, mm0                /* (z, w) */                                                     \
    __asm movq      [eax], mm3                                                                               \
    __asm movq      [eax + 8], mm1

#define X3D_X_GREATEST                                                                                       \
    __asm pfadd     mm1, const3dn_1_N1      /* 4 x x */                                                      \
    __asm punpckhdq mm2, mm2                /* _12 */                                                        \
    __asm pfrsqrt   mm4, mm1                                                                                 \
    __asm movd      mm3, [edx + 16]         /* _21 */                                                        \
    __asm movq      mm0, mm4                                                                                 \
    __asm pfmul     mm4, mm4                                                                                 \
    __asm punpckldq mm1, mm1                                                                                 \
    __asm punpckldq mm5, [edx + 24]         /* (_31, _23) */                                                 \
    __asm pfsub     mm3, mm2                /* _21 + _12 */                                                  \
    __asm pfrsqit1  mm4, mm1                /* 1 / root, sharpened */                                        \
    __asm movd      mm7, [edx + 8]                                                                           \
    __asm punpckhdq mm6, mm6                /* _32 */                                                        \
    __asm pfrcpit2  mm4, mm0                                                                                 \
    __asm punpckldq mm7, mm6                /* (_13, _32) */                                                 \
    __asm pfmul     mm4, const3dn_halves    /* 0.5 / root = 1 / (4 x) */                                     \
    __asm pxor      mm7, const3dn_SignBitHi /* (_13, -_32) */                                                \
    __asm pfmul     mm1, mm4                /* x */                                                          \
    __asm pfadd     mm5, mm7                /* (_31 + _13, _23 - _32) */                                     \
    __asm pfmul     mm3, mm4                /* y */                                                          \
    __asm mov       eax, [esp + 4]                                                                           \
    __asm pfmul     mm5, mm4                /* (z, w) */                                                     \
    __asm punpckldq mm1, mm3                                                                                 \
    __asm movq      [eax + 8], mm5                                                                           \
    __asm movq      [eax], mm1

#define X3D_Y_GREATEST                                                                                       \
    __asm pfadd     mm2, const3dn_1_N1      /* 4 y y */                                                      \
    __asm punpckhdq mm1, mm1                /* _12 */                                                        \
    __asm movq      mm6, mm5                                                                                 \
    __asm pfrsqrt   mm4, mm2                                                                                 \
    __asm movd      mm3, [edx + 24]         /* _23 */                                                        \
    __asm punpckhdq mm6, mm6                                                                                 \
    __asm movq      mm0, mm4                                                                                 \
    __asm pfmul     mm4, mm4                                                                                 \
    __asm punpckldq mm2, mm2                                                                                 \
    __asm punpckldq mm6, [edx + 8]          /* (_32, _13) */                                                 \
    __asm punpckldq mm3, mm5                /* (_23, _31) */                                                 \
    __asm pfrsqit1  mm4, mm2                /* 1 / root, sharpened */                                        \
    __asm movd      mm7, [edx + 16]                                                                          \
    __asm pfrcpit2  mm4, mm0                                                                                 \
    __asm pxor      mm6, const3dn_SignBitHi /* (_32, -_13) */                                                \
    __asm pfadd     mm1, mm7                /* _12 + _21 */                                                  \
    __asm pfmul     mm4, const3dn_halves    /* 0.5 / root = 1 / (4 y) */                                     \
    __asm pfadd     mm3, mm6                /* (_23 + _32, _31 - _13) */                                     \
    __asm pfmul     mm1, mm4                /* x */                                                          \
    __asm pfmul     mm2, mm4                /* y */                                                          \
    __asm pfmul     mm3, mm4                /* (z, w) */                                                     \
    __asm punpckldq mm1, mm2                                                                                 \
    __asm movq      [eax + 8], mm3                                                                           \
    __asm movq      [eax], mm1

#define X3D_Z_GREATEST                                                                                       \
    __asm pfadd     mm3, const3dn_1_N1      /* 4 z z */                                                      \
    __asm punpckhdq mm1, mm1                /* _12 */                                                        \
    __asm pfrsqrt   mm2, mm3                                                                                 \
    __asm movd      mm4, [edx + 8]          /* _13 */                                                        \
    __asm punpckhdq mm6, mm6                /* _32 */                                                        \
    __asm movq      mm0, mm2                                                                                 \
    __asm pfmul     mm2, mm2                                                                                 \
    __asm punpckldq mm3, mm3                                                                                 \
    __asm punpckldq mm5, [edx + 24]         /* (_31, _23) */                                                 \
    __asm punpckldq mm4, mm6                /* (_13, _32) */                                                 \
    __asm pfrsqit1  mm2, mm3                /* 1 / root, sharpened */                                        \
    __asm movd      mm7, [edx + 16]                                                                          \
    __asm pfrcpit2  mm2, mm0                                                                                 \
    __asm pfsub     mm1, mm7                /* _12 - _21 */                                                  \
    __asm pfadd     mm5, mm4                /* (_31 + _13, _23 + _32) */                                     \
    __asm pfmul     mm2, const3dn_halves    /* 0.5 / root = 1 / (4 z) */                                     \
    __asm pfmul     mm3, mm2                /* z */                                                          \
    __asm pfmul     mm1, mm2                /* w */                                                          \
    __asm pfmul     mm5, mm2                /* (x, y) */                                                     \
    __asm punpckldq mm3, mm1                                                                                 \
    __asm movq      [eax], mm5                                                                               \
    __asm movq      [eax + 8], mm3

/* The quaternion of a matrix that turns. The greatest of x, y, z, w is worked out first, as a root of the diagonal, and the others by dividing by it: that is the most exact way.
 * If the diagonal's sum is positive, w is taken */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionRotationMatrix(D3DXQUATERNION *pOut, const D3DXMATRIX *pM)
{
    __asm {
        mov       edx, [esp + 8]          ; pM
        X3D_DIAGONAL
        packsswb  mm6, mm6                ; a byte for each of the four answers
        movd      ecx, mm6
        test      ecx, 1
        movq      mm6, mm5                ; (_31, _32); the flags last until the jump
        mov       eax, ecx
        jne       diagonal
        X3D_W_GREATEST
        femms
        ret       8
diagonal:
        and       eax, 0xff00ff00         ; is _11 the greatest?
        cmp       eax, 0xff00ff00
        mov       eax, [esp + 4]          ; pOut
        jne       not_x
        X3D_X_GREATEST
        femms
        ret       8
not_x:
        test      ecx, 0x10000            ; is _22 >= _33?
        mov       eax, [esp + 4]          ; pOut
        je        z
        X3D_Y_GREATEST
        femms
        ret       8
z:
        X3D_Z_GREATEST
        femms
        ret       8
    }
}

/* The same for the Athlon, which can fetch the answers with one instruction (pmovmskb): two bits for each */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionRotationMatrix_K7(D3DXQUATERNION *pOut, const D3DXMATRIX *pM)
{
    __asm {
        mov       edx, [esp + 8]          ; pM
        X3D_DIAGONAL
        pmovmskb  ecx, mm6
        test      ecx, 1
        movq      mm6, mm5                ; (_31, _32); the flags last until the jump
        mov       eax, ecx
        jne       diagonal
        X3D_W_GREATEST
        femms
        ret       8
diagonal:
        and       eax, 0xcc               ; is _11 the greatest?
        cmp       eax, 0xcc
        jne       not_x
        X3D_X_GREATEST
        femms
        ret       8
not_x:
        test      ecx, 0x10               ; is _22 >= _33?
        mov       eax, [esp + 4]          ; pOut
        je        z
        X3D_Y_GREATEST
        femms
        ret       8
z:
        X3D_Z_GREATEST
        femms
        ret       8
    }
}

/* The quaternion of three turns: first Roll round z, then Pitch round x, then Yaw round y */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionRotationYawPitchRoll(D3DXQUATERNION *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll)
{
    __asm {
        femms
        movq      mm0, g_const_half
        push      ebx
        push      esi
        sub       esp, 24
        movq      mm1, mm0
        pfmul     mm0, [esp + 48]         ; (Roll / 2, whatever stands behind the arguments)
        pfmul     mm1, [esp + 40]         ; (Yaw / 2, Pitch / 2)
        movq      [esp + 16], mm1
        call      a_sincos
        movq      [esp], mm0
        movq      mm0, [esp + 16]         ; Pitch / 2
        punpckhdq mm0, mm0
        call      a_sincos
        movq      [esp + 8], mm0
        movq      mm0, [esp + 16]         ; Yaw / 2
        call      a_sincos
        movq      mm1, [esp]
        movq      mm2, [esp + 8]
        mov       eax, [esp + 36]         ; pOut
        X3D_QUATERNION_FROM_ANGLES(g_negate_high)
        movq      [eax], mm0
        movq      [eax + 8], mm3
        femms
        add       esp, 24
        pop       esi
        pop       ebx
        ret       16
    }
}

/* The quaternion that turns by Angle round pV: (pV one unit long) * sin(Angle / 2), cos(Angle / 2) */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionRotationAxis(D3DXQUATERNION *pOut, const D3DXVECTOR3 *pV, FLOAT Angle)
{
    __asm {
        sub       esp, 24
        mov       [esp + 16], ebx
        mov       [esp + 12], esi
        mov       [esp + 20], ebp
        mov       ebp, esp
        and       esp, -8                 ; room for a vector on the stack, at an address that can be divided by 8
        mov       edx, esp
        femms
        push      dword ptr [ebp + 32]    ; pV
        push      edx
        call      x3d_D3DXVec3Normalize   ; its result comes to [esp]
        movd      mm0, [ebp + 36]         ; Angle
        pfmul     mm0, g_const_half
        call      a_sincos
        mov       eax, [ebp + 28]         ; pOut
        movq      mm1, [esp]
        movd      mm2, [esp + 8]
        movq      mm3, mm0
        punpckhdq mm3, mm3                ; (sine, sine)
        pfmul     mm1, mm3
        pfmul     mm2, mm3
        punpckldq mm2, mm0                ; (z, w)
        movq      [eax], mm1
        movq      [eax + 8], mm2
        femms
        mov       esp, ebp
        mov       ebx, [esp + 16]
        mov       esi, [esp + 12]
        mov       ebp, [esp + 20]
        add       esp, 24
        ret       12
    }
}

/* From pQ1 to pQ2 on the shortest way with even speed: (sin((1 - t) angle) Q1 + sin(t angle) Q2) / sin(angle), cos(angle) = Q1 . Q2. If the two are nearly the same, simply (1 - t) Q1 + t Q2.
 * Of the 24 bytes on the stack: 0: 1 - t, 4: 1 / sine, 8: the angle, 12: the sign for Q2, 16: esi, 20: ebx */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionSlerp(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, FLOAT t)
{
    __asm {
        femms
        sub       esp, 24
        mov       ecx, [esp + 32]         ; pQ1
        mov       edx, [esp + 36]         ; pQ2
        mov       [esp + 20], ebx
        mov       [esp + 16], esi
        movd      mm0, dword ptr g_const_1
        movq      mm1, [ecx]
        pfmul     mm1, [edx]
        movq      mm2, [ecx + 8]
        pfmul     mm2, [edx + 8]
        pfadd     mm1, mm2
        pxor      mm7, mm7
        movd      mm4, [esp + 40]         ; t
        pfsub     mm0, mm4
        pfacc     mm1, mm1                ; Q1 . Q2
        pfcmpge   mm7, mm1                ; is it negative? Then the way to -Q2 is shorter
        movq      mm6, g_const_niner
        pand      mm7, g_const_nh_nl      ; the sign for Q2
        pxor      mm1, mm7                ; the cosine, now never negative
        pfcmpge   mm6, mm1                ; 0.99999 >= cosine?
        movd      eax, mm6
        movq      mm3, mm1
        pfmul     mm3, mm3
        pfsubr    mm3, g_const_1          ; sine^2
        test      eax, eax                ; the flags last until the jump
        je        weights
        pfrsqrt   mm4, mm3                ; 1 / sine
        movq      mm2, mm4
        movd      [esp + 12], mm7
        pfmul     mm2, mm4
        pfrsqit1  mm3, mm2
        pfrcpit2  mm3, mm4
        pfrcp     mm2, mm3                ; the sine
        movq      mm4, mm3
        pfrcpit1  mm4, mm2
        pfrcpit2  mm4, mm2
        movd      [esp], mm0
        movd      [esp + 4], mm3
        movq      mm0, mm1                ; a_atan2(cosine, sine)
        movq      mm1, mm4
        call      a_atan2
        movd      mm1, [esp + 40]         ; t
        movd      [esp + 8], mm0
        pfmul     mm0, mm1                ; t * angle
        call      a_sin
        movd      [esp + 40], mm0         ; sin(t * angle) goes into the place of the argument t
        movd      mm1, [esp]
        movd      mm0, [esp + 8]
        pfmul     mm0, mm1                ; (1 - t) * angle
        call      a_sin
        movd      mm4, [esp + 40]         ; it again
        movd      mm1, [esp + 4]
        movd      mm7, [esp + 12]
        pfmul     mm0, mm1                ; the weight of Q1
        pfmul     mm4, mm1                ; the weight of Q2
weights:
        mov       ecx, [esp + 32]         ; pQ1
        mov       edx, [esp + 36]         ; pQ2
        mov       eax, [esp + 28]         ; pOut
        pxor      mm4, mm7                ; with its sign; if we came here directly, mm0 = 1 - t and mm4 = t
        punpckldq mm0, mm0                ; both halves
        punpckldq mm4, mm4
        movq      mm5, mm0
        movq      mm6, mm4
        pfmul     mm0, [ecx]
        pfmul     mm4, [edx]
        pfmul     mm5, [ecx + 8]
        pfmul     mm6, [edx + 8]
        pfadd     mm0, mm4
        pfadd     mm5, mm6
        movq      [eax], mm0
        movq      [eax + 8], mm5
        femms
        mov       ebx, [esp + 20]
        mov       esi, [esp + 16]
        add       esp, 24
        ret       16
    }
}

/* With s = f + g: from (pQ1 to pQ2 by s) to (pQ1 to pQ3 by s), by g / s. All with Slerp */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionBaryCentric(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, const D3DXQUATERNION *pQ3, FLOAT f, FLOAT g)
{
    __asm {
        sub       esp, 36
        mov       [esp + 32], ebp
        mov       ebp, esp
        and       esp, -8                 ; room for two quaternions on the stack, at an address that can be divided by 8
        mov       edx, esp
        femms
        movd      mm0, [ebp + 56]         ; f
        movd      mm1, [ebp + 60]         ; g
        pfadd     mm0, mm1                ; s
        movd      [ebp + 56], mm0         ; s goes into the place of the argument f

        ; Qa = Slerp(pQ1, pQ2, s)
        sub       esp, 4
        movd      [esp], mm0
        push      dword ptr [ebp + 48]    ; pQ2
        push      dword ptr [ebp + 44]    ; pQ1
        push      edx
        call      x3d_D3DXQuaternionSlerp

        ; Qb = Slerp(pQ1, pQ3, s)
        lea       edx, [esp + 16]
        push      dword ptr [ebp + 56]    ; s
        push      dword ptr [ebp + 52]    ; pQ3
        push      dword ptr [ebp + 44]    ; pQ1
        push      edx
        call      x3d_D3DXQuaternionSlerp

        ; Slerp(Qa, Qb, g / s)
        movd      mm0, [ebp + 56]         ; s
        movd      mm1, [ebp + 60]         ; g
        lea       edx, [esp + 16]
        lea       ecx, [esp]
        pfrcp     mm2, mm0
        pfrcpit1  mm0, mm2
        pfrcpit2  mm0, mm2
        pfmul     mm0, mm1                ; g / s
        sub       esp, 12
        mov       [esp + 4], edx
        mov       [esp], ecx
        movd      [esp + 8], mm0
        push      dword ptr [ebp + 40]    ; pOut
        call      x3d_D3DXQuaternionSlerp
        mov       eax, [ebp + 40]         ; pOut
        femms
        mov       esp, ebp
        mov       ebp, [esp + 32]
        add       esp, 36
        ret       24
    }
}

/* Slerp(Slerp(pQ1, pC, t), Slerp(pA, pB, t), 2 t (1 - t)): a curve from pQ1 to pC; pA and pB come from D3DXQuaternionSquadSetup */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionSquad(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pA, const D3DXQUATERNION *pB, const D3DXQUATERNION *pC, FLOAT t)
{
    __asm {
        ; Slerp(pQ1, pC, t); its result comes to [esp + 16]
        sub       esp, 48                 ; room for two quaternions and four arguments
        mov       eax, [esp + 72]         ; t
        mov       edx, [esp + 68]         ; pC
        mov       ecx, [esp + 56]         ; pQ1
        mov       [esp + 12], eax
        lea       eax, [esp + 16]
        mov       [esp + 8], edx
        mov       [esp + 4], ecx
        mov       [esp], eax
        call      x3d_D3DXQuaternionSlerp

        ; Slerp(pA, pB, t); it goes to [esp + 32], behind the first one
        sub       esp, 16                 ; it took its arguments from the stack, so their place again
        mov       eax, [esp + 72]         ; t
        mov       edx, [esp + 64]         ; pB
        mov       ecx, [esp + 60]         ; pA
        mov       [esp + 12], eax
        lea       eax, [esp + 32]
        mov       [esp + 8], edx
        mov       [esp + 4], ecx
        mov       [esp], eax
        call      x3d_D3DXQuaternionSlerp

        ; Slerp of the two by 2 t (1 - t)
        sub       esp, 16
        movd      mm0, [esp + 72]         ; t
        mov       eax, [esp + 52]         ; pOut
        movq      mm1, mm0
        lea       edx, [esp + 32]
        pfmul     mm0, mm0
        lea       ecx, [esp + 16]
        pfsub     mm1, mm0                ; t - t^2
        mov       [esp], eax
        mov       [esp + 8], edx
        mov       [esp + 4], ecx
        pfmul     mm1, const3dn_2_2       ; 2 t (1 - t)
        movd      [esp + 12], mm1
        call      x3d_D3DXQuaternionSlerp
        add       esp, 32
        femms
        ret       24
    }
}

/* pOut = (-x, -y, -z, w) / (x * x + y * y + z * z + w * w). Without a length: 0 */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionInverse(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    __asm {
        mov       edx, [esp + 8]          ; pQ
        movq      mm0, [edx]
        movq      mm1, mm0
        movq      mm2, [edx + 8]
        movq      mm3, mm2
        pfmul     mm0, mm0
        pfmul     mm2, mm2
        pfadd     mm0, mm2
        pfacc     mm0, mm0                ; x * x + y * y + z * z + w * w
        mov       eax, [esp + 4]          ; pOut
        movq      mm5, mm0
        pfrcp     mm4, mm0
        pfcmpgt   mm5, const3dn_FltMin    ; is there a length?
        pxor      mm1, g_const_nh_nl
        pxor      mm3, const3dn_SignBitLo
        pfrcpit1  mm0, mm4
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

/* The logarithm of a quaternion one unit long: (x, y, z) * angle / sin(angle), 0, with cos(angle) = w. If the sine is nearly 0, x, y, z stay as they are */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionLn(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    __asm {
        sub       esp, 12
        femms
        mov       eax, [esp + 16]         ; pOut
        mov       edx, [esp + 20]         ; pQ
        movq      mm1, [edx]
        movq      mm2, [edx + 8]
        movq      mm3, mm2
        punpckhdq mm3, mm3
        movq      mm0, mm3                ; w
        pfcmpge   mm3, g_const_1          ; w >= 1: there is no angle
        movd      ecx, mm3
        test      ecx, ecx
        jne       done
        call      a_acos
        movd      [esp], mm0              ; the angle
        mov       [esp + 4], esi
        mov       [esp + 8], ebx
        call      a_sin
        movq      mm3, mm0                ; the sine
        mov       edx, [esp + 20]         ; pQ
        mov       esi, [esp + 4]
        pand      mm3, const3dn_SignMasks ; without its sign
        mov       eax, [esp + 16]         ; pOut
        mov       ebx, [esp + 8]
        pfcmpge   mm3, const3dn_epsilon   ; is it far enough from 0?
        movd      ecx, mm3
        movq      mm1, [edx]
        movq      mm2, [edx + 8]
        test      ecx, ecx
        je        done
        movd      mm3, [esp]
        pfrcp     mm4, mm0
        punpckldq mm3, mm3
        pfrcpit1  mm0, mm4
        pfrcpit2  mm0, mm4
        pfmul     mm3, mm0
        pfmul     mm1, mm3                ; (x, y) * angle / sine
        pfmul     mm2, mm3                ; z * angle / sine
done:
        pand      mm2, const3dn_dwordLo   ; w = 0
        movq      [eax], mm1
        movq      [eax + 8], mm2
        femms
        add       esp, 12
        ret       8
    }
}

/* The way back from D3DXQuaternionLn: with v = (x, y, z) and angle = its length, v * sin(angle) / angle, cos(angle). If the sine is nearly 0, v stays as it is */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionExp(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    __asm {
        mov       edx, [esp + 8]          ; pQ
        sub       esp, 12
        movq      mm0, [edx]
        movd      mm1, [edx + 8]
        pfmul     mm0, mm0
        pfmul     mm1, mm1
        pfadd     mm0, mm1
        pfacc     mm0, mm0                ; angle^2
        pfrsqrt   mm1, mm0
        movq      mm2, mm1
        pfmul     mm1, mm1
        mov       [esp + 4], esi
        pfrsqit1  mm1, mm0
        mov       [esp + 8], ebx
        pfrcpit2  mm1, mm2                ; 1 / angle
        movd      [esp], mm1
        pfmul     mm0, mm1                ; angle
        call      a_sincos
        movq      mm1, mm0                ; (cosine, sine)
        pand      mm0, const3dn_SignMaskHi ; without the sine's sign
        mov       edx, [esp + 20]         ; pQ
        pfcmpge   mm0, const3dn_epsilon   ; is it far enough from 0?
        mov       eax, [esp + 16]         ; pOut
        punpckhdq mm0, mm0
        movd      ecx, mm0
        movq      mm2, [edx]
        movq      mm0, mm1                ; the cosine
        punpckhdq mm1, mm1                ; the sine
        test      ecx, 1
        pfmul     mm1, [esp]              ; sine / angle
        movd      mm3, [edx + 8]
        je        keep
        punpckldq mm1, mm1
        pfmul     mm3, mm1                ; z
        pfmul     mm2, mm1                ; (x, y)
keep:
        punpckldq mm3, mm0
        movq      [eax], mm2
        movq      [eax + 8], mm3
        mov       esi, [esp + 4]
        mov       ebx, [esp + 8]
        add       esp, 12
        femms
        ret       8
    }
}

/* The same for the Athlon. A slip of the library: it takes the sign from the cosine and not from the sine before it asks how far the sine is from 0 (const3dn_SignMaskLo where the other has SignMaskHi), so a
 * negative sine always counts as nearly 0. Nobody calls it; perhaps that is why */
__declspec(naked) D3DXQUATERNION *WINAPI x3d_D3DXQuaternionExp_K7(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ)
{
    __asm {
        mov       edx, [esp + 8]          ; pQ
        sub       esp, 12
        movq      mm0, [edx]
        movd      mm1, [edx + 8]
        pfmul     mm0, mm0
        pfmul     mm1, mm1
        pfadd     mm0, mm1
        pfacc     mm0, mm0                ; angle^2
        pfrsqrt   mm1, mm0
        movq      mm2, mm1
        pfmul     mm1, mm1
        mov       [esp + 4], esi
        pfrsqit1  mm1, mm0
        mov       [esp + 8], ebx
        pfrcpit2  mm1, mm2                ; 1 / angle
        movd      [esp], mm1
        pfmul     mm0, mm1                ; angle
        call      a_sincos
        mov       edx, [esp + 20]         ; pQ
        movq      mm1, mm0                ; (cosine, sine)
        pand      mm0, const3dn_SignMaskLo
        mov       eax, [esp + 16]         ; pOut
        pfcmpge   mm0, const3dn_epsilon
        movq      mm2, [edx]
        pmovmskb  ecx, mm0                ; a bit for each byte
        movq      mm0, mm1
        punpckhdq mm1, mm1
        test      ecx, 0x10
        pfmul     mm1, [esp]
        movd      mm3, [edx + 8]
        je        keep
        punpckldq mm1, mm1
        pfmul     mm3, mm1
        pfmul     mm2, mm1
keep:
        punpckldq mm3, mm0
        movq      [eax], mm2
        movq      [eax + 8], mm3
        mov       esi, [esp + 4]
        mov       ebx, [esp + 8]
        add       esp, 12
        femms
        ret       8
    }
}

/* What D3DXQuaternionSquadSetup is made of: the functions above once more, with addresses on the stack. OUT and the others are `esp + number`, counted before the macro begins */
#define X3D_INVERSE_QUATERNION(OUT, Q)                                                                       \
    __asm movq      mm0, [Q]                                                                                 \
    __asm movq      mm1, mm0                                                                                 \
    __asm movq      mm2, [Q + 8]                                                                             \
    __asm movq      mm3, mm2                                                                                 \
    __asm pfmul     mm0, mm0                                                                                 \
    __asm pfmul     mm2, mm2                                                                                 \
    __asm pfadd     mm0, mm2                                                                                 \
    __asm pfacc     mm0, mm0                                                                                 \
    __asm movq      mm5, mm0                                                                                 \
    __asm pfrcp     mm4, mm0                                                                                 \
    __asm pfcmpgt   mm5, const3dn_FltMin                                                                     \
    __asm pxor      mm1, g_const_nh_nl                                                                       \
    __asm pxor      mm3, const3dn_SignBitLo                                                                  \
    __asm pfrcpit1  mm0, mm4                                                                                 \
    __asm pand      mm1, mm5                                                                                 \
    __asm pand      mm3, mm5                                                                                 \
    __asm pfrcpit2  mm0, mm4                                                                                 \
    __asm pfmul     mm1, mm0                                                                                 \
    __asm pfmul     mm3, mm0                                                                                 \
    __asm movq      [OUT], mm1                                                                               \
    __asm movq      [OUT + 8], mm3

#define X3D_MULTIPLY_QUATERNIONS(OUT, Q1, Q2)                                                                \
    __asm movq      mm2, [Q2]                                                                                \
    __asm movq      mm3, [Q2 + 8]                                                                            \
    __asm movq      mm4, mm2                                                                                 \
    __asm movq      mm5, mm3                                                                                 \
    __asm movq      mm0, [Q1]                                                                                \
    __asm punpckhdq mm4, mm2                                                                                 \
    __asm punpckhdq mm5, mm3                                                                                 \
    __asm movq      mm1, [Q1 + 8]                                                                            \
    __asm punpckldq mm4, mm2                                                                                 \
    __asm punpckldq mm5, mm3                                                                                 \
    __asm movq      mm6, mm4                                                                                 \
    __asm movq      mm7, mm5                                                                                 \
    __asm pfmul     mm2, mm1                                                                                 \
    __asm pxor      mm5, const3dn_SignBitLo                                                                  \
    __asm pfmul     mm3, mm0                                                                                 \
    __asm pxor      mm2, const3dn_SignBitLo                                                                  \
    __asm pfmul     mm5, mm0                                                                                 \
    __asm pfmul     mm4, mm1                                                                                 \
    __asm pfadd     mm2, mm3                                                                                 \
    __asm movq      mm3, [Q2]                                                                                \
    __asm pfsub     mm4, mm5                                                                                 \
    __asm movq      mm5, [Q2 + 8]                                                                            \
    __asm pfmul     mm7, mm1                                                                                 \
    __asm pxor      mm6, const3dn_SignBitLo                                                                  \
    __asm pfacc     mm4, mm2                                                                                 \
    __asm pfmul     mm6, mm0                                                                                 \
    __asm pxor      mm5, const3dn_SignBitLo                                                                  \
    __asm pfmul     mm3, mm0                                                                                 \
    __asm movq      [OUT], mm4                                                                               \
    __asm pfmul     mm5, mm1                                                                                 \
    __asm pfadd     mm6, mm7                                                                                 \
    __asm pfsub     mm5, mm3                                                                                 \
    __asm pfacc     mm6, mm5                                                                                 \
    __asm movq      [OUT + 8], mm6

/* The library has a slip here, which the function above has not: at the end ebx gets what belongs to esi. So D3DXQuaternionSquadSetup gives its caller a wrong ebx back. edx and eax get something that nobody
 * uses: the arguments once stood there */
#define X3D_LN_QUATERNION(OUT, Q, DONE)                                                                      \
    __asm sub       esp, 12                                                                                  \
    __asm movq      mm1, [Q + 12]                                                                            \
    __asm movq      mm2, [Q + 20]                                                                            \
    __asm movq      mm3, mm2                                                                                 \
    __asm punpckhdq mm3, mm3                                                                                 \
    __asm movq      mm0, mm3                                                                                 \
    __asm pfcmpge   mm3, g_const_1                                                                           \
    __asm movd      ecx, mm3                                                                                 \
    __asm test      ecx, ecx                                                                                 \
    __asm jne       DONE                                                                                     \
    __asm call      a_acos                                                                                   \
    __asm movd      [esp], mm0              /* the angle */                                                  \
    __asm mov       [esp + 4], esi          /* a_sin uses esi and ebx */                                     \
    __asm mov       [esp + 8], ebx                                                                           \
    __asm call      a_sin                                                                                    \
    __asm movq      mm3, mm0                /* the sine */                                                   \
    __asm mov       edx, [esp + 16]                                                                          \
    __asm mov       esi, [esp + 4]                                                                           \
    __asm pand      mm3, const3dn_SignMasks                                                                  \
    __asm mov       eax, [esp + 16]                                                                          \
    __asm mov       ebx, [esp + 4]          /* esi's value */                                                \
    __asm pfcmpge   mm3, const3dn_epsilon                                                                    \
    __asm movd      ecx, mm3                                                                                 \
    __asm movq      mm1, [Q + 12]                                                                            \
    __asm movq      mm2, [Q + 20]                                                                            \
    __asm test      ecx, ecx                                                                                 \
    __asm je        DONE                                                                                     \
    __asm movd      mm3, [esp]                                                                               \
    __asm pfrcp     mm4, mm0                                                                                 \
    __asm punpckldq mm3, mm3                                                                                 \
    __asm pfrcpit1  mm0, mm4                                                                                 \
    __asm pfrcpit2  mm0, mm4                                                                                 \
    __asm pfmul     mm3, mm0                                                                                 \
    __asm pfmul     mm1, mm3                                                                                 \
    __asm pfmul     mm2, mm3                                                                                 \
    __asm DONE:                                                                                              \
    __asm pand      mm2, const3dn_dwordLo   /* w = 0 */                                                      \
    __asm movq      [OUT + 12], mm1                                                                          \
    __asm movq      [OUT + 20], mm2                                                                          \
    __asm add       esp, 12

/* OUT = -(A + B) / 4 */
#define X3D_MINUS_QUARTER_OF_SUM(OUT, A, B)                                                                  \
    __asm movq      mm0, [A]                                                                                 \
    __asm movq      mm1, [A + 8]                                                                             \
    __asm pfadd     mm0, [B]                                                                                 \
    __asm pfadd     mm1, [B + 8]                                                                             \
    __asm pfmul     mm0, const3dn_NegQuarters                                                                \
    __asm pfmul     mm1, const3dn_NegQuarters                                                                \
    __asm movq      [OUT], mm0                                                                               \
    __asm movq      [OUT + 8], mm1

#define X3D_EXP_QUATERNION(OUT, Q, SMALL)                                                                    \
    __asm sub       esp, 12                                                                                  \
    __asm movq      mm0, [Q + 12]                                                                            \
    __asm movd      mm1, [Q + 20]                                                                            \
    __asm pfmul     mm0, mm0                                                                                 \
    __asm pfmul     mm1, mm1                                                                                 \
    __asm pfadd     mm0, mm1                                                                                 \
    __asm pfacc     mm0, mm0                                                                                 \
    __asm pfrsqrt   mm1, mm0                                                                                 \
    __asm movq      mm2, mm1                                                                                 \
    __asm pfmul     mm1, mm1                                                                                 \
    __asm mov       [esp + 4], esi                                                                           \
    __asm pfrsqit1  mm1, mm0                                                                                 \
    __asm mov       [esp + 8], ebx                                                                           \
    __asm pfrcpit2  mm1, mm2                                                                                 \
    __asm movd      [esp], mm1              /* 1 / angle */                                                  \
    __asm pfmul     mm0, mm1                /* angle */                                                      \
    __asm call      a_sincos                /* (cosine, sine) */                                             \
    __asm movq      mm1, mm0                                                                                 \
    __asm pand      mm0, const3dn_SignMaskHi                                                                 \
    __asm pfcmpge   mm0, const3dn_epsilon   /* is the sine far enough from 0? */                             \
    __asm punpckhdq mm0, mm0                                                                                 \
    __asm movd      ecx, mm0                                                                                 \
    __asm movq      mm2, [Q + 12]                                                                            \
    __asm movq      mm0, mm1                                                                                 \
    __asm punpckhdq mm1, mm1                                                                                 \
    __asm test      ecx, 1                                                                                   \
    __asm pfmul     mm1, [esp]              /* sine / angle */                                               \
    __asm movd      mm3, [Q + 20]                                                                            \
    __asm je        SMALL                                                                                    \
    __asm punpckldq mm1, mm1                                                                                 \
    __asm pfmul     mm3, mm1                                                                                 \
    __asm pfmul     mm2, mm1                                                                                 \
    __asm SMALL:                                                                                             \
    __asm punpckldq mm3, mm0                                                                                 \
    __asm movq      [OUT + 12], mm2                                                                          \
    __asm movq      [OUT + 20], mm3                                                                          \
    __asm mov       esi, [esp + 4]                                                                           \
    __asm mov       ebx, [esp + 8]                                                                           \
    __asm add       esp, 12

/* What D3DXQuaternionSquad needs for the piece from pQ1 to pQ2 of a curve through pQ0, pQ1, pQ2, pQ3:
 *   A = Q1 * exp(-(ln(1/Q1 * Q2) + ln(1/Q1 * Q0)) / 4)     B = Q2 * exp(-(ln(1/Q2 * Q3) + ln(1/Q2 * Q1)) / 4)     C = Q2
 * First Q0, Q2 and Q3 get the sign with which each lies nearer to its neighbour. On the stack: 0, 16, 32, 48: Q0 to Q3; 64: 1/Q1, later 1/Q2; 80, 96: the logarithms; 112: the result of exp; 128, 144: products */
__declspec(naked) void WINAPI x3d_D3DXQuaternionSquadSetup(D3DXQUATERNION *pAOut, D3DXQUATERNION *pBOut, D3DXQUATERNION *pCOut, const D3DXQUATERNION *pQ0, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, const D3DXQUATERNION *pQ3)
{
    __asm {
        push      ebp
        mov       ebp, esp
        sub       esp, 160
        and       esp, -8
        mov       edx, [ebp + 20]         ; pQ0
        mov       ecx, [ebp + 24]         ; pQ1

        ; Q0 or -Q0, and Q2 or -Q2?
        movq      mm0, [edx]
        movq      mm1, [edx + 8]
        movq      mm2, mm0
        movq      mm3, mm1
        movq      [esp], mm0
        movq      [esp + 8], mm1
        movq      mm4, [ecx]
        movq      mm5, [ecx + 8]
        movq      [esp + 16], mm4
        pfadd     mm0, mm4                ; Q1 + Q0
        movq      [esp + 24], mm5
        pfadd     mm1, mm5
        pfsub     mm2, mm4                ; Q1 - Q0
        pfmul     mm0, mm0
        pfsub     mm3, mm5
        pfmul     mm1, mm1
        mov       edx, [ebp + 28]         ; pQ2
        pfmul     mm2, mm2
        pfmul     mm3, mm3
        pfadd     mm0, mm1
        pfadd     mm2, mm3
        movq      mm6, [edx]
        movq      mm7, [edx + 8]
        movq      [esp + 32], mm6
        movq      [esp + 40], mm7
        movq      mm1, mm4
        movq      mm3, mm5
        pfadd     mm4, mm6                ; Q1 + Q2
        pfadd     mm5, mm7
        pfsub     mm1, mm6                ; Q1 - Q2
        pfsub     mm3, mm7
        pfmul     mm4, mm4
        pfmul     mm5, mm5
        pfmul     mm1, mm1
        pfmul     mm3, mm3
        pfadd     mm4, mm5
        pfadd     mm1, mm3
        pfacc     mm0, mm4                ; (|Q0 + Q1|^2, |Q1 + Q2|^2)
        pfacc     mm2, mm1                ; (|Q0 - Q1|^2, |Q1 - Q2|^2)
        pfcmpgt   mm2, mm0                ; nearer to the other one with its sign turned round?
        packsswb  mm2, mm2
        movd      eax, mm2
        test      eax, 1
        movq      mm0, const3dn_SignBits
        je        q0_ready
        mov       edx, [ebp + 20]         ; pQ0
        movq      mm1, mm0
        movq      mm2, mm0
        pxor      mm1, [edx]
        pxor      mm2, [edx + 8]
        movq      [esp], mm1              ; -Q0
        movq      [esp + 8], mm2
q0_ready:
        test      eax, 0x10000
        je        q2_ready
        mov       ecx, [ebp + 28]         ; pQ2
        movq      mm1, mm0
        movq      mm2, mm0
        pxor      mm1, [ecx]
        pxor      mm2, [ecx + 8]
        movq      [esp + 32], mm1         ; -Q2
        movq      [esp + 40], mm2
q2_ready:
        ; and Q3 or -Q3? Its neighbour is Q2 as it is now
        mov       ecx, [ebp + 32]         ; pQ3
        movq      mm6, [esp + 32]
        movq      mm7, [esp + 40]
        movq      mm1, [ecx]
        movq      mm4, [ecx + 8]
        movq      mm3, mm6
        movq      mm5, mm7
        pfadd     mm6, mm1
        movq      [esp + 48], mm1
        pfadd     mm7, mm4
        movq      [esp + 56], mm4
        pfsub     mm3, mm1
        pfsub     mm5, mm4
        pfmul     mm6, mm6
        pfmul     mm7, mm7
        pfmul     mm3, mm3
        pfmul     mm5, mm5
        pfadd     mm6, mm7
        pfadd     mm3, mm5
        pfacc     mm6, mm6                ; |Q2 + Q3|^2
        pfacc     mm3, mm3                ; |Q2 - Q3|^2
        pfcmpgt   mm3, mm6
        movd      eax, mm3
        test      eax, 1
        je        q3_ready
        mov       edx, [ebp + 32]         ; pQ3
        movq      mm2, mm0
        pxor      mm0, [edx]
        pxor      mm2, [edx + 8]
        movq      [esp + 48], mm0         ; -Q3
        movq      [esp + 56], mm2
q3_ready:
        ; A
        X3D_INVERSE_QUATERNION(esp + 64, esp + 16)
        X3D_MULTIPLY_QUATERNIONS(esp + 128, esp + 64, esp)
        X3D_MULTIPLY_QUATERNIONS(esp + 144, esp + 64, esp + 32)
        X3D_LN_QUATERNION(esp + 80, esp + 128, ln1)
        X3D_LN_QUATERNION(esp + 96, esp + 144, ln2)
        X3D_MINUS_QUARTER_OF_SUM(esp + 128, esp + 80, esp + 96)
        movq      mm7, const3dn_epsilon   ; nothing uses it; it stands so in the library
        X3D_EXP_QUATERNION(esp + 112, esp + 128, exp1)
        mov       eax, [ebp + 8]          ; pAOut
        X3D_MULTIPLY_QUATERNIONS(eax, esp + 16, esp + 112)

        ; B
        X3D_INVERSE_QUATERNION(esp + 64, esp + 32)
        X3D_MULTIPLY_QUATERNIONS(esp + 128, esp + 64, esp + 16)
        X3D_MULTIPLY_QUATERNIONS(esp + 144, esp + 64, esp + 48)
        X3D_LN_QUATERNION(esp + 80, esp + 128, ln3)
        X3D_LN_QUATERNION(esp + 96, esp + 144, ln4)
        X3D_MINUS_QUARTER_OF_SUM(esp + 128, esp + 80, esp + 96)
        X3D_EXP_QUATERNION(esp + 112, esp + 128, exp2)
        mov       eax, [ebp + 12]         ; pBOut
        X3D_MULTIPLY_QUATERNIONS(eax, esp + 32, esp + 112)

        ; C = Q2, with its sign as above
        mov       eax, [ebp + 16]         ; pCOut
        movq      mm0, [esp + 32]
        movq      mm1, [esp + 40]
        movq      [eax], mm0
        movq      [eax + 8], mm1
        mov       esp, ebp
        pop       ebp
        femms
        ret       28
    }
}
