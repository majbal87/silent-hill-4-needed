/* Altered: this is jidctfst.c of libjpeg 6a, as it is in D3DX: C++ inside namespace D3DX. The algorithm is in assembly, in mifst.cpp and pifst.cpp. */
/*
 * jidctfst.c
 *
 * Copyright (C) 1994-1996, Thomas G. Lane.
 * This file is part of the Independent JPEG Group's software.
 * For conditions of distribution and use, see the accompanying README file.
 *
 * This file contains the faster, less accurate inverse DCT.
 *
 * Changed for D3DX: the public file holds the whole algorithm in C. Microsoft's only chooses between two routines in assembly, one with MMX (midct8x8aan, in mifst.cpp)
 * and one without (pidct8x8aan, in pifst.cpp).
 */

#define JPEG_INTERNALS
#include "jinclude.h"
#include "jpeglib.h"
#include "jdct.h"		/* Private declarations for DCT subsystem */

namespace D3DX {

/*
 * Perform dequantization and inverse DCT on one block of coefficients.
 */

GLOBAL(void)
jpeg_idct_ifast (j_decompress_ptr cinfo, jpeg_component_info * compptr,
		 JCOEFPTR coef_block,
		 JSAMPARRAY output_buf, JDIMENSION output_col)
{
  char workspace[DCTSIZE2 * sizeof(short) + 16];
  JSAMPLE * range_limit = IDCT_range_limit(cinfo);
  short * wsptr = (short *) (((int) workspace + 8) & ~7);	/* MMX wants multiples of 8 */
  IFAST_MULT_TYPE * quantptr = (IFAST_MULT_TYPE *) compptr->dct_table;

  if (vfMMXMachine)
    midct8x8aan(coef_block, wsptr, quantptr, output_buf, output_col, range_limit);
  else
    pidct8x8aan(coef_block, wsptr, quantptr, output_buf, output_col, range_limit);
}

} /* namespace D3DX */
