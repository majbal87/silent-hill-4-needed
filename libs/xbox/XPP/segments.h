/* Where the library's code goes: into the program's section XPP. The files get this through usb.h.
   The tables that name themselves .XPP$... in the sources stand in the same section, in front of the code: the linker sorts the parts by their names. The variables without a value stand in the common .bss. */
#pragma once
#pragma code_seg("XPP")
#pragma comment(linker, "/merge:.XPP=XPP")
