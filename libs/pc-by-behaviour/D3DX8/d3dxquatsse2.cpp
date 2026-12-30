/* d3dxquatsse2.cpp: quaternions for processors with SSE2. Written anew from the library's code; tested by behaviour, not proven by bytes (../README.md). The member also has sse2_D3DXQuaternionInverse and sse2_QuaternionSlerp;
 * the program does not have them, and they are not here. */
#include "ssevec.h"
#include <math.h>

void sse2_SinCos4(const float fAngles[4], float fSin[4], float fCos[4]);       /* d3dxtrigsse2.cpp */

#define NAME(function) sse2_##function
#include "d3dxquat_both.inl"
