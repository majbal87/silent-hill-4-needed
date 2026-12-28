/* What the film decoder uses of the other libraries. The functions' names are those of the lists (places.tsv of XAPILIB, D3D8 and DSOUND). The names
   of structures, members and constants are written from general knowledge of DirectX, not from a file of the disk; the numbers are the program's. */
#pragma once
#include "bits.h"

typedef long HRESULT;

/* the system */
#define INVALID_HANDLE_VALUE ((void *)-1)
void *__stdcall XMemAlloc(DWORD Bytes, DWORD Kind);
void __stdcall XMemFree(void *pMemory, DWORD Kind);
int __stdcall QueryPerformanceCounter(LONGLONG *pCount);
int __stdcall QueryPerformanceFrequency(LONGLONG *pFrequency);
void __stdcall Sleep(DWORD Milliseconds);
int __stdcall GetOverlappedResult(void *File, DWORD *pOverlapped, DWORD *pBytesRead, int Wait);
int __stdcall CloseHandle(void *File);

/* the graphics */
typedef struct { DWORD Width, Height, RefreshRate, Flags, Format; } D3DDISPLAYMODE;
typedef struct { DWORD Field; DWORD VBlankCount; } D3DFIELD_STATUS;        /* VBlankCount: the device's count of vertical blanks */
#define D3DFIELD_ODD 1
void __stdcall D3DDevice_GetDisplayMode(D3DDISPLAYMODE *pMode);
void __stdcall D3DDevice_GetDisplayFieldStatus(D3DFIELD_STATUS *pStatus);

/* the sound. DSMIXBIN_: the outputs that a voice can play into */
#define DSMIXBIN_FRONT_LEFT 0
#define DSMIXBIN_FRONT_RIGHT 1
#define DSMIXBIN_FRONT_CENTER 2
#define DSMIXBIN_LOW_FREQUENCY 3
#define DSMIXBIN_BACK_LEFT 4
#define DSMIXBIN_BACK_RIGHT 5
typedef struct { DWORD dwMixBin; long lVolume; } DSMIXBINVOLUMEPAIR;
typedef struct { DWORD dwMixBinCount; const DSMIXBINVOLUMEPAIR *lpMixBinVolumePairs; } DSMIXBINS;

typedef struct {
    WORD wFormatTag, nChannels;
    DWORD nSamplesPerSec, nAvgBytesPerSec;
    WORD nBlockAlign, wBitsPerSample, cbSize, wSamplesPerBlock;
} XBOXADPCMWAVEFORMAT;

typedef struct {
    DWORD dwFlags, dwMaxAttachedPackets;
    XBOXADPCMWAVEFORMAT *lpwfxFormat;
    void (__stdcall *lpfnCallback)(XMVDecoder *pContext, DWORD PacketContext, DWORD Status);
    XMVDecoder *lpvContext;
    const DSMIXBINS *lpMixBins;
} DSSTREAMDESC;

typedef struct {
    void *pvBuffer;
    DWORD dwMaxSize;
    DWORD *pdwCompletedSize, *pdwStatus;
    void *pContext;
    LONGLONG *prtTimestamp;
} XMEDIAPACKET;
#define XMEDIAPACKET_STATUS_PENDING 0x8000000a

typedef struct {                        /* the table of a stream's methods */
    DWORD (__stdcall *AddRef)(struct IDirectSoundStream *pThis);
    DWORD (__stdcall *Release)(struct IDirectSoundStream *pThis);
    HRESULT (__stdcall *GetInfo)(struct IDirectSoundStream *pThis, void *pInfo);
    HRESULT (__stdcall *GetStatus)(struct IDirectSoundStream *pThis, DWORD *pStatus);
    HRESULT (__stdcall *Process)(struct IDirectSoundStream *pThis, const XMEDIAPACKET *pInput, const XMEDIAPACKET *pOutput);
    HRESULT (__stdcall *Discontinuity)(struct IDirectSoundStream *pThis);
    HRESULT (__stdcall *Flush)(struct IDirectSoundStream *pThis);
} STREAMMETHODS;
struct IDirectSoundStream { const STREAMMETHODS *pMethods; };

#define DSSTREAMFLUSHEX_ASYNC 1
#define DSSTREAMPAUSE_SYNCHPLAYBACK 2
#define DSSTREAMSTATUS_PLAYING 0x10000
HRESULT __stdcall DirectSoundCreate(void *pGuid, struct IDirectSound **ppSound, void *pOuter);
HRESULT __stdcall DirectSoundCreateStream(const DSSTREAMDESC *pDesc, struct IDirectSoundStream **ppStream);
void __stdcall DirectSoundDoWork(void);
DWORD __stdcall IDirectSound_Release(struct IDirectSound *pThis);
HRESULT __stdcall IDirectSound_SynchPlayback(struct IDirectSound *pThis);
HRESULT __stdcall IDirectSoundStream_Pause(struct IDirectSoundStream *pThis, DWORD Pause);
HRESULT __stdcall IDirectSoundStream_FlushEx(struct IDirectSoundStream *pThis, LONGLONG TimeStamp, DWORD Flags);
