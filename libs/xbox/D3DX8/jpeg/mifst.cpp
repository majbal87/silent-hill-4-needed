/*
 * mifst.cpp
 *
 * The fast inverse DCT with MMX.
 *
 * Not in the public libjpeg: Microsoft added this file. In the PC kit's d3dx8.lib it is mifst.obj; the names of the function and of the constants are from there, the
 * names of the parameters and variables are mine, chosen after jidctfst.c, which does the same steps in C.
 * Most likely written by hand in assembly in the original as well: MMX, which this compiler never writes by itself (its built-in functions for MMX were not tried).
 */

#define JPEG_INTERNALS
#include "jinclude.h"
#include "jpeglib.h"
#include "jdct.h"

namespace D3DX {

static const __int64 x5a825a825a825a82         = 0x0000016a0000016a;	/* 1.414 in parts of 256 */
static const __int64 x539f539f539f539f         = 0x0000fd630000fd63;	/* -2.613 */
static const __int64 x4546454645464546         = 0x0000011500000115;	/* 1.082 */
static const __int64 x61f861f861f861f8         = 0x000001d9000001d9;	/* 1.847 */
static const __int64 const_zero                = 0x0000000000000000;


/*
 * coef_block: 64 numbers; quant_table: what each is to be multiplied by; workspace: room for the result of the first pass;
 * output_buf: eight rows of the picture, output_col: the column to begin at; range_limit: the table that keeps a value within 0 to 255.
 */

GLOBAL(void)
midct8x8aan (short *coef_block, short *workspace, short *quant_table, unsigned char **output_buf, unsigned int output_col, unsigned char *range_limit)
{
    __int64 temp0, temp1, temp2;

    __asm {
        mov        ebx, coef_block
        mov        esi, workspace
        mov        edi, quant_table
        movq       mm0, [ebx+96]
        pmullw     mm0, [edi+96]
        movq       mm1, [ebx+32]
        pmullw     mm1, [edi+32]
        movq       mm3, [ebx]
        pmullw     mm3, [edi]
        movq       mm5, [ebx+64]
        movq       mm2, mm1
        pmullw     mm5, [edi+64]
        psubw      mm1, mm0
        movq       mm7, x5a825a825a825a82
        movq       mm6, mm1
        punpcklwd  mm1, const_zero
        paddw      mm2, mm0
        pmaddwd    mm1, mm7
        movq       mm0, mm2
        punpckhwd  mm6, const_zero
        movq       mm4, mm3
        pmaddwd    mm6, mm7
        paddw      mm3, mm5
        psrad      mm1, 8
        psubw      mm4, mm5
        psrad      mm6, 8
        packssdw   mm1, mm6
        movq       mm6, mm3
        psubw      mm1, mm0
        paddw      mm3, mm2
        movq       mm5, mm1
        paddw      mm1, mm4
        movq       [esi+32], mm3
        psubw      mm4, mm5
        movq       [esi+96], mm1
        psubw      mm6, mm2
        movq       [esi], mm4
        movq       mm7, [ebx+80]
        pmullw     mm7, [edi+80]
        movq       mm0, [ebx+48]
        pmullw     mm0, [edi+48]
        movq       mm3, mm7
        movq       mm5, [ebx+16]
        pmullw     mm5, [edi+16]
        psubw      mm7, mm0
        movq       mm4, [ebx+112]
        pmullw     mm4, [edi+112]
        paddw      mm3, mm0
        movq       mm1, x539f539f539f539f
        movq       temp2, mm7
        movq       mm2, mm7
        punpcklwd  mm7, const_zero
        movq       mm0, mm5
        pmaddwd    mm7, mm1
        paddw      mm5, mm4
        punpckhwd  mm2, const_zero
        psubw      mm0, mm4
        pmaddwd    mm2, mm1
        movq       mm4, mm0
        punpcklwd  mm0, const_zero
        psrad      mm7, 8
        psrad      mm2, 8
        movq       mm1, mm4
        punpckhwd  mm4, const_zero
        packssdw   mm7, mm2
        movq       mm2, x4546454645464546
        pmaddwd    mm0, mm2
        pmaddwd    mm4, mm2
        psrad      mm0, 8
        movq       mm2, x61f861f861f861f8
        psrad      mm4, 8
        packssdw   mm0, mm4
        movq       mm4, mm1
        movq       mm1, temp2
        movq       temp1, mm0
        paddw      mm1, mm4
        movq       mm0, mm1
        punpcklwd  mm1, const_zero
        movq       mm4, mm5
        pmaddwd    mm1, mm2
        paddw      mm5, mm3
        punpckhwd  mm0, const_zero
        psubw      mm4, mm3
        movq       mm3, x5a825a825a825a82
        pmaddwd    mm0, mm2
        psrad      mm1, 8
        movq       mm2, mm4
        punpcklwd  mm4, const_zero
        psrad      mm0, 8
        pmaddwd    mm4, mm3
        packssdw   mm1, mm0
        punpckhwd  mm2, const_zero
        movq       mm0, temp1
        pmaddwd    mm2, mm3
        psubw      mm0, mm1
        paddw      mm1, mm7
        movq       mm7, [esi+32]
        psrad      mm4, 8
        psrad      mm2, 8
        movq       mm3, mm6
        packssdw   mm4, mm2
        psubw      mm1, mm5
        movq       mm2, [esi+96]
        psubw      mm4, mm1
        paddw      mm0, mm4
        psubw      mm6, mm0
        paddw      mm3, mm0
        movq       mm0, mm1
        movq       mm1, mm7
        movq       [esi+64], mm3
        paddw      mm7, mm5
        movq       [esi+48], mm6
        psubw      mm1, mm5
        movq       mm6, [esi]
        movq       mm3, mm2
        movq       [esi], mm7
        paddw      mm2, mm0
        movq       [esi+112], mm1
        psubw      mm3, mm0
        movq       [esi+16], mm2
        movq       mm0, mm6
        movq       [esi+96], mm3
        paddw      mm6, mm4
        movq       mm1, [ebx+40]
        psubw      mm0, mm4
        pmullw     mm1, [edi+40]
        movq       [esi+32], mm6
        movq       [esi+80], mm0
        movq       mm7, [ebx+104]
        movq       mm2, mm1
        pmullw     mm7, [edi+104]
        movq       mm3, [ebx+8]
        pmullw     mm3, [edi+8]
        movq       mm5, [ebx+72]
        psubw      mm1, mm7
        pmullw     mm5, [edi+72]
        paddw      mm2, mm7
        movq       mm7, x5a825a825a825a82
        movq       mm4, mm1
        punpcklwd  mm1, const_zero
        movq       mm6, mm2
        pmaddwd    mm1, mm7
        punpckhwd  mm4, const_zero
        movq       mm0, [ebx+88]
        pmaddwd    mm4, mm7
        pmullw     mm0, [edi+88]
        psrad      mm1, 8
        psrad      mm4, 8
        packssdw   mm1, mm4
        movq       mm4, mm3
        paddw      mm3, mm5
        psubw      mm4, mm5
        movq       mm7, mm3
        psubw      mm1, mm6
        movq       mm6, [ebx+56]
        paddw      mm3, mm2
        movq       mm5, mm4
        paddw      mm4, mm1
        movq       [esi+40], mm3
        psubw      mm5, mm1
        pmullw     mm6, [edi+56]
        psubw      mm7, mm2
        movq       [esi+104], mm4
        movq       mm3, mm0
        movq       [esi+72], mm5
        paddw      mm0, mm6
        movq       mm4, [ebx+120]
        psubw      mm3, mm6
        pmullw     mm4, [edi+120]
        movq       mm1, mm3
        movq       mm5, [ebx+24]
        movq       mm2, mm1
        pmullw     mm5, [edi+24]
        movq       temp2, mm7
        movq       mm6, mm5
        movq       mm7, x539f539f539f539f
        paddw      mm5, mm4
        punpcklwd  mm1, const_zero
        psubw      mm6, mm4
        pmaddwd    mm1, mm7
        movq       mm4, mm5
        punpckhwd  mm2, const_zero
        paddw      mm5, mm0
        pmaddwd    mm2, mm7
        psubw      mm4, mm0
        movq       temp0, mm3
        psrad      mm1, 8
        movq       mm3, x5a825a825a825a82
        psrad      mm2, 8
        packssdw   mm1, mm2
        movq       mm2, mm4
        punpcklwd  mm4, const_zero
        pmaddwd    mm4, mm3
        punpckhwd  mm2, const_zero
        pmaddwd    mm2, mm3
        psrad      mm4, 8
        movq       mm3, temp0
        movq       mm0, x61f861f861f861f8
        paddw      mm3, mm6
        psrad      mm2, 8
        movq       mm7, mm3
        packssdw   mm4, mm2
        movq       mm2, mm5
        punpcklwd  mm3, const_zero
        pmaddwd    mm3, mm0
        punpckhwd  mm7, const_zero
        pmaddwd    mm7, mm0
        movq       mm0, mm6
        psrad      mm3, 8
        punpcklwd  mm6, const_zero
        psrad      mm7, 8
        packssdw   mm3, mm7
        movq       mm7, x4546454645464546
        punpckhwd  mm0, const_zero
        pmaddwd    mm6, mm7
        pmaddwd    mm0, mm7
        psrad      mm6, 8
        psrad      mm0, 8
        packssdw   mm6, mm0
        movq       mm0, [esi+40]
        psubw      mm6, mm3
        paddw      mm3, mm1
        psubw      mm3, mm2
        movq       mm1, mm0
        psubw      mm4, mm3
        paddw      mm0, mm5
        movq       mm2, [esi+104]
        paddw      mm6, mm4
        movq       mm7, temp2
        psubw      mm1, mm5
        movq       [esi+8], mm0
        movq       mm5, mm7
        movq       mm0, [esi+72]
        psubw      mm7, mm6
        paddw      mm5, mm6
        movq       mm6, mm3
        movq       [esi+56], mm7
        movq       mm3, mm2
        psubw      mm3, mm6
        paddw      mm2, mm6
        movq       [esi+24], mm2
        movq       mm6, mm0
        paddw      mm0, mm4
        psubw      mm6, mm4
        movq       [esi+40], mm0
        movq       mm0, mm5
        punpcklwd  mm5, mm6
        punpckhwd  mm0, mm6
        movq       mm6, [esi]
        movq       mm2, mm3
        punpcklwd  mm3, mm1
        movq       mm7, [esi+16]
        punpckhwd  mm2, mm1
        movq       mm4, mm5
        punpckldq  mm5, mm3
        movq       [esi+72], mm5
        punpckhdq  mm4, mm3
        movq       mm3, mm0
        punpckldq  mm0, mm2
        movq       [esi+88], mm4
        punpckhdq  mm3, mm2
        movq       [esi+104], mm0
        movq       mm5, mm6
        movq       [esi+120], mm3
        punpcklwd  mm6, mm7
        punpckhwd  mm5, mm7
        movq       mm7, [esi+32]
        movq       mm4, [esi+48]
        movq       mm3, mm7
        movq       mm2, mm6
        punpcklwd  mm7, mm4
        punpckhwd  mm3, mm4
        movq       mm4, mm5
        movq       mm1, mm5
        punpckldq  mm6, mm7
        movq       [esi], mm6
        punpckhdq  mm2, mm7
        movq       [esi+16], mm2
        punpckldq  mm5, mm3
        movq       [esi+32], mm5
        punpckhdq  mm1, mm3
        movq       [esi+48], mm1
        movq       mm0, [esi+8]
        movq       mm1, [esi+24]
        movq       mm2, mm0
        movq       mm3, [esi+40]
        punpcklwd  mm0, mm1
        punpckhwd  mm2, mm1
        movq       mm1, [esi+56]
        movq       mm4, mm3
        punpcklwd  mm3, mm1
        punpckhwd  mm4, mm1
        movq       mm1, mm0
        movq       mm5, mm2
        punpckldq  mm0, mm3
        punpckhdq  mm1, mm3
        movq       mm3, [esi+64]
        movq       [esi+64], mm0
        punpckldq  mm2, mm4
        punpckhdq  mm5, mm4
        movq       mm4, [esi+80]
        movq       [esi+80], mm1
        movq       mm1, mm3
        movq       mm0, [esi+96]
        punpcklwd  mm3, mm4
        punpckhwd  mm1, mm4
        movq       mm4, [esi+112]
        movq       [esi+96], mm2
        movq       mm2, mm0
        movq       [esi+112], mm5
        punpcklwd  mm0, mm4
        punpckhwd  mm2, mm4
        movq       mm4, mm3
        movq       mm5, mm1
        punpckldq  mm3, mm0
        movq       [esi+8], mm3
        punpckhdq  mm4, mm0
        movq       [esi+24], mm4
        punpckldq  mm1, mm2
        movq       [esi+40], mm1
        punpckhdq  mm5, mm2
        movq       [esi+56], mm5
        mov        esi, workspace
        movq       mm0, [esi+96]
        movq       mm1, [esi+32]
        movq       mm3, [esi]
        movq       mm2, mm1
        movq       mm5, [esi+64]
        psubw      mm1, mm0
        movq       mm6, x5a825a825a825a82
        movq       mm4, mm1
        punpcklwd  mm1, const_zero
        paddw      mm2, mm0
        pmaddwd    mm1, mm6
        movq       mm0, mm2
        punpckhwd  mm4, const_zero
        pmaddwd    mm4, mm6
        psrad      mm1, 8
        psrad      mm4, 8
        packssdw   mm1, mm4
        movq       mm4, mm3
        paddw      mm3, mm5
        psubw      mm4, mm5
        movq       mm6, mm3
        psubw      mm1, mm0
        paddw      mm3, mm2
        movq       mm5, mm1
        paddw      mm1, mm4
        movq       [esi+32], mm3
        psubw      mm4, mm5
        movq       [esi+96], mm1
        psubw      mm6, mm2
        movq       [esi], mm4
        movq       mm7, [esi+80]
        movq       mm0, [esi+48]
        movq       mm3, mm7
        movq       mm5, [esi+16]
        psubw      mm7, mm0
        movq       mm4, [esi+112]
        paddw      mm3, mm0
        movq       mm2, x539f539f539f539f
        movq       mm1, mm7
        movq       temp1, mm6
        movq       mm0, mm7
        punpcklwd  mm7, const_zero
        pmaddwd    mm7, mm2
        punpckhwd  mm0, const_zero
        pmaddwd    mm0, mm2
        psrad      mm7, 8
        movq       mm6, x4546454645464546
        psrad      mm0, 8
        packssdw   mm7, mm0
        movq       mm0, mm5
        paddw      mm5, mm4
        psubw      mm0, mm4
        movq       mm2, mm0
        movq       mm4, mm0
        punpcklwd  mm0, const_zero
        pmaddwd    mm0, mm6
        punpckhwd  mm4, const_zero
        pmaddwd    mm4, mm6
        paddw      mm1, mm2
        movq       mm2, x61f861f861f861f8
        psrad      mm0, 8
        psrad      mm4, 8
        movq       mm6, mm1
        packssdw   mm0, mm4
        movq       mm4, mm5
        punpcklwd  mm1, const_zero
        paddw      mm5, mm3
        pmaddwd    mm1, mm2
        psubw      mm4, mm3
        punpckhwd  mm6, const_zero
        pmaddwd    mm6, mm2
        psrad      mm1, 8
        psrad      mm6, 8
        packssdw   mm1, mm6
        psubw      mm0, mm1
        paddw      mm1, mm7
        movq       mm7, x5a825a825a825a82
        movq       mm3, mm4
        punpcklwd  mm4, const_zero
        psubw      mm1, mm5
        pmaddwd    mm4, mm7
        punpckhwd  mm3, const_zero
        movq       mm6, temp1
        pmaddwd    mm3, mm7
        movq       mm2, [esi+96]
        psrad      mm4, 8
        movq       mm7, [esi+32]
        psrad      mm3, 8
        packssdw   mm4, mm3
        movq       mm3, mm6
        psubw      mm4, mm1
        paddw      mm0, mm4
        psubw      mm6, mm0
        paddw      mm3, mm0
        movq       mm0, mm1
        movq       mm1, mm7
        movq       [esi+64], mm3
        paddw      mm7, mm5
        movq       [esi+48], mm6
        psubw      mm1, mm5
        movq       mm6, [esi]
        movq       mm3, mm2
        movq       [esi], mm7
        paddw      mm2, mm0
        movq       [esi+112], mm1
        psubw      mm3, mm0
        movq       [esi+16], mm2
        movq       mm0, mm6
        movq       [esi+96], mm3
        paddw      mm6, mm4
        movq       mm1, [esi+40]
        psubw      mm0, mm4
        movq       [esi+32], mm6
        movq       [esi+80], mm0
        movq       mm7, [esi+104]
        movq       mm2, mm1
        movq       mm3, [esi+8]
        psubw      mm1, mm7
        movq       mm5, [esi+72]
        paddw      mm2, mm7
        movq       mm4, x5a825a825a825a82
        movq       mm6, mm1
        punpcklwd  mm1, const_zero
        pmaddwd    mm1, mm4
        punpckhwd  mm6, const_zero
        pmaddwd    mm6, mm4
        movq       mm4, mm3
        paddw      mm3, mm5
        psrad      mm1, 8
        psubw      mm4, mm5
        movq       mm7, mm3
        psrad      mm6, 8
        packssdw   mm1, mm6
        movq       mm6, mm2
        psubw      mm1, mm6
        paddw      mm3, mm2
        movq       mm5, mm4
        paddw      mm4, mm1
        movq       [esi+40], mm3
        psubw      mm5, mm1
        movq       [esi+104], mm4
        psubw      mm7, mm2
        movq       [esi+72], mm5
        movq       mm0, [esi+88]
        movq       mm6, [esi+56]
        movq       mm4, [esi+120]
        movq       mm3, mm0
        movq       mm5, [esi+24]
        paddw      mm0, mm6
        movq       temp2, mm7
        psubw      mm3, mm6
        movq       mm6, x539f539f539f539f
        movq       mm1, mm3
        movq       mm7, mm1
        punpcklwd  mm1, const_zero
        pmaddwd    mm1, mm6
        punpckhwd  mm7, const_zero
        pmaddwd    mm7, mm6
        movq       mm6, mm5
        paddw      mm5, mm4
        psrad      mm1, 8
        psubw      mm6, mm4
        movq       mm4, mm5
        psrad      mm7, 8
        paddw      mm5, mm0
        packssdw   mm1, mm7
        psubw      mm4, mm0
        movq       mm7, x5a825a825a825a82
        movq       mm2, mm4
        punpcklwd  mm4, const_zero
        paddw      mm3, mm6
        pmaddwd    mm4, mm7
        punpckhwd  mm2, const_zero
        pmaddwd    mm2, mm7
        movq       mm7, x61f861f861f861f8
        psrad      mm4, 8
        psrad      mm2, 8
        packssdw   mm4, mm2
        movq       mm2, mm3
        punpcklwd  mm3, const_zero
        pmaddwd    mm3, mm7
        punpckhwd  mm2, const_zero
        pmaddwd    mm2, mm7
        movq       mm7, x4546454645464546
        psrad      mm3, 8
        psrad      mm2, 8
        packssdw   mm3, mm2
        movq       mm2, mm6
        punpcklwd  mm6, const_zero
        pmaddwd    mm6, mm7
        punpckhwd  mm2, const_zero
        pmaddwd    mm2, mm7
        movq       mm0, [esi+40]
        psrad      mm6, 8
        movq       mm7, temp2
        psrad      mm2, 8
        packssdw   mm6, mm2
        movq       mm2, mm5
        psubw      mm6, mm3
        paddw      mm3, mm1
        psubw      mm3, mm2
        movq       mm1, mm0
        psubw      mm4, mm3
        paddw      mm0, mm5
        movq       mm2, [esi+104]
        paddw      mm6, mm4
        movq       [esi+8], mm0
        psubw      mm1, mm5
        movq       mm5, mm7
        psubw      mm7, mm6
        paddw      mm5, mm6
        movq       mm6, mm3
        movq       mm0, [esi+72]
        movq       mm3, mm2
        movq       [esi+56], mm7
        psubw      mm3, mm6
        paddw      mm2, mm6
        movq       mm6, mm0
        movq       [esi+24], mm2
        paddw      mm0, mm4
        psubw      mm6, mm4
        movq       [esi+40], mm0
        mov        edi, range_limit
        mov        edx, output_buf
        mov        ebx, dword ptr [edx+16]
        add        ebx, output_col
        movq       mm0, mm5
        punpcklwd  mm5, mm6
        punpckhwd  mm0, mm6
        movq       mm2, mm3
        movq       mm6, [esi]
        punpcklwd  mm3, mm1
        movq       mm7, [esi+16]
        punpckhwd  mm2, mm1
        movq       mm4, mm5
        punpckldq  mm5, mm3
        psrlw      mm5, 5
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+4], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+5], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+6], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+7], al
        mov        ebx, dword ptr [edx+20]
        add        ebx, output_col
        punpckhdq  mm4, mm3
        movq       mm3, mm0
        punpckldq  mm0, mm2
        psrlw      mm4, 5
        movd       eax, mm4
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+4], al
        psrlq      mm4, 16
        movd       eax, mm4
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+5], al
        psrlq      mm4, 16
        movd       eax, mm4
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+6], al
        psrlq      mm4, 16
        movd       eax, mm4
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+7], al
        mov        ecx, dword ptr [edx+24]
        add        ecx, output_col
        punpckhdq  mm3, mm2
        psrlw      mm0, 5
        movd       eax, mm0
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+4], al
        psrlq      mm0, 16
        movd       eax, mm0
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+5], al
        psrlq      mm0, 16
        movd       eax, mm0
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+6], al
        psrlq      mm0, 16
        movd       eax, mm0
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+7], al
        mov        ebx, dword ptr [edx+28]
        add        ebx, output_col
        movq       mm5, mm6
        psrlw      mm3, 5
        movd       eax, mm3
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+4], al
        psrlq      mm3, 16
        movd       eax, mm3
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+5], al
        psrlq      mm3, 16
        movd       eax, mm3
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+6], al
        psrlq      mm3, 16
        movd       eax, mm3
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+7], al
        punpcklwd  mm6, mm7
        mov        edx, output_buf
        mov        ebx, dword ptr [edx]
        add        ebx, output_col
        movq       mm4, [esi+48]
        punpckhwd  mm5, mm7
        movq       mm7, [esi+32]
        movq       mm2, mm6
        movq       mm3, mm7
        punpcklwd  mm7, mm4
        punpckhwd  mm3, mm4
        movq       mm4, mm5
        movq       mm1, mm5
        punpckldq  mm6, mm7
        psrlw      mm6, 5
        movd       eax, mm6
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx], al
        psrlq      mm6, 16
        movd       eax, mm6
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+1], al
        psrlq      mm6, 16
        movd       eax, mm6
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+2], al
        psrlq      mm6, 16
        movd       eax, mm6
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+3], al
        mov        ebx, dword ptr [edx+4]
        add        ebx, output_col
        punpckhdq  mm2, mm7
        psrlw      mm2, 5
        movd       eax, mm2
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx], al
        psrlq      mm2, 16
        movd       eax, mm2
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+1], al
        psrlq      mm2, 16
        movd       eax, mm2
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+2], al
        psrlq      mm2, 16
        movd       eax, mm2
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+3], al
        mov        ecx, dword ptr [edx+8]
        add        ecx, output_col
        punpckldq  mm5, mm3
        psrlw      mm5, 5
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+1], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+2], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+3], al
        mov        ebx, dword ptr [edx+12]
        add        ebx, output_col
        punpckhdq  mm1, mm3
        psrlw      mm1, 5
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+1], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+2], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+3], al
        mov        edx, output_buf
        mov        ebx, dword ptr [edx+16]
        add        ebx, output_col
        movq       mm0, [esi+8]
        movq       mm1, [esi+24]
        movq       mm2, mm0
        movq       mm3, [esi+40]
        punpcklwd  mm0, mm1
        punpckhwd  mm2, mm1
        movq       mm4, mm3
        movq       mm1, [esi+56]
        movq       mm5, mm2
        punpcklwd  mm3, mm1
        punpckhwd  mm4, mm1
        movq       mm1, mm0
        punpckldq  mm0, mm3
        punpckhdq  mm1, mm3
        movq       mm3, [esi+64]
        psrlw      mm0, 5
        movd       eax, mm0
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx], al
        psrlq      mm0, 16
        movd       eax, mm0
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+1], al
        psrlq      mm0, 16
        movd       eax, mm0
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+2], al
        psrlq      mm0, 16
        movd       eax, mm0
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+3], al
        mov        ebx, dword ptr [edx+20]
        add        ebx, output_col
        punpckldq  mm2, mm4
        punpckhdq  mm5, mm4
        movq       mm4, [esi+80]
        psrlw      mm1, 5
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+1], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+2], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+3], al
        mov        ecx, dword ptr [edx+24]
        add        ecx, output_col
        movq       mm0, [esi+96]
        movq       mm1, mm3
        punpcklwd  mm3, mm4
        punpckhwd  mm1, mm4
        movq       mm4, [esi+112]
        psrlw      mm2, 5
        movd       eax, mm2
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx], al
        psrlq      mm2, 16
        movd       eax, mm2
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+1], al
        psrlq      mm2, 16
        movd       eax, mm2
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+2], al
        psrlq      mm2, 16
        movd       eax, mm2
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+3], al
        mov        ebx, dword ptr [edx+28]
        add        ebx, output_col
        movq       mm2, mm0
        psrlw      mm5, 5
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+1], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+2], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+3], al
        punpcklwd  mm0, mm4
        punpckhwd  mm2, mm4
        movq       mm4, mm3
        movq       mm5, mm1
        punpckldq  mm3, mm0
        mov        edx, output_buf
        mov        ebx, dword ptr [edx]
        add        ebx, output_col
        psrlw      mm3, 5
        movd       eax, mm3
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+4], al
        psrlq      mm3, 16
        movd       eax, mm3
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+5], al
        psrlq      mm3, 16
        movd       eax, mm3
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+6], al
        psrlq      mm3, 16
        movd       eax, mm3
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+7], al
        mov        ebx, dword ptr [edx+4]
        add        ebx, output_col
        punpckhdq  mm4, mm0
        psrlw      mm4, 5
        movd       eax, mm4
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+4], al
        psrlq      mm4, 16
        movd       eax, mm4
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+5], al
        psrlq      mm4, 16
        movd       eax, mm4
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+6], al
        psrlq      mm4, 16
        movd       eax, mm4
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+7], al
        mov        ecx, dword ptr [edx+8]
        add        ecx, output_col
        punpckldq  mm1, mm2
        psrlw      mm1, 5
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+4], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+5], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+6], al
        psrlq      mm1, 16
        movd       eax, mm1
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ecx+7], al
        mov        ebx, dword ptr [edx+12]
        add        ebx, output_col
        punpckhdq  mm5, mm2
        psrlw      mm5, 5
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+4], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+5], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+6], al
        psrlq      mm5, 16
        movd       eax, mm5
        and        eax, 0x3ff
        mov        al, byte ptr [edi+eax]
        mov        byte ptr [ebx+7], al
        emms
    }
}

} /* namespace D3DX */
