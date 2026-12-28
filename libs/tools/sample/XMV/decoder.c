/* The film decoder: what the caller asks about the film and its clock. The names of the clock's function and of the members are ours. */
typedef unsigned long DWORD;
typedef __int64 LONGLONG;

typedef struct { DWORD Value0, Value1, Value2, Value3, Value4; } XMVAUDIO_DESC;     /* what a sound track is like: five numbers, 0x14 bytes. What each one means is not known yet */

typedef struct {
    char before[0x4c];
    XMVAUDIO_DESC *m_pAudioStreams;     /* +4c */
    char between[0x60];
    LONGLONG m_StartTime;               /* +b0: the clock when the film began */
    char between2[0x10];
    DWORD m_TimeElapsed;                /* +c8 */
} XMVDecoder;

int __stdcall QueryPerformanceCounter(LONGLONG *lpPerformanceCount);
extern LONGLONG g_TicksPerMillisecond;  /* ours */

void __stdcall XMVDecoder_GetAudioDescriptor(XMVDecoder *pDecoder, DWORD AudioStream, XMVAUDIO_DESC *pAudioDescriptor)
{
    pAudioDescriptor->Value0 = pDecoder->m_pAudioStreams[AudioStream].Value0;
    pAudioDescriptor->Value1 = pDecoder->m_pAudioStreams[AudioStream].Value1;
    pAudioDescriptor->Value2 = pDecoder->m_pAudioStreams[AudioStream].Value2;
    pAudioDescriptor->Value3 = pDecoder->m_pAudioStreams[AudioStream].Value3;
    pAudioDescriptor->Value4 = pDecoder->m_pAudioStreams[AudioStream].Value4;
}

void __stdcall UpdateTimeElapsed(XMVDecoder *pDecoder, DWORD Offset, int fNoClock)
{
    LONGLONG Now;

    if (!fNoClock && Offset) {
        QueryPerformanceCounter(&Now);
        pDecoder->m_TimeElapsed = (DWORD)((Now - pDecoder->m_StartTime) / g_TicksPerMillisecond) - Offset;
    }
}
