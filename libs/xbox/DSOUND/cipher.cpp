/* DirectSound, cipher.cpp: deciphers the programs for the chip, which lie enciphered in the effects image, 0x1b9db4 to 0x1b9f28. gpdsp.cpp calls it,
   first for the keys of the effects, then for each effect with its key.
   Three things go over every byte: the lowest byte of a shift register of 64 bits, which moves on by one step for each byte; the fixed key, the same
   for all; and the key of the piece, multiplied with the fixed one. The register is a static variable, so two callers at a time would disturb each
   other.
   Written from the program's bytes; all names are ours. */
#include "segments.h"
#include "dsapi.h"

typedef unsigned __int64 QWORD;

// The register, 0x1ce840. Its lowest bits are the random number.
static QWORD g_qwShiftRegister;

// Moves the register on by one step: all bits go down by one, and the new highest one is the sum (xor) of the old bits 0, 2, 3 and 63. qwSeed: what
// the register begins with; 0: it goes on from where it is. pvOut, if not NULL, gets its lowest dwSize bytes.
void __stdcall StepShiftRegister(QWORD qwSeed, LPVOID pvOut, DWORD dwSize)
{
    if(!qwSeed) {
        ((LARGE_INTEGER *)&qwSeed)->HighPart = ((LARGE_INTEGER *)&g_qwShiftRegister)->HighPart;     // in two halves: for the compiler and our guess. Copied in one piece the lower half comes first, in the program the upper
        ((LARGE_INTEGER *)&qwSeed)->LowPart = ((LARGE_INTEGER *)&g_qwShiftRegister)->LowPart;
    }

    g_qwShiftRegister = (qwSeed >> 1) | ((((((((qwSeed << 2) ^ qwSeed) << 1) ^ qwSeed) << 60) ^ qwSeed)) & 0x8000000000000000);

    if(pvOut) {
        memcpy(pvOut, &g_qwShiftRegister, dwSize);
    }
}

// The fixed key, eight bytes: the register after 81 steps from a fixed number.
void __stdcall GetFixedKey(BYTE *pbKey)
{
    DWORD i;

    StepShiftRegister(0x7fa49bca49de12ba, NULL, 0);

    for(i = 0; i < 80; i++) {
        StepShiftRegister(0, pbKey, sizeof(QWORD));
    }
}

// Deciphers dwSize bytes; pbIn and pbOut can be the same. fKeyInFront: the first eight bytes are the key of this piece, enciphered with the fixed
// key, and *pqwKey gets it. Else *pqwKey must hold it. Returns 0, or -1 if there is no key. Only calls with fKeyInFront FALSE are in this program.
int __stdcall DirectSoundDecipher(QWORD *pqwKey, const BYTE *pbIn, DWORD dwSize, BYTE *pbOut, BOOL fKeyInFront)
{
    BYTE abFixedKey[8];
    BYTE abKey[8];
    BYTE bRandom;
    BYTE b;
    DWORD i;

    GetFixedKey(abFixedKey);

    if(fKeyInFront) {
        for(i = 0; i < sizeof(abKey); i++) {
            abKey[i] = pbIn[i] ^ abFixedKey[i];
        }
        if(pqwKey) {
            *pqwKey = *(QWORD *)abKey;
        }
    } else {
        if(!pqwKey) {
            return -1;
        }
        *(QWORD *)abKey = *pqwKey;
    }

    StepShiftRegister(*(QWORD *)abFixedKey, NULL, 0);

    if(fKeyInFront) {
        pbIn += sizeof(abKey);
        dwSize -= sizeof(abKey);
    }

    for(i = 0; i < dwSize; i++) {
        b = pbIn[i] - abFixedKey[i & 7] * abKey[i & 7];
        StepShiftRegister(0, &bRandom, sizeof(bRandom));
        pbOut[i] = abFixedKey[i & 7] ^ bRandom ^ b;
    }
    return 0;
}
