/* Tables for turning UTF-8 into UTF-16 and back, the ones of the public ConvertUTF.c by Unicode, Inc. (old form, with UTF-8 of up to six bytes). Nothing in the program leads to them: their functions were left out by the linker.
   WHICH LIBRARY BROUGHT THEM IS NOT KNOWN. They stand here because they lie directly behind the last table of the C runtime (_pow10neg, tenpow.c), and nothing else speaks for LIBCMT; Microsoft's source of the runtime does not have them.
   The names are those of the public source as they are commonly known; no copy of it was at hand to compare. That source calls the single numbers const; here they lie among the variables, so in this library they were not. */

typedef unsigned long UCS4;

/* What the marks in the leading bits add up to, by the number of bytes that follow the first: it is taken off at the end. */
UCS4 offsetsFromUTF8[6] = { 0x00000000, 0x00003080, 0x000E2080, 0x03C82080, 0xFA082080, 0x82082080 };

/* How many bytes follow, by the first byte of a letter. */
char bytesFromUTF8[256] = {
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0, 0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,0,
    1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1, 1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,1,
    2,2,2,2,2,2,2,2,2,2,2,2,2,2,2,2, 3,3,3,3,3,3,3,3,4,4,4,4,5,5,5,5
};

UCS4 kReplacementCharacter = 0xFFFD;            /* stands for what cannot be written */
UCS4 kMaximumUCS2 = 0xFFFF;                     /* the last letter that fits into 16 bits */
UCS4 kMaximumUTF16 = 0x10FFFF;                  /* the last one that two times 16 bits can write */
int halfShift = 10;                             /* a pair of 16 bits carries 10 bits in each half */
UCS4 halfBase = 0x10000;
UCS4 halfMask = 0x3FF;
UCS4 kSurrogateHighStart = 0xD800;              /* the first halves of pairs begin here */
UCS4 kSurrogateLowStart = 0xDC00;               /* and the second halves here */
