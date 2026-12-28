/*
 * piint.cpp
 *
 * The slow but exact inverse DCT for processors without MMX.
 *
 * Not in the public libjpeg: Microsoft added this file. In the PC kit's d3dx8.lib it is piint.obj; the names of the function and of the constants are from there, the
 * names of the parameters and variables are ours, chosen after jidctint.c, which does the same steps in C.
 * Written by hand in assembly in the original too: it reads its inputs beforehand only to fill the cache,
 * and it orders its instructions in pairs for the Pentium.
 */

#define JPEG_INTERNALS
#include "jinclude.h"
#include "jpeglib.h"
#include "jdct.h"

namespace D3DX {

/*
 * The compiler that made the library (13.00.9176) put the number itself into an instruction that names one of these constants, and kept the constants in the object all the same.
 * Ours (13.00.9466) reads the constant from memory. So the instructions name the number here (N_...), and the constants stand beside them.
 */
#define N_0_2986      2446	/* these: the number in the name, in parts of 8192 */
#define N_0_3901      -3196
#define N_0_54119     4433
#define N_0_7653      6270
#define N_0_899       -7373
#define N_1_175       9633
#define N_1_501       12299
#define N_1_8477      -15137
#define N_1_961       -16069
#define N_2_053       16819
#define N_2_562       -20995
#define N_3_072       25172
#define N_round       1024		/* half of 2^11: rounds the first pass */
#define N_round_row   131072	/* half of 2^18: rounds the second pass */
#define N_mask        1023

static const int const_0_2986 = N_0_2986;
static const int const_0_3901 = N_0_3901;
static const int const_0_54119 = N_0_54119;
static const int const_0_7653 = N_0_7653;
static const int const_0_899 = N_0_899;
static const int const_1_175 = N_1_175;
static const int const_1_501 = N_1_501;
static const int const_1_8477 = N_1_8477;
static const int const_1_961 = N_1_961;
static const int const_2_053 = N_2_053;
static const int const_2_562 = N_2_562;
static const int const_3_072 = N_3_072;
static const int const_round = N_round;
static const int const_round_row = N_round_row;
static const int const_mask = N_mask;

/*
 * STAND-IN: not in the program and not in the library; nothing calls it, so the compiler leaves it out itself. Without a mention of the constants it would leave them out too, and the
 * library has them.
 */
static __declspec(naked) void
name_the_constants (void)
{
    __asm {
        mov  eax, const_0_2986
        mov  eax, const_0_3901
        mov  eax, const_0_54119
        mov  eax, const_0_7653
        mov  eax, const_0_899
        mov  eax, const_1_175
        mov  eax, const_1_501
        mov  eax, const_1_8477
        mov  eax, const_1_961
        mov  eax, const_2_053
        mov  eax, const_2_562
        mov  eax, const_3_072
        mov  eax, const_round
        mov  eax, const_round_row
        mov  eax, const_mask
    }
}

/*
 * coef_block: 64 numbers; quant_table: what each is to be multiplied by; workspace: room for the result of the first pass;
 * output_buf: eight rows of the picture, output_col: the column to begin at; range_limit: the table that keeps a value within 0 to 255.
 */

GLOBAL(void)
pidct8x8llm (short *coef_block, short *quant_table, short *workspace, unsigned char **output_buf, unsigned int output_col, unsigned char *range_limit)
{
    short *inptr, *quantptr;
    int *wsptr;
    int ctr;
    int tmp2, tmp3, tmp10, tmp11, tmp13, tmp12;
    int tmp0, tmp1;
    int part0, part1, part2, part3;
    int row;

    __asm {
        mov        esi, coef_block
        mov        edi, quant_table
        mov        eax, workspace
        mov        inptr, esi
        mov        quantptr, edi
        mov        wsptr, eax
        mov        ctr, 8
        mov        eax, dword ptr [esi]
        mov        ebx, dword ptr [esi+32]
        mov        ecx, dword ptr [esi+64]
        mov        edx, dword ptr [esi+96]
        mov        eax, dword ptr [edi]
        mov        ebx, dword ptr [edi+32]
        mov        ecx, dword ptr [edi+64]
        mov        edx, dword ptr [edi+96]

column:
        mov        esi, inptr
        mov        edi, quantptr
        mov        ax, word ptr [esi+32]
        mov        bx, word ptr [edi+32]
        shl        eax, 16
        mov        cx, word ptr [esi+96]
        sar        eax, 16
        mov        dx, word ptr [edi+96]
        shl        ebx, 16
        sar        ebx, 16
        imul       eax, ebx
        shl        ecx, 16
        sar        ecx, 16
        shl        edx, 16
        sar        edx, 16
        imul       ecx, edx
        mov        ebx, eax
        imul       eax, N_0_7653
        add        ebx, ecx
        imul       ecx, N_1_8477
        imul       ebx, N_0_54119
        mov        dx, word ptr [edi+64]
        add        ecx, ebx
        add        eax, ebx
        mov        tmp2, ecx
        mov        tmp3, eax
        mov        cx, word ptr [esi+64]
        mov        ax, word ptr [esi]
        mov        bx, word ptr [edi]
        movsx      edx, dx
        movsx      ecx, cx
        movsx      eax, ax
        movsx      ebx, bx
        imul       ecx, edx
        imul       eax, ebx
        mov        edx, ecx
        add        ecx, eax
        shl        ecx, 13
        sub        eax, edx
        shl        eax, 13
        mov        ebx, ecx
        add        ecx, tmp3
        mov        edx, eax
        add        eax, tmp2
        mov        tmp10, ecx
        sub        ebx, tmp3
        mov        tmp11, eax
        sub        edx, tmp2
        mov        tmp13, ebx
        mov        ax, word ptr [esi+112]
        mov        tmp12, edx
        mov        bx, word ptr [edi+112]
        shl        eax, 16
        mov        cx, word ptr [esi+48]
        sar        eax, 16
        mov        dx, word ptr [edi+48]
        shl        ebx, 16
        sar        ebx, 16
        imul       eax, ebx
        shl        ecx, 16
        sar        ecx, 16
        shl        edx, 16
        sar        edx, 16
        mov        bx, word ptr [esi+16]
        imul       ecx, edx
        shl        ebx, 16
        mov        dx, word ptr [edi+16]
        sar        ebx, 16
        shl        edx, 16
        sar        edx, 16
        imul       ebx, edx
        mov        tmp0, eax
        mov        tmp2, ecx
        mov        ax, word ptr [esi+80]
        mov        dx, word ptr [edi+80]
        shl        eax, 16
        sar        eax, 16
        shl        edx, 16
        sar        edx, 16
        imul       eax, edx
        imul       ecx, N_3_072
        mov        tmp3, ebx
        mov        edx, tmp0
        imul       ebx, N_1_501
        imul       edx, N_0_2986
        mov        tmp1, eax
        mov        part0, edx
        imul       eax, N_2_053
        mov        part1, eax
        mov        part2, ecx
        mov        part3, ebx
        mov        eax, tmp0
        mov        ebx, tmp1
        mov        ecx, eax
        mov        edx, ebx
        add        eax, tmp3
        add        ebx, tmp3
        add        ecx, tmp2
        add        edx, tmp2
        mov        esi, ecx
        imul       eax, N_0_899
        imul       edx, N_2_562
        add        esi, ebx
        imul       esi, N_1_175
        imul       ecx, N_1_961
        imul       ebx, N_0_3901
        add        ecx, esi
        add        ebx, esi
        mov        esi, eax
        add        eax, ecx
        add        esi, ebx
        add        ecx, edx
        add        edx, ebx
        add        eax, part0
        add        edx, part1
        add        ecx, part2
        add        esi, part3
        mov        ebx, tmp13
        sub        ebx, eax
        add        eax, tmp13
        add        ebx, N_round
        mov        edi, wsptr
        sar        ebx, 11
        add        eax, N_round
        sar        eax, 11
        mov        dword ptr [edi+128], ebx
        mov        dword ptr [edi+96], eax
        mov        ebx, tmp12
        mov        eax, tmp11
        sub        ebx, edx
        add        edx, tmp12
        sub        eax, ecx
        add        ecx, tmp11
        add        ebx, N_round
        sar        ebx, 11
        add        eax, N_round
        sar        eax, 11
        add        edx, N_round
        add        ecx, N_round
        mov        dword ptr [edi+160], ebx
        sar        edx, 11
        mov        dword ptr [edi+192], eax
        sar        ecx, 11
        mov        dword ptr [edi+64], edx
        mov        eax, tmp10
        mov        dword ptr [edi+32], ecx
        mov        ebx, eax
        sub        eax, esi
        add        ebx, esi
        add        eax, N_round
        sar        eax, 11
        add        ebx, N_round
        sar        ebx, 11
        mov        dword ptr [edi+224], eax
        mov        dword ptr [edi], ebx
        mov        eax, ctr
        add        inptr, 2
        add        wsptr, 4
        add        quantptr, 2
        dec        eax
        mov        ctr, eax
        jne        column
        mov        esi, workspace
        mov        ctr, 8
        mov        row, 0
        mov        wsptr, esi

row_loop:
        mov        esi, wsptr
        mov        edi, output_buf
        add        edi, row
        mov        edi, dword ptr [edi]
        add        row, 4
        add        edi, output_col
        mov        eax, dword ptr [esi+8]
        mov        ecx, dword ptr [esi+24]
        mov        ebx, eax
        mov        edx, dword ptr [edi]
        imul       eax, N_0_7653
        add        ebx, ecx
        imul       ecx, N_1_8477
        imul       ebx, N_0_54119
        add        ecx, ebx
        add        eax, ebx
        mov        tmp2, ecx
        mov        tmp3, eax
        mov        ecx, dword ptr [esi+16]
        mov        eax, dword ptr [esi]
        mov        edx, ecx
        add        ecx, eax
        sub        eax, edx
        shl        ecx, 13
        shl        eax, 13
        mov        ebx, ecx
        add        ecx, tmp3
        mov        edx, eax
        add        eax, tmp2
        mov        tmp10, ecx
        sub        ebx, tmp3
        mov        tmp11, eax
        sub        edx, tmp2
        mov        tmp13, ebx
        mov        eax, dword ptr [esi+28]
        mov        tmp12, edx
        mov        ecx, dword ptr [esi+12]
        mov        ebx, dword ptr [esi+4]
        mov        tmp0, eax
        mov        tmp2, ecx
        mov        eax, dword ptr [esi+20]
        mov        tmp3, ebx
        imul       ecx, N_3_072
        mov        edx, tmp0
        imul       ebx, N_1_501
        imul       edx, N_0_2986
        mov        tmp1, eax
        imul       eax, N_2_053
        mov        part0, edx
        mov        part1, eax
        mov        part2, ecx
        mov        part3, ebx
        mov        eax, tmp0
        mov        ebx, tmp1
        mov        ecx, eax
        mov        edx, ebx
        add        eax, tmp3
        add        edx, tmp2
        add        ebx, tmp3
        add        ecx, tmp2
        mov        esi, ecx
        imul       eax, N_0_899
        imul       edx, N_2_562
        add        esi, ebx
        imul       esi, N_1_175
        imul       ecx, N_1_961
        imul       ebx, N_0_3901
        add        ecx, esi
        add        ebx, esi
        mov        esi, eax
        add        eax, ecx
        add        esi, ebx
        add        ecx, edx
        add        edx, ebx
        add        eax, part0
        add        edx, part1
        add        ecx, part2
        add        esi, part3
        mov        tmp0, eax
        mov        tmp1, edx
        mov        tmp2, ecx
        mov        tmp3, esi
        mov        ebx, tmp13
        add        ebx, tmp0
        mov        ecx, tmp10
        sub        ecx, tmp3
        add        ebx, N_round_row
        sar        ebx, 18
        add        ecx, N_round_row
        sar        ecx, 18
        mov        esi, range_limit
        and        ebx, N_mask
        and        ecx, N_mask
        mov        al, byte ptr [esi+ebx]
        mov        dl, byte ptr [esi+ecx]
        mov        ebx, tmp12
        mov        ecx, tmp11
        add        ebx, tmp1
        sub        ecx, tmp2
        shl        eax, 8
        add        ebx, N_round_row
        shl        edx, 8
        add        ecx, N_round_row
        sar        ebx, 18
        sar        ecx, 18
        and        ebx, N_mask
        and        ecx, N_mask
        mov        al, byte ptr [esi+ebx]
        mov        dl, byte ptr [esi+ecx]
        mov        ebx, tmp11
        mov        ecx, tmp12
        add        ebx, tmp2
        shl        eax, 8
        sub        ecx, tmp1
        shl        edx, 8
        add        ebx, N_round_row
        sar        ebx, 18
        add        ecx, N_round_row
        sar        ecx, 18
        and        ebx, N_mask
        and        ecx, N_mask
        mov        al, byte ptr [esi+ebx]
        mov        dl, byte ptr [esi+ecx]
        mov        ebx, tmp10
        mov        ecx, tmp13
        add        ebx, tmp3
        shl        eax, 8
        sub        ecx, tmp0
        shl        edx, 8
        add        ebx, N_round_row
        sar        ebx, 18
        add        ecx, N_round_row
        sar        ecx, 18
        and        ebx, N_mask
        and        ecx, N_mask
        mov        al, byte ptr [esi+ebx]
        mov        dl, byte ptr [esi+ecx]
        mov        dword ptr [edi], eax
        mov        dword ptr [edi+4], edx
        mov        eax, ctr
        add        wsptr, 32
        dec        eax
        mov        ctr, eax
        jne        row_loop
    }
}

} /* namespace D3DX */
