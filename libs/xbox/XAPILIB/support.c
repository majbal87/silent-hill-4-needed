/* Turns a time in thousandths of a second into the kernel's form (negative: from now on; in ten-millionths). (The reference: Xapi/support.c.) */
#include "xapip.h"

#define UInt32x32To64(a, b) ((ULONGLONG)(ULONG)(a) * (ULONG)(b))

/* Returns NULL for -1, which means "without a limit", as the kernel wants it for its functions that wait */
PLARGE_INTEGER NTAPI XapiFormatTimeOut(PLARGE_INTEGER TimeOut, DWORD Milliseconds)
{
    if ( (LONG) Milliseconds == -1 ) {
        return( NULL );
        }
    TimeOut->QuadPart = UInt32x32To64( Milliseconds, 10000 );
    TimeOut->QuadPart *= -1;
    return TimeOut;
}
