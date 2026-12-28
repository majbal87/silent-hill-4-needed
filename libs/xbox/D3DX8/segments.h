/* Where the library's code and tables go: into the program's section D3DX. The files get this through xmem.h (tex), zlib/zlib.h (zlib and png) and
   jpeg/jconfig.h; two files without a header ask for it themselves. The program shows which kind of thing stands where: code, constant tables and
   texts in D3DX, all variables in the common .data and .bss; so there is no data_seg and no bss_seg here. The compiler's number constants and the
   tables of virtual functions stay in .rdata by themselves. The name of the group is ours, after those of DSOUND. */
#ifndef D3DX8_SEGMENTS_H
#define D3DX8_SEGMENTS_H
#pragma code_seg("D3DX")
#pragma const_seg("D3DX_RD")
#pragma comment(linker, "/merge:D3DX_RD=D3DX")
#endif
