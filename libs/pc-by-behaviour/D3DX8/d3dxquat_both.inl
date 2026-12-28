/* d3dxquat_both.inl: the quaternion functions that the program has twice, once from the SSE member and once from the SSE2 member, with the same instructions. d3dxquatsse.cpp and d3dxquatsse2.cpp include it and say with
 * NAME what the functions are called there. */

/* The quaternion of the rotation that a matrix does. The biggest of the four numbers is found from the diagonal and worked out first, so that nothing is divided by a small number; the other three follow from it.
 * Written for the x87, not for SSE, in the library too */
D3DXQUATERNION *WINAPI NAME(D3DXQuaternionRotationMatrix)(D3DXQUATERNION *pOut, const D3DXMATRIX *pM)
{
    static const int iNext[3] = { 1, 2, 0 };
    float fTrace = (pM->_11 + pM->_22) + pM->_33;                                   /* the parentheses keep our compiler from adding in another order */
    float s, fFactor;

    if (0.0f >= fTrace) {                                                           /* not if it is NaN */
        float fDiag[3];
        int i, j, k;

        fDiag[0] = pM->_11;
        fDiag[1] = pM->_22;
        fDiag[2] = pM->_33;
        i = fDiag[1] > fDiag[0] ? 1 : 0;
        i = fDiag[i] >= fDiag[2] ? i : 2;
        j = iNext[i];
        k = iNext[j];

        s = sqrtf(1.0f + fDiag[i] - fDiag[j] - fDiag[k]) * 0.5f;
        (*pOut)[i] = s;
        fFactor = 0.25f / s;
        (*pOut)[j] = (pM->m[i][j] + pM->m[j][i]) * fFactor;
        (*pOut)[k] = (pM->m[k][i] + pM->m[i][k]) * fFactor;
        pOut->w = (pM->m[j][k] - pM->m[k][j]) * fFactor;
    } else {
        s = sqrtf(fTrace + 1.0f) * 0.5f;
        pOut->w = s;
        fFactor = 0.25f / s;
        pOut->x = (pM->_23 - pM->_32) * fFactor;
        pOut->y = (pM->_31 - pM->_13) * fFactor;
        pOut->z = (pM->_12 - pM->_21) * fFactor;
    }
    return pOut;
}

/* The quaternion that rolls about z, then pitches about x, then yaws about y; angles in radians. With s and c for the sines and cosines of the half angles:
 *   x = cr sp cy + sr cp sy        y = cr cp sy - sr sp cy        z = sr cp cy - cr sp sy        w = cr cp cy + sr sp sy */
D3DXQUATERNION *WINAPI NAME(D3DXQuaternionRotationYawPitchRoll)(D3DXQUATERNION *pOut, FLOAT Yaw, FLOAT Pitch, FLOAT Roll)
{
    SSE_CONST DWORD _sign_mask_[4] = { 0, 0x80000000, 0x80000000, 0 };
    SSE_CONST float _m128_HALF_[4] = { 0.5f, 0.5f, 0.5f, 0.5f };
    __declspec(align(16)) float fHalf[4], fSin[4], fCos[4];
    __m128 vRoll, vPitchYaw, v1, v2;

    /* roll, pitch, yaw, 0 */
    _mm_store_ps(fHalf, _mm_mul_ps(_mm_movelh_ps(_mm_unpacklo_ps(_mm_load_ss(&Roll), _mm_load_ss(&Pitch)), _mm_load_ss(&Yaw)), M128(_m128_HALF_)));
    NAME(SinCos4)(fHalf, fSin, fCos);

    vRoll = _mm_shuffle_ps(M128(fSin), M128(fCos), _MM_SHUFFLE(0, 0, 0, 0));        /* sr, sr, cr, cr */
    vPitchYaw = _mm_shuffle_ps(M128(fSin), M128(fCos), _MM_SHUFFLE(2, 1, 2, 1));    /* sp, sy, cp, cy */

    v1 = _mm_mul_ps(SWIZZLE(vRoll, 2, 2, 0, 2), SWIZZLE(vPitchYaw, 3, 1, 3, 3));    /* cr cy, cr sy, sr cy, cr cy */
    v1 = _mm_mul_ps(v1, SWIZZLE(vPitchYaw, 0, 2, 2, 2));                            /*  * sp, cp, cp, cp */
    v2 = _mm_mul_ps(SWIZZLE(vRoll, 0, 0, 2, 0), SWIZZLE(vPitchYaw, 1, 3, 1, 1));    /* sr sy, sr cy, cr sy, sr sy */
    v2 = _mm_mul_ps(v2, SWIZZLE(vPitchYaw, 2, 0, 0, 0));                            /*  * cp, sp, sp, sp */
    STORE4(pOut, _mm_add_ps(v1, _mm_xor_ps(v2, M128(_sign_mask_))));
    return pOut;
}
