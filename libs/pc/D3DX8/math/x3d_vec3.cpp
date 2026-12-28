/* x3d_vec3.cpp: vectors of three numbers, for AMD's 3DNow!. After the library's code; the arithmetic is assembly there too (x3d.h says by what signs, and what the instructions do), the choice of the matrices in
 * D3DXVec3Project and D3DXVec3Unproject is C++. Whatever the SDK says of the functions without x3d_ holds for these */
#include "x3d_inline.h"

/* pOut = (x, y, z, 1) * M */
__declspec(naked) D3DXVECTOR4 *WINAPI x3d_D3DXVec3Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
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
        pfadd     mm0, [edx + 48]         ; the fourth row counts once (w = 1)
        pfmul     mm3, [edx + 8]
        pfadd     mm1, mm2
        pfmul     mm4, [edx + 24]
        pfmul     mm5, [edx + 40]
        pfadd     mm3, [edx + 56]
        pfadd     mm0, mm1                ; (X, Y)
        pfadd     mm4, mm5
        pfadd     mm3, mm4                ; (Z, W)
        movq      [ecx], mm0
        movq      [ecx + 8], mm3
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}

/* pOut = (x, y, z, 0) * M, without its W: a direction, so M's fourth row does not count */
__declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXVec3TransformNormal(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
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
        pfmul     mm3, [edx + 8]
        pfadd     mm1, mm2
        pfmul     mm4, [edx + 24]
        pfmul     mm5, [edx + 40]
        pfadd     mm0, mm1                ; (X, Y)
        pfadd     mm4, mm5
        pfadd     mm3, mm4                ; (Z, W)
        movq      [ecx], mm0
        movd      [ecx + 8], mm3
        femms
        mov       eax, [esp + 4]          ; pOut
        ret       12
    }
}

/* pOut = pV, one unit long. One that is too short becomes 0 */
__declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXVec3Normalize(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV)
{
    __asm {
        femms
        mov       ecx, [esp + 8]          ; pV
        movq      mm0, [ecx]              ; (x, y)
        movq      mm1, mm0
        movd      mm2, [ecx + 8]          ; z
        movq      mm3, mm2
        pfmul     mm0, mm0
        pfmul     mm2, mm2
        pfadd     mm0, mm2
        pfacc     mm0, mm0                ; x * x + y * y + z * z
        movq      mm5, mm0
        pfrsqrt   mm4, mm0                ; 1 / length, 15 bits of it
        pfcmpgt   mm5, const3dn_FltMin    ; is there a length?
        movq      mm2, mm4
        pfmul     mm2, mm4
        pfrsqit1  mm0, mm2                ; two steps make 24 bits of them
        mov       eax, [esp + 4]          ; pOut
        pand      mm1, mm5                ; too short: the answer is 0
        pand      mm3, mm5
        pfrcpit2  mm0, mm4
        pfmul     mm1, mm0
        pfmul     mm3, mm0
        movq      [eax], mm1
        movd      [eax + 8], mm3
        femms
        ret       8
    }
}

/* pOut = V1 + f * (V2 - V1) + g * (V3 - V1) */
__declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXVec3BaryCentric(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT f, FLOAT g)
{
    __asm {
        mov       edx, [esp + 12]         ; pV2
        mov       ecx, [esp + 16]         ; pV3
        mov       eax, [esp + 8]          ; pV1
        movq      mm0, [edx]
        movq      mm4, [eax]
        movd      mm6, [esp + 20]         ; f
        movd      mm1, [edx + 8]
        movq      mm2, [ecx]
        movd      mm3, [ecx + 8]
        movd      mm5, [eax + 8]
        pfsub     mm0, mm4                ; V2 - V1
        movd      mm7, [esp + 24]         ; g
        pfsub     mm1, mm5
        mov       eax, [esp + 4]          ; pOut
        pfsub     mm2, mm4                ; V3 - V1
        punpckldq mm6, mm6                ; (f, f)
        pfsub     mm3, mm5
        pfmul     mm0, mm6
        punpckldq mm7, mm7                ; (g, g)
        pfmul     mm1, mm6
        pfadd     mm0, mm4
        pfmul     mm2, mm7
        pfadd     mm1, mm5
        pfmul     mm3, mm7
        pfadd     mm0, mm2
        pfadd     mm1, mm3
        movq      [eax], mm0
        movd      [eax + 8], mm1
        femms
        ret       24
    }
}

/* A point on Hermite's curve from pV1 to pV2 with the tangents pT1 and pT2 */
__declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXVec3Hermite(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pT1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pT2, FLOAT s)
{
    __asm {
        femms
        movd      mm0, [esp + 24]         ; s
        X3D_HERMITE_WEIGHTS                     ; mm2, mm6, mm1, mm7: the weights of V1, T1, V2, T2
        mov       eax, [esp + 20]         ; pT2
        mov       ecx, [esp + 16]         ; pV2
        mov       edx, [esp + 12]         ; pT1

        ; each weight into both halves, times its point: x and y in mm7, mm1, mm6, mm2, z in mm5, mm0, mm4, mm3
        punpckldq mm7, mm7
        punpckldq mm1, mm1
        punpckldq mm6, mm6
        punpckldq mm2, mm2
        movq      mm5, mm7
        pfmul     mm7, [eax]
        movq      mm0, mm1
        pfmul     mm1, [ecx]
        movd      mm4, [eax + 8]
        pfmul     mm5, mm4
        movd      mm3, [ecx + 8]
        pfmul     mm0, mm3
        mov       ecx, [esp + 8]          ; pV1
        mov       eax, [esp + 4]          ; pOut
        movq      mm4, mm6
        pfmul     mm6, [edx]
        movq      mm3, mm2
        pfadd     mm1, mm7
        pfadd     mm0, mm5
        pfmul     mm2, [ecx]
        movd      mm7, [edx + 8]
        pfmul     mm4, mm7
        movd      mm5, [ecx + 8]
        pfmul     mm3, mm5
        pfadd     mm2, mm6
        pfadd     mm3, mm4
        pfadd     mm1, mm2
        pfadd     mm0, mm3
        movq      [eax], mm1
        movd      [eax + 8], mm0
        femms
        ret       24
    }
}

/* A point on the Catmull-Rom curve from pV1 to pV2; pV0 and pV3 are the points before and after. The weights and their steps are those of x3d_D3DXVec2CatmullRom */
__declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXVec3CatmullRom(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV0, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT s)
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

        ; each weight into both halves, times its point: x and y in mm1, mm0, mm2, mm3, z in mm4, mm5, mm6, mm7
        punpckhdq mm1, mm1
        movq      mm3, mm0
        punpckldq mm0, mm0
        mov       eax, [esp + 16]         ; pV2
        punpckldq mm2, mm2
        movd      mm7, [edx + 8]
        movq      mm4, mm1
        pfmul     mm1, [edx]
        punpckhdq mm3, mm3
        movq      mm5, mm0
        pfmul     mm0, [ecx]
        movq      mm6, mm2
        pfmul     mm2, [eax]
        pfmul     mm4, mm7
        mov       edx, [esp + 20]         ; pV3
        movd      mm7, [ecx + 8]
        pfmul     mm5, mm7
        pfadd     mm0, mm1
        movd      mm7, [eax + 8]
        pfmul     mm6, mm7
        mov       eax, [esp + 4]          ; pOut
        pfadd     mm4, mm5
        movq      mm7, mm3
        movd      mm5, [edx + 8]
        pfadd     mm0, mm2
        pfmul     mm3, [edx]
        movq      mm1, const3dn_halves    ; all this was twice the result
        pfadd     mm0, mm3
        pfmul     mm7, mm5
        pfadd     mm4, mm6
        pfmul     mm0, mm1
        pfadd     mm4, mm7
        movq      [eax], mm0
        pfmul     mm4, mm1
        movd      [eax + 8], mm4
        femms
        ret       24
    }
}

/* pOut = (x, y, z, 1) * M, divided by its W */
__declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXVec3TransformCoord(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    __asm jmp x3d_D3DXVec3TransformCoord_inline
}

/* Which of the matrices of D3DXVec3Project and D3DXVec3Unproject are there: each may be NULL, that is the identity */
#define HAS_PROJECTION 1
#define HAS_VIEW 2
#define HAS_WORLD 4
#define WHICH(pProjection, pView, pWorld) ((((pWorld) != NULL) << 2) | (((pView) != NULL) << 1) | ((pProjection) != NULL))

/* From the world onto the screen: pOut = pV * World * View * Projection, then from -1 ... 1 into the viewport */
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Project(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld)
{
    D3DXMATRIX Mat;
    const D3DXMATRIX *pMat = &Mat;

    switch (WHICH(pProjection, pView, pWorld)) {
    case 0:
        D3DXMatrixIdentity(&Mat);
        break;
    case HAS_PROJECTION:
        pMat = pProjection;
        break;
    case HAS_VIEW:
        pMat = pView;
        break;
    case HAS_VIEW | HAS_PROJECTION:
        __asm femms
        x3d_D3DXMatrixMultiply_inline(&Mat, pView, pProjection);
        __asm femms
        break;
    case HAS_WORLD:
        pMat = pWorld;
        break;
    case HAS_WORLD | HAS_PROJECTION:
        __asm femms
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pProjection);
        __asm femms
        break;
    case HAS_WORLD | HAS_VIEW:
        __asm femms
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pView);
        __asm femms
        break;
    case HAS_WORLD | HAS_VIEW | HAS_PROJECTION:
        __asm femms
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pView);
        x3d_D3DXMatrixMultiply_inline(&Mat, &Mat, pProjection);
        __asm femms
        break;
    }

    x3d_D3DXVec3TransformCoord_inline(pOut, pV, pMat);
    if (pViewport) {
        __asm {
            femms
            mov       eax, pOut
            mov       ecx, pViewport
            movq      mm0, [eax]              ; (x, y)
            movd      mm1, [eax + 8]          ; z
            movq      mm2, [ecx]              ; X, Y: whole numbers
            pxor      mm0, g_negate_high      ; the screen's y runs downwards
            movq      mm3, [ecx + 8]          ; Width, Height
            movq      mm4, [ecx + 16]         ; (MinZ, MaxZ)
            pi2fd     mm2, mm2
            pi2fd     mm3, mm3
            pfadd     mm0, g_const_1
            pfmul     mm3, g_const_half
            movq      mm5, mm4
            punpckhdq mm5, mm5
            pfsub     mm5, mm4                ; MaxZ - MinZ
            pfmul     mm0, mm3
            pfmul     mm1, mm5
            pfadd     mm1, mm4                ; MinZ + z * (MaxZ - MinZ)
            pfadd     mm0, mm2                ; X + (1 + x) * Width / 2, Y + (1 - y) * Height / 2
            movq      [eax], mm0
            movd      [eax + 8], mm1
            femms
        }
    }
    return pOut;
}

/* The first step of the two functions below, *pOut = *pV out of the viewport:
 * x = (x - X) * 2 / Width - 1,  y = -((y - Y) * 2 / Height - 1),  z = (z - MinZ) / (MaxZ - MinZ) */
#define X3D_OUT_OF_VIEWPORT                                                                                  \
    __asm femms                                                                                              \
    __asm mov       eax, pViewport                                                                           \
    __asm mov       ecx, pV                                                                                  \
    __asm mov       edx, pOut                                                                                \
    __asm movq      mm1, [eax]              /* X, Y: whole numbers */                                        \
    __asm movq      mm2, [eax + 8]          /* Width, Height */                                              \
    __asm movq      mm0, [ecx]              /* (x, y) */                                                     \
    __asm pi2fd     mm1, mm1                                                                                 \
    __asm movq      mm4, [eax + 16]         /* (MinZ, MaxZ) */                                               \
    __asm pi2fd     mm2, mm2                                                                                 \
    __asm movq      mm3, mm2                                                                                 \
    __asm punpckhdq mm3, mm3                                                                                 \
    __asm pfrcp     mm5, mm2                /* pfrcp divides one number only, so twice */                    \
    __asm pfrcp     mm3, mm3                                                                                 \
    __asm pfsub     mm0, mm1                                                                                 \
    __asm punpckldq mm5, mm3                                                                                 \
    __asm pfrcpit1  mm2, mm5                /* but the two steps that sharpen it take both */                \
    __asm movd      mm3, [ecx + 8]          /* z */                                                          \
    __asm pfrcpit2  mm2, mm5                /* (1 / Width, 1 / Height) */                                    \
    __asm pfmul     mm2, g_const_2                                                                           \
    __asm movq      mm5, mm4                                                                                 \
    __asm pfmul     mm0, mm2                                                                                 \
    __asm punpckhdq mm5, mm5                                                                                 \
    __asm pfsub     mm0, g_const_1                                                                           \
    __asm pfsub     mm5, mm4                /* MaxZ - MinZ */                                                \
    __asm pfrcp     mm6, mm5                                                                                 \
    __asm pxor      mm0, g_negate_high      /* the screen's y runs downwards */                              \
    __asm pfrcpit1  mm5, mm6                                                                                 \
    __asm pfrcpit2  mm5, mm6                                                                                 \
    __asm pfsub     mm3, mm4                                                                                 \
    __asm pfmul     mm3, mm5                                                                                 \
    __asm movq      [edx], mm0                                                                               \
    __asm movd      [edx + 8], mm3                                                                           \
    __asm femms

/* From the screen back into the world: out of the viewport into -1 ... 1, then times the inverse of World * View * Projection */
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Unproject(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld)
{
    D3DXMATRIX Mat;

    switch (WHICH(pProjection, pView, pWorld)) {
    case 0:
        D3DXMatrixIdentity(&Mat);
        break;
    case HAS_PROJECTION:
        __asm femms
        x3d_D3DXMatrixInverse_inline(&Mat, NULL, pProjection);
        __asm femms
        break;
    case HAS_VIEW:
        __asm femms
        x3d_D3DXMatrixInverse_inline(&Mat, NULL, pView);
        __asm femms
        break;
    case HAS_VIEW | HAS_PROJECTION:
        __asm femms
        x3d_D3DXMatrixMultiply_inline(&Mat, pView, pProjection);
        x3d_D3DXMatrixInverse_inline(&Mat, NULL, &Mat);
        __asm femms
        break;
    case HAS_WORLD:
        __asm femms
        x3d_D3DXMatrixInverse_inline(&Mat, NULL, pWorld);
        __asm femms
        break;
    case HAS_WORLD | HAS_PROJECTION:
        __asm femms
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pProjection);
        x3d_D3DXMatrixInverse_inline(&Mat, NULL, &Mat);
        __asm femms
        break;
    case HAS_WORLD | HAS_VIEW:
        __asm femms
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pView);
        x3d_D3DXMatrixInverse_inline(&Mat, NULL, &Mat);
        __asm femms
        break;
    case HAS_WORLD | HAS_VIEW | HAS_PROJECTION:
        __asm femms
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pView);
        x3d_D3DXMatrixMultiply_inline(&Mat, &Mat, pProjection);
        x3d_D3DXMatrixInverse_inline(&Mat, NULL, &Mat);
        __asm femms
        break;
    }

    if (pViewport) {
        X3D_OUT_OF_VIEWPORT
        x3d_D3DXVec3TransformCoord_inline(pOut, pOut, &Mat);
    } else
        x3d_D3DXVec3TransformCoord_inline(pOut, pV, &Mat);
    return pOut;
}

/* The same for the Athlon, with its inverse */
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Unproject_K7(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld)
{
    D3DXMATRIX Mat;

    switch (WHICH(pProjection, pView, pWorld)) {
    case 0:
        x3d_D3DXMatrixIdentity(&Mat);
        break;
    case HAS_PROJECTION:
        x3d_D3DXMatrixInverse_K7(&Mat, NULL, pProjection);
        break;
    case HAS_VIEW:
        x3d_D3DXMatrixInverse_K7(&Mat, NULL, pView);
        break;
    case HAS_VIEW | HAS_PROJECTION:
        x3d_D3DXMatrixMultiply_inline(&Mat, pView, pProjection);
        x3d_D3DXMatrixInverse_K7(&Mat, NULL, &Mat);
        break;
    case HAS_WORLD:
        x3d_D3DXMatrixInverse_K7(&Mat, NULL, pWorld);
        break;
    case HAS_WORLD | HAS_PROJECTION:
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pProjection);
        x3d_D3DXMatrixInverse_K7(&Mat, NULL, &Mat);
        break;
    case HAS_WORLD | HAS_VIEW:
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pView);
        x3d_D3DXMatrixInverse_K7(&Mat, NULL, &Mat);
        break;
    case HAS_WORLD | HAS_VIEW | HAS_PROJECTION:
        x3d_D3DXMatrixMultiply_inline(&Mat, pWorld, pView);
        x3d_D3DXMatrixMultiply_inline(&Mat, &Mat, pProjection);
        x3d_D3DXMatrixInverse_K7(&Mat, NULL, &Mat);
        break;
    }

    if (pViewport) {
        X3D_OUT_OF_VIEWPORT
        x3d_D3DXVec3TransformCoord_inline(pOut, pOut, &Mat);
    } else
        x3d_D3DXVec3TransformCoord_inline(pOut, pV, &Mat);
    return pOut;
}
