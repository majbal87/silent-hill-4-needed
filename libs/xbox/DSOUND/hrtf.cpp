/* DirectSound, hrtf.cpp: how a sound is heard, by the direction and the distance it comes from. 0x1b3f15 to 0x1b47a4.
   Ten small calculations, one after the other in the order in which CDirectSound3DCalculator (dsapi.cpp) needs them: direction and distance, the two
   angles, the angle to the sound's cone, the speed; then the volume by distance, the volume by the cone, the shares of front, rear and middle
   speakers, the pitch by the speed (Doppler), and the filters for the two ears. Nothing here keeps a state or knows the chip.
   They are called through a table of functions, CHrtfSource::m_Functions, which is empty until the program calls DirectSoundUseFullHRTF. The game
   does so directly after DirectSoundCreate; a voice in space before that would call a NULL pointer.
   Angles are in degrees: azimuth 0 in front, 90 right, -90 left, 180 behind; elevation 90 above, -90 below. Volumes are in hundredths of a decibel.
   Written from the program; at most GetCenterVolume and FloatToLong began from the reference's text (libs/README.md, "Where the text comes from"). */
#include "segments.h"
#include "dsapi.h"

#define fabsf_(x) ((x) >= 0 ? (x) : -(x))

extern "C" const DS3DLISTENER DirectSoundDefault3DListener;

namespace DirectSound
{
    #define HRTF_AZIMUTHS 61                // 0 to 180 degrees, 3 apart
    #define HRTF_ELEVATIONS 31              // -90 to 90 degrees, 6 apart
    extern const BYTE g_aabFilters[][32];                                       // ours: all filters of the ears
    extern const WORD g_aawFilterIndex[HRTF_AZIMUTHS][HRTF_ELEVATIONS];         // ours: the first of the two filters for a direction

    // Ours: the listener's right when the place is given from his own head. A piece of its own (selectany), as the ready-made values in globals.cpp
    // are: only so it can stand on 0x1bb79c, with the tables, which want places divisible by 8, directly behind it.
    extern const __declspec(selectany) D3DVECTOR g_vHeadRight = { 1.0f, 0.0f, 0.0f };

    // What GetCenterVolume multiplies: a value for the azimuth with one for the height, for each degree from 0 to 44. The numbers follow a rule,
    // rounded to six places; it gives all 90 of them. Names ours.
    // For the speakers at the sides: 2^(-1/2) * cos(2i degrees) squared
    extern const float g_aflSideFactors[45] = {
        0.707107f, 0.706246f, 0.703666f, 0.699381f, 0.693411f,
        0.685785f, 0.676540f, 0.665723f, 0.653384f, 0.639584f,
        0.624391f, 0.607878f, 0.590127f, 0.571223f, 0.551258f,
        0.530330f, 0.508541f, 0.485997f, 0.462807f, 0.439086f,
        0.414947f, 0.390510f, 0.365892f, 0.341215f, 0.316597f,
        0.292159f, 0.268021f, 0.244299f, 0.221110f, 0.198566f,
        0.176777f, 0.155849f, 0.135884f, 0.116980f, 0.099228f,
        0.082716f, 0.067523f, 0.053723f, 0.041384f, 0.030566f,
        0.021322f, 0.013696f, 0.007726f, 0.003441f, 0.000861f,
    };

    // For the speaker in the middle: 2^(-1/4) * cos(2i degrees)
    extern const float g_aflCenterFactors[45] = {
        0.840896f, 0.840384f, 0.838848f, 0.836290f, 0.832713f,
        0.828121f, 0.822521f, 0.815918f, 0.808322f, 0.799740f,
        0.790184f, 0.779666f, 0.768197f, 0.755793f, 0.742467f,
        0.728238f, 0.713121f, 0.697135f, 0.680300f, 0.662635f,
        0.644164f, 0.624908f, 0.604890f, 0.584136f, 0.562670f,
        0.540518f, 0.517708f, 0.494267f, 0.470223f, 0.445607f,
        0.420448f, 0.394777f, 0.368625f, 0.342023f, 0.315005f,
        0.287604f, 0.259851f, 0.231782f, 0.203431f, 0.174832f,
        0.146020f, 0.117030f, 0.087898f, 0.058658f, 0.029347f,
    };

    static const float g_flSpeedOfSound = 342.0f;                               // ours: meters in a second

    class CFullHRTFSource : public CHrtfSource {
    public:
        static void __stdcall GetNormPos(DWORD dwMode, const D3DVECTOR *pvListenerPosition, const D3DVECTOR *pvPosition, D3DVECTOR *pvNormPos, FLOAT *pflDistance);
        static void __stdcall GetDirection(DWORD dwMode, const D3DVECTOR *pvFront, const D3DVECTOR *pvTop, const D3DVECTOR *pvRight, const D3DVECTOR *pvNormPos, FLOAT flDistance, FLOAT *pflAzimuth, FLOAT *pflElevation);
        static void __stdcall GetConeAngle(const D3DVECTOR *pvConeOrientation, const D3DVECTOR *pvNormPos, FLOAT *pflConeAngle);
        static void __stdcall GetDopplerVelocity(DWORD dwMode, const D3DVECTOR *pvListenerVelocity, const D3DVECTOR *pvVelocity, const D3DVECTOR *pvNormPos, FLOAT *pflVelocity);
        static void __stdcall GetDistanceVolume(FLOAT flRolloffFactor, FLOAT flMinDistance, FLOAT flMaxDistance, const FLOAT *pflRolloffCurve, DWORD dwRolloffCurvePoints, FLOAT flDistance, BOOL fMuteAtMaxDistance, LONG *plVolume);
        static void __stdcall GetConeVolume(DWORD dwInsideConeAngle, DWORD dwOutsideConeAngle, LONG lConeOutsideVolume, FLOAT flConeAngle, LONG *plVolume);
        static void __stdcall GetFrontRearVolume(FLOAT flDistanceFactor, FLOAT flDistance, FLOAT flAzimuth, FLOAT flElevation, BOOL fSurround, LONG *plFrontVolume, LONG *plRearVolume);
        static void __stdcall GetCenterVolume(float flAzimuth, float flElevation, long *plSideVolume, long *plCenterVolume);
        static void __stdcall GetDopplerPitch(FLOAT flDistanceFactor, FLOAT flDopplerFactor, FLOAT flVelocity, LONG *plPitch);
        static void __stdcall GetFilterPair(FLOAT flAzimuth, FLOAT flElevation, BOOL fFrontOnly, HRTFFILTERPAIR *pFilterPair);
    };

    CHrtfSource::FUNCTIONS CHrtfSource::m_Functions;

    /* b x a, in this order: with the listener's front and top it gives his right. */
    void Math::CrossProduct(const D3DVECTOR *pa, const D3DVECTOR *pb, D3DVECTOR *pOut)
    {
        pOut->x = (pb->y * pa->z) - (pb->z * pa->y);
        pOut->y = (pb->z * pa->x) - (pb->x * pa->z);
        pOut->z = (pb->x * pa->y) - (pb->y * pa->x);
    }

    /* Where the sound lies, seen from the listener: the direction one unit long, and how far. With DS3DMODE_HEADRELATIVE the program has given the
       place from the listener already. */
    void CFullHRTFSource::GetNormPos(DWORD dwMode, const D3DVECTOR *pvListenerPosition, const D3DVECTOR *pvPosition, D3DVECTOR *pvNormPos, FLOAT *pflDistance)
    {
        pvNormPos->x = pvPosition->x;
        pvNormPos->y = pvPosition->y;
        pvNormPos->z = pvPosition->z;

        if(dwMode != DS3DMODE_HEADRELATIVE) {
            pvNormPos->x -= pvListenerPosition->x;
            pvNormPos->y -= pvListenerPosition->y;
            pvNormPos->z -= pvListenerPosition->z;
        }

        *pflDistance = Math::Normalize(pvNormPos);
    }

    /* Both angles in degrees: the azimuth from -180 to 180 with 0 in front, the elevation from -90 to 90. A sound at the listener's own place counts
       as in front. The angles are up to about 4 degrees off, because no arc tangent is calculated (see below). */
    void CFullHRTFSource::GetDirection(DWORD dwMode, const D3DVECTOR *pvFront, const D3DVECTOR *pvTop, const D3DVECTOR *pvRight, const D3DVECTOR *pvNormPos, FLOAT flDistance, FLOAT *pflAzimuth, FLOAT *pflElevation)
    {
        const D3DVECTOR *pvEarFront;
        const D3DVECTOR *pvEarTop;
        const D3DVECTOR *pvEarRight;
        D3DVECTOR v;
        FLOAT flAbs;
        FLOAT flLevel;

        if(dwMode != DS3DMODE_HEADRELATIVE) {
            pvEarFront = pvFront;
            pvEarTop = pvTop;
            pvEarRight = pvRight;
        } else {
            pvEarFront = &DirectSoundDefault3DListener.Params.vOrientFront;
            pvEarTop = &DirectSoundDefault3DListener.Params.vOrientTop;
            pvEarRight = &g_vHeadRight;
        }

        // how far in front, to the right and above
        v.z = (pvEarFront->x * pvNormPos->x) + (pvEarFront->y * pvNormPos->y) + (pvEarFront->z * pvNormPos->z);
        v.x = (pvEarRight->x * pvNormPos->x) + (pvEarRight->y * pvNormPos->y) + (pvEarRight->z * pvNormPos->z);

        // An eighth of a circle is taken as straight: the angle grows evenly with the smaller part over the larger one.
        if(flDistance != 0.0f) {
            v.y = (pvEarTop->x * pvNormPos->x) + (pvEarTop->y * pvNormPos->y) + (pvEarTop->z * pvNormPos->z);
            flAbs = (float)fabs(v.y);
            flLevel = (float)sqrt(v.x * v.x + v.z * v.z);
            if(flAbs < flLevel) {
                *pflElevation = flAbs / flLevel * 45.0f;
            } else {
                *pflElevation = 90.0f - flLevel / flAbs * 45.0f;
            }
            if(v.y < 0.0f) {
                *pflElevation = -*pflElevation;
            }
        } else {
            *pflElevation = 0.0f;
        }

        if(flDistance != 0.0f) {
            FLOAT flAbsFront = (float)fabs(v.z);
            FLOAT flAbsRight = (float)fabs(v.x);

            if(flAbsFront > flAbsRight) {
                *pflAzimuth = flAbsRight / flAbsFront * 45.0f;
            } else if(flAbsRight == 0.0f) {
                *pflAzimuth = 0.0f;
            } else {
                *pflAzimuth = 90.0f - flAbsFront / flAbsRight * 45.0f;
            }
        } else {
            *pflAzimuth = 0.0f;
        }
        // until here for the quarter in front and to the right; now behind and left
        if(v.z < 0.0f) {
            *pflAzimuth = 180.0f - *pflAzimuth;
        }
        if(v.x < 0.0f) {
            *pflAzimuth = -*pflAzimuth;
        }
    }

    /* How far the listener stands beside the direction in which the sound goes out, as the width of the cone that would just reach him: 0 if the
       sound faces him, 180 if he is beside it, 360 if it is turned away. So it can be compared with the program's cone angles. The same approximation
       as above. */
    void CFullHRTFSource::GetConeAngle(const D3DVECTOR *pvConeOrientation, const D3DVECTOR *pvNormPos, FLOAT *pflConeAngle)
    {
        D3DVECTOR v;
        FLOAT flDifference;
        FLOAT flSum;

        v.x = pvConeOrientation->x - pvNormPos->x;
        v.y = pvConeOrientation->y - pvNormPos->y;
        v.z = pvConeOrientation->z - pvNormPos->z;
        flDifference = Math::Magnitude(&v);

        v.x = pvConeOrientation->x + pvNormPos->x;
        v.y = pvConeOrientation->y + pvNormPos->y;
        v.z = pvConeOrientation->z + pvNormPos->z;
        flSum = Math::Magnitude(&v);

        if(flSum < flDifference) {
            *pflConeAngle = 4.0f * (flSum / flDifference * 45.0f);
        } else {
            *pflConeAngle = 4.0f * (90.0f - flDifference / flSum * 45.0f);
        }
    }

    /* How fast the two move apart, along the line between them. */
    void CFullHRTFSource::GetDopplerVelocity(DWORD dwMode, const D3DVECTOR *pvListenerVelocity, const D3DVECTOR *pvVelocity, const D3DVECTOR *pvNormPos, FLOAT *pflVelocity)
    {
        if(dwMode == DS3DMODE_HEADRELATIVE) {
            *pflVelocity = pvVelocity->x * pvNormPos->x + pvVelocity->y * pvNormPos->y + pvVelocity->z * pvNormPos->z;
        } else {
            *pflVelocity = (pvVelocity->x - pvListenerVelocity->x) * pvNormPos->x + (pvVelocity->y - pvListenerVelocity->y) * pvNormPos->y + (pvVelocity->z - pvListenerVelocity->z) * pvNormPos->z;
        }
    }

    /* Within the least distance a sound has its full volume. Beyond it, with a rolloff factor of 1, it loses half its amplitude each time the
       distance doubles, up to the greatest distance; from there on it stays as it is, or is silent if fMuteAtMaxDistance is set.
       A program can give a curve of its own: factors for places that lie evenly between the least and the greatest distance, the first at the least
       distance being 1. Nothing in this program does. */
    // flRest must be a variable of its own, set behind the two points. With flPlace made smaller in its place (flPlace -= ...) the compiler keeps
    // both points on the x87's stack; the program has them in memory.
    void CFullHRTFSource::GetDistanceVolume(FLOAT flRolloffFactor, FLOAT flMinDistance, FLOAT flMaxDistance, const FLOAT *pflRolloffCurve, DWORD dwRolloffCurvePoints, FLOAT flDistance, BOOL fMuteAtMaxDistance, LONG *plVolume)
    {
        if(flDistance > flMinDistance) {
            if(fMuteAtMaxDistance && flDistance >= flMaxDistance) {
                *plVolume = DSBVOLUME_MIN;
            } else {
                if(flDistance > flMaxDistance) {
                    flDistance = flMaxDistance;
                }
                if(pflRolloffCurve && dwRolloffCurvePoints) {
                    FLOAT aflCurve[2];                  // the two points of the curve between which the sound lies
                    FLOAT flPlace;                      // how far behind the least distance
                    FLOAT flStep;                       // from one point of the curve to the next
                    FLOAT flRest;                       // how far behind the first of the two points
                    DWORD dwIndex;

                    flPlace = flDistance - flMinDistance;
                    flStep = (flMaxDistance - flMinDistance) / dwRolloffCurvePoints;
                    dwIndex = (DWORD)(flPlace / flStep);
                    if(dwIndex >= dwRolloffCurvePoints) {
                        dwIndex = dwRolloffCurvePoints - 1;
                    }
                    if(!dwIndex) {
                        aflCurve[0] = 1.0f;
                        aflCurve[1] = pflRolloffCurve[0];
                        flRest = flPlace;
                    } else {
                        aflCurve[0] = pflRolloffCurve[dwIndex - 1];
                        aflCurve[1] = pflRolloffCurve[dwIndex];
                        flRest = flPlace - dwIndex * flStep;
                    }
                    *plVolume = Math::AmplitudeToVolume((aflCurve[1] - aflCurve[0]) * (flRest / flStep) + aflCurve[0]);
                } else {
                    *plVolume = Math::DistanceToVolume((flDistance / flMinDistance - 1.0f) * flRolloffFactor);
                }
            }
        } else {
            *plVolume = DSBVOLUME_MAX;
        }
    }

    /* Full volume within the inner cone, lConeOutsideVolume outside the outer one, and between them evenly from the one to the other. Two cones of the
       same width do not work so: then every degree outside counts lConeOutsideVolume once more. In this program both are always 360 degrees, so the
       volume is always full. */
    void CFullHRTFSource::GetConeVolume(DWORD dwInsideConeAngle, DWORD dwOutsideConeAngle, LONG lConeOutsideVolume, FLOAT flConeAngle, LONG *plVolume)
    {
        if(flConeAngle <= dwInsideConeAngle) {
            *plVolume = DSBVOLUME_MAX;
        } else if(dwInsideConeAngle < dwOutsideConeAngle && flConeAngle >= dwOutsideConeAngle) {
            *plVolume = lConeOutsideVolume;
        } else {
            *plVolume = Math::FloatToLong((flConeAngle - dwInsideConeAngle) * lConeOutsideVolume / (dwOutsideConeAngle - dwInsideConeAngle < 1 ? 1 : dwOutsideConeAngle - dwInsideConeAngle));
        }
    }

    /* How a sound is shared out between the front and the rear speakers. flRear is the rear's part of the power: 0 up to 45 degrees from the front, 1
       from 135 degrees on, evenly between; a half if the sound is straight above or below. Near the head (less than half a meter) front and rear come
       closer to each other. That does not begin smoothly: just within half a meter a sound from behind drops from 1 to 0.625. Without speakers behind
       the listener everything goes to the front. */
    void CFullHRTFSource::GetFrontRearVolume(FLOAT flDistanceFactor, FLOAT flDistance, FLOAT flAzimuth, FLOAT flElevation, BOOL fSurround, LONG *plFrontVolume, LONG *plRearVolume)
    {
        if(fSurround) {
            FLOAT flRear;

            flDistance *= flDistanceFactor;
            flElevation = (float)fabs(flElevation);
            flAzimuth = (float)fabs(flAzimuth);

            flRear = ((flAzimuth * (1.0f / 90.0f) - 1.0f) * (1.0f - flElevation * (1.0f / 90.0f)) + 1.0f) * 0.5f;
            flRear = flRear * 2.0f - 0.5f;
            if(flRear > 1.0f) {
                flRear = 1.0f;
            } else if(flRear < 0.0f) {
                flRear = 0.0f;
            }
            if(flDistance < 0.5f) {
                flRear = ((flRear - 0.5f) * flDistance + 1.0f) * 0.5f;
            }
            *plFrontVolume = Math::PowerToVolume(1.0f - flRear);
            *plRearVolume = Math::PowerToVolume(flRear);
        } else {
            *plFrontVolume = DSBVOLUME_MAX;
            *plRearVolume = DSBVOLUME_MIN;
        }
    }

    /* The speaker in the middle takes a part of what comes from within 45 degrees of the front: straight ahead it gets 0.71 of the amplitude, and the
       two at the sides keep a half. */
    void CFullHRTFSource::GetCenterVolume(float flAzimuth, float flElevation, long *plSideVolume, long *plCenterVolume)
    {
        int nAzimuth = Math::FloatToLong(fabsf_(flAzimuth));
        int nElevation = Math::FloatToLong(fabsf_(flElevation));

        if (nAzimuth < 45 && nElevation < 45) {
            *plCenterVolume = Math::AmplitudeToVolume(g_aflCenterFactors[nAzimuth] * g_aflCenterFactors[nElevation]);
            *plSideVolume = Math::AmplitudeToVolume(1.0f - g_aflSideFactors[nAzimuth] * g_aflSideFactors[nElevation]);
        } else {
            *plSideVolume = DSBVOLUME_MAX;
            *plCenterVolume = DSBVOLUME_MIN;
        }
    }

    /* flVelocity above 0: they move apart, and the pitch falls. At the speed of sound it is as low as it can be; towards each other it rises by one
       octave at most. */
    void CFullHRTFSource::GetDopplerPitch(FLOAT flDistanceFactor, FLOAT flDopplerFactor, FLOAT flVelocity, LONG *plPitch)
    {
        FLOAT v = flDistanceFactor * flDopplerFactor * flVelocity;

        if(v == 0.0f) {
            *plPitch = 0;
        } else if(v >= g_flSpeedOfSound) {
            *plPitch = -32767;
        } else if(v <= -g_flSpeedOfSound) {
            *plPitch = 4096;
        } else {
            *plPitch = Math::RatioToPitch(1.0f - v * (1.0f / g_flSpeedOfSound));
        }
    }

    /* Picks the filters that were measured nearest to the direction. The nearer to straight above or below, the wider the azimuths lie apart for
       which there are filters. fFrontOnly: there are speakers behind the listener, which do the "behind" by themselves, so the filters for the
       mirrored direction in front are taken. */
    void CFullHRTFSource::GetFilterPair(FLOAT flAzimuth, FLOAT flElevation, BOOL fFrontOnly, HRTFFILTERPAIR *pFilterPair)
    {
        int nElevation;
        int nAbsElevation;
        int nAzimuth;
        FLOAT flAbs;
        DWORD dwAzimuth;
        DWORD dwElevation;
        DWORD dwFilter;

        if(flElevation >= 0.0f) {
            nElevation = Math::FloatToLong(flElevation + 3.0f) / 6 * 6;
        } else {
            nElevation = Math::FloatToLong(flElevation - 3.0f) / 6 * 6;
        }
        nAbsElevation = abs(nElevation);
        flAbs = (float)fabs(flAzimuth);
        if(nAbsElevation == 90) {
            nAzimuth = 0;
        } else if(nAbsElevation > 60) {
            nAzimuth = Math::FloatToLong(flAbs + 6.0f) / 12 * 12;
        } else if(nAbsElevation > 30) {
            nAzimuth = Math::FloatToLong(flAbs + 3.0f) / 6 * 6;
        } else {
            nAzimuth = Math::FloatToLong(flAbs + 1.5f) / 3 * 3;
        }
        if(fFrontOnly && nAzimuth > 90) {
            nAzimuth = 180 - nAzimuth;
        }

        dwAzimuth = nAzimuth / 3;
        dwElevation = (nElevation + 90) / 6;
        if(dwAzimuth >= HRTF_AZIMUTHS) {
            dwAzimuth = 0;
        }
        if(dwElevation >= HRTF_ELEVATIONS) {
            dwElevation = 0;
        }

        // The filters are for sounds from the right, the far ear's first. From the left the ears change places.
        dwFilter = g_aawFilterIndex[dwAzimuth][dwElevation];
        if(flAzimuth >= 0.0f) {
            pFilterPair->pLeft = g_aabFilters[dwFilter];
            pFilterPair->pRight = g_aabFilters[dwFilter + 1];
        } else {
            pFilterPair->pRight = g_aabFilters[dwFilter];
            pFilterPair->pLeft = g_aabFilters[dwFilter + 1];
        }
    }

    /* Fills the table of functions. Most likely the library has other sets to choose from, since this one is called "full"; only this one is in the
       program. */
    void CHrtfSource::SetFullHRTF5Channel(void)
    {
        m_Functions.pfnGetNormPos = CFullHRTFSource::GetNormPos;
        m_Functions.pfnGetDirection = CFullHRTFSource::GetDirection;
        m_Functions.pfnGetConeAngle = CFullHRTFSource::GetConeAngle;
        m_Functions.pfnGetDopplerVelocity = CFullHRTFSource::GetDopplerVelocity;
        m_Functions.pfnGetDistanceVolume = CFullHRTFSource::GetDistanceVolume;
        m_Functions.pfnGetConeVolume = CFullHRTFSource::GetConeVolume;
        m_Functions.pfnGetFrontRearVolume = CFullHRTFSource::GetFrontRearVolume;
        m_Functions.pfnGetCenterVolume = CFullHRTFSource::GetCenterVolume;
        m_Functions.pfnGetDopplerPitch = CFullHRTFSource::GetDopplerPitch;
        m_Functions.pfnGetFilterPair = CFullHRTFSource::GetFilterPair;
        m_Functions.dwOptions = HRTFOPTION_SURROUND | HRTFOPTION_CENTER;
    }
}
