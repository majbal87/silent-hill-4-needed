/* DirectSound, two tables for sound packed as IMA ADPCM (four bits a sample), as every description of that public format has them. Nothing in the
   program leads to them: the functions that read them were left out by the linker, and the tables stayed because they stand in one piece with others.
   So the names are ours, and which of the library's files they belong to is not known: they lie between the last constant of dsapi.cpp and the first
   of hrtf.cpp. */
#include "segments.h"
#include "dsound.h"

namespace DirectSound
{
    // How far to go on in the table of steps, by the four bits of a sample: small ones one back, large ones up to eight on. The fourth bit is the
    // sign and changes nothing.
    extern const short g_anImaIndexStep[16] = {
        -1, -1, -1, -1, 2, 4, 6, 8,
        -1, -1, -1, -1, 2, 4, 6, 8
    };

    // The steps: each about a tenth larger than the one before.
    extern const short g_anImaStep[89] = {
            7,     8,     9,    10,    11,    12,    13,    14,    16,    17,
           19,    21,    23,    25,    28,    31,    34,    37,    41,    45,
           50,    55,    60,    66,    73,    80,    88,    97,   107,   118,
          130,   143,   157,   173,   190,   209,   230,   253,   279,   307,
          337,   371,   408,   449,   494,   544,   598,   658,   724,   796,
          876,   963,  1060,  1166,  1282,  1411,  1552,  1707,  1878,  2066,
         2272,  2499,  2749,  3024,  3327,  3660,  4026,  4428,  4871,  5358,
         5894,  6484,  7132,  7845,  8630,  9493, 10442, 11487, 12635, 13899,
        15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
    };
}
