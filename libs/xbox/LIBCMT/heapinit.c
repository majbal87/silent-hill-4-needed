/* Two numbers about the heap. From the published source; of its functions, which choose a heap at the start, none is in the program: the Xbox has only the system's heap.
   Nothing in the program reads _amblksiz. It stands where the linker would put this file, between the variables of mlock.c and those of _file.c, with the value the published source gives it.
   The published source is crt/src/heapinit.c of Visual C++ 7.0: Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

unsigned int _amblksiz = BYTES_PER_PARA;
int __active_heap;              /* which heap: __SYSTEM_HEAP, __V6_HEAP. Nothing sets it, so it stays 0 */
