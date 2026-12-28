/* Where the library's code and tables go: everything ends in the program's section XMV: the code, the constant tables, the tables that the program
   could write to, the variables without a value, in this order. The files get this through bits.h. The names of the three groups are ours, after
   those of DSOUND. */
#pragma once
#pragma code_seg("XMV")
#pragma const_seg("XMV_RD")
#pragma data_seg("XMV_RW")
#pragma bss_seg("XMV_URW")
#pragma comment(linker, "/merge:XMV_RD=XMV")
#pragma comment(linker, "/merge:XMV_RW=XMV")
#pragma comment(linker, "/merge:XMV_URW=XMV")
