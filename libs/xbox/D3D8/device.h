/* The device of Direct3D: CDevice holds all that the library remembers between two calls, and inside it CMiniport is the part that talks to the registers of
   the graphics chip. Every file of this folder includes this header. There is one device, g_Device; D3D__pDevice points to it, or is NULL while there is none
   (direct3d.cpp).
   How drawing works, and the words that the comments use:
   - "The chip" is the console's graphics chip, the NV2A; "the processor" is the CPU. Both work in the same memory.
   - A function that sets or draws something writes commands for the chip into the push buffer, a ring of memory: StartPush gives the place for the next
     command, EndPush says where the commands end (pusher.h, pusher.cpp). KickOff tells the chip how far it may read. So a call returns long before the chip
     has done the work.
   - A mark (a fence) is a number that the chip writes back into memory when it comes to it. D3DResource::Lock holds the number of the mark after which the chip
     is done with the resource (pusher.cpp, resource.cpp).
   - Many states are only noted down, with a bit in D3D__DirtyFlags, and sent before the next drawing (state.cpp, lazystate.cpp). The game's own code writes
     these variables too (xbox/include/xbox_d3d.h).
   - What no command can do, the interrupt does: a "software method" is a command that makes the chip interrupt the processor (interrupt.cpp).
   - PFIFO is the part of the chip that fetches the commands, PGRAPH the one that carries them out (miniport.h).
   Offsets are the program's; the names come from the reference (D3D/device.h), but for those marked as ours. */
#ifndef D3D8_DEVICE_H
#define D3D8_DEVICE_H
#include "segments.h"
#include "d3d8types.h"

extern "C" void *__cdecl memcpy(void *, const void *, unsigned int);
extern "C" void *__cdecl memset(void *, int, unsigned int);
#pragma intrinsic(memcpy, memset)

typedef volatile DWORD *PPUSH;              /* a place in the push buffer */
struct D3DPalette;                          /* so that a "struct D3DPalette *" in namespace D3D means the one of the game */
struct D3DPushBuffer;

/* m_StateFlags; state.h has three more */
#define STATE_FOGSOURCEZ 0x0002             /* the projection has no perspective, so for transformed vertices fog is counted from z and not from w (vshader.cpp) */
#define STATE_RECORDING 0x0004              /* ours: the commands go into a push buffer of the game's (m_pRecording). Nothing in this program sets it */
#define STATE_PUREDEVICE 0x0010             /* D3DCREATE_PUREDEVICE: no copy is kept of the shaders and of most of their constants, and present.cpp does not trust that of the simple states. The game does not ask for it */
#define STATE_STAGESUSESPECULAR 0x0040      /* ours: a texture stage reads the specular color */
#define STATE_FLIPSTALLPENDING 0x0100       /* the command that waits for the flip is sent when the game next draws into the back buffer (SetRenderTarget) */
#define STATE_IN_BEGIN 0x0800               /* ours: between the command that begins a drawing and the one that ends it; no mark may be set there */
#define STATE_KICKOFF_AFTER_END 0x1000      /* ours: a mark is wanted as soon as the drawing has ended */
#define STATE_NO_CHIP 0x2000                /* ours: nothing is sent to the chip, everything counts as done at once (g_NoChip) */
#define STATE_COPYSWAP 0x4000               /* a swap copies the back buffer into the shown one; without it the buffers change places */
#define STATE_BUMPENVMAP 0x10000            /* ours: a texture stage shifts the coordinates of the next one (D3DTOP_BUMPENVMAP) */

/* D3D__DirtyFlags: what must be sent to the chip again before the next drawing. SetState (lazystate.cpp) sends it and clears the bits; the others are in
   state.h. The names are ours */
#define D3DDIRTYFLAG_LIGHTS 0x1000          /* whether there is lighting, and the material */
#define D3DDIRTYFLAG_LIGHT0 0x10000         /* the first of the eight lights; the others in the next seven bits */
#define D3DDIRTYFLAG_EACH_LIGHT 0xff0000
#define D3DDIRTYFLAG_ALL_LIGHTING (D3DDIRTYFLAG_EACH_LIGHT | D3DDIRTYFLAG_LIGHTS)

/* m_CurrentAvInfo: what the television is shown. A television of the old kind draws the odd and the even lines of a frame in turn; each half is a "field". */
#define AV_PACK_MASK 0x000000ff             /* the number of the cable */
#define AV_FLAGS_60HZ 0x00400000            /* ours: 60 fields or frames a second */
#define AV_FLAGS_INTERLACED 0x00200000      /* in fields; the buffer holds a whole frame, both fields */
#define AV_FLAGS_FIELD 0x01000000           /* in fields; the buffer holds only half the lines */

/* CMiniport::m_VBlankTime, in nanoseconds */
#define VBLANK_TIME_60HZ 16683350           /* 59.94 a second */
#define VBLANK_TIME_50HZ 20000000

/* AvSendTVEncoderOption: what the kernel is asked to do with the television encoder */
#define AV_OPTION_BLANK_SCREEN 9
#define AV_OPTION_FLICKER_FILTER 11
#define AV_OPTION_ENABLE_LUMA_FILTER 14
#define AV_OPTION_GUESS_FIELD 15            /* answers which field is shown now */

struct LIST_ENTRY { LIST_ENTRY *Flink, *Blink; };
#define InitializeListHead(pHead) ((pHead)->Flink = (pHead)->Blink = (pHead))
struct DISPATCHER_HEADER { BYTE Type, Absolute, Size, Inserted; LONG SignalState; LIST_ENTRY WaitListHead; };    /* in every kernel object that one can wait for */
struct KEVENT { DWORD Header; LONG SignalState; void *WaitListHead[2]; };       /* the same as DISPATCHER_HEADER, with the four bytes in one word */
#define KEVENT_HEADER(p) ((DISPATCHER_HEADER *)(p))
enum { NotificationEvent, SynchronizationEvent };
#define UserRequest 6                       /* KeWaitForSingleObject: why the thread waits, and in what mode */
#define UserMode 1
typedef BYTE KIRQL;
struct KDPC { BYTE Kernel[0x1c]; };                 /* a call that the kernel makes later, outside the interrupt. Its fields are the kernel's own business */
struct KINTERRUPT { BYTE Kernel[0x70]; };
struct HAL_SHUTDOWN_REGISTRATION { void (WINAPI *NotificationRoutine)(HAL_SHUTDOWN_REGISTRATION *); LONG Priority; LIST_ENTRY ListEntry; };

struct D3DGAMMARAMP { BYTE red[256], green[256], blue[256]; };

namespace D3D {

struct PixelShader { DWORD RefCount, Flags; D3DPIXELSHADERDEF *pPSDef; };           /* only pPSDef (+8) is read here, the names of the others are not proven */

/* VertexShader::Flags; state.h has the others */
#define VERTEXSHADER_PASSTHROUGH 0x02       /* ours: the vertices are transformed already (D3DFVF_XYZRHW); a small program of the library's own hands them on (vshader.cpp) */
/* Where one of the sixteen attributes of a vertex comes from (position, normal, color ...: D3DVSDE_ in state.h). The members' names are ours */
struct VertexSlot {
    DWORD StreamNumber;                     /* +0: which of the vertex buffers set with D3DDevice_SetStreamSource */
    DWORD Offset;                           /* +4: in bytes from the start of the vertex */
    DWORD SizeAndType;                      /* +8: D3DVSDT_ (state.h), the same number that the chip wants; D3DVSDT_NONE if the vertex does not have it */
    BYTE TesselationType;                   /* +c: 1 a normal, 2 a coordinate made for the tesselator. Nothing in this program reads this and the next */
    BYTE TesselationSource;                 /* +d: the attribute it is made from */
};
struct VertexShader {
    DWORD RefCount;
    DWORD Flags;                            /* +4: VERTEXSHADER_ */
    DWORD ProgramSize;                      /* +8: in instructions of four words */
    DWORD ProgramAndConstantsDwords;        /* +c: the length of the last member */
    DWORD Dimensionality;                   /* +10, ours: how many numbers each of the four texture coordinates has, a byte for each; only without a program of the game */
    VertexSlot Slot[16];                    /* +14, ours */
    DWORD ProgramAndConstants[1];           /* +114: ready commands that load both into the chip, then a 0. The memory goes on behind the structure */
};

struct OBJECTINFO {                         /* something that commands can name by a number: a stretch of memory, or an object that draws or copies */
    DWORD Handle;                           /* the number, chosen by Direct3D (dxgcreate.cpp) */
    WORD Unknown4;
    WORD Engine;                            /* 1: PGRAPH works with it; 0: a stretch of memory */
    DWORD ClassNum;                         /* what kind of thing: the classes in miniport.h */
    DWORD Instance;                         /* where its description lies in the chip's own memory, in units of 16 bytes */
};

/* The part of the device that talks to the registers of the chip and to the television. In the device at +1c28. The members HalMc.., HalFb.., HalDac..,
   HalGr.., HalFifo.. are named after the part of the chip that they serve: all of it, the memory, the television output, PGRAPH, PFIFO. */
class CMiniport {
public:
    void *m_RegisterBase;                   /* +0: where the chip's registers begin in the processor's memory, 0xfd000000 */
    ULONG m_SurfacePitch;                   /* +4: of the shown buffer, in bytes */
    ULONG m_DisplayMode;                    /* +8: the kernel's number for what the television is shown (g_DisplayModes in mpmode.cpp) */
    D3DFORMAT m_Format;                     /* +c: of the shown buffer */
    DWORD m_Unknown10;                      /* +10 */
    KINTERRUPT m_InterruptObject;           /* +14 */
    KDPC m_DpcObject;                       /* +84 */
    BOOL m_InterruptsOn;                    /* +a0, ours: 0 until everything is set up; the interrupt then does nothing */
    BOOL m_DpcPending;                      /* +a4, ours: ServiceInterrupt has seen to the start address; ServiceDpc has yet to do the rest */
    ULONG m_ChipId;                         /* +a8, ours */
    ULONG m_MemorySize;                     /* +ac, ours: in bytes */
    ULONG m_Unknownb0;
    ULONG m_PmcIntrEn0;                     /* +b4, ours: what is written into NV_PMC_INTR_EN_0 to let the chip interrupt: 1 */
    ULONG m_Unknownb8;
    ULONG m_CrystalFreq;                    /* +bc, ours: 16.67 million; what it is, is a guess */
    ULONG m_ChipRevision;                   /* +c0, ours */
    ULONG m_MemoryClock;                    /* +c4, ours: in Hz, worked out from the four numbers of each clock below */
    ULONG m_VideoClock;                     /* +c8, ours */
    ULONG m_CoreClock;                      /* +cc, ours */
    struct CLOCK { ULONG M, N, O, P; };     /* crystal * N / (O << P) / M */
    CLOCK m_MemoryPll, m_VideoPll, m_CorePll;       /* +d0, +e0, +f0, ours */
    ULONG m_FifoChID;                       /* +100: the channel in use. A channel is one push buffer with the state that belongs to it. Direct3D counts two and uses number 0 */
    ULONG m_FifoDmaChannels;                /* +104, ours: one bit for each channel whose commands the chip fetches from memory by itself */
    ULONG m_FifoOpenChannels;               /* +108, ours: one bit for each channel that has been opened */
    ULONG m_GrCtxInstance;                  /* +10c, ours: the piece of the chip's own memory for the state of PGRAPH, in units of 16 bytes */
    ULONG m_Unknown110;
    BYTE pad00[0x118 - 0x114];
    ULONG m_Unknown118;
    ULONG m_FifoIntrEn0;                    /* +11c: which interrupts PFIFO may give */
    ULONG m_FifoRetryCount;                 /* +120 */
    ULONG m_Unknown124;
    ULONG m_FifoContextAddr;                /* +128, ours: where in the chip's own memory the state of PFIFO is kept, 64 bytes for a channel */
    ULONG m_FifoRunoutAddr;                 /* +12c, ours: where commands go that the chip could not take */
    ULONG m_FifoHashAddr;                   /* +130, ours: the table by which the chip finds an object from its number */
    ULONG m_GrChID;                         /* +134, ours: the channel whose state PGRAPH holds, NUM_FIFOS_NV20 if none */
    ULONG m_GrCtxTable[2];                  /* +138: where in the chip's own memory PGRAPH's state of each channel is kept */
    ULONG m_GrCtxTableBase;                 /* +140: the same table for the chip, in the chip's own memory */
    ULONG m_GrCurrentObjects3d[2];          /* +144: the 3D object of each channel, 0 if it has none */
    ULONG m_SavedPfbCfg[2];                 /* +14c, ours: four registers as they were before Direct3D came */
    ULONG m_SavedPmcEnable;                 /* +154, ours */
    ULONG m_SavedPmcIntrEn0;                /* +158, ours */
    ULONG m_Unknown15c;
    ULONG m_FreeInstAddr;                   /* +160: from here on the chip's own memory is free, in units of 16 bytes */
    HAL_SHUTDOWN_REGISTRATION m_ShutdownRegistration;   /* +164 */
    struct FLIP { volatile BOOL Pending; volatile ULONG VBlank; volatile ULONG Offset; } m_Flips[2];     /* +174, ours: buffers that wait to be shown, when, and where they lie */
    void (__cdecl *m_pSwapCallback)(D3DSWAPDATA *);         /* +18c: functions of the game's. Nothing in this program sets them */
    void (__cdecl *m_pVBlankCallback)(D3DVBLANKDATA *);     /* +190 */
    KEVENT m_VerticalBlankEvent;            /* +194: set with each vertical blank, for D3DDevice_BlockUntilVerticalBlank */
    KEVENT m_BusyBlockEvent;                /* +1a4: set when the chip comes to a mark that BlockOnTime sleeps for */
    ULONG m_CurrentAvInfo;                  /* +1b4: AV_FLAGS_ and the cable and the standard, from g_DisplayModes */
    BOOL m_FirstFlip;                       /* +1b8: the mode is chosen but not switched on; the first swap does that (SwapFirstFlip in present.cpp) */
    ULONG m_VBlankFlipCount;                /* +1bc: flips that have been shown */
    ULONG m_VBlankCount;                    /* +1c0: vertical blanks so far. The vertical blank is the pause of the television between two frames or fields */
    ULONG m_NextSwapVBlank;                 /* +1c4, ours: the vertical blank in which the swap after the last one falls due */
    ULONG m_LastSwapVBlank;                 /* +1c8, ours: the one in which the last swap is shown */
    ULONG m_FlipCount;                      /* +1cc, ours: flips that were asked for; m_VBlankFlipCount of them have been shown */
    ULONG m_OddField;                       /* +1d0, ours: which field is being drawn */
    ULONG m_VBlankClocks;                   /* +1d4, ours: clock cycles of the processor between the last two vertical blanks */
    ULONG m_LastVBlankClock;                /* +1d8, ours */
    D3DGAMMARAMP m_GammaRamp[2];            /* +1dc */
    BOOL m_GammaRampChanged[2];             /* +7dc, ours */
    ULONG m_GammaRampIndex;                 /* +7e4, ours: the ramp that SetVideoMode has loaded and DebugGet hands out. Nothing in this program changes it, so it is 0 */
    DWORD m_Unknown7e8;
    ULONG m_GraphicsDebugOther[5];          /* +7ec, ours: more of the registers below, in the order in which they are written */
    ULONG m_GraphicsDebug0;                 /* +800, ours: what stands in two registers of PGRAPH, for the render states ROPZREAD, ROPZCMPALWAYSREAD and DONOTCULLUNCOMPRESSED */
    ULONG m_GraphicsDebug1;                 /* +804, ours */
    ULONG m_GraphicsDebugMore[4];           /* +808, ours */
    BOOL m_TimerInterruptOn;                /* +818, ours */
    DWORD m_Unknown81c;
    LONGLONG m_VBlankTime;                  /* +820, ours: 0, or how long a frame lasts in nanoseconds, if the chip's timer makes the vertical blanks and not the television (SetVideoMode) */
    ULONGLONG m_NextVBlankTime;             /* +828, ours: when the timer makes the next one */
    ULONGLONG m_AlarmTime[2];               /* +830, ours: the two times at which the timer is to interrupt, 0 if not wanted */
    ULONG m_NextAlarm;                      /* +840, ours: which of the two comes first; -1 until the first is set */
    ULONG m_CallbackAlarm;                  /* +844, ours: which of the two is for m_pTimerCallback, -1 if none; the other is for the next vertical blank */
    void (__cdecl *m_pTimerCallback)(DWORD);    /* +848: called once at its alarm. Nothing in this program sets it */
    DWORD m_TimerContext;                   /* +84c */

    BOOL SetTile(ULONG Index, ULONG Offset, ULONG Size, ULONG Pitch, ULONG Flags, ULONG ZStartTag, ULONG ZOffset);     /* ours: 0x1856bb */
    BOOL ClearTile(ULONG Index, ULONG ZOffset);     /* ours: 0x1858a9 */
    BOOL IsFlipPending();
    HRESULT SetVideoMode(DWORD Width, DWORD Height, DWORD RefreshRate, DWORD Flags, D3DFORMAT Format, DWORD PresentationInterval, DWORD Pitch);
    void FirstFlip();                       /* ours: 0x185512 */
    DWORD GetRefreshRate();                 /* ours: 0x1803b0 */
    static DWORD WINAPI GetPresentFlagsFromAvInfo(DWORD AvInfo);
    static DWORD WINAPI GetDisplayCapabilities();

    ULONG ReserveInstMem(ULONG blocks);
    void InitGammaRamp(ULONG RampNo);
    BOOL BindToChannel(OBJECTINFO *Object);
    void GetAddressInfo(void *pLinearAddress, void **ppAddress, ULONG *pAddressSpace, BOOL IsAlias);
    BOOL CreateCtxDmaObject(ULONG Dma, ULONG ClassNum, void *Base, ULONG Limit, OBJECTINFO *Object);
    BOOL CreateGrObject(ULONG Handle, ULONG ClassNum, OBJECTINFO *Object);
    ULONG ServiceGrInterrupt();
    ULONG VBlank();
    void HalVideoControlInit();
    void HalGrControlInit();

    /* mpcore.cpp; the names are ours */
    BOOL OpenChannel(ULONG ClassNum, void *pUnused, OBJECTINFO *DataObject, ULONG Unused, void **ppChannel);     /* 0x184fcf */
    BOOL MapRegisters();                    /* 0x185066 */
    BOOL ReadChipInfo();                    /* 0x185091 */
    BOOL InitEngines();                     /* 0x1850d2 */
    BOOL LoadEngines();                     /* 0x185155 */
    void FinishFifo(void *RegisterBase);    /* written in place where it is used */
    void StopFifo(ULONG *pSavedState);      /* 0x1853a6 */
    ULONGLONG GetTimer();                   /* 0x185411 */
    void EnableTimerInterrupt(BOOL Enable); /* 0x185426 */
    void SetTimerAlarm(ULONGLONG Time, BOOL IsAbsolute);    /* 0x185444 */
    BOOL InitHardware();                    /* 0x185559 */
    void ShutdownEngines();                 /* 0x18596b */
    ULONG ServiceFifoInterrupt();           /* 0x18b770 */
    void HalMcControlInit();                /* 0x18bab0 */
    void HalFbControlInit();                /* 0x18bc17 */
    void HalDacControlInit();               /* 0x18bd15 */
    void HalFifoControlInit();              /* 0x18be4a */
    void HalFifoOpenChannel(ULONG Trigger, ULONG Size, ULONG Requests, OBJECTINFO *DataObject);     /* 0x18c142 */
    void HalGrLoadChannelContext(ULONG ChID);       /* 0x18cd5c */
    void HalGrControlLoad();                /* 0x18cf00 */
    void HalDacSetStart(ULONG Offset);      /* 0x1892b5 */
    void HalDacLoadGammaRamp(CONST D3DGAMMARAMP *pRamp);    /* 0x189337 */
    ULONG ReadClock();                      /* 0x18af40 */
    ULONG ShowDueFlips();                   /* 0x18b070 */
    ULONG ServiceTimerInterrupt();          /* 0x18b260 */
    void ServiceSoftwareMethod(ULONG Data); /* 0x18b450 */
    void ReadField();                       /* written in place where it is used */

    void HalGrIdle();
    void HalGrUnloadChannelContext(ULONG ChID);
    void HalFifoContextSwitch(ULONG ChID);
    void HalFifoHashAdd(ULONG Entry, ULONG Handle, ULONG ChID, ULONG Instance, ULONG Engine);
    void HalDacLoad();
    void HalGrInitObjectContext(ULONG Instance, ULONG ClassNum);
    void HalGrInit3d();
    void HalFifoControlLoad();
};

/* A mark in the push buffer: its number, which the chip writes into *m_pGpuTime when it comes there, and where it stands. */
struct PUSHMARK { DWORD Time; DWORD Push; };

/* A recorded push buffer that the running one jumps into. When the chip has come back from it, it interrupts the processor (a software method), and
   FinishPushRuns in debug.cpp does what these fields say. The functions that start such a run and fill the fields are not in this program, so what the fields
   are for is a guess from what FinishPushRuns does with them. */
struct PUSHRUN {
    DWORD Jump;                             /* +0: an address, and what the bits below say */
    PUSHRUN *pNext;                         /* +4: the next one that has waited; -1 if this one does not wait */
    DWORD *pReturn;                         /* +8: where a jump to that address is written */
    DWORD *pRepairs;                        /* +c: what is written into the recording: number of bytes, place, the bytes; and again until -1 */
    BYTE *pList;                            /* +10: the recording that is repaired */
};
#define PUSHRUN_ADDRESS_MASK 0x0fffffff
#define PUSHRUN_REPAIR 0x20000000           /* write pRepairs into the recording */
#define PUSHRUN_WAITING 0x40000000
#define PUSHRUN_KEEP 0x80000000

/* A light as the game gave it, and behind it what was worked out from that. Its names are ours. Nothing in this program switches a light on */
struct LIGHT : D3DLIGHT8 {
    DWORD Index;                            /* +68: not read here */
    D3DVECTOR WorldDirection;               /* +6c: from the lit thing towards the light; so at least LazySetLights takes it for a directional light */
    D3DVECTOR SpotFalloff;                  /* +78: how a spotlight fades towards its rim, three numbers for the chip */
    float SpotScale, SpotOffset;            /* +84 */
};

/* For vertices that the processor sends itself: a run of words to send, then so many bytes to leave out (CDevice::SetStateUP). */
struct VERTEXRUN { DWORD Dwords; LONG Skip; };

class CDevice {
public:
    PPUSH m_pPush;                          /* +0: where the next command goes */
    PPUSH m_pPushLimit;                     /* +4: from here on D3DDevice_MakeSpace must be called first */
    DWORD m_StateFlags;                     /* +8: STATE_ */
    DWORD m_TextureFormatKey[4];            /* +c, ours: the bits of each texture's format that the settings of its stage depend on: KEY_ in state.h */
    DWORD m_IndexBase;                      /* +1c: added to every index */
    DWORD m_IndexBaseSet;                   /* +20, ours: the one that is in the addresses of the streams that the chip has now */
    PPUSH m_pPushBase;                      /* +24, ours: the start of the push buffer */
    PPUSH m_pPushEnd;                       /* +28, ours */
    DWORD m_CpuTime;                        /* +2c: the number of the mark that is written next; it goes up by two */
    volatile DWORD *m_pGpuTime;             /* +30: the last mark that the chip has passed; the chip itself writes it */
    DWORD m_Segment;                        /* +34, ours: the last entry written in m_pSegments */
    DWORD m_SegmentMask;                    /* +38, ours: the number of entries, a power of two, less one */
    DWORD m_Unknown3c;                      /* +3c: set to 0 with every mark */
    DWORD m_WrapCount;                      /* +40, ours: how often the push buffer has started again from its beginning */
    DWORD m_WrapSize;                       /* +44, ours: how many bytes of it were in use the last time that happened */
    PUSHMARK *m_pSegments;                  /* +48, ours: marks far apart, one for each piece that the chip was told of. A ring */
    BYTE pad11[0x50 - 0x4c];
    LONG m_PushRunsPending;                 /* +50, ours: recorded push buffers that the chip has not come back from */
    BYTE pad111[0x5c - 0x54];
    DWORD m_ReadAddress;                    /* +5c, ours: the last known place where the chip reads */
    DWORD m_ReadWrapCount;                  /* +60, ours: m_WrapCount at that place */
    PUSHMARK m_Marks[64];                   /* +64, ours: the last 64 marks. A ring */
    PUSHRUN m_PushRuns[64];                 /* +264, ours */
    struct D3DPushBuffer *m_pRecording;     /* +764, ours: with STATE_RECORDING the commands go into this push buffer of the game's */
    DWORD m_RecordedSize;                   /* +768, ours */
    BYTE pad13[0x770 - 0x76c];
    PPUSH m_pPushWhileRecording;            /* +770, ours: where the chip's own commands ended when it began */
    DWORD m_TextureControl0[4];             /* +774, ours: the value of NV097_SET_TEXTURE_CONTROL0 for each stage as LazySetTextureState last worked it out */
    PixelShader *m_pPixelShader;            /* +784 */
    DWORD m_PixelShaderFinalCombiner;       /* +788, ours: not 0 if the pixel shader sets the final combiner itself */
    DWORD m_AdjustTextureModes;             /* +78c, ours: the pixel shader wants its texture modes fitted to the textures that are set */
    DWORD m_PSTextureModes;                 /* +790: PS_TEXTUREMODES_ (lazystate.cpp), five bits for each stage */
    VertexShader *m_pVertexShader;          /* +794 */
    DWORD m_VertexShaderHandle;             /* +798: what the game gave D3DDevice_SetVertexShader */
    DWORD m_VertexShaderStart;              /* +79c: the first instruction of the program in the chip's memory for programs */
    D3DIndexBuffer *m_pIndexBuffer;         /* +7a0 */
    void *m_pUnknown7a4;                    /* +7a4: memory that is given back at the end */
    BYTE pad3[0x7ac - 0x7a8];
    struct LIGHT *m_pEnabledLights[8];      /* +7ac, ours: the lights that the chip has */
    DWORD m_LightEnableMask;                /* +7cc, ours: the value of NV097_SET_LIGHT_ENABLE_MASK */
    DWORD m_ColorMaterial;                  /* +7d0, ours: which colors of the material come from the vertex instead */
    void *m_pCaptureTextures[64];           /* +7d4, ours: memory of images that is given back at the end; nothing in this program fills it */
    DWORD m_CaptureCommand;                 /* +8d4, ours: what a tool on another computer asks for, CAPTURE_ (capture.cpp) */
    DWORD m_CaptureFlags;                   /* +8d8, ours: CAPTURE_IS_ */
    void *m_pCaptureBuffer;                 /* +8dc, ours: shared with the other computer */
    BYTE pad4[0x934 - 0x8e0];
    BYTE *m_NvBase;                         /* +934: the chip's registers, the same as m_Miniport.m_RegisterBase */
    DWORD m_Unknown938;                     /* +938: CreateDevice sets it to 1 */
    float m_WNear;                          /* +93c: w of the nearest and of the farthest point that is drawn, read out of the projection (D3DDevice_SetTransform) */
    float m_WFar;                           /* +940 */
    float m_InverseWFar;                    /* +944 */
    float m_ZScale;                         /* +948: the largest depth that the depth buffer can hold */
    DWORD m_ZPitch;                         /* +94c, ours: of the depth buffer, in bytes; the last one stays if there is none */
    DWORD m_TexGenReflection;               /* +950, ours: one bit for each texture stage whose coordinates are made from the normal or the reflection */
    DWORD m_ClipWidth;                      /* +954, ours: the part of the render target that is drawn to, in pixels */
    DWORD m_ClipHeight;                     /* +958, ours */
    float m_SuperSampleScaleX;              /* +95c: the game's coordinates times this are the pixels that the chip draws (CommonSetMultiSampleModeAndScale) */
    float m_SuperSampleScaleY;              /* +960 */
    float m_SuperSampleScale;               /* +964: the smaller of the two, for points, lines and mipmaps */
    float m_SuperSampleLODBias;             /* +968: added to the choice of the mipmap level */
    float m_AntiAliasScaleX;                /* +96c: how many times larger the back buffer is than the shown one */
    float m_AntiAliasScaleY;                /* +970 */
    BYTE pad6[0x980 - 0x974];
    D3DMATRIX m_ProjectionViewportTransform;    /* +980: from camera space to pixels and depth */
    BYTE pad61[0xbc8 - 0x9c0];
    DWORD m_VertexDwords;                   /* +bc8, ours: words of one vertex that are sent when the processor sends the vertices itself */
    LONG m_FirstRunOffset;                  /* +bcc, ours: where in the vertex the first run begins */
    LONG m_LastRunSkip;                     /* +bd0, ours: from the end of the last run to the first run of the same vertex, less than 0 */
    VERTEXRUN m_VertexRuns[16];             /* +bd4, ours */
    DWORD m_VertexRunCount;                 /* +c54, ours */
    BYTE pad62[0xc60 - 0xc58];
    D3DMATRIX m_Transform[10];              /* +c60: 0 the view, 1 the projection, 2 to 5 the texture stages, 6 to 9 the world matrices */
    D3DVIEWPORT8 m_Viewport;                /* +ee0 */
    float m_ScreenSpaceOffsetX;             /* +ef8: added to every pixel position; KELVIN_BORDER is in it (D3DDevice_SetScreenSpaceOffset) */
    float m_ScreenSpaceOffsetY;             /* +efc */
    D3DMATERIAL8 m_Materials[2];            /* +f00: for the front, and for the back of a surface */
    D3DBaseTexture *m_Textures[4];          /* +f88 */
    struct D3DPalette *m_Palettes[4];       /* +f98 */
    BYTE pad8[0x10a8 - 0xfa8];
    DWORD m_VertexShaderProgramSlots[136][4];   /* +10a8. The length is the reference's, not checked */
    DWORD m_ShaderConstantMode;             /* +1928: D3DSCM_ (state.h) without D3DSCM_NORESERVEDCONSTANTS */
    DWORD m_CopyRectColorFormat;            /* +192c, ours: 0 if the game did not choose one */
    DWORD m_CopyRectOperation;              /* +1930, ours */
    DWORD m_CopyRectOther[6];               /* +1934, ours: the rest of what the game can choose for copying rectangles */
    DWORD m_CopyRectRop[8];                 /* +194c, ours */
    DWORD m_MultiSampleType;                /* +196c: MULTISAMPLE_ (dxgcreate.cpp) */
    DWORD m_SwapEffect;                     /* +1970 */
    DWORD m_SwapTime[2];                    /* +1974: the marks at the end of the last two frames, by m_SwapCount & 1 */
    BYTE pada[0x19fc - 0x197c];
    void (__cdecl *m_pBlockCallback)(DWORD Flags);  /* +19fc, ours: called when the processor waits for the chip. Nothing in this program sets it */
    DWORD m_BlockTime;                      /* +1a00, ours: the mark that it waits for */
    D3DSurface *m_pRenderTarget;            /* +1a04 */
    D3DSurface *m_pZBuffer;                 /* +1a08 */
    DWORD m_SurfaceFormat;                  /* +1a0c, ours: the value of NV097_SET_SURFACE_FORMAT without the bits for anti-aliasing */
    DWORD m_FrameBufferCount;               /* +1a10: the back buffers and the shown one, together */
    D3DSurface *m_pFrameBuffer[3];          /* +1a14: 0 is drawn to, 1 is shown, 2 (if there are three) waits */
    D3DSurface *m_pAutoDepthBuffer;         /* +1a20 */
    D3DSurface m_BufferSurfaces[3];         /* +1a24: what m_pFrameBuffer points to */
    D3DSurface m_DepthStencilSurface;       /* +1a6c */
    void *m_pFrameBufferBase;               /* +1a84: the memory of the buffers */
    void *m_pCopyBufferBase;                /* +1a88, ours: the memory of the shown buffers, if a swap copies into them */
    void *m_pAutoDepthBufferBase;           /* +1a8c */
    D3DSurface *m_pSaveRenderTarget;        /* +1a90: these four are for the time in which a swap draws its own rectangle (present.cpp) */
    D3DSurface *m_pSaveZBuffer;             /* +1a94 */
    D3DBaseTexture *m_pSaveTexture[4];      /* +1a98 */
    D3DVIEWPORT8 m_SaveViewport;            /* +1aa8 */
    D3DTILE m_Tiles[8];                     /* +1ac0 */
    D3DRECT m_Scissors[8];                  /* +1b80 */
    DWORD m_ScissorCount;                   /* +1c00 */
    BOOL m_ScissorExclusive;                /* +1c04: draw outside the rectangles */
    float m_ZClipMin, m_ZClipMax;           /* +1c08, ours: what is nearer or farther is not drawn; this pair if the chip transforms by itself */
    float m_ZClipMinShader, m_ZClipMaxShader;   /* +1c10, ours: the same if a program does, be it the game's or the library's for transformed vertices */
    DWORD m_ZClipFixed;                     /* +1c18, ours: bit 0, 1: the first or the second pair is not to be worked out here. Nothing in this program sets a bit */
    DWORD m_Unknown1c1c;                    /* +1c1c: only DebugGet (d3dbase.cpp) reads it */
    struct CHANNEL { DWORD Unused[16]; volatile DWORD Put; volatile DWORD Get; } *m_pChannel;     /* +1c20, ours: our channel's registers: how far PFIFO may read, and where it is */
    BYTE pade[4];
    CMiniport m_Miniport;                   /* +1c28 */
    ULONG m_SwapCount;                      /* +2478: swaps asked for so far */
    DWORD m_DmaColor, m_DmaZeta, m_DmaCopy; /* +247c: OBJECTINFO::Instance of three stretches of memory (Init in dxgcreate.cpp) */
    void *m_pNotifierMemory;                /* +2488: m_pGpuTime, m_pNotifiers and m_pSemaphore lie in it, 32 bytes each */
    DWORD *m_pSemaphore;                    /* +248c */
    DWORD *m_pNotifiers;                    /* +2490 */
    BYTE padf[0x24a0 - 0x2494];
    HRESULT Init(D3DPRESENT_PARAMETERS *pParams);
    void UnInit();

    void KickOff();
    HRESULT InitializeFrameBuffers(D3DPRESENT_PARAMETERS *pPresentationParameters);
    void FreeFrameBuffers();

    /* pusher.cpp and lazystate.cpp; the names are ours but for SetStateVB and SetStateUP */
    HRESULT InitializePushBuffer();         /* 0x185bf0 */
    void FreePushBuffer();                  /* 0x185c90 */
    DWORD GetReadAddress();                 /* 0x185dc0 */
    void KickOffAndWait();                  /* 0x185fa0 */
    void SetStateVB(DWORD IndexBase);       /* 0x187c20 */
    void SetStateUP();                      /* 0x187dc0 */

    /* The place for the next commands. Behind it at least 129 words are free (PUSH_SLACK in pusher.cpp); whoever needs more calls D3DDevice_BeginStateBig. The
       commands count only from EndPush on, which gets the place behind them; no other function that pushes may be called in between. */
    __forceinline PPUSH StartPush();
    __forceinline void EndPush(PPUSH pPush) { m_pPush = pPush; }
    /* Notes down that the chip has written to a surface up to now, so that D3D_BlockOnResource can wait for that. A surface that is part of a texture leaves
       the note with the texture. */
    __forceinline void RecordSurfaceWritePush(D3DSurface *pSurface)
    {
        D3DResource *pResource = pSurface;
        if (pSurface->Parent)
            pResource = pSurface->Parent;
        pResource->Lock = m_CpuTime;
    }
};

/* Functions of other files */
/* SetFence: Flags. The names are ours */
#define FENCE_FAR 1                         /* also into the ring of marks that lie far apart (m_pSegments) */
#define FENCE_NO_KICKOFF 2                  /* the caller tells the chip itself */
/* BlockOnTime: Flags. Why the processor waits; m_pBlockCallback would be told. Only BLOCK_FOR_SPACE changes how it waits. The names are ours */
#define BLOCK_FOR_SWAP 1
#define BLOCK_FOR_IDLE 2
#define BLOCK_FOR_SPACE 8                   /* the chip need not have finished what it draws, only read so far */
#define BLOCK_FOR_RESOURCE 16
#define BLOCK_SPINNING 0x80000000           /* set for the callback: the thread does not sleep, the wait will be short */
BYTE WINAPI ServiceInterrupt(KINTERRUPT *Interrupt, void *pContext);       /* 0x18af50, ours */
void WINAPI ServiceDpc(KDPC *Dpc, void *pContext, void *, void *);          /* 0x18b900, ours */
void WINAPI ShutdownNotification(HAL_SHUTDOWN_REGISTRATION *pRegistration);     /* 0x18b390, ours */
DWORD WINAPI SetFence(DWORD Flags);
void WINAPI BlockOnTime(DWORD Time, BOOL Flags);
void WINAPI KickOffAndWaitForIdle();
void WINAPI SetState();
void WINAPI LoadVertexShaderProgram(CONST DWORD *pProgram, DWORD Dwords);           /* 0x184490; RestoreVertexShaders in the reference */
void __fastcall CommonSetPassthroughProgram(CDevice *pDevice);
PPUSH __fastcall CommonSetViewport(CDevice *pDevice, PPUSH pPush);
void __fastcall CommonSetMultiSampleModeAndScale(CDevice *pDevice, CONST D3DVIEWPORT8 *pViewport);
PPUSH __fastcall CommonSetControl0(CDevice *pDevice, PPUSH pPush);
void WINAPI InternalAddRefSurface(D3DSurface *pSurface);
void WINAPI InternalReleaseSurface(D3DSurface *pSurface);
LONG WINAPI FloatToLong(float x);           /* cuts off the fraction */
inline LONG Round(float x) { return FloatToLong(x + 0.5f); }

D3DFORMAT WINAPI MapToLinearD3DFORMAT(D3DFORMAT Format);
DWORD WINAPI CalcTilePitch(DWORD Width, DWORD D3DFormat);
extern CDevice g_Device;

extern BOOL g_FlickerFilterSet;
extern DWORD g_FlickerFilterValue;
extern BOOL g_SoftDisplayFilterSet;
extern BOOL g_SoftDisplayFilterValue;
}

extern "C" {
extern D3D::CDevice *D3D__pDevice;
extern DWORD D3D__RenderState[];
extern DWORD D3D__TextureState[4][32];
extern DWORD D3D__DirtyFlags;
extern WORD *D3D__IndexData;                /* ours: the indices of the buffer set with D3DDevice_SetIndices; the game's own code reads it */
PPUSH WINAPI D3DDevice_MakeSpace(void);
PPUSH WINAPI D3DDevice_BeginStateBig(DWORD Count);
void WINAPI D3DDevice_Begin(DWORD PrimitiveType);
void WINAPI D3DDevice_End();
void WINAPI D3DDevice_SetVertexData2f(INT Register, float a, float b);
void WINAPI D3DDevice_SetRenderStateNotInline(DWORD State, DWORD Value);
void WINAPI D3DDevice_SetTextureStageStateNotInline(DWORD Stage, DWORD Type, DWORD Value);
void WINAPI D3DDevice_SetPixelShader(DWORD Handle);
void WINAPI D3DDevice_SetTexture(DWORD Stage, D3DBaseTexture *pTexture);
void WINAPI D3DDevice_SetViewport(CONST D3DVIEWPORT8 *pViewport);
void WINAPI D3DDevice_SetRenderTarget(D3DSurface *pRenderTarget, D3DSurface *pZBuffer);
void WINAPI D3DDevice_BlockUntilVerticalBlank();
void WINAPI D3DDevice_Clear(DWORD Count, CONST D3DRECT *pRects, DWORD Flags, DWORD Color, float Z, DWORD Stencil);
void WINAPI D3DDevice_SetRenderState_Dxt1NoiseEnable(DWORD Value);
ULONG WINAPI D3DResource_AddRef(D3DResource *pResource);
ULONG WINAPI D3DResource_Release(D3DResource *pResource);
void WINAPI D3D_SetTileNoWait(DWORD Index, CONST D3DTILE *pTile);
void *WINAPI XMemAlloc(DWORD dwSize, DWORD dwAllocAttributes);
void WINAPI D3D_UpdateProjectionViewportTransform();

/* The kernel */
__declspec(dllimport) LONG WINAPI KeWaitForSingleObject(void *Object, int WaitReason, int WaitMode, BOOL Alertable, void *Timeout);
__declspec(dllimport) void WINAPI AvSendTVEncoderOption(void *RegisterBase, ULONG Option, ULONG Value, ULONG *Result);
__declspec(dllimport) ULONG WINAPI AvSetDisplayMode(void *RegisterBase, ULONG Step, ULONG Mode, ULONG Format, ULONG Pitch, ULONG FrameBuffer);
__declspec(dllimport) void *WINAPI AvGetSavedDataAddress();
__declspec(dllimport) void WINAPI AvSetSavedDataAddress(void *Address);
__declspec(dllimport) ULONG WINAPI MmQueryAllocationSize(void *BaseAddress);
__declspec(dllimport) void WINAPI MmPersistContiguousMemory(void *BaseAddress, ULONG NumberOfBytes, BOOL Persist);
__declspec(dllimport) void WINAPI MmFreeContiguousMemory(void *BaseAddress);
__declspec(dllimport) void WINAPI KeInitializeDpc(KDPC *Dpc, void (WINAPI *Routine)(KDPC *, void *, void *, void *), void *pContext);
__declspec(dllimport) void WINAPI KeInitializeInterrupt(KINTERRUPT *Interrupt, BYTE (WINAPI *Routine)(KINTERRUPT *, void *), void *pContext, ULONG Vector, KIRQL Irql, int InterruptMode, BOOL ShareVector);
__declspec(dllimport) BYTE WINAPI KeConnectInterrupt(KINTERRUPT *Interrupt);
__declspec(dllimport) BYTE WINAPI KeDisconnectInterrupt(KINTERRUPT *Interrupt);
__declspec(dllimport) ULONG WINAPI HalGetInterruptVector(ULONG BusInterruptLevel, KIRQL *pIrql);
__declspec(dllimport) void WINAPI HalRegisterShutdownNotification(HAL_SHUTDOWN_REGISTRATION *pRegistration, BOOL Register);
__declspec(dllimport) void WINAPI HalReadWritePCISpace(ULONG Bus, ULONG Slot, ULONG Register, void *Buffer, ULONG Length, BOOL Write);
__declspec(dllimport) extern struct XBOX_HARDWARE_INFO { ULONG Flags; BYTE GpuRevision, McpRevision, Unknown[2]; } XboxHardwareInfo;
}

inline ULONG D3DResource::AddRef() { return D3DResource_AddRef(this); }
inline ULONG D3DResource::Release() { return D3DResource_Release(this); }

__forceinline PPUSH D3D::CDevice::StartPush()
{
    PPUSH pPush = m_pPush;
    if (pPush >= m_pPushLimit)
        pPush = D3DDevice_MakeSpace();
    return pPush;
}
#endif
