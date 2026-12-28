/* DirectSound, dsapi.cpp: the device, the buffers and the streams, as a program sees them. The whole file of the original, 0x1b0bc0 to 0x1b3c76.
   There is one device for the whole program, CDirectSound::m_pDirectSound; whoever asks for one gets it, and every buffer and stream holds it too.
   Nearly every call goes the same way: the plain function of the interface, the method of the class, which takes the lock, then a change in the
   settings object, then the voice on the chip (mcpbuf.cpp, mcpstrm.cpp), which reads the settings.
   Calls with the parameter dwApply can wait: DS3D_DEFERRED only marks what has changed, and IDirectSound_CommitDeferredSettings calculates for the
   listener and all voices in space at once. The calculation stands at the end of this file.
   The parameters of the program are hardly checked: the play and the loop region, the kind of a pause, and whether a stream has room for a packet.
   Text of the reference (Jet2Decomp, DSound/dsapi.cpp, version 4134) where it still fits, changed or written anew where our version (5849) differs.
   The streams, PlayEx, Pause, SynchPlayback, XAudioDownloadEffectsImage and CDirectSound3DCalculator are not in the reference. */
#include "segments.h"
#include "dsapi.h"

extern "C" {
DWORD __stdcall GetLastError(void);
HANDLE __stdcall CreateFileA(LPCSTR lpFileName, DWORD dwDesiredAccess, DWORD dwShareMode, LPVOID lpSecurityAttributes, DWORD dwCreationDisposition, DWORD dwFlagsAndAttributes, HANDLE hTemplateFile);
DWORD __stdcall GetFileSize(HANDLE hFile, LPDWORD lpFileSizeHigh);
BOOL __stdcall ReadFile(HANDLE hFile, LPVOID lpBuffer, DWORD nNumberOfBytesToRead, LPDWORD lpNumberOfBytesRead, LPVOID lpOverlapped);
BOOL __stdcall CloseHandle(HANDLE hObject);
HANDLE __stdcall XGetSectionHandleA(LPCSTR pSectionName);
LPVOID __stdcall XLoadSectionByHandle(HANDLE hSection);
BOOL __stdcall XFreeSectionByHandle(HANDLE hSection);
DWORD __stdcall XGetSectionSize(HANDLE hSection);
DWORD __stdcall XGetAudioFlags(void);

extern const DSMIXBINS DirectSoundDefaultMixBins_Stereo;
extern const DSMIXBINS DirectSoundDefaultMixBins_4Channel;
extern const DSMIXBINS DirectSoundDefaultMixBins_6Channel;
extern const DSMIXBINS DirectSoundDefaultMixBins_3D;
extern const DS3DLISTENER DirectSoundDefault3DListener;
extern const DSI3DL2LISTENER DirectSoundI3DL2ListenerPreset_Default;
extern const DS3DBUFFER DirectSoundDefault3DBuffer;
extern const DSI3DL2BUFFER DirectSoundDefaultI3DL2Buffer;
}
#define INVALID_HANDLE_VALUE ((HANDLE)-1)
#define GENERIC_READ 0x80000000
#define FILE_SHARE_READ 1
#define OPEN_EXISTING 3
#define HRESULT_FROM_WIN32(x) ((HRESULT)(x) <= 0 ? (HRESULT)(x) : (HRESULT)(((x) & 0xffff) | 0x80070000))

/* the first for each output of the chip, the others for the voices, in hundredths of a decibel: a plain voice is 6 decibels quieter than asked for */
#define DSHEADROOM_DEFAULT 1
#define DSBHEADROOM_DEFAULT_2D 600
#define DSBHEADROOM_DEFAULT_3D 0
#define DSBHEADROOM_DEFAULT_SUBMIX 0
#define SILENCE_BYTES 64                        /* one frame of the chip: 32 samples of 16 bits */
#define MCPX_BASEFREQ 48000
#define MCPX_ONEOVERBASEFREQ (1.0f / 48000.0f)

using namespace DirectSound;


CDirectSound *CDirectSound::m_pDirectSound;

HRESULT DirectSoundCreateInternal(CDirectSound **ppDirectSound);

/* ---------------------------------------------------------------- the interface as plain functions: each only calls the method of the same name */
extern "C" ULONG __stdcall IDirectSound_Release(LPDIRECTSOUND pDirectSound)
{
    return ((CDirectSound *)pDirectSound)->Release();
}

extern "C" HRESULT __stdcall IDirectSound_SetDopplerFactor(LPDIRECTSOUND pDirectSound, FLOAT flDopplerFactor, DWORD dwApply)
{
    return ((CDirectSound *)pDirectSound)->SetDopplerFactor(flDopplerFactor, dwApply);
}

extern "C" HRESULT __stdcall IDirectSound_SetOrientation(LPDIRECTSOUND pDirectSound, FLOAT xFront, FLOAT yFront, FLOAT zFront, FLOAT xTop, FLOAT yTop, FLOAT zTop, DWORD dwApply)
{
    return ((CDirectSound *)pDirectSound)->SetOrientation(xFront, yFront, zFront, xTop, yTop, zTop, dwApply);
}

extern "C" HRESULT __stdcall IDirectSound_SetPosition(LPDIRECTSOUND pDirectSound, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply)
{
    return ((CDirectSound *)pDirectSound)->SetPosition(x, y, z, dwApply);
}

extern "C" HRESULT __stdcall IDirectSound_SetRolloffFactor(LPDIRECTSOUND pDirectSound, FLOAT flRolloffFactor, DWORD dwApply)
{
    return ((CDirectSound *)pDirectSound)->SetRolloffFactor(flRolloffFactor, dwApply);
}

extern "C" HRESULT __stdcall IDirectSound_SetVelocity(LPDIRECTSOUND pDirectSound, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply)
{
    return ((CDirectSound *)pDirectSound)->SetVelocity(x, y, z, dwApply);
}

extern "C" HRESULT __stdcall IDirectSound_CommitDeferredSettings(LPDIRECTSOUND pDirectSound)
{
    return ((CDirectSound *)pDirectSound)->CommitDeferredSettings();
}

extern "C" HRESULT __stdcall IDirectSound_SetI3DL2Listener(LPDIRECTSOUND pDirectSound, LPCDSI3DL2LISTENER pds3dl, DWORD dwApply)
{
    return ((CDirectSound *)pDirectSound)->SetI3DL2Listener(pds3dl, dwApply);
}

extern "C" HRESULT __stdcall IDirectSound_SynchPlayback(LPDIRECTSOUND pDirectSound)
{
    return ((CDirectSound *)pDirectSound)->SynchPlayback();
}

extern "C" ULONG __stdcall IDirectSoundBuffer_Release(LPDIRECTSOUNDBUFFER pBuffer)
{
    return ((CDirectSoundBuffer *)pBuffer)->Release();
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetFormat(LPDIRECTSOUNDBUFFER pBuffer, LPCWAVEFORMATEX pwfxFormat)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetFormat(pwfxFormat);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetVolume(LPDIRECTSOUNDBUFFER pBuffer, LONG lVolume)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetVolume(lVolume);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetMixBins(LPDIRECTSOUNDBUFFER pBuffer, LPCDSMIXBINS pMixBins)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetMixBins(pMixBins);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetMixBinVolumes(LPDIRECTSOUNDBUFFER pBuffer, LPCDSMIXBINS pMixBins)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetMixBinVolumes(pMixBins);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetMaxDistance(LPDIRECTSOUNDBUFFER pBuffer, FLOAT flMaxDistance, DWORD dwApply)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetMaxDistance(flMaxDistance, dwApply);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetMinDistance(LPDIRECTSOUNDBUFFER pBuffer, FLOAT flMinDistance, DWORD dwApply)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetMinDistance(flMinDistance, dwApply);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetPosition(LPDIRECTSOUNDBUFFER pBuffer, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetPosition(x, y, z, dwApply);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetVelocity(LPDIRECTSOUNDBUFFER pBuffer, FLOAT x, FLOAT y, FLOAT z, DWORD dwApply)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetVelocity(x, y, z, dwApply);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetDopplerFactor(LPDIRECTSOUNDBUFFER pBuffer, FLOAT flDopplerFactor, DWORD dwApply)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetDopplerFactor(flDopplerFactor, dwApply);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetRolloffFactor(LPDIRECTSOUNDBUFFER pBuffer, FLOAT flRolloffFactor, DWORD dwApply)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetRolloffFactor(flRolloffFactor, dwApply);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_Play(LPDIRECTSOUNDBUFFER pBuffer, DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags)
{
    return ((CDirectSoundBuffer *)pBuffer)->Play(dwReserved1, dwReserved2, dwFlags);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_PlayEx(LPDIRECTSOUNDBUFFER pBuffer, REFERENCE_TIME rtTimeStamp, DWORD dwFlags)
{
    return ((CDirectSoundBuffer *)pBuffer)->PlayEx(rtTimeStamp, dwFlags);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_Stop(LPDIRECTSOUNDBUFFER pBuffer)
{
    return ((CDirectSoundBuffer *)pBuffer)->Stop();
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_Pause(LPDIRECTSOUNDBUFFER pBuffer, DWORD dwPause)
{
    return ((CDirectSoundBuffer *)pBuffer)->Pause(dwPause);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetPlayRegion(LPDIRECTSOUNDBUFFER pBuffer, DWORD dwPlayStart, DWORD dwPlayLength)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetPlayRegion(dwPlayStart, dwPlayLength);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetLoopRegion(LPDIRECTSOUNDBUFFER pBuffer, DWORD dwLoopStart, DWORD dwLoopLength)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetLoopRegion(dwLoopStart, dwLoopLength);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_GetStatus(LPDIRECTSOUNDBUFFER pBuffer, LPDWORD pdwStatus)
{
    return ((CDirectSoundBuffer *)pBuffer)->GetStatus(pdwStatus);
}

extern "C" HRESULT __stdcall IDirectSoundBuffer_SetBufferData(LPDIRECTSOUNDBUFFER pBuffer, LPVOID pvBufferData, DWORD dwBufferBytes)
{
    return ((CDirectSoundBuffer *)pBuffer)->SetBufferData(pvBufferData, dwBufferBytes);
}

extern "C" HRESULT __stdcall IDirectSoundStream_SetVolume(LPDIRECTSOUNDSTREAM pStream, LONG lVolume)
{
    return ((CDirectSoundStream *)pStream)->SetVolume(lVolume);
}

extern "C" HRESULT __stdcall IDirectSoundStream_SetMixBinVolumes(LPDIRECTSOUNDSTREAM pStream, LPCDSMIXBINS pMixBins)
{
    return ((CDirectSoundStream *)pStream)->SetMixBinVolumes(pMixBins);
}

extern "C" HRESULT __stdcall IDirectSoundStream_Pause(LPDIRECTSOUNDSTREAM pStream, DWORD dwPause)
{
    return ((CDirectSoundStream *)pStream)->Pause(dwPause);
}

extern "C" HRESULT __stdcall IDirectSoundStream_FlushEx(LPDIRECTSOUNDSTREAM pStream, REFERENCE_TIME rtTimeStamp, DWORD dwFlags)
{
    return ((CDirectSoundStream *)pStream)->FlushEx(rtTimeStamp, dwFlags);
}

// Chooses the way in which sounds in space are calculated; without this call there is none (hrtf.cpp). Whether one was chosen already is not checked.
extern "C" void __stdcall DirectSoundUseFullHRTF(void)
{
    AutoLock();

    CHrtfSource::SetFullHRTF5Channel();
}

// Returns the one device with a reference for the caller, and makes it if there is none yet. The caller holds the lock.
HRESULT DirectSoundCreateInternal(CDirectSound **ppDirectSound)
{
    CDirectSound *pDirectSound = NULL;
    HRESULT hr = DS_OK;

    if(CDirectSound::m_pDirectSound) {
        *ppDirectSound = ADDREF(CDirectSound::m_pDirectSound);
    } else {
        hr = HRFROMP(pDirectSound = NEW(CDirectSound));
        if(SUCCEEDED(hr)) {
            hr = pDirectSound->Initialize();
        }
        if(SUCCEEDED(hr)) {
            *ppDirectSound = pDirectSound;
        } else {
            RELEASE(pDirectSound);
        }
    }
    return hr;
}

// pguidDeviceId and pUnkOuter are there only because the PC's function has them; nothing reads them.
extern "C" HRESULT __stdcall DirectSoundCreate(LPVOID pguidDeviceId, LPDIRECTSOUND *ppDirectSound, LPUNKNOWN pUnkOuter)
{
    CDirectSound *pDirectSound;
    HRESULT hr;

    AutoLock();

    hr = DirectSoundCreateInternal(&pDirectSound);
    if(SUCCEEDED(hr)) {
        *ppDirectSound = pDirectSound;
    }
    return hr;
}

// These two work without a device of the caller's own: the buffer or the stream keeps the device alive.
extern "C" HRESULT __stdcall DirectSoundCreateBuffer(LPCDSBUFFERDESC pdsbd, LPDIRECTSOUNDBUFFER *ppBuffer)
{
    CDirectSound *pDirectSound = NULL;
    HRESULT hr;

    AutoLock();

    hr = DirectSoundCreateInternal(&pDirectSound);
    if(SUCCEEDED(hr)) {
        hr = pDirectSound->CreateSoundBuffer(pdsbd, ppBuffer, NULL);
    }
    RELEASE(pDirectSound);
    return hr;
}

extern "C" HRESULT __stdcall DirectSoundCreateStream(LPCDSSTREAMDESC pdssd, LPDIRECTSOUNDSTREAM *ppStream)
{
    CDirectSound *pDirectSound = NULL;
    HRESULT hr;

    AutoLock();

    hr = DirectSoundCreateInternal(&pDirectSound);
    if(SUCCEEDED(hr)) {
        hr = pDirectSound->CreateSoundStream(pdssd, ppStream, NULL);
    }
    RELEASE(pDirectSound);
    return hr;
}

// The program must call this again and again: it does the work that must not run in an interrupt. Among other things it gives the played packets of the
// streams back.
extern "C" void __stdcall DirectSoundDoWork(void)
{
    AutoLock();

    if(CDirectSound::m_pDirectSound) {
        CDirectSound::m_pDirectSound->DoWork();
    }
}

// The pitch at which a sound of this many samples a second has its right speed: 4096 steps for an octave, 0 for 48000 Hz.
extern "C" LONG __stdcall XAudioCalculatePitch(DWORD dwFrequency)
{
    LONG lPitch;

    AutoFpState();

    if(MCPX_BASEFREQ == dwFrequency) {
        lPitch = 0;
    } else {
        lPitch = Math::RatioToPitch((FLOAT)dwFrequency * MCPX_ONEOVERBASEFREQ);
    }
    return lPitch;
}

extern "C" void __stdcall XAudioCreatePcmFormat(WORD nChannels, DWORD nSamplesPerSec, WORD wBitsPerSample, LPWAVEFORMATEX pwfxFormat)
{
    WaveFormat::CreatePcmFormat(nChannels, nSamplesPerSec, wBitsPerSample, pwfxFormat);
}

// Loads the effects image, the programs for the chip's signal processor, from a file or from a section of the game's own program and hands it to the
// chip. pImageLoc: which of its effects are the reverb and the crosstalk filter. The device must exist, else DSERR_INVALIDCALL. The file is freed
// again in the end: the chip has a copy.
extern "C" HRESULT __stdcall XAudioDownloadEffectsImage(LPCSTR pszImageName, LPCDSEFFECTIMAGELOC pImageLoc, DWORD dwFlags, LPDSEFFECTIMAGEDESC *ppImageDesc)
{
    HANDLE hFile = NULL;
    LPVOID pvImageBuffer = NULL;
    HRESULT hr = DS_OK;
    DWORD dwImageSize;

    AutoLock();

    if(!CDirectSound::m_pDirectSound) {
        hr = DSERR_INVALIDCALL;
    }
    if(SUCCEEDED(hr)) {
        if(dwFlags & XAUDIO_DOWNLOADFX_XBESECTION) {
            if(INVALID_HANDLE_VALUE == (hFile = XGetSectionHandleA(pszImageName))) {
                hr = HRESULT_FROM_WIN32(GetLastError());
            }
            if(SUCCEEDED(hr)) {
                if(!(dwImageSize = XGetSectionSize(hFile))) {
                    hr = HRESULT_FROM_WIN32(GetLastError());
                }
            }
            if(SUCCEEDED(hr)) {
                if(!(pvImageBuffer = XLoadSectionByHandle(hFile))) {
                    hr = HRESULT_FROM_WIN32(GetLastError());
                }
            }
        } else {
            if(INVALID_HANDLE_VALUE == (hFile = CreateFileA(pszImageName, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL))) {
                hr = HRESULT_FROM_WIN32(GetLastError());
            }
            if(SUCCEEDED(hr)) {
                if(!(dwImageSize = GetFileSize(hFile, NULL))) {
                    hr = HRESULT_FROM_WIN32(GetLastError());
                }
            }
            if(SUCCEEDED(hr)) {
                hr = HRFROMP(pvImageBuffer = MEMALLOC_NOINIT(BYTE, dwImageSize));
            }
            if(SUCCEEDED(hr)) {
                if(!ReadFile(hFile, pvImageBuffer, dwImageSize, &dwImageSize, NULL)) {
                    hr = HRESULT_FROM_WIN32(GetLastError());
                }
            }
        }
    }
    if(SUCCEEDED(hr)) {
        hr = CDirectSound::m_pDirectSound->DownloadEffectsImage(pvImageBuffer, dwImageSize, pImageLoc, ppImageDesc);
    }

    if(dwFlags & XAUDIO_DOWNLOADFX_XBESECTION) {
        if(hFile && (INVALID_HANDLE_VALUE != hFile)) {
            XFreeSectionByHandle(hFile);
        }
    } else {
        MEMFREE(pvImageBuffer);
        if(hFile && (INVALID_HANDLE_VALUE != hFile)) {
            CloseHandle(hFile);
        }
    }
    return hr;
}

/* ---------------------------------------------------------------- CDirectSoundSettings */
// The listener as it is in the beginning, with everything marked as changed (twice, as the program does it), and the speakers from the console's
// settings.
CDirectSoundSettings::CDirectSoundSettings(void)
{
    DWORD i;

    m_3dParams.HrtfParams.Params = DirectSoundDefault3DListener.Params;
    m_3dParams.HrtfParams.dwParameterMask = DS3DCHANGE_LISTENER_ALL;
    m_3dParams.I3dl2Params.dwParameterMask = I3DL2CHANGE_LISTENER_ALL;
    m_3dParams.I3dl2Params.Params = DirectSoundI3DL2ListenerPreset_Default;
    m_3dParams.HrtfParams.dwParameterMask = DS3DCHANGE_LISTENER_ALL;
    m_3dParams.I3dl2Params.dwParameterMask = I3DL2CHANGE_LISTENER_ALL;

    if(DSSPEAKER_IS_VALID(g_dwDirectSoundOverrideSpeakerConfig)) {
        g_dwDirectSoundSpeakerConfig = g_dwDirectSoundOverrideSpeakerConfig;
    } else {
        g_dwDirectSoundSpeakerConfig = XGetAudioFlags();
    }

    for(i = 0; i < DSMIXBIN_SUBMIX; i++) {
        m_abMixBinHeadroom[i] = DSHEADROOM_DEFAULT;
    }
    m_abMixBinHeadroom[DSMIXBIN_SUBMIX] = 0;

    SetEffectImageLocations(NULL);
}

// NULL: both become DSFX_IMAGELOC_UNUSED.
void CDirectSoundSettings::SetEffectImageLocations(LPCDSEFFECTIMAGELOC pImageLoc)
{
    if(pImageLoc) {
        m_EffectLocations = *pImageLoc;
    } else {
        memset(&m_EffectLocations, 0xff, sizeof(m_EffectLocations));
    }
}

/* ---------------------------------------------------------------- CDirectSound, the device */
// Two references: one for the program, one of the library itself, which Release gives back when it takes the device down.
CDirectSound::CDirectSound(void)
    : CRefCount(2)
{
    m_pDirectSound = this;

    InitializeListHead(&m_lst3dVoices);
}

CDirectSound::~CDirectSound(void)
{
    m_pDirectSound = NULL;

    RELEASE(m_pDevice);
    RELEASE(m_pSettings);
}

DWORD CDirectSound::AddRef(void)
{
    ENTER_EXTERNAL_METHOD();

    return CRefCount::AddRef();
}

// When only the library itself still holds the device (its own reference and one of each silent voice), it takes everything down: stops the silent
// voices, waits until the chip has let go of them, and gives its own reference back. A program that still has a buffer still has the device too.
DWORD CDirectSound::Release(void)
{
    DWORD dwRefCount;
    DWORD dwStatus;
    HRESULT hr;
    DWORD i;

    ENTER_EXTERNAL_METHOD();

    if((dwRefCount = CRefCount::Release()) == NUMELMS(m_apKeepAliveBuffers) + 1) {
        for(i = 0; i < NUMELMS(m_apKeepAliveBuffers); i++) {
            m_apKeepAliveBuffers[i]->Stop();
        }
        for(i = 0; i < NUMELMS(m_apKeepAliveBuffers); i++) {
            do {
                DoWork();
                hr = m_apKeepAliveBuffers[i]->GetStatus(&dwStatus);
            } while(SUCCEEDED(hr) && (dwStatus & DSBSTATUS_PLAYING));

            RELEASE(m_apKeepAliveBuffers[i]);
        }
        MEMFREE(m_pvSilence);

        dwRefCount = CRefCount::Release();
    }
    return dwRefCount;
}

// Starts the chip. Then four voices begin to play silence for ever, on all outputs but the last (DSMIXBIN_SUBMIX): eight each, the fourth one seven.
// That they are to keep the outputs working while nothing else plays is a guess.
HRESULT CDirectSound::Initialize(void)
{
    static const WAVEFORMATEX wfxSilence = { 1, 1, 48000, 96000, 2, 16, 0 };
    DSBUFFERDESC dsbd;
    DSMIXBINVOLUMEPAIR MixBinVolumePairs[8];
    DSMIXBINS MixBins;
    DWORD i, z;
    HRESULT hr;

    hr = HRFROMP(m_pSettings = NEW(CDirectSoundSettings));
    if(SUCCEEDED(hr)) {
        hr = HRFROMP(m_pDevice = NEW(CMcpxAPU(m_pSettings)));
    }
    if(SUCCEEDED(hr)) {
        hr = m_pDevice->Initialize();
    }
    if(SUCCEEDED(hr)) {
        ZeroMemory(&dsbd, sizeof(dsbd));
        ZeroMemory(&MixBinVolumePairs, sizeof(MixBinVolumePairs));

        dsbd.dwSize = sizeof(dsbd);
        dsbd.lpwfxFormat = (LPWAVEFORMATEX)&wfxSilence;
        dsbd.lpMixBins = &MixBins;

        MixBins.dwMixBinCount = NUMELMS(MixBinVolumePairs);
        MixBins.lpMixBinVolumePairs = MixBinVolumePairs;

        hr = HRFROMP(m_pvSilence = CMemoryManager::MemAlloc(DSOUND_OBJECT_POOL_TAG, SILENCE_BYTES, TRUE));

        for(i = 0; SUCCEEDED(hr) && (i < NUMELMS(m_apKeepAliveBuffers)); i++) {
            for(z = 0; z < NUMELMS(MixBinVolumePairs); z++) {
                MixBinVolumePairs[z].dwMixBin = (i * NUMELMS(MixBinVolumePairs)) + z;
            }
            if(DSMIXBIN_SUBMIX == MixBinVolumePairs[NUMELMS(MixBinVolumePairs) - 1].dwMixBin) {
                MixBins.dwMixBinCount--;
            }

            hr = CreateSoundBuffer(&dsbd, &m_apKeepAliveBuffers[i], NULL);
            if(SUCCEEDED(hr)) {
                hr = m_apKeepAliveBuffers[i]->SetBufferData(m_pvSilence, SILENCE_BYTES);
            }
            if(SUCCEEDED(hr)) {
                hr = m_apKeepAliveBuffers[i]->Play(0, 0, DSBPLAY_LOOPING);
            }
        }
    }
    return hr;
}

// Makes a buffer that belongs to the caller. DSERR_... comes from the chip's side: above all when too few hardware voices are free. pUnkOuter is ignored.
HRESULT CDirectSound::CreateSoundBuffer(LPCDSBUFFERDESC pdsbd, LPDIRECTSOUNDBUFFER *ppBuffer, LPUNKNOWN pUnkOuter)
{
    CDirectSoundBuffer *pBuffer;
    HRESULT hr;

    ENTER_EXTERNAL_METHOD();

    hr = HRFROMP(pBuffer = NEW(CDirectSoundBuffer(this)));
    if(SUCCEEDED(hr)) {
        hr = pBuffer->Initialize(pdsbd);
    }
    if(SUCCEEDED(hr)) {
        *ppBuffer = pBuffer;
    } else {
        RELEASE(pBuffer);
    }
    return hr;
}

HRESULT CDirectSound::CreateSoundStream(LPCDSSTREAMDESC pdssd, LPDIRECTSOUNDSTREAM *ppStream, LPUNKNOWN pUnkOuter)
{
    CDirectSoundStream *pStream;
    HRESULT hr;

    ENTER_EXTERNAL_METHOD();

    hr = HRFROMP(pStream = NEW(CDirectSoundStream(this)));
    if(SUCCEEDED(hr)) {
        hr = pStream->Initialize(pdssd);
    }
    if(SUCCEEDED(hr)) {
        *ppStream = pStream;
    } else {
        RELEASE(pStream);
    }
    return hr;
}

// See XAudioDownloadEffectsImage.
HRESULT CDirectSound::DownloadEffectsImage(LPCVOID pvImageBuffer, DWORD dwImageSize, LPCDSEFFECTIMAGELOC pImageLoc, LPDSEFFECTIMAGEDESC *ppImageDesc)
{
    ENTER_EXTERNAL_METHOD();

    m_pSettings->SetEffectImageLocations(pImageLoc);

    return m_pDevice->DownloadEffectsImage(pvImageBuffer, dwImageSize, ppImageDesc);
}

// The listener. All these mark what they change and, without DS3D_DEFERRED, calculate at once.
HRESULT CDirectSound::SetDopplerFactor(FLOAT flDopplerFactor, DWORD dwApply)
{
    ENTER_EXTERNAL_METHOD();

    m_pSettings->m_3dParams.HrtfParams.Params.flDopplerFactor = flDopplerFactor;
    m_pSettings->m_3dParams.HrtfParams.dwParameterMask |= DS3DCHANGE_LISTENER_DOPPLERFACTOR;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSound::SetRolloffFactor(FLOAT flRolloffFactor, DWORD dwApply)
{
    ENTER_EXTERNAL_METHOD();

    m_pSettings->m_3dParams.HrtfParams.Params.flRolloffFactor = flRolloffFactor;
    m_pSettings->m_3dParams.HrtfParams.dwParameterMask |= DS3DCHANGE_LISTENER_ROLLOFFFACTOR;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSound::SetOrientation(FLOAT xFront, FLOAT yFront, FLOAT zFront, FLOAT xTop, FLOAT yTop, FLOAT zTop, DWORD dwApply)
{
    ENTER_EXTERNAL_METHOD();

    m_pSettings->m_3dParams.HrtfParams.Params.vOrientFront.x = xFront;
    m_pSettings->m_3dParams.HrtfParams.Params.vOrientFront.y = yFront;
    m_pSettings->m_3dParams.HrtfParams.Params.vOrientFront.z = zFront;
    m_pSettings->m_3dParams.HrtfParams.Params.vOrientTop.x = xTop;
    m_pSettings->m_3dParams.HrtfParams.Params.vOrientTop.y = yTop;
    m_pSettings->m_3dParams.HrtfParams.Params.vOrientTop.z = zTop;
    m_pSettings->m_3dParams.HrtfParams.dwParameterMask |= DS3DCHANGE_LISTENER_ORIENTATION;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSound::SetPosition(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply)
{
    ENTER_EXTERNAL_METHOD();

    m_pSettings->m_3dParams.HrtfParams.Params.vPosition.x = x;
    m_pSettings->m_3dParams.HrtfParams.Params.vPosition.y = y;
    m_pSettings->m_3dParams.HrtfParams.Params.vPosition.z = z;
    m_pSettings->m_3dParams.HrtfParams.dwParameterMask |= DS3DCHANGE_LISTENER_POSITION;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSound::SetVelocity(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply)
{
    ENTER_EXTERNAL_METHOD();

    m_pSettings->m_3dParams.HrtfParams.Params.vVelocity.x = x;
    m_pSettings->m_3dParams.HrtfParams.Params.vVelocity.y = y;
    m_pSettings->m_3dParams.HrtfParams.Params.vVelocity.z = z;
    m_pSettings->m_3dParams.HrtfParams.dwParameterMask |= DS3DCHANGE_LISTENER_VELOCITY;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

// Chooses the room. DSERR_INVALIDCALL if no effects image with a reverb is loaded.
HRESULT CDirectSound::SetI3DL2Listener(LPCDSI3DL2LISTENER pds3dl, DWORD dwApply)
{
    HRESULT hr = DS_OK;

    ENTER_EXTERNAL_METHOD();

    if(DSFX_IMAGELOC_UNUSED == m_pSettings->m_EffectLocations.dwI3DL2ReverbIndex) {
        hr = DSERR_INVALIDCALL;
    }
    if(SUCCEEDED(hr)) {
        m_pSettings->m_3dParams.I3dl2Params.Params.lRoom = pds3dl->lRoom;
        m_pSettings->m_3dParams.I3dl2Params.Params.lRoomHF = pds3dl->lRoomHF;
        m_pSettings->m_3dParams.I3dl2Params.Params.flRoomRolloffFactor = pds3dl->flRoomRolloffFactor;
        m_pSettings->m_3dParams.I3dl2Params.Params.flDecayTime = pds3dl->flDecayTime;
        m_pSettings->m_3dParams.I3dl2Params.Params.flDecayHFRatio = pds3dl->flDecayHFRatio;
        m_pSettings->m_3dParams.I3dl2Params.Params.lReflections = pds3dl->lReflections;
        m_pSettings->m_3dParams.I3dl2Params.Params.flReflectionsDelay = pds3dl->flReflectionsDelay;
        m_pSettings->m_3dParams.I3dl2Params.Params.lReverb = pds3dl->lReverb;
        m_pSettings->m_3dParams.I3dl2Params.Params.flReverbDelay = pds3dl->flReverbDelay;
        m_pSettings->m_3dParams.I3dl2Params.Params.flDiffusion = pds3dl->flDiffusion;
        m_pSettings->m_3dParams.I3dl2Params.Params.flDensity = pds3dl->flDensity;
        m_pSettings->m_3dParams.I3dl2Params.Params.flHFReference = pds3dl->flHFReference;
        m_pSettings->m_3dParams.I3dl2Params.dwParameterMask |= I3DL2CHANGE_LISTENER_ALL;

        if(!(dwApply & DS3D_DEFERRED)) {
            CommitDeferredSettings();
        }
    }
    return hr;
}

// Takes over everything that has changed: first the listener, then the reverb, then every voice in space, which looks at the marks of the listener
// and at its own. So the listener's marks may be cleared only at the end.
HRESULT CDirectSound::CommitDeferredSettings(void)
{
    PLIST_ENTRY pleVoice;

    ENTER_EXTERNAL_METHOD();
    AutoFpState();

    CDirectSound3DCalculator::Calculate3D(&m_pSettings->m_3dParams.HrtfParams, NULL);

    m_pDevice->Commit3dSettings();

    for(pleVoice = m_lst3dVoices.Flink; pleVoice != &m_lst3dVoices; pleVoice = pleVoice->Flink) {
        CONTAINING_RECORD(pleVoice, CDirectSoundVoice, m_le3dVoice)->CommitDeferredSettings();
    }

    m_pSettings->m_3dParams.HrtfParams.dwParameterMask = 0;
    m_pSettings->m_3dParams.I3dl2Params.dwParameterMask = 0;

    return DS_OK;
}

// Lets all voices begin together that were started with DSBPLAY_SYNCHPLAYBACK or paused with ..._SYNCHPLAYBACK.
HRESULT CDirectSound::SynchPlayback(void)
{
    ENTER_EXTERNAL_METHOD();

    return m_pDevice->SynchPlayback();
}

void CDirectSound::DoWork(void)
{
    ENTER_EXTERNAL_METHOD_VOID();

    m_pDevice->ServiceDeferredCommandsLow();
}

/* ---------------------------------------------------------------- CDirectSoundVoiceSettings */
CDirectSoundVoiceSettings::~CDirectSoundVoiceSettings(void)
{
    if(m_pMixinBuffer) {
        SetOutputBuffer(NULL);
    }
    MEMFREE(m_p3dParams);
    MEMFREE(m_p3dVoiceData);
}

// The kind of the voice decides how much room for loud sums it leaves. A voice in space gets its place at the origin. pMixBins NULL: the outputs
// follow from the format.
HRESULT CDirectSoundVoiceSettings::Initialize(DWORD dwFlags, LPCWAVEFORMATEX pwfxFormat, LPCDSMIXBINS pMixBins)
{
    HRESULT hr = DS_OK;

    m_dwFlags = dwFlags;

    if(m_dwFlags & (DSBCAPS_SUBMIXMASK | DSBCAPS_FXIN2)) {
        m_dwHeadroom = DSBHEADROOM_DEFAULT_SUBMIX;
    } else if(m_dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_200000)) {
        m_dwHeadroom = DSBHEADROOM_DEFAULT_3D;
    } else {
        m_dwHeadroom = DSBHEADROOM_DEFAULT_2D;
    }

    if(m_dwFlags & DSBCAPS_CTRL3D) {
        hr = HRFROMP(m_p3dParams = MEMALLOC(DS3DSOURCEPARAMS, 1));
        if(SUCCEEDED(hr)) {
            m_p3dParams->HrtfParams.Params = DirectSoundDefault3DBuffer.Params;
            m_p3dParams->I3dl2Params.Params = DirectSoundDefaultI3DL2Buffer;
            m_p3dParams->HrtfParams.dwParameterMask = DS3DCHANGE_ALL;
            m_p3dParams->I3dl2Params.dwParameterMask = I3DL2CHANGE_SOURCE_ALL;
        }
    }
    if(SUCCEEDED(hr)) {
        if(m_dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_400000)) {
            hr = HRFROMP(m_p3dVoiceData = MEMALLOC(DS3DVOICEDATA, 1));
            m_dwFlags |= DSBCAPS_VOICEDATA;
        }
    }
    if(SUCCEEDED(hr)) {
        if(!SetFormat(pwfxFormat, !pMixBins)) {
            SetMixBins(pMixBins);
        }
        SetVolume(DSBVOLUME_MAX);
    }
    return hr;
}

// Takes over a format. If it says which speakers its channels are for, the voice gets these as its outputs, unless it is one in space or
// fAllowMixBins is FALSE. Returns TRUE if it did; else the caller has to choose the outputs.
// Version 4134 had an error here (it counted up before it took the bit away, and so read a pair without a value); our version does not have it.
BOOL CDirectSoundVoiceSettings::SetFormat(LPCWAVEFORMATEX pwfxFormat, BOOL fAllowMixBins)
{
    BOOL fSetMixBins = FALSE;
    DWORD dwChannelMask;
    DSMIXBINS MixBins;
    DSMIXBINVOLUMEPAIR MixBinVolumePairs[8];

    if(dwChannelMask = WaveFormat::CreateInternalFormat(&m_fmt, pwfxFormat)) {
        if(!(m_dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_200000)) && fAllowMixBins) {
            MixBins.dwMixBinCount = 0;
            MixBins.lpMixBinVolumePairs = MixBinVolumePairs;

            while(dwChannelMask && (MixBins.dwMixBinCount < NUMELMS(MixBinVolumePairs))) {
                // the bits stand in the same order as the outputs of the speakers
                MixBinVolumePairs[MixBins.dwMixBinCount].dwMixBin = Math::lsb(dwChannelMask);
                MixBinVolumePairs[MixBins.dwMixBinCount].lVolume = 0;
                dwChannelMask &= ~(1UL << MixBinVolumePairs[MixBins.dwMixBinCount].dwMixBin);
                MixBins.dwMixBinCount++;
            }
            SetMixBins(&MixBins);
            fSetMixBins = TRUE;
        }
    }
    m_lPitch = XAudioCalculatePitch(m_fmt.nSamplesPerSec);
    return fSetMixBins;
}

// Sets the outputs and their volumes. NULL: the usual ones for the kind of the voice and the number of its channels.
void CDirectSoundVoiceSettings::SetMixBins(LPCDSMIXBINS pMixBins)
{
    static const LPCDSMIXBINS apDefaultMixBins[] = {
        &DirectSoundDefaultMixBins_Stereo,          // one channel goes to both sides too
        &DirectSoundDefaultMixBins_Stereo,
        &DirectSoundDefaultMixBins_4Channel,
        &DirectSoundDefaultMixBins_6Channel,
    };
    static const DSMIXBINS NoMixBins = { 0, NULL };
    DWORD i;

    if(!pMixBins) {
        if(m_dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_200000)) {
            pMixBins = &DirectSoundDefaultMixBins_3D;
        } else if(m_pMixinBuffer) {
            pMixBins = &NoMixBins;
        } else {
            pMixBins = apDefaultMixBins[m_fmt.nChannels / 2];
        }
    }

    for(i = 0; i < pMixBins->dwMixBinCount; i++) {
        m_abMixBins[i] = (BYTE)pMixBins->lpMixBinVolumePairs[i].dwMixBin;
        m_alMixBinVolumes[m_abMixBins[i]] = pMixBins->lpMixBinVolumePairs[i].lVolume;
    }
    m_dwMixBinCount = pMixBins->dwMixBinCount;

    if(m_pMixinBuffer && (m_pMixinBuffer->m_pSettings->m_dwFlags & DSBCAPS_SUBMIXMASK)) {
        AddSubmixBin(m_pMixinBuffer->m_pSettings->m_dwInputMixBin);
    }

    // a voice in space that has the front center directly behind its four outputs plays there too, and gives a part of its sound to it. The game's
    // voices do
    if(m_dwFlags & DSBCAPS_CTRL3D) {
        if((m_dwMixBinCount >= 5) && (DSMIXBIN_FRONT_CENTER == m_abMixBins[4])) {
            if(!(m_p3dParams->HrtfParams.dwOptions & HRTFOPTION_CENTER)) {
                m_p3dParams->HrtfParams.dwOptions |= HRTFOPTION_CENTER;
                m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_OPTIONS;
            }
        } else {
            if(m_p3dParams->HrtfParams.dwOptions & HRTFOPTION_CENTER) {
                m_p3dParams->HrtfParams.dwOptions &= ~HRTFOPTION_CENTER;
                m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_OPTIONS;
            }
        }
    }
}

// Only the volumes. One for an output that the voice does not have is kept, but not heard.
void CDirectSoundVoiceSettings::SetMixBinVolumes(LPCDSMIXBINS pMixBins)
{
    DWORD i;

    for(i = 0; i < pMixBins->dwMixBinCount; i++) {
        m_alMixBinVolumes[pMixBins->lpMixBinVolumePairs[i].dwMixBin] = pMixBins->lpMixBinVolumePairs[i].lVolume;
    }
}

// Lets the voice play into another one instead of into its own outputs; NULL ends that. Never reached in this program: the only call is the
// destructor's, for a voice that has a target, and no voice gets one.
void CDirectSoundVoiceSettings::SetOutputBuffer(CDirectSoundBuffer *pMixinBuffer)
{
    BYTE abMixBins[8];
    DWORD dwMixBin;
    DWORD dwCount;
    DWORD i;

    AutoIrql();

    if(m_pMixinBuffer) {
        // take the old target's output out of the list
        if(m_pMixinBuffer->m_pSettings->m_dwFlags & DSBCAPS_SUBMIXMASK) {
            dwMixBin = m_pMixinBuffer->m_pSettings->m_dwInputMixBin;
            dwCount = 0;
            for(i = 0; i < m_dwMixBinCount; i++) {
                if(dwMixBin != m_abMixBins[i]) {
                    abMixBins[dwCount++] = m_abMixBins[i];
                }
            }
            CopyMemory(m_abMixBins, abMixBins, sizeof(m_abMixBins));
            m_dwMixBinCount = dwCount;
        }
        RELEASE(m_pMixinBuffer);
    }

    if(m_pMixinBuffer = ADDREF(pMixinBuffer)) {
        if(m_pMixinBuffer->m_pSettings->m_dwFlags & DSBCAPS_SUBMIXMASK) {
            dwMixBin = m_pMixinBuffer->m_pSettings->m_dwInputMixBin;
            m_dwMixBinCount = 0;
            AddSubmixBin(dwMixBin);
            m_alMixBinVolumes[dwMixBin] = Math::AmplitudeToVolume(1.0f / m_fmt.nChannels);
        }
    }
}

// Sends every channel of the voice to this output; what else the voice had gives way if the eight places do not suffice.
void CDirectSoundVoiceSettings::AddSubmixBin(DWORD dwMixBin)
{
    DWORD dwCount = 0;
    DWORD i;

    AutoIrql();

    for(i = 0; i < m_dwMixBinCount; i++) {
        if(dwMixBin == m_abMixBins[i]) {
            dwCount++;
        }
    }
    if(dwCount < m_fmt.nChannels) {
        dwCount = m_fmt.nChannels - dwCount;
        if(m_dwMixBinCount + dwCount > NUMELMS(m_abMixBins)) {
            m_dwMixBinCount = NUMELMS(m_abMixBins) - dwCount;
        }
        while(dwCount--) {
            m_abMixBins[m_dwMixBinCount++] = (BYTE)dwMixBin;
        }
    }
}

/* ---------------------------------------------------------------- CDirectSoundVoice, what a buffer and a stream have in common */
CDirectSoundVoice::CDirectSoundVoice(CDirectSound *pDirectSound)
{
    InitializeListHead(&m_le3dVoice);

    m_pDirectSound = ADDREF(pDirectSound);
}

CDirectSoundVoice::~CDirectSoundVoice(void)
{
    RemoveEntryList(&m_le3dVoice);

    RELEASE(m_pVoice);
    RELEASE(m_pSettings);
    RELEASE(m_pDirectSound);
}

// Joins the voice on the chip with its settings. A voice in space goes on the device's list, and learns here whether there are speakers behind the
// listener. The bit 0x80000000 of the speaker configuration says no to that; what sets it is not known, the library does not.
void CDirectSoundVoice::Initialize(CMcpxVoiceClient *pVoice, CDirectSoundVoiceSettings *pSettings)
{
    m_pVoice = ADDREF(pVoice);
    m_pSettings = ADDREF(pSettings);

    if(m_pSettings->m_dwFlags & DSBCAPS_CTRL3D) {
        InsertTailList(&m_pDirectSound->m_lst3dVoices, &m_le3dVoice);

        if((DSSPEAKER_SURROUND == DSSPEAKER_BASIC(g_dwDirectSoundSpeakerConfig)) || (g_dwDirectSoundSpeakerConfig & DSSPEAKER_ENABLE_AC3)) {
            if(!(g_dwDirectSoundSpeakerConfig & 0x80000000)) {
                m_pSettings->m_p3dParams->HrtfParams.dwOptions |= HRTFOPTION_SURROUND;
                m_pSettings->m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_OPTIONS;
            }
        }
        if(m_pSettings->m_dwFlags & DSBCAPS_MUTE3DATMAXDISTANCE) {
            m_pSettings->m_p3dParams->HrtfParams.dwOptions |= HRTFOPTION_MUTE;
            m_pSettings->m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_OPTIONS;
        }
    }
}

// The outputs follow the format again, also if the program had chosen others before.
HRESULT CDirectSoundVoice::SetFormat(LPCWAVEFORMATEX pwfxFormat)
{
    HRESULT hr;

    if(!m_pSettings->SetFormat(pwfxFormat, TRUE)) {
        m_pSettings->SetMixBins(NULL);
    }

    hr = m_pVoice->SetFormat();
    if(SUCCEEDED(hr)) {
        hr = m_pVoice->SetMixBins();
    }
    if(SUCCEEDED(hr)) {
        hr = m_pVoice->SetPitch();
    }
    return hr;
}

// The next three change the settings, then the registers if the voice is active.
HRESULT CDirectSoundVoice::SetVolume(LONG lVolume)
{
    m_pSettings->SetVolume(lVolume);

    return m_pVoice->SetVolume();
}

HRESULT CDirectSoundVoice::SetMixBins(LPCDSMIXBINS pMixBins)
{
    m_pSettings->SetMixBins(pMixBins);

    return m_pVoice->SetMixBins();
}

HRESULT CDirectSoundVoice::SetMixBinVolumes(LPCDSMIXBINS pMixBins)
{
    m_pSettings->SetMixBinVolumes(pMixBins);

    return m_pVoice->SetVolume();
}

// The place of a voice in space, as the listener's methods above. Only for voices with DSBCAPS_CTRL3D: the others have no m_p3dParams, and nothing
// checks it.
HRESULT CDirectSoundVoice::SetMaxDistance(FLOAT flMaxDistance, DWORD dwApply)
{
    m_pSettings->m_p3dParams->HrtfParams.Params.flMaxDistance = flMaxDistance;
    m_pSettings->m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_MINMAXDISTANCE;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSoundVoice::SetMinDistance(FLOAT flMinDistance, DWORD dwApply)
{
    m_pSettings->m_p3dParams->HrtfParams.Params.flMinDistance = flMinDistance;
    m_pSettings->m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_MINMAXDISTANCE;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSoundVoice::SetPosition(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply)
{
    m_pSettings->m_p3dParams->HrtfParams.Params.vPosition.x = x;
    m_pSettings->m_p3dParams->HrtfParams.Params.vPosition.y = y;
    m_pSettings->m_p3dParams->HrtfParams.Params.vPosition.z = z;
    m_pSettings->m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_POSITION;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSoundVoice::SetVelocity(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply)
{
    m_pSettings->m_p3dParams->HrtfParams.Params.vVelocity.x = x;
    m_pSettings->m_p3dParams->HrtfParams.Params.vVelocity.y = y;
    m_pSettings->m_p3dParams->HrtfParams.Params.vVelocity.z = z;
    m_pSettings->m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_VELOCITY;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSoundVoice::SetDopplerFactor(FLOAT flDopplerFactor, DWORD dwApply)
{
    m_pSettings->m_p3dParams->HrtfParams.Params.flDopplerFactor = flDopplerFactor;
    m_pSettings->m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_DOPPLERFACTOR;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSoundVoice::SetRolloffFactor(FLOAT flRolloffFactor, DWORD dwApply)
{
    m_pSettings->m_p3dParams->HrtfParams.Params.flRolloffFactor = flRolloffFactor;
    m_pSettings->m_p3dParams->HrtfParams.dwParameterMask |= DS3DCHANGE_ROLLOFFFACTOR;

    if(!(dwApply & DS3D_DEFERRED)) {
        CommitDeferredSettings();
    }
    return DS_OK;
}

HRESULT CDirectSoundVoice::CommitDeferredSettings(void)
{
    m_pVoice->Commit3dSettings();

    return DS_OK;
}

/* ---------------------------------------------------------------- CDirectSoundBufferSettings */
/* the format of a voice that plays an output of the chip: one channel of 24 bits, each sample in four bytes */
const WAVEFORMATEX CDirectSoundBufferSettings::m_wfxMixDest = { 1, 1, 48000, 192000, 4, 24, 0 };

CDirectSoundBufferSettings::~CDirectSoundBufferSettings(void)
{
    SetBufferData(NULL, 0);
    SetNotificationPositions(0, NULL);
}

// A voice that plays an output of the chip has a fixed format, whatever the program says. For dwBufferBytes the memory is allocated here.
HRESULT CDirectSoundBufferSettings::Initialize(LPCDSBUFFERDESC pdsbd)
{
    HRESULT hr;

    hr = CDirectSoundVoiceSettings::Initialize(pdsbd->dwFlags, (pdsbd->dwFlags & (DSBCAPS_SUBMIXMASK | DSBCAPS_FXIN2)) ? &m_wfxMixDest : pdsbd->lpwfxFormat, pdsbd->lpMixBins);
    if(SUCCEEDED(hr)) {
        if(pdsbd->dwFlags & (DSBCAPS_FXIN | DSBCAPS_FXIN2)) {
            m_dwInputMixBin = pdsbd->dwInputMixBin;
        } else if(pdsbd->dwFlags & DSBCAPS_MIXIN) {
            m_dwInputMixBin = DSMIXBIN_SUBMIX;
        }
    }
    if(SUCCEEDED(hr)) {
        if(pdsbd->dwBufferBytes) {
            hr = SetBufferData(NULL, pdsbd->dwBufferBytes);
        }
    }
    return hr;
}

// Takes over a sound: memory of the program, or, with pvBufferData NULL, new memory of this size. 0 bytes: none. Memory that the library allocated is
// freed; the program's own is only forgotten. The whole sound becomes the part to play and to repeat.
HRESULT CDirectSoundBufferSettings::SetBufferData(LPVOID pvBufferData, DWORD dwBufferBytes)
{
    HRESULT hr = DS_OK;

    if(m_dwFlags & DSBCAPS_APPALLOCBUFFER) {
        m_pvBufferData = NULL;
    } else {
        MEMFREE(m_pvBufferData);
    }

    if(m_dwBufferSize = dwBufferBytes) {
        if(pvBufferData) {
            m_dwFlags |= DSBCAPS_APPALLOCBUFFER;
            m_pvBufferData = pvBufferData;
        } else {
            m_dwFlags &= ~DSBCAPS_APPALLOCBUFFER;
            hr = HRFROMP(m_pvBufferData = MEMALLOC_NOINIT(BYTE, m_dwBufferSize));
        }
    }
    SetPlayRegion(0, m_dwBufferSize);
    return hr;
}

// The loop becomes the whole region.
void CDirectSoundBufferSettings::SetPlayRegion(DWORD dwPlayStart, DWORD dwPlayLength)
{
    m_dwPlayStart = dwPlayStart;
    m_dwPlayLength = dwPlayLength;

    SetLoopRegion(0, dwPlayLength);
}

__inline void CDirectSoundBufferSettings::SetLoopRegion(DWORD dwLoopStart, DWORD dwLoopLength)
{
    m_dwLoopStart = dwLoopStart;
    m_dwLoopLength = dwLoopLength;
}

// Keeps a copy of the places at which a program wants to be told, sorted by their offsets. In this program only the destructor calls it, to free
// them; there are never any.
HRESULT CDirectSoundBufferSettings::SetNotificationPositions(DWORD dwNotifyCount, LPCDSBPOSITIONNOTIFY paNotifies)
{
    HRESULT hr = DS_OK;
    DWORD i = 0;
    DSBPOSITIONNOTIFY NotifyT;

    MEMFREE(m_paNotifies);

    if(m_dwNotifyCount = dwNotifyCount) {
        hr = HRFROMP(m_paNotifies = MEMALLOC_NOINIT(DSBPOSITIONNOTIFY, dwNotifyCount));
        if(SUCCEEDED(hr)) {
            CopyMemory(m_paNotifies, paNotifies, sizeof(*paNotifies) * dwNotifyCount);
        }
        if(SUCCEEDED(hr)) {
            // exchanges two neighbours that stand the wrong way round and begins again at the front
            while(i < m_dwNotifyCount - 1) {
                if(m_paNotifies[i].dwOffset > m_paNotifies[i + 1].dwOffset) {
                    NotifyT = m_paNotifies[i];
                    m_paNotifies[i] = m_paNotifies[i + 1];
                    m_paNotifies[i + 1] = NotifyT;
                    i = 0;
                } else {
                    i++;
                }
            }
        }
    }
    return hr;
}

/* ---------------------------------------------------------------- CDirectSoundBuffer */
CDirectSoundBuffer::~CDirectSoundBuffer(void)
{
    RELEASE(m_pBuffer);
    RELEASE(m_pSettings);
}

DWORD CDirectSoundBuffer::AddRef(void)
{
    ENTER_EXTERNAL_METHOD();

    return CRefCount::AddRef();
}

DWORD CDirectSoundBuffer::Release(void)
{
    ENTER_EXTERNAL_METHOD();

    return CRefCount::Release();
}

// Makes the settings and the voice on the chip and joins them. If something fails, the caller releases the buffer, and with it what was made.
HRESULT CDirectSoundBuffer::Initialize(LPCDSBUFFERDESC pdsbd)
{
    HRESULT hr;

    ENTER_EXTERNAL_METHOD();

    hr = HRFROMP(m_pSettings = NEW(CDirectSoundBufferSettings));
    if(SUCCEEDED(hr)) {
        hr = m_pSettings->Initialize(pdsbd);
    }
    if(SUCCEEDED(hr)) {
        hr = HRFROMP(m_pBuffer = NEW(CMcpxBuffer(m_pDirectSound->m_pDevice, m_pSettings)));
    }
    if(SUCCEEDED(hr)) {
        hr = m_pBuffer->Initialize();
    }
    if(SUCCEEDED(hr)) {
        CDirectSoundVoice::Initialize(m_pBuffer, m_pSettings);
    }
    return hr;
}

// Gives the buffer another sound. The voice stops first. The same sound again changes nothing. NULL and 0 take the sound away.
HRESULT CDirectSoundBuffer::SetBufferData(LPVOID pvBufferData, DWORD dwBufferBytes)
{
    const BOOL fChanging = pvBufferData || dwBufferBytes;
    HRESULT hr = DS_OK;

    ENTER_EXTERNAL_METHOD();

    if((pvBufferData != m_pSettings->m_pvBufferData) || (dwBufferBytes != m_pSettings->m_dwBufferSize)) {
        hr = m_pBuffer->ReleaseBufferData(fChanging);
        if(SUCCEEDED(hr)) {
            hr = m_pSettings->SetBufferData(pvBufferData, dwBufferBytes);
        }
        if(SUCCEEDED(hr) && fChanging) {
            hr = m_pBuffer->SetBufferData();
        }
    }
    return hr;
}

// These leave the work to the voice (mcpbuf.cpp).
HRESULT CDirectSoundBuffer::Play(DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags)
{
    ENTER_EXTERNAL_METHOD();

    return m_pBuffer->Play(dwFlags);
}

HRESULT CDirectSoundBuffer::PlayEx(REFERENCE_TIME rtTimeStamp, DWORD dwFlags)
{
    ENTER_EXTERNAL_METHOD();

    return m_pBuffer->Play(rtTimeStamp, dwFlags);
}

HRESULT CDirectSoundBuffer::Stop(void)
{
    ENTER_EXTERNAL_METHOD();

    return m_pBuffer->Stop(0);
}

HRESULT CDirectSoundBuffer::Pause(DWORD dwPause)
{
    ENTER_EXTERNAL_METHOD();

    return m_pBuffer->Pause(dwPause);
}

HRESULT CDirectSoundBuffer::GetStatus(LPDWORD pdwStatus)
{
    ENTER_EXTERNAL_METHOD();

    return m_pBuffer->GetStatus(pdwStatus);
}

// Which part of the sound is played, in bytes; length 0: to its end. The loop becomes the whole part. DSERR_INVALIDCALL if it goes beyond the sound.
HRESULT CDirectSoundBuffer::SetPlayRegion(DWORD dwPlayStart, DWORD dwPlayLength)
{
    HRESULT hr = DS_OK;

    ENTER_EXTERNAL_METHOD();

    if(dwPlayLength) {
        if(dwPlayStart + dwPlayLength > m_pSettings->m_dwBufferSize) {
            hr = DSERR_INVALIDCALL;
        }
    } else {
        dwPlayLength = m_pSettings->m_dwBufferSize - dwPlayStart;
    }
    if(SUCCEEDED(hr)) {
        m_pSettings->SetPlayRegion(dwPlayStart, dwPlayLength);
    }
    if(SUCCEEDED(hr)) {
        hr = m_pBuffer->SetPlayRegion();
    }
    return hr;
}

// Which part of the play region repeats, in bytes from that region's begin; length 0: to its end.
HRESULT CDirectSoundBuffer::SetLoopRegion(DWORD dwLoopStart, DWORD dwLoopLength)
{
    HRESULT hr = DS_OK;

    ENTER_EXTERNAL_METHOD();

    if(dwLoopLength) {
        if(dwLoopStart + dwLoopLength > m_pSettings->m_dwPlayLength) {
            hr = DSERR_INVALIDCALL;
        }
    } else {
        dwLoopLength = m_pSettings->m_dwPlayLength - dwLoopStart;
    }
    if(SUCCEEDED(hr)) {
        m_pSettings->SetLoopRegion(dwLoopStart, dwLoopLength);
    }
    if(SUCCEEDED(hr)) {
        hr = m_pBuffer->SetLoopRegion();
    }
    return hr;
}

/* ---------------------------------------------------------------- CDirectSoundStreamSettings */
HRESULT CDirectSoundStreamSettings::Initialize(LPCDSSTREAMDESC pdssd)
{
    HRESULT hr;

    hr = CDirectSoundVoiceSettings::Initialize(pdssd->dwFlags, pdssd->lpwfxFormat, pdssd->lpMixBins);
    if(SUCCEEDED(hr)) {
        m_dwMaxAttachedPackets = pdssd->dwMaxAttachedPackets;
        m_lpfnCallback = pdssd->lpfnCallback;
        m_lpvContext = pdssd->lpvContext;
    }
    return hr;
}

/* ---------------------------------------------------------------- CDirectSoundStream */
CDirectSoundStream::CDirectSoundStream(CDirectSound *pDirectSound)
    : CDirectSoundVoice(pDirectSound)
{
}

CDirectSoundStream::~CDirectSoundStream(void)
{
    RELEASE(m_pStream);
    RELEASE(m_pSettings);
}

// As CDirectSoundBuffer::Initialize.
HRESULT CDirectSoundStream::Initialize(LPCDSSTREAMDESC pdssd)
{
    HRESULT hr;

    hr = HRFROMP(m_pSettings = NEW(CDirectSoundStreamSettings));
    if(SUCCEEDED(hr)) {
        hr = m_pSettings->Initialize(pdssd);
    }
    if(SUCCEEDED(hr)) {
        hr = HRFROMP(m_pStream = NEW(CMcpxStream(m_pDirectSound->m_pDevice, m_pSettings)));
    }
    if(SUCCEEDED(hr)) {
        hr = m_pStream->Initialize();
    }
    if(SUCCEEDED(hr)) {
        CDirectSoundVoice::Initialize(m_pStream, m_pSettings);
    }
    return hr;
}

ULONG CDirectSoundStream::AddRef(void)
{
    ENTER_EXTERNAL_METHOD();

    return CRefCount::AddRef();
}

ULONG CDirectSoundStream::Release(void)
{
    ENTER_EXTERNAL_METHOD();

    return CRefCount::Release();
}

// Tells how packets should be, a multiple of a block in size, and how far the stream looks ahead. Nothing in this program asks.
HRESULT CDirectSoundStream::GetInfo(LPXMEDIAINFO pInfo)
{
    ENTER_EXTERNAL_METHOD();

    pInfo->dwFlags = XMO_STREAMF_FIXED_SAMPLE_SIZE | XMO_STREAMF_INPUT_ASYNC;
    pInfo->dwMaxLookahead = m_pStream->GetMaxLookahead();
    pInfo->dwInputSize = m_pSettings->m_fmt.nBlockAlign;
    pInfo->dwOutputSize = 0;
    return DS_OK;
}

HRESULT CDirectSoundStream::Discontinuity(void)
{
    ENTER_EXTERNAL_METHOD();

    return m_pStream->Discontinuity();
}

HRESULT CDirectSoundStream::Flush(void)
{
    ENTER_EXTERNAL_METHOD();

    m_pStream->Flush(FALSE);
    return DS_OK;
}

HRESULT CDirectSoundStream::GetStatus(LPDWORD pdwStatus)
{
    ENTER_EXTERNAL_METHOD();

    return m_pStream->GetStatus(pdwStatus);
}

// Takes a packet to play. pOutputPacket is ignored. DSERR_INVALIDCALL if as many packets are on their way as the stream was made for; the program can
// see that before with GetStatus.
HRESULT CDirectSoundStream::Process(LPCXMEDIAPACKET pInputPacket, LPCXMEDIAPACKET pOutputPacket)
{
    HRESULT hr;
    DWORD dwStatus;

    ENTER_EXTERNAL_METHOD();

    hr = m_pStream->GetStatus(&dwStatus);
    if(SUCCEEDED(hr)) {
        if(!(dwStatus & DSSTREAMSTATUS_READY)) {
            hr = DSERR_INVALIDCALL;
        }
    }
    if(SUCCEEDED(hr)) {
        hr = m_pStream->SubmitPacket(pInputPacket);
    }
    return hr;
}

HRESULT CDirectSoundStream::Pause(DWORD dwPause)
{
    ENTER_EXTERNAL_METHOD();

    return m_pStream->Pause(dwPause);
}

// dwFlags 0: stops, waits and gives all packets back, as Flush. Else DSSTREAMFLUSHEX_... (mcpstrm.cpp), at the time asked for.
HRESULT CDirectSoundStream::FlushEx(REFERENCE_TIME rtTimeStamp, DWORD dwFlags)
{
    HRESULT hr;

    ENTER_EXTERNAL_METHOD();

    if(dwFlags) {
        hr = m_pStream->Stop(rtTimeStamp, dwFlags);
    } else {
        m_pStream->Flush(FALSE);
        hr = DS_OK;
    }
    return hr;
}

/* ---------------------------------------------------------------- CDirectSound3DCalculator */
#define NOT_YET(calculated, mask) (((calculated) & (mask)) != (mask))     // ours

// Brings up to date what follows from the places of the listener and, if pSource is not NULL, of a voice: directions, distance, speed. Each part is
// calculated only if something that it depends on has changed, or if it never was; and only if its result is another one is it marked as changed
// itself, so that what depends on it follows. In the end both masks are written back, each half to its owner.
void CDirectSound3DCalculator::Calculate3D(HRTFLISTENERPARAMS *pListener, HRTFSOURCEPARAMS *pSource)
{
    HRTFLISTENERPARAMS Listener;
    HRTFSOURCEPARAMS Source;
    DWORD dwCalculatedMask;
    DWORD dwParameterMask;

    AutoFpState();

    dwParameterMask = pListener->dwParameterMask;
    dwCalculatedMask = pListener->dwCalculatedMask;
    if(pSource) {
        dwParameterMask |= pSource->dwParameterMask;
        dwCalculatedMask |= pSource->dwCalculatedMask;
    }

    if((dwParameterMask & DS3DCHANGE_LISTENER_ORIENTATION) || NOT_YET(dwCalculatedMask, DS3DCHANGE_LISTENER_RIGHT)) {
        Math::CrossProduct(&pListener->Params.vOrientFront, &pListener->Params.vOrientTop, &Listener.vOrientRight);
        if(memcmp(&Listener.vOrientRight, &pListener->vOrientRight, sizeof(D3DVECTOR))) {
            dwParameterMask |= DS3DCHANGE_LISTENER_RIGHT;
            pListener->vOrientRight = Listener.vOrientRight;
        }
        dwCalculatedMask |= DS3DCHANGE_LISTENER_RIGHT;
    }

    // A voice that got another mode is calculated again as a whole; one that was switched off, not at all.
    if(dwParameterMask & DS3DCHANGE_MODE) {
        if(DS3DMODE_DISABLE != pSource->Params.dwMode) {
            dwParameterMask |= DS3DCHANGE_ALL;
        } else {
            dwParameterMask &= DS3DCHANGE_MODE;
        }
    }

    if(pSource && (DS3DMODE_DISABLE != pSource->Params.dwMode)) {
        if((dwParameterMask & (DS3DCHANGE_POSITION | DS3DCHANGE_MODE | DS3DCHANGE_LISTENER_POSITION)) || NOT_YET(dwCalculatedMask, DS3DCHANGE_NORMPOS | DS3DCHANGE_DISTANCE)) {
            CHrtfSource::GetNormPos(pSource->Params.dwMode, &pListener->Params.vPosition, &pSource->Params.vPosition, &Source.vNormPos, &Source.flDistance);
            if(memcmp(&Source.vNormPos, &pSource->vNormPos, sizeof(D3DVECTOR))) {
                dwParameterMask |= DS3DCHANGE_NORMPOS;
                pSource->vNormPos = Source.vNormPos;
            }
            if(Source.flDistance != pSource->flDistance) {
                dwParameterMask |= DS3DCHANGE_DISTANCE;
                pSource->flDistance = Source.flDistance;
            }
            dwCalculatedMask |= DS3DCHANGE_NORMPOS | DS3DCHANGE_DISTANCE;
        }

        if((dwParameterMask & (DS3DCHANGE_NORMPOS | DS3DCHANGE_DISTANCE | DS3DCHANGE_MODE | DS3DCHANGE_LISTENER_RIGHT | DS3DCHANGE_LISTENER_ORIENTATION)) || NOT_YET(dwCalculatedMask, DS3DCHANGE_DIRECTION)) {
            CHrtfSource::GetDirection(pSource->Params.dwMode, &pListener->Params.vOrientFront, &pListener->Params.vOrientTop, &pListener->vOrientRight, &pSource->vNormPos, pSource->flDistance,
                &Source.flAzimuth, &Source.flElevation);
            if((Source.flAzimuth != pSource->flAzimuth) || (Source.flElevation != pSource->flElevation)) {
                dwParameterMask |= DS3DCHANGE_DIRECTION;
                pSource->flAzimuth = Source.flAzimuth;
                pSource->flElevation = Source.flElevation;
            }
            dwCalculatedMask |= DS3DCHANGE_DIRECTION;
        }

        if((dwParameterMask & (DS3DCHANGE_NORMPOS | DS3DCHANGE_CONEORIENTATION)) || NOT_YET(dwCalculatedMask, DS3DCHANGE_CONE)) {
            CHrtfSource::GetConeAngle(&pSource->Params.vConeOrientation, &pSource->vNormPos, &Source.flConeAngle);
            if(Source.flConeAngle != pSource->flConeAngle) {
                dwParameterMask |= DS3DCHANGE_CONE;
                pSource->flConeAngle = Source.flConeAngle;
            }
            dwCalculatedMask |= DS3DCHANGE_CONE;
        }

        if((dwParameterMask & (DS3DCHANGE_NORMPOS | DS3DCHANGE_VELOCITY | DS3DCHANGE_MODE | DS3DCHANGE_LISTENER_VELOCITY)) || NOT_YET(dwCalculatedMask, DS3DCHANGE_DOPPLER)) {
            CHrtfSource::GetDopplerVelocity(pSource->Params.dwMode, &pListener->Params.vVelocity, &pSource->Params.vVelocity, &pSource->vNormPos, &Source.flDopplerVelocity);
            if(Source.flDopplerVelocity != pSource->flDopplerVelocity) {
                dwParameterMask |= DS3DCHANGE_DOPPLER;
                pSource->flDopplerVelocity = Source.flDopplerVelocity;
            }
            dwCalculatedMask |= DS3DCHANGE_DOPPLER;
        }
    }

    if(dwParameterMask & DS3DCHANGE_LISTENER_MASK) {
        pListener->dwParameterMask = dwParameterMask & DS3DCHANGE_LISTENER_MASK;
    }
    if(dwCalculatedMask & DS3DCHANGE_LISTENER_MASK) {
        pListener->dwCalculatedMask = dwCalculatedMask & DS3DCHANGE_LISTENER_MASK;
    }
    if(dwParameterMask & DS3DCHANGE_MASK) {
        pSource->dwParameterMask = dwParameterMask & DS3DCHANGE_MASK;
    }
    if(dwCalculatedMask & DS3DCHANGE_MASK) {
        pSource->dwCalculatedMask = dwCalculatedMask & DS3DCHANGE_MASK;
    }
}

// Works out what the chip needs for one voice, from the marks that Calculate3D has left, and marks in pVoiceData->dwChangeMask what differs from the
// last time. A voice with DS3DMODE_DISABLE gets full volumes and no direction, as if it had no place. pI3dl2Listener and pI3dl2Source can be NULL:
// then the room is left out.
void CDirectSound3DCalculator::GetVoiceData(const HRTFLISTENERPARAMS *pListener, const HRTFSOURCEPARAMS *pSource, const I3DL2LISTENERPARAMS *pI3dl2Listener, const I3DL2SOURCEPARAMS *pI3dl2Source, DS3DVOICEDATA *pVoiceData)
{
    DS3DVOICEDATA Data;
    DWORD dwParameterMask;

    AutoFpState();

    dwParameterMask = pListener->dwParameterMask | pSource->dwParameterMask;
    if(dwParameterMask & DS3DCHANGE_MODE) {
        dwParameterMask |= DS3DCHANGE_MASK;
    }

    if(dwParameterMask & (DS3DCHANGE_DISTANCE | DS3DCHANGE_OPTIONS | DS3DCHANGE_ROLLOFFFACTOR | DS3DCHANGE_MINMAXDISTANCE | DS3DCHANGE_LISTENER_ROLLOFFFACTOR)) {
        if(DS3DMODE_DISABLE != pSource->Params.dwMode) {
            // the last but one parameter is HRTFOPTION_MUTE as 0 or 1
            CHrtfSource::GetDistanceVolume(pListener->Params.flRolloffFactor * pSource->Params.flRolloffFactor, pSource->Params.flMinDistance, pSource->Params.flMaxDistance,
                pSource->pflRolloffCurve, pSource->dwRolloffCurvePoints, pSource->flDistance, (pSource->dwOptions >> 2) & 1, &Data.lDistanceVolume);
        } else {
            Data.lDistanceVolume = DSBVOLUME_MAX;
        }
        if(Data.lDistanceVolume != pVoiceData->lDistanceVolume) {
            pVoiceData->dwChangeMask |= DS3DVOICE_DISTANCE;
            pVoiceData->lDistanceVolume = Data.lDistanceVolume;
        }
    }

    if(dwParameterMask & (DS3DCHANGE_CONE | DS3DCHANGE_CONEOUTSIDEVOLUME | DS3DCHANGE_CONEANGLES)) {
        if(DS3DMODE_DISABLE != pSource->Params.dwMode) {
            CHrtfSource::GetConeVolume(pSource->Params.dwInsideConeAngle, pSource->Params.dwOutsideConeAngle, pSource->Params.lConeOutsideVolume, pSource->flConeAngle, &Data.lConeVolume);
        } else {
            Data.lConeVolume = DSBVOLUME_MAX;
        }
        if(Data.lConeVolume != pVoiceData->lConeVolume) {
            pVoiceData->dwChangeMask |= DS3DVOICE_CONE;
            pVoiceData->lConeVolume = Data.lConeVolume;
        }
    }

    if(dwParameterMask & (DS3DCHANGE_DIRECTION | DS3DCHANGE_DISTANCE | DS3DCHANGE_OPTIONS | DS3DCHANGE_DISTANCEFACTOR | DS3DCHANGE_LISTENER_DISTANCEFACTOR)) {
        if(DS3DMODE_DISABLE != pSource->Params.dwMode) {
            CHrtfSource::GetFrontRearVolume(pListener->Params.flDistanceFactor * pSource->Params.flDistanceFactor, pSource->flDistance, pSource->flAzimuth, pSource->flElevation,
                pSource->dwOptions & HRTFOPTION_SURROUND, &Data.lFrontVolume, &Data.lRearVolume);
        } else {
            Data.lFrontVolume = DSBVOLUME_MAX;
            Data.lRearVolume = DSBVOLUME_MAX;
        }
        if((Data.lFrontVolume != pVoiceData->lFrontVolume) || (Data.lRearVolume != pVoiceData->lRearVolume)) {
            pVoiceData->dwChangeMask |= DS3DVOICE_FRONTREAR;
            pVoiceData->lFrontVolume = Data.lFrontVolume;
            pVoiceData->lRearVolume = Data.lRearVolume;
        }
    }

    if(dwParameterMask & (DS3DCHANGE_DIRECTION | DS3DCHANGE_OPTIONS)) {
        if((DS3DMODE_DISABLE != pSource->Params.dwMode) && (pSource->dwOptions & HRTFOPTION_CENTER)) {
            CHrtfSource::GetCenterVolume(pSource->flAzimuth, pSource->flElevation, &Data.lSideVolume, &Data.lCenterVolume);
        } else {
            Data.lSideVolume = DSBVOLUME_MAX;
            Data.lCenterVolume = DSBVOLUME_MAX;
        }
        if((Data.lSideVolume != pVoiceData->lSideVolume) || (Data.lCenterVolume != pVoiceData->lCenterVolume)) {
            pVoiceData->dwChangeMask |= DS3DVOICE_CENTER;
            pVoiceData->lSideVolume = Data.lSideVolume;
            pVoiceData->lCenterVolume = Data.lCenterVolume;
        }
    }

    if(dwParameterMask & (DS3DCHANGE_DOPPLER | DS3DCHANGE_DOPPLERFACTOR | DS3DCHANGE_DISTANCEFACTOR | DS3DCHANGE_LISTENER_DOPPLERFACTOR | DS3DCHANGE_LISTENER_DISTANCEFACTOR)) {
        if(DS3DMODE_DISABLE != pSource->Params.dwMode) {
            CHrtfSource::GetDopplerPitch(pListener->Params.flDistanceFactor * pSource->Params.flDistanceFactor, pListener->Params.flDopplerFactor * pSource->Params.flDopplerFactor,
                pSource->flDopplerVelocity, &Data.lDopplerPitch);
        } else {
            Data.lDopplerPitch = 0;
        }
        if(Data.lDopplerPitch != pVoiceData->lDopplerPitch) {
            pVoiceData->dwChangeMask |= DS3DVOICE_DOPPLER;
            pVoiceData->lDopplerPitch = Data.lDopplerPitch;
        }
    }

    if(dwParameterMask & DS3DCHANGE_DIRECTION) {
        if(DS3DMODE_DISABLE != pSource->Params.dwMode) {
            Data.flAzimuth = pSource->flAzimuth;
            Data.flElevation = pSource->flElevation;
        } else {
            Data.flAzimuth = 0.0f;
            Data.flElevation = 0.0f;
        }
        if((Data.flAzimuth != pVoiceData->flAzimuth) || (Data.flElevation != pVoiceData->flElevation)) {
            pVoiceData->dwChangeMask |= DS3DVOICE_FILTER;
            pVoiceData->flAzimuth = Data.flAzimuth;
            pVoiceData->flElevation = Data.flElevation;
        }
    }

    if(pI3dl2Listener && pI3dl2Source) {
        if((dwParameterMask & (DS3DCHANGE_DISTANCE | DS3DCHANGE_OPTIONS)) || ((pI3dl2Listener->dwParameterMask | pI3dl2Source->dwParameterMask) &
                (I3DL2CHANGE_SOURCE_ALL | I3DL2CHANGE_LISTENER_HFREFERENCE | I3DL2CHANGE_LISTENER_ROOMROLLOFFFACTOR))) {
            if(DS3DMODE_DISABLE != pSource->Params.dwMode) {
                CI3dl2Source::CalculateI3dl2(pSource->flDistance, pI3dl2Listener->Params.flRoomRolloffFactor, pI3dl2Listener->Params.flHFReference, pI3dl2Source,
                    &Data.lI3dl2DirectVolume, &Data.lI3dl2RoomVolume, &Data.dwI3dl2DirectIir, &Data.dwI3dl2RoomIir);
                if(pSource->dwOptions & HRTFOPTION_CENTER) {
                    Data.dwI3dl2RoomIir = Data.dwI3dl2DirectIir;
                }
            } else {
                Data.lI3dl2DirectVolume = 0;
                Data.lI3dl2RoomVolume = 0;
                Data.dwI3dl2DirectIir = 0;
                Data.dwI3dl2RoomIir = 0;
            }
            if((Data.lI3dl2DirectVolume != pVoiceData->lI3dl2DirectVolume) || (Data.lI3dl2RoomVolume != pVoiceData->lI3dl2RoomVolume)) {
                pVoiceData->dwChangeMask |= DS3DVOICE_I3DL2VOLUME;
                pVoiceData->lI3dl2DirectVolume = Data.lI3dl2DirectVolume;
                pVoiceData->lI3dl2RoomVolume = Data.lI3dl2RoomVolume;
            }
            if((Data.dwI3dl2DirectIir != pVoiceData->dwI3dl2DirectIir) || (Data.dwI3dl2RoomIir != pVoiceData->dwI3dl2RoomIir)) {
                pVoiceData->dwChangeMask |= DS3DVOICE_I3DL2IIR;
                pVoiceData->dwI3dl2DirectIir = Data.dwI3dl2DirectIir;
                pVoiceData->dwI3dl2RoomIir = Data.dwI3dl2RoomIir;
            }
        }
    }
}

// The room's reverb for the effect on the chip.
void CDirectSound3DCalculator::GetI3dl2ListenerData(const I3DL2LISTENERPARAMS *pParams, DSFX_I3DL2REVERB_PARAMS *pI3dl2Data)
{
    CI3dl2Listener Listener;

    AutoFpState();

    if(g_fInitializeI3dl2Data) {
        Listener.Initialize();
    }
    Listener.CalculateI3dl2(pParams, pI3dl2Data);
}
