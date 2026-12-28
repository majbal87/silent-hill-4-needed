/* d3dxmath_both.inl: the functions of vectors, planes and matrices that stand in both members, d3dxmathsse and d3dxmathsse2, with the same instructions. d3dxmathsse.cpp and d3dxmathsse2.cpp include it and say with NAME
 * what the functions are called there. The names of the functions, of their parameters and of the constants that begin with a line below are the library's or the SDK's, all others are ours. */

SSE_CONST DWORD _CLEAR_D_[4] = { 0xffffffff, 0xffffffff, 0xffffffff, 0 };       /* takes the d out of a plane */

/* One number, in all four lanes, times a row of a matrix. The library has a second way for a matrix that is aligned to 16 bytes, and there the two factors stand the other way round. No number changes with that; only where
 * two NaNs meet, the bits of the first one stay */
static __forceinline __m128 TimesRow(__m128 vNumber, const D3DXMATRIX *pM, int nRow)
{
    __m128 vRow = LOAD4(pM->m[nRow]);

    return (DWORD)pM & 15 ? _mm_mul_ps(vRow, vNumber) : _mm_mul_ps(vNumber, vRow);
}

/* The sum of the four lanes, in lane 0, worked out as (0 + 2) + (1 + 3). With floats the order can change the last digit */
static __forceinline __m128 AddLanes(__m128 v)
{
    __m128 vPairs = _mm_add_ps(v, _mm_movehl_ps(v, v));

    return _mm_add_ss(vPairs, SPLAT(vPairs, 1));
}

/* Turns a direction: x * row 0 + y * row 1 + z * row 2. The fourth row, the place, does not count */
D3DXVECTOR3 *WINAPI NAME(D3DXVec3TransformNormal)(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    __m128 v = _mm_add_ps(TimesRow(LOAD_SPLAT(&pV->x), pM, 0), TimesRow(LOAD_SPLAT(&pV->y), pM, 1));

    StoreXYZ(pOut, _mm_add_ps(v, TimesRow(LOAD_SPLAT(&pV->z), pM, 2)));
    return pOut;
}

/* What D3DXVec3Transform and D3DXVec3TransformCoord share */
static __forceinline __m128 TransformPoint(const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    __m128 v = _mm_add_ps(TimesRow(LOAD_SPLAT(&pV->x), pM, 0), TimesRow(LOAD_SPLAT(&pV->y), pM, 1));

    return _mm_add_ps(v, _mm_add_ps(TimesRow(LOAD_SPLAT(&pV->z), pM, 2), LOAD4(pM->m[3])));
}

/* (x, y, z, 1) times the matrix, all four numbers of the result */
D3DXVECTOR4 *WINAPI NAME(D3DXVec3Transform)(D3DXVECTOR4 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    STORE4(pOut, TransformPoint(pV, pM));
    return pOut;
}

/* The same, and then divided by w */
D3DXVECTOR3 *WINAPI NAME(D3DXVec3TransformCoord)(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV, const D3DXMATRIX *pM)
{
    __m128 v = TransformPoint(pV, pM);
    __m128 r = _mm_rcp_ps(v);                                                       /* about 1 / v, and one step of Newton's method. Only w's is used */

    r = _mm_sub_ps(_mm_add_ps(r, r), _mm_mul_ps(_mm_mul_ps(r, v), r));
    StoreXYZ(pOut, _mm_mul_ps(v, SPLAT(r, 3)));
    return pOut;
}

/* (x, y, z, w) times the matrix */
D3DXVECTOR4 *WINAPI NAME(D3DXVec4Transform)(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV, const D3DXMATRIX *pM)
{
    __m128 vXY = _mm_add_ps(TimesRow(LOAD_SPLAT(&pV->x), pM, 0), TimesRow(LOAD_SPLAT(&pV->y), pM, 1));
    __m128 vZW = _mm_add_ps(TimesRow(LOAD_SPLAT(&pV->z), pM, 2), TimesRow(LOAD_SPLAT(&pV->w), pM, 3));

    STORE4(pOut, _mm_add_ps(vXY, vZW));
    return pOut;
}

/* Row nRow of the product of two matrices: the four numbers of this row in pM1, each times a row of pM2. (References, here and below: the compiler takes no more than three registers as arguments by value) */
static __forceinline __m128 ProductRow(const D3DXMATRIX *pM1, int nRow, const __m128 &vRow0, const __m128 &vRow1, const __m128 &vRow2, const __m128 &vRow3)
{
    __m128 v = _mm_add_ps(_mm_mul_ps(LOAD_SPLAT(&pM1->m[nRow][0]), vRow0), _mm_mul_ps(LOAD_SPLAT(&pM1->m[nRow][1]), vRow1));

    v = _mm_add_ps(v, _mm_mul_ps(LOAD_SPLAT(&pM1->m[nRow][2]), vRow2));
    return _mm_add_ps(v, _mm_mul_ps(LOAD_SPLAT(&pM1->m[nRow][3]), vRow3));
}

/* pM1 times pM2: "first pM1, then pM2". The result may go over either of them, because it is written at the end */
D3DXMATRIX *WINAPI NAME(D3DXMatrixMultiply)(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    __m128 vRow0 = LOAD4(pM2->m[0]), vRow1 = LOAD4(pM2->m[1]), vRow2 = LOAD4(pM2->m[2]), vRow3 = LOAD4(pM2->m[3]);
    __m128 vOut0 = ProductRow(pM1, 0, vRow0, vRow1, vRow2, vRow3);
    __m128 vOut1 = ProductRow(pM1, 1, vRow0, vRow1, vRow2, vRow3);
    __m128 vOut2 = ProductRow(pM1, 2, vRow0, vRow1, vRow2, vRow3);
    __m128 vOut3 = ProductRow(pM1, 3, vRow0, vRow1, vRow2, vRow3);

    STORE4(pOut->m[0], vOut0);
    STORE4(pOut->m[1], vOut1);
    STORE4(pOut->m[2], vOut2);
    STORE4(pOut->m[3], vOut3);
    return pOut;
}

/* The same product with rows and columns exchanged, the form in which vertex shaders want it */
D3DXMATRIX *WINAPI NAME(D3DXMatrixMultiplyTranspose)(D3DXMATRIX *pOut, const D3DXMATRIX *pM1, const D3DXMATRIX *pM2)
{
    __m128 vRow0 = LOAD4(pM2->m[0]), vRow1 = LOAD4(pM2->m[1]), vRow2 = LOAD4(pM2->m[2]), vRow3 = LOAD4(pM2->m[3]);
    __m128 vOut0 = ProductRow(pM1, 0, vRow0, vRow1, vRow2, vRow3);
    __m128 vOut1 = ProductRow(pM1, 1, vRow0, vRow1, vRow2, vRow3);
    __m128 vOut2 = ProductRow(pM1, 2, vRow0, vRow1, vRow2, vRow3);
    __m128 vOut3 = ProductRow(pM1, 3, vRow0, vRow1, vRow2, vRow3);

    _MM_TRANSPOSE4_PS(vOut0, vOut1, vOut2, vOut3);
    STORE4(pOut->m[0], vOut0);
    STORE4(pOut->m[1], vOut1);
    STORE4(pOut->m[2], vOut2);
    STORE4(pOut->m[3], vOut3);
    return pOut;
}

#define LENGTH_SQ_ZERO 1.42108547e-14f      /* 2 to the power of -46: what is shorter than 2^-23 counts as zero */

/* Brings a vector to the length 1; a vector as good as zero becomes zero */
D3DXVECTOR3 *WINAPI NAME(D3DXVec3Normalize)(D3DXVECTOR3 *pOut, const D3DXVECTOR3 *pV)
{
    __m128 x = _mm_load_ss(&pV->x), y = _mm_load_ss(&pV->y), z = _mm_load_ss(&pV->z);
    __m128 vLengthSq = _mm_add_ss(_mm_add_ss(_mm_mul_ss(x, x), _mm_mul_ss(y, y)), _mm_mul_ss(z, z));
    __m128 vFactor;

    if (_mm_comigt_ss(_mm_set_ss(LENGTH_SQ_ZERO), vLengthSq)) {
        pOut->x = pOut->y = pOut->z = 0.0f;
        return pOut;
    }
    vFactor = ReciprocalSqrt(vLengthSq);
    _mm_store_ss(&pOut->x, _mm_mul_ss(vFactor, x));
    _mm_store_ss(&pOut->y, _mm_mul_ss(vFactor, y));
    _mm_store_ss(&pOut->z, _mm_mul_ss(vFactor, z));
    return pOut;
}

/* Brings the direction (a, b, c) of a plane to the length 1 and d with it; a plane without a direction becomes four zeros */
D3DXPLANE *WINAPI NAME(D3DXPlaneNormalize)(D3DXPLANE *pOut, const D3DXPLANE *pP)
{
    __m128 a = _mm_load_ss(&pP->a), b = _mm_load_ss(&pP->b), c = _mm_load_ss(&pP->c), d = _mm_load_ss(&pP->d);
    __m128 vLengthSq = _mm_add_ss(_mm_add_ss(_mm_mul_ss(a, a), _mm_mul_ss(b, b)), _mm_mul_ss(c, c));
    __m128 vFactor;

    if (_mm_comigt_ss(_mm_set_ss(LENGTH_SQ_ZERO), vLengthSq)) {
        pOut->a = pOut->b = pOut->c = pOut->d = 0.0f;
        return pOut;
    }
    vFactor = ReciprocalSqrt(vLengthSq);
    _mm_store_ss(&pOut->a, _mm_mul_ss(vFactor, a));
    _mm_store_ss(&pOut->b, _mm_mul_ss(vFactor, b));
    _mm_store_ss(&pOut->c, _mm_mul_ss(vFactor, c));
    _mm_store_ss(&pOut->d, _mm_mul_ss(vFactor, d));
    return pOut;
}

/* The inverse of a matrix by Cramer's rule: the matrix of the cofactors, divided by the determinant. Gives NULL and writes nothing, not even the determinant, if that is 0 or NaN. pDeterminant may be NULL.
 *
 * A cofactor is a sum of six products of three numbers. The matrix is taken in columns, so that the result comes out in rows. Each of the six blocks below multiplies two columns; vP holds these products in one order, vQ
 * in the other, and multiplied with a third column they give two of the six terms, one to be added and one to be taken off, for four cofactors at once. That is why columns 1 and 3 are loaded with their halves swapped. */
D3DXMATRIX *WINAPI NAME(D3DXMatrixInverse)(D3DXMATRIX *pOut, FLOAT *pDeterminant, const D3DXMATRIX *pM)
{
    __m128 vLow01 = _mm_movelh_ps(LOAD4(pM->m[0]), LOAD4(pM->m[1]));                /* _11 _12 _21 _22 */
    __m128 vLow23 = _mm_movelh_ps(LOAD4(pM->m[2]), LOAD4(pM->m[3]));                /* _31 _32 _41 _42 */
    __m128 vHigh01 = _mm_shuffle_ps(LOAD4(pM->m[0]), LOAD4(pM->m[1]), _MM_SHUFFLE(3, 2, 3, 2));
    __m128 vHigh23 = _mm_shuffle_ps(LOAD4(pM->m[2]), LOAD4(pM->m[3]), _MM_SHUFFLE(3, 2, 3, 2));
    __m128 vColumn0 = _mm_shuffle_ps(vLow01, vLow23, _MM_SHUFFLE(2, 0, 2, 0));
    __m128 vColumn1 = _mm_shuffle_ps(vLow23, vLow01, _MM_SHUFFLE(3, 1, 3, 1));      /* its halves swapped: _32 _42 _12 _22 */
    __m128 vColumn2 = _mm_shuffle_ps(vHigh01, vHigh23, _MM_SHUFFLE(2, 0, 2, 0));
    __m128 vColumn3 = _mm_shuffle_ps(vHigh23, vHigh01, _MM_SHUFFLE(3, 1, 3, 1));    /* the same */
    __m128 vOut0, vOut1, vOut2, vOut3, vP, vQ, vDeterminant, vFactor, r;

    vP = SWAP_PAIRS(_mm_mul_ps(vColumn3, vColumn2));
    vQ = SWAP_HALVES(vP);
    vOut0 = _mm_sub_ps(_mm_mul_ps(vColumn1, vQ), _mm_mul_ps(vColumn1, vP));
    vOut1 = SWAP_HALVES(_mm_sub_ps(_mm_mul_ps(vQ, vColumn0), _mm_mul_ps(vP, vColumn0)));

    vP = SWAP_PAIRS(_mm_mul_ps(vColumn1, vColumn2));
    vQ = SWAP_HALVES(vP);
    vOut0 = _mm_add_ps(_mm_mul_ps(vColumn3, vP), vOut0);
    vOut0 = _mm_sub_ps(vOut0, _mm_mul_ps(vColumn3, vQ));
    vOut3 = SWAP_HALVES(_mm_sub_ps(_mm_mul_ps(vQ, vColumn0), _mm_mul_ps(vP, vColumn0)));

    vP = SWAP_PAIRS(_mm_mul_ps(SWAP_HALVES(vColumn1), vColumn3));
    vQ = SWAP_HALVES(vP);
    vColumn2 = SWAP_HALVES(vColumn2);
    vOut0 = _mm_add_ps(_mm_mul_ps(vColumn2, vP), vOut0);
    vOut0 = _mm_sub_ps(vOut0, _mm_mul_ps(vColumn2, vQ));
    vOut2 = SWAP_HALVES(_mm_sub_ps(_mm_mul_ps(vQ, vColumn0), _mm_mul_ps(vP, vColumn0)));

    vP = SWAP_PAIRS(_mm_mul_ps(vColumn0, vColumn1));
    vQ = SWAP_HALVES(vP);
    vOut2 = _mm_add_ps(_mm_mul_ps(vColumn3, vP), vOut2);
    vOut2 = _mm_sub_ps(_mm_mul_ps(vColumn3, vQ), vOut2);
    vOut3 = _mm_sub_ps(_mm_mul_ps(vP, vColumn2), vOut3);
    vOut3 = _mm_sub_ps(vOut3, _mm_mul_ps(vColumn2, vQ));

    vP = SWAP_PAIRS(_mm_mul_ps(vColumn3, vColumn0));
    vQ = SWAP_HALVES(vP);
    vOut1 = _mm_sub_ps(vOut1, _mm_mul_ps(vP, vColumn2));
    vOut1 = _mm_add_ps(vOut1, _mm_mul_ps(vQ, vColumn2));
    vOut2 = _mm_add_ps(_mm_mul_ps(vColumn1, vP), vOut2);
    vOut2 = _mm_sub_ps(vOut2, _mm_mul_ps(vColumn1, vQ));

    vP = SWAP_PAIRS(_mm_mul_ps(vColumn0, vColumn2));
    vQ = SWAP_HALVES(vP);
    vOut1 = _mm_add_ps(vOut1, _mm_mul_ps(vColumn3, vP));
    vOut1 = _mm_sub_ps(vOut1, _mm_mul_ps(vColumn3, vQ));
    vOut3 = _mm_sub_ps(vOut3, _mm_mul_ps(vP, vColumn1));
    vOut3 = _mm_add_ps(_mm_mul_ps(vColumn1, vQ), vOut3);

    vDeterminant = _mm_mul_ps(vColumn0, vOut0);
    vDeterminant = _mm_add_ps(SWAP_HALVES(vDeterminant), vDeterminant);
    vDeterminant = _mm_add_ss(SWAP_PAIRS(vDeterminant), vDeterminant);
    if (_mm_comieq_ss(vDeterminant, _mm_setzero_ps()))
        return NULL;
    if (pDeterminant)
        _mm_store_ss(pDeterminant, vDeterminant);

    r = _mm_rcp_ss(vDeterminant);                                                   /* about 1 / determinant, and one step of Newton's method */
    vFactor = _mm_sub_ss(_mm_add_ss(r, r), _mm_mul_ss(vDeterminant, _mm_mul_ss(r, r)));
    vFactor = SPLAT(vFactor, 0);
    STORE4(pOut->m[0], _mm_mul_ps(vOut0, vFactor));
    STORE4(pOut->m[1], _mm_mul_ps(vOut1, vFactor));
    STORE4(pOut->m[2], _mm_mul_ps(vOut2, vFactor));
    STORE4(pOut->m[3], _mm_mul_ps(vFactor, vOut3));
    return pOut;
}

/* The product of three vectors of four that stands at right angles to all of them, but for the signs of its lanes 1 and 3. v1 is the first vector; the caller has multiplied the second, turned by one lane, with the third:
 * v0 with the third as it is, v2 with its halves swapped, v3 with the third turned back by one lane */
static __forceinline __m128 CrossOfThree(const __m128 &v1, const __m128 &v0, const __m128 &v2, const __m128 &v3)
{
    __m128 vA = ROTATE(v1);
    __m128 vB = ROTATE(vA);
    __m128 vSum = _mm_mul_ps(vA, _mm_sub_ps(ROTATE(v2), SWAP_HALVES(v0)));

    vSum = _mm_add_ps(vSum, _mm_mul_ps(_mm_sub_ps(SWAP_HALVES(v3), v3), vB));
    return _mm_add_ps(vSum, _mm_mul_ps(ROTATE(vB), _mm_sub_ps(v2, ROTATE(v0))));
}

/* The vector at right angles to three others */
D3DXVECTOR4 *WINAPI NAME(D3DXVec4Cross)(D3DXVECTOR4 *pOut, const D3DXVECTOR4 *pV1, const D3DXVECTOR4 *pV2, const D3DXVECTOR4 *pV3)
{
    SSE_CONST DWORD mask[4] = { 0, 0x80000000, 0, 0x80000000 };
    __m128 v1 = LOAD4(pV1), v2 = ROTATE(LOAD4(pV2)), v3 = LOAD4(pV3);
    __m128 vCross = CrossOfThree(v1, _mm_mul_ps(v2, v3), _mm_mul_ps(SWAP_HALVES(v3), v2), _mm_mul_ps(SWIZZLE(v3, 3, 0, 1, 2), v2));

    STORE4(pOut, _mm_xor_ps(vCross, M128(mask)));
    return pOut;
}

/* The determinant of a matrix: its first row times the product of the other three */
FLOAT WINAPI NAME(D3DXMatrixDeterminant)(const D3DXMATRIX *pM)
{
    __m128 v0 = LOAD4(pM->m[0]), v1 = LOAD4(pM->m[1]), v2 = ROTATE(LOAD4(pM->m[2])), v3 = LOAD4(pM->m[3]);
    __m128 vCross = CrossOfThree(v1, _mm_mul_ps(v3, v2), _mm_mul_ps(SWAP_HALVES(v3), v2), _mm_mul_ps(v2, SWIZZLE(v3, 3, 0, 1, 2)));
    FLOAT fDeterminant;

    vCross = _mm_mul_ps(vCross, v0);
    vCross = _mm_add_ps(vCross, _mm_movehl_ps(vCross, vCross));
    _mm_store_ss(&fDeterminant, _mm_sub_ss(vCross, SPLAT(vCross, 1)));              /* the signs that CrossOfThree leaves out */
    return fDeterminant;
}

/* The plane through three points. Its direction is (V1 - V2) x (V1 - V3), brought to the length 1; three points on a line give NaNs */
D3DXPLANE *WINAPI NAME(D3DXPlaneFromPoints)(D3DXPLANE *pOut, const D3DXVECTOR3 *pV1, const D3DXVECTOR3 *pV2, const D3DXVECTOR3 *pV3)
{
    SSE_CONST DWORD _NEG_[4] = { 0x80000000, 0x80000000, 0x80000000, 0x80000000 };
    __m128 v1 = LoadZ0XY(pV1);
    __m128 v13 = _mm_sub_ps(v1, LoadZ0XY(pV3));
    __m128 v12 = _mm_sub_ps(v1, LoadZ0XY(pV2));
    __m128 vNormal, vFactor, vDot;

    /* z x y 0 and y z x 0 of the two sides */
    vNormal = _mm_sub_ps(_mm_mul_ps(SWIZZLE(v13, 0, 2, 3, 1), SWIZZLE(v12, 3, 0, 2, 1)), _mm_mul_ps(SWIZZLE(v12, 0, 2, 3, 1), SWIZZLE(v13, 3, 0, 2, 1)));
    vFactor = ReciprocalSqrt(AddLanes(_mm_mul_ps(vNormal, vNormal)));
    vNormal = _mm_mul_ps(vNormal, SPLAT(vFactor, 0));

    vDot = _mm_mul_ps(SWIZZLE(v1, 2, 3, 0, 0), vNormal);
    vDot = _mm_add_ss(vDot, _mm_add_ss(SPLAT(vDot, 2), SPLAT(vDot, 1)));
    STORE4(pOut, vNormal);
    _mm_store_ss(&pOut->d, _mm_xor_ps(vDot, M128(_NEG_)));
    return pOut;
}

/* The matrix that throws a shadow onto a plane. pLight is where the light stands (w = 1) or from where it comes (w = 0). With P the plane at the length 1 and L the light: the identity times P.L, minus P times L. (The
 * return type is the library's: D3DMATRIX, not D3DXMATRIX) */
D3DMATRIX *WINAPI NAME(D3DXMatrixShadow)(D3DMATRIX *pOut, const D3DXVECTOR4 *pLight, const D3DXPLANE *pPlane)
{
    SSE_CONST DWORD x[4][4] = {                                                     /* the name is the library's */
        { 0x80000000, 0x80000000, 0x80000000, 0x80000000 }, { 0, 0xffffffff, 0, 0 }, { 0, 0, 0xffffffff, 0 }, { 0, 0, 0, 0xffffffff }
    };
    __m128 vPlane = LOAD4(pPlane);
    __m128 vLight = LOAD4(pLight);
    __m128 vLengthSq, vFactor, vDot, vMinus;

    /* in lane 0 the square of the length; the other lanes a^2 + c^2 */
    vLengthSq = _mm_and_ps(M128(_CLEAR_D_), vPlane);
    vLengthSq = _mm_mul_ps(vLengthSq, vLengthSq);
    vLengthSq = _mm_add_ps(vLengthSq, _mm_movehl_ps(_mm_setzero_ps(), vLengthSq));
    vLengthSq = _mm_add_ss(SWIZZLE(vLengthSq, 1, 0, 0, 0), vLengthSq);
    if (_mm_comieq_ss(vLengthSq, _mm_setzero_ps())) {
        vPlane = vLengthSq;                                                         /* a plane without a direction: these zeros take its place */
    } else {
        vFactor = ReciprocalSqrt(vLengthSq);
        vPlane = _mm_mul_ps(vPlane, SPLAT(vFactor, 0));
    }

    vMinus = _mm_xor_ps(M128(x[0]), vPlane);
    vDot = AddLanes(_mm_mul_ps(vPlane, vLight));
    vDot = SPLAT(vDot, 0);
    STORE4(pOut->m[0], _mm_add_ss(_mm_mul_ps(SPLAT(vMinus, 0), vLight), vDot));
    STORE4(pOut->m[1], _mm_add_ps(_mm_mul_ps(SPLAT(vMinus, 1), vLight), _mm_and_ps(M128(x[1]), vDot)));
    STORE4(pOut->m[2], _mm_add_ps(_mm_mul_ps(SPLAT(vMinus, 2), vLight), _mm_and_ps(M128(x[2]), vDot)));
    STORE4(pOut->m[3], _mm_add_ps(_mm_mul_ps(SPLAT(vMinus, 3), vLight), _mm_and_ps(M128(x[3]), vDot)));
    return pOut;
}

/* The matrix that mirrors in a plane. With P the plane at the length 1: the identity plus P times (-2a, -2b, -2c, 0). A plane without a direction gives NaNs */
D3DXMATRIX *WINAPI NAME(D3DXMatrixReflect)(D3DXMATRIX *pOut, const D3DXPLANE *pPlane)
{
    SSE_CONST float _MINUS_2_[4] = { -2.0f, -2.0f, -2.0f, 0.0f };
    SSE_CONST float _ONE_1_[4] = { 1.0f, 0.0f, 0.0f, 0.0f };
    SSE_CONST float _ONE_2_[4] = { 0.0f, 1.0f, 0.0f, 0.0f };
    SSE_CONST float _ONE_3_[4] = { 0.0f, 0.0f, 1.0f, 0.0f };
    SSE_CONST float _ONE_4_[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
    __m128 vPlane = LOAD4(pPlane);
    __m128 vSquares = _mm_and_ps(M128(_CLEAR_D_), vPlane);
    __m128 vFactor, vMinus;

    vSquares = _mm_mul_ps(vSquares, vSquares);
    vFactor = ReciprocalSqrt(AddLanes(vSquares));
    vPlane = _mm_mul_ps(vPlane, SPLAT(vFactor, 0));
    vMinus = _mm_mul_ps(M128(_MINUS_2_), vPlane);
    STORE4(pOut->m[0], _mm_add_ps(_mm_mul_ps(SPLAT(vPlane, 0), vMinus), M128(_ONE_1_)));
    STORE4(pOut->m[1], _mm_add_ps(_mm_mul_ps(vMinus, SPLAT(vPlane, 1)), M128(_ONE_2_)));
    STORE4(pOut->m[2], _mm_add_ps(_mm_mul_ps(SPLAT(vPlane, 2), vMinus), M128(_ONE_3_)));
    STORE4(pOut->m[3], _mm_add_ps(_mm_mul_ps(SPLAT(vPlane, 3), vMinus), M128(_ONE_4_)));
    return pOut;
}
