/* DirectSound, i3dl2.cpp: the reverb of a room (I3DL2), 0x1b90a2 to 0x1b9b66, the whole file of the original.
   The reverb itself is a program on the sound chip's first signal processor; here its settings are calculated from the twelve numbers that a game
   gives (DSI3DL2LISTENER).
   CI3dl2Listener fills DSFX_I3DL2REVERB_PARAMS: the effect is made of delay lines, that is memory through which the sound runs, with gains and
   filters. There are four main delay lines, four early reflections, four short reverbs and two long ones. It works with 24000 samples a second, half
   the rate of the voices.
   CI3dl2Source works out how much one voice loses on the direct way and on its way into the reverb.
   Volumes come in hundredths of a decibel; the effect wants factors as whole numbers, 2^23 or 2^16 for 1.0 (m_flScale23, m_flScale16).
   Text of the reference (Jet2Decomp, DSound/i3dl2.cpp, version 4134). New in our version: the data of the effect are not a part of the object any
   more but reached through a pointer, and the calculation for a voice is a plain function that gives its results back. */
#include "segments.h"
#include "dsapi.h"

extern "C" double __cdecl cos(double);
extern "C" double __cdecl sqrt(double);
#pragma intrinsic(cos, sqrt)

#define RVB_MAXSMALLSIZE 2.5f
#define RVB_BASESIZE 0.8f
#define RVB_HW_SHORTREVERBS 4
#define RVB_HW_LONGREVERBS 2
#define RVB_HW_REFLECTIONS 4
#define MCPX_BASEFREQ 48000
#define ftoi(x) DirectSound::Math::FloatToLong(x)

using namespace DirectSound;

// From hundredths of a decibel to a factor on the wave: 10 to the power x / 2000. Most likely assembly in the original as well: it uses the
// processor's 2 to the power x, for which the compiler has no word. (The reference has the block as a function of its own, ds_alog.)
static float MillibelsToLinear(LONG lVolume)
{
    float x = (float)lVolume / 2000.0f;
    float y;
    float scale = 3.321928f;            // log2(10)
    float one = 1;
    float dummy;
    float n;

    __asm {
        fld scale
        fmul x
        frndint
        fst n
        fwait
        fld1
        fscale
        fxch
        fstp dummy

        fld scale
        fmul x
        fsub n
        f2xm1
        fadd one
        fmulp st(1), st
        fstp y
        fwait
    }
    return y;
}

// The other way. The original has these instructions in the middle of its caller. The name and "__forceinline" are ours: without the word the
// compiler calls it.
__forceinline LONG LinearToMillibels(FLOAT x)
{
    return x <= 0.00001f ? DSBVOLUME_MIN : ftoi(2000.0f * (float)log10(x));
}

const float CI3dl2Listener::m_flScale23 = 8388608.0f;
const float CI3dl2Listener::m_flScale16 = 65536.0f;
/* For each of the four early reflections: its gain; a number that nothing in the program reads; how far its delay lies behind the first one, as a
   part of the reverb's delay; and its feedback delay, a fixed part in seconds and a part that grows with the reverb's delay. */
const float CI3dl2Listener::m_aflReflectionData[4][5] = {
    { 0.57f, -0.40f, 0.1052f, 0.003651f, 0.2469f },
    { 0.52f,  0.40f, 0.0673f, 0.003515f, 0.2209f },
    { 0.54f, -0.40f, 0.1737f, 0.003673f, 0.2311f },
    { 0.60f, -0.40f, 0.2404f, 0.003946f, 0.2608f },
};
const float CI3dl2Listener::m_aflShortReverbInputFactor[4][2] = { { 1.0f, -1.0f }, { -1.0f, 1.0f }, { 1.0f, 1.0f }, { -1.0f, -1.0f } };
/* nothing in the program reads the next table */
const float CI3dl2Listener::m_aflShortReverbFeedbackDelay[4] = { 0.058005f, 0.070295f, 0.085238f, 0.103288f };
/* where the two long reverbs take their sound from the four main delay lines, in seconds for a large room */
const float CI3dl2Listener::m_aflLongReverbInputDelay[2][4] = {
    { 0.040023f, 0.288186f, 0.603764f, 0.851905f },
    { 0.021224f, 0.375420f, 0.623583f, 0.759229f },
};
const DWORD CI3dl2Listener::m_dwSamplesPerSec = 24000;

/* ---------------------------------------------------------------- CI3dl2Listener */
// The larger the room, the longer the delays of the long reverbs. From RVB_MAXSMALLSIZE on they are at their longest: one second for the feedback.
void CI3dl2Listener::SetSize(FLOAT flSize)
{
    float flSizeFactor;
    int i;
    int j;

    if(flSize < RVB_MAXSMALLSIZE) {
        flSizeFactor = (flSize - RVB_BASESIZE) / (RVB_MAXSMALLSIZE - RVB_BASESIZE);
    } else {
        flSizeFactor = 1.0f;
    }

    for(i = 0; i < 4; i++) {
        for(j = 0; j < 2; j++) {
            m_pI3dl2Data->dwLongReverbInputDelay[2 * i + j] = ftoi(m_aflLongReverbInputDelay[j][i] * flSizeFactor * m_dwSamplesPerSec);
        }
    }
    m_pI3dl2Data->dwLongReverbFeedbackDelay = ftoi(flSizeFactor * m_dwSamplesPerSec);
}

void CI3dl2Listener::SetReflectionsGain(FLOAT flGain)
{
    for(int i = 0; i < RVB_HW_REFLECTIONS; i++) {
        m_pI3dl2Data->dwReflectionsOutputGain[i] = ftoi(m_aflReflectionData[i][0] * flGain * m_flScale16);
    }
}

// flDelay: seconds from the direct sound to the first reflection.
void CI3dl2Listener::SetReflectionsDelay(FLOAT flDelay)
{
    m_pI3dl2Data->dwReflectionsInputDelay[0] = ftoi(flDelay * m_dwSamplesPerSec);
}

void CI3dl2Listener::SetReverbGain(FLOAT flGain)
{
    m_pI3dl2Data->dwShortReverbOutputGain = ftoi(flGain * m_flScale16);
    m_pI3dl2Data->dwLongReverbOutputGain = ftoi(flGain * m_flScale16);
}

// flDelay: seconds from the first reflection to the reverb. The four reflections lie in the first quarter of that time (m_aflReflectionData).
void CI3dl2Listener::SetReverbDelay(FLOAT flDelay)
{
    int i;

    m_pI3dl2Data->dwShortReverbInputDelay = ftoi(flDelay * m_dwSamplesPerSec);

    for(i = 0; i < 4; i++) {
        m_pI3dl2Data->dwReflectionsInputDelay[1 + i] = ftoi(m_aflReflectionData[i][2] * (float)m_pI3dl2Data->dwShortReverbInputDelay);
    }
    for(i = 0; i < 4; i++) {
        m_pI3dl2Data->dwReflectionsFeedbackDelay[i] = ftoi((m_aflReflectionData[i][3] + m_aflReflectionData[i][4] * flDelay) * m_dwSamplesPerSec);
    }
}

// flDiffusion: 0 to 1, how much the reverbs feed into each other.
void CI3dl2Listener::SetDiffusion(FLOAT flDiffusion)
{
    for(int i = 0; i < RVB_HW_SHORTREVERBS; i++) {
        for(int j = 0; j < 2; j++) {
            m_pI3dl2Data->dwShortReverbInputGain[i * 2 + j] = ftoi(m_aflShortReverbInputFactor[i][j] * flDiffusion * m_flScale23);
        }
    }
    m_pI3dl2Data->dwLongReverbCrossfeedGain = ftoi(m_flScale23 * flDiffusion / (RVB_HW_LONGREVERBS + RVB_HW_SHORTREVERBS - 1));
    m_pI3dl2Data->dwLongReverbInputGain = ftoi(m_flScale23 * (1.0f - flDiffusion));
}

// The effect's own data say how long its delay lines are, in bytes; from here on they are counted in samples, rounded up. Sets four channels, and no
// delay for the filters.
void CI3dl2Listener::Initialize(void)
{
    int i;

    for(i = 0; i < NUMELMS(m_pI3dl2Data->DelayLines); i++) {
        m_pI3dl2Data->DelayLines[i].dwLength--;
        m_pI3dl2Data->DelayLines[i].dwLength /= sizeof(DWORD);
        m_pI3dl2Data->DelayLines[i].dwLength++;
    }

    m_pI3dl2Data->dwChannelCount = 4;

    for(i = 0; i < NUMELMS(m_pI3dl2Data->IIR); i++) {
        m_pI3dl2Data->IIR[i].dwDelay = 0;
    }
}

// The filter in front of everything: how much of the high tones the room lets in at all.
void CI3dl2Listener::SetInputFilter(LONG lGainHF, FLOAT flHFReference)
{
    float flA, flB;

    Get1PoleLoPass(0, lGainHF, flHFReference, (float)max(m_dwSamplesPerSec, MCPX_BASEFREQ), &flA, &flB);

    m_pI3dl2Data->IIR[InputIIR].dwCoefficients[0] = ftoi(flA * m_flScale23);
    m_pI3dl2Data->IIR[InputIIR].dwCoefficients[1] = ftoi(flB * m_flScale23);
}

// Each delay line gets the filter by which the reverb dies away in the time asked for: the longer the line, the more it must lose at each round. The
// main lines count as a quarter of the long one.
void CI3dl2Listener::SetDecayTimes(FLOAT flDecayTime, FLOAT flDecayHFRatio, FLOAT flHFReference)
{
    DSFX_I3DL2REVERB_IIR Iir;
    int i;

    SetDecayFilter(&Iir, m_pI3dl2Data->dwLongReverbFeedbackDelay / 4, flDecayTime, flDecayHFRatio, flHFReference);
    for(i = 0; i < 3; i++) {
        m_pI3dl2Data->IIR[MainDelayLineLongReverbIIR + i].dwCoefficients[0] = Iir.dwCoefficients[0];
        m_pI3dl2Data->IIR[MainDelayLineLongReverbIIR + i].dwCoefficients[1] = Iir.dwCoefficients[1];
    }

    SetDecayFilter(&Iir, m_pI3dl2Data->dwLongReverbFeedbackDelay, flDecayTime, flDecayHFRatio, flHFReference);
    for(i = 0; i < 2; i++) {
        m_pI3dl2Data->IIR[LongReverbIIR + i].dwCoefficients[0] = Iir.dwCoefficients[0];
        m_pI3dl2Data->IIR[LongReverbIIR + i].dwCoefficients[1] = Iir.dwCoefficients[1];
    }

    for(i = 0; i < RVB_HW_SHORTREVERBS; i++) {
        SetDecayFilter(&m_pI3dl2Data->IIR[ShortReverbIIR + i], m_pI3dl2Data->DelayLines[i + ShortReverbDelayLineID].dwLength, flDecayTime, flDecayHFRatio, flHFReference);
    }
}

// Works out all settings. pI3dl2Data must hold what the effect says of its delay lines; the rest is filled in. DelayLines[].dwLength is left in
// samples, but the caller does not hand that part back.
void CI3dl2Listener::CalculateI3dl2(const I3DL2LISTENERPARAMS *pParams, DSFX_I3DL2REVERB_PARAMS *pI3dl2Data)
{
    float flDiffusion;
    float flDensity;
    float flSize;
    int i, j;

    m_pI3dl2Data = pI3dl2Data;

    flDiffusion = pParams->Params.flDiffusion / 100.0f;
    flDensity = pParams->Params.flDensity / 100.0f;

    // I3DL2 does not say how large the room is. It is guessed from the decay time and the density: 1 to 60
    flSize = (pParams->Params.flDecayTime - 1.0f) * 5.0f;
    flSize *= 2.0f - flDensity;                 // a line of its own: for the compiler and our guess
    if(flSize < 1.0f) {
        flSize = 1.0f;
    }
    if(flSize > 60.0f) {
        flSize = 60.0f;
    }

    Initialize();
    SetInputFilter(pParams->Params.lRoomHF, pParams->Params.flHFReference);
    SetReflectionsGain(MillibelsToLinear(pParams->Params.lRoom + pParams->Params.lReflections));
    SetReflectionsDelay(pParams->Params.flReflectionsDelay);
    SetReverbGain(MillibelsToLinear(pParams->Params.lRoom + pParams->Params.lReverb));
    SetReverbDelay(pParams->Params.flReverbDelay);
    SetSize(flSize);
    SetDecayTimes(pParams->Params.flDecayTime, pParams->Params.flDecayHFRatio, pParams->Params.flHFReference);
    SetDiffusion(flDiffusion);

    // all lengths and delays to a multiple of four samples
    for(i = 0; i < NUMELMS(m_pI3dl2Data->DelayLines); i++) {
        m_pI3dl2Data->DelayLines[i].dwLength = (m_pI3dl2Data->DelayLines[i].dwLength + 1) & ~3;
    }
    for(i = 0; i < 5; i++) {
        m_pI3dl2Data->dwReflectionsInputDelay[i] = (m_pI3dl2Data->dwReflectionsInputDelay[i] + 1) & ~3;
    }
    for(i = 0; i < 8; i++) {
        m_pI3dl2Data->dwLongReverbInputDelay[i] = (m_pI3dl2Data->dwLongReverbInputDelay[i] + 1) & ~3;
    }
    m_pI3dl2Data->dwShortReverbInputDelay = (m_pI3dl2Data->dwShortReverbInputDelay + 1) & ~3;
    for(i = 0; i < 4; i++) {
        m_pI3dl2Data->dwReflectionsFeedbackDelay[i] = (m_pI3dl2Data->dwReflectionsFeedbackDelay[i] + 1) & ~3;
    }
    m_pI3dl2Data->dwLongReverbFeedbackDelay = (m_pI3dl2Data->dwLongReverbFeedbackDelay + 1) & ~3;

    for(i = 0; i < NUMELMS(m_pI3dl2Data->DelayLines); i++) {
        m_pI3dl2Data->DelayLines[i].dwLength--;
    }
    // until now the delays counted from the first reflection; now from the direct sound
    for(i = 1; i < 5; i++) {
        m_pI3dl2Data->dwReflectionsInputDelay[i] += m_pI3dl2Data->dwReflectionsInputDelay[0];
    }
    m_pI3dl2Data->dwShortReverbInputDelay += m_pI3dl2Data->dwReflectionsInputDelay[0];

    // the four long delays follow each other; one that does not fit into its line is made shorter
    DWORD dwEndOfLastReverbBuffer = 0;
    DWORD dwEndOfThisReverbBuffer = 0;
    for(i = 0; i < 4; i++) {
        dwEndOfThisReverbBuffer = m_pI3dl2Data->dwLongReverbInputDelay[2 * i + 1];

        int nLongestDelay = max(m_pI3dl2Data->dwLongReverbInputDelay[2 * i], m_pI3dl2Data->dwLongReverbInputDelay[2 * i + 1]);

        if(nLongestDelay - dwEndOfLastReverbBuffer > m_pI3dl2Data->DelayLines[MainDelayLineID + i].dwLength) {
            float flTimeScale = (float)m_pI3dl2Data->DelayLines[MainDelayLineID + i].dwLength / (nLongestDelay - dwEndOfLastReverbBuffer);

            m_pI3dl2Data->dwLongReverbInputDelay[2 * i] = ftoi((m_pI3dl2Data->dwLongReverbInputDelay[2 * i] - dwEndOfLastReverbBuffer) * flTimeScale);
            m_pI3dl2Data->dwLongReverbInputDelay[2 * i + 1] = ftoi((m_pI3dl2Data->dwLongReverbInputDelay[2 * i + 1] - dwEndOfLastReverbBuffer) * flTimeScale);
            for(j = 0; j < 2; j++) {
                m_pI3dl2Data->dwLongReverbInputDelay[2 * i + j] = (m_pI3dl2Data->dwLongReverbInputDelay[2 * i + j] + 1) & ~3;
            }
        } else {
            m_pI3dl2Data->dwLongReverbInputDelay[2 * i] -= dwEndOfLastReverbBuffer;
            m_pI3dl2Data->dwLongReverbInputDelay[2 * i + 1] -= dwEndOfLastReverbBuffer;
        }
        dwEndOfLastReverbBuffer = dwEndOfThisReverbBuffer;
    }

    // no feedback delay can be longer than its line
    for(i = 0; i < 4; i++) {
        if(m_pI3dl2Data->dwReflectionsFeedbackDelay[i] > m_pI3dl2Data->DelayLines[ReflectionDelayLineID + i].dwLength) {
            m_pI3dl2Data->dwReflectionsFeedbackDelay[i] = m_pI3dl2Data->DelayLines[ReflectionDelayLineID + i].dwLength;
        }
    }
    if(m_pI3dl2Data->dwLongReverbFeedbackDelay > m_pI3dl2Data->DelayLines[LongReverbDelayLineID].dwLength) {
        m_pI3dl2Data->dwLongReverbFeedbackDelay = m_pI3dl2Data->DelayLines[LongReverbDelayLineID].dwLength;
    }

    // the chip's numbers have 24 bits: 1.0 itself is one too many
    for(i = 0; i < 8; i++) {
        if((LONG)m_pI3dl2Data->dwShortReverbInputGain[i] > 8388607) {
            m_pI3dl2Data->dwShortReverbInputGain[i] = 8388607;
        } else if((LONG)m_pI3dl2Data->dwShortReverbInputGain[i] < -8388607) {
            m_pI3dl2Data->dwShortReverbInputGain[i] = -8388607;
        }
    }

    // back to bytes
    for(i = 0; i < NUMELMS(m_pI3dl2Data->dwReflectionsInputDelay); i++) {
        m_pI3dl2Data->dwReflectionsInputDelay[i] *= sizeof(DWORD);
    }
    m_pI3dl2Data->dwShortReverbInputDelay *= sizeof(DWORD);
    for(i = 0; i < NUMELMS(m_pI3dl2Data->dwLongReverbInputDelay); i++) {
        m_pI3dl2Data->dwLongReverbInputDelay[i] *= sizeof(DWORD);
    }
    for(i = 0; i < NUMELMS(m_pI3dl2Data->dwReflectionsFeedbackDelay); i++) {
        m_pI3dl2Data->dwReflectionsFeedbackDelay[i] *= sizeof(DWORD);
    }
    m_pI3dl2Data->dwLongReverbFeedbackDelay *= sizeof(DWORD);
}

// What a delay line of dwDelay samples must lose at each round so that the sound is 60 decibels quieter after flDecayTime seconds; that is what
// "decay time" means. High tones die away faster if flDecayHFRatio is below 1; a ratio above 1 counts as 1.
void CI3dl2Listener::SetDecayFilter(DSFX_I3DL2REVERB_IIR *pIir, DWORD dwDelay, FLOAT flDecayTime, FLOAT flDecayHFRatio, FLOAT flHFReference)
{
    float f;
    long lGain;
    long lGainHF;
    float flA, flB;

    f = (float)dwDelay / (float)m_dwSamplesPerSec;
    f = -6000.0f * (f / flDecayTime);
    lGain = ftoi(f);
    if(flDecayHFRatio < 1.0f) {
        f /= flDecayHFRatio;
    }
    lGainHF = ftoi(f) - lGain;
    Get1PoleLoPass(lGain, lGainHF, flHFReference, (float)m_dwSamplesPerSec, &flA, &flB);

    pIir->dwCoefficients[0] = ftoi(flA * m_flScale23);
    pIir->dwCoefficients[1] = ftoi(flB * m_flScale23);
}

// The two numbers of a filter that lets low tones through (one pole: each sample out is B times the sample in and A times the last one out). lGain is
// for all tones, lGainHF what the ones at flHFReference, in Hz, lose besides.
void CI3dl2Listener::Get1PoleLoPass(LONG lGain, LONG lGainHF, FLOAT flHFReference, FLOAT flSamplesPerSec, FLOAT *pflA, FLOAT *pflB)
{
    static const float pi = 3.14159265f;
    double flW, flK, flG;
    double flCosW, flA;

    flW = 2.0f * pi * flHFReference / flSamplesPerSec;

    if(lGain <= DSBVOLUME_MIN) {
        *pflA = 0.0f;
        *pflB = 0.0f;
    } else if(lGain == 0 && lGainHF == 0) {
        *pflA = 0.0f;
        *pflB = 1.0f;
    } else if(lGainHF == 0) {
        *pflA = 0.0f;
        *pflB = MillibelsToLinear(lGain);
    } else {
        flK = MillibelsToLinear(lGain);
        flG = MillibelsToLinear(2 * lGainHF);
        flCosW = cos(flW);

        flA = (1.0f - flG * flCosW - sqrt(2.0f * flG * (1.0f - flCosW) - flG * flG * (1.0f - flCosW * flCosW))) / (1.0f - flG);

        *pflA = (float)flA;
        *pflB = (float)(flK * (1.0f - flA));
    }
}

/* ---------------------------------------------------------------- CI3dl2Source */
// The same filter for a source, of which only the first number is wanted. Three questions that all give 0: that is for the compiler and our guess.
// With one question, or without the second (the third asks for less and so holds too), the bytes are others. In the listener's function above the
// same three have three answers, so most likely this one was made from its text.
int CI3dl2Source::Get1PoleLoPass(LONG lGain, LONG lGainHF, FLOAT flHFReference, FLOAT flSamplesPerSec)
{
    static const float pi = 3.14159265f;
    double flG, flW, flCosW;
    float flA;
    int nA;

    if(lGain <= DSBVOLUME_MIN) {
        nA = 0;
    } else if(lGain == 0 && lGainHF == 0) {
        nA = 0;
    } else if(lGainHF == 0) {
        nA = 0;
    } else {
        flW = 2.0f * pi * flHFReference / flSamplesPerSec;
        flCosW = cos(flW);
        flG = MillibelsToLinear(2 * lGainHF);

        flA = (float)((1.0f - flG * flCosW - sqrt(2.0f * flG * (1.0f - flCosW) - flG * flG * (1.0f - flCosW * flCosW))) / (1.0f - flG));

        if(flA >= 1.0f) {
            nA = 65535;
        } else {
            nA = ftoi(flA * 65536.0f);
        }
    }
    return nA;
}

// What a voice loses in the room: *plDirect on the direct way, *plRoom on its way into the reverb, both in hundredths of a decibel, and a filter
// coefficient for the high tones of each. An obstruction counts for the direct sound alone, an occlusion for both. The low tones lose flLFRatio of
// what the high ones lose; that part goes into the volume, the rest into the filter. In this program all four results are always 0: every voice has
// DirectSoundDefaultI3DL2Buffer, and nothing that is linked in changes it. The part about the distance never counts either, because
// flRoomRolloffFactor is 0 there. (It would make the room louder with the distance, not quieter: LinearToMillibels of a number above 1 is above 0.)
// BUG (original): the filter for the way into the reverb starts from lRoom, not from lRoomHF. Both are 0 here, so nobody hears it.
void CI3dl2Source::CalculateI3dl2(FLOAT flDistance, FLOAT flRoomRolloffFactor, FLOAT flHFReference, const I3DL2SOURCEPARAMS *pParams, LONG *plDirect, LONG *plRoom, DWORD *pdwDirectIir, DWORD *pdwRoomIir)
{
    float flObstructionLevel, flOcclusionLevel;
    float flObstructionHFLevel, flOcclusionHFLevel;
    float flReverbFeed;
    LONG lDirectHF, lRoomHF;

    flDistance *= pParams->Params.flRoomRolloffFactor;
    flDistance *= flRoomRolloffFactor;

    flObstructionLevel = (float)pParams->Params.Obstruction.lHFLevel * pParams->Params.Obstruction.flLFRatio;
    flOcclusionLevel = (float)pParams->Params.Occlusion.lHFLevel * pParams->Params.Occlusion.flLFRatio;
    *plDirect = pParams->Params.lDirect + ftoi(flObstructionLevel + flOcclusionLevel);

    flObstructionHFLevel = (float)pParams->Params.Obstruction.lHFLevel * (1.0f - pParams->Params.Obstruction.flLFRatio);
    flOcclusionHFLevel = (float)pParams->Params.Occlusion.lHFLevel * (1.0f - pParams->Params.Occlusion.flLFRatio);
    lDirectHF = pParams->Params.lDirectHF + ftoi(flObstructionHFLevel + flOcclusionHFLevel);
    if(lDirectHF < DSBVOLUME_MIN) {
        lDirectHF = DSBVOLUME_MIN;
    } else if(lDirectHF > DSBVOLUME_MAX) {
        lDirectHF = DSBVOLUME_MAX;
    }

    flReverbFeed = flOcclusionLevel;
    if(flDistance > 1.0f) {
        flReverbFeed += LinearToMillibels(flDistance);
    }
    *plRoom = pParams->Params.lRoom + ftoi(flReverbFeed);

    lRoomHF = pParams->Params.lRoom + ftoi(flOcclusionHFLevel);
    if(lRoomHF < DSBVOLUME_MIN) {
        lRoomHF = DSBVOLUME_MIN;
    } else if(lRoomHF > DSBVOLUME_MAX) {
        lRoomHF = DSBVOLUME_MAX;
    }

    *pdwDirectIir = Get1PoleLoPass(0, lDirectHF, flHFReference, MCPX_BASEFREQ);
    *pdwRoomIir = Get1PoleLoPass(0, lRoomHF, flHFReference, MCPX_BASEFREQ);
}
