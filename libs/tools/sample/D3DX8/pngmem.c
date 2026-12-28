/* libpng 1.0.5, pngmem.c: one function so far. */
#include "pngseed.h"
void *memset(void *, int, unsigned int);
#pragma intrinsic(memset)

png_voidp png_memset_check(png_structp png_ptr, png_voidp s1, int value, png_uint_32 length)
{
    png_size_t size;

    size = (png_size_t)length;
    if ((png_uint_32)size != length)
        png_error(png_ptr, "Overflow in png_memset_check.");
    return memset(s1, value, size);
}
