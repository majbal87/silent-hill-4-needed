/* What kind each letter is: digit, capital, punctuation and so on, one word of bits for each. From the published source, with one change.
   There the table for 8-bit letters is `_ctype` with 257 places, -1 (EOF) to 255. Here it has 384, -128 to 255, so that a `char` with a minus sign does not read in front of the table.
   Read off the program: in front of the place for EOF stand 254 bytes of zeros that nothing uses, and they begin on the line of 8 that the compiler wants; the 768 bytes end where _wctype begins.
   The name __newctype is what later versions of this runtime call that table; no file here says so for this one.
   The published source is crt/src/ctype.c of Visual C++ 7.0: Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include <ctype.h>

extern const unsigned short __newctype[384];
extern const unsigned short _wctype[];
const unsigned short *_pctype = __newctype + 128;       /* the tables are read from here: place 0 is letter 0 */
const unsigned short *_pwctype = _wctype + 1;

const unsigned short __newctype[384] = {
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,         /* -128 to -2: nothing is known of them */
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
        0,                      /* -1 EOF   */
        _CONTROL,               /* 00 (NUL) */
        _CONTROL,               /* 01 (SOH) */
        _CONTROL,               /* 02 (STX) */
        _CONTROL,               /* 03 (ETX) */
        _CONTROL,               /* 04 (EOT) */
        _CONTROL,               /* 05 (ENQ) */
        _CONTROL,               /* 06 (ACK) */
        _CONTROL,               /* 07 (BEL) */
        _CONTROL,               /* 08 (BS)  */
        _SPACE+_CONTROL,        /* 09 (HT)  */
        _SPACE+_CONTROL,        /* 0A (LF)  */
        _SPACE+_CONTROL,        /* 0B (VT)  */
        _SPACE+_CONTROL,        /* 0C (FF)  */
        _SPACE+_CONTROL,        /* 0D (CR)  */
        _CONTROL,               /* 0E (SI)  */
        _CONTROL,               /* 0F (SO)  */
        _CONTROL,               /* 10 (DLE) */
        _CONTROL,               /* 11 (DC1) */
        _CONTROL,               /* 12 (DC2) */
        _CONTROL,               /* 13 (DC3) */
        _CONTROL,               /* 14 (DC4) */
        _CONTROL,               /* 15 (NAK) */
        _CONTROL,               /* 16 (SYN) */
        _CONTROL,               /* 17 (ETB) */
        _CONTROL,               /* 18 (CAN) */
        _CONTROL,               /* 19 (EM)  */
        _CONTROL,               /* 1A (SUB) */
        _CONTROL,               /* 1B (ESC) */
        _CONTROL,               /* 1C (FS)  */
        _CONTROL,               /* 1D (GS)  */
        _CONTROL,               /* 1E (RS)  */
        _CONTROL,               /* 1F (US)  */
        _SPACE+_BLANK,          /* 20 SPACE */
        _PUNCT,                 /* 21 !     */
        _PUNCT,                 /* 22 "     */
        _PUNCT,                 /* 23 #     */
        _PUNCT,                 /* 24 $     */
        _PUNCT,                 /* 25 %     */
        _PUNCT,                 /* 26 &     */
        _PUNCT,                 /* 27 '     */
        _PUNCT,                 /* 28 (     */
        _PUNCT,                 /* 29 )     */
        _PUNCT,                 /* 2A *     */
        _PUNCT,                 /* 2B +     */
        _PUNCT,                 /* 2C ,     */
        _PUNCT,                 /* 2D -     */
        _PUNCT,                 /* 2E .     */
        _PUNCT,                 /* 2F /     */
        _DIGIT+_HEX,            /* 30 0     */
        _DIGIT+_HEX,            /* 31 1     */
        _DIGIT+_HEX,            /* 32 2     */
        _DIGIT+_HEX,            /* 33 3     */
        _DIGIT+_HEX,            /* 34 4     */
        _DIGIT+_HEX,            /* 35 5     */
        _DIGIT+_HEX,            /* 36 6     */
        _DIGIT+_HEX,            /* 37 7     */
        _DIGIT+_HEX,            /* 38 8     */
        _DIGIT+_HEX,            /* 39 9     */
        _PUNCT,                 /* 3A :     */
        _PUNCT,                 /* 3B ;     */
        _PUNCT,                 /* 3C <     */
        _PUNCT,                 /* 3D =     */
        _PUNCT,                 /* 3E >     */
        _PUNCT,                 /* 3F ?     */
        _PUNCT,                 /* 40 @     */
        _UPPER+_HEX,            /* 41 A     */
        _UPPER+_HEX,            /* 42 B     */
        _UPPER+_HEX,            /* 43 C     */
        _UPPER+_HEX,            /* 44 D     */
        _UPPER+_HEX,            /* 45 E     */
        _UPPER+_HEX,            /* 46 F     */
        _UPPER,                 /* 47 G     */
        _UPPER,                 /* 48 H     */
        _UPPER,                 /* 49 I     */
        _UPPER,                 /* 4A J     */
        _UPPER,                 /* 4B K     */
        _UPPER,                 /* 4C L     */
        _UPPER,                 /* 4D M     */
        _UPPER,                 /* 4E N     */
        _UPPER,                 /* 4F O     */
        _UPPER,                 /* 50 P     */
        _UPPER,                 /* 51 Q     */
        _UPPER,                 /* 52 R     */
        _UPPER,                 /* 53 S     */
        _UPPER,                 /* 54 T     */
        _UPPER,                 /* 55 U     */
        _UPPER,                 /* 56 V     */
        _UPPER,                 /* 57 W     */
        _UPPER,                 /* 58 X     */
        _UPPER,                 /* 59 Y     */
        _UPPER,                 /* 5A Z     */
        _PUNCT,                 /* 5B [     */
        _PUNCT,                 /* 5C \     */
        _PUNCT,                 /* 5D ]     */
        _PUNCT,                 /* 5E ^     */
        _PUNCT,                 /* 5F _     */
        _PUNCT,                 /* 60 `     */
        _LOWER+_HEX,            /* 61 a     */
        _LOWER+_HEX,            /* 62 b     */
        _LOWER+_HEX,            /* 63 c     */
        _LOWER+_HEX,            /* 64 d     */
        _LOWER+_HEX,            /* 65 e     */
        _LOWER+_HEX,            /* 66 f     */
        _LOWER,                 /* 67 g     */
        _LOWER,                 /* 68 h     */
        _LOWER,                 /* 69 i     */
        _LOWER,                 /* 6A j     */
        _LOWER,                 /* 6B k     */
        _LOWER,                 /* 6C l     */
        _LOWER,                 /* 6D m     */
        _LOWER,                 /* 6E n     */
        _LOWER,                 /* 6F o     */
        _LOWER,                 /* 70 p     */
        _LOWER,                 /* 71 q     */
        _LOWER,                 /* 72 r     */
        _LOWER,                 /* 73 s     */
        _LOWER,                 /* 74 t     */
        _LOWER,                 /* 75 u     */
        _LOWER,                 /* 76 v     */
        _LOWER,                 /* 77 w     */
        _LOWER,                 /* 78 x     */
        _LOWER,                 /* 79 y     */
        _LOWER,                 /* 7A z     */
        _PUNCT,                 /* 7B {     */
        _PUNCT,                 /* 7C |     */
        _PUNCT,                 /* 7D }     */
        _PUNCT,                 /* 7E ~     */
        _CONTROL,               /* 7F (DEL) */
        /* 80 to FF: 0 */
};

/* The same for 16-bit letters, -1 (EOF) to 0x100. 0x100 stands in the published source for "a letter of any alphabet"; the program does not have that bit. */
#define C1_ALPHA 0
const unsigned short _wctype[] = {
    0,                              /* -1 EOF   */
    _CONTROL ,                      /* 00 (NUL) */
    _CONTROL ,                      /* 01 (SOH) */
    _CONTROL ,                      /* 02 (STX) */
    _CONTROL ,                      /* 03 (ETX) */
    _CONTROL ,                      /* 04 (EOT) */
    _CONTROL ,                      /* 05 (ENQ) */
    _CONTROL ,                      /* 06 (ACK) */
    _CONTROL ,                      /* 07 (BEL) */
    _CONTROL ,                      /* 08 (BS)  */
    _SPACE | _CONTROL | _BLANK ,    /* 09 (HT)  */
    _SPACE | _CONTROL ,             /* 0A (LF)  */
    _SPACE | _CONTROL ,             /* 0B (VT)  */
    _SPACE | _CONTROL ,             /* 0C (FF)  */
    _SPACE | _CONTROL ,             /* 0D (CR)  */
    _CONTROL ,                      /* 0E (SI)  */
    _CONTROL ,                      /* 0F (SO)  */
    _CONTROL ,                      /* 10 (DLE) */
    _CONTROL ,                      /* 11 (DC1) */
    _CONTROL ,                      /* 12 (DC2) */
    _CONTROL ,                      /* 13 (DC3) */
    _CONTROL ,                      /* 14 (DC4) */
    _CONTROL ,                      /* 15 (NAK) */
    _CONTROL ,                      /* 16 (SYN) */
    _CONTROL ,                      /* 17 (ETB) */
    _CONTROL ,                      /* 18 (CAN) */
    _CONTROL ,                      /* 19 (EM)  */
    _CONTROL ,                      /* 1A (SUB) */
    _CONTROL ,                      /* 1B (ESC) */
    _CONTROL ,                      /* 1C (FS)  */
    _CONTROL ,                      /* 1D (GS)  */
    _CONTROL ,                      /* 1E (RS)  */
    _CONTROL ,                      /* 1F (US)  */
    _SPACE | _BLANK ,               /* 20 SPACE */
    _PUNCT ,                        /* 21 !     */
    _PUNCT ,                        /* 22 "     */
    _PUNCT ,                        /* 23 #     */
    _PUNCT ,                        /* 24 $     */
    _PUNCT ,                        /* 25 %     */
    _PUNCT ,                        /* 26 &     */
    _PUNCT ,                        /* 27 '     */
    _PUNCT ,                        /* 28 (     */
    _PUNCT ,                        /* 29 )     */
    _PUNCT ,                        /* 2A *     */
    _PUNCT ,                        /* 2B +     */
    _PUNCT ,                        /* 2C ,     */
    _PUNCT ,                        /* 2D -     */
    _PUNCT ,                        /* 2E .     */
    _PUNCT ,                        /* 2F /     */
    _DIGIT | _HEX ,                 /* 30 0     */
    _DIGIT | _HEX ,                 /* 31 1     */
    _DIGIT | _HEX ,                 /* 32 2     */
    _DIGIT | _HEX ,                 /* 33 3     */
    _DIGIT | _HEX ,                 /* 34 4     */
    _DIGIT | _HEX ,                 /* 35 5     */
    _DIGIT | _HEX ,                 /* 36 6     */
    _DIGIT | _HEX ,                 /* 37 7     */
    _DIGIT | _HEX ,                 /* 38 8     */
    _DIGIT | _HEX ,                 /* 39 9     */
    _PUNCT ,                        /* 3A :     */
    _PUNCT ,                        /* 3B ;     */
    _PUNCT ,                        /* 3C <     */
    _PUNCT ,                        /* 3D =     */
    _PUNCT ,                        /* 3E >     */
    _PUNCT ,                        /* 3F ?     */
    _PUNCT ,                        /* 40 @     */
    _UPPER | _HEX | C1_ALPHA ,      /* 41 A     */
    _UPPER | _HEX | C1_ALPHA ,      /* 42 B     */
    _UPPER | _HEX | C1_ALPHA ,      /* 43 C     */
    _UPPER | _HEX | C1_ALPHA ,      /* 44 D     */
    _UPPER | _HEX | C1_ALPHA ,      /* 45 E     */
    _UPPER | _HEX | C1_ALPHA ,      /* 46 F     */
    _UPPER | C1_ALPHA ,             /* 47 G     */
    _UPPER | C1_ALPHA ,             /* 48 H     */
    _UPPER | C1_ALPHA ,             /* 49 I     */
    _UPPER | C1_ALPHA ,             /* 4A J     */
    _UPPER | C1_ALPHA ,             /* 4B K     */
    _UPPER | C1_ALPHA ,             /* 4C L     */
    _UPPER | C1_ALPHA ,             /* 4D M     */
    _UPPER | C1_ALPHA ,             /* 4E N     */
    _UPPER | C1_ALPHA ,             /* 4F O     */
    _UPPER | C1_ALPHA ,             /* 50 P     */
    _UPPER | C1_ALPHA ,             /* 51 Q     */
    _UPPER | C1_ALPHA ,             /* 52 R     */
    _UPPER | C1_ALPHA ,             /* 53 S     */
    _UPPER | C1_ALPHA ,             /* 54 T     */
    _UPPER | C1_ALPHA ,             /* 55 U     */
    _UPPER | C1_ALPHA ,             /* 56 V     */
    _UPPER | C1_ALPHA ,             /* 57 W     */
    _UPPER | C1_ALPHA ,             /* 58 X     */
    _UPPER | C1_ALPHA ,             /* 59 Y     */
    _UPPER | C1_ALPHA ,             /* 5A Z     */
    _PUNCT ,                        /* 5B [     */
    _PUNCT ,                        /* 5C \     */
    _PUNCT ,                        /* 5D ]     */
    _PUNCT ,                        /* 5E ^     */
    _PUNCT ,                        /* 5F _     */
    _PUNCT ,                        /* 60 `     */
    _LOWER | _HEX | C1_ALPHA ,      /* 61 a     */
    _LOWER | _HEX | C1_ALPHA ,      /* 62 b     */
    _LOWER | _HEX | C1_ALPHA ,      /* 63 c     */
    _LOWER | _HEX | C1_ALPHA ,      /* 64 d     */
    _LOWER | _HEX | C1_ALPHA ,      /* 65 e     */
    _LOWER | _HEX | C1_ALPHA ,      /* 66 f     */
    _LOWER | C1_ALPHA ,             /* 67 g     */
    _LOWER | C1_ALPHA ,             /* 68 h     */
    _LOWER | C1_ALPHA ,             /* 69 i     */
    _LOWER | C1_ALPHA ,             /* 6A j     */
    _LOWER | C1_ALPHA ,             /* 6B k     */
    _LOWER | C1_ALPHA ,             /* 6C l     */
    _LOWER | C1_ALPHA ,             /* 6D m     */
    _LOWER | C1_ALPHA ,             /* 6E n     */
    _LOWER | C1_ALPHA ,             /* 6F o     */
    _LOWER | C1_ALPHA ,             /* 70 p     */
    _LOWER | C1_ALPHA ,             /* 71 q     */
    _LOWER | C1_ALPHA ,             /* 72 r     */
    _LOWER | C1_ALPHA ,             /* 73 s     */
    _LOWER | C1_ALPHA ,             /* 74 t     */
    _LOWER | C1_ALPHA ,             /* 75 u     */
    _LOWER | C1_ALPHA ,             /* 76 v     */
    _LOWER | C1_ALPHA ,             /* 77 w     */
    _LOWER | C1_ALPHA ,             /* 78 x     */
    _LOWER | C1_ALPHA ,             /* 79 y     */
    _LOWER | C1_ALPHA ,             /* 7A z     */
    _PUNCT ,                        /* 7B {     */
    _PUNCT ,                        /* 7C |     */
    _PUNCT ,                        /* 7D }     */
    _PUNCT ,                        /* 7E ~     */
    _CONTROL ,                      /* 7F (DEL) */
    _CONTROL ,                      /* 80       */
    _CONTROL ,                      /* 81       */
    _CONTROL ,                      /* 82       */
    _CONTROL ,                      /* 83       */
    _CONTROL ,                      /* 84       */
    _CONTROL ,                      /* 85       */
    _CONTROL ,                      /* 86       */
    _CONTROL ,                      /* 87       */
    _CONTROL ,                      /* 88       */
    _CONTROL ,                      /* 89       */
    _CONTROL ,                      /* 8A       */
    _CONTROL ,                      /* 8B       */
    _CONTROL ,                      /* 8C       */
    _CONTROL ,                      /* 8D       */
    _CONTROL ,                      /* 8E       */
    _CONTROL ,                      /* 8F       */
    _CONTROL ,                      /* 90       */
    _CONTROL ,                      /* 91       */
    _CONTROL ,                      /* 92       */
    _CONTROL ,                      /* 93       */
    _CONTROL ,                      /* 94       */
    _CONTROL ,                      /* 95       */
    _CONTROL ,                      /* 96       */
    _CONTROL ,                      /* 97       */
    _CONTROL ,                      /* 98       */
    _CONTROL ,                      /* 99       */
    _CONTROL ,                      /* 9A       */
    _CONTROL ,                      /* 9B       */
    _CONTROL ,                      /* 9C       */
    _CONTROL ,                      /* 9D       */
    _CONTROL ,                      /* 9E       */
    _CONTROL ,                      /* 9F       */
    _SPACE | _BLANK ,               /* A0       */
    _PUNCT ,                        /* A1       */
    _PUNCT ,                        /* A2       */
    _PUNCT ,                        /* A3       */
    _PUNCT ,                        /* A4       */
    _PUNCT ,                        /* A5       */
    _PUNCT ,                        /* A6       */
    _PUNCT ,                        /* A7       */
    _PUNCT ,                        /* A8       */
    _PUNCT ,                        /* A9       */
    _PUNCT ,                        /* AA       */
    _PUNCT ,                        /* AB       */
    _PUNCT ,                        /* AC       */
    _PUNCT ,                        /* AD       */
    _PUNCT ,                        /* AE       */
    _PUNCT ,                        /* AF       */
    _PUNCT ,                        /* B0       */
    _PUNCT ,                        /* B1       */
    _DIGIT | _PUNCT ,               /* B2       */
    _DIGIT | _PUNCT ,               /* B3       */
    _PUNCT ,                        /* B4       */
    _PUNCT ,                        /* B5       */
    _PUNCT ,                        /* B6       */
    _PUNCT ,                        /* B7       */
    _PUNCT ,                        /* B8       */
    _DIGIT | _PUNCT ,               /* B9       */
    _PUNCT ,                        /* BA       */
    _PUNCT ,                        /* BB       */
    _PUNCT ,                        /* BC       */
    _PUNCT ,                        /* BD       */
    _PUNCT ,                        /* BE       */
    _PUNCT ,                        /* BF       */
    _UPPER | C1_ALPHA ,             /* C0       */
    _UPPER | C1_ALPHA ,             /* C1       */
    _UPPER | C1_ALPHA ,             /* C2       */
    _UPPER | C1_ALPHA ,             /* C3       */
    _UPPER | C1_ALPHA ,             /* C4       */
    _UPPER | C1_ALPHA ,             /* C5       */
    _UPPER | C1_ALPHA ,             /* C6       */
    _UPPER | C1_ALPHA ,             /* C7       */
    _UPPER | C1_ALPHA ,             /* C8       */
    _UPPER | C1_ALPHA ,             /* C9       */
    _UPPER | C1_ALPHA ,             /* CA       */
    _UPPER | C1_ALPHA ,             /* CB       */
    _UPPER | C1_ALPHA ,             /* CC       */
    _UPPER | C1_ALPHA ,             /* CD       */
    _UPPER | C1_ALPHA ,             /* CE       */
    _UPPER | C1_ALPHA ,             /* CF       */
    _UPPER | C1_ALPHA ,             /* D0       */
    _UPPER | C1_ALPHA ,             /* D1       */
    _UPPER | C1_ALPHA ,             /* D2       */
    _UPPER | C1_ALPHA ,             /* D3       */
    _UPPER | C1_ALPHA ,             /* D4       */
    _UPPER | C1_ALPHA ,             /* D5       */
    _UPPER | C1_ALPHA ,             /* D6       */
    _PUNCT ,                        /* D7       */
    _UPPER | C1_ALPHA ,             /* D8       */
    _UPPER | C1_ALPHA ,             /* D9       */
    _UPPER | C1_ALPHA ,             /* DA       */
    _UPPER | C1_ALPHA ,             /* DB       */
    _UPPER | C1_ALPHA ,             /* DC       */
    _UPPER | C1_ALPHA ,             /* DD       */
    _UPPER | C1_ALPHA ,             /* DE       */
    _LOWER | C1_ALPHA ,             /* DF       */
    _LOWER | C1_ALPHA ,             /* E0       */
    _LOWER | C1_ALPHA ,             /* E1       */
    _LOWER | C1_ALPHA ,             /* E2       */
    _LOWER | C1_ALPHA ,             /* E3       */
    _LOWER | C1_ALPHA ,             /* E4       */
    _LOWER | C1_ALPHA ,             /* E5       */
    _LOWER | C1_ALPHA ,             /* E6       */
    _LOWER | C1_ALPHA ,             /* E7       */
    _LOWER | C1_ALPHA ,             /* E8       */
    _LOWER | C1_ALPHA ,             /* E9       */
    _LOWER | C1_ALPHA ,             /* EA       */
    _LOWER | C1_ALPHA ,             /* EB       */
    _LOWER | C1_ALPHA ,             /* EC       */
    _LOWER | C1_ALPHA ,             /* ED       */
    _LOWER | C1_ALPHA ,             /* EE       */
    _LOWER | C1_ALPHA ,             /* EF       */
    _LOWER | C1_ALPHA ,             /* F0       */
    _LOWER | C1_ALPHA ,             /* F1       */
    _LOWER | C1_ALPHA ,             /* F2       */
    _LOWER | C1_ALPHA ,             /* F3       */
    _LOWER | C1_ALPHA ,             /* F4       */
    _LOWER | C1_ALPHA ,             /* F5       */
    _LOWER | C1_ALPHA ,             /* F6       */
    _PUNCT ,                        /* F7       */
    _LOWER | C1_ALPHA ,             /* F8       */
    _LOWER | C1_ALPHA ,             /* F9       */
    _LOWER | C1_ALPHA ,             /* FA       */
    _LOWER | C1_ALPHA ,             /* FB       */
    _LOWER | C1_ALPHA ,             /* FC       */
    _LOWER | C1_ALPHA ,             /* FD       */
    _LOWER | C1_ALPHA ,             /* FE       */
    _LOWER | C1_ALPHA ,             /* FF       */
    _UPPER | C1_ALPHA               /* 100      */
};
