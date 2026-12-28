/* The registers of the graphics chip and its own memory, for the files that talk to it (mpcore.cpp, mphal.cpp, mpscan.cpp, interrupt.cpp and a few functions of
   others). A register is a place in memory, m_RegisterBase + its number.
   The parts of the chip, by the names of their registers: PMC switches the others on and says who interrupts; PBUS the bus; PFIFO fetches the commands from the
   push buffer; PGRAPH carries them out; PTIMER is a clock with an alarm; PFB the memory and its tiles; PCRTC and PRAMDAC the output to the television; PVIDEO
   the overlay. PRAMIN is a piece of memory for the chip alone: there it finds its objects and keeps the state of a channel.
   Where the names come from: the registers (NV_...) and their bits are called as those who write drivers for NVidia's chips commonly call them. They are
   general knowledge, with no source noted, and some had been seen in the reference before (libs/README.md); no file at hand has them, so nothing proves a name. The numbers
   are the program's. The members of CMiniport: the reference. Ours are marked. */
#ifndef D3D8_MINIPORT_H
#define D3D8_MINIPORT_H
#include "device.h"

#define NV_PMC_INTR_0 0x00000100            /* which parts of the chip want the processor */
#define NV_PMC_INTR_0_PFIFO_PENDING 0x00000100
#define NV_PMC_INTR_0_PGRAPH_PENDING 0x00001000
#define NV_PMC_INTR_0_PVIDEO_PENDING 0x00010000
#define NV_PMC_INTR_0_PTIMER_PENDING 0x00100000
#define NV_PMC_INTR_0_PCRTC_PENDING 0x01000000
#define NV_PCRTC_INTR_0 0x00600100          /* the vertical blank. Writing a 1 into a bit of an ..._INTR register takes the interrupt back, for all parts */
#define NV_PCRTC_INTR_EN_0 0x00600140
#define NV_PGRAPH_STATUS 0x00400700         /* 0 if nothing is being drawn */
#define NV_PGRAPH_CTX_CONTROL 0x00400144
#define NV_PGRAPH_CHANNEL_CTX_TABLE 0x00400780
#define NV_PGRAPH_CHANNEL_CTX_POINTER 0x00400784    /* where the state of a channel lies, and what to do with it */
#define NV_PGRAPH_CHANNEL_CTX_TRIGGER 0x00400788
#define NV_PGRAPH_CHANNEL_CTX_TRIGGER_READ_IN 1
#define NV_PGRAPH_CHANNEL_CTX_TRIGGER_WRITE_OUT 2
#define NV_PRAMIN 0x00700000                /* the chip's own memory; places in it are counted in units of 16 bytes */
/* For mpcore.cpp. What we made up is marked. */
#define NV_PMC_INTR_EN_0 0x00000140
#define NV_PMC_ENABLE 0x00000200            /* a bit for each part of the chip; off and on again resets the part */
#define NV_PMC_ENABLE_PGRAPH 0x00001000
#define NV_PBUS_PCI_NV_0 0x00001800         /* the chip's name on the PCI bus */
#define NV_PBUS_PCI_NV_1 0x00001804
#define NV_PBUS_PCI_NV_1_BUS_MASTER 0x00000004
#define NV_PBUS_PCI_NV_2 0x00001808
#define NV_PBUS_PCI_NV_3 0x0000180c
#define NV_PBUS_PCI_NV_12 0x00001830
#define NV_PBUS_PCI_NV_19 0x0000184c
#define NV_PFIFO_TIMESLICE 0x00002044       /* ours */
#define NV_PFIFO_INTR_0 0x00002100
#define NV_PFIFO_INTR_0_CACHE_ERROR 0x00000001
#define NV_PFIFO_INTR_0_DMA_PUSHER 0x00001000       /* a word in the push buffer that is no command */
#define NV_PFIFO_INTR_0_SEMAPHORE 0x00100000
#define NV_PFIFO_INTR_0_ACQUIRE_TIMEOUT 0x01000000
#define NV_PFIFO_INTR_EN_0 0x00002140
#define NV_PFIFO_RUNOUT_STATUS 0x00002400
#define NV_PFIFO_RUNOUT_STATUS_EMPTY 0x10
/* CACHE0 and CACHE1 are the two queues in which PFIFO keeps commands that it has read and PGRAPH has not yet taken; Direct3D uses CACHE1 and switches CACHE0
   off. "Push" is what goes in, "pull" what goes out, "DMA" the reading from memory. */
#define NV_PFIFO_CACHES 0x00002500          /* 0: PFIFO stands still. It must, while its other registers are changed */
#define NV_PFIFO_DMA 0x00002508             /* a bit for each channel that still has commands in memory */
#define NV_PFIFO_CACHE0_PUSH0 0x00003000
#define NV_PFIFO_CACHE0_PULL0 0x00003050
#define NV_PFIFO_CACHE1_PUSH0 0x00003200
#define NV_PFIFO_CACHE1_PUT 0x00003210
#define NV_PFIFO_CACHE1_STATUS 0x00003214
#define NV_PFIFO_CACHE1_STATUS_EMPTY 0x10
#define NV_PFIFO_CACHE1_DMA_PUSH 0x00003220
#define NV_PFIFO_CACHE1_DMA_PUSH_BUSY 0x10
#define NV_PFIFO_CACHE1_DMA_PUSH_SUSPENDED 0x1000   /* PFIFO has stopped reading; ServiceFifoInterrupt lets it go on */
#define NV_PFIFO_CACHE1_DMA_STATE 0x00003228
#define NV_PFIFO_CACHE1_DMA_PUT 0x00003240  /* how far the commands are written, and how far they are read */
#define NV_PFIFO_CACHE1_DMA_GET 0x00003244
#define NV_PFIFO_CACHE1_PULL0 0x00003250
#define NV_PFIFO_CACHE1_HASH 0x00003258
#define NV_PFIFO_CACHE1_GET 0x00003270
#define NV_PTIMER_INTR_EN_0 0x00009140
#define NV_PTIMER_NUMERATOR 0x00009200      /* these two make the timer's speed out of that of the chip's clock */
#define NV_PTIMER_DENOMINATOR 0x00009210
#define NV_PTIMER_TIME_0 0x00009400         /* the time in nanoseconds, lower and upper half */
#define NV_PTIMER_TIME_1 0x00009410
#define NV_PTIMER_ALARM_0 0x00009420        /* it interrupts when the lower half gets here */
#define NV_PVIDEO_INTR 0x00008100
#define NV_PFB_CFG0 0x00100200
#define NV_PFB_CFG1 0x00100204
#define NV_PFB_CSTATUS 0x0010020c           /* how much memory there is */
/* The eight tiles: TILE where one begins, with the bits below; TLIMIT its last byte; TSIZE its pitch; ZCOMP how depths are compressed in it */
#define NV_PFB_TILE_VALID 1
#define NV_PFB_TILE_ZBUFFER 2               /* ours: set for D3DTILE_FLAGS_ZBUFFER */
#define NV_PFB_TILE(i) (0x00100240 + (i) * 16)
#define NV_PFB_TLIMIT(i) (0x00100244 + (i) * 16)
#define NV_PFB_TSIZE(i) (0x00100248 + (i) * 16)
#define NV_PFB_ZCOMP(i) (0x00100300 + (i) * 4)
#define NV_PFB_ZCOMP_VALID 0x80000000       /* ours: also in ZCOMP_OFFSET */
#define NV_PFB_ZCOMP_32BITS 0x04000000      /* ours: set for D3DTILE_FLAGS_Z32BITS */
#define NV_PFB_ZCOMP_OFFSET 0x00100324      /* ours */
#define NV_PGRAPH_INTR 0x00400100
#define NV_PGRAPH_INTR_NOTIFY 0x00000001
#define NV_PGRAPH_INTR_CONTEXT_SWITCH 0x00001000    /* a command for a channel whose state is not loaded */
#define NV_PGRAPH_INTR_ERROR 0x00100000     /* a command that PGRAPH cannot carry out; a software method is one too */
#define NV_PGRAPH_INTR_EN 0x00400140
#define NV_PGRAPH_FIFO 0x00400720           /* 0: PGRAPH takes no commands from PFIFO */
#define NV_PGRAPH_RDI_INDEX 0x00400750      /* the way into PGRAPH's inner memory: write the place here, then the value into RDI_DATA. The place goes on by itself after each value */
#define NV_PGRAPH_RDI_DATA 0x00400754
#define NV_PGRAPH_TILE(i) (0x00400900 + (i) * 16)      /* PGRAPH has copies of the tile registers; both must always be the same */
#define NV_PGRAPH_TLIMIT(i) (0x00400904 + (i) * 16)
#define NV_PGRAPH_TSIZE(i) (0x00400908 + (i) * 16)
#define NV_PGRAPH_ZCOMP(i) (0x00400980 + (i) * 4)
#define NV_PGRAPH_ZCOMP_OFFSET 0x004009a0   /* ours */
#define NV_PGRAPH_CFG0_COPY 0x004009a4      /* ours: of NV_PFB_CFG0 and CFG1 */
#define NV_PGRAPH_CFG1_COPY 0x004009a8
#define NV_PGRAPH_SWITCHES_0 0x00400094     /* ours: switches for some render states: CommonSetDebugRegisters in state.cpp */
#define NV_PGRAPH_SWITCHES_1 0x00400b80
/* and a second copy in its inner memory. The names are ours */
#define NV_PGRAPH_RDI_MEMORY(offset) (0x00ea0000 | (offset))
#define NV_PGRAPH_RDI_CFG0 0x00
#define NV_PGRAPH_RDI_CFG1 0x04
#define NV_PGRAPH_RDI_ZCOMP_OFFSET 0x0c
#define NV_PGRAPH_RDI_TILE(i) ((0x10 + (i) * 4) & 0x1ffc)
#define NV_PGRAPH_RDI_TLIMIT(i) ((0x30 + (i) * 4) & 0x1ffc)
#define NV_PGRAPH_RDI_TSIZE(i) ((0x50 + (i) * 4) & 0x1ffc)
#define NV_PGRAPH_RDI_ZCOMP(i) ((0x90 + (i) * 4) & 0x1ffc)
#define NV_USER 0x00800000                  /* the channels' own registers (CDevice::CHANNEL), 64 KB for each channel */
#define NV_USER_CHANNEL_SIZE 0x10000        /* ours */
#define NV_PRMCIO_CRX 0x006013d4            /* the number of the VGA register that is to be read or written next (mphal.cpp) */

/* A bit of this port of the console says which field the television is being sent. The names are ours */
#define FIELD_PORT 0x80c0
#define FIELD_PORT_BIT 5

#define NUM_FIFOS_NV20 2                    /* how many channels Direct3D counts; the number itself means "none" */

/* m_DisplayMode: how a buffer becomes fields. The names are ours, after what HalDacSetStart (mpscan.cpp) and the interrupt do with each */
#define DISPLAY_FIELD_MASK 0xc0000000
#define DISPLAY_FIELD_REVERSED 0x40000000   /* the odd and the even field are the other way round: the modes with 50 fields a second */
#define DISPLAY_FIELD_FRAME 0x80000000      /* the modes of a high-definition television: 480 and 720 lines in whole frames, 1080 in fields */

/* Reads and writes a register: Ptr is m_RegisterBase. volatile, because each access does something in the chip. */
inline ULONG REG_RD32(void *Ptr, ULONG Addr) { return *(volatile DWORD *)((BYTE *)Ptr + Addr); }
inline void REG_WR32(void *Ptr, ULONG Addr, ULONG Val) { *(volatile DWORD *)((BYTE *)Ptr + Addr) = Val; }
/* The same for the chip's own memory: inst in units of 16 bytes, off in bytes */
#define INST_RD32(base, inst, off) (*(volatile DWORD *)((BYTE *)(base) + (((inst) + (NV_PRAMIN >> 4)) << 4) + (off)))
#define INST_WR32(base, inst, off, val) (INST_RD32(base, inst, off) = (val))

/* Classes: the kinds of objects. A DMA class is a stretch of memory, the others take commands and draw or copy, or keep a setting for one that does */
#define NV01_CONTEXT_DMA_FROM_MEMORY 0x02
#define NV01_CONTEXT_DMA_TO_MEMORY 0x03
#define NV01_CONTEXT_DMA_IN_MEMORY 0x3d
#define NV01_CONTEXT_BETA 0x12
#define NV01_CONTEXT_CLIP_RECTANGLE 0x19
#define NV1_NULL 0x30
#define NV03_MEMORY_TO_MEMORY_FORMAT 0x39
#define NV03_CONTEXT_ROP 0x43
#define NV04_CONTEXT_PATTERN 0x44
#define NV04_CONTEXT_COLOR_KEY 0x57
#define NV10_CONTEXT_SURFACES_2D 0x62
#define NV04_CONTEXT_BETA 0x72
#define NV20_KELVIN_PRIMITIVE 0x97          /* everything in 3D */
#define NV15_IMAGE_BLIT 0x9f
#endif
