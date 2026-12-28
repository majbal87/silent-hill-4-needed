/* The table over which printf and scanf reach the number routines. Until those are switched on (fpinit.c), each place ends the program with a message.
   After the published source of the runtime (Visual C++ 7.0, crt/src/cmiscdat.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "fltintrn.h"
void __cdecl _fptrap(void);

PFV _cfltcvt_tab[6] = { _fptrap, _fptrap, _fptrap, _fptrap, _fptrap, _fptrap };
