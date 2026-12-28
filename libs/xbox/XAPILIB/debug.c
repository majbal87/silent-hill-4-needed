/* Sends a line of text to the debugger. (The reference: Xapi/debug.c.) */
#include "xapip.h"

extern unsigned int __cdecl strlen(const char *);
#pragma intrinsic(strlen)

#define BREAKPOINT_PRINT 1                      /* what is wanted of the kernel's service for debuggers (int 2dh): print the text whose ANSI_STRING ecx leads to */

VOID APIENTRY OutputDebugStringA(IN LPCSTR lpOutputString)
{
    ANSI_STRING ast;

    ast.Buffer = (LPSTR)lpOutputString;
    ast.Length = (USHORT)strlen(ast.Buffer);
    ast.MaximumLength = ast.Length+1;

    _asm {
        lea ecx, ast
        mov eax, BREAKPOINT_PRINT
        int 2dh
        int 3
    }
}
