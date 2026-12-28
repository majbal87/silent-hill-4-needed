/* Where the library's code and data go: everything ends in the program's section DSOUND. The four names are the reference's (DSound/segments.h). The last three lines tell the linker to join them; they are ours. */
#pragma code_seg("DSOUND")
#pragma data_seg("DSOUND_RW")
#pragma bss_seg("DSOUND_URW")
#pragma const_seg("DSOUND_RD")
#pragma comment(linker, "/merge:DSOUND_RD=DSOUND")
#pragma comment(linker, "/merge:DSOUND_RW=DSOUND")
#pragma comment(linker, "/merge:DSOUND_URW=DSOUND")
