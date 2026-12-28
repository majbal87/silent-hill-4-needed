/* DirectSound, dsmath.cpp: two calculations of the namespace Math; the others stand in dsapi.h, CrossProduct in hrtf.cpp. 0x1b667b to 0x1b6721. */
#include "segments.h"
#include "dsapi.h"

using namespace DirectSound;

#define FLT_MAX 3.402823466e+38f

/* Makes a vector one unit long and returns how long it was. The zero vector stays as it is (0 is returned), and so does one with FLT_MAX in it, which
   stands for endlessly far away (FLT_MAX is returned). */
float Math::Normalize(D3DVECTOR *pv)
{
    float flLength;
    float flFactor;

    if(pv->x == 0.0f && pv->y == 0.0f && pv->z == 0.0f) {
        return 0.0f;
    }
    if(FLT_MAX == pv->x || FLT_MAX == pv->y || FLT_MAX == pv->z) {
        return FLT_MAX;
    }

    flLength = Magnitude(pv);
    flFactor = 1.0f / flLength;
    pv->x *= flFactor;
    pv->y *= flFactor;
    pv->z *= flFactor;
    return flLength;
}

/* Returns the pitch for a factor on the speed: 4096 times its logarithm to the base 2, rounded, so 4096 steps are an octave and 1.0 is 0. Most likely
   assembly in the original as well: the compiler has no word for fyl2x and stores a whole number through _ftol2. */
long Math::RatioToPitch(float flRatio)
{
    long lPitch;
    float flOctave = 4096.0f;

    __asm {
        fld flOctave
        fld flRatio
        fyl2x
        fistp lPitch
    }
    return lPitch;
}
