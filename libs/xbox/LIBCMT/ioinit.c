/* The table of the file numbers. 0, 1 and 2 are there from the start: devices for text, without a handle.
   After the published source of the runtime (Visual C++ 7.0, crt/src/ioinit.c), adapted. Copyright (c) 1992-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl _ioinit(void);

#pragma data_seg(".CRT$RIC")    /* runs before main, first of all; crt0init.c says how */
static _PIFV pinit = _ioinit;
#pragma data_seg()

ioinfo __badioinfo = { -1, (char)FTEXT, 10, 0 };        /* stands for the number -1 */
int _nhandle;                   /* how many numbers there is room for */
ioinfo *__pioinfo[IOINFO_ARRAYS];

int __cdecl _ioinit(void)
{
    int fh;
    ioinfo *pio;

    if ((pio = malloc(IOINFO_ARRAY_ELTS * sizeof(ioinfo))) == NULL)
        return -1;
    __pioinfo[0] = pio;
    _nhandle = IOINFO_ARRAY_ELTS;
    for (; pio < __pioinfo[0] + IOINFO_ARRAY_ELTS; pio++) {
        pio->osfile = 0;
        pio->osfhnd = (int)INVALID_HANDLE_VALUE;
        pio->pipech = 10;
        pio->lockinitflag = 0;
    }
    for (fh = 0; fh < 3; fh++) {
        pio = __pioinfo[0] + fh;
        pio->osfile = (char)(FOPEN | FTEXT);
        pio->osfile |= FDEV;
    }
    return 0;
}
