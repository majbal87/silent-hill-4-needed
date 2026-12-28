/*
 * miint.cpp
 *
 * The slow but exact inverse DCT with MMX.
 *
 * Not in the public libjpeg: Microsoft added this file. In the PC kit's d3dx8.lib it is miint.obj; the names of the function and of the constants are from there, the
 * names of the parameters and variables are mine, chosen after jidctint.c, which does the same steps in C.
 * Most likely written by hand in assembly in the original as well: MMX, which this compiler never writes by itself (its built-in functions for MMX were not tried).
 */

#define JPEG_INTERNALS
#include "jinclude.h"
#include "jpeglib.h"
#include "jdct.h"

namespace D3DX {

static const __int64 const_0_2986              = 0x0000098e0000098e;	/* these: the number in the name, in parts of 8192 */
static const __int64 const_0_3901              = 0x00000c7c00000c7c;
static const __int64 const_0_54119             = 0x0000115100001151;
static const __int64 const_0_7653              = 0x0000187e0000187e;
static const __int64 const_0_899               = 0x00001ccd00001ccd;
static const __int64 const_1_175               = 0x000025a1000025a1;
static const __int64 const_1_501               = 0x0000300b0000300b;
static const __int64 const_1_8477              = 0x00003b2100003b21;
static const __int64 const_1_961               = 0x00003ec500003ec5;
static const __int64 const_2_053               = 0x000041b3000041b3;
static const __int64 const_2_562               = 0x0000520300005203;
static const __int64 const_3_072               = 0x0000625400006254;
static const __int64 const_all_ones            = 0xffffffffffffffff;
static const __int64 const_0_1_0_1             = 0x0000000100000001;
static const __int64 const_1_0                 = 0x0000000100000001;
static const __int64 const_round               = 0x0000040000000400;
static const __int64 const_round_two           = 0x0002000000020000;
static const __int64 const_mask                = 0x000003ff000003ff;	/* 1023 twice */
static const __int64 const_00_1_84_00_0_765    = 0x00003b210000187e;
static const __int64 const_00_0_5411_00_00     = 0x0000115100000000;
static const __int64 const_3_072_00_1_501_00   = 0x62540000300b0000;
static const __int64 const_0_2986_00_2_053_00  = 0x098e000041b30000;
static const __int64 const_0_899_00_2_562_00   = 0x1ccd000052030000;
static const __int64 const_1_96_00_0_3901_00   = 0x3ec500000c7c0000;
static const __int64 const_1_175_00_00_00      = 0x25a1000000000000;


/*
 * coef_block: 64 numbers; quant_table: what each is to be multiplied by; workspace: room for the result of the first pass;
 * output_buf: eight rows of the picture, output_col: the column to begin at; range_limit: the table that keeps a value within 0 to 255.
 */

GLOBAL(void)
midct8x8llm (short *coef_block, short *quant_table, short *workspace, unsigned char **output_buf, unsigned int output_col, unsigned char *range_limit)
{
    __int64 t0, t1, t2, t3, t4, t5, t6, t7, t8, t9, t10, t11, t12, t13, t14, t15, t16, t17, t18, t19, t20, t21, t22, t23, t24, t25, t26, t27, t28;
    short *inptr, *wsptr, *quantptr;
    int row, count;

    __asm {
        mov        esi, coef_block
        mov        edi, quant_table
        mov        inptr, esi
        mov        quantptr, edi
        mov        esi, workspace
        mov        count, 2
        mov        wsptr, esi

column:
        mov        esi, inptr
        mov        edi, quantptr
        movq       mm0, [esi+32]
        movq       mm1, [edi+32]
        movq       mm2, [esi+96]
        pmullw     mm0, mm1
        movq       mm3, [edi+96]
        movq       mm6, const_0_7653
        pmullw     mm2, mm3
        movq       mm7, const_1_8477
        movq       mm4, mm0
        pmaddwd    mm4, mm6
        movq       mm5, mm0
        movq       mm3, mm2
        psrlq      mm5, 16
        movq       mm1, const_0_54119
        pmaddwd    mm5, mm6
        psrlq      mm3, 16
        paddw      mm0, mm2
        pmaddwd    mm2, mm7
        movq       mm6, mm0
        psrlq      mm6, 16
        pmaddwd    mm3, mm7
        movq       mm7, const_all_ones
        pmaddwd    mm0, mm1
        pmaddwd    mm6, mm1
        pxor       mm2, mm7
        movq       mm1, const_0_1_0_1
        pxor       mm3, mm7
        paddd      mm2, mm1
        paddd      mm3, mm1
        paddd      mm2, mm0
        paddd      mm4, mm0
        movq       mm0, [esi]
        paddd      mm3, mm6
        movq       mm1, [edi]
        paddd      mm5, mm6
        movq       mm6, [esi+64]
        pmullw     mm0, mm1
        movq       mm7, [edi+64]
        nop
        movq       t0, mm2
        pmullw     mm6, mm7
        movq       mm7, const_1_0
        movq       mm1, mm0
        paddw      mm0, mm6
        nop
        psubw      mm1, mm6
        movq       mm6, mm0
        pmaddwd    mm0, mm7
        psrlq      mm6, 16
        pmaddwd    mm6, mm7
        movq       mm2, mm1
        pmaddwd    mm1, mm7
        psrlq      mm2, 16
        pmaddwd    mm2, mm7
        pslld      mm0, 13
        movq       mm7, mm4
        pslld      mm6, 13
        paddd      mm4, mm0
        psubd      mm0, mm7
        movq       mm7, mm5
        pslld      mm2, 13
        movq       t2, mm0
        paddd      mm5, mm6
        movq       mm0, t0
        psubd      mm6, mm7
        movq       t4, mm5
        movq       mm7, mm3
        movq       t6, mm6
        paddd      mm3, mm2
        movq       t8, mm4
        pslld      mm1, 13
        movq       t10, mm3
        psubd      mm2, mm7
        movq       mm6, [esi+16]
        movq       mm3, mm0
        movq       t12, mm2
        paddd      mm0, mm1
        movq       mm7, [edi+16]
        movq       t14, mm0
        psubd      mm1, mm3
        movq       mm0, [esi+112]
        pmullw     mm6, mm7
        movq       t16, mm1
        movq       mm1, [edi+112]
        movq       mm2, [esi+80]
        pmullw     mm0, mm1
        movq       mm3, [edi+80]
        movq       mm4, [esi+48]
        pmullw     mm2, mm3
        movq       mm5, [edi+48]
        movq       mm1, mm0
        movq       t18, mm6
        pmullw     mm4, mm5
        movq       t20, mm0
        paddw      mm0, mm6
        movq       t22, mm2
        movq       mm3, mm2
        movq       t24, mm4
        paddw      mm2, mm4
        paddw      mm1, mm4
        movq       mm4, const_1_175
        paddw      mm3, mm6
        movq       mm5, mm1
        movq       mm7, mm0
        psrlq      mm7, 16
        paddw      mm5, mm3
        movq       mm6, mm5
        pmaddwd    mm5, mm4
        pmaddwd    mm0, const_0_899
        psrlq      mm6, 16
        pmaddwd    mm6, mm4
        movq       mm4, mm2
        movq       t26, mm5
        psrlq      mm4, 16
        pxor       mm0, const_all_ones
        movq       mm5, mm1
        movq       t27, mm6
        psrlq      mm5, 16
        movq       mm6, const_2_562
        nop
        paddd      mm0, const_0_1_0_1
        pmaddwd    mm2, mm6
        movq       t7, mm0
        pmaddwd    mm4, mm6
        pmaddwd    mm7, const_0_899
        movq       mm0, mm3
        movq       mm6, const_1_961
        psrlq      mm0, 16
        pxor       mm2, const_all_ones
        pmaddwd    mm1, mm6
        paddd      mm2, const_0_1_0_1
        pmaddwd    mm5, mm6
        movq       mm6, const_0_3901
        nop
        pxor       mm4, const_all_ones
        pmaddwd    mm3, mm6
        paddd      mm4, const_0_1_0_1
        pmaddwd    mm0, mm6
        movq       mm6, const_all_ones
        nop
        pxor       mm1, mm6
        pxor       mm7, mm6
        paddd      mm1, const_0_1_0_1
        pxor       mm5, mm6
        paddd      mm7, const_0_1_0_1
        pxor       mm3, mm6
        paddd      mm5, const_0_1_0_1
        nop
        movq       t15, mm7
        pxor       mm0, mm6
        paddd      mm1, t26
        nop
        movq       mm6, t7
        nop
        paddd      mm5, t27
        paddd      mm6, mm1
        paddd      mm3, const_0_1_0_1
        paddd      mm1, mm2
        paddd      mm0, const_0_1_0_1
        paddd      mm7, mm5
        paddd      mm3, t26
        paddd      mm5, mm4
        paddd      mm0, t27
        paddd      mm2, mm3
        paddd      mm3, t7
        paddd      mm4, mm0
        paddd      mm0, t15
        movq       t28, mm1
        nop
        movq       t17, mm0
        nop
        movq       mm0, t20
        nop
        movq       t9, mm2
        movq       mm1, mm0
        movq       mm2, const_0_2986
        psrlq      mm1, 16
        movq       t19, mm3
        pmaddwd    mm0, mm2
        movq       mm3, t22
        pmaddwd    mm1, mm2
        movq       t5, mm4
        movq       mm2, mm3
        movq       mm4, const_2_053
        psrlq      mm2, 16
        movq       t21, mm5
        pmaddwd    mm3, mm4
        movq       mm5, t24
        pmaddwd    mm2, mm4
        movq       t11, mm6
        movq       mm4, mm5
        movq       mm6, const_3_072
        psrlq      mm4, 16
        movq       t23, mm7
        pmaddwd    mm5, mm6
        movq       mm7, t18
        pmaddwd    mm4, mm6
        paddd      mm0, t11
        movq       mm6, mm7
        paddd      mm1, t23
        psrlq      mm6, 16
        movq       t3, mm0
        nop
        movq       mm0, const_1_501
        nop
        movq       t25, mm1
        pmaddwd    mm7, mm0
        paddd      mm3, t9
        pmaddwd    mm6, mm0
        movq       mm0, t8
        nop
        paddd      mm7, t19
        nop
        paddd      mm6, t17
        psubd      mm0, mm7
        movq       mm1, t4
        nop
        movq       t13, mm3
        psubd      mm1, mm6
        movq       mm3, const_round
        nop
        paddd      mm2, t5
        paddd      mm0, mm3
        paddd      mm7, t8
        psrad      mm0, 11
        movq       t1, mm2
        paddd      mm1, mm3
        paddd      mm6, t4
        psrad      mm1, 11
        paddd      mm5, t28
        movq       mm2, mm0
        paddd      mm4, t21
        punpcklwd  mm0, mm1
        paddd      mm6, mm3
        punpckhwd  mm2, mm1
        paddd      mm7, mm3
        punpckldq  mm0, mm2
        mov        edi, wsptr
        movq       [edi+112], mm0
        psrad      mm6, 11
        movq       mm2, t14
        psrad      mm7, 11
        psubd      mm2, mm5
        movq       mm0, mm7
        movq       mm1, t10
        punpcklwd  mm7, mm6
        psubd      mm1, mm4
        punpckhwd  mm0, mm6
        paddd      mm5, t14
        punpckldq  mm7, mm0
        paddd      mm4, t10
        paddd      mm2, mm3
        paddd      mm1, mm3
        paddd      mm5, mm3
        paddd      mm4, mm3
        psrad      mm2, 11
        movq       [edi], mm7
        psrad      mm1, 11
        movq       mm0, mm2
        psrad      mm5, 11
        movq       mm6, t16
        punpcklwd  mm2, mm1
        punpckhwd  mm0, mm1
        movq       mm1, mm5
        movq       mm7, t12
        punpckldq  mm2, mm0
        movq       [edi+96], mm2
        psrad      mm4, 11
        movq       mm2, mm6
        punpcklwd  mm5, mm4
        paddd      mm6, t13
        punpckhwd  mm1, mm4
        psubd      mm2, t13
        punpckldq  mm5, mm1
        movq       [edi+16], mm5
        movq       mm0, mm7
        paddd      mm7, t1
        paddd      mm6, mm3
        psubd      mm0, t1
        paddd      mm7, mm3
        paddd      mm2, mm3
        psrad      mm7, 11
        paddd      mm0, mm3
        psrad      mm6, 11
        movq       mm1, mm6
        psrad      mm2, 11
        movq       mm4, t2
        punpcklwd  mm6, mm7
        movq       mm5, mm4
        punpckhwd  mm1, mm7
        paddd      mm4, t3
        punpckldq  mm6, mm1
        psubd      mm5, t3
        psrad      mm0, 11
        movq       [edi+32], mm6
        movq       mm6, mm2
        paddd      mm4, mm3
        punpcklwd  mm2, mm0
        paddd      mm5, mm3
        punpckhwd  mm6, mm0
        movq       mm0, t6
        punpckldq  mm2, mm6
        movq       mm1, mm0
        psrad      mm4, 11
        paddd      mm0, t25
        psrad      mm5, 11
        paddd      mm0, mm3
        movq       mm6, mm4
        psubd      mm1, t25
        psrad      mm0, 11
        paddd      mm1, mm3
        punpcklwd  mm4, mm0
        movq       mm3, mm5
        punpckhwd  mm6, mm0
        movq       [edi+80], mm2
        punpckldq  mm4, mm6
        psrad      mm1, 11
        movq       [edi+48], mm4
        punpcklwd  mm5, mm1
        punpckhwd  mm3, mm1
        punpckldq  mm5, mm3
        add        inptr, 8
        add        quantptr, 8
        movq       [edi+64], mm5
        add        wsptr, 8
        mov        eax, count
        dec        eax
        mov        count, eax
        jne        column
        mov        esi, workspace
        mov        count, 8
        mov        wsptr, esi
        mov        row, 0

row_loop:
        mov        esi, wsptr
        mov        edi, output_buf
        movq       mm0, [esi]
        movq       mm1, [esi+8]
        movq       mm2, mm0
        movq       mm3, mm0
        paddw      mm2, mm1
        movq       mm4, mm2
        punpckhdq  mm3, mm1
        pmaddwd    mm3, const_00_1_84_00_0_765
        movq       mm6, mm0
        pmaddwd    mm2, const_00_0_5411_00_00
        psubw      mm6, mm1
        punpckldq  mm4, mm6
        movq       mm6, mm0
        movq       mm5, mm3
        pslld      mm4, 16
        pxor       mm3, const_all_ones
        punpckhdq  mm2, mm2
        paddd      mm3, const_0_1_0_1
        psrad      mm4, 3
        psrlq      mm3, 32
        movq       mm7, mm4
        punpckldq  mm5, mm3
        movq       mm3, mm0
        paddd      mm5, mm2
        paddw      mm3, mm1
        paddd      mm4, mm5
        psubd      mm7, mm5
        movq       mm5, mm3
        movq       mm2, mm0
        pmaddwd    mm0, const_3_072_00_1_501_00
        punpckldq  mm5, mm5
        paddw      mm5, mm3
        punpckldq  mm2, mm2
        pmaddwd    mm5, const_1_175_00_00_00
        punpckhdq  mm6, mm2
        pmaddwd    mm3, const_1_96_00_0_3901_00
        paddw      mm6, mm1
        pmaddwd    mm6, const_0_899_00_2_562_00
        nop
        pmaddwd    mm1, const_0_2986_00_2_053_00
        punpckhdq  mm5, mm5
        movq       mm2, const_0_1_0_1
        nop
        pxor       mm3, const_all_ones
        nop
        pxor       mm6, const_all_ones
        paddd      mm3, mm2
        paddd      mm6, mm2
        paddd      mm3, mm5
        movq       mm5, mm6
        paddd      mm6, mm3
        movq       mm2, mm5
        punpckldq  mm5, mm5
        punpckhdq  mm2, mm5
        paddd      mm1, mm6
        paddd      mm2, mm3
        movq       mm5, mm1
        movq       mm3, mm4
        paddd      mm0, mm2
        movq       mm2, mm7
        punpckldq  mm5, mm5
        punpckhdq  mm1, mm5
        psubd      mm3, mm0
        movq       mm5, const_round_two
        paddd      mm0, mm4
        movq       mm6, const_mask
        psubd      mm2, mm1
        paddd      mm0, mm5
        paddd      mm1, mm7
        paddd      mm1, mm5
        psrad      mm0, 18
        paddd      mm3, mm5
        psrad      mm1, 18
        paddd      mm2, mm5
        psrad      mm3, 18
        pand       mm1, mm6
        psrad      mm2, 18
        movd       ebx, mm1
        psrlq      mm1, 32
        mov        ecx, range_limit
        add        edi, row
        movd       edx, mm1
        pand       mm0, mm6
        mov        ah, byte ptr [ecx+ebx]
        mov        edi, dword ptr [edi]
        movd       ebx, mm0
        psrlq      mm0, 32
        mov        al, byte ptr [ecx+edx]
        add        row, 4
        movd       edx, mm0
        pand       mm3, mm6
        add        edi, output_col
        shl        eax, 16
        mov        al, byte ptr [ecx+ebx]
        mov        ah, byte ptr [ecx+edx]
        movd       mm4, eax
        pand       mm2, mm6
        movd       ebx, mm3
        psrlq      mm3, 32
        movd       edx, mm3
        mov        ah, byte ptr [ecx+ebx]
        mov        al, byte ptr [ecx+edx]
        movd       ebx, mm2
        psrlq      mm2, 32
        shl        eax, 16
        movd       edx, mm2
        mov        al, byte ptr [ecx+ebx]
        mov        ah, byte ptr [ecx+edx]
        movd       mm5, eax
        punpckldq  mm4, mm5
        add        wsptr, 16
        mov        eax, count
        movq       [edi], mm4
        dec        eax
        mov        count, eax
        jne        row_loop
        emms
    }
}

} /* namespace D3DX */
