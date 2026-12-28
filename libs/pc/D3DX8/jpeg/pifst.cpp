/*
 * pifst.cpp
 *
 * The fast inverse DCT for processors without MMX.
 *
 * Not in the public libjpeg: Microsoft added this file. In the PC kit's d3dx8.lib it is pifst.obj; the names of the function and of the constants are from there, the
 * names of the parameters and variables are ours, chosen after jidctfst.c, which does the same steps in C.
 * Written by hand in assembly in the original too: it works with halves of registers all through, in an
 * order that this compiler does not choose.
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
#define N_1_414       362	/* 1.414 in parts of 256 */
#define N_2_613       -669	/* -2.613 */
#define N_1_082       277	/* 1.082 */
#define N_1_847       473	/* 1.847 */

static const int x5a825a825a825a82 = N_1_414;
static const int x539f539f539f539f = N_2_613;
static const int x4546454645464546 = N_1_082;
static const int x61f861f861f861f8 = N_1_847;

/*
 * STAND-IN: not in the program and not in the library; nothing calls it, so the compiler leaves it out itself. Without a mention of the constants it would leave them out too, and the
 * library has them.
 */
static __declspec(naked) void
name_the_constants (void)
{
    __asm {
        mov  eax, x5a825a825a825a82
        mov  eax, x539f539f539f539f
        mov  eax, x4546454645464546
        mov  eax, x61f861f861f861f8
    }
}

/*
 * coef_block: 64 numbers; quant_table: what each is to be multiplied by; workspace: room for the result of the first pass;
 * output_buf: eight rows of the picture, output_col: the column to begin at; range_limit: the table that keeps a value within 0 to 255.
 */

GLOBAL(void)
pidct8x8aan (short *coef_block, short *workspace, short *quant_table, unsigned char **output_buf, unsigned int output_col, unsigned char *range_limit)
{
    short *inptr, *quantptr, *wsptr;
    int row;
    short ctr;
    short tmp2, tmp0, tmp3, tmp1;
    short z12, tmp4;

    __asm {
        mov        esi, coef_block
        mov        edi, quant_table
        mov        inptr, esi
        mov        eax, workspace
        mov        quantptr, edi
        mov        wsptr, eax
        mov        ctr, 8

column:
        mov        esi, inptr
        mov        edi, quantptr
        mov        ax, word ptr [esi]
        mov        bx, word ptr [esi+64]
        imul       ax, word ptr [edi]
        mov        cx, word ptr [esi+32]
        imul       bx, word ptr [edi+64]
        mov        dx, word ptr [esi+96]
        imul       cx, word ptr [edi+32]
        imul       dx, word ptr [edi+96]
        mov        tmp2, ax
        add        ax, bx
        sub        tmp2, bx
        mov        bx, cx
        add        cx, dx
        sub        bx, dx
        mov        dx, ax
        movsx      ebx, bx
        add        ax, cx
        imul       ebx, N_1_414
        sub        dx, cx
        mov        tmp0, ax
        mov        tmp3, dx
        sar        ebx, 8
        mov        ax, tmp2
        sub        bx, cx
        add        ax, bx
        sub        tmp2, bx
        mov        tmp1, ax
        mov        ax, word ptr [esi+16]
        imul       ax, word ptr [edi+16]
        mov        bx, word ptr [esi+112]
        mov        cx, word ptr [esi+48]
        imul       bx, word ptr [edi+112]
        mov        dx, word ptr [esi+80]
        imul       cx, word ptr [edi+48]
        imul       dx, word ptr [edi+80]
        mov        z12, ax
        add        ax, bx
        sub        z12, bx
        mov        bx, dx
        add        dx, cx
        sub        bx, cx
        mov        cx, ax
        add        ax, dx
        sub        cx, dx
        movsx      ecx, cx
        mov        dx, bx
        add        bx, z12
        imul       ecx, N_1_414
        movsx      edx, dx
        movsx      ebx, bx
        imul       edx, N_2_613
        imul       ebx, N_1_847
        mov        di, z12
        movsx      edi, di
        sar        ecx, 8
        sar        ebx, 8
        imul       edi, N_1_082
        sar        edx, 8
        sar        edi, 8
        sub        di, bx
        add        dx, bx
        sub        dx, ax
        sub        cx, dx
        add        di, cx
        mov        tmp4, di
        mov        edi, wsptr
        mov        si, ax
        mov        bx, tmp0
        add        ax, tmp0
        sub        bx, si
        mov        word ptr [edi], ax
        mov        word ptr [edi+112], bx
        mov        ax, dx
        mov        bx, tmp1
        add        dx, bx
        sub        bx, ax
        mov        word ptr [edi+16], dx
        mov        word ptr [edi+96], bx
        mov        dx, cx
        mov        bx, tmp2
        add        cx, bx
        sub        bx, dx
        mov        word ptr [edi+32], cx
        mov        word ptr [edi+80], bx
        mov        cx, tmp4
        mov        ax, tmp3
        add        tmp4, ax
        sub        ax, cx
        mov        bx, tmp4
        mov        word ptr [edi+64], bx
        mov        word ptr [edi+48], ax
        add        inptr, 2
        add        quantptr, 2
        add        wsptr, 2
        mov        ax, ctr
        dec        ax
        mov        ctr, ax
        jne        column
        mov        esi, workspace
        mov        row, 0
        mov        ctr, 8
        mov        wsptr, esi

row_loop:
        mov        edi, output_buf
        mov        esi, wsptr
        add        edi, row
        mov        edi, dword ptr [edi]
        add        edi, output_col
        add        row, 4
        mov        ax, word ptr [esi]
        mov        bx, word ptr [esi+8]
        mov        cx, word ptr [esi+4]
        mov        dx, word ptr [esi+12]
        mov        tmp2, ax
        add        ax, bx
        sub        tmp2, bx
        mov        bx, cx
        add        cx, dx
        sub        bx, dx
        mov        dx, ax
        movsx      ebx, bx
        add        ax, cx
        imul       ebx, N_1_414
        sub        dx, cx
        mov        tmp0, ax
        mov        tmp3, dx
        sar        ebx, 8
        mov        ax, tmp2
        sub        bx, cx
        add        ax, bx
        sub        tmp2, bx
        mov        tmp1, ax
        mov        ax, word ptr [esi+2]
        mov        bx, word ptr [esi+14]
        mov        cx, word ptr [esi+6]
        mov        dx, word ptr [esi+10]
        mov        z12, ax
        add        ax, bx
        sub        z12, bx
        mov        bx, dx
        add        dx, cx
        sub        bx, cx
        mov        cx, ax
        add        ax, dx
        sub        cx, dx
        movsx      ecx, cx
        mov        dx, bx
        add        bx, z12
        imul       ecx, N_1_414
        movsx      edx, dx
        movsx      ebx, bx
        imul       edx, N_2_613
        imul       ebx, N_1_847
        mov        si, z12
        movsx      esi, si
        sar        ecx, 8
        sar        ebx, 8
        imul       esi, N_1_082
        sar        edx, 8
        sar        esi, 8
        sub        si, bx
        add        dx, bx
        sub        dx, ax
        sub        cx, dx
        add        si, cx
        mov        tmp4, si
        mov        si, ax
        mov        bx, tmp0
        add        ax, tmp0
        sub        bx, si
        mov        esi, range_limit
        sar        ax, 5
        sar        bx, 5
        and        eax, 0x3ff
        and        ebx, 0x3ff
        mov        al, byte ptr [esi+eax]
        mov        bl, byte ptr [esi+ebx]
        mov        byte ptr [edi], al
        mov        byte ptr [edi+7], bl
        mov        ax, dx
        mov        bx, tmp1
        add        dx, bx
        sub        bx, ax
        sar        dx, 5
        sar        bx, 5
        and        edx, 0x3ff
        and        ebx, 0x3ff
        mov        dl, byte ptr [esi+edx]
        mov        bl, byte ptr [esi+ebx]
        mov        byte ptr [edi+1], dl
        mov        byte ptr [edi+6], bl
        mov        dx, cx
        mov        bx, tmp2
        add        cx, bx
        sub        bx, dx
        sar        cx, 5
        sar        bx, 5
        and        ecx, 0x3ff
        and        ebx, 0x3ff
        mov        cl, byte ptr [esi+ecx]
        mov        bl, byte ptr [esi+ebx]
        mov        byte ptr [edi+2], cl
        mov        byte ptr [edi+5], bl
        mov        cx, tmp4
        mov        ax, tmp3
        add        tmp4, ax
        sub        ax, cx
        sar        tmp4, 5
        sar        ax, 5
        mov        cx, tmp4
        and        ecx, 0x3ff
        and        eax, 0x3ff
        mov        bl, byte ptr [esi+ecx]
        mov        al, byte ptr [esi+eax]
        mov        byte ptr [edi+4], bl
        mov        byte ptr [edi+3], al
        add        wsptr, 16
        mov        ax, ctr
        dec        ax
        mov        ctr, ax
        jne        row_loop
    }
}

} /* namespace D3DX */
