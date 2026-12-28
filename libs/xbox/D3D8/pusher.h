/* How a command for the graphics chip is written into the push buffer. First a word that says what follows: bits 18 to 28 the number of values, bits 13 to 15
   the part of the chip that is meant ("subchannel"), bits 2 to 12 the command ("method"). Then the values. With several values the first is for this command,
   the second for the command 4 higher, and so on; with PUSHER_NOINC all are for the same one. A word that is an address + 1 is a jump: the chip reads on there
   (pusher.cpp).
   The commands of the 3D part are called NV097_, after the number of its class (miniport.h). Those that set states are in state.h, those of one file alone in
   that file.
   Names from the reference (D3D/pusher.h), but for those marked as ours. */
#ifndef D3D8_PUSHER_H
#define D3D8_PUSHER_H
#include "device.h"

#define PUSHER_METHOD(method, count) (((count) << 18) + (method))
#define PUSHER_NOINC 0x40000000             /* all values go to the same command */
#define PUSH_JUMP 1                         /* ours: added to an address (as the chip counts it): the chip reads on there */

#define NV097_NO_OPERATION 0x0100           /* with a value other than 0 the chip stops and interrupts the processor: a "software method", NVX_ below */
#define NV097_WAIT_FOR_IDLE 0x0110          /* do not begin the next command before everything is drawn */
#define NV097_SET_FLIP_READ 0x0120          /* which buffer is shown, which is drawn to, and how many there are: the chip counts them round */
#define NV097_FLIP_INCREMENT_WRITE 0x012c   /* the buffer is finished: count on to the next one */
#define NV097_FLIP_STALL 0x0130             /* wait until that one is no longer shown. The processor counts the shown ones on (ShowDueFlips in interrupt.cpp) */
#define NV097_SET_COMBINER_ALPHA_ICW 0x0260
#define NV097_SET_SURFACE_FORMAT 0x0208     /* what the render target and the depth buffer hold (GetSurfaceFormat in pixeljar.cpp), and how the pixels lie: */
#define NV097_SET_SURFACE_FORMAT_TYPE_PITCH 0x100   /* line after line */
#define NV097_SET_SURFACE_FORMAT_TYPE_SWIZZLE 0x200 /* in the chip's own order */
#define NV097_SET_SURFACE_PITCH 0x020c
#define NV097_SET_SURFACE_COLOR_OFFSET 0x0210
#define NV097_SET_SURFACE_ZETA_OFFSET 0x0214
#define NV097_SET_DEPTH_TEST_ENABLE 0x030c
#define NV097_SET_STENCIL_TEST_ENABLE 0x032c
#define NV097_SET_LINE_WIDTH 0x0380
#define NV097_SET_CLIP_MIN 0x0394
#define NV097_SET_SPECULAR_ENABLE 0x03b8
#define NV097_SET_COMBINER_ALPHA_OCW 0x0aa0
#define NV097_SET_COMBINER_COLOR_ICW 0x0ac0
#define NV097_SET_COMBINER_COLOR_OCW 0x1e40
#define NV097_SET_COMBINER_CONTROL 0x1e60
#define NV097_SET_ZSTENCIL_CLEAR_VALUE 0x1d8c
#define NV097_SET_CLEAR_RECT_HORIZONTAL 0x1d98
#define NV097_SET_TRANSFORM_EXECUTION_MODE 0x1e94    /* who transforms the vertices; a second value: whether the program may write constants */
#define TRANSFORM_MODE_FIXED 4              /* ours: the chip by itself */
#define TRANSFORM_MODE_PROGRAM 6            /* ours: the program that is loaded */
#define NV097_SET_TRANSFORM_PROGRAM_LOAD 0x1e9c      /* the number of the instruction that the next NV097_SET_TRANSFORM_PROGRAM is written to */
#define NV097_SET_TRANSFORM_PROGRAM_START 0x1ea0     /* the number of the instruction with which the program begins */

/* The value of a software method: what the processor is to do in the lowest five bits, a number for it in the others. CMiniport::ServiceSoftwareMethod
   (interrupt.cpp) does it. */
#define NVX_MASK 0x1f                       /* ours */
#define NVX_SHIFT 5                         /* ours */
#define NVX_FLIP_IMMEDIATE 1                /* a swap: show a buffer. The number is its address and when (FLIP_ below), so in spite of the name it need not be at once */
#define NVX_WAKE_PROCESSOR 5                /* ours: set the event that BlockOnTime waits for */
#define NVX_CALL_FUNCTION 6                 /* ours: call a function whose address stands in the clear value for depth, with the clear value for color. Nothing in this program sends this and the next */
#define NVX_CALL_FUNCTION_7 7               /* ours: the same */
#define NVX_DXT1_NOISE_ENABLE 8             /* ours: D3DRS_DXT1NOISEENABLE */
#define NVX_SET_REGISTER 9                  /* ours: write the clear value for color into the register whose address is the clear value for depth */
#define NVX_NOTHING 11                      /* ours */
#define NVX_PUSHRUN_AT_RETURNED 12          /* ours: the chip has come back from the recorded push buffer whose PUSHRUN lies at this address */
#define NVX_PUSHRUN_RETURNED 13             /* ours: the same; the number is the place in m_PushRuns */
#define NVX_PUSHRUN_AT_FINISH 14            /* ours: as 12, but m_PushRunsPending does not count it */

/* The number of NVX_FLIP_IMMEDIATE: the address of the buffer, and in its lowest four bits, which are free, when to show it. The names are ours */
#define FLIP_INTERVAL_MASK 7                /* so many vertical blanks after the last swap */
#define FLIP_NO_WAIT 8                      /* if that time is past, now and not in the next vertical blank */
#define FLIP_BITS 15

__forceinline void Push1(PPUSH pPush, DWORD method, DWORD value)
{
    pPush[0] = PUSHER_METHOD(method, 1);
    pPush[1] = value;
}
__forceinline void Push2(PPUSH pPush, DWORD method, DWORD a, DWORD b)
{
    pPush[0] = PUSHER_METHOD(method, 2);
    pPush[1] = a;
    pPush[2] = b;
}
__forceinline void Push3(PPUSH pPush, DWORD method, DWORD a, DWORD b, DWORD c)
{
    pPush[0] = PUSHER_METHOD(method, 3);
    pPush[1] = a;
    pPush[2] = b;
    pPush[3] = c;
}
__forceinline void Push2f(PPUSH pPush, DWORD method, float a, float b)
{
    pPush[0] = PUSHER_METHOD(method, 2);
    *(float *)&pPush[1] = a;
    *(float *)&pPush[2] = b;
}
/* The subchannels: which object of the chip a command is for (InitializeObjects in dxgcreate.cpp puts one behind each number). 0 is the 3D part; the two that
   copy rectangles have numbers of their own. */
#define SUBCH_RECTCOPY 2                    /* copies: NV15_IMAGE_BLIT */
#define SUBCH_RECTCOPYSURFACES 3            /* knows from where to where: NV10_CONTEXT_SURFACES_2D */
#define PUSHER_METHOD_SUBCH(subch, method, count) (((count) << 18) + ((subch) << 13) + (method))
#define NV062_SET_COLOR_FORMAT 0x0300       /* the size of a pixel; then the two pitches */
#define NV062_COLOR_FORMAT_8BITS 1          /* ours, as the next two */
#define NV062_COLOR_FORMAT_16BITS 4
#define NV062_COLOR_FORMAT_32BITS 0xa
#define NV062_SET_OFFSET_SOURCE 0x0308
#define NV05F_CONTROL_POINT_IN 0x0300       /* from, to, size: with the third the copy begins */

/* The first word alone; the caller writes the values. */
__forceinline void PushCount(PPUSH pPush, DWORD method, DWORD count)
{
    pPush[0] = PUSHER_METHOD(method, count);
}
#endif
