// Direct3D, math.cpp (name ours): vectors and matrices, for the chip's own lighting and transformation (lazystate.cpp), and for the viewport (state.cpp).
// 0x189390 to 0x189bb3.
// A vector is a row and stands left of the matrix, as in Direct3D. MatrixProduct4x4 needs all three matrices at multiples of 16 bytes, TransformVector its
// matrix.
// All names are ours. The assembly is where the program has it by hand: SSE without a frame for its 16-byte lines, and in InverseSqrt x87 with fxch and with
// constants that lie in variables.
#include "device.h"

#include "d3dmath.h"

namespace D3D {
#define FLOAT_BITS(x) (*(DWORD *)&(x))
#define SIGN_BIT 0x80000000

// *pOut = (x, y, z, w) * *pMatrix, without the fourth number of the result. w is 1 for a position and 0 for a direction (then the shift in the last row does
// not count).
void WINAPI TransformVector(D3DVECTOR *pOut, CONST D3DVECTOR *pIn, float w, CONST D3DMATRIX *pMatrix)
{
    __asm {
        mov eax, pIn
        mov ecx, pMatrix
        movss xmm2, dword ptr [eax]
        shufps xmm2, xmm2, 0x0
        mulps xmm2, xmmword ptr [ecx]
        movss xmm1, dword ptr [eax + 0x4]
        shufps xmm1, xmm1, 0x0
        mulps xmm1, xmmword ptr [ecx + 0x10]
        addps xmm2, xmm1
        movss xmm1, dword ptr [eax + 0x8]
        shufps xmm1, xmm1, 0x0
        mulps xmm1, xmmword ptr [ecx + 0x20]
        addps xmm2, xmm1
        mov eax, pOut
        movss xmm1, w
        shufps xmm1, xmm1, 0x0
        mulps xmm1, xmmword ptr [ecx + 0x30]
        addps xmm2, xmm1
        movlps qword ptr [eax], xmm2
        shufps xmm2, xmm2, 0x2
        movss dword ptr [eax + 0x8], xmm2
    }
}

// *pOut = *pLeft * *pRight. Each row of the result is the sum of the four rows of *pRight, times the four numbers of the row of *pLeft. It is written only at
// the end, so pOut may be one of the two.
void WINAPI MatrixProduct4x4(D3DMATRIX *pOut, CONST D3DMATRIX *pLeft, CONST D3DMATRIX *pRight)
{
    __asm {
        mov eax, pLeft
        mov ecx, pRight
        movaps xmm2, xmmword ptr [eax]
        shufps xmm2, xmm2, 0x0
        mulps xmm2, xmmword ptr [ecx]
        movaps xmm1, xmmword ptr [eax]
        shufps xmm1, xmm1, 0x55
        mulps xmm1, xmmword ptr [ecx + 0x10]
        movaps xmm0, xmmword ptr [eax]
        shufps xmm0, xmm0, 0xaa
        mulps xmm0, xmmword ptr [ecx + 0x20]
        addps xmm2, xmm1
        movaps xmm1, xmmword ptr [eax]
        shufps xmm1, xmm1, 0xff
        mulps xmm1, xmmword ptr [ecx + 0x30]
        addps xmm2, xmm0
        movaps xmm3, xmmword ptr [eax + 0x10]
        shufps xmm3, xmm3, 0x0
        addps xmm2, xmm1
        mulps xmm3, xmmword ptr [ecx]
        movaps xmm1, xmmword ptr [eax + 0x10]
        shufps xmm1, xmm1, 0x55
        mulps xmm1, xmmword ptr [ecx + 0x10]
        movaps xmm0, xmmword ptr [eax + 0x10]
        shufps xmm0, xmm0, 0xaa
        mulps xmm0, xmmword ptr [ecx + 0x20]
        addps xmm3, xmm1
        movaps xmm1, xmmword ptr [eax + 0x10]
        shufps xmm1, xmm1, 0xff
        mulps xmm1, xmmword ptr [ecx + 0x30]
        addps xmm3, xmm0
        movaps xmm4, xmmword ptr [eax + 0x20]
        shufps xmm4, xmm4, 0x0
        addps xmm3, xmm1
        mulps xmm4, xmmword ptr [ecx]
        movaps xmm1, xmmword ptr [eax + 0x20]
        shufps xmm1, xmm1, 0x55
        mulps xmm1, xmmword ptr [ecx + 0x10]
        movaps xmm0, xmmword ptr [eax + 0x20]
        shufps xmm0, xmm0, 0xaa
        mulps xmm0, xmmword ptr [ecx + 0x20]
        addps xmm4, xmm1
        movaps xmm1, xmmword ptr [eax + 0x20]
        shufps xmm1, xmm1, 0xff
        mulps xmm1, xmmword ptr [ecx + 0x30]
        addps xmm4, xmm0
        movaps xmm5, xmmword ptr [eax + 0x30]
        shufps xmm5, xmm5, 0x0
        addps xmm4, xmm1
        mulps xmm5, xmmword ptr [ecx]
        movaps xmm1, xmmword ptr [eax + 0x30]
        shufps xmm1, xmm1, 0x55
        mulps xmm1, xmmword ptr [ecx + 0x10]
        movaps xmm0, xmmword ptr [eax + 0x30]
        shufps xmm0, xmm0, 0xaa
        mulps xmm0, xmmword ptr [ecx + 0x20]
        addps xmm5, xmm1
        movaps xmm1, xmmword ptr [eax + 0x30]
        shufps xmm1, xmm1, 0xff
        mulps xmm1, xmmword ptr [ecx + 0x30]
        mov ecx, pOut
        addps xmm5, xmm0
        addps xmm5, xmm1
        movaps xmmword ptr [ecx], xmm2
        movaps xmmword ptr [ecx + 0x10], xmm3
        movaps xmmword ptr [ecx + 0x20], xmm4
        movaps xmmword ptr [ecx + 0x30], xmm5
    }
}

// How the chip works out a highlight: with a curve of its own, not with a power. These are the two numbers of the curve for the powers 1, 2^(1/3), 2^(2/3), 2 ...
extern const float LN_64 = 4.158883f;
extern const float INVERSE_LN_2 = 1.442695f;
extern const float g_SpecularSlope[32] = {
    -0.494592f, -0.494592f, -0.570775f, -0.855843f, -1.152452f, -1.436778f, -1.705918f, -1.948316f,
    -2.167573f, -2.361987f, -2.512236f, -2.652873f, -2.781295f, -2.890906f, -2.938739f, -3.017491f,
    -3.077762f, -3.099087f, -3.144977f, -3.100986f, -3.151608f, -3.212636f, -3.219419f, -3.079402f,
    -3.174922f, -3.469706f, -2.895668f, -2.959919f, -2.91715f, -3.600301f, -3.02499f, -3.3f
};
extern const float g_SpecularBias[32] = {
    0.0f, -0.023353f, -0.09512f, -0.170208f, -0.251038f, -0.336208f, -0.421539f, -0.503634f,
    -0.579592f, -0.64766f, -0.70858f, -0.760208f, -0.803673f, -0.840165f, -0.871344f, -0.896105f,
    -0.916457f, -0.933262f, -0.946507f, -0.957755f, -0.966165f, -0.972848f, -0.978413f, -0.983217f,
    -0.986471f, -0.988778f, -0.991837f, -0.993452f, -0.994839f, -0.995434f, -0.99669f, -1.0f
};

// The two numbers for any power: between two entries of the tables in a straight line; for a power below 1 by a formula. For a power of 2^(31/3) (about 1290)
// or more it would read behind the end of the tables.
void WINAPI SpecularParameters(float Power, float *pBias, float *pSlope)
{
    if (Power < 1.0f) {
        float x = (Power == 0.0f) ? 0.0f : Exp(-LN_64 / Power);

        *pBias = -x;
        *pSlope = 1.0f - (1.0f - x) * Power;
    } else {
        float x = Log(Power) * (3.0f * INVERSE_LN_2);       // three entries for each doubling
        int i = FloatToLong(x);
        float f = x - i;

        *pBias = (1.0f - f) * g_SpecularBias[i] + f * g_SpecularBias[i + 1];
        *pSlope = (1.0f - f) * g_SpecularSlope[i] + f * g_SpecularSlope[i + 1];
    }
}

float g_InverseSqrtSlope = 0.47f;            // variables, because assembly cannot take a number for fld
float g_InverseSqrtStart = 1.47f;

// 1 / sqrt(x), nearly. The first guess y takes the bits of the float as a whole number and halves the exponent. Two steps make it better: y * (1.47 - 0.47 * x
// * y * y) in assembly, then Newton's at the end. The sign of y is taken away in between.
float WINAPI InverseSqrt(float x)
{
    float y;

    __asm {
        mov eax, 0xbe800000
        sub eax, x
        sar eax, 1
        mov y, eax
        fld g_InverseSqrtSlope
        fmul x
        fld y
        fld st(0)
        fmul st, st(1)
        fld g_InverseSqrtStart
        fxch st(3)
        fmulp st(1), st
        fsubp st(2), st
        fmulp st(1), st
        fstp y
        mov eax, y
        and eax, 0x7fffffff
        mov y, eax
    }
    return (3.0f - y * y * x) * y * 0.5f;
}

// Makes the length of a vector 1, nearly.
void WINAPI Normalize(D3DVECTOR *pVector)
{
    float z = pVector->z, y = pVector->y, x = pVector->x;
    float Scale = InverseSqrt(x * x + y * y + z * z);

    pVector->x *= Scale;
    pVector->y *= Scale;
    pVector->z *= Scale;
}

// 1 / x, by way of the root of its square; the sign is put back afterwards.
inline float Reciprocal(float x)
{
    float r = InverseSqrt(x * x);

    FLOAT_BITS(r) = (FLOAT_BITS(x) & SIGN_BIT) | FLOAT_BITS(r);
    return r;
}

// The inverse by cofactors; the return value is not 0 if there is none. Without Scale the result is not divided by the determinant, only its sign is right:
// enough for vectors that are normalized afterwards. The x, y and z are used again and again (first for the columns, then for the upper half of the result); with
// a variable for each thing the compiler lays them out otherwise.
DWORD WINAPI InvertMatrix(D3DMATRIX *pOut, CONST D3DMATRIX *pIn, BOOL Scale)
{
    float x1, x2, x3, x4, y1, y2, y3, y4, z1, z2, z3, z4;
    float d12, d13, d14, d23, d24, d34;
    float t31, t32, t33, t34, t41, t42, t43, t44;
    float Determinant;

    x1 = pIn->_11; y1 = pIn->_12;
    x2 = pIn->_21; y2 = pIn->_22;
    x3 = pIn->_31; y3 = pIn->_32;
    x4 = pIn->_41; y4 = pIn->_42;
    // d: the determinants of two rows of the first two columns, later of the last two. t: the lower half of the result, not yet divided.
    d12 = x1 * y2 - x2 * y1;
    d13 = x1 * y3 - x3 * y1;
    d14 = x1 * y4 - x4 * y1;
    d23 = x2 * y3 - x3 * y2;
    d24 = x2 * y4 - x4 * y2;
    d34 = x3 * y4 - x4 * y3;

    z1 = pIn->_13; y1 = pIn->_14;
    z2 = pIn->_23; y2 = pIn->_24;
    z3 = pIn->_33; y3 = pIn->_34;
    z4 = pIn->_43; y4 = pIn->_44;
    t44 = z1 * d23 - z2 * d13 + z3 * d12;
    t43 = z2 * d14 - z4 * d12 - z1 * d24;
    t42 = z1 * d34 - z3 * d14 + z4 * d13;
    t41 = z3 * d24 - z4 * d23 - z2 * d34;
    t34 = y2 * d13 - y3 * d12 - y1 * d23;
    t33 = y1 * d24 - y2 * d14 + y4 * d12;
    t32 = y3 * d14 - y4 * d13 - y1 * d34;
    t31 = y2 * d34 - y3 * d24 + y4 * d23;

    d12 = z1 * y2 - z2 * y1;
    d13 = z1 * y3 - z3 * y1;
    d14 = z1 * y4 - z4 * y1;
    d23 = z2 * y3 - z3 * y2;
    d24 = z2 * y4 - z4 * y2;
    d34 = z3 * y4 - z4 * y3;

    x1 = pIn->_11; y1 = pIn->_12;
    x2 = pIn->_21; y2 = pIn->_22;
    x3 = pIn->_31; y3 = pIn->_32;
    x4 = pIn->_41; y4 = pIn->_42;
    z4 = y2 * d13 - y3 * d12 - y1 * d23;            // from here on z is the first row of the result
    z3 = y1 * d24 - y2 * d14 + y4 * d12;
    z2 = y3 * d14 - y4 * d13 - y1 * d34;
    z1 = y2 * d34 - y3 * d24 + y4 * d23;
    y4 = x1 * d23 - x2 * d13 + x3 * d12;            // and y the second
    y3 = x2 * d14 - x4 * d12 - x1 * d24;
    y2 = x1 * d34 - x3 * d14 + x4 * d13;
    y1 = x3 * d24 - x4 * d23 - x2 * d34;

    Determinant = x4 * z4 + x3 * z3 + x2 * z2 + x1 * z1;
    if (Determinant == 0.0f)
        return (DWORD)-1;

    if (Scale) {
        Determinant = Reciprocal(Determinant);
        pOut->_11 = z1 * Determinant;
        pOut->_21 = y1 * Determinant;
        pOut->_12 = z2 * Determinant;
        pOut->_31 = t31 * Determinant;
        pOut->_13 = z3 * Determinant;
        pOut->_41 = t41 * Determinant;
        pOut->_14 = z4 * Determinant;
        pOut->_22 = y2 * Determinant;
        pOut->_32 = t32 * Determinant;
        pOut->_23 = y3 * Determinant;
        pOut->_42 = t42 * Determinant;
        pOut->_24 = y4 * Determinant;
        pOut->_33 = t33 * Determinant;
        pOut->_43 = t43 * Determinant;
        pOut->_34 = t34 * Determinant;
        pOut->_44 = t44 * Determinant;
    } else {
        DWORD Sign = FLOAT_BITS(Determinant) & SIGN_BIT;

        FLOAT_BITS(z1) ^= Sign;
        pOut->_11 = z1;
        FLOAT_BITS(y1) ^= Sign;
        pOut->_21 = y1;
        FLOAT_BITS(z2) ^= Sign;
        pOut->_12 = z2;
        FLOAT_BITS(t31) ^= Sign;
        pOut->_31 = t31;
        FLOAT_BITS(z3) ^= Sign;
        pOut->_13 = z3;
        FLOAT_BITS(t41) ^= Sign;
        pOut->_41 = t41;
        FLOAT_BITS(z4) ^= Sign;
        pOut->_14 = z4;
        FLOAT_BITS(y2) ^= Sign;
        pOut->_22 = y2;
        FLOAT_BITS(t32) ^= Sign;
        pOut->_32 = t32;
        FLOAT_BITS(y3) ^= Sign;
        pOut->_23 = y3;
        FLOAT_BITS(t42) ^= Sign;
        pOut->_42 = t42;
        FLOAT_BITS(y4) ^= Sign;
        pOut->_24 = y4;
        FLOAT_BITS(t33) ^= Sign;
        pOut->_33 = t33;
        FLOAT_BITS(t43) ^= Sign;
        pOut->_43 = t43;
        FLOAT_BITS(t34) ^= Sign;
        pOut->_34 = t34;
        FLOAT_BITS(t44) ^= Sign;
        pOut->_44 = t44;
    }
    return 0;
}
}
