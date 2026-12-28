/* DirectSound: the names of two kinds of sound data, as a long wave format (WAVEFORMATEXTENSIBLE) carries them. dscommon.cpp (0x1b3e73) compares a
   format with both to turn it into the short form. The first two bytes are the number of the kind in the short form, the rest is the same for all
   kinds that have such a number. The first name is that of the PC's ksmedia.h; the second follows it and is ours. */
#include "segments.h"

typedef struct { unsigned long Data1; unsigned short Data2, Data3; unsigned char Data4[8]; } KSGUID;           /* the same as GUID, under a name of its own so that no header can be in the way */

#define KIND(n) { (n), 0x0000, 0x0010, { 0x80, 0x00, 0x00, 0xaa, 0x00, 0x38, 0x9b, 0x71 } }

extern "C" const __declspec(selectany) KSGUID KSDATAFORMAT_SUBTYPE_PCM = KIND(0x0001);                          /* plain numbers */
extern "C" const __declspec(selectany) KSGUID KSDATAFORMAT_SUBTYPE_XBOX_ADPCM = KIND(0x0069);                   /* the Xbox's own packing, four bits a sample */
