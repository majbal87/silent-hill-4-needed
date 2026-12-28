/* Where the table of other ways to start a program begins and ends (launch.c walks through it). As with the lists of the runtime (libs/xbox/LIBCMT/crt0init.c) a part of the library that has such a way puts
   its address into a section between the two, and the linker sorts the sections by the name behind the `$`. This game has none. The names of the sections are ours: the program only shows that
   the table lies behind the runtime's last list (.CRT$XT). */
typedef unsigned long (__stdcall *PLAUNCH_ROUTINE)(const char *lpTitlePath, void *pLaunchData, unsigned long, unsigned long);
#define NULL 0

#pragma data_seg(".CRT$XUA")
PLAUNCH_ROUTINE XapiLaunchRoutineTableBegin[] = { NULL };

#pragma data_seg(".CRT$XUZ")
PLAUNCH_ROUTINE XapiLaunchRoutineTableEnd[] = { NULL };

#pragma data_seg()
