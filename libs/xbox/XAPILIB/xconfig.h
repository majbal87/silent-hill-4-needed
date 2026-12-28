/* The settings the console keeps in its own memory (language, sound, parental control). Numbers from the reference, Xapi/xvalue.c. */
#define XC_LANGUAGE 7
#define XC_AUDIO_FLAGS 9
#define XC_PARENTAL_CONTROL_GAMES 10

#define XC_LANGUAGE_UNKNOWN 0
#define XC_LANGUAGE_ENGLISH 1
#define XC_LANGUAGE_LAST 9                          /* our name: the highest language this version of the library knows */

#define XC_AV_PACK_RFU 3                            /* the cable that is plugged in */
#define XC_AV_PACK_STANDARD 6

NTSTATUS NTAPI ExQueryNonVolatileSetting(ULONG, PULONG, PVOID, ULONG, PULONG);
DWORD WINAPI XGetAVPack(void);
