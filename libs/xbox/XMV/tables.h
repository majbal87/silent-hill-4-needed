/* The tables of codesets.c and othertables.c, as far as the sources use them. The tables of codes are for ReadCode (bits.c). */
#include "decoder.h"

/* where each number of a square stands, in the order in which the film gives them */
extern const BYTE g_OrderKey[64], g_OrderFromAbove[64], g_OrderFromLeft[64];
extern const BYTE g_Order8x8[64], g_Order8x4[36], g_Order4x8[36];
/* run and level: three sets, of which the film chooses. g_KeyCodes: the luma of key blocks; g_Codes: their chroma, and all of moved blocks */
extern const RUNLEVELCODES g_Codes[3], g_KeyCodes[3];
/* the patterns of the blocks of key pictures and of moved pictures */
extern const WORD g_KeyPatternCodes[];
extern const WORD g_PatternCodes0[], g_PatternCodes1[], g_PatternCodes2[];
/* the first number of a square; FIRST_ESCAPE in blocks.c */
extern const WORD g_FirstCodesY0[], g_FirstCodesUV0[], g_FirstCodesY1[], g_FirstCodesUV1[];
/* the motion: two sets of codes, and what each code stands for, plus 32 */
extern const WORD g_MotionCodes0[], g_MotionCodes1[];
extern const BYTE g_MotionX0[1099], g_MotionY0[1099], g_MotionX1[1099], g_MotionY1[1099];

/* otherlists.inl, a part of othertables.c: lists of tables for otherkey.c */
extern const WORD *const g_ListCoarse0[8], *const g_ListCoarse1[8], *const g_ListCoarse2[8], *const g_ListCoarse3[8], *const g_ListCoarse4[2], *const g_ListCoarse5[8], *const g_ListCoarse6[8],
    *const g_ListCoarse7[8], *const g_ListCoarse8[8], *const g_ListFine0[8], *const g_ListFine1[8], *const g_ListFine2[8], *const g_ListFine3[8], *const g_ListFine4[4], *const g_ListFine5[8],
    *const g_ListFine6[8], *const g_ListFine7[8], *const g_ListFine8[8];
