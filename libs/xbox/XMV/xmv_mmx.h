/* The film decoder's hand-written MMX routines. All names here are ours; what each one does stands at its text. Those that decoder.h has already (the
   transforms and the motion) are not repeated. */
#pragma once
#include "decoder.h"

/* yuy2_mmx.inl, for convert.c */
void __stdcall ConvertBlockToYUY2(const BYTE *pY, const BYTE *pU, const BYTE *pV, int PitchY, int PitchUV, BYTE *pPoints, int PitchPoints);

/* smooth_mmx.inl, for smooth.c */
void __stdcall SmoothAcross(BYTE *pEdge, int Pitch, int Limit, int Points);
void __stdcall SmoothAlong(BYTE *pEdge, int Pitch, int Limit, int Lines);

/* otherkey_mmx.inl, for otherkey.c */
void __stdcall PredictEdges(const BYTE *pAbove, const BYTE *pLeft, short *pAcross, short *pDown);
void __stdcall MixEdges(const short *pAcross, const short *pDown, BYTE *pNew, int Pitch);
void __stdcall MeasureEdges(const BYTE *pAbove, const BYTE *pLeft, int *pRange, int *pSum);
void __stdcall MixEdgesAdd(const BYTE *pAbove, const BYTE *pLeft, const short *pAcross, const short *pDown, const short *pDifference, BYTE *pNew, int Pitch);
void __stdcall MeanAdd(const BYTE *pAbove, const short *pDifference, BYTE *pNew, int Pitch);
