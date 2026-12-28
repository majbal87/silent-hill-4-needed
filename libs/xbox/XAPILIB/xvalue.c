/* Reads the console's settings. (The reference: Xapi/xvalue.c. There these stand side by side; in this program they do not.) */
#include "xapip.h"
#include "xconfig.h"

extern NTKERNELAPI ULONG HalBootSMCVideoMode[];

/* One setting by its number (XC_), as the console keeps it. Returns 0 or an error of Windows */
DWORD WINAPI XQueryValue(
    IN ULONG ulValueIndex,
    OUT PULONG pulType,
    OUT PVOID pValue,
    IN ULONG cbValueLength,
    IN OUT PULONG pcbResultLength)
{
    NTSTATUS status;

    status = ExQueryNonVolatileSetting(
                ulValueIndex,
                pulType,
                pValue,
                cbValueLength,
                pcbResultLength);

    return RtlNtStatusToDosError(status);
}

/* Which cable is plugged in (XC_AV_PACK_) */
DWORD WINAPI XGetAVPack(VOID)
{
    return *HalBootSMCVideoMode;
}

/* The lowest rating (GameRatings in the program's head) with which a game may run; 0 if the owner has set nothing, or it cannot be read */
DWORD WINAPI XGetParentalControlSetting(VOID)
{
    ULONG ulType;
    DWORD dwValue;

    return NT_SUCCESS(ExQueryNonVolatileSetting(
                         XC_PARENTAL_CONTROL_GAMES,
                         &ulType,
                         &dwValue,
                         sizeof(dwValue),
                         NULL)) ? dwValue : 0;
}
