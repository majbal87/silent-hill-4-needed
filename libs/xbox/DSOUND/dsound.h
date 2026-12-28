/* DirectSound of the Xbox: the part that a program calls: error codes, flags, structures and functions. How the library works inside stands at the
   top of dsapi.h.
   Volumes are in hundredths of a decibel, 0 is full and -10000 silent. Pitch is in steps of 1/4096 octave, 0 is 48000 Hz. Distances are in meters if
   the distance factor is 1.
   Microsoft's Xbox kit was not used for it, but the names of structures and fields that the PC does not have come from the
   reference (Jet2Decomp, DSound/dsound.h and dsapi.h, an older version of the library), which by its own pages took names and layouts from the
   records of the kit's debug library. Names of functions: the open table of the numbers in .XTLID and an open set of byte patterns (libs/README.md,
   "Names"). What the PC's DirectSound has too is called as there. What has a name of ours says so. */
#ifndef DSOUND_H
#define DSOUND_H

typedef unsigned char BYTE, UCHAR;
typedef unsigned short WORD;
typedef unsigned long DWORD, ULONG;
typedef long LONG, HRESULT;
typedef int BOOL;
typedef float FLOAT;
typedef void VOID, *PVOID, *LPVOID, *HANDLE;
typedef const void *LPCVOID;
typedef const char *LPCSTR;
typedef DWORD *LPDWORD;
typedef __int64 REFERENCE_TIME;

#define TRUE 1
#define FALSE 0
#ifndef NULL
#define NULL 0
#endif

#define S_OK ((HRESULT)0)
#define DS_OK S_OK
#define E_OUTOFMEMORY ((HRESULT)0x8007000e)
#define DSERR_GENERIC ((HRESULT)0x80004005)
#define DSERR_INVALIDCALL ((HRESULT)0x88780032)
#define SUCCEEDED(hr) ((HRESULT)(hr) >= 0)
#define FAILED(hr) ((HRESULT)(hr) < 0)

/* flags of a voice */
#define DSBCAPS_CTRL3D 0x00000010               /* the voice has a place in space; it takes one of the 64 hardware voices that can do that */
#define DSBCAPS_MIXIN 0x00002000                /* the voice is the target of other voices */
#define DSBCAPS_FXIN 0x00080000                 /* the voice is fed by an output of the effects */
#define DSBCAPS_FXIN2 0x00100000                /* fed by an output of the effects too. How it differs from FXIN: such a voice cannot be the target of other voices (DSBCAPS_SUBMIXMASK) */
#define DSBCAPS_MUTE3DATMAXDISTANCE 0x00020000  /* silent beyond the greatest distance; without it the voice stays as loud as it is there */
#define DSBCAPS_200000 0x00200000               /* ours: such a voice gets the outputs of a 3D voice, but no 3D parameters */
#define DSBCAPS_400000 0x00400000               /* ours: such a voice gets room for the results of the 3D calculation */
#define DSBCAPS_VOICEDATA 0x01000000            /* ours: set by the library when that room is there */
#define DSBCAPS_APPALLOCBUFFER 0x80000000       /* the memory of the sound belongs to the program */
#define DSBCAPS_SUBMIXMASK (DSBCAPS_MIXIN | DSBCAPS_FXIN)

#define DSBPLAY_LOOPING 0x00000001
#define DSBSTATUS_PLAYING 0x00000001
#define DSSTREAMSTATUS_READY 0x00000001         /* the stream takes a packet */
#define DSSTREAMSTATUS_PLAYING 0x00010000
#define DSSTREAMSTATUS_PAUSED 0x00020000
#define DSSTREAMSTATUS_STARVED 0x00040000       /* paused because no packet is left; comes together with PAUSED */
#define DSSTREAMSTATUS_ENVELOPECOMPLETE 0x00080000      /* the fading out is over */
#define DSSTREAMPAUSE_RESUME 0x00000000
#define DSSTREAMPAUSE_PAUSE 0x00000001
#define DSSTREAMPAUSE_SYNCHPLAYBACK 0x00000002  /* waits for IDirectSound_SynchPlayback */
#define DSSTREAMPAUSE_PAUSENOACTIVATE 0x00000003        /* a stream that does not play yet takes packets without starting */

/* the last parameter of the 3D settings */
#define DS3D_IMMEDIATE 0
#define DS3D_DEFERRED 1

#define DS3DMODE_NORMAL 0
#define DS3DMODE_HEADRELATIVE 1
#define DS3DMODE_DISABLE 2

#define DSBVOLUME_MAX 0
#define DSBVOLUME_MIN (-10000)

/* The outputs of a voice, "mixbins": 32 sums that the chip adds all voices up into. A voice goes to at most eight of them. 0 to 5 are the speakers,
   in the order of the bits in WAVEFORMATEXTENSIBLE.dwChannelMask; 6 to 9 take the voices with a place in space; 10 feeds the reverb. */
#define DSMIXBIN_COUNT 32
#define DSMIXBIN_FRONT_LEFT 0
#define DSMIXBIN_FRONT_RIGHT 1
#define DSMIXBIN_FRONT_CENTER 2
#define DSMIXBIN_LOW_FREQUENCY 3
#define DSMIXBIN_BACK_LEFT 4
#define DSMIXBIN_BACK_RIGHT 5
#define DSMIXBIN_3D_FRONT_LEFT 6
#define DSMIXBIN_3D_FRONT_RIGHT 7
#define DSMIXBIN_3D_BACK_LEFT 8
#define DSMIXBIN_3D_BACK_RIGHT 9
#define DSMIXBIN_I3DL2 10
#define DSMIXBIN_FIRST_IN_MEMORY 11             /* ours: from here on the effects can write into memory that voices with DSBCAPS_FXIN play (CMcpxBuffer::AttachMixBin) */
#define DSMIXBIN_SUBMIX 31                      /* what plays into a voice with DSBCAPS_MIXIN */

/* the speakers, as XGetAudioFlags has them */
#define DSSPEAKER_STEREO 0
#define DSSPEAKER_MONO 1
#define DSSPEAKER_SURROUND 2
#define DSSPEAKER_ENABLE_AC3 0x00010000
#define DSSPEAKER_ENABLE_DTS 0x00020000
#define DSSPEAKER_BASIC(a) ((a) & 0x0000ffff)
#define DSSPEAKER_IS_VALID(a) ((DSSPEAKER_BASIC(a) <= 2) && !((a) & 0xfffc0000))

#define DSFX_IMAGELOC_UNUSED 0xffffffff         /* DSEFFECTIMAGELOC: the effects image has no such effect */

#pragma pack(push, 1)
typedef struct tWAVEFORMATEX {
    WORD wFormatTag;
    WORD nChannels;
    DWORD nSamplesPerSec;
    DWORD nAvgBytesPerSec;
    WORD nBlockAlign;
    WORD wBitsPerSample;
    WORD cbSize;
} WAVEFORMATEX, *LPWAVEFORMATEX;
typedef const WAVEFORMATEX *LPCWAVEFORMATEX;
typedef struct { DWORD Data1; WORD Data2, Data3; BYTE Data4[8]; } GUID;
typedef struct tWAVEFORMATEXTENSIBLE {
    WAVEFORMATEX Format;
    union { WORD wValidBitsPerSample, wSamplesPerBlock, wReserved; } Samples;
    DWORD dwChannelMask;                        /* 14  which speakers the channels are for */
    GUID SubFormat;                             /* 18 */
} WAVEFORMATEXTENSIBLE;
typedef const WAVEFORMATEXTENSIBLE *LPCWAVEFORMATEXTENSIBLE;
#define WAVE_FORMAT_EXTENSIBLE 0xfffe
#pragma pack(pop)

typedef struct { FLOAT x, y, z; } D3DVECTOR;

/* where a voice goes, and how loud at each output */
struct DSMIXBINVOLUMEPAIR { DWORD dwMixBin; LONG lVolume; };
struct DSMIXBINS { DWORD dwMixBinCount; const DSMIXBINVOLUMEPAIR *lpMixBinVolumePairs; };
typedef const DSMIXBINS *LPCDSMIXBINS;

struct DSBUFFERDESC {
    DWORD dwSize;                               /* nothing in the library reads it */
    DWORD dwFlags;                              /* DSBCAPS_... */
    DWORD dwBufferBytes;                        /* so much memory the library takes for the sound; 0: the program brings its own with SetBufferData */
    LPWAVEFORMATEX lpwfxFormat;
    LPCDSMIXBINS lpMixBins;                     /* NULL: the outputs follow from the format */
    DWORD dwInputMixBin;                        /* for DSBCAPS_FXIN and FXIN2: the output that the voice plays */
};
typedef const DSBUFFERDESC *LPCDSBUFFERDESC;

struct DSSTREAMDESC {
    DWORD dwFlags;                              /* DSBCAPS_..., and DSSTREAMCAPS_... in mcpstrm.cpp */
    DWORD dwMaxAttachedPackets;                 /* so many packets can wait and play at the same time */
    LPWAVEFORMATEX lpwfxFormat;
    LPVOID lpfnCallback;                        /* LPFNXMEDIAOBJECTCALLBACK, called for each packet that is given back; NULL: the packet's event is set instead */
    LPVOID lpvContext;
    LPCDSMIXBINS lpMixBins;
};
typedef const DSSTREAMDESC *LPCDSSTREAMDESC;

/* an event that is set when the sound has passed dwOffset; DSBPN_OFFSETSTOP: when it ends */
struct DSBPOSITIONNOTIFY { DWORD dwOffset; HANDLE hEventNotify; };
typedef const DSBPOSITIONNOTIFY *LPCDSBPOSITIONNOTIFY;

/* The place of a voice in space. The kit's structure begins with its size; inside the library the rest stands alone (ours: ..._PARAMS). */
struct DS3DBUFFER_PARAMS {
    D3DVECTOR vPosition;                        /* 00 */
    D3DVECTOR vVelocity;                        /* 0c */
    DWORD dwInsideConeAngle;                    /* 18  in degrees, the whole width: 360 is all round */
    DWORD dwOutsideConeAngle;                   /* 1c */
    D3DVECTOR vConeOrientation;                 /* 20 */
    LONG lConeOutsideVolume;                    /* 2c */
    FLOAT flMinDistance;                        /* 30  nearer than this the sound gets no louder */
    FLOAT flMaxDistance;                        /* 34  farther than this it gets no quieter */
    DWORD dwMode;                               /* 38  DS3DMODE_... */
    FLOAT flDistanceFactor;                     /* 3c */
    FLOAT flRolloffFactor;                      /* 40 */
    FLOAT flDopplerFactor;                      /* 44 */
};
struct DS3DBUFFER { DWORD dwSize; DS3DBUFFER_PARAMS Params; };

struct DS3DLISTENER_PARAMS {
    D3DVECTOR vPosition;                        /* 00 */
    D3DVECTOR vVelocity;                        /* 0c */
    D3DVECTOR vOrientFront;                     /* 18 */
    D3DVECTOR vOrientTop;                       /* 24 */
    FLOAT flDistanceFactor;                     /* 30 */
    FLOAT flRolloffFactor;                      /* 34 */
    FLOAT flDopplerFactor;                      /* 38 */
};
struct DS3DLISTENER { DWORD dwSize; DS3DLISTENER_PARAMS Params; };

/* The room effect I3DL2 of a voice: Direct is the sound that comes straight, Room its share of the reverb, HF what the high tones lose besides. An
   obstruction stands in the way inside the room and dampens Direct alone; an occlusion lies between two rooms and dampens both. */
struct DSI3DL2OBSTRUCTION { LONG lHFLevel; FLOAT flLFRatio; };
struct DSI3DL2OCCLUSION { LONG lHFLevel; FLOAT flLFRatio; };
struct DSI3DL2BUFFER {
    LONG lDirect;                               /* 00 */
    LONG lDirectHF;                             /* 04 */
    LONG lRoom;                                 /* 08 */
    LONG lRoomHF;                               /* 0c */
    FLOAT flRoomRolloffFactor;                  /* 10 */
    DSI3DL2OBSTRUCTION Obstruction;             /* 14 */
    DSI3DL2OCCLUSION Occlusion;                 /* 1c */
};
struct DSI3DL2LISTENER {
    LONG lRoom;                                 /* 00 */
    LONG lRoomHF;                               /* 04 */
    FLOAT flRoomRolloffFactor;                  /* 08 */
    FLOAT flDecayTime;                          /* 0c */
    FLOAT flDecayHFRatio;                       /* 10 */
    LONG lReflections;                          /* 14 */
    FLOAT flReflectionsDelay;                   /* 18 */
    LONG lReverb;                               /* 1c */
    FLOAT flReverbDelay;                        /* 20 */
    FLOAT flDiffusion;                          /* 24 */
    FLOAT flDensity;                            /* 28 */
    FLOAT flHFReference;                        /* 2c */
};
typedef const DSI3DL2LISTENER *LPCDSI3DL2LISTENER;

/* which effects of the effects image (the programs for the signal processor that a game brings along) are the reverb and the crosstalk filter */
struct DSEFFECTIMAGELOC { DWORD dwI3DL2ReverbIndex, dwCrosstalkIndex; };
typedef const DSEFFECTIMAGELOC *LPCDSEFFECTIMAGELOC;
struct DSEFFECTIMAGEDESC;                       /* the list of the effects in the loaded effects image; defined in gpdsp.cpp */
typedef DSEFFECTIMAGEDESC *LPDSEFFECTIMAGEDESC;
struct DSEFFECTMAP;

/* what a stream tells of itself (XMediaObject's structure of the public descriptions) */
struct XMEDIAINFO {
    DWORD dwFlags;
    DWORD dwInputSize;                          /* a packet's size is a multiple of this */
    DWORD dwOutputSize;
    DWORD dwMaxLookahead;                       /* how far the stream looks ahead, in bytes (CMcpxStream::GetMaxLookahead) */
};
typedef XMEDIAINFO *LPXMEDIAINFO;
#define XMO_STREAMF_FIXED_SAMPLE_SIZE 0x00000001
#define XMO_STREAMF_INPUT_ASYNC 0x00000004
struct XMEDIAPACKET {
    LPVOID pvBuffer;                            /* 00 */
    DWORD dwMaxSize;                            /* 04 */
    LPDWORD pdwCompletedSize;                   /* 08 */
    LPDWORD pdwStatus;                          /* 0c */
    union { HANDLE hCompletionEvent; LPVOID pContext; };                        /* 10  the event, or a word for the stream's callback if it has one */
    REFERENCE_TIME *prtTimestamp;               /* 14 */
};
typedef const XMEDIAPACKET *LPCXMEDIAPACKET;
typedef void (__stdcall *LPFNXMEDIAOBJECTCALLBACK)(LPVOID pStreamContext, LPVOID pPacketContext, DWORD dwStatus);
#define XMEDIAPACKET_STATUS_SUCCESS 0
#define XMEDIAPACKET_STATUS_PENDING 0x8000000a
#define XMEDIAPACKET_STATUS_FLUSHED 0x80004004

struct IUnknown;
typedef IUnknown *LPUNKNOWN;

/* The interfaces that the program sees. The device and the buffer have no virtual methods there, only the plain functions below; the stream has a
   table of methods. */
struct IDirectSound {};
struct IDirectSoundBuffer {
    __inline ULONG Release(void);
    __inline HRESULT Stop(void);
    __inline HRESULT GetStatus(LPDWORD pdwStatus);
    __inline HRESULT Play(DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags);
    __inline HRESULT SetBufferData(LPVOID pvBufferData, DWORD dwBufferBytes);
};
class __declspec(novtable) XMediaObject {
public:
    virtual ULONG __stdcall AddRef(void) = 0;
    virtual ULONG __stdcall Release(void) = 0;
    virtual HRESULT __stdcall GetInfo(LPXMEDIAINFO pInfo) = 0;
    virtual HRESULT __stdcall GetStatus(LPDWORD pdwStatus) = 0;
    virtual HRESULT __stdcall Process(LPCXMEDIAPACKET pInputPacket, LPCXMEDIAPACKET pOutputPacket) = 0;
    virtual HRESULT __stdcall Discontinuity(void) = 0;
    virtual HRESULT __stdcall Flush(void) = 0;
};
class __declspec(novtable) IDirectSoundStream : public XMediaObject {};
typedef IDirectSound *LPDIRECTSOUND;
typedef IDirectSoundBuffer *LPDIRECTSOUNDBUFFER;
typedef IDirectSoundStream *LPDIRECTSOUNDSTREAM;

extern "C" {
HRESULT __stdcall DirectSoundCreate(LPVOID pguidDeviceId, LPDIRECTSOUND *ppDirectSound, LPUNKNOWN pUnkOuter);
HRESULT __stdcall DirectSoundCreateBuffer(LPCDSBUFFERDESC pdsbd, LPDIRECTSOUNDBUFFER *ppBuffer);
HRESULT __stdcall DirectSoundCreateStream(LPCDSSTREAMDESC pdssd, LPDIRECTSOUNDSTREAM *ppStream);
void __stdcall DirectSoundDoWork(void);
void __stdcall DirectSoundUseFullHRTF(void);

/* flag of XAudioDownloadEffectsImage: the effects image stands in a section of the program, not in a file (name from the public descriptions) */
#define XAUDIO_DOWNLOADFX_XBESECTION 0x00000001
HRESULT __stdcall XAudioDownloadEffectsImage(LPCSTR pszImageName, LPCDSEFFECTIMAGELOC pImageLoc, DWORD dwFlags, LPDSEFFECTIMAGEDESC *ppImageDesc);
LONG __stdcall XAudioCalculatePitch(DWORD dwFrequency);
void __stdcall XAudioCreatePcmFormat(WORD nChannels, DWORD nSamplesPerSec, WORD wBitsPerSample, LPWAVEFORMATEX pwfxFormat);

ULONG __stdcall IDirectSoundBuffer_Release(LPDIRECTSOUNDBUFFER pBuffer);
HRESULT __stdcall IDirectSoundBuffer_Stop(LPDIRECTSOUNDBUFFER pBuffer);
HRESULT __stdcall IDirectSoundBuffer_GetStatus(LPDIRECTSOUNDBUFFER pBuffer, LPDWORD pdwStatus);
HRESULT __stdcall IDirectSoundBuffer_Play(LPDIRECTSOUNDBUFFER pBuffer, DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags);
HRESULT __stdcall IDirectSoundBuffer_SetBufferData(LPDIRECTSOUNDBUFFER pBuffer, LPVOID pvBufferData, DWORD dwBufferBytes);
}

__inline ULONG IDirectSoundBuffer::Release(void) { return IDirectSoundBuffer_Release(this); }
__inline HRESULT IDirectSoundBuffer::Stop(void) { return IDirectSoundBuffer_Stop(this); }
__inline HRESULT IDirectSoundBuffer::GetStatus(LPDWORD pdwStatus) { return IDirectSoundBuffer_GetStatus(this, pdwStatus); }
__inline HRESULT IDirectSoundBuffer::Play(DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags) { return IDirectSoundBuffer_Play(this, dwReserved1, dwReserved2, dwFlags); }
__inline HRESULT IDirectSoundBuffer::SetBufferData(LPVOID pvBufferData, DWORD dwBufferBytes) { return IDirectSoundBuffer_SetBufferData(this, pvBufferData, dwBufferBytes); }

/* more of the public flags (names: the PC's DirectSound and the public descriptions of the Xbox's) */
#define DSERR_NODRIVER ((HRESULT)0x88780078)
#define DSBCAPS_LOCDEFER 0x00040000             /* the voice has hardware voices only while it plays; without it from its creation to its end. (The game calls the flag BUFFER_FLAG_40000) */
#define DSBPLAY_FROMSTART 0x00000002            /* without it Play goes on where Stop left off */
#define DSBPLAY_SYNCHPLAYBACK 0x00000004        /* waits for SynchPlayback */
#define DSBSTATUS_PAUSED 0x00000002
#define DSBSTATUS_LOOPING 0x00000004
#define DSBSTOPEX_ENVELOPE 0x00000001           /* fades out as the envelope says */
#define DSBSTOPEX_RELEASEWAVEFORM 0x00000002    /* together with ENVELOPE: ends the loop. Without it the voice stops at once, as with 0 (CMcpxBuffer::Stop) */
#define DSBPAUSE_RESUME 0x00000000
#define DSBPAUSE_PAUSE 0x00000001
#define DSBPAUSE_SYNCHPLAYBACK 0x00000002
#define DSBPN_OFFSETSTOP 0xffffffff             /* DSBPOSITIONNOTIFY.dwOffset */

#define WAVE_FORMAT_PCM 0x0001
#define WAVE_FORMAT_XBOX_ADPCM 0x0069

/* The filter of a voice, as SetFilter takes it. Names: the public descriptions of the library. */
#define DSFILTER_MODE_BYPASS 0x00000000
#define DSFILTER_MODE_DLS2 0x00000001
#define DSFILTER_MODE_PARAMEQ 0x00000002
#define DSFILTER_MODE_MULTI 0x00000003
struct DSFILTERDESC {
    DWORD dwMode;
    DWORD dwQCoefficient;
    DWORD adwCoefficients[4];
};
typedef const DSFILTERDESC *LPCDSFILTERDESC;

#endif
