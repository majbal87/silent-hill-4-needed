/* D3DX: one table of libjpeg 6a's jutils.c that the public source has switched off (#if 0, "not actually needed in v6a") and that the program has all the same, directly in front of jpeg_natural_order. So in D3DX's own jutils.c
   it was switched on; it stands here alone because nothing reads it. The text is that of the public source. */

#include "segments.h"

namespace D3DX {

#define DCTSIZE2 64

/*
 * jpeg_zigzag_order[i] is the zigzag-order position of the i'th element
 * of a DCT block read in natural order (left to right, top to bottom).
 */

extern const int jpeg_zigzag_order[DCTSIZE2] = {
   0,  1,  5,  6, 14, 15, 27, 28,
   2,  4,  7, 13, 16, 26, 29, 42,
   3,  8, 12, 17, 25, 30, 41, 43,
   9, 11, 18, 24, 31, 40, 44, 53,
  10, 19, 23, 32, 39, 45, 52, 54,
  20, 22, 33, 38, 46, 51, 55, 60,
  21, 34, 37, 47, 50, 56, 59, 61,
  35, 36, 48, 49, 57, 58, 62, 63
};

} /* namespace D3DX */
