/* d3dxmathx3d.cpp: AMD's 3DNow! for D3DX: the constants, the question whether the processor has it, and the table of functions. After the library's code; constants, get_feature_flags and x3d_D3DXInitFastTable have
 * their names from the library. The question is C++ with assembly between; the shape of its borders is our guess, but the compiler never writes cpuid or `rep cmpsb` for this by itself */
#include "d3dxmath.h"
#include "x3d.h"

/* Two floats in one constant: the low one stands first in memory. The type's first member is a whole number, so the bits stand here */
#define PAIR(low, high) { (unsigned __int64)(high) << 32 | (low) }

#define F_0        0x00000000u
#define F_1        0x3f800000u
#define F_2        0x40000000u
#define F_3        0x40400000u
#define F_HALF     0x3f000000u
#define F_MINUS_1  0xbf800000u
#define F_MINUS_2  0xc0000000u
#define SIGN       0x80000000u
#define NOT_SIGN   0x7fffffffu
#define ALL        0xffffffffu

/* In the names: the low number first, N for minus. Several of them nobody uses */
extern const __m64 const3dn_0_1        = PAIR(F_0, F_1);
extern const __m64 const3dn_1_0        = PAIR(F_1, F_0);
extern const __m64 const3dn_1_N1       = PAIR(F_1, F_MINUS_1);
extern const __m64 const3dn_N1_1       = PAIR(F_MINUS_1, F_1);
extern const __m64 const3dn_1_1        = PAIR(F_1, F_1);
extern const __m64 const3dn_2_2        = PAIR(F_2, F_2);
extern const __m64 const3dn_3_2        = PAIR(F_3, F_2);
extern const __m64 const3dn_SignBitLo  = PAIR(SIGN, 0);
extern const __m64 const3dn_SignBitHi  = PAIR(0, SIGN);
extern const __m64 const3dn_SignBits   = PAIR(SIGN, SIGN);
extern const __m64 const3dn_SignMaskLo = PAIR(NOT_SIGN, ALL);
extern const __m64 const3dn_SignMaskHi = PAIR(ALL, NOT_SIGN);
extern const __m64 const3dn_SignMasks  = PAIR(NOT_SIGN, NOT_SIGN);
extern const __m64 const3dn_epsilon    = PAIR(0x34000000u, 0x34000000u);        /* FLT_EPSILON, 2^-23 */
extern const __m64 const3dn_dwordLo    = PAIR(ALL, 0);
extern const __m64 const3dn_max        = PAIR(0x3fffffffu, 0x3fffffffu);        /* the last number below 2 */
extern const __m64 const3dn_min        = PAIR(0xbfffffffu, 0xbfffffffu);        /* the first one above -2 */
extern const __m64 const3dn_halves     = PAIR(F_HALF, F_HALF);
extern const __m64 const3dn_FltMin     = PAIR(0x00800000u, 0x00800000u);        /* FLT_MIN, 2^-126 */

extern const __m64 g_negate_low        = PAIR(SIGN, 0);
extern const __m64 g_negate_high       = PAIR(0, SIGN);
extern const __m64 g_const_1           = PAIR(F_1, F_1);
extern const __m64 g_const_half        = PAIR(F_HALF, F_HALF);
extern const __m64 g_const_2           = PAIR(F_2, F_2);
extern const __m64 g_const_3           = PAIR(F_3, F_3);
extern const __m64 g_const_2_3         = PAIR(F_2, F_3);
extern const __m64 g_const_3_2         = PAIR(F_3, F_2);
extern const __m64 g_const_0           = PAIR(F_0, F_0);
extern const __m64 g_const_0_1         = PAIR(F_0, F_1);
extern const __m64 g_const_1_0         = PAIR(F_1, F_0);
extern const __m64 g_const_nh_nl       = PAIR(SIGN, SIGN);                      /* turns both signs round */
extern const __m64 g_const_n2          = PAIR(F_MINUS_2, F_MINUS_2);
extern const __m64 g_const_n2_1        = PAIR(F_MINUS_2, F_1);
extern const __m64 g_const_niner       = PAIR(0x3f7fff58u, 0x3f7fff58u);        /* 0.99999 */
extern const __m64 g_const_colRG       = PAIR(0x3e59999au, 0x3f372474u);        /* 0.2125, 0.7154: how bright red and green look */
extern const __m64 g_const_colB0       = PAIR(0x3d93a92au, F_0);                /* 0.0721: blue */

/* The functions for the table: x3d_vec2.cpp, x3d_vec3.cpp, x3d_vec4.cpp, x3d_plane.cpp, x3d_quat.cpp, x3d_matx.cpp */
D3DXVECTOR4 *WINAPI x3d_D3DXVec2Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM);
D3DXVECTOR2 *WINAPI x3d_D3DXVec2TransformNormal(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM);
D3DXVECTOR2 *WINAPI x3d_D3DXVec2TransformCoord(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV, const D3DXMATRIX *pM);
D3DXVECTOR2 *WINAPI x3d_D3DXVec2Hermite(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pT1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pT2, FLOAT s);
D3DXVECTOR2 *WINAPI x3d_D3DXVec2BaryCentric(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT f, FLOAT g);
D3DXVECTOR2 *WINAPI x3d_D3DXVec2Normalize(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV);
D3DXVECTOR2 *WINAPI x3d_D3DXVec2CatmullRom(D3DXVECTOR2 *pOut, const D3DXVECTOR2 *pV0, const D3DXVECTOR2 *pV1, const D3DXVECTOR2 *pV2, const D3DXVECTOR2 *pV3, FLOAT s);
D3DXVECTOR4 *WINAPI x3d_D3DXVec3Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3TransformNormal(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Normalize(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3BaryCentric(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT f, FLOAT g);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Hermite(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pT1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pT2, FLOAT s);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3CatmullRom(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV0, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3, FLOAT s);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3TransformCoord(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Project(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Unproject(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld);
D3DXVECTOR3 *WINAPI x3d_D3DXVec3Unproject_K7(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DVIEWPORT8 *pViewport, const D3DXMATRIX *pProjection, const D3DXMATRIX *pView, const D3DXMATRIX *pWorld);
D3DXVECTOR4 *WINAPI x3d_D3DXVec4Transform(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV, const D3DXMATRIX *pM);
D3DXVECTOR4 *WINAPI x3d_D3DXVec4Normalize(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV);
D3DXVECTOR4 *WINAPI x3d_D3DXVec4Cross(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3);
D3DXVECTOR4 *WINAPI x3d_D3DXVec4BaryCentric(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT f, FLOAT g);
D3DXVECTOR4 *WINAPI x3d_D3DXVec4Hermite(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pT1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pT2, FLOAT s);
D3DXVECTOR4 *WINAPI x3d_D3DXVec4CatmullRom(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV0, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3, FLOAT s);
D3DXPLANE *WINAPI x3d_D3DXPlaneFromPointNormal(D3DXPLANE *pOut, const D3DXVECTOR3 *pPoint, const D3DXVECTOR3 *pNormal);
D3DXPLANE *WINAPI x3d_D3DXPlaneFromPoints(D3DXPLANE *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3);
D3DXVECTOR3 *WINAPI x3d_D3DXPlaneIntersectLine(D3DXVECTOR3 *pOut, const D3DXPLANE *pP, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2);
D3DXPLANE *WINAPI x3d_D3DXPlaneNormalize(D3DXPLANE *pOut, const D3DXPLANE *pP);
D3DXPLANE *WINAPI x3d_D3DXPlaneTransform(D3DXPLANE *pOut, const D3DXPLANE *pP, const D3DXMATRIX *pM);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionMultiply(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionNormalize(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ);
void WINAPI x3d_D3DXQuaternionToAxisAngle(const D3DXQUATERNION *pQ, D3DXVECTOR3 *pAxis, FLOAT *pAngle);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionRotationMatrix(D3DXQUATERNION *pOut, const D3DXMATRIX *pM);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionRotationMatrix_K7(D3DXQUATERNION *pOut, const D3DXMATRIX *pM);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionRotationYawPitchRoll(D3DXQUATERNION *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionRotationAxis(D3DXQUATERNION *pOut, const D3DXVECTOR3 *pV, FLOAT Angle);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionSlerp(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, FLOAT t);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionBaryCentric(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, const D3DXQUATERNION *pQ3, FLOAT f, FLOAT g);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionSquad(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pA, const D3DXQUATERNION *pB, const D3DXQUATERNION *pC, FLOAT t);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionInverse(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionLn(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ);
D3DXQUATERNION *WINAPI x3d_D3DXQuaternionExp(D3DXQUATERNION *pOut, const D3DXQUATERNION *pQ);
void WINAPI x3d_D3DXQuaternionSquadSetup(D3DXQUATERNION *pAOut, D3DXQUATERNION *pBOut, D3DXQUATERNION *pCOut, const D3DXQUATERNION *pQ0, const D3DXQUATERNION *pQ1, const D3DXQUATERNION *pQ2, const D3DXQUATERNION *pQ3);
D3DXMATRIX *WINAPI x3d_D3DXMatrixMultiply(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2);
FLOAT WINAPI x3d_D3DXMatrixfDeterminant(const D3DXMATRIX *pM);
D3DXMATRIX *WINAPI x3d_D3DXMatrixTranslation(D3DXMATRIX *pOut, FLOAT x, FLOAT y, FLOAT z);
D3DXMATRIX *WINAPI x3d_D3DXMatrixShadow(D3DXMATRIX *pOut, const D3DXVECTOR4 *pLight, const D3DXPLANE *pPlane);
D3DXMATRIX *WINAPI x3d_D3DXMatrixReflect(D3DXMATRIX *pOut, const D3DXPLANE *pPlane);
D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationX(D3DXMATRIX *pOut, FLOAT Angle);
D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationY(D3DXMATRIX *pOut, FLOAT Angle);
D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationZ(D3DXMATRIX *pOut, FLOAT Angle);
D3DXMATRIX *WINAPI x3d_D3DXMatrixScaling(D3DXMATRIX *pOut, FLOAT sx, FLOAT sy, FLOAT sz);
D3DXMATRIX *WINAPI x3d_D3DXMatrixTranspose(D3DXMATRIX *pOut, const D3DXMATRIX *pM);
D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationQuaternion(D3DXMATRIX *pOut, const D3DXQUATERNION *pQ);
D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationQuaternion_K7(D3DXMATRIX *pOut, const D3DXQUATERNION *pQ);
D3DXMATRIX *WINAPI x3d_D3DXMatrixTransformation(D3DXMATRIX *pOut, const D3DXVECTOR3 *pScalingCenter, const D3DXQUATERNION *pScalingRotation, const D3DXVECTOR3 *pScaling, const D3DXVECTOR3 *pRotationCenter, const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation);
D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationYawPitchRoll(D3DXMATRIX *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll);
D3DXMATRIX *WINAPI x3d_D3DXMatrixAffineTransformation(D3DXMATRIX *pOut, FLOAT Scaling, const D3DXVECTOR3 *pRotationCenter, const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation);
D3DXMATRIX *WINAPI x3d_D3DXMatrixRotationAxis(D3DXMATRIX *pOut, const D3DXVECTOR3 *pV, FLOAT Angle);
D3DXMATRIX *WINAPI x3d_D3DXMatrixTransformation_K7(D3DXMATRIX *pOut, const D3DXVECTOR3 *pScalingCenter, const D3DXQUATERNION *pScalingRotation, const D3DXVECTOR3 *pScaling, const D3DXVECTOR3 *pRotationCenter, const D3DXQUATERNION *pRotation, const D3DXVECTOR3 *pTranslation);
D3DXMATRIX *WINAPI x3d_D3DXMatrixInverse_K7(D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM);
D3DXMATRIX *WINAPI x3d_D3DXMatrixMultiplyTranspose(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2);
D3DXMATRIX *WINAPI x3d_D3DXMatrixInverse(D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM);

/* What get_feature_flags says. The names are ours, except that 3DNow! and MMX are the processor's own words */
#define FEATURE_CPUID     0x001                 /* always */
#define FEATURE_STD       0x002                 /* it knows the ordinary questions of cpuid */
#define FEATURE_EXT       0x004                 /* and AMD's additional ones */
#define FEATURE_MMX       0x020
#define FEATURE_3DNOW     0x080
#define FEATURE_3DNOW_K7  0x100                 /* the instructions that came with the Athlon */
#define FEATURE_MMX_K7    0x200

/* Asks the processor what it can do and returns the bits above. It needs a processor that knows cpuid: D3DXCpuOptimizations calls this only after it has found 3DNow! */
unsigned int get_feature_flags()
{
    unsigned int Result = 0;
    unsigned int Signature = 0;
    char Vendor[13] = "UnknownVendr";           /* cpuid writes twelve letters over it */
    char VendorAMD[13] = "AuthenticAMD";

    __asm {
        xor     eax, eax
        xor     ebx, ebx
        xor     ecx, ecx
        xor     edx, edx
        cpuid
    }
    Result = FEATURE_CPUID;

    __asm {
        xor     eax, eax
        cpuid                                   ; the maker's name, and how many questions it knows
        mov     dword ptr [Vendor], ebx
        mov     dword ptr [Vendor + 4], edx
        mov     dword ptr [Vendor + 8], ecx
        test    eax, eax
        jz      done
        or      Result, FEATURE_STD

        mov     eax, 1
        cpuid
        mov     Signature, eax                  ; family, model and step; nobody asks for it
        mov     ecx, 0x00800000                 ; bit 23: MMX
        and     ecx, edx
        neg     ecx                             ; the carry flag is set if it was not 0
        sbb     ecx, ecx                        ; so 0xffffffff or 0
        and     ecx, FEATURE_MMX
        or      Result, ecx

        mov     eax, 0x80000000                 ; does it know AMD's additional questions?
        cpuid
        cmp     eax, 0x80000000
        jbe     done
        or      Result, FEATURE_EXT

        mov     eax, 0x80000001
        cpuid
        mov     ecx, 0x80000000                 ; bit 31: 3DNow!
        and     ecx, edx
        neg     ecx
        sbb     ecx, ecx
        and     ecx, FEATURE_3DNOW
        or      Result, ecx

        lea     esi, VendorAMD                  ; the other two bits mean this only with AMD
        lea     edi, Vendor
        mov     ecx, 12
        cld
        repe cmpsb
        jnz     done
        mov     ecx, 0x40000000                 ; bit 30: the new instructions of 3DNow!
        and     ecx, edx
        neg     ecx
        sbb     ecx, ecx
        and     ecx, FEATURE_3DNOW_K7
        or      Result, ecx
        mov     ecx, 0x00400000                 ; bit 22: AMD's additions to MMX
        and     ecx, edx
        neg     ecx
        sbb     ecx, ecx
        and     ecx, FEATURE_MMX_K7
        or      Result, ecx
        jmp     done
done:
    }
    return Result;
}

/* Puts the 3DNow! functions into the table, if the processor has 3DNow!; for the Athlon five of them once more in its own version. If not, the table stays as it is */
void x3d_D3DXInitFastTable(D3DXFASTTABLE *pTable)
{
    unsigned int Flags = get_feature_flags();

    if ((Flags & FEATURE_MMX) && (Flags & FEATURE_3DNOW)) {
        pTable->pfnVec2Transform                  = x3d_D3DXVec2Transform;
        pTable->pfnVec3Transform                  = x3d_D3DXVec3Transform;
        pTable->pfnVec4Transform                  = x3d_D3DXVec4Transform;
        pTable->pfnMatrixMultiply                 = x3d_D3DXMatrixMultiply;
        pTable->pfnVec2TransformNormal            = x3d_D3DXVec2TransformNormal;
        pTable->pfnVec3TransformNormal            = x3d_D3DXVec3TransformNormal;
        pTable->pfnVec3Normalize                  = x3d_D3DXVec3Normalize;
        pTable->pfnVec4Normalize                  = x3d_D3DXVec4Normalize;
        pTable->pfnVec2TransformCoord             = x3d_D3DXVec2TransformCoord;
        pTable->pfnVec3TransformCoord             = x3d_D3DXVec3TransformCoord;
        pTable->pfnMatrixfDeterminant             = x3d_D3DXMatrixfDeterminant;
        pTable->pfnPlaneFromPointNormal           = x3d_D3DXPlaneFromPointNormal;
        pTable->pfnPlaneFromPoints                = x3d_D3DXPlaneFromPoints;
        pTable->pfnVec3Project                    = x3d_D3DXVec3Project;
        pTable->pfnVec3Unproject                  = x3d_D3DXVec3Unproject;
        pTable->pfnVec4Cross                      = x3d_D3DXVec4Cross;
        pTable->pfnVec2Hermite                    = x3d_D3DXVec2Hermite;
        pTable->pfnMatrixInverse                  = x3d_D3DXMatrixInverse;
        pTable->pfnQuaternionMultiply             = x3d_D3DXQuaternionMultiply;
        pTable->pfnQuaternionNormalize            = x3d_D3DXQuaternionNormalize;
        pTable->pfnPlaneNormalize                 = x3d_D3DXPlaneNormalize;
        pTable->pfnPlaneIntersectLine             = x3d_D3DXPlaneIntersectLine;
        pTable->pfnQuaternionToAxisAngle          = x3d_D3DXQuaternionToAxisAngle;
        pTable->pfnQuaternionRotationMatrix       = x3d_D3DXQuaternionRotationMatrix;
        pTable->pfnQuaternionRotationYawPitchRoll = x3d_D3DXQuaternionRotationYawPitchRoll;
        pTable->pfnMatrixTranslation              = x3d_D3DXMatrixTranslation;
        pTable->pfnMatrixShadow                   = x3d_D3DXMatrixShadow;
        pTable->pfnMatrixReflect                  = x3d_D3DXMatrixReflect;
        pTable->pfnQuaternionRotationAxis         = x3d_D3DXQuaternionRotationAxis;
        pTable->pfnMatrixRotationX                = x3d_D3DXMatrixRotationX;
        pTable->pfnMatrixRotationY                = x3d_D3DXMatrixRotationY;
        pTable->pfnMatrixRotationZ                = x3d_D3DXMatrixRotationZ;
        pTable->pfnMatrixScaling                  = x3d_D3DXMatrixScaling;
        pTable->pfnPlaneTransform                 = x3d_D3DXPlaneTransform;
        pTable->pfnQuaternionSlerp                = x3d_D3DXQuaternionSlerp;
        pTable->pfnQuaternionBaryCentric          = x3d_D3DXQuaternionBaryCentric;
        pTable->pfnMatrixTranspose                = x3d_D3DXMatrixTranspose;
        pTable->pfnMatrixRotationQuaternion       = x3d_D3DXMatrixRotationQuaternion;
        pTable->pfnMatrixTransformation           = x3d_D3DXMatrixTransformation;
        pTable->pfnMatrixRotationYawPitchRoll     = x3d_D3DXMatrixRotationYawPitchRoll;
        pTable->pfnMatrixAffineTransformation     = x3d_D3DXMatrixAffineTransformation;
        pTable->pfnMatrixRotationAxis             = x3d_D3DXMatrixRotationAxis;
        pTable->pfnQuaternionSquad                = x3d_D3DXQuaternionSquad;
        pTable->pfnQuaternionInverse              = x3d_D3DXQuaternionInverse;
        pTable->pfnVec4BaryCentric                = x3d_D3DXVec4BaryCentric;
        pTable->pfnVec3BaryCentric                = x3d_D3DXVec3BaryCentric;
        pTable->pfnVec2BaryCentric                = x3d_D3DXVec2BaryCentric;
        pTable->pfnVec2Normalize                  = x3d_D3DXVec2Normalize;
        pTable->pfnVec4Hermite                    = x3d_D3DXVec4Hermite;
        pTable->pfnVec3Hermite                    = x3d_D3DXVec3Hermite;
        pTable->pfnQuaternionLn                   = x3d_D3DXQuaternionLn;
        pTable->pfnQuaternionExp                  = x3d_D3DXQuaternionExp;
        pTable->pfnVec4CatmullRom                 = x3d_D3DXVec4CatmullRom;
        pTable->pfnVec2CatmullRom                 = x3d_D3DXVec2CatmullRom;
        pTable->pfnVec3CatmullRom                 = x3d_D3DXVec3CatmullRom;
        pTable->pfnMatrixMultiplyTranspose        = x3d_D3DXMatrixMultiplyTranspose;
        pTable->pfnQuaternionSquadSetup           = x3d_D3DXQuaternionSquadSetup;
        if ((Flags & FEATURE_3DNOW_K7) && (Flags & FEATURE_MMX_K7)) {
            pTable->pfnVec3Unproject                  = x3d_D3DXVec3Unproject_K7;
            pTable->pfnMatrixInverse                  = x3d_D3DXMatrixInverse_K7;
            pTable->pfnMatrixRotationQuaternion       = x3d_D3DXMatrixRotationQuaternion_K7;
            pTable->pfnMatrixTransformation           = x3d_D3DXMatrixTransformation_K7;
            pTable->pfnQuaternionRotationMatrix       = x3d_D3DXQuaternionRotationMatrix_K7;
        }
    }
}
