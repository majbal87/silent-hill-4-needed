/* DirectSound, inside: the classes of the library.
   A sound passes three layers.
   (1) CDirectSoundBuffer and CDirectSoundStream (dsapi.cpp) are what a program holds. Their settings stand in CDirectSoundVoiceSettings and its two
   children; nothing there knows the chip.
   (2) CMcpxBuffer (mcpbuf.cpp) and CMcpxStream (mcpstrm.cpp), both a CMcpxVoiceClient (mcpvoice.cpp), turn the settings into registers and play on
   one to three hardware voices.
   (3) CMcpxAPU (mcpapu.cpp) hands out the hardware voices and serves the interrupts; CMcpxCore below it (mcpxcore.cpp) starts the chip with its two
   signal processors (gpdsp.cpp, epdsp.cpp, dspdma.cpp) and the output (ac97.cpp). The device CDirectSound ties them together.
   Sounds in space: CDirectSound3DCalculator (dsapi.cpp) works out volumes, pitch and filter from the places, with hrtf.cpp for the direction and
   i3dl2.cpp for the room.
   Two locks: a critical section for the program's threads (ENTER_EXTERNAL_METHOD), and a raised interrupt level (CIrql) for what the library's
   DPCs touch too. The interrupt handler itself is kept away from the lists of voices by CMcpxAPU::m_dwRegisterLock.
   For a port layer 1 and the calculator can stay nearly as they are; layers 2 and 3 are the chip. Work that must not run in an interrupt waits for
   DirectSoundDoWork, which the program has to call again and again (the game does so in its sound engine).
   Names of classes, methods and fields follow the reference (Jet2Decomp, DSound/dsapi.h, mcpx.h, dsapi.cpp: version 4134) where it has them; the
   offsets are read from our program (version 5849). A name of ours says so. */
#ifndef DSOUND_DSAPI_H
#define DSOUND_DSAPI_H
#include "dsound.h"

extern "C" void *__cdecl memset(void *, int, unsigned int);
extern "C" void *__cdecl memcpy(void *, const void *, unsigned int);
extern "C" int __cdecl memcmp(const void *, const void *, unsigned int);
extern "C" double __cdecl log10(double);
extern "C" double __cdecl fabs(double);
extern "C" double __cdecl sqrt(double);
extern "C" int __cdecl abs(int);
#pragma intrinsic(memset, memcpy, memcmp, log10, fabs, sqrt, abs)

/* ---------------------------------------------------------------- the kernel */
struct LIST_ENTRY { LIST_ENTRY *Flink, *Blink; };
typedef LIST_ENTRY *PLIST_ENTRY;
#define InitializeListHead(ListHead) ((ListHead)->Flink = (ListHead)->Blink = (ListHead))
__inline void InsertHeadList(PLIST_ENTRY ListHead, PLIST_ENTRY Entry)
{
    Entry->Flink = ListHead->Flink;
    Entry->Blink = ListHead;
    Entry->Flink->Blink = Entry;
    Entry->Blink->Flink = Entry;
}
__inline void InsertTailList(PLIST_ENTRY ListHead, PLIST_ENTRY Entry)
{
    Entry->Flink = ListHead;
    Entry->Blink = ListHead->Blink;
    Entry->Blink->Flink = Entry;
    Entry->Flink->Blink = Entry;
}
/* The same, with the last two steps in the order of InsertHeadList: the program has both, this one in heap.cpp and for a stream's packets. Name ours. */
__inline void AppendToList(PLIST_ENTRY ListHead, PLIST_ENTRY Entry)
{
    Entry->Flink = ListHead;
    Entry->Blink = ListHead->Blink;
    Entry->Flink->Blink = Entry;
    Entry->Blink->Flink = Entry;
}
/* Takes an entry out of the list it is in and puts it at the end of this one. Name ours. */
__inline void __stdcall MoveToTail(PLIST_ENTRY ListHead, PLIST_ENTRY Entry)
{
    Entry->Flink->Blink = Entry->Blink;
    Entry->Blink->Flink = Entry->Flink;
    AppendToList(ListHead, Entry);
}
#define IsListEmpty(ListHead) ((ListHead)->Flink == (ListHead))
#define CONTAINING_RECORD(address, type, field) ((type *)((char *)(address) - (unsigned long)(&((type *)0)->field)))

struct RTL_CRITICAL_SECTION {
    struct { UCHAR Type, Absolute, Size, Inserted; LONG SignalState; LIST_ENTRY WaitListHead; } Event;
    LONG LockCount;
    LONG RecursionCount;
    HANDLE OwningThread;
};
struct KFLOATING_SAVE { ULONG ControlWord, StatusWord, ErrorOffset, ErrorSelector, DataOffset, DataSelector, Cr0NpxState, Spare1; };

extern "C" {
__declspec(dllimport) void __stdcall RtlEnterCriticalSection(RTL_CRITICAL_SECTION *CriticalSection);
__declspec(dllimport) void __stdcall RtlLeaveCriticalSection(RTL_CRITICAL_SECTION *CriticalSection);
__declspec(dllimport) UCHAR __fastcall KfRaiseIrql(UCHAR NewIrql);
__declspec(dllimport) void __fastcall KfLowerIrql(UCHAR NewIrql);
__declspec(dllimport) LONG __stdcall KeSaveFloatingPointState(KFLOATING_SAVE *FloatSave);
__declspec(dllimport) LONG __stdcall KeRestoreFloatingPointState(KFLOATING_SAVE *FloatSave);
}
#define PASSIVE_LEVEL 0
#define DISPATCH_LEVEL 2
/* The interrupt level the processor is at, and whether it runs a DPC (work that an interrupt handler has put off): two values of the processor's own
   block, read through fs. Our inference: assembly in the original as well. The compiler could also do it from C (its built-in functions __readfsbyte
   and __readfsdword), but these give other bytes at the callers. */
__inline UCHAR KeGetCurrentIrql(void) { __asm movzx eax, byte ptr fs:[24h] }
__inline DWORD KeIsExecutingDpc(void) { __asm mov eax, fs:[58h] }

struct DSWAVEFORMAT;

/* ---------------------------------------------------------------- memory */
enum DSOUND_POOL_TAG { DSOUND_OBJECT_POOL_TAG = 'boSD', DSOUND_DATA_POOL_TAG = 'adSD' };

/* What the library uses of the console. The program goes by two of the numbers only, those of the free voices (CMcpxAPU::AllocateVoices); that the
   others are there for a debugger is a guess. Names ours.
   The classes have references to the numbers. For one that is static the compiler sets the reference with code when the program starts: 0x1b3eff,
   0x1b3f0a, 0x1b6dcd, 0x1b6dd8. */
struct DIRECTSOUNDUSAGE {
    DWORD dwPoolMemory;                                 /* 00 */
    DWORD dwPhysicalMemory;                             /* 04 */
    DWORD dwHeapSize;                                   /* 08  the pieces of memory whose rest went to the library's own heap, each counted whole (CMcpxHeap::AddRegion) */
    DWORD dwHeapUsed;                                   /* 0c */
    DWORD dwFree2dVoices;                               /* 10 */
    DWORD dwFree3dVoices;                               /* 14 */
    DWORD dwFreeBufferPages;                            /* 18 */
    DWORD dwSetupEngineTraps;                           /* 1c  how often the setup engine stopped and was started again (CMcpxAPU::ServiceSetupEngineInterrupt) */
    DWORD dwUnread20;                                   /* 20 */
};
extern "C" DIRECTSOUNDUSAGE g_DirectSoundUsage;

namespace DirectSound
{
    /* All memory of the library (dscommon.cpp). What MemAlloc gives must go back through MemFree, and so on: the three kinds do not mix. */
    class CMemoryManager {
    public:
        static PVOID MemAlloc(DSOUND_POOL_TAG nPoolTag, DWORD cbBuffer, BOOL fZeroInit);
        static void MemFree(PVOID pvBuffer);
        /* the names of the next four are ours: from the kernel's pool, and whole pages that lie side by side for the chip */
        static PVOID PoolAlloc(DSOUND_POOL_TAG nPoolTag, DWORD cbBuffer, BOOL fZeroInit);
        static void PoolFree(PVOID pvBuffer);
        static PVOID PhysicalAlloc(DWORD cbBuffer, DWORD dwAlignment, DWORD dwProtect, BOOL fZeroInit);
        static void PhysicalFree(PVOID pvBuffer);
    private:
        static DWORD &m_dwPoolUsage;
        static DWORD &m_dwPhysicalUsage;
    };
}
#define MEMALLOC(type, count) ((type *)DirectSound::CMemoryManager::MemAlloc(DSOUND_DATA_POOL_TAG, sizeof(type) * (count), TRUE))
#define MEMALLOC_NOINIT(type, count) ((type *)DirectSound::CMemoryManager::MemAlloc(DSOUND_DATA_POOL_TAG, sizeof(type) * (count), FALSE))
#define MEMFREE(p) { if(p) { DirectSound::CMemoryManager::MemFree(p); (p) = NULL; } }
#define POOLFREE(p) { if(p) { DirectSound::CMemoryManager::PoolFree(p); (p) = NULL; } }
#define PHYSICALFREE(p) { if(p) { DirectSound::CMemoryManager::PhysicalFree(p); (p) = NULL; } }
#define DELETE_(p) { if(p) { delete (p); (p) = NULL; } }
#define HRFROMP(p) ((p) ? S_OK : E_OUTOFMEMORY)
#define RELEASE(p) { if(p) { (p)->Release(); (p) = NULL; } }
#define ADDREF(p) DirectSound::__AddRef(p)
#define NEW(type) new type
#define ZeroMemory(p, n) memset(p, 0, n)
#define CopyMemory(d, s, n) memcpy(d, s, n)
#define NUMELMS(a) (sizeof(a) / sizeof((a)[0]))
#define max(a, b) (((a) > (b)) ? (a) : (b))

/* Unlike the kernel's macro of this name it leaves the entry pointing at itself. So it can be taken out twice, "is it in a list?" is IsListEmpty of
   the entry, and taking the first entry out of an empty list returns the head. The library counts on all three. */
__inline PLIST_ENTRY __stdcall RemoveEntryList(PLIST_ENTRY Entry)
{
    if(Entry->Flink != Entry) {
        Entry->Flink->Blink = Entry->Blink;
        Entry->Blink->Flink = Entry->Flink;
        Entry->Flink = Entry->Blink = Entry;
    }
    return Entry;
}
/* Every object begins as zeros, so a constructor need not set what is 0 (some do it all the same). */
static void *__cdecl operator new(unsigned int n) { return DirectSound::CMemoryManager::MemAlloc(DSOUND_OBJECT_POOL_TAG, n, TRUE); }
__inline void __cdecl operator delete(void *p) { DirectSound::CMemoryManager::MemFree(p); }

namespace DirectSound
{
    /* Holds off the library's own DPCs and timers by raising the interrupt level. CIrql does it by hand, CAutoIrql as long as it lives. The interrupt
       handler itself still comes through; CMcpxAPU::m_dwRegisterLock is for that. */
    class CIrql {
        UCHAR m_irql;                                   /* 00 */
        BOOL m_fRaised;                                 /* 04 */
    public:
        CIrql(void) { m_fRaised = FALSE; }
        __inline void Raise(void) { if(m_fRaised = (KeGetCurrentIrql() < DISPATCH_LEVEL)) { m_irql = KfRaiseIrql(DISPATCH_LEVEL); } }
        __inline void Lower(void) { if(m_fRaised) { KfLowerIrql(m_irql); m_fRaised = FALSE; } }
    };
    class CAutoIrql : public CIrql {
    public:
        CAutoIrql(void) { Raise(); }
        ~CAutoIrql(void) { Lower(); }
    };

    /* Keeps the state of the floating point unit while the library calculates inside a DPC, where it belongs to the thread that was interrupted. */
    class CFpState {
        static DWORD m_dwRefCount;                      /* both stand among the variables of dscommon.cpp */
        static KFLOATING_SAVE m_fps;
    public:
        __inline void Save(void) { if(KeIsExecutingDpc()) { if(!m_dwRefCount++) { KeSaveFloatingPointState(&m_fps); } } }
        __inline void Restore(void) { if(KeIsExecutingDpc()) { if(!--m_dwRefCount) { KeRestoreFloatingPointState(&m_fps); } } }
    };
    class CAutoFpState : private CFpState {
    public:
        CAutoFpState(void) { Save(); }
        ~CAutoFpState(void) { Restore(); }
    };

    /* An object that lives as long as somebody holds it. Release returns how many still do; at 0 the object is gone. */
    class CRefCount {
    protected:
        DWORD m_dwRefCount;                             /* 04 */
    public:
        CRefCount(DWORD dwInitialRefCount = 1) : m_dwRefCount(dwInitialRefCount) {}
        virtual ~CRefCount(void) {}
        virtual DWORD __stdcall AddRef(void);
        virtual DWORD __stdcall Release(void);
        virtual void __stdcall Destroy(void);           /* ours. Not in the reference: there Release deletes the object itself */
    };
    __inline DWORD CRefCount::AddRef(void) { return ++m_dwRefCount; }
    __inline void CRefCount::Destroy(void) { m_dwRefCount = 0; delete this; }
    __inline DWORD CRefCount::Release(void)
    {
        if(m_dwRefCount > 0) {
            if(!--m_dwRefCount) {
                Destroy();
                return 0;
            }
        }
        return m_dwRefCount;
    }

    template <class type> type *__AddRef(type *p) { if(p) { p->AddRef(); } return p; }

    namespace Math
    {
        /* Cuts off what is behind the point. Whether the original was assembly is not known: `return (long)x;` in a file with /arch:SSE gives the
           same bytes. In our files it cannot stand so: with /arch:SSE for all of them other functions change (flags.txt), and the callers use what
           they know of it. So it is assembly here. Every file has its own copy (only so the compiler knows that it leaves ecx and edx alone, and the
           callers count on that); the linker kept one. */
        static __declspec(naked) long FloatToLong(float x) { __asm { __asm cvttss2si eax, dword ptr [esp + 4] __asm ret 4 } }
        long RatioToPitch(float flRatio);               /* a factor on the speed in steps of 1/4096 octave */
        float Normalize(D3DVECTOR *pv);                 /* ours. Returns the length */
        void CrossProduct(const D3DVECTOR *pa, const D3DVECTOR *pb, D3DVECTOR *pOut);      /* ours. b x a */
        /* Ours: the reference has only PowerToVolume, with 1000 in the place of 2000 (in our program 0x1b3f7c). From a factor on the wave to
           hundredths of a decibel: a half is -602. */
        inline long AmplitudeToVolume(float x)
        {
            if(x <= 0.0f) {
                return DSBVOLUME_MIN;
            } else if(x >= 1.0f) {
                return DSBVOLUME_MAX;
            } else {
                return FloatToLong(2000.0f * (float)log10(x));
            }
        }
        /* The length of a vector. Name ours. */
        inline float Magnitude(const D3DVECTOR *pv)
        {
            return (float)sqrt(pv->x * pv->x + pv->y * pv->y + pv->z * pv->z);
        }
        /* Ours. How much quieter a sound is that lies x times the least distance beyond it: twice as far (x = 1) is -602, half the amplitude. */
        inline long DistanceToVolume(float x)
        {
            if(x >= 0.0f) {
                return FloatToLong(-2000.0f * (float)log10(x + 1.0f));
            } else {
                return DSBVOLUME_MAX;
            }
        }
        /* As AmplitudeToVolume, but from a share of the power: a half is -301. */
        inline long PowerToVolume(float x)
        {
            if(x <= 0.0f) {
                return DSBVOLUME_MIN;
            } else if(x >= 1.0f) {
                return DSBVOLUME_MAX;
            } else {
                return FloatToLong(1000.0f * (float)log10(x));
            }
        }
        /* The number of the lowest set bit. That it was assembly in the original is our inference: the compiler could also write bsf from C (its
           built-in function _BitScanForward). */
        static unsigned int __fastcall lsb(unsigned int x) { __asm bsf eax, ecx }
    }

    namespace WaveFormat
    {
        void CreateInternalPcmFormat(DSWAVEFORMAT *pFormat, LPCWAVEFORMATEX pwfxFormat);            /* ours */
        void CreateInternalXboxAdpcmFormat(DSWAVEFORMAT *pFormat, LPCWAVEFORMATEX pwfxFormat);      /* ours */
        DWORD CreateInternalExtensibleFormat(DSWAVEFORMAT *pFormat, LPCWAVEFORMATEXTENSIBLE pwfxFormat);  /* ours */
        DWORD CreateInternalFormat(DSWAVEFORMAT *pFormat, LPCWAVEFORMATEX pwfxFormat);
        void CreatePcmFormat(WORD nChannels, DWORD nSamplesPerSec, WORD wBitsPerSample, LPWAVEFORMATEX pwfxFormat);     /* ours */
    }
}
#define AutoIrql() DirectSound::CAutoIrql __AutoIrql
#define AutoFpState() DirectSound::CAutoFpState __AutoFpState

/* ---------------------------------------------------------------- what the 3D calculation reads and gives. The names of these structures are ours */
/* the format of a sound in the library's own short form */
struct DSWAVEFORMAT {
    WORD wFormatTag;                                    /* 00 */
    BYTE nChannels;                                     /* 02 */
    BYTE wBitsPerSample;                                /* 03 */
    DWORD nSamplesPerSec;                               /* 04 */
    DWORD nBlockAlign;                                  /* 08  bytes of one sample of all channels; for ADPCM of one block of 64 samples */
};

/* The mask of changes: what must be calculated again. The upper half is for a voice, the lower one for the listener. The program's calls set the bits
   of the values that they change; from NORMPOS on, and RIGHT for the listener, they are results of CDirectSound3DCalculator::Calculate3D that came
   out differently from the last time. Names ours. */
#define DS3DCHANGE_LISTENER_POSITION 0x00000001
#define DS3DCHANGE_LISTENER_VELOCITY 0x00000002
#define DS3DCHANGE_LISTENER_ORIENTATION 0x00000004
#define DS3DCHANGE_LISTENER_DISTANCEFACTOR 0x00000008
#define DS3DCHANGE_LISTENER_ROLLOFFFACTOR 0x00000010
#define DS3DCHANGE_LISTENER_DOPPLERFACTOR 0x00000020
#define DS3DCHANGE_LISTENER_RIGHT 0x00000040
#define DS3DCHANGE_LISTENER_ALL 0x0000003f              /* all that a program can set */
#define DS3DCHANGE_LISTENER_MASK 0x0000007f             /* and the result RIGHT */
#define DS3DCHANGE_POSITION 0x00010000
#define DS3DCHANGE_VELOCITY 0x00020000
#define DS3DCHANGE_CONEANGLES 0x00040000
#define DS3DCHANGE_CONEORIENTATION 0x00080000
#define DS3DCHANGE_CONEOUTSIDEVOLUME 0x00100000
#define DS3DCHANGE_MINMAXDISTANCE 0x00200000
#define DS3DCHANGE_MODE 0x00400000
#define DS3DCHANGE_DISTANCEFACTOR 0x00800000
#define DS3DCHANGE_ROLLOFFFACTOR 0x01000000
#define DS3DCHANGE_DOPPLERFACTOR 0x02000000
#define DS3DCHANGE_OPTIONS 0x04000000
#define DS3DCHANGE_NORMPOS 0x08000000
#define DS3DCHANGE_DISTANCE 0x10000000
#define DS3DCHANGE_DIRECTION 0x20000000
#define DS3DCHANGE_CONE 0x40000000
#define DS3DCHANGE_DOPPLER 0x80000000
#define DS3DCHANGE_ALL 0x07ff0000                       /* all that a program can set */
#define DS3DCHANGE_MASK 0xffff0000                      /* and the results */

/* The same for the room effect, in masks of its own: one bit for each field of DSI3DL2LISTENER, from bit 0 on, and of DSI3DL2BUFFER, from bit 16 on.
   Names ours. */
#define I3DL2CHANGE_LISTENER_ROOMROLLOFFFACTOR 0x00000004
#define I3DL2CHANGE_LISTENER_HFREFERENCE 0x00000800
#define I3DL2CHANGE_LISTENER_ALL 0x00000fff
#define I3DL2CHANGE_SOURCE_ALL 0x007f0000

/* the listener, and below a voice: first what the program set, behind it what Calculate3D made of it */
struct HRTFLISTENERPARAMS {
    DWORD dwParameterMask;                              /* 00  what has changed, DS3DCHANGE_LISTENER_... */
    DWORD dwCalculatedMask;                             /* 04  what below has been worked out once */
    DS3DLISTENER_PARAMS Params;                         /* 08 */
    D3DVECTOR vOrientRight;                             /* 44  where the listener's right is */
};
struct HRTFSOURCEPARAMS {
    DWORD dwParameterMask;                              /* 00  DS3DCHANGE_... */
    DWORD dwCalculatedMask;                             /* 04 */
    DS3DBUFFER_PARAMS Params;                           /* 08 */
    const FLOAT *pflRolloffCurve;                       /* 50  a program's own curve; nothing in this program sets one */
    DWORD dwRolloffCurvePoints;                         /* 54 */
    DWORD dwOptions;                                    /* 58  HRTFOPTION_... */
    D3DVECTOR vNormPos;                                 /* 5c  the direction from the listener to the sound, one unit long */
    FLOAT flDistance;                                   /* 68 */
    FLOAT flDopplerVelocity;                            /* 6c  how fast they move apart; below 0: towards each other */
    FLOAT flConeAngle;                                  /* 70  degrees: see CFullHRTFSource::GetConeAngle */
    FLOAT flAzimuth;                                    /* 74  degrees: 0 in front, 90 right, -90 left */
    FLOAT flElevation;                                  /* 78  degrees: 90 straight above */
};
#define HRTFOPTION_SURROUND 0x00000001                  /* there are speakers behind the listener */
#define HRTFOPTION_CENTER 0x00000002                    /* the voice goes to the speaker in the middle too */
#define HRTFOPTION_MUTE 0x00000004                      /* silent beyond the greatest distance (DSBCAPS_MUTE3DATMAXDISTANCE) */

struct I3DL2LISTENERPARAMS { DWORD dwParameterMask; DSI3DL2LISTENER Params; };
struct I3DL2SOURCEPARAMS { DWORD dwParameterMask; DSI3DL2BUFFER Params; };

struct DS3DLISTENERPARAMS { HRTFLISTENERPARAMS HrtfParams; I3DL2LISTENERPARAMS I3dl2Params; };
struct DS3DSOURCEPARAMS { HRTFSOURCEPARAMS HrtfParams; I3DL2SOURCEPARAMS I3dl2Params; };

/* The data of the reverb effect in the memory of the sound chip; i3dl2.cpp fills them. Delays are in bytes there, four for each sample at 24000 Hz;
   gains are fractions of 23 or 16 bits. Names of the reference (i3dl2.cpp). */
struct DSFX_I3DL2REVERB_IIR { DWORD dwDelay, dwCoefficients[2]; };
struct DSFX_I3DL2REVERB_PARAMS {
    struct { DWORD dwScratchOffset, dwScratchLength, dwYMemoryOffset, dwYMemoryLength, dwFlags, dwInMixbinPtrs[2], dwOutMixbinPtrs[35]; } State;
    struct { DWORD dwBase, dwLength; } DelayLines[14];  /* 0a8 */
    DWORD dwReflectionsInputDelay[5];                   /* 118 */
    DWORD dwShortReverbInputDelay;                      /* 12c */
    DWORD dwLongReverbInputDelay[8];                    /* 130 */
    DWORD dwReflectionsFeedbackDelay[4];                /* 150 */
    DWORD dwLongReverbFeedbackDelay;                    /* 160 */
    DWORD dwShortReverbInputGain[8];                    /* 164 */
    DWORD dwLongReverbInputGain;                        /* 184 */
    DWORD dwLongReverbCrossfeedGain;                    /* 188 */
    DWORD dwReflectionsOutputGain[4];                   /* 18c */
    DWORD dwShortReverbOutputGain;                      /* 19c */
    DWORD dwLongReverbOutputGain;                       /* 1a0 */
    DWORD dwChannelCount;                               /* 1a4 */
    DSFX_I3DL2REVERB_IIR IIR[10];                       /* 1a8 */
};

/* What GetVoiceData works out for a voice, and which of it is new: volumes, pitch, the direction for the filters of the ears, and the coefficients of
   the two room filters. CMcpxVoiceClient::Commit3dVoiceData hands it to the chip. */
struct DS3DVOICEDATA {
    DWORD dwChangeMask;                                 /* 00 */
    LONG lDistanceVolume;                               /* 04  volumes in hundredths of a decibel, 0 or less */
    LONG lConeVolume;                                   /* 08 */
    LONG lFrontVolume;                                  /* 0c */
    LONG lRearVolume;                                   /* 10 */
    LONG lSideVolume;                                   /* 14  for the front speakers at the sides, when the one in the middle plays too */
    LONG lCenterVolume;                                 /* 18  for the front speaker in the middle */
    LONG lI3dl2DirectVolume;                            /* 1c */
    LONG lI3dl2RoomVolume;                              /* 20 */
    LONG lDopplerPitch;                                 /* 24 */
    FLOAT flAzimuth;                                    /* 28 */
    FLOAT flElevation;                                  /* 2c */
    DWORD dwI3dl2DirectIir;                             /* 30 */
    DWORD dwI3dl2RoomIir;                               /* 34 */
};
/* bits of dwChangeMask */
#define DS3DVOICE_DISTANCE 0x00000001
#define DS3DVOICE_CONE 0x00000002
#define DS3DVOICE_FRONTREAR 0x00000004
#define DS3DVOICE_CENTER 0x00000008
#define DS3DVOICE_I3DL2VOLUME 0x00000010
#define DS3DVOICE_DOPPLER 0x00000020
#define DS3DVOICE_FILTER 0x00000040                     /* the direction: another pair of filters for the ears */
#define DS3DVOICE_I3DL2IIR 0x00000080

namespace DirectSound
{
    /* The filters of the two ears: 31 samples each, and behind them, in the far ear's alone, by how many samples that ear hears the sound later. */
    struct HRTFFILTERPAIR { const BYTE *pLeft, *pRight; };

    /* The one place where the way of calculating the 3D sound is chosen: a table of functions that CFullHrtfSource (hrtf.cpp) fills. */
    class CHrtfSource {
        typedef void (__stdcall *LPFNGETNORMPOS)(DWORD dwMode, const D3DVECTOR *pvListenerPosition, const D3DVECTOR *pvPosition, D3DVECTOR *pvNormPos, FLOAT *pflDistance);
        typedef void (__stdcall *LPFNGETDIRECTION)(DWORD dwMode, const D3DVECTOR *pvFront, const D3DVECTOR *pvTop, const D3DVECTOR *pvRight, const D3DVECTOR *pvNormPos, FLOAT flDistance, FLOAT *pflAzimuth, FLOAT *pflElevation);
        typedef void (__stdcall *LPFNGETCONEANGLE)(const D3DVECTOR *pvConeOrientation, const D3DVECTOR *pvNormPos, FLOAT *pflConeAngle);
        typedef void (__stdcall *LPFNGETDOPPLERVELOCITY)(DWORD dwMode, const D3DVECTOR *pvListenerVelocity, const D3DVECTOR *pvVelocity, const D3DVECTOR *pvNormPos, FLOAT *pflVelocity);
        typedef void (__stdcall *LPFNGETDISTANCEVOLUME)(FLOAT flRolloffFactor, FLOAT flMinDistance, FLOAT flMaxDistance, const FLOAT *pflRolloffCurve, DWORD dwRolloffCurvePoints, FLOAT flDistance, BOOL fMuteAtMaxDistance, LONG *plVolume);
        typedef void (__stdcall *LPFNGETCONEVOLUME)(DWORD dwInsideConeAngle, DWORD dwOutsideConeAngle, LONG lConeOutsideVolume, FLOAT flConeAngle, LONG *plVolume);
        typedef void (__stdcall *LPFNGETFRONTREARVOLUME)(FLOAT flDistanceFactor, FLOAT flDistance, FLOAT flAzimuth, FLOAT flElevation, BOOL fSurround, LONG *plFrontVolume, LONG *plRearVolume);
        typedef void (__stdcall *LPFNGETCENTERVOLUME)(FLOAT flAzimuth, FLOAT flElevation, LONG *plSideVolume, LONG *plCenterVolume);
        typedef void (__stdcall *LPFNGETDOPPLERPITCH)(FLOAT flDistanceFactor, FLOAT flDopplerFactor, FLOAT flVelocity, LONG *plPitch);
        typedef void (__stdcall *LPFNGETFILTERPAIR)(FLOAT flAzimuth, FLOAT flElevation, BOOL fFrontOnly, HRTFFILTERPAIR *pFilterPair);
        /* One structure (ours): the program has the eleven side by side in this order, and single variables the compiler would have put elsewhere. */
        static struct FUNCTIONS {
            LPFNGETNORMPOS pfnGetNormPos;
            LPFNGETDIRECTION pfnGetDirection;
            LPFNGETCONEANGLE pfnGetConeAngle;
            LPFNGETDOPPLERVELOCITY pfnGetDopplerVelocity;
            LPFNGETDISTANCEVOLUME pfnGetDistanceVolume;
            LPFNGETCONEVOLUME pfnGetConeVolume;
            LPFNGETFRONTREARVOLUME pfnGetFrontRearVolume;
            LPFNGETCENTERVOLUME pfnGetCenterVolume;
            LPFNGETDOPPLERPITCH pfnGetDopplerPitch;
            LPFNGETFILTERPAIR pfnGetFilterPair;
            DWORD dwOptions;                            /* nothing in the program reads it */
        } m_Functions;
    public:
        static void SetFullHRTF5Channel(void);
        static __inline void GetNormPos(DWORD dwMode, const D3DVECTOR *pvListenerPosition, const D3DVECTOR *pvPosition, D3DVECTOR *pvNormPos, FLOAT *pflDistance)
            { m_Functions.pfnGetNormPos(dwMode, pvListenerPosition, pvPosition, pvNormPos, pflDistance); }
        static __inline void GetDirection(DWORD dwMode, const D3DVECTOR *pvFront, const D3DVECTOR *pvTop, const D3DVECTOR *pvRight, const D3DVECTOR *pvNormPos, FLOAT flDistance, FLOAT *pflAzimuth, FLOAT *pflElevation)
            { m_Functions.pfnGetDirection(dwMode, pvFront, pvTop, pvRight, pvNormPos, flDistance, pflAzimuth, pflElevation); }
        static __inline void GetConeAngle(const D3DVECTOR *pvConeOrientation, const D3DVECTOR *pvNormPos, FLOAT *pflConeAngle)
            { m_Functions.pfnGetConeAngle(pvConeOrientation, pvNormPos, pflConeAngle); }
        static __inline void GetDopplerVelocity(DWORD dwMode, const D3DVECTOR *pvListenerVelocity, const D3DVECTOR *pvVelocity, const D3DVECTOR *pvNormPos, FLOAT *pflVelocity)
            { m_Functions.pfnGetDopplerVelocity(dwMode, pvListenerVelocity, pvVelocity, pvNormPos, pflVelocity); }
        static __inline void GetDistanceVolume(FLOAT flRolloffFactor, FLOAT flMinDistance, FLOAT flMaxDistance, const FLOAT *pflRolloffCurve, DWORD dwRolloffCurvePoints, FLOAT flDistance, BOOL fMuteAtMaxDistance, LONG *plVolume)
            { m_Functions.pfnGetDistanceVolume(flRolloffFactor, flMinDistance, flMaxDistance, pflRolloffCurve, dwRolloffCurvePoints, flDistance, fMuteAtMaxDistance, plVolume); }
        static __inline void GetConeVolume(DWORD dwInsideConeAngle, DWORD dwOutsideConeAngle, LONG lConeOutsideVolume, FLOAT flConeAngle, LONG *plVolume)
            { m_Functions.pfnGetConeVolume(dwInsideConeAngle, dwOutsideConeAngle, lConeOutsideVolume, flConeAngle, plVolume); }
        static __inline void GetFrontRearVolume(FLOAT flDistanceFactor, FLOAT flDistance, FLOAT flAzimuth, FLOAT flElevation, BOOL fSurround, LONG *plFrontVolume, LONG *plRearVolume)
            { m_Functions.pfnGetFrontRearVolume(flDistanceFactor, flDistance, flAzimuth, flElevation, fSurround, plFrontVolume, plRearVolume); }
        static __inline void GetCenterVolume(FLOAT flAzimuth, FLOAT flElevation, LONG *plSideVolume, LONG *plCenterVolume)
            { m_Functions.pfnGetCenterVolume(flAzimuth, flElevation, plSideVolume, plCenterVolume); }
        static __inline void GetDopplerPitch(FLOAT flDistanceFactor, FLOAT flDopplerFactor, FLOAT flVelocity, LONG *plPitch)
            { m_Functions.pfnGetDopplerPitch(flDistanceFactor, flDopplerFactor, flVelocity, plPitch); }
        static __inline void GetFilterPair(FLOAT flAzimuth, FLOAT flElevation, BOOL fFrontOnly, HRTFFILTERPAIR *pFilterPair)
            { m_Functions.pfnGetFilterPair(flAzimuth, flElevation, fFrontOnly, pFilterPair); }
    };

}

/* ---------------------------------------------------------------- the lock of the whole library */
extern BOOL g_fDirectSoundInFinalRelease;               /* the console shuts down: from now on every method returns at once (CMcpxAPU::ShutdownHandler) */
extern RTL_CRITICAL_SECTION g_DirectSoundCriticalSection;
extern DWORD g_dwDirectSoundSpeakerConfig;              /* ours: the speakers in use */
extern DWORD g_dwDirectSoundOverrideSpeakerConfig;      /* the speakers a program asked for; ffffffff if it did not. Nothing in this program sets it */
extern BOOL g_fInitializeI3dl2Data;                     /* ours. Always FALSE in this program */

/* Returns FALSE without waiting if the caller runs in an interrupt or a DPC: such code may not wait, and goes on without the lock. */
__inline BOOL __stdcall DirectSoundEnterCriticalSection(void)
{
    if(KeGetCurrentIrql() != PASSIVE_LEVEL) {
        return FALSE;
    }
    RtlEnterCriticalSection(&g_DirectSoundCriticalSection);
    return TRUE;
}
__inline void DirectSoundLeaveCriticalSection(void) { RtlLeaveCriticalSection(&g_DirectSoundCriticalSection); }

namespace DirectSound
{
    class CAutoLock {
        BOOL m_fLocked;
    public:
        __inline CAutoLock(void) { m_fLocked = (UCHAR)DirectSoundEnterCriticalSection(); }
        __inline ~CAutoLock(void) { if(m_fLocked) DirectSoundLeaveCriticalSection(); }
    };
}
#define AutoLock() DirectSound::CAutoLock __AutoLock
/* the first line of every method that a program can call */
#define ENTER_EXTERNAL_METHOD() AutoLock(); if(g_fDirectSoundInFinalRelease) { return DSERR_GENERIC; }
#define ENTER_EXTERNAL_METHOD_VOID() AutoLock(); if(g_fDirectSoundInFinalRelease) { return; }


#include "mcpxcore.h"
#include "heap.h"

namespace DirectSound
{
    /* The reverb of a room, calculated for the effect on the chip (i3dl2.cpp). What the numbers mean: DSFX_I3DL2REVERB_PARAMS above. */
    class CI3dl2Listener {
        struct DSFX_I3DL2REVERB_PARAMS *m_pI3dl2Data;   /* 00 */

        static const float m_flScale23;
        static const float m_flScale16;
        static const float m_aflReflectionData[4][5];
        static const float m_aflShortReverbInputFactor[4][2];
        static const float m_aflShortReverbFeedbackDelay[4];
        static const float m_aflLongReverbInputDelay[2][4];
        static const DWORD m_dwSamplesPerSec;
        /* where the groups begin in DelayLines and in IIR */
        enum { MainDelayLineID = 0, ReflectionDelayLineID = 4, ShortReverbDelayLineID = 8, LongReverbDelayLineID = 12 };
        enum { InputIIR = 0, MainDelayLineLongReverbIIR = 1, ShortReverbIIR = 4, LongReverbIIR = 8 };

        void SetInputFilter(LONG lGainHF, FLOAT flHFReference);
        void SetDecayFilter(struct DSFX_I3DL2REVERB_IIR *pIir, DWORD dwDelay, FLOAT flDecayTime, FLOAT flDecayHFRatio, FLOAT flHFReference);
        void SetDecayTimes(FLOAT flDecayTime, FLOAT flDecayHFRatio, FLOAT flHFReference);
        void Get1PoleLoPass(LONG lGain, LONG lGainHF, FLOAT flHFReference, FLOAT flSamplesPerSec, FLOAT *pflA, FLOAT *pflB);
        void SetSize(FLOAT flSize);
        void SetReflectionsGain(FLOAT flGain);
        void SetReflectionsDelay(FLOAT flDelay);
        void SetReverbGain(FLOAT flGain);
        void SetReverbDelay(FLOAT flDelay);
        void SetDiffusion(FLOAT flDiffusion);
    public:
        void Initialize(void);
        void CalculateI3dl2(const I3DL2LISTENERPARAMS *pParams, struct DSFX_I3DL2REVERB_PARAMS *pI3dl2Data);
    };
    /* What the room does to one voice. */
    class CI3dl2Source {
        static int Get1PoleLoPass(LONG lGain, LONG lGainHF, FLOAT flHFReference, FLOAT flSamplesPerSec);
    public:
        static void CalculateI3dl2(FLOAT flDistance, FLOAT flRoomRolloffFactor, FLOAT flHFReference, const I3DL2SOURCEPARAMS *pParams, LONG *plDirect, LONG *plRoom, DWORD *pdwDirectIir, DWORD *pdwRoomIir);
    };

    /* From places, speeds and settings to the numbers of a voice (at the end of dsapi.cpp). */
    class CDirectSound3DCalculator {
    public:
        static void Calculate3D(HRTFLISTENERPARAMS *pListener, HRTFSOURCEPARAMS *pSource);
        static void GetVoiceData(const HRTFLISTENERPARAMS *pListener, const HRTFSOURCEPARAMS *pSource, const I3DL2LISTENERPARAMS *pI3dl2Listener, const I3DL2SOURCEPARAMS *pI3dl2Source, DS3DVOICEDATA *pVoiceData);
        static void GetI3dl2ListenerData(const I3DL2LISTENERPARAMS *pParams, struct DSFX_I3DL2REVERB_PARAMS *pI3dl2Data);    /* ours */
    };

    /* ---------------------------------------------------------------- the part that talks to the sound chip (mcpapu.cpp, mcpvoice.cpp, mcpbuf.cpp, mcpstrm.cpp) */
    class CDirectSoundSettings;
    class CDirectSoundVoiceSettings;
    class CDirectSoundBufferSettings;
    class CDirectSoundStreamSettings;
    class CDirectSound;
    class CDirectSoundBuffer;

    struct MCPX_DSP_PROGRAM;
    /* The first signal processor: it works the effects on the sums of the voices (gpdsp.cpp). All names but the class's and DownloadEffectsImage are
       ours. */
    class CMcpxGPDspManager {
        DWORD m_dwMemoryAddress;                        /* 00  where the processor finds the memory that MapMemory gave it; nothing here reads it */
        DWORD m_dwMixBinAddress;                        /* 04  the same for MapMixBins */
        CMcpxDspDma *m_pDspDma;                         /* 08 */
        MCPX_DSP_PROGRAM *m_pProgram;                   /* 0c */
        DWORD m_dwUnused10;                             /* 10 */
        DWORD m_dwCodeWords;                            /* 14  set to 0x1000 and read by nobody */
        DWORD m_dwChangedOffset;                        /* 18  the range of the shared memory that waits for CommitChanges; GP_NOTHING_CHANGED if nothing does */
        DWORD m_dwChangedSize;                          /* 1c */
        LPDSEFFECTIMAGEDESC m_pImageDesc;               /* 20 */
        /* How we tell our program on the processor (gpdspimage.cpp) what to fetch from the shared memory. It looks at dwCommand in every round,
           copies, and sets it back to 0. dwDelta: where the data go in its X memory, in words from word 0x80 on. dwCodeWords: the length of the
           effects' code. dwScratchOffset: where the data begin in the shared memory, in bytes. dwWords: how many words of data. */
        struct GP_IMAGE_HEADER { DWORD dwDelta, dwCodeWords, dwScratchOffset, dwWords, dwCommand, dwUnread14; } m_ImageHeader;     /* 24 */

        HRESULT CreateImageDesc(LPCVOID pvImageBuffer);
        HRESULT GetEffectMap(DWORD dwEffectIndex, DSEFFECTMAP **ppEffectMap);
        GP_IMAGE_HEADER *GetImageHeader(void);
    public:
        CMcpxGPDspManager(void);
        ~CMcpxGPDspManager(void);
        void Initialize(void);
        void MapMixBins(const MCPX_ALLOC_CONTEXT *paContexts, DWORD dwCount);
        void MapMemory(const MCPX_ALLOC_CONTEXT *paContexts, DWORD dwCount);
        HRESULT DownloadEffectsImage(LPCVOID pvImageBuffer, DWORD dwImageSize, LPDSEFFECTIMAGEDESC *ppImageDesc);
        HRESULT GetEffectData(DWORD dwEffectIndex, DWORD dwOffset, LPVOID pvData, DWORD dwDataSize);
        HRESULT SetEffectData(DWORD dwEffectIndex, DWORD dwOffset, LPCVOID pvData, DWORD dwDataSize, DWORD dwFlags);
        void CommitChanges(DWORD dwOffset, DWORD dwSize);
    };
    #define GP_DEFERRED 0x00000001                      /* flag of SetEffectData: wait for CommitChanges */
    #define GP_NOTHING_CHANGED 0x8000                   /* the first byte behind the shared memory that the processor sees, so no change can begin there */

    /* The sound chip as the voices use it: its 256 hardware voices, the interrupts, and the work that waits (mcpapu.cpp). Names of fields and of the
       new methods are ours. */
    class CMcpxAPU : public CRefCount, public CMcpxCore {
    public:
        DWORD &m_dwFree2dVoices;                        /* 58 */
        DWORD &m_dwFree3dVoices;                        /* 5c */
        CMcpxBufferManager m_BufferManager;             /* 60 */
        DWORD m_dwEffectsFlags;                         /* 80  bit 0: an effects image is loaded. Nothing reads it */
        volatile DWORD m_dwRegisterLock;                /* 84  above 0: someone changes the voices' lists; the interrupt leaves them alone */
        CMcpxVoiceClient *m_apVoices[MCPX_HW_MAX_VOICES];                       /* 88  whom a hardware voice belongs to */
        LIST_ENTRY m_alstActiveVoices[MCPX_VOICE_LIST_COUNT];                   /* 488 */
        LIST_ENTRY m_lstIdleVoices;                     /* 4a0  voices whose sound came to its end by itself and that ServiceVoices has still to tell */
        LIST_ENTRY m_lstCommands;                       /* 4a8  commands with a time, the first one in front */
        LIST_ENTRY m_lstLowCommands;                    /* 4b0  commands that DirectSoundDoWork works off */
        LONG m_dwInterrupts;                            /* 4b8  what the interrupt saw, NV_PAPU_ISTS_... */
        DWORD m_dwUnused4bc;
        DWORD m_dwServiced;                             /* 4c0  the same bits, once ServiceDpc has taken them over */
        DWORD m_dwUnused4c4;
        KDPC m_Dpc;                                     /* 4c8 */
        KTIMER m_Timer;                                 /* 4e8  goes off when the first command is due */
        KDPC m_TimerDpc;                                /* 510 */
        HAL_SHUTDOWN_REGISTRATION m_ShutdownRegistration;                       /* 52c */
        DWORD m_dwSynchVoices;                          /* 53c  hardware voices that wait for SynchPlayback */

        static KINTERRUPT m_Interrupt;
    public:
        CMcpxAPU(CDirectSoundSettings *pSettings);
        virtual ~CMcpxAPU(void);
        HRESULT Initialize(void);
        void Terminate(void);
        HRESULT DownloadEffectsImage(LPCVOID pvImageBuffer, DWORD dwImageSize, LPDSEFFECTIMAGEDESC *ppImageDesc);
        HRESULT SynchPlayback(void);
        void ServiceDeferredCommandsLow(void);
        void Commit3dSettings(void);
        HRESULT AllocateVoices(CMcpxVoiceClient *pVoice);
        void FreeVoices(CMcpxVoiceClient *pVoice);
        HRESULT AddSynchVoice(CMcpxVoiceClient *pVoice);
        void RemoveSynchVoice(CMcpxVoiceClient *pVoice);
        BOOL ScheduleDeferredCommand(CMcpxDeferredCommand *pCommand);
        void RemoveDeferredCommand(CMcpxDeferredCommand *pCommand);
        HRESULT SetHrtfHeadroom(DWORD dwHeadroom);
        HRESULT SetMixBinHeadroom(DWORD dwMixBin);
    private:
        void WaitForFrontEnd(void);
        void ServiceVoices(void);
        void ServiceDeferredCommands(void);
        void ServiceDpc(void);
        BOOL ServiceInterrupt(void);
        void ServiceSetupEngineInterrupt(void);
        void ServiceFrontEndTrap(void);
        void ServiceSoftwareMethod(DWORD dwMethod, DWORD dwParam);
        void ServiceVoiceOff(DWORD hVoice);
        BOOL ScheduleTimedCommand(CMcpxDeferredCommand *pCommand);
        BOOL ScheduleLowCommand(CMcpxDeferredCommand *pCommand);
        void RemoveTimedCommand(CMcpxDeferredCommand *pCommand);
        static UCHAR __stdcall TakeInterruptsHandler(LPVOID pvContext);
        static UCHAR __stdcall InterruptHandler(KINTERRUPT *pInterrupt, LPVOID pvContext);
        static void __stdcall DpcHandler(KDPC *pDpc, LPVOID pvContext, LPVOID pv1, LPVOID pv2);
        static void __stdcall TimerHandler(KDPC *pDpc, LPVOID pvContext, LPVOID pv1, LPVOID pv2);
        static void __stdcall ShutdownHandler(HAL_SHUTDOWN_REGISTRATION *pRegistration);
    };

    __inline HRESULT CMcpxAPU::DownloadEffectsImage(LPCVOID pvImageBuffer, DWORD dwImageSize, LPDSEFFECTIMAGEDESC *ppImageDesc)
    {
        HRESULT hr = m_pGpDspManager->DownloadEffectsImage(pvImageBuffer, dwImageSize, ppImageDesc);

        if(SUCCEEDED(hr)) {
            m_dwEffectsFlags |= 1;
        } else {
            m_dwEffectsFlags &= ~1;
        }
        return hr;
    }

    /* The volumes of a voice in the shape of the chip's registers: for each of its up to three hardware voices three registers with eight numbers of
       12 bits (mcpx.h). */
    struct MCPX_VOICE_VOLUME { DWORD TarVOLA[3], TarVOLB[3], TarVOLC[3]; };
    typedef MCPX_VOICE_VOLUME *LPMCPX_VOICE_VOLUME;

    /* A voice of ours on one, two or three hardware voices of the chip (mcpvoice.cpp). The members m_dwCfg..., m_dwLfo... and m_dwTar... are a copy
       of what the registers hold or shall hold: the chip gets them when the voice is activated, so they can be set before. */
    class CMcpxVoiceClient : public CRefCount {
        friend class CMcpxAPU;
    protected:
        CMcpxAPU *m_pMcpxApu;                           /* 08 */
        WORD m_ahVoices[3];                             /* 0c  the numbers of the hardware voices */
        volatile WORD m_dwStatus;                       /* 12  MCPX_VOICE_... */
        /* What the chip's registers of this voice hold, but for the volumes, the outputs and the pitch */
        DWORD m_dwCfgFmt;                               /* 14 */
        DWORD m_dwCfgMisc;                              /* 18 */
        DWORD m_dwCfgEnv0, m_dwCfgEnvA, m_dwCfgEnv1, m_dwCfgEnvF;       /* 1c  the envelopes. These, the next three and m_dwVoiceOn are 0 here: nothing in this program sets them */
        DWORD m_dwCur350;                               /* 2c */
        DWORD m_dwLfoEnv, m_dwLfoMod;                   /* 30 */
        DWORD m_dwTarFca, m_dwTarFcb;                   /* 38  the four coefficients of the filter */
        DWORD m_dwVoiceOn;                              /* 40  the upper half of the command VOICE_ON */
    public:
        LIST_ENTRY m_lstSources;                        /* 44  the voices that play into this one. Always empty here: nothing in this program connects two voices */
        LIST_ENTRY m_leActiveVoice;                     /* 4c  in the list that the chip plays */
        LIST_ENTRY m_leIdleVoice;                       /* 54  in the APU's list of voices that came to their end */
        LIST_ENTRY m_leSource;                          /* 5c  in m_lstSources of the voice that this one plays into */
    protected:
        BYTE m_bVoiceCount;                             /* 64  one hardware voice for each two channels */
        BYTE m_bVoiceList;                              /* 65  MCPX_VOICE_LIST_... */
        BYTE m_bHrtfEntry;                              /* 66  which of the voice's two filters LoadHrtfFilter fills next, 0 or 1 */
        CMcpxNotifier m_Notifier;                       /* 68 */
        CDirectSoundVoiceSettings *m_pSettings;         /* 70 */
        LARGE_INTEGER m_liStopTime;                     /* 78  when VoiceOff was called, in units of 100 nanoseconds */

        void ConvertVolumeValues(LPMCPX_VOICE_VOLUME pVolumeRegisters);
        __inline DWORD GetCfgFmt(DWORD i) { DWORD dwCfgFmt = m_dwCfgFmt; if(i) { dwCfgFmt |= NV_VOICE_CFG_FMT_LINKED; } return dwCfgFmt; }
        void ConvertMixBinValues(DWORD *pdwCfgVbin, DWORD *pdwCfgFmt);
        void ConvertPitchValue(DWORD *pdwTarPitch);
        void GetVoiceList(BYTE *pbVoiceList, CMcpxVoiceClient **ppAntecedent);
        void LoadHrtfFilter(const HRTFSOURCEPARAMS *pParams, const DS3DVOICEDATA *pVoiceData);
        HRESULT SetFilter(LPCDSFILTERDESC pFilterDesc);
        void Commit3dVoiceData(void);
        HRESULT ActivateVoice(void);
        void DeactivateVoice(void);
        HRESULT DisconnectVoice(void);
        void StopIdleVoice(void);
        void CheckVoiceOff(void);
        void WaitForVoiceOff(void);
        void VoiceOn(void);
        void VoiceOff(BOOL fWait);
        void ReleaseVoice(void);
        HRESULT PauseVoice(DWORD dwPause);
        DWORD GetPosition(void);
        DWORD BytesToSamples(DWORD dwBytes);
        DWORD SamplesToBytes(DWORD dwSamples);
    public:
        CMcpxVoiceClient(CMcpxAPU *pMcpxApu, CDirectSoundVoiceSettings *pSettings);
        virtual ~CMcpxVoiceClient(void);
        void RemoveActiveVoice(BOOL fNotify);
        virtual HRESULT Initialize(BOOL fStream);
        virtual HRESULT SetFormat(void);
        virtual BOOL ServiceVoiceInterrupt(void) = 0;   /* a notifier was written: looks whether it was one of this voice, and does what follows */
        virtual BOOL ScheduleDeferredCommand(DWORD dwCommand, REFERENCE_TIME rtTimeStamp, DWORD dwContext) = 0;
        virtual void RemoveDeferredCommand(DWORD dwCommand) = 0;
        virtual void ServiceDeferredCommand(DWORD dwCommand, DWORD dwContext) = 0;
        HRESULT SetPitch(void);
        HRESULT SetVolume(void);
        HRESULT SetMixBins(void);
        void Commit3dSettings(void);
    };

    /* A buffer on the sound chip: a voice that plays one piece of memory (mcpbuf.cpp). */
    class CMcpxBuffer : public CMcpxVoiceClient {
        friend class CMcpxVoiceClient;
        CDirectSoundBufferSettings *m_pSettings;        /* 80 */
        CMcpxBufferContext *m_pBufferContext;           /* 84  the sound's pages in the chip's table */
        CMcpxDeferredCommand m_aCommands[6];            /* 88  one for each MCPX_COMMAND_... */
        DWORD m_dwStoppedPosition;                      /* 148  where Stop left off, in bytes; the next Play goes on there */
        DWORD m_dwNotifyPosition;                       /* 14c  so far the events are set */
        DWORD m_dwNotify;                               /* 150  the first event that is not set yet */
        DWORD m_dwBufferBase;                           /* 154  the sound's address as the chip counts it */

        void SetBufferBase(DWORD dwOffset);
        void DetachBuffer(void);
        void PlayFromStart(DWORD dwFlags);
        void PlayFromPosition(DWORD dwPosition, DWORD dwFlags);
        void SignalNotifies(DWORD dwPosition, BOOL fSignal);
        void SignalStopNotifies(void);
        HRESULT AttachBuffer(void);
        void AttachMixBin(void);
        void ServiceNotifies(void);
        HRESULT ActivateBuffer(void);
        void DeactivateBuffer(void);
        void ServiceVoiceOff(void);
    public:
        virtual ~CMcpxBuffer(void);
        virtual HRESULT SetFormat(void);
        virtual BOOL ServiceVoiceInterrupt(void);
        virtual BOOL ScheduleDeferredCommand(DWORD dwCommand, REFERENCE_TIME rtTimeStamp, DWORD dwContext);
        virtual void RemoveDeferredCommand(DWORD dwCommand);
        virtual void ServiceDeferredCommand(DWORD dwCommand, DWORD dwContext);
        HRESULT GetCurrentPosition(LPDWORD pdwPlayCursor, LPDWORD pdwWriteCursor);
        CMcpxBuffer(CMcpxAPU *pMcpxApu, CDirectSoundBufferSettings *pSettings);
        HRESULT Initialize(void);
        HRESULT Play(DWORD dwFlags);
        HRESULT Play(REFERENCE_TIME rtTimeStamp, DWORD dwFlags);
        HRESULT Stop(DWORD dwFlags);
        HRESULT Pause(DWORD dwPause);
        HRESULT GetStatus(LPDWORD pdwStatus);
        HRESULT SetPlayRegion(void);
        HRESULT SetLoopRegion(void);
        HRESULT SetBufferData(void);
        HRESULT ReleaseBufferData(BOOL fChanging);
    };

    /* A stream on the sound chip (mcpstrm.cpp). The chip plays two lists of pieces in turn; a list is filled with the packets that wait, and when it
       has been played, they are given back. A packet goes from m_lstFree to m_lstWaiting, to lstPackets of a list, to m_lstDone and back to
       m_lstFree. */
    struct CMcpxStreamPacket {
        LIST_ENTRY le;                                  /* 00 */
        XMEDIAPACKET Packet;                            /* 08  the program's packet */
        DWORD dwPosition;                               /* 20  so many bytes of it stand in the chip's lists already */
        DWORD dwStatus;                                 /* 24  how it ended; XMEDIAPACKET_STATUS_PENDING: as the one who gives it back says */
        DWORD dwUnused28[2];
    };
    struct CMcpxStreamList {
        LIST_ENTRY lstPackets;                          /* 00  the packets whose last piece is in it */
        DWORD dwPieceCount;                             /* 08 */
        DWORD dwBytes;                                  /* 0c */
    };
    /* how the library divides the chip's table of pieces: two lists of 16 for each hardware voice */
    #define MCPX_STREAM_LISTS 2
    #define MCPX_STREAM_LIST_PIECES 16
    class CMcpxStream : public CMcpxVoiceClient {
        CDirectSoundStreamSettings *m_pSettings;        /* 80 */
        DWORD m_dwPieceFormat;                          /* 84  the upper half of every piece: how the samples lie in memory */
        CMcpxStreamList m_aLists[MCPX_STREAM_LISTS];    /* 88 */
        LIST_ENTRY m_lstWaiting;                        /* a8  packets, not yet or not wholly in a list */
        LIST_ENTRY m_lstFree;                           /* b0 */
        LIST_ENTRY m_lstDone;                           /* b8  packets to give back */
        CMcpxStreamPacket *m_paPackets;                 /* c0 */
        DWORD m_dwUnusedC4[3];
        CMcpxDeferredCommand m_aCommands[6];            /* d0 */
        DWORD m_dwCurrentList;                          /* 190  the older of the lists that the chip has */
        DWORD m_dwActiveLists;                          /* 194  how many it has, 0 to 2 */

        __inline BOOL HasPackets(void) { return !IsListEmpty(&m_lstWaiting) || m_dwActiveLists; }
        DWORD FillList(DWORD dwList, CMcpxStreamPacket *pPacket);
        void SubmitList(DWORD dwList);
        BOOL ServiceList(DWORD dwList);
        void CompleteList(DWORD dwList, DWORD dwStatus);
        DWORD ServiceLists(void);
        void CompletePacket(CMcpxStreamPacket *pPacket, DWORD dwStatus);
        void CompletePackets(PLIST_ENTRY plstPackets, DWORD dwStatus);
        void ServiceDonePackets(void);
        void ServiceStop(void);
        void DeactivateStream(void);
        HRESULT Stop(DWORD dwFlags);
        void ServiceVoiceOff(void);
    public:
        CMcpxStream(CMcpxAPU *pMcpxApu, CDirectSoundStreamSettings *pSettings);
        virtual ~CMcpxStream(void);
        virtual HRESULT SetFormat(void);
        virtual BOOL ServiceVoiceInterrupt(void);
        virtual BOOL ScheduleDeferredCommand(DWORD dwCommand, REFERENCE_TIME rtTimeStamp, DWORD dwContext);
        virtual void RemoveDeferredCommand(DWORD dwCommand);
        virtual void ServiceDeferredCommand(DWORD dwCommand, DWORD dwContext);
        HRESULT Initialize(void);
        __inline DWORD GetMaxLookahead(void);           /* ours */
        HRESULT GetStatus(LPDWORD pdwStatus);
        HRESULT SubmitPacket(LPCXMEDIAPACKET pPacket);  /* ours */
        HRESULT Discontinuity(void);
        void Flush(BOOL fKeepEnd);
        HRESULT Pause(DWORD dwPause);
        HRESULT Stop(REFERENCE_TIME rtTimeStamp, DWORD dwFlags);
    };

    /* ---------------------------------------------------------------- the settings of the device and of the voices */
    /* the listener, the room, and how much room for loud sums each output keeps */
    class CDirectSoundSettings : public CRefCount {
    public:
        DSEFFECTIMAGELOC m_EffectLocations;             /* 08 */
        BYTE m_abMixBinHeadroom[DSMIXBIN_COUNT];        /* 10  0 to 7 */
        DS3DLISTENERPARAMS m_3dParams;                  /* 30 */

        CDirectSoundSettings(void);
        void SetEffectImageLocations(LPCDSEFFECTIMAGELOC pImageLoc);
    };

    /* All that a program has set for a voice. CMcpxVoiceClient reads it whenever the chip needs it. */
    class CDirectSoundVoiceSettings : public CRefCount {
    public:
        DWORD m_dwFlags;                                /* 08 */
        DSWAVEFORMAT m_fmt;                             /* 0c */
        LONG m_lPitch;                                  /* 18 */
        LONG m_lVolume;                                 /* 1c  what the program asked for less m_dwHeadroom */
        DWORD m_dwHeadroom;                             /* 20  so much quieter the voice is played, in hundredths of a decibel: room for loud sums. DSBHEADROOM_... in dsapi.cpp */
        DWORD m_dwMixBinCount;                          /* 24 */
        BYTE m_abMixBins[8];                            /* 28  the outputs, DSMIXBIN_... */
        LONG m_alMixBinVolumes[DSMIXBIN_COUNT];         /* 30  by the number of the output, not by its place in m_abMixBins */
        CDirectSoundBuffer *m_pMixinBuffer;             /* b0  the voice that this one plays into. Always NULL here: nothing in this program connects two voices */
        DS3DSOURCEPARAMS *m_p3dParams;                  /* b4  only with DSBCAPS_CTRL3D, else NULL */
        DS3DVOICEDATA *m_p3dVoiceData;                  /* b8  ours */

        CDirectSoundVoiceSettings(void) {}
        virtual ~CDirectSoundVoiceSettings(void);
        HRESULT Initialize(DWORD dwFlags, LPCWAVEFORMATEX pwfxFormat, LPCDSMIXBINS pMixBins);
        __inline void SetVolume(LONG lVolume) { m_lVolume = lVolume - m_dwHeadroom; }
        BOOL SetFormat(LPCWAVEFORMATEX pwfxFormat, BOOL fAllowMixBins);
        void SetMixBins(LPCDSMIXBINS pMixBins);
        void SetMixBinVolumes(LPCDSMIXBINS pMixBins);
        void SetOutputBuffer(CDirectSoundBuffer *pMixinBuffer);
        void AddSubmixBin(DWORD dwMixBin);              /* ours */
    };

    class CDirectSoundBufferSettings : public CDirectSoundVoiceSettings {
    public:
        LPVOID m_pvBufferData;                          /* bc */
        DWORD m_dwBufferSize;                           /* c0 */
        DWORD m_dwPlayStart;                            /* c4  the part that is played, in bytes from the buffer's begin */
        DWORD m_dwPlayLength;                           /* c8 */
        DWORD m_dwLoopStart;                            /* cc  the part that repeats, in bytes from m_dwPlayStart */
        DWORD m_dwLoopLength;                           /* d0 */
        DWORD m_dwInputMixBin;                          /* d4 */
        DSBPOSITIONNOTIFY *m_paNotifies;                /* d8 */
        DWORD m_dwNotifyCount;                          /* dc */
        static const WAVEFORMATEX m_wfxMixDest;

        CDirectSoundBufferSettings(void) {}
        virtual ~CDirectSoundBufferSettings(void);
        HRESULT Initialize(LPCDSBUFFERDESC pdsbd);
        HRESULT SetBufferData(LPVOID pvBufferData, DWORD dwBufferBytes);
        void SetPlayRegion(DWORD dwPlayStart, DWORD dwPlayLength);
        __inline void SetLoopRegion(DWORD dwLoopStart, DWORD dwLoopLength);
        HRESULT SetNotificationPositions(DWORD dwNotifyCount, LPCDSBPOSITIONNOTIFY paNotifies);
    };

    class CDirectSoundStreamSettings : public CDirectSoundVoiceSettings {
    public:
        DWORD m_dwMaxAttachedPackets;                   /* bc */
        LPVOID m_lpfnCallback;                          /* c0  LPFNXMEDIAOBJECTCALLBACK */
        LPVOID m_lpvContext;                            /* c4  its first parameter */

        CDirectSoundStreamSettings(void) {}
        virtual ~CDirectSoundStreamSettings(void) {}
        HRESULT Initialize(LPCDSSTREAMDESC pdssd);
    };

    /* ADPCM has 64 samples in a block, everything else one. (Defined here and inline: the callers go on using what they read before the call.) */
    __inline DWORD CMcpxVoiceClient::BytesToSamples(DWORD dwBytes)
    {
        DWORD dwSamples = dwBytes / m_pSettings->m_fmt.nBlockAlign;

        if(m_pSettings->m_fmt.wFormatTag == WAVE_FORMAT_XBOX_ADPCM) {
            dwSamples *= 64;
        }
        return dwSamples;
    }
    __inline DWORD CMcpxVoiceClient::SamplesToBytes(DWORD dwSamples)
    {
        if(m_pSettings->m_fmt.wFormatTag == WAVE_FORMAT_XBOX_ADPCM) {
            return dwSamples / 64 * m_pSettings->m_fmt.nBlockAlign;
        } else {
            return dwSamples * m_pSettings->m_fmt.nBlockAlign;
        }
    }

    /* Two pieces of 32 samples each, but no less than a block of the format. */
    __inline DWORD CMcpxStream::GetMaxLookahead(void)
    {
        return max((DWORD)m_pSettings->m_fmt.wBitsPerSample * m_pSettings->m_fmt.nChannels / 8 * 32, m_pSettings->m_fmt.nBlockAlign) * 2;
    }

    /* ---------------------------------------------------------------- the voices and the device */
    /* what a buffer and a stream have in common */
    class CDirectSoundVoice : public CRefCount {
    public:
        CDirectSound *m_pDirectSound;                   /* 08 */
        CMcpxVoiceClient *m_pVoice;                     /* 0c */
        CDirectSoundVoiceSettings *m_pSettings;         /* 10 */
        LIST_ENTRY m_le3dVoice;                         /* 14  in CDirectSound::m_lst3dVoices; alone without DSBCAPS_CTRL3D */

        CDirectSoundVoice(CDirectSound *pDirectSound);
        virtual ~CDirectSoundVoice(void);
        void __stdcall Initialize(CMcpxVoiceClient *pVoice, CDirectSoundVoiceSettings *pSettings);
        HRESULT __stdcall SetFormat(LPCWAVEFORMATEX pwfxFormat);
        HRESULT __stdcall SetVolume(LONG lVolume);
        HRESULT __stdcall SetMixBins(LPCDSMIXBINS pMixBins);
        HRESULT __stdcall SetMixBinVolumes(LPCDSMIXBINS pMixBins);
        HRESULT __stdcall SetMaxDistance(FLOAT flMaxDistance, DWORD dwApply);
        HRESULT __stdcall SetMinDistance(FLOAT flMinDistance, DWORD dwApply);
        HRESULT __stdcall SetPosition(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
        HRESULT __stdcall SetVelocity(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
        HRESULT __stdcall SetDopplerFactor(FLOAT flDopplerFactor, DWORD dwApply);
        HRESULT __stdcall SetRolloffFactor(FLOAT flRolloffFactor, DWORD dwApply);
        HRESULT __stdcall CommitDeferredSettings(void);
    };

    /* The buffer of a program. The inline methods take the lock and leave the work to CDirectSoundVoice. */
    class CDirectSoundBuffer : public IDirectSoundBuffer, public CDirectSoundVoice {
    public:
        CDirectSoundBufferSettings *m_pSettings;        /* 1c */
        CMcpxBuffer *m_pBuffer;                         /* 20 */

        CDirectSoundBuffer(CDirectSound *pDirectSound) : CDirectSoundVoice(pDirectSound) {}
        virtual ~CDirectSoundBuffer(void);
        HRESULT __stdcall Initialize(LPCDSBUFFERDESC pdsbd);
        virtual DWORD __stdcall AddRef(void);
        virtual DWORD __stdcall Release(void);
        HRESULT __stdcall Play(DWORD dwReserved1, DWORD dwReserved2, DWORD dwFlags);
        HRESULT __stdcall PlayEx(REFERENCE_TIME rtTimeStamp, DWORD dwFlags);
        HRESULT __stdcall Stop(void);
        HRESULT __stdcall Pause(DWORD dwPause);
        HRESULT __stdcall GetStatus(LPDWORD pdwStatus);
        HRESULT __stdcall SetPlayRegion(DWORD dwPlayStart, DWORD dwPlayLength);
        HRESULT __stdcall SetLoopRegion(DWORD dwLoopStart, DWORD dwLoopLength);
        HRESULT __stdcall SetBufferData(LPVOID pvBufferData, DWORD dwBufferBytes);
        HRESULT __stdcall SetFormat(LPCWAVEFORMATEX pwfxFormat) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetFormat(pwfxFormat); }
        HRESULT __stdcall SetVolume(LONG lVolume) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetVolume(lVolume); }
        HRESULT __stdcall SetMixBins(LPCDSMIXBINS pMixBins) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetMixBins(pMixBins); }
        HRESULT __stdcall SetMixBinVolumes(LPCDSMIXBINS pMixBins) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetMixBinVolumes(pMixBins); }
        HRESULT __stdcall SetMaxDistance(FLOAT flMaxDistance, DWORD dwApply) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetMaxDistance(flMaxDistance, dwApply); }
        HRESULT __stdcall SetMinDistance(FLOAT flMinDistance, DWORD dwApply) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetMinDistance(flMinDistance, dwApply); }
        HRESULT __stdcall SetPosition(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetPosition(x, y, z, dwApply); }
        HRESULT __stdcall SetVelocity(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetVelocity(x, y, z, dwApply); }
        HRESULT __stdcall SetDopplerFactor(FLOAT flDopplerFactor, DWORD dwApply) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetDopplerFactor(flDopplerFactor, dwApply); }
        HRESULT __stdcall SetRolloffFactor(FLOAT flRolloffFactor, DWORD dwApply) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetRolloffFactor(flRolloffFactor, dwApply); }
    };

    class CDirectSoundStream : public IDirectSoundStream, public CDirectSoundVoice {       /* the voice begins at 04 */
    public:
        CDirectSoundStreamSettings *m_pSettings;        /* 20 */
        CMcpxStream *m_pStream;                         /* 24 */

        CDirectSoundStream(CDirectSound *pDirectSound);
        virtual ~CDirectSoundStream(void);
        HRESULT __stdcall Initialize(LPCDSSTREAMDESC pdssd);
        virtual ULONG __stdcall AddRef(void);
        virtual ULONG __stdcall Release(void);
        virtual HRESULT __stdcall GetInfo(LPXMEDIAINFO pInfo);
        virtual HRESULT __stdcall GetStatus(LPDWORD pdwStatus);
        virtual HRESULT __stdcall Process(LPCXMEDIAPACKET pInputPacket, LPCXMEDIAPACKET pOutputPacket);
        virtual HRESULT __stdcall Discontinuity(void);
        virtual HRESULT __stdcall Flush(void);
        HRESULT __stdcall Pause(DWORD dwPause);
        HRESULT __stdcall FlushEx(REFERENCE_TIME rtTimeStamp, DWORD dwFlags);
        HRESULT __stdcall SetVolume(LONG lVolume) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetVolume(lVolume); }
        HRESULT __stdcall SetMixBinVolumes(LPCDSMIXBINS pMixBins) { ENTER_EXTERNAL_METHOD(); return CDirectSoundVoice::SetMixBinVolumes(pMixBins); }
    };

    class CDirectSound : public IDirectSound, public CRefCount {
    public:
        static CDirectSound *m_pDirectSound;
        CDirectSoundSettings *m_pSettings;              /* 08 */
        CMcpxAPU *m_pDevice;                            /* 0c */
        LIST_ENTRY m_lst3dVoices;                       /* 10  all voices with DSBCAPS_CTRL3D */
        LPDIRECTSOUNDBUFFER m_apKeepAliveBuffers[4];    /* 18  silent voices that keep all outputs of the chip open */
        LPVOID m_pvSilence;                             /* 28  ours: what they play */

        CDirectSound(void);
        virtual ~CDirectSound(void);
        virtual DWORD __stdcall AddRef(void);
        virtual DWORD __stdcall Release(void);
        HRESULT __stdcall Initialize(void);
        HRESULT __stdcall CreateSoundBuffer(LPCDSBUFFERDESC pdsbd, LPDIRECTSOUNDBUFFER *ppBuffer, LPUNKNOWN pUnkOuter);
        HRESULT __stdcall CreateSoundStream(LPCDSSTREAMDESC pdssd, LPDIRECTSOUNDSTREAM *ppStream, LPUNKNOWN pUnkOuter);
        HRESULT __stdcall DownloadEffectsImage(LPCVOID pvImageBuffer, DWORD dwImageSize, LPCDSEFFECTIMAGELOC pImageLoc, LPDSEFFECTIMAGEDESC *ppImageDesc);
        HRESULT __stdcall SetDopplerFactor(FLOAT flDopplerFactor, DWORD dwApply);
        HRESULT __stdcall SetRolloffFactor(FLOAT flRolloffFactor, DWORD dwApply);
        HRESULT __stdcall SetOrientation(FLOAT xFront, FLOAT yFront, FLOAT zFront, FLOAT xTop, FLOAT yTop, FLOAT zTop, DWORD dwApply);
        HRESULT __stdcall SetPosition(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
        HRESULT __stdcall SetVelocity(FLOAT x, FLOAT y, FLOAT z, DWORD dwApply);
        HRESULT __stdcall SetI3DL2Listener(LPCDSI3DL2LISTENER pds3dl, DWORD dwApply);
        HRESULT __stdcall CommitDeferredSettings(void);
        HRESULT __stdcall SynchPlayback(void);
        void __stdcall DoWork(void);
    };
}
#endif
