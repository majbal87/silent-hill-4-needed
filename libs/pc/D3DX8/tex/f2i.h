/* f2i.h: from float to whole number, fast. The names of the three functions and of g_ulFPU are those of d3dx8.lib (dxtn.obj); the name of this header is ours. That they stood in a header is
 * read off the order of the functions in dxtn.obj: they come right behind the inline functions of d3dx8math.h, where the compiler puts what comes from a header after it. Only F2I was inline there: the object
 * says of each function by which rule the linker may drop a second copy, and that of F2IBegin and F2IEnd is not the one for inline functions. */
#ifndef F2I_H
#define F2I_H

#include <windows.h>

/* From float to whole number, cutting off. The runtime's way is slow because it changes the processor's rounding each time; between F2IBegin and F2IEnd the processor is set to do so by itself.
 * Written by hand in the original too: the compiler never writes fldcw and fistp in this way. */

static ULONG g_ulFPU;

/* Sets the x87 to cut off, and keeps its old setting. One place for it, so a second F2IBegin before F2IEnd loses the first one's */
static void F2IBegin()
{
    ULONG ulNew, ulOld;

    __asm {
        fnstcw     word ptr ulOld
        mov        eax, ulOld
        or         eax, 0x0c00          ; cut off, do not round
        mov        ulNew, eax
        fldcw      word ptr ulNew
    }
    g_ulFPU = ulOld;
}

/* Without F2IBegin it rounds as the processor is set: to the nearest whole number, if nobody has changed that */
static __inline int F2I(float f)
{
    volatile int i;         /* volatile is our guess: with it our compiler takes the number out of memory at once, as the library's code does everywhere */

    __asm {
        fld        f
        fistp      i
    }
    return i;
}

/* Gives the x87 its old setting back */
static void F2IEnd()
{
    ULONG ul = g_ulFPU;

    __asm {
        fldcw      word ptr ul
    }
}

#endif
