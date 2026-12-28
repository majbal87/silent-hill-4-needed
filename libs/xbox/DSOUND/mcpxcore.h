/* DirectSound, inside: the sound chip itself. Its registers, the memory it shares with the processor, its two signal processors and the AC97 output.
   The parts of the chip (NVIDIA's APU), from the command to the output:
     front end (FE)          takes the commands from a queue of registers (NV1BA0_PIO_...) and reports by interrupt
     voice processor (VP)    plays up to 256 hardware voices from memory and adds them up into 32 mixbins; the setup engine (SE) walks through its
                             three lists of voices
     global processor (GP)   a signal processor that works the effects (reverb) on the mixbins and puts the result into the EP's memory
     encode processor (EP)   a second one, which makes the signal for the analog output and the Dolby Digital for the digital one
     AC97 (ACI)              fetches both from memory and sends them out of the box
   A frame here is 32 samples at 48000 Hz, two thirds of a millisecond.
   Written from the program's bytes. Names of the registers: the public descriptions of the chip (NV_PAPU_... stand alone, NV1BA0_PIO_... feed the
   voice processor through a queue). Names of classes, methods and fields are ours where nothing else is said. dsapi.h takes this file in. */
#ifndef DSOUND_MCPXCORE_H
#define DSOUND_MCPXCORE_H

/* ---------------------------------------------------------------- the registers */
#define MCPX_REG_BASE 0xfe800000
#define AC97_REG_BASE 0xfec00000
#define MCPX_REG(offset) (*(volatile DWORD *)(MCPX_REG_BASE + (offset)))
/* not volatile, unlike the other: in CAc97Channel::Reset the compiler took the reading out of the loop */
#define AC97_REG32(offset) (*(DWORD *)(AC97_REG_BASE + (offset)))
#define AC97_REG16(offset) (*(WORD *)(AC97_REG_BASE + (offset)))
#define AC97_REG8(offset) (*(BYTE *)(AC97_REG_BASE + (offset)))

/* AC97: the codec's registers stand at 0, two bytes each; the controller's from 0x100 on, in the order that the AC97 controllers in the PC's chipsets
   have */
#define AC97_GLOBAL_CONTROL 0x12c
#define AC97_GLOBAL_CONTROL_RESET_OFF 0x00000002        /* 0 holds the codec in reset */
#define AC97_GLOBAL_CONTROL_WARM_RESET 0x00000004
#define AC97_GLOBAL_CONTROL_LINK_OFF 0x00000008
#define AC97_GLOBAL_STATUS 0x130
#define AC97_GLOBAL_STATUS_CODEC_READY 0x00000100
#define AC97_GLOBAL_STATUS_INTERRUPTS 0x00000051        /* 0x40 the analog channel, 0x10 the digital one (g_adwChannelInterrupts), 0x01 something else, which nobody serves */
#define AC97_CODEC_BUSY 0x134                           /* bit 0: the codec still works on the last access */
#define AC97_SPDIF_FORMAT 0x17c                         /* the channel status that goes out with the digital sound; its bits are those of the standard IEC 60958 */
#define AC97_SPDIF_48000HZ 0x02000000
#define AC97_SPDIF_NOT_PCM 0x00000002                   /* the bytes are no plain samples but packed sound (AC-3) */

/* the codec's registers by number, as WriteCodec takes them: the offsets of the public AC'97 standard (02, 18, 26) divided by two */
#define AC97_CODEC_MASTER_VOLUME 0x01                   /* 0: full */
#define AC97_CODEC_PCM_OUT_VOLUME 0x0c
#define AC97_CODEC_PCM_OUT_VOLUME_0DB 0x0808            /* left and right neither louder nor quieter */
#define AC97_CODEC_POWER 0x13                           /* 0: every part of the codec is switched on */
/* of a channel; add the channel's own offset (g_adwChannelRegisters in ac97.cpp) */
#define AC97_CHANNEL_PRD_ADDRESS 0x100                  /* the list of the pieces to play */
#define AC97_CHANNEL_CURRENT 0x104                      /* the piece being played */
#define AC97_CHANNEL_LAST 0x105                         /* the last one that is ready */
#define AC97_CHANNEL_STATUS 0x106                       /* writing a bit back clears it */
#define AC97_CHANNEL_STATUS_HALTED 0x01
#define AC97_CHANNEL_STATUS_COMPLETE 0x08               /* a piece is at its end */
#define AC97_CHANNEL_POSITION 0x108                     /* samples of the piece that are still to come */
#define AC97_CHANNEL_CONTROL 0x10b
#define AC97_CHANNEL_CONTROL_RESET 0x02                 /* goes back to 0 when the reset is done */
#define AC97_CHANNEL_CONTROL_RUN 0x1d                   /* 0x01 lets it run; 0x04, 0x08 and 0x10 let its three kinds of interrupt through */

/* one field of a number; the number keeps the rest */
#define MCPX_SET_REG_FIELD(value, val, drf) ((value) = ((value) & ~(MCPX_REF_MASK(drf) << MCPX_REF_SHIFT(drf))) | MCPX_MAKE_REG_VALUE(val, drf))

#define NV_PAPU_ISTS 0x1000                     /* what interrupts are there; writing a bit back clears it */
#define NV_PAPU_ISTS_GLOBAL 0x00000001          /* any of the others */
#define NV_PAPU_ISTS_SE_TRAP 0x00000008         /* names ours; what they stand for is read from what is done about them (CMcpxAPU::ServiceInterrupt) */
#define NV_PAPU_ISTS_FE_TRAP 0x00000010
#define NV_PAPU_ISTS_NOTIFY 0x00000040          /* a notifier was written */
#define NV_PAPU_IEN 0x1004                      /* which of them come through; the same bits */
#define NV_PAPU_IEN_GLOBAL 0:0                  /* the switch for all */
#define NV_PAPU_IEN_ALL 0x000000d8              /* the three above and 0x80, which nobody serves; not the switch */
#define NV_PAPU_FECTL 0x1100                    /* the front end: it takes the commands for the voices */
#define NV_PAPU_FECTL_MODE 7:5
#define NV_PAPU_FECTL_MODE_FREE_RUNNING 0
#define NV_PAPU_FECTL_MODE_HALTED 4
#define NV_PAPU_FECTL_TRAP_REASON 0x00000f00    /* why it stopped */
#define NV_PAPU_FECTL_TRAP_SOFTWARE_METHOD 0x00000f00
#define NV_PAPU_FECTL_TRAPS 0x00001007          /* ours: the bits that MCPX_FE_TRAPS_ON sets; what each does is not known */
#define NV_PAPU_FECV 0x1110
#define NV_PAPU_FEAV 0x1118
#define NV_PAPU_FEDECMETH 0x1300                /* the command at which it stopped, and its number */
#define NV_PAPU_FEDECPARAM 0x1304
#define NV_PAPU_FEMEMADDR 0x1324                /* lets the chip write one number into memory: first the address, then the number */
#define NV_PAPU_FEMEMDATA 0x1334
#define NV_PAPU_FENADDR 0x115c                  /* where the notifiers lie */
#define NV_PAPU_SECTL 0x2000                    /* the setup engine: it works through the lists of voices */
#define NV_PAPU_SECTL_COUNTER_MODE 4:3          /* 0: the counter of samples stands still, and with it all voices */
#define NV_PAPU_SECTL_ON 0x00000007             /* ours: the bits that MCPX_SE_ON sets; what each does is not known */
/* where the chip's tables lie, as physical addresses. GP and EP: S the table of pages of the shared memory, F that of the FIFOs */
#define NV_PAPU_GPSADDR 0x2040
#define NV_PAPU_GPFADDR 0x2044
#define NV_PAPU_EPSADDR 0x2048
#define NV_PAPU_EPFADDR 0x204c
#define NV_PAPU_VPVADDR 0x202c                  /* the voices, MCPX_HW_VOICE */
#define NV_PAPU_VPSGEADDR 0x2030                /* the table of pages of the buffers */
#define NV_PAPU_VPSSLADDR 0x2034                /* the pieces of the streams */
#define NV_PAPU_VPHTADDR 0x2038                 /* the filters of the voices in space: those to come and those in use */
#define NV_PAPU_VPHCADDR 0x203c
#define NV_PAPU_TVL2D 0x2054                    /* the first voice of a list, the one at work, the next */
#define NV_PAPU_CVL2D 0x2058
#define NV_PAPU_NVL2D 0x205c
#define NV_PAPU_TVL3D 0x2060
#define NV_PAPU_CVL3D 0x2064
#define NV_PAPU_NVL3D 0x2068
#define NV_PAPU_TVLMP 0x206c
#define NV_PAPU_CVLMP 0x2070
#define NV_PAPU_NVLMP 0x2074
#define NV_PAPU_GPSMAXSGE 0x20d4                /* how many entries the four tables of pages have (S) or the last entry (F), as the driver writes them */
#define NV_PAPU_GPFMAXSGE 0x20d8
#define NV_PAPU_EPSMAXSGE 0x20dc
#define NV_PAPU_EPFMAXSGE 0x20e0
#define NV_PAPU_GPRST 0x3fffc                   /* bit 0: the processor is awake; bit 1: its program runs */
#define NV_PAPU_EPRST 0x5fffc
#define MCPX_DSP_RESET_OFF 0x00000001
#define MCPX_DSP_NMI_OFF 0x00000002

/* The queue of commands. Every write takes four bytes of it, so whoever writes n registers first waits with MCPX_WAIT_PIO(n). The registers
   SET_VOICE_... go to the voice that SET_CURRENT_VOICE named last. Between VOICE_LOCK 1 and 0 the chip leaves that voice alone, so that it never
   plays with half of its new values. */
#define NV1BA0_PIO_FREE 0x20010                 /* bytes that are free */
#define NV1BA0_PIO_SET_ANTECEDENT_VOICE 0x20120 /* the voice behind which VOICE_ON puts the next one */
#define NV1BA0_PIO_SET_ANTECEDENT_VOICE_LIST 17:16      /* with MCPX_HW_INVALID_VOICE as the voice: the front of a list, MCPX_VOICE_LIST_... + 1 */
#define NV1BA0_PIO_VOICE_ON 0x20124
#define NV1BA0_PIO_VOICE_OFF 0x20128
#define NV1BA0_PIO_VOICE_RELEASE 0x2012c        /* fades out by the envelope */
#define NV1BA0_PIO_VOICE_PAUSE 0x20140
#define NV1BA0_PIO_VOICE_PAUSE_ACTION 0x00040000        /* set: pause; clear: go on. The lower half is the voice */
#define NV1BA0_PIO_SET_CURRENT_HRTF_ENTRY 0x20160       /* the filter that SET_HRIR loads: two for each of the first 64 voices */
#define NV1BA0_PIO_SET_SUBMIX_HEADROOM0 0x20200
#define NV1BA0_PIO_SET_HRTF_HEADROOM 0x20280
#define NV1BA0_PIO_SET_HRTF_SUBMIXES 0x202c0
#define NV1BA0_PIO_SET_CURRENT_VOICE 0x202f8
#define NV1BA0_PIO_VOICE_LOCK 0x202fc
#define NV1BA0_PIO_SET_VOICE_CFG_VBIN 0x20300   /* the outputs 0 to 5 of the voice (ConvertMixBinValues) */
#define NV1BA0_PIO_SET_VOICE_CFG_FMT 0x20304    /* the format; NV_VOICE_CFG_FMT_... below */
#define NV1BA0_PIO_SET_VOICE_CFG_ENV0 0x20308
#define NV1BA0_PIO_SET_VOICE_CFG_ENVA 0x2030c
#define NV1BA0_PIO_SET_VOICE_CFG_ENV1 0x20310
#define NV1BA0_PIO_SET_VOICE_CFG_ENVF 0x20314
#define NV1BA0_PIO_SET_VOICE_CFG_MISC 0x20318
#define NV1BA0_PIO_SET_VOICE_TAR_HRTF 0x2031c   /* the filter that the voice goes over to */
#define NV1BA0_PIO_SET_VOICE_TAR_HRTF_NONE 0xffff
#define NV1BA0_PIO_SET_VOICE_CUR_350 0x20350    /* ours; the descriptions we know do not name it */
#define NV1BA0_PIO_SET_VOICE_TAR_VOLA 0x20360
#define NV1BA0_PIO_SET_VOICE_TAR_VOLB 0x20364
#define NV1BA0_PIO_SET_VOICE_TAR_VOLC 0x20368
#define NV1BA0_PIO_SET_VOICE_LFO_ENV 0x2036c
#define NV1BA0_PIO_SET_VOICE_LFO_MOD 0x20370
#define NV1BA0_PIO_SET_VOICE_TAR_FCA 0x20374
#define NV1BA0_PIO_SET_VOICE_TAR_FCB 0x20378
#define NV1BA0_PIO_SET_VOICE_TAR_PITCH 0x2037c
#define NV1BA0_PIO_SET_VOICE_CFG_BUF_BASE 0x203a0
#define NV1BA0_PIO_SET_VOICE_CFG_BUF_LBO 0x203a4        /* where the loop begins, in samples */
#define NV1BA0_PIO_SET_VOICE_BUF_CBO 0x203d8            /* the sample being played */
#define NV1BA0_PIO_SET_VOICE_CFG_BUF_EBO 0x203dc        /* the last sample */
#define NV1BA0_PIO_SET_HRIR 0x20400                     /* 15 registers with two samples for each ear */
#define NV1BA0_PIO_SET_HRIR_X 0x2043c                   /* the 31st sample, and the delay between the ears */
#define NV1BA0_PIO_SET_CURRENT_INBUF_SGE 0x20804        /* these take effect in the global part, 0x...0800 on */
#define NV1BA0_PIO_SET_CURRENT_INBUF_SGE_OFFSET 0x20808

#define MCPX_PIO_QUEUE_LENGTH 32                        /* waiting for all of them means waiting until the queue is empty */
#define min(a, b) (((a) < (b)) ? (a) : (b))

/* More registers. The numbers are the program's, the names ours: the descriptions we know do not have them. What the driver writes there:
   InitializeFrontEnd and InitializeSetupEngine in mcpxcore.cpp */
#define NV_PAPU_FE_1104 0x1104
#define NV_PAPU_FE_1108 0x1108
#define NV_PAPU_FE_111C 0x111c
#define NV_PAPU_FE_1124 0x1124
#define NV_PAPU_FE_1138 0x1138
#define NV_PAPU_FE_1158 0x1158
/* three windows of memory, each with its begin and its end; the driver opens all three from 0 to 128 MB */
#define NV_PAPU_FE_WINDOW1_BEGIN 0x112c
#define NV_PAPU_FE_WINDOW1_END 0x1130
#define NV_PAPU_FE_WINDOW2_BEGIN 0x1140
#define NV_PAPU_FE_WINDOW2_END 0x1144
#define NV_PAPU_FE_WINDOW3_BEGIN 0x1150
#define NV_PAPU_FE_WINDOW3_END 0x1154
#define NV_PAPU_FE_1148 0x1148                  /* gets the last page of the GP's FIFO, as NV_PAPU_GPFMAXSGE */
#define NV_PAPU_FE_1500 0x1500
#define NV_PAPU_FE_MEMORY_WRITES 0x1510
#define NV_PAPU_FE_MEMORY_WRITES_ENABLE 0:0
#define NV_PAPU_SE_SAMPLES 0x2008
#define NV_PAPU_GP_FIFO 0x3024                  /* four FIFOs, MCPX_FIFO_STRIDE apart */
#define NV_PAPU_EP_FIFO 0x4024
#define MCPX_FIFO_BEGIN 0x00                    /* of each FIFO: offsets in bytes, counted by its table of pages */
#define MCPX_FIFO_END 0x04
#define MCPX_FIFO_PLACE 0x08                    /* where the processor writes next */
#define MCPX_FIFO_STRIDE 0x10
#define NV_PAPU_GP_CONTROL 0x3ff00
#define NV_PAPU_EP_CONTROL 0x5ff00
#define NV1BA0_PIO_NOTIFY_IDLE 0x20104          /* the chip answers in its first notifiers */
#define NV1BA0_PIO_RUN_VOICES 0x2010c
#define NV1BA0_PIO_SET_HEADROOM_2A0 0x202a0
#define NV1BA0_PIO_SET_OUTBUF_BASE 0x21000
#define NV1BA0_PIO_SET_OUTBUF_SGE 0x21800
#define NV1BA0_PIO_SET_OUTBUF_SGE_OFFSET 0x21808

/* waits until so many commands have room in the queue */
#define MCPX_WAIT_PIO(count) while((MCPX_REG(NV1BA0_PIO_FREE) >> 2) < (DWORD)(count))

/* fields of the voice's registers */
#define NV_VOICE_CFG_FMT_MIXBINS_6_7 0x000003ff         /* the last two of the voice's eight outputs, five bits each; the others stand in CFG_VBIN */
#define NV_VOICE_CFG_FMT_SAMPLES_PER_BLOCK 20:16        /* the channels less one. For a voice that others play into: the output that it plays */
#define NV_VOICE_CFG_FMT_MULTIPASS 0x00200000           /* the voice plays an output of the voices in front of it, not memory */
#define NV_VOICE_CFG_FMT_LINKED 0x00400000              /* the 2nd and 3rd hardware voice of one voice */
#define NV_VOICE_CFG_FMT_PERSIST 0x00800000             /* the voice stays in the list when its sound is at the end */
#define NV_VOICE_CFG_FMT_DATA_TYPE_STREAM 0x01000000
#define NV_VOICE_CFG_FMT_LOOP 0x02000000
#define NV_VOICE_CFG_FMT_CLEAR_MIX 0x04000000           /* with MULTIPASS: sets that output back to silence afterwards */
#define NV_VOICE_CFG_FMT_STEREO 0x08000000
#define NV_VOICE_CFG_FMT_SIZE 31:28                     /* bits 29:28 of a sample, 31:30 of its place in memory */
#define NV_VOICE_CFG_FMT_SIZE_U8 0x0
#define NV_VOICE_CFG_FMT_SIZE_S16 0x5
#define NV_VOICE_CFG_FMT_SIZE_S24 0xe
#define NV_VOICE_CFG_FMT_SIZE_S32 0xf
#define NV_VOICE_CFG_FMT_SIZE_ADPCM 0xa
#define NV_VOICE_PAR_STATE_NEW_VOICE 0x00100000         /* the chip has not begun to play the voice yet */
#define NV_VOICE_CFG_MISC_FILTER 0x001f0000             /* both fields below */
#define NV_VOICE_CFG_MISC_FILTER_MODE 17:16             /* DSFILTER_MODE_... */
#define NV_VOICE_CFG_MISC_FILTER_Q 20:18
/* the voice's four filter coefficients, two in each of TAR_FCA and TAR_FCB */
#define NV_VOICE_TAR_FC_LOW 15:0
#define NV_VOICE_TAR_FC_HIGH 31:16

/* A voice in the chip's memory. The driver writes there itself only while the chip does not play the voice, or while the chip is
   held (RemoveActiveVoice). */
struct MCPX_HW_VOICE {
    volatile DWORD adwRegisters[0x54 / 4];               /* 00  as the registers from NV1BA0_PIO_SET_VOICE_CFG_VBIN on */
    volatile DWORD dwParState;                           /* 54 */
    volatile DWORD dwParOffset;                          /* 58  the sample being played, 24 bits */
    DWORD dwParNext;                            /* 5c */
    DWORD adwTargets[(0x7c - 0x60) / 4];        /* 60 */
    volatile DWORD dwPitchLink;                          /* 7c  the lower half: the next voice of the list */
};
#define MCPX_HW_VOICE_CFG_FMT ((NV1BA0_PIO_SET_VOICE_CFG_FMT - NV1BA0_PIO_SET_VOICE_CFG_VBIN) / 4)      /* CFG_FMT in adwRegisters */
#define MCPX_HW_INVALID_VOICE 0xffff
#define MCPX_HW_MAX_VOICES 256
#define MCPX_HW_MAX_3D_VOICES 64                /* the first 64 can place a sound in space; the others cannot */

/* where the chip writes that it has done something */
struct MCPX_NOTIFIER {
    DWORD dwTimeLow, dwTimeHigh;
    DWORD dwInfo;
    WORD wInfo;
    BYTE bInfo;                                 /* 0e */
    volatile BYTE bStatus;                      /* 0f */
};
#define MCPX_NOTIFIER_STATUS_DONE 0x01
#define MCPX_NOTIFIER_STATUS_IN_PROGRESS 0x80
/* The table of notifiers: two of the chip as a whole, then four for each hardware voice. A voice looks at those of its first hardware voice only. */
#define MCPX_FIRST_VOICE_NOTIFIER 2
#define MCPX_NOTIFIERS_PER_VOICE 4
#define MCPX_VOICE_NOTIFIER_OFF 3               /* the voice came to its end without VoiceOff (RemoveActiveVoice sets it). 0 and 1: the two lists of a stream; 2: used by nobody */

/* a piece of memory that the chip reads too */
struct MCPX_ALLOC_CONTEXT {
    LPVOID VirtualAddress;                      /* 00 */
    DWORD PhysicalAddress;                      /* 04 */
    DWORD Size;                                 /* 08 */
    BOOL MustFree;                              /* 0c  0: its unused rest went to the library's heap, which frees the whole piece */
};
/* An entry of a table of pages: the physical address of the page. The driver always writes 0 into the second number. */
struct MCPX_PAGE { DWORD dwAddress, dwControl; };

/* The pieces of memory that the driver and the chip share, in CMcpxCore::m_aMemory; the sizes stand in CMcpxCore::AllocateMemory. The table of pages
   of a processor's memory must follow that memory directly (CMcpxDspDma::Initialize counts on it). */
enum MCPX_MEMORY {
    MCPX_MEMORY_GP_FIFO,                        /* 00  a FIFO of the first processor. Our program for it does not use it (gpdspimage.cpp) */
    MCPX_MEMORY_EP_FIFO,                        /* 01  the finished sound, which AC97 plays: first the analog output's, then the digital one's */
    MCPX_MEMORY_GP_NOTIFIER,                    /* 02  the one number of CMcpxAPU::WaitForFrontEnd */
    MCPX_MEMORY_VOICES,                         /* 03  MCPX_HW_VOICE */
    MCPX_MEMORY_NOTIFIERS,                      /* 04  MCPX_NOTIFIER */
    MCPX_MEMORY_VP_PAGES,                       /* 05  the table of pages that buffers play from (heap.cpp hands them out) */
    MCPX_MEMORY_VP_PACKETS,                     /* 06  the pieces of the streams (mcpstrm.cpp) */
    MCPX_MEMORY_HRTF_TARGET,                    /* 07 */
    MCPX_MEMORY_HRTF_CURRENT,                   /* 08 */
    MCPX_MEMORY_GP_FIFO_PAGES,                  /* 09 */
    MCPX_MEMORY_EP_FIFO_PAGES,                  /* 0a */
    MCPX_MEMORY_MIXBINS,                        /* 0b  room for 32 samples of each output */
    MCPX_MEMORY_GP_SCRATCH,                     /* 0c  the memory that the first processor shares with us */
    MCPX_MEMORY_GP_SCRATCH_PAGES,               /* 0d */
    MCPX_MEMORY_EP_SCRATCH,                     /* 0e  the same for the second one */
    MCPX_MEMORY_EP_SCRATCH_PAGES,               /* 0f */
    MCPX_MEMORY_COUNT
};
/* CMcpxVoiceClient::m_dwStatus */
#define MCPX_VOICE_ACTIVE 0x0001                /* the voice has its hardware voices */
#define MCPX_VOICE_ON 0x0002                    /* they are in the chip's list */
#define MCPX_VOICE_PAUSE 0x0004                 /* the program wants a pause */
#define MCPX_VOICE_FADING 0x0008                /* ReleaseVoice was called; nothing reads the bit */
#define MCPX_VOICE_PERSIST 0x0010               /* stays in the chip's list when its sound is at the end: every stream does */
#define MCPX_VOICE_PAUSE_NOACTIVATE 0x0020      /* streams only: packets are taken, but nothing starts to play */
#define MCPX_VOICE_PAUSE_SYNCH 0x0040           /* waits for SynchPlayback */
#define MCPX_VOICE_ATTACHED 0x0100              /* the buffer's memory is in the chip's table of pages */
#define MCPX_VOICE_LOOPING 0x0200
#define MCPX_VOICE_PAUSE_STARVED 0x0400         /* a stream has nothing to play */
#define MCPX_VOICE_LAST_PACKET 0x0800           /* streams only, Discontinuity: the packets handed over so far are the last ones, so the voice stops behind them */
#define MCPX_VOICE_ENVELOPE 0x1000              /* streams only: fades out; the end comes when the envelope is at its end */
#define MCPX_VOICE_ENVELOPE_COMPLETE 0x2000     /* streams only: that end has come */
#define MCPX_VOICE_OFF_PENDING 0x8000           /* the chip was told to stop it and has not answered yet */
#define MCPX_VOICE_PAUSE_MASK (MCPX_VOICE_PAUSE | MCPX_VOICE_PAUSE_SYNCH | MCPX_VOICE_PAUSE_STARVED)
/* what is left of the status when a voice stops */
#define MCPX_VOICE_KEPT_WHEN_OFF (MCPX_VOICE_ACTIVE | MCPX_VOICE_PERSIST | MCPX_VOICE_ATTACHED | MCPX_VOICE_ENVELOPE | MCPX_VOICE_ENVELOPE_COMPLETE)

/* CMcpxVoiceClient::m_bVoiceList: the chip has three lists of voices that play */
#define MCPX_VOICE_LIST_NONE 0xff
#define MCPX_VOICE_LIST_2D 0
#define MCPX_VOICE_LIST_3D 1
#define MCPX_VOICE_LIST_MP 2                    /* the voices that others play into, those that play into them, and those that play an output of the effects */
#define MCPX_VOICE_LIST_COUNT 3

/* What CMcpxVoiceClient::ServiceDeferredCommand can do: the things that a voice puts off, each with a CMcpxDeferredCommand of its own. */
#define MCPX_COMMAND_CHECK_VOICE_OFF 0          /* has the chip stopped the voice? */
#define MCPX_COMMAND_VOICE_OFF 1                /* gives the hardware voices back once it has */
#define MCPX_COMMAND_NOTIFY 2                   /* a buffer sets the events of the places it has passed; a stream gives its played packets back */
#define MCPX_COMMAND_PLAY 3                     /* a buffer only; a stream uses the number for something else (STREAM_COMMAND_FLUSH) */
#define MCPX_COMMAND_STOP 4
#define MCPX_COMMAND_PAUSE 5                    /* nothing puts it on a list */

#define MCPX_PAGE_SIZE 0x1000
#define MCPX_SAMPLES_PER_FRAME 32
#define MCPX_VP_PAGES 0x800                     /* entries of the table of pages that buffers play from */
#define MCPX_MIXBIN_PAGE 0x7ff                  /* the last of them: the outputs of the effects (MCPX_MEMORY_MIXBINS), for voices with DSBCAPS_FXIN */

/* The voices' status word is changed in one instruction, so that an interrupt cannot come between reading and writing. Most likely that was assembly
   in the original as well: the compiler writes no such instruction for a volatile WORD when it knows the bits, and its callers count on ecx being
   left alone. Every file has its own copy; the linker kept one. Names ours. */
static void __fastcall AndStatus(volatile WORD *pwStatus, WORD wMask) { __asm and word ptr [ecx], dx }
static void __fastcall OrStatus(volatile WORD *pwStatus, WORD wBits) { __asm or word ptr [ecx], dx }

/* ---------------------------------------------------------------- more of the kernel */
struct KDPC {
    short Type;                                 /* 00  0x13 once it is set up */
    UCHAR Inserted, Padding;
    LIST_ENTRY DpcListEntry;                    /* 04 */
    LPVOID DeferredRoutine, DeferredContext, SystemArgument1, SystemArgument2;     /* 0c */
};
#define DpcObject 0x13
struct KINTERRUPT { DWORD adw[0x70 / 4]; };
struct HAL_SHUTDOWN_REGISTRATION {
    void (__stdcall *NotificationRoutine)(HAL_SHUTDOWN_REGISTRATION *);         /* 00 */
    LONG Priority;                              /* 04 */
    LIST_ENTRY ListEntry;                       /* 08 */
};
struct KTIMER { DWORD Header[4]; __int64 DueTime; LIST_ENTRY TimerListEntry; KDPC *Dpc; LONG Period; };
union LARGE_INTEGER { struct { DWORD LowPart; LONG HighPart; }; __int64 QuadPart; };
typedef void (__stdcall *PKDEFERRED_ROUTINE)(KDPC *, LPVOID, LPVOID, LPVOID);
typedef UCHAR (__stdcall *PKSERVICE_ROUTINE)(KINTERRUPT *, LPVOID);
typedef UCHAR (__stdcall *PKSYNCHRONIZE_ROUTINE)(LPVOID);
extern "C" {
__declspec(dllimport) void __stdcall KeQuerySystemTime(LARGE_INTEGER *CurrentTime);
__declspec(dllimport) void __stdcall KeStallExecutionProcessor(ULONG MicroSeconds);
__declspec(dllimport) void __stdcall KeInitializeTimerEx(KTIMER *Timer, int Type);
__declspec(dllimport) UCHAR __stdcall KeSetTimer(KTIMER *Timer, LARGE_INTEGER DueTime, KDPC *Dpc);
__declspec(dllimport) UCHAR __stdcall KeCancelTimer(KTIMER *Timer);
__declspec(dllimport) UCHAR __stdcall KeInsertQueueDpc(KDPC *Dpc, LPVOID SystemArgument1, LPVOID SystemArgument2);
__declspec(dllimport) UCHAR __stdcall KeRemoveQueueDpc(KDPC *Dpc);
__declspec(dllimport) void __stdcall KeInitializeDpc(KDPC *Dpc, PKDEFERRED_ROUTINE DeferredRoutine, LPVOID DeferredContext);
__declspec(dllimport) ULONG __stdcall HalGetInterruptVector(ULONG BusInterruptLevel, UCHAR *Irql);
__declspec(dllimport) void __stdcall KeInitializeInterrupt(KINTERRUPT *Interrupt, PKSERVICE_ROUTINE ServiceRoutine, LPVOID ServiceContext, ULONG Vector, UCHAR Irql, int InterruptMode, UCHAR ShareVector);
__declspec(dllimport) UCHAR __stdcall KeConnectInterrupt(KINTERRUPT *Interrupt);
__declspec(dllimport) UCHAR __stdcall KeDisconnectInterrupt(KINTERRUPT *Interrupt);
__declspec(dllimport) UCHAR __stdcall KeSynchronizeExecution(KINTERRUPT *Interrupt, PKSYNCHRONIZE_ROUTINE SynchronizeRoutine, LPVOID SynchronizeContext);
__declspec(dllimport) void __stdcall HalRegisterShutdownNotification(HAL_SHUTDOWN_REGISTRATION *ShutdownRegistration, UCHAR Register);
__declspec(dllimport) void __stdcall MmLockUnlockBufferPages(LPVOID BaseAddress, ULONG NumberOfBytes, UCHAR UnlockPages);
__declspec(dllimport) ULONG __stdcall MmGetPhysicalAddress(LPVOID BaseAddress);
__declspec(dllimport) LONG __stdcall NtSetEvent(HANDLE EventHandle, LONG *PreviousState);
}

namespace DirectSound
{
    class CMcpxGPDspManager;
    class CMcpxHeap;
    class CDirectSoundSettings;
    class CMcpxVoiceClient;

    /* A row of notifiers in the memory that the chip writes: those of one voice, or of one piece of work that somebody waits for. */
    class CMcpxNotifier {
        MCPX_NOTIFIER *m_paNotifiers;           /* 00 */
        DWORD m_dwCount;                        /* 04 */
    public:
        CMcpxNotifier(void) { m_paNotifiers = NULL; m_dwCount = 0; }
        void Attach(MCPX_NOTIFIER *paNotifiers, DWORD dwCount) { m_paNotifiers = paNotifiers; m_dwCount = dwCount; Reset(); }
        void Initialize(DWORD dwFirst, DWORD dwCount);          /* 0x1b7b4d */
        void Initialize(WORD hVoice);                           /* 0x1b7b6b  each voice has four, behind the two of the chip */
        void Reset(void);                                       /* 0x1b6e0d */
        BOOL GetStatus(DWORD dwIndex);                          /* 0x1b591a  TRUE: done */
        void SetStatus(DWORD dwIndex, BYTE bStatus) { m_paNotifiers[dwIndex].bStatus = bStatus; }
        BYTE GetInfo(DWORD dwIndex) { return m_paNotifiers[dwIndex].bInfo; }
        void Free(void) { m_paNotifiers = NULL; m_dwCount = 0; }
    };

    __inline BOOL CMcpxNotifier::GetStatus(DWORD dwIndex)
    {
        switch(m_paNotifiers[dwIndex].bStatus) {
        case MCPX_NOTIFIER_STATUS_DONE:
            return TRUE;
        case MCPX_NOTIFIER_STATUS_IN_PROGRESS:
            return FALSE;
        default:
            return FALSE;
        }
    }

    /* Something that a voice shall do later, or outside of an interrupt. */
    struct CMcpxDeferredCommand {
        LIST_ENTRY le;                          /* 00 */
        DWORD dwFlags;                          /* 08 */
        CMcpxVoiceClient *pVoice;               /* 0c */
        DWORD dwCommand;                        /* 10 */
        DWORD dwContext;                        /* 14 */
        REFERENCE_TIME rtTimeStamp;             /* 18 */
    };
    #define DEFERRED_COMMAND_LOW 0x00000001         /* waits for DirectSoundDoWork, not for the time */
    #define DEFERRED_COMMAND_SCHEDULED 0x00000002   /* it is in one of the two lists of CMcpxAPU */
    #define DEFERRED_COMMAND_PERSIST 0x00000004     /* stays in the list and is run again with every DirectSoundDoWork, until somebody takes it out */

    /* The memory of one of the two signal processors: loads programs and data into it (dspdma.cpp). */
    enum MCPX_DSP { MCPX_DSP_EP = 0, MCPX_DSP_GP = 1 };
    class CMcpxDspDma {
        DWORD m_dwPageCount;                    /* 00  pages in the table */
        DWORD m_dwFreePages;                    /* 04  the entries at its end that are still free. Those that AllocateImage fills stay in the count */
        DWORD m_nDsp;                           /* 08 */
        MCPX_ALLOC_CONTEXT *m_pPages;           /* 0c  the table of pages itself */
        MCPX_ALLOC_CONTEXT *m_pScratch;         /* 10  the memory shared with the processor */
        MCPX_ALLOC_CONTEXT m_ctxImage;          /* 14  the working memory of the loaded effects; for the first processor only */
        DWORD m_dwUnused24;                     /* 24 */
    public:
        CMcpxDspDma(DWORD nDsp);
        ~CMcpxDspDma(void);
        void Initialize(DWORD dwFreePages);
        void MapMemory(const MCPX_ALLOC_CONTEXT *paContexts, DWORD dwCount, DWORD *pdwDspAddress);
        HRESULT AllocateImage(DWORD dwSize);
        void WriteScratch(DWORD dwOffset, LPCVOID pvData, DWORD dwSize);
        BYTE *GetScratch(void) { return (BYTE *)m_pScratch->VirtualAddress; }
        DWORD GetScratchAddress(void) { return m_pScratch->PhysicalAddress; }
        LPVOID GetImage(void) { return m_ctxImage.VirtualAddress; }
    };

    /* The second processor's work: it makes Dolby Digital out of the finished sound (epdsp.cpp). What its program finds in its memory; the names are
       guesses from the use. */
    struct EP_ENCODER_STATE { DWORD dw00, dwDisabled, dw08, dwMode, adw10[0x50 / 4]; };
    struct EP_MEMORY_PIECE { DWORD dwOffset, dwSize; };         /* both in words of four bytes */
    struct EP_CONTROL {                         /* at 0x400 of its memory */
        DWORD dwOverlayTable;                   /* 00 */
        DWORD dwOverlayCount;                   /* 04 */
        EP_MEMORY_PIECE aOverlays[6];           /* 08 */
        EP_MEMORY_PIECE Scratch;                /* 38 */
        DWORD dwInput, dwInputSize;             /* 40  the number of the FIFO, and its size */
        DWORD dwOutput, dwOutputSize;           /* 48 */
        EP_MEMORY_PIECE State;                  /* 50 */
        DWORD dw58, dw5c;
        DWORD dwOutputEnabled;                  /* 60 */
        DWORD dw64;
        DWORD dwOutputReset;                    /* 68 */
        DWORD dw6c, adw70[6];
        EP_MEMORY_PIECE Heap;                   /* 88 */
    };
    struct EP_SCRATCH { BYTE abProgram[0x400]; EP_CONTROL Control; };
    class CMcpxEPDspManager {
        CMcpxDspDma *m_pDspDma;                 /* 00 */
        CMcpxGPDspManager *m_pGpDspManager;     /* 04 */
        EP_ENCODER_STATE *m_pState;             /* 08 */

        void MapScratch(DWORD dwOffset);
    public:
        CMcpxEPDspManager(void);
        ~CMcpxEPDspManager(void);
        void Initialize(CMcpxGPDspManager *pGpDspManager);
        EP_ENCODER_STATE *GetState(void);
        void SetInput(DWORD dwFifo, DWORD dwSize);
        void SetOutput(DWORD dwFifo, DWORD dwSize);
        static DWORD GetScratchSize(void);
        static void GetOverlay(DWORD dwIndex, LPCVOID *ppvCode, DWORD *pdwSize);
    };

    /* ---------------------------------------------------------------- AC97: the way out of the box (ac97.cpp) */
    #define AC97_CHANNEL_ANALOG 0
    #define AC97_CHANNEL_DIGITAL 1
    #define AC97_CHANNEL_COUNT 2
    #define AC97_PRD_COUNT 32
    #define AC97_DEVICE_NO_DPC 0x00000001           /* the channels are served in the interrupt itself */
    #define PAGE_READWRITE 4
    struct AC97_PRD {                                               /* a piece of sound to play */
        DWORD dwAddress;
        DWORD dwLength : 16;                                        /* in samples */
        DWORD dwReserved : 14;
        DWORD fPolicy : 1;                                          /* what plays when nothing follows */
        DWORD fInterrupt : 1;                                       /* tells when the piece is at its end */
    };

    class CAc97Device;
    typedef void (__stdcall *LPFNAC97CHANNELCALLBACK)(LPVOID pvContext);
    #define AC97_CHANNEL_MODE_QUEUE 0x00000001      /* the pieces are played one behind the other; without it they go round */
    #define AC97_CHANNEL_MODE_2 0x00000002          /* ours: the last piece is taken out when the next one comes. Nothing in the program sets it */
    #define AC97_RUN_WHERE_IT_STANDS ((DWORD)-1)    /* CAc97Channel::Run: no new position */

    class CAc97Channel {
    public:
        DWORD m_dwChannel;                      /* 00 */
        DWORD m_dwPosition;                     /* 04  samples in all the pieces that have been played */
        CAc97Device *m_pDevice;                 /* 08 */
        DWORD m_dwMode;                         /* 0c */
        LPFNAC97CHANNELCALLBACK m_pfnCallback;  /* 10 */
        LPVOID m_pvContext;                     /* 14 */
        AC97_PRD *m_paPrds;                     /* 18 */
        DWORD m_dwPrdAddress;                   /* 1c  the same as the chip sees it */
        LPVOID m_pvBuffer;                      /* 20 */
        BYTE m_bPrdCount;                       /* 24  pieces from the current one on */
        BYTE m_bCurrentPrd;                     /* 25 */
        DWORD m_dwSpdifFormat;                  /* 28 */
        DWORD m_dwUnused2c;                     /* 2c */

        CAc97Channel(DWORD dwChannel, CAc97Device *pDevice) { m_dwChannel = dwChannel; m_dwSpdifFormat = AC97_SPDIF_48000HZ; m_pDevice = pDevice; }
        ~CAc97Channel(void);
        HRESULT Initialize(DWORD dwMode, LPFNAC97CHANNELCALLBACK pfnCallback, LPVOID pvContext);
        void Reset(void);
        void Pause(void);
        void Run(DWORD dwPosition);
        void Stop(BOOL fReset);
        void AttachBuffer(DWORD dwAddress, DWORD dwSize);
        void SetPrds(BYTE bCurrent, BYTE bCount, BOOL fCurrent, BOOL fLast);
        void SetPosition(DWORD dwPosition);
        void SetSpdifFormat(DWORD dwFormat);
        void ServiceInterrupt(void);
    };

    class CAc97Device {
        CAc97Channel *m_apChannels[AC97_CHANNEL_COUNT];         /* 00 */
        DWORD m_dwFlags;                                        /* 08 */
        HAL_SHUTDOWN_REGISTRATION m_ShutdownRegistration;       /* 0c */
        KDPC m_Dpc;                                             /* 1c */
        struct { BYTE bNew, bWaiting; } m_aInterrupts[AC97_CHANNEL_COUNT];     /* 38  how many the interrupt has counted, and how many the DPC still has to serve */

        static CAc97Device *m_pDevice;                          /* 0x1ce6f8 */
        static KINTERRUPT m_Interrupt;                          /* 0x1ce700 */

        static BOOL WaitForCodec(void);
        BOOL ResetController(void);
        static BOOL WriteCodec(DWORD dwRegister, WORD wValue);
        HRESULT InitializeCodec(void);
        void TakeInterrupts(void);
        DWORD ServiceInterrupt(void);
        void ServiceDpc(void);
        static UCHAR __stdcall InterruptHandler(KINTERRUPT *pInterrupt, LPVOID pvContext);
        static UCHAR __stdcall TakeInterruptsHandler(LPVOID pvContext);
        static void __stdcall DpcHandler(KDPC *pDpc, LPVOID pvContext, LPVOID pv1, LPVOID pv2);
        static void __stdcall ShutdownHandler(HAL_SHUTDOWN_REGISTRATION *pRegistration);
    public:
        CAc97Device(void);
        ~CAc97Device(void);
        HRESULT Initialize(DWORD dwFlags);
        void Terminate(void);
        HRESULT CreateChannel(DWORD dwChannel, CAc97Channel **ppChannel);
        void ReleaseChannel(DWORD dwChannel);
        CAc97Channel *GetChannel(DWORD dwChannel) { return m_apChannels[dwChannel]; }
    };

    /* ---------------------------------------------------------------- the chip as a whole (mcpxcore.cpp) */
    enum MCPX_FE_STATE { MCPX_FE_HALTED, MCPX_FE_FREE_RUNNING, MCPX_FE_TRAPS_ON, MCPX_FE_TRAPS_OFF };       /* 0x1ba406 */
    enum MCPX_SE_STATE { MCPX_SE_COUNTER_OFF, MCPX_SE_COUNTER_1, MCPX_SE_COUNTER_2, MCPX_SE_COUNTER_3, MCPX_SE_ON, MCPX_SE_OFF };     /* 0x1ba461 */

    class CMcpxCore {
    public:
        CDirectSoundSettings *m_pSettings;      /* 04 */
        CMcpxHeap *m_pHeap;                     /* 08 */
        CMcpxGPDspManager *m_pGpDspManager;     /* 0c */
        CMcpxEPDspManager *m_pEpDspManager;     /* 10 */
        CAc97Device m_Ac97;                     /* 14 */

        static MCPX_ALLOC_CONTEXT m_aMemory[MCPX_MEMORY_COUNT];                 /* 0x1ce848 */
        static const DWORD m_dwGpFifoSize;                                      /* 0x1ce06c */
        static const DWORD m_adwEpFifoSizes[2];                                 /* 0x1ce070  for the processor, for the digital output */

        CMcpxCore(CDirectSoundSettings *pSettings);
        virtual ~CMcpxCore(void);
        HRESULT Initialize(void);
        void Terminate(void);
        BOOL SetIdleVoice(BOOL fIdle);
        void EnableInterrupts(BOOL fEnable);
        void EnableMemoryWrites(BOOL fEnable);
        void SetFrontEndState(DWORD dwState);
        void SetSetupEngineState(DWORD dwState);
        void InitializeSetupEngine(void);
        HRESULT InitializeEP(void);
        static DWORD GetPhysicalAddress(LPVOID pvAddress, DWORD dwSize, DWORD *pdwOffset, DWORD *pdwContiguous);
        static DWORD MapPage(BYTE **ppbAddress, DWORD *pdwSize, DWORD *pdwMapped);
        static HRESULT AllocateContext(MCPX_ALLOC_CONTEXT *pContext, DWORD dwAlignment, DWORD dwProtect);
    private:
        HRESULT AllocateMemory(void);
        HRESULT InitializeFrontEnd(void);
        HRESULT InitializeVoiceProcessor(void);
        HRESULT InitializeAc97(void);
        HRESULT InitializeGP(void);
        HRESULT InitializeDsps(void);
    };
    /* a hardware voice in the memory that the chip works on */
    __inline MCPX_HW_VOICE *McpxGetVoice(DWORD hVoice) { return (MCPX_HW_VOICE *)CMcpxCore::m_aMemory[MCPX_MEMORY_VOICES].VirtualAddress + hVoice; }
}
#endif
