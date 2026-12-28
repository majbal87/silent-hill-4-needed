/* D3DX: a constant of the MMX part of libjpeg's colour conversion (jdcolor.cpp), directly behind that file's mask_highd. Nothing in the program reads it. The name is that of the PC kit's library, where the routines for
   pictures with alpha use it (borders.tsv, the line of mask_highd); those routines were left out of this program. */

extern "C" __int64 const_invert = 0x00ffffff00ffffff;           /* turns the three colours of two pixels round and leaves their alpha */
