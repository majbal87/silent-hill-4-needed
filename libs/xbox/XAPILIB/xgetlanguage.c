/* The language the player chose. (The reference has it in Xapi/xvalue.c, without the check for unknown languages.) */
#include "xapip.h"
#include "xconfig.h"

/* XC_LANGUAGE_: one that this library does not know counts as English */
DWORD WINAPI XGetLanguage(VOID)
{
    ULONG ulType;
    DWORD dwValue;

    if (NT_SUCCESS(ExQueryNonVolatileSetting(XC_LANGUAGE, &ulType, &dwValue, sizeof(dwValue), NULL))) {
        if (dwValue > XC_LANGUAGE_LAST)
            return XC_LANGUAGE_ENGLISH;
        return dwValue;
    }
    return XC_LANGUAGE_UNKNOWN;
}
