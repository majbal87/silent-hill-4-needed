/* The texts of the runtime's own errors. The Xbox has no window for them; they go to the debugger.
   After the published source of the runtime (Visual C++ 7.0, crt/src/crt0msg.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

void __stdcall OutputDebugStringA(const char *);

static struct rterrmsgs {
    int rterrno;
    char *rterrtxt;
} rterrs[] = {
    { 2, "R6002\n- floating point not loaded\n" },
    { 8, "R6008\n- not enough space for arguments\n" },
    { 9, "R6009\n- not enough space for environment\n" },
    { 10, "\nThis application has requested the Runtime to terminate it in an unusual way.\nPlease contact the application's support team for more information.\n" },
    { 16, "R6016\n- not enough space for thread data\n" },
    { 17, "R6017\n- unexpected multithread lock error\n" },
    { 18, "R6018\n- unexpected heap error\n" },
    { 19, "R6019\n- unable to open console device\n" },
    { 24, "R6024\n- not enough space for _onexit/atexit table\n" },
    { 25, "R6025\n- pure virtual function call\n" },
    { 26, "R6026\n- not enough space for stdio initialization\n" },
    { 27, "R6027\n- not enough space for lowio initialization\n" },
    { 28, "R6028\n- unable to initialize heap\n" },
    { 29, "R6029\n- This application cannot run using the active version of the Microsoft .NET Runtime\nPlease contact the application's support team for more information.\n" },
    { 120, "DOMAIN error\n" },
    { 121, "SING error\n" },
    { 122, "TLOSS error\n" },
    { 252, "\n" },
    { 255, "runtime error " },
};
#define _RTERRCNT (sizeof(rterrs) / sizeof(struct rterrmsgs))

_PVFV _adbgmsg = NULL;          /* a routine that runs between the lines of an error */

void __cdecl _NMSG_WRITE(int rterrnum)
{
    int tblindx;

    for (tblindx = 0; tblindx < _RTERRCNT; tblindx++)
        if (rterrnum == rterrs[tblindx].rterrno)
            break;
    if (rterrnum == rterrs[tblindx].rterrno)
        OutputDebugStringA(rterrs[tblindx].rterrtxt);
}

void __cdecl _FF_MSGBANNER(void)
{
    _NMSG_WRITE(252);
    if (_adbgmsg)
        (*_adbgmsg)();
    _NMSG_WRITE(255);
}
