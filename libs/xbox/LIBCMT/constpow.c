/* Special numbers, written by their bits. Written from the program's data; the names were taken from the reference's list of functions
   (libs/README.md); the PC's runtime library (libcmt.lib of Visual C++ 7.0) has them too. */
typedef union { unsigned long part[2]; double value; } bits;

bits _d_inf = { 0x00000000, 0x7ff00000 };       /* infinite */
bits _d_ind = { 0x00000000, 0xfff80000 };       /* no number (a NaN) */
bits _d_max = { 0xffffffff, 0x7fefffff };       /* the largest */
bits _d_min = { 0x00000000, 0x00100000 };       /* the smallest with all its bits */
bits _d_mzero = { 0x00000000, 0x80000000 };     /* minus zero */
