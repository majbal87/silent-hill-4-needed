// DirectSound, dsapi.cpp: three functions so far. Classes and names follow the reference (DSound/dsapi.h, mcpx.h), cut down to what is used; the offsets are the program's.
typedef unsigned long DWORD;
typedef long HRESULT;
typedef __int64 REFERENCE_TIME;
#define DS_OK 0
#define DSERR_GENERIC ((HRESULT)0x80004005)
#define DS3D_DEFERRED 1
#define DS3DPARAM_BUFFER_VELOCITY 0x20000

struct RTL_CRITICAL_SECTION;
extern "C" __declspec(dllimport) void __stdcall RtlLeaveCriticalSection(RTL_CRITICAL_SECTION *CriticalSection);
extern "C" {
unsigned char __stdcall DirectSoundEnterCriticalSection(void);
extern int g_fDirectSoundInitializeError;           // ours: if it is set, playing gives an error at once
extern int g_DirectSoundCriticalSection[];
}

namespace DirectSound
{
    struct DSMIXBINS;

    struct DS3DSOURCEPARAMS { DWORD dwParameterMask; char before[0x10]; float vVelocity_x, vVelocity_y, vVelocity_z; };

    class CDirectSoundVoiceSettings {
    public:
        char m_before[0xb4];
        DS3DSOURCEPARAMS *m_p3dParams;              // +b4
        void SetMixBinVolumes(const DSMIXBINS *pMixBins);
    };

    class CMcpxVoiceClient { public: HRESULT SetVolume(void); };
    class CMcpxBuffer { public: HRESULT Play(REFERENCE_TIME rtTimeStamp, DWORD dwFlags); };

    // Holds the lock of the whole library as long as it lives.
    class CAutoLock {
        int m_fLocked;
    public:
        CAutoLock() { m_fLocked = DirectSoundEnterCriticalSection(); }
        ~CAutoLock() { if (m_fLocked) RtlLeaveCriticalSection((RTL_CRITICAL_SECTION *)g_DirectSoundCriticalSection); }
    };

    class CDirectSoundVoice {
    public:
        int m_before[3];
        CMcpxVoiceClient *m_pVoice;                 // +c
        CDirectSoundVoiceSettings *m_pSettings;     // +10
        HRESULT __stdcall SetMixBinVolumes(const DSMIXBINS *pMixBins);
        HRESULT __stdcall SetVelocity(float x, float y, float z, DWORD dwApply);
        HRESULT __stdcall CommitDeferredSettings(void);
    };

    class CDirectSoundBuffer {
    public:
        char m_before[0x20];
        CMcpxBuffer *m_pBuffer;                     // +20
        HRESULT __stdcall PlayEx(REFERENCE_TIME rtTimeStamp, DWORD dwFlags);
    };

    HRESULT CDirectSoundVoice::SetMixBinVolumes(const DSMIXBINS *pMixBins)
    {
        m_pSettings->SetMixBinVolumes(pMixBins);
        return m_pVoice->SetVolume();
    }

    HRESULT CDirectSoundBuffer::PlayEx(REFERENCE_TIME rtTimeStamp, DWORD dwFlags)
    {
        CAutoLock AutoLock;

        if (g_fDirectSoundInitializeError)
            return DSERR_GENERIC;
        return m_pBuffer->Play(rtTimeStamp, dwFlags);
    }

    HRESULT CDirectSoundVoice::SetVelocity(float x, float y, float z, DWORD dwApply)
    {
        m_pSettings->m_p3dParams->vVelocity_x = x;
        m_pSettings->m_p3dParams->vVelocity_y = y;
        m_pSettings->m_p3dParams->vVelocity_z = z;
        m_pSettings->m_p3dParams->dwParameterMask |= DS3DPARAM_BUFFER_VELOCITY;
        if (!(dwApply & DS3D_DEFERRED))
            CommitDeferredSettings();
        return DS_OK;
    }
}
