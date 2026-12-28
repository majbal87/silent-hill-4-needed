/* x3d.h: what D3DX's functions for AMD's 3DNow! share. These processors (K6-2, Athlon) have eight registers mm0 to mm7 of two floats each. In the comments (a, b) is such a pair: a the low half, which stands
 * first in memory, b the high half.
 * The library's records name the folder psgp\x3d; our guess: AMD wrote this part for Microsoft. We take it for assembly there too: the functions have no frame and fetch the same argument again and again,
 * and this compiler writes 3DNow! only where somebody asks for it, in __asm or with the functions of mm3dnow.h, which would leave neither of these signs.
 * The big functions (D3DXMatrixTransformation, D3DXQuaternionSquadSetup) contain the bodies of the small ones, instruction for instruction, with other addresses. So the original must have had macros too.
 * The macros here follow that; their names are ours, and so are the borders between them.
 * What the less known instructions do:
 *   punpckldq a, b     a = (low of a, low of b)          punpckhdq a, b     a = (high of a, high of b)
 *   pfacc a, b         a = (low + high of a, low + high of b)
 *   pfnacc a, b        a = (low - high of a, low - high of b)        pfpnacc a, b   a = (low - high of a, low + high of b)       both only since the Athlon (K7)
 *   pswapd a, b        a = (high of b, low of b)          since the Athlon too
 *   pfsubr a, b        a = b - a
 *   pfrcp, pfrsqrt     1 / x and 1 / root of x of the low half, to 14 and 15 bits, into both halves; pfrcpit1 and pfrcpit2, or pfrsqit1 and pfrcpit2, make 24 bits of them
 *   femms              gives the registers back to the ordinary floats */
#ifndef X3D_H
#define X3D_H
#include <windows.h>
#include <mmintrin.h>
#include <d3dx8.h>

/* Constants, two floats each: d3dxmathx3d.cpp. Two sets, which partly say the same; our guess: two people wrote this part */
extern const __m64 const3dn_0_1, const3dn_1_0, const3dn_1_N1, const3dn_N1_1, const3dn_1_1, const3dn_2_2, const3dn_3_2;
extern const __m64 const3dn_SignBitLo, const3dn_SignBitHi, const3dn_SignBits;           /* pxor with these turns the sign round */
extern const __m64 const3dn_SignMaskLo, const3dn_SignMaskHi, const3dn_SignMasks;        /* pand with these takes the sign away */
extern const __m64 const3dn_epsilon, const3dn_dwordLo, const3dn_max, const3dn_min, const3dn_halves, const3dn_FltMin;
extern const __m64 g_negate_low, g_negate_high, g_const_1, g_const_half, g_const_2, g_const_3, g_const_2_3, g_const_3_2, g_const_0, g_const_0_1, g_const_1_0;
extern const __m64 g_const_nh_nl, g_const_n2, g_const_n2_1, g_const_niner, g_const_colRG, g_const_colB0;

/* Sine and so on: math.asm. They take their number in mm0 (a_atan2: x in mm0, y in mm1), give the result in mm0, and use the other mm registers as they like; the first three also eax, ebx, ecx, edx, esi */
extern "C" void a_sincos();                     /* mm0 = (cosine, sine) */
extern "C" void a_cos();                        /* the same function by another name: the sine comes along */
extern "C" void a_sin();
extern "C" void a_acos();
extern "C" void a_atan2();

/* Those that call each other */
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Normalize(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV);
D3DXPLANE *WINAPI x3d_D3DXPlaneNormalize(D3DXPLANE *pOut, const D3DXPLANE *pP);
D3DXMATRIX *x3d_D3DXMatrixIdentity(D3DXMATRIX *pOut);
D3DXMATRIX *WINAPI x3d_D3DXMatrixInverse_K7(D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM);

/* In the macros OUT, A, B ... are addresses without their brackets: a register, or `esp + 64` */

/* One row of a product: (mm0, mm1) = the row of A, mm4 = the first half of B's first row. Result: mm7 = the first half, mm3 + mm2 the second one. The last addition is left to what comes next,
 * because the next row is fetched meanwhile */
#define X3D_ROW_TIMES(B)                                                                                     \
    __asm punpckhdq mm2, mm0                /* (mm0, mm1) = (x, y), (z, w) */                                \
    __asm movq      mm5, [B + 16]                                                                            \
    __asm punpckhdq mm3, mm1                                                                                 \
    __asm movq      mm6, [B + 32]                                                                            \
    __asm punpckldq mm0, mm0                                                                                 \
    __asm punpckldq mm1, mm1                                                                                 \
    __asm pfmul     mm4, mm0                /* B's rows times x, y, z and w, first halves in mm4 to mm7, second halves in mm0 to mm3 */ \
    __asm punpckhdq mm2, mm2                /* y, y */                                                       \
    __asm pfmul     mm0, [B + 8]                                                                             \
    __asm movq      mm7, [B + 48]                                                                            \
    __asm pfmul     mm5, mm2                                                                                 \
    __asm punpckhdq mm3, mm3                /* w, w */                                                       \
    __asm pfmul     mm2, [B + 24]                                                                            \
    __asm pfadd     mm5, mm4                                                                                 \
    __asm pfmul     mm6, mm1                                                                                 \
    __asm pfadd     mm2, mm0                                                                                 \
    __asm pfmul     mm1, [B + 40]                                                                            \
    __asm pfadd     mm6, mm5                                                                                 \
    __asm pfmul     mm7, mm3                                                                                 \
    __asm pfadd     mm2, mm1                                                                                 \
    __asm pfmul     mm3, [B + 56]                                                                            \
    __asm pfadd     mm7, mm6

#define X3D_ROW_STORE_AND_NEXT(OUT, A, B)                                                                    \
    __asm movq      mm0, [A]                                                                                 \
    __asm pfadd     mm3, mm2                                                                                 \
    __asm movq      mm1, [A + 8]                                                                             \
    __asm movq      [OUT], mm7                                                                               \
    __asm movq      mm4, [B]                                                                                 \
    __asm movq      [OUT + 8], mm3

/* OUT = A * B, as D3DXMatrixMultiply. OUT may be A, but not B */
#define X3D_MATRIX_MULTIPLY(OUT, A, B)                                                                       \
    __asm movq      mm0, [A]                                                                                 \
    __asm movq      mm1, [A + 8]                                                                             \
    __asm movq      mm4, [B]                                                                                 \
    X3D_ROW_TIMES(B)                                                                                         \
    X3D_ROW_STORE_AND_NEXT(OUT, A + 16, B)                                                                   \
    X3D_ROW_TIMES(B)                                                                                         \
    X3D_ROW_STORE_AND_NEXT(OUT + 16, A + 32, B)                                                              \
    X3D_ROW_TIMES(B)                                                                                         \
    X3D_ROW_STORE_AND_NEXT(OUT + 32, A + 48, B)                                                              \
    X3D_ROW_TIMES(B)                                                                                         \
    __asm pfadd     mm3, mm2                                                                                 \
    __asm movq      [OUT + 48], mm7                                                                          \
    __asm movq      [OUT + 56], mm3

/* OUT = the matrix M with rows and columns changed over, in two halves: first the columns 1, 2 (their upper halves) and 3, 4 (their lower ones), then the rest */
#define X3D_TRANSPOSE_1(OUT, M)                                                                              \
    __asm movq      mm0, [M]                                                                                 \
    __asm movq      mm1, [M + 16]                                                                            \
    __asm movq      mm3, [M + 40]                                                                            \
    __asm movq      mm4, [M + 56]                                                                            \
    __asm movq      mm2, mm0                                                                                 \
    __asm punpckldq mm0, mm1                                                                                 \
    __asm punpckhdq mm2, mm1                                                                                 \
    __asm movq      mm5, mm3                                                                                 \
    __asm movq      [OUT], mm0                                                                               \
    __asm movq      [OUT + 16], mm2                                                                          \
    __asm movq      mm6, [M + 8]                                                                             \
    __asm punpckldq mm3, mm4                                                                                 \
    __asm movq      mm7, [M + 24]                                                                            \
    __asm movq      mm0, [M + 32]                                                                            \
    __asm punpckhdq mm5, mm4                                                                                 \
    __asm movq      mm1, mm6                                                                                 \
    __asm movq      [OUT + 40], mm3                                                                          \
    __asm movq      [OUT + 56], mm5

#define X3D_TRANSPOSE_2(OUT, M)                                                                              \
    __asm punpckldq mm6, mm7                                                                                 \
    __asm movq      mm4, [M + 48]                                                                            \
    __asm movq      mm2, mm0                                                                                 \
    __asm punpckhdq mm1, mm7                                                                                 \
    __asm movq      [OUT + 32], mm6                                                                          \
    __asm punpckhdq mm0, mm4                                                                                 \
    __asm punpckldq mm2, mm4                                                                                 \
    __asm movq      [OUT + 48], mm1                                                                          \
    __asm movq      [OUT + 24], mm0                                                                          \
    __asm movq      [OUT + 8], mm2

/* OUT = the matrix that turns as the quaternion Q (x, y, z, w; its length must be 1), as D3DXMatrixRotationQuaternion */
#define X3D_ROTATION_FROM_QUATERNION(OUT, Q)                                                                 \
    __asm movq      mm0, [Q]                /* (x, y) */                                                     \
    __asm movq      mm1, [Q + 8]            /* (z, w) */                                                     \
    __asm movq      mm2, mm0                                                                                 \
    __asm movq      mm3, mm0                                                                                 \
    __asm pfadd     mm0, mm0                /* (2x, 2y) */                                                   \
    __asm movq      mm4, mm1                                                                                 \
    __asm movq      mm7, mm1                                                                                 \
    __asm pfadd     mm1, mm1                                                                                 \
    __asm punpckhdq mm2, mm2                                                                                 \
    __asm movq      mm5, mm0                                                                                 \
    __asm punpckhdq mm4, mm4                                                                                 \
    __asm pfmul     mm3, mm0                /* (2xx, 2yy) */                                                 \
    __asm punpckldq mm1, mm0                /* (2z, 2x) */                                                   \
    __asm punpckldq mm7, mm7                                                                                 \
    __asm pfmul     mm5, mm4                /* (2xw, 2yw) */                                                 \
    __asm movq      mm6, mm1                                                                                 \
    __asm pfmul     mm7, mm1                /* (2zz, 2xz) */                                                 \
    __asm pfmul     mm1, mm2                /* (2yz, 2xy) */                                                 \
    __asm pxor      mm0, mm0                                                                                 \
    __asm pfmul     mm6, mm4                /* (2zw, 2xw) */                                                 \
    __asm movq      mm2, mm1                                                                                 \
    __asm punpckhdq mm1, mm7                /* (2xy, 2xz) */                                                 \
    __asm punpckldq mm7, mm7                                                                                 \
    __asm punpckldq mm6, mm6                                                                                 \
    __asm movq      [OUT + 48], mm0         /* _41, _42 = 0 */                                               \
    __asm pfadd     mm7, mm3                /* (2xx + 2zz, 2yy + 2zz) */                                     \
    __asm pfacc     mm3, mm3                /* 2xx + 2yy */                                                  \
    __asm movq      mm4, mm1                                                                                 \
    __asm punpckhdq mm6, mm5                /* (2zw, 2yw) */                                                 \
    __asm pfsubr    mm3, const3dn_1_1       /* 1 - (2xx + 2yy) */                                            \
    __asm pfsubr    mm7, const3dn_1_1       /* (_22, _11) */                                                 \
    __asm punpckldq mm3, mm0                                                                                 \
    __asm pfadd     mm1, mm6                /* (_12, _31) = (2xy + 2zw, 2xz + 2yw) */                        \
    __asm movq      [OUT + 40], mm3         /* _33, _34 = 0 */                                               \
    __asm pfsub     mm4, mm6                /* (_21, _13) = (2xy - 2zw, 2xz - 2yw) */                        \
    __asm movq      mm3, mm2                                                                                 \
    __asm pfadd     mm2, mm5                /* _23 = 2yz + 2xw */                                            \
    __asm pfsub     mm3, mm5                /* _32 = 2yz - 2xw */                                            \
    __asm movq      mm5, mm4                                                                                 \
    __asm punpckldq mm2, mm0                                                                                 \
    __asm movq      mm6, mm1                                                                                 \
    __asm punpckldq mm4, mm7                /* (_21, _22) */                                                 \
    __asm punpckldq mm1, mm1                                                                                 \
    __asm movq      [OUT + 24], mm2         /* _23, _24 = 0 */                                               \
    __asm punpckhdq mm5, mm0                                                                                 \
    __asm punpckldq mm0, const3dn_1_1       /* (0, 1) */                                                     \
    __asm movq      [OUT + 8], mm5          /* _13, _14 = 0 */                                               \
    __asm punpckhdq mm6, mm6                                                                                 \
    __asm movq      [OUT + 16], mm4                                                                          \
    __asm punpckhdq mm7, mm1                /* (_11, _12) */                                                 \
    __asm punpckldq mm6, mm3                /* (_31, _32) */                                                 \
    __asm movq      [OUT], mm7                                                                               \
    __asm movq      [OUT + 32], mm6                                                                          \
    __asm movq      [OUT + 56], mm0         /* _43, _44 */

/* The same for the Athlon, with its new instructions */
#define X3D_ROTATION_FROM_QUATERNION_K7(OUT, Q)                                                              \
    __asm movq      mm0, [Q]                /* (x, y) */                                                     \
    __asm movq      mm1, [Q + 8]            /* (z, w) */                                                     \
    __asm pswapd    mm3, mm0                /* (y, x) */                                                     \
    __asm movq      mm6, mm0                                                                                 \
    __asm movq      mm2, mm0                                                                                 \
    __asm pfadd     mm0, mm0                                                                                 \
    __asm movq      mm4, mm1                                                                                 \
    __asm punpckhdq mm6, mm1                /* (y, w) */                                                     \
    __asm pfadd     mm1, mm1                                                                                 \
    __asm movq      mm5, mm0                                                                                 \
    __asm pfmul     mm0, mm2                /* (2xx, 2yy) */                                                 \
    __asm punpckldq mm5, mm1                /* (2x, 2z) */                                                   \
    __asm pfmul     mm2, mm1                /* (2xz, 2yw) */                                                 \
    __asm pfmul     mm3, mm1                /* (2yz, 2xw) */                                                 \
    __asm pfmul     mm1, mm4                /* (2zz, 2ww) */                                                 \
    __asm pfmul     mm6, mm5                /* (2xy, 2zw) */                                                 \
    __asm movq      mm4, mm0                                                                                 \
    __asm pfsubr    mm0, const3dn_1_1       /* (1 - 2xx, 1 - 2yy) */                                         \
    __asm movq      mm5, mm1                /* nothing uses it; it stands so in the library */               \
    __asm punpckldq mm1, mm1                /* (2zz, 2zz) */                                                 \
    __asm pfpnacc   mm3, mm3                /* (_32, _23) = (2yz - 2xw, 2yz + 2xw) */                        \
    __asm pfacc     mm4, mm4                /* 2xx + 2yy */                                                  \
    __asm pfpnacc   mm6, mm6                /* (_21, _12) = (2xy - 2zw, 2xy + 2zw) */                        \
    __asm pfpnacc   mm2, mm2                /* (_13, _31) = (2xz - 2yw, 2xz + 2yw) */                        \
    __asm pfsub     mm0, mm1                /* (_22, _11) */                                                 \
    __asm pswapd    mm5, mm2                /* (_31, _13) */                                                 \
    __asm pfsubr    mm4, const3dn_1_1       /* _33 */                                                        \
    __asm pxor      mm7, mm7                                                                                 \
    __asm movq      mm1, mm0                                                                                 \
    __asm movq      [OUT + 48], mm7         /* _41, _42 = 0 */                                               \
    __asm punpckldq mm5, mm3                /* (_31, _32) */                                                 \
    __asm punpckldq mm2, mm7                /* (_13, 0) */                                                   \
    __asm punpckhdq mm4, mm7                /* (_33, 0) */                                                   \
    __asm punpckhdq mm0, mm6                /* (_11, _12) */                                                 \
    __asm movq      [OUT + 32], mm5                                                                          \
    __asm punpckhdq mm3, mm7                /* (_23, 0) */                                                   \
    __asm movq      [OUT + 8], mm2                                                                           \
    __asm punpckldq mm6, mm1                /* (_21, _22) */                                                 \
    __asm movq      [OUT + 40], mm4                                                                          \
    __asm punpckldq mm7, const3dn_1_1       /* (0, 1) */                                                     \
    __asm movq      [OUT], mm0                                                                               \
    __asm movq      [OUT + 16], mm6                                                                          \
    __asm movq      [OUT + 24], mm3                                                                          \
    __asm movq      [OUT + 56], mm7

/* The quaternion of three angles. In: mm0, mm1, mm2 = (cosine, sine) of half the yaw, roll and pitch, SIGN_HIGH a constant that turns the sign of the high half round. Out: mm0 = (x, y), mm3 = (z, w).
 * Below c and s are cosine and sine, and y, p, r say of which angle */
#define X3D_QUATERNION_FROM_ANGLES(SIGN_HIGH)                                                                \
    __asm movq      mm7, SIGN_HIGH                                                                           \
    __asm movq      mm3, mm0                                                                                 \
    __asm movq      mm4, mm0                                                                                 \
    __asm movq      mm5, mm0                                                                                 \
    __asm punpckldq mm0, mm0                /* (cy, cy) */                                                   \
    __asm punpckldq mm3, mm3                                                                                 \
    __asm punpckhdq mm4, mm4                                                                                 \
    __asm punpckhdq mm5, mm5                /* (sy, sy) */                                                   \
    __asm pxor      mm0, mm7                /* (cy, -cy) */                                                  \
    __asm psrlq     mm7, 32                 /* now it turns the low half round */                            \
    __asm movq      mm6, mm2                                                                                 \
    __asm punpckldq mm2, mm2                /* (cp, cp) */                                                   \
    __asm punpckhdq mm6, mm6                /* (sp, sp) */                                                   \
    __asm pxor      mm5, mm7                /* (-sy, sy) */                                                  \
    __asm pfmul     mm0, mm6                /* (cy sp, -cy sp) */                                            \
    __asm pfmul     mm3, mm2                /* (cy cp, cy cp) */                                             \
    __asm pfmul     mm4, mm2                /* (sy cp, sy cp) */                                             \
    __asm pfmul     mm5, mm6                /* (-sy sp, sy sp) */                                            \
    __asm movq      mm7, mm1                                                                                 \
    __asm punpckhdq mm7, mm7                                                                                 \
    __asm punpckldq mm7, mm1                /* (sr, cr) */                                                   \
    __asm pfmul     mm0, mm1                /* (cy sp cr, -cy sp sr) */                                      \
    __asm pfmul     mm3, mm7                /* (cy cp sr, cy cp cr) */                                       \
    __asm pfmul     mm4, mm7                /* (sy cp sr, sy cp cr) */                                       \
    __asm pfmul     mm5, mm1                /* (-sy sp cr, sy sp sr) */                                      \
    __asm pfadd     mm0, mm4                /* x = cy sp cr + sy cp sr,  y = sy cp cr - cy sp sr */          \
    __asm pfadd     mm3, mm5                /* z = cy cp sr - sy sp cr,  w = cy cp cr + sy sp sr */

/* Two columns of the inverse: COF the address of four pairs of cofactors, mm0 = (1, -1) / determinant, mm1 = (-1, 1) / determinant. The pairs come out with rows and columns changed over */
#define X3D_INVERSE_COLUMNS(OUT, COF)                                                                        \
    __asm movq      mm2, [COF]                                                                               \
    __asm movq      mm5, [COF + 8]                                                                           \
    __asm movq      mm3, [COF + 16]                                                                          \
    __asm movq      mm6, [COF + 24]                                                                          \
    __asm pfmul     mm2, mm1                                                                                 \
    __asm pfmul     mm3, mm0                                                                                 \
    __asm pfmul     mm5, mm1                                                                                 \
    __asm pfmul     mm6, mm0                                                                                 \
    __asm movq      mm4, mm2                                                                                 \
    __asm movq      mm7, mm5                                                                                 \
    __asm punpckhdq mm2, mm3                                                                                 \
    __asm punpckldq mm4, mm3                                                                                 \
    __asm punpckhdq mm5, mm6                                                                                 \
    __asm punpckldq mm7, mm6                                                                                 \
    __asm movq      [OUT], mm2                                                                               \
    __asm movq      [OUT + 16], mm4                                                                          \
    __asm movq      [OUT + 32], mm5                                                                          \
    __asm movq      [OUT + 48], mm7

/* Makes a vector of three numbers one unit long: XY and ZZ are registers, (x, y) and (z, ?). One that is too short becomes 0. Uses mm4 to mm7 */
#define X3D_NORMALIZE(XY, ZZ)                                                                                \
    __asm movq      mm6, XY                                                                                  \
    __asm movq      mm7, ZZ                                                                                  \
    __asm psllq     mm7, 32                 /* (0, z) */                                                     \
    __asm pfmul     mm6, mm6                                                                                 \
    __asm pfmul     mm7, mm7                                                                                 \
    __asm pfadd     mm6, mm7                                                                                 \
    __asm pfacc     mm6, mm6                /* x * x + y * y + z * z */                                      \
    __asm movq      mm5, mm6                                                                                 \
    __asm pfrsqrt   mm4, mm6                /* 1 / length, 15 bits of it */                                  \
    __asm pfcmpgt   mm5, const3dn_FltMin    /* is there a length? */                                         \
    __asm movq      mm7, mm4                                                                                 \
    __asm pfmul     mm7, mm4                                                                                 \
    __asm pfrsqit1  mm6, mm7                /* two steps make 24 bits of them */                             \
    __asm pand      XY, mm5                                                                                  \
    __asm pand      ZZ, mm5                                                                                  \
    __asm pfrcpit2  mm6, mm4                                                                                 \
    __asm pfmul     XY, mm6                                                                                  \
    __asm pfmul     ZZ, mm6

/* The four weights of Hermite's curve at the place s, which is the low half of mm0: mm2 for the first point, mm6 for its tangent, mm1 for the second point, mm7 for its tangent. All in the low halves */
#define X3D_HERMITE_WEIGHTS                                                                                  \
    __asm movq      mm1, mm0                                                                                 \
    __asm pfmul     mm1, mm1                /* s^2 */                                                        \
    __asm movq      mm2, mm1                                                                                 \
    __asm pfmul     mm2, mm0                /* s^3 */                                                        \
    __asm movq      mm3, g_const_2                                                                           \
    __asm movq      mm4, mm1                                                                                 \
    __asm movq      mm7, mm2                                                                                 \
    __asm pfsub     mm7, mm1                /* s^3 - s^2 */                                                  \
    __asm pfmul     mm4, mm3                /* 2s^2 */                                                       \
    __asm movq      mm6, mm2                                                                                 \
    __asm pfmul     mm1, g_const_3          /* 3s^2 */                                                       \
    __asm pfmul     mm2, mm3                /* 2s^3 */                                                       \
    __asm pfsub     mm6, mm4                /* s^3 - 2s^2 */                                                 \
    __asm movq      mm5, mm1                                                                                 \
    __asm pfsub     mm1, mm2                /* 3s^2 - 2s^3 */                                                \
    __asm pfadd     mm6, mm0                /* s^3 - 2s^2 + s */                                             \
    __asm pfsub     mm2, mm5                                                                                 \
    __asm pfadd     mm2, g_const_1          /* 2s^3 - 3s^2 + 1 */

#endif
