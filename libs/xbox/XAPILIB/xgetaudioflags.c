/* Which sound the player chose (mono, stereo, surround), cut down to what the cable can carry. (The reference: Xapi/xvalue.c.) */
#include "xapip.h"
#include "xconfig.h"

#define XC_AUDIO_FLAGS_MONO 0x00000001
#define XC_AUDIO_FLAGS_BASIC(f) ((f) & 0x0000ffff)      /* the upper half only counts with cables that can carry more */

/* A setting that cannot be read counts as 0 */
DWORD WINAPI XGetAudioFlags(VOID)
{
    ULONG ulType;
    DWORD dwValue;

    if (!NT_SUCCESS(ExQueryNonVolatileSetting(XC_AUDIO_FLAGS, &ulType, &dwValue, sizeof(dwValue), NULL)))
        dwValue = 0;

    switch (XGetAVPack())
    {
        case XC_AV_PACK_RFU:
            dwValue = XC_AUDIO_FLAGS_MONO;
            break;

        case XC_AV_PACK_STANDARD:
            dwValue = XC_AUDIO_FLAGS_BASIC(dwValue);
            break;
    }

    return dwValue;
}
