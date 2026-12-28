/* Where the library's code and tables go: into the program's section D3D. Every file gets this through device.h. It matters only for a program that is to be
   the same byte for byte.
   The program shows which kind of thing stands where: code, constant tables and texts in D3D, then, behind them, the variables without a value. Variables with
   a value stand in the program's common .data, so there is no data_seg here; the compiler's number constants and the tables of virtual functions stay in .rdata
   by themselves. The names of the groups are ours, after those of DSOUND.
   A variable written "= 0" goes neither to D3D_URW nor to .data, but into the common .bss: write it without a value, or see globals.cpp. */
#ifndef D3D8_SEGMENTS_H
#define D3D8_SEGMENTS_H
#pragma code_seg("D3D")
#pragma const_seg("D3D_RD")
#pragma bss_seg("D3D_URW")
#pragma comment(linker, "/merge:D3D_RD=D3D")
#pragma comment(linker, "/merge:D3D_URW=D3D")
#endif
