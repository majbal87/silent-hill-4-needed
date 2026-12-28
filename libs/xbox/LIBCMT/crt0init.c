/* Where the lists of functions that run before main and after it begin and end. Other files of the runtime and of the program put addresses into the parts between (`#pragma data_seg(".CRT$XIC")`
   and the like); the linker sorts the parts by the name behind the `$` and so makes one list of each two letters. A place with 0 is jumped over.
   From the published source, with one list more: .CRT$RI. It runs before all others (_rtinit in XAPILIB) and makes the data of the threads, the locks and the table of the file numbers.
   The names of that list, `.CRT$RIA` to `.CRT$RIZ`, __xri_a and __xri_z, are mine; from the program one can see only that the name sorts in front of .CRT$XC.
   The published source is crt/src/crt0init.c of Visual C++ 7.0: Copyright (c) 1992-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

#pragma data_seg(".CRT$RIA")
_PIFV __xri_a[] = { NULL };     /* first of all */

#pragma data_seg(".CRT$RIZ")
_PIFV __xri_z[] = { NULL };

#pragma data_seg(".CRT$XCA")
_PVFV __xc_a[] = { NULL };      /* C++: what makes the global objects */

#pragma data_seg(".CRT$XCZ")
_PVFV __xc_z[] = { NULL };

#pragma data_seg(".CRT$XIA")
_PIFV __xi_a[] = { NULL };      /* C: the runtime's own beginnings */

#pragma data_seg(".CRT$XIZ")
_PIFV __xi_z[] = { NULL };

#pragma data_seg(".CRT$XPA")
_PVFV __xp_a[] = { NULL };      /* at the end, behind what atexit was given */

#pragma data_seg(".CRT$XPZ")
_PVFV __xp_z[] = { NULL };

#pragma data_seg(".CRT$XTA")
_PVFV __xt_a[] = { NULL };      /* last of all; the program has nothing there */

#pragma data_seg(".CRT$XTZ")
_PVFV __xt_z[] = { NULL };

#pragma data_seg()

#pragma comment(linker, "/merge:.CRT=.data")
