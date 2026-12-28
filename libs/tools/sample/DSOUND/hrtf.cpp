// DirectSound, hrtf.cpp: how loud a sound is for a listener, by the direction it comes from. Two functions so far.
#define DSBVOLUME_MAX 0
#define DSBVOLUME_MIN (-10000)
#define fabsf_(x) ((x) >= 0 ? (x) : -(x))

namespace DirectSound
{
    extern const float g_aflCosine[];       // ours: for each degree
    extern const float g_aflSine[];         // ours

    long __stdcall PowerToVolume(float x);  // to hundredths of a decibel

    // Cuts off what is behind the point. In assembly in the original too: the compiler has no such instruction without /arch:SSE.
    static __declspec(naked) long __stdcall FloatToLong(float x)
    {
        __asm {
            cvttss2si eax, dword ptr [esp + 4]
            ret 4
        }
    }

    class CFullHRTFSource {
    public:
        static void __stdcall GetCenterVolume(float flAzimuth, float flElevation, long *plFrontVolume, long *plRearVolume);
    };

    void CFullHRTFSource::GetCenterVolume(float flAzimuth, float flElevation, long *plFrontVolume, long *plRearVolume)
    {
        int nAzimuth = FloatToLong(fabsf_(flAzimuth));
        int nElevation = FloatToLong(fabsf_(flElevation));

        if (nAzimuth < 45 && nElevation < 45) {
            *plRearVolume = PowerToVolume(g_aflCosine[nAzimuth] * g_aflCosine[nElevation]);
            *plFrontVolume = PowerToVolume(1.0f - g_aflSine[nAzimuth] * g_aflSine[nElevation]);
        } else {
            *plFrontVolume = DSBVOLUME_MAX;
            *plRearVolume = DSBVOLUME_MIN;
        }
    }
}
