/* The film decoder: the functions that the game calls. The names in here are ours, but for those of the functions with XMVDecoder_ in front and those
   of the other libraries' functions.

   How to play a film: XMVDecoder_CreateDecoderForPackets with the first bytes of the file, XMVDecoder_EnableAudioStream for each sound track that is
   to be heard, then XMVDecoder_GetNextFrame again and again (it does not wait for a frame's time) until it says XMV_ENDOFFILE, and
   XMVDecoder_CloseDecoder.
   XMVDecoder_GetNextFrame does the whole work: it moves the packets on, gives their sound to DirectSound, decodes at most one frame ahead, and writes
   a frame into the surface when its time has come. The time of the film is counted in vertical blanks of the display. When a packet of sound has been
   played, UpdateTimeElapsed measures with the processor's clock how far the film has run ahead of the sound, and all later frames are put back by
   that. All times are milliseconds. */
#include "decoder.h"
#include "system.h"

#define NO_PICTURE 0xffffffff
#define NO_TRACK 0xffffffff
#define MEMORY_KIND 0x648c4000              /* the attributes for XMemAlloc and XMemFree (XAPILIB/xmem.c): from the heap, filled with zeros; the lower
                                               24 bits say who asks */
#define MEMORY_PHYSICAL_SHIFT 31            /* the place of the attribute `physical memory` */
#define E_OUTOFMEMORY ((HRESULT)0x8007000e)

#define FORMAT_ADPCM 0x69                   /* the Xbox's ADPCM: 36 bytes for each channel hold 64 samples */
#define ADPCM_BLOCK_BYTES 36
#define ADPCM_BLOCK_SAMPLES 64

#define FILE_HEAD_BYTES 36                  /* the head of the film without the list of its sound tracks (offsetof(XMVFILE_HEADER, AudioStreams)) */
#define FILE_STREAM_BYTES 12                /* sizeof(XMVFILE_STREAM) */
#define TIME_ONE 65536                      /* m_TimePerField is in milliseconds times this */
#define PACKET_STAND_IN ((void *)1)         /* the address of a packet that is none: the state is taken, but there is nothing to play */

LONGLONG g_TicksPerMillisecond;             /* of QueryPerformanceCounter; 0 until the first film is opened. Not "= 0": with a value it would go to
                                               the tables, and the program has it behind them, as memory without a value (segments.h) */

/* Opens a film. pFile: its first bytes, with the head of the film. Context is handed on to pGetPacket and pReleasePacket. Flags: DECODER_...
   (decoder.h). Everything that the decoder ever needs is one piece of memory: two frames, the decoder itself, and its lists. Decodes nothing yet, and
   no sound track is on. Returns 0, or E_OUTOFMEMORY. */
HRESULT __stdcall XMVDecoder_CreateDecoderForPackets(DWORD Flags, XMVFILE_HEADER *pFile, DWORD Context, XMVGETPACKET pGetPacket, XMVRELEASEPACKET pReleasePacket, XMVDecoder **ppDecoder)
{
    DWORD AudioStreamCount = pFile->AudioStreamCount;
    DWORD BlocksPerRow = (pFile->Width + 15) / 16;
    DWORD BlockRows = (pFile->Height + 15) / 16;
    DWORD SkippedBytes = (BlockRows * BlocksPerRow + 31) * 4 / 32;
    DWORD PictureBytes, OtherBytes;
    BYTE *pMemory, *pNext;
    XMVDecoder *pDecoder;
    D3DDISPLAYMODE Mode;
    DWORD i;
    XMVFILE_STREAM *pStream;

    OtherBytes = sizeof(XMVDecoder) + AudioStreamCount * (sizeof(XMVAUDIO_DESC) + 7 * 4) + BlocksPerRow * (1 + 2 + 4 * 16 + 4 * 8 + 4 * 8 + 2) + SkippedBytes
        + 93;               /* what the lists below take besides (1 byte, 64 bytes and two MOTIONs), and room for the lists that begin on a 16-byte
                               boundary */
    PictureBytes = BlockRows * BlocksPerRow * 16 * 16 * 3;             /* two frames; the two chroma planes have half as many pixels in each direction */
    pMemory = (BYTE *)XMemAlloc(PictureBytes + OtherBytes, MEMORY_KIND);
    if (!pMemory)
        return E_OUTOFMEMORY;

    /* Behind the two frames. XMemAlloc has filled all of the memory with zeros already (MEMORY_KIND) */
    pDecoder = (XMVDecoder *)(pMemory + PictureBytes);
    ZeroMemory(pDecoder, OtherBytes);

    pDecoder->m_Flags = Flags;
    pDecoder->m_pGetPacket = pGetPacket;
    pDecoder->m_pReleasePacket = pReleasePacket;
    pDecoder->m_Context = Context;

    if (g_TicksPerMillisecond == 0) {
        QueryPerformanceFrequency(&g_TicksPerMillisecond);
        g_TicksPerMillisecond /= 1000;
    }

    D3DDevice_GetDisplayMode(&Mode);
    if (Mode.RefreshRate == 60)
        pDecoder->m_TimePerField = 1093360;         /* TIME_ONE * 1000 / 59.94: what a television calls 60 */
    else
        pDecoder->m_TimePerField = 1000 * TIME_ONE / Mode.RefreshRate;

    pDecoder->m_FramesLeft = 0;
    pDecoder->m_Width = pFile->Width;
    pDecoder->m_Height = pFile->Height;
    pDecoder->m_TimeNew = NO_PICTURE;
    pDecoder->m_Shown = 1;
    pDecoder->m_TimeOld = 0;

    pDecoder->m_AudioStreamCount = AudioStreamCount;
    if (AudioStreamCount) {
        pDecoder->m_pAudioStreams = (XMVAUDIO_DESC *)(pDecoder + 1);
        pStream = pFile->AudioStreams;
        for (i = 0; i < AudioStreamCount; i++) {
            pDecoder->m_pAudioStreams[i].Format = pStream->Format;
            pDecoder->m_pAudioStreams[i].Channels = pStream->Channels;
            pDecoder->m_pAudioStreams[i].SamplesPerSecond = pStream->SamplesPerSecond;
            pDecoder->m_pAudioStreams[i].BitsPerSample = pStream->BitsPerSample;
            pDecoder->m_pAudioStreams[i].Speakers = pStream->Speakers;
            pStream++;
        }
    }

    pDecoder->m_FirstSkip = FILE_HEAD_BYTES + AudioStreamCount * FILE_STREAM_BYTES;
    pDecoder->m_Skip = pDecoder->m_FirstSkip;
    pDecoder->m_WidthY = BlocksPerRow * 16;
    pDecoder->m_BlocksPerRow = BlocksPerRow;
    pDecoder->m_HeightY = BlockRows * 16;
    pDecoder->m_WidthUV = pDecoder->m_WidthY / 2;
    pDecoder->m_BlockRows = BlockRows;
    pDecoder->m_HeightUV = pDecoder->m_HeightY / 2;
    pDecoder->m_FirstPacketSize = pFile->ThisPacketSize;
    pDecoder->m_NextPacketSize = pFile->ThisPacketSize;

    /* lay out the lists. BUG (original): the first one begins where m_pAudioStreams stands too, and the first key picture writes over the description
       of the first sound tracks. So a caller must read the descriptions and switch the tracks on before the first frame is decoded. The game does
       both right after opening the film. */
    pNext = (BYTE *)(pDecoder + 1);
    pDecoder->m_pPatterns = (PATTERN *)pNext;
    pNext += BlocksPerRow + 1;
    pDecoder->m_pEdgeAbove = pNext + 32;
    pDecoder->m_pEdgeLeft = pNext + 31;
    pNext += 64;
    pDecoder->m_pKinds = pNext;
    pNext += BlocksPerRow * 2;
    pNext = (BYTE *)(((DWORD)pNext + 15) & ~15);
    pDecoder->m_pRowAboveY = (int (*)[16])pNext;
    pNext += BlocksPerRow * 16 * 4;
    pDecoder->m_pRowAboveU = (int (*)[8])pNext;
    pNext += BlocksPerRow * 8 * 4;
    pNext = (BYTE *)(((DWORD)pNext + 15) & ~15);
    pDecoder->m_pRowAboveV = (int (*)[8])pNext;
    pNext += BlocksPerRow * 8 * 4;
    pDecoder->m_pSkipped = (DWORD *)pNext;
    pNext += SkippedBytes;
    pDecoder->m_pMotion = (MOTION *)pNext;
    pNext += (BlocksPerRow + 2) * sizeof(MOTION);
    pDecoder->m_FirstTrack = NO_TRACK;
    pDecoder->m_ppStreams = (struct IDirectSoundStream **)pNext;
    pNext += AudioStreamCount * 4;
    pDecoder->m_pTrackOn = (BOOL *)pNext;
    pNext += AudioStreamCount * 4;
    pDecoder->m_pTrackPlays = (BOOL *)pNext;
    pNext += AudioStreamCount * 4;
    pDecoder->m_pStatusFree = (DWORD *)pNext;
    pNext += AudioStreamCount * 4;
    pDecoder->m_pStatusPlaying = (DWORD *)pNext;
    pNext += AudioStreamCount * 4;
    pDecoder->m_pBytesFree = (DWORD *)pNext;
    pNext += AudioStreamCount * 4;
    pDecoder->m_pBytesPlaying = (DWORD *)pNext;

    for (i = 0; i < AudioStreamCount; i++) {
        pDecoder->m_pStatusFree[i] = 0;
        pDecoder->m_pStatusPlaying[i] = 0;
    }

    pDecoder->m_pFree = PACKET_STAND_IN;
    pDecoder->m_pPlaying = PACKET_STAND_IN;

    /* the two frames */
    pNext = pMemory;
    pDecoder->m_pOldY = pNext;
    pNext += pDecoder->m_WidthY * pDecoder->m_HeightY;
    pDecoder->m_pOldU = pNext;
    pNext += pDecoder->m_WidthUV * pDecoder->m_HeightUV;
    pDecoder->m_pOldV = pNext;
    pNext += pDecoder->m_WidthUV * pDecoder->m_HeightUV;
    pDecoder->m_pNewY = pNext;
    pNext += pDecoder->m_WidthY * pDecoder->m_HeightY;
    pDecoder->m_pNewU = pNext;
    pNext += pDecoder->m_WidthUV * pDecoder->m_HeightUV;
    pDecoder->m_pNewV = pNext;

    pDecoder->m_pMemory = pMemory;
    *ppDecoder = pDecoder;
    return 0;
}

/* Stops the sound, waits until no track plays any more, and gives everything back. The surfaces are the caller's. */
void __stdcall XMVDecoder_CloseDecoder(XMVDecoder *pDecoder)
{
    DWORD i, Status, Read;

    if (!pDecoder)
        return;

    /* stopping takes effect only later: DirectSoundDoWork carries it out */
    for (i = 0; i < pDecoder->m_AudioStreamCount; i++) {
        if (pDecoder->m_ppStreams[i])
            IDirectSoundStream_FlushEx(pDecoder->m_ppStreams[i], 0, DSSTREAMFLUSHEX_ASYNC);
    }
    for (i = 0; i < pDecoder->m_AudioStreamCount; i++) {
        if (pDecoder->m_ppStreams[i]) {
            pDecoder->m_ppStreams[i]->pMethods->GetStatus(pDecoder->m_ppStreams[i], &Status);
            if (Status & DSSTREAMSTATUS_PLAYING) {
                Sleep(1);
                DirectSoundDoWork();
                i--;                    /* look at the same track again */
            }
        }
    }
    for (i = 0; i < pDecoder->m_AudioStreamCount; i++) {
        if (pDecoder->m_ppStreams[i])
            pDecoder->m_ppStreams[i]->pMethods->Release(pDecoder->m_ppStreams[i]);
    }

    /* This is for a decoder that reads the film itself. Here m_File is 0 and not INVALID_HANDLE_VALUE, so both functions are called with the handle
       0; nobody looks at what they return */
    if (pDecoder->m_File != INVALID_HANDLE_VALUE) {
        GetOverlappedResult(pDecoder->m_File, pDecoder->m_Overlapped, &Read, 1);
        CloseHandle(pDecoder->m_File);
    }
    if (pDecoder->m_pFileBuffer)
        XMemFree(pDecoder->m_pFileBuffer, MEMORY_KIND | pDecoder->m_FileBufferPhysical << MEMORY_PHYSICAL_SHIFT);
    if (pDecoder->m_pMemory)
        XMemFree(pDecoder->m_pMemory, MEMORY_KIND);
}

void __stdcall XMVDecoder_GetVideoDescriptor(XMVDecoder *pDecoder, XMVVIDEO_DESC *pVideoDescriptor)
{
    pVideoDescriptor->Width = pDecoder->m_Width;
    pVideoDescriptor->Height = pDecoder->m_Height;
    pVideoDescriptor->AudioStreamCount = pDecoder->m_AudioStreamCount;
}

/* AudioStream: which track, from 0. Only right before the first frame is decoded (the BUG in XMVDecoder_CreateDecoderForPackets). */
void __stdcall XMVDecoder_GetAudioDescriptor(XMVDecoder *pDecoder, DWORD AudioStream, XMVAUDIO_DESC *pAudioDescriptor)
{
    pAudioDescriptor->Format = pDecoder->m_pAudioStreams[AudioStream].Format;
    pAudioDescriptor->Channels = pDecoder->m_pAudioStreams[AudioStream].Channels;
    pAudioDescriptor->SamplesPerSecond = pDecoder->m_pAudioStreams[AudioStream].SamplesPerSecond;
    pAudioDescriptor->BitsPerSample = pDecoder->m_pAudioStreams[AudioStream].BitsPerSample;
    pAudioDescriptor->Speakers = pDecoder->m_pAudioStreams[AudioStream].Speakers;
}

/* DirectSound calls this when it is done with a packet of sound (the callback of each stream). Time: where in the film the packet ends; 0 for all
   tracks but the first one that was switched on. Status 0: the packet was played to its end. The frames follow the sound: this measures how far the
   clock runs ahead of it. */
void __stdcall UpdateTimeElapsed(XMVDecoder *pDecoder, DWORD Time, DWORD Status)
{
    LONGLONG Now;

    if (!Status && Time) {
        QueryPerformanceCounter(&Now);
        pDecoder->m_TimeElapsed = (DWORD)((Now - pDecoder->m_StartTime) / g_TicksPerMillisecond) - Time;
    }
}

/* Which outputs (DSMIXBIN_...) the two channels of a track go to, at full volume, by XMVAUDIO_DESC.Speakers - 1. The third entry stands for no pair. */
const DSMIXBINVOLUMEPAIR g_FrontPairs[2] = { { DSMIXBIN_FRONT_LEFT, 0 }, { DSMIXBIN_FRONT_RIGHT, 0 } };
const DSMIXBINVOLUMEPAIR g_MiddlePairs[2] = { { DSMIXBIN_FRONT_CENTER, 0 }, { DSMIXBIN_LOW_FREQUENCY, 0 } };
const DSMIXBINVOLUMEPAIR g_BackPairs[2] = { { DSMIXBIN_BACK_LEFT, 0 }, { DSMIXBIN_BACK_RIGHT, 0 } };
const DSMIXBINS g_MixBins[4] = { { 2, g_FrontPairs }, { 2, g_MiddlePairs }, { 0, 0 }, { 2, g_BackPairs } };

/* Switches a sound track on: makes the DirectSound stream that plays it. Without this call a track is not heard. Flags and pMixBins go to the stream
   as they are; without pMixBins a track that is a pair of six speakers goes to its own two outputs. If the caller asks for nothing special (all three
   last parameters 0) and the track is the first pair of a sound for six speakers, the two tracks behind it are switched on with it. ppStream, if it
   is not 0, gets the stream, which the caller must release. Returns 0 or DirectSound's error. */
HRESULT __stdcall XMVDecoder_EnableAudioStream(XMVDecoder *pDecoder, DWORD AudioStream, DWORD Flags, const DSMIXBINS *pMixBins, struct IDirectSoundStream **ppStream)
{
    DSSTREAMDESC Desc;
    XBOXADPCMWAVEFORMAT Format;
    DWORD End;
    HRESULT hr;

    __assume(pDecoder != 0);            /* a promise to the compiler, as an ASSERT leaves it in a finished program. It makes no code, but the compiler
                                           counts it among the function's expressions, and by that count it decides which of two registers stands
                                           first in an address below. That the original had this very promise is our guess */

    if (!Flags && !pMixBins && !ppStream && pDecoder->m_pAudioStreams[AudioStream].Speakers == SPEAKERS_FRONT)
        End = AudioStream + 3;
    else
        End = AudioStream + 1;

    for (; AudioStream < End; AudioStream++) {
        if (pDecoder->m_ppStreams[AudioStream]) {
            pDecoder->m_ppStreams[AudioStream]->pMethods->Release(pDecoder->m_ppStreams[AudioStream]);
            pDecoder->m_ppStreams[AudioStream] = 0;
        }

        Desc.dwFlags = Flags;
        Desc.dwMaxAttachedPackets = 2;
        Desc.lpwfxFormat = &Format;
        Desc.lpfnCallback = UpdateTimeElapsed;
        Desc.lpvContext = pDecoder;
        if (!pMixBins && (pDecoder->m_pAudioStreams[AudioStream].Speakers & SPEAKERS_MASK))
            Desc.lpMixBins = &g_MixBins[pDecoder->m_pAudioStreams[AudioStream].Speakers - 1];
        else
            Desc.lpMixBins = pMixBins;

        Format.wFormatTag = (WORD)pDecoder->m_pAudioStreams[AudioStream].Format;
        Format.nChannels = (WORD)pDecoder->m_pAudioStreams[AudioStream].Channels;
        Format.nSamplesPerSec = pDecoder->m_pAudioStreams[AudioStream].SamplesPerSecond;
        Format.wBitsPerSample = (WORD)pDecoder->m_pAudioStreams[AudioStream].BitsPerSample;
        if (Format.wFormatTag == FORMAT_ADPCM) {
            Format.nBlockAlign = Format.nChannels * ADPCM_BLOCK_BYTES;
            Format.nAvgBytesPerSec = Format.nBlockAlign * Format.nSamplesPerSec / ADPCM_BLOCK_SAMPLES;
            Format.cbSize = sizeof(Format.wSamplesPerBlock);
            Format.wSamplesPerBlock = ADPCM_BLOCK_SAMPLES;
        } else {
            Format.nBlockAlign = Format.nChannels * Format.wBitsPerSample / 8;
            Format.nAvgBytesPerSec = Format.nBlockAlign * Format.nSamplesPerSec;
            Format.cbSize = 0;
        }

        hr = DirectSoundCreateStream(&Desc, &pDecoder->m_ppStreams[AudioStream]);
        if (hr < 0)
            return hr;
        pDecoder->m_pTrackOn[AudioStream] = 1;
        if (pDecoder->m_FirstTrack == NO_TRACK)
            pDecoder->m_FirstTrack = AudioStream;
    }

    if (ppStream) {
        *ppStream = pDecoder->m_ppStreams[AudioStream - 1];
        (*ppStream)->pMethods->AddRef(*ppStream);
    }
    return 0;
}

/* Does the next piece of work, without waiting for a frame's time: moves the packets on, decodes a frame if there is room for one, and puts a frame
   into the surface when its time has come. The caller calls it again and again.
   *pResult: XMV_NOFRAME nothing to show yet; XMV_NEWFRAME the surface has a new frame, and *pTime (pTime may be 0) says when it was due;
   XMV_ENDOFFILE the film is over. pSurface may be 0: then no frame is shown, and the frames are left out as their time passes. Returns 0, or the
   error of DirectSound or of the caller's own two functions; *pResult is then meaningless. */
HRESULT __stdcall XMVDecoder_GetNextFrame(XMVDecoder *pDecoder, struct D3DSurface *pSurface, DWORD *pResult, DWORD *pTime)
{
    DWORD DueField = 0xffffffff;        /* at which vertical blank of the film the frame is due */
    DWORD Time = 0;
    BOOL Start = 0;
    XMEDIAPACKET Packet;
    DWORD Size, Fields, i, Bytes;
    BYTE *pPacket;
    XMVPACKET_HEADER *pHeader;
    D3DFIELD_STATUS Status;
    struct IDirectSound *pSound;
    HRESULT hr;
    BYTE *pSwap;

    ZeroMemory(&Packet, sizeof(Packet));
    *pResult = XMV_WORKING;

    /* free to loaded: fetch a packet and give its sound to DirectSound */
    if (pDecoder->m_pFree && !pDecoder->m_pLoaded) {
        if (pDecoder->m_NextPacketSize == 0) {
            if (pDecoder->m_pPlaying && pDecoder->m_SoundPlayed) {
                *pResult = XMV_ENDOFFILE;
                return 0;
            }
        } else {
            hr = pDecoder->m_pGetPacket(pDecoder->m_Context, (void **)&pPacket, &Size);
            if (hr < 0)
                return hr;
            if (pPacket) {
                pDecoder->m_pLoaded = pPacket;
                pDecoder->m_pFree = 0;
                pDecoder->m_pStatusLoaded = pDecoder->m_pStatusFree;
                pDecoder->m_pStatusFree = 0;
                pDecoder->m_pBytesLoaded = pDecoder->m_pBytesFree;
                pDecoder->m_pBytesFree = 0;
                pDecoder->m_NextPacketOffset += Size;

                pPacket += pDecoder->m_Skip;            /* the head of the film, in the first packet */
                pDecoder->m_Skip = 0;
                pDecoder->m_NextPacketSize = *(DWORD *)pPacket;
                pPacket += 4;
                pHeader = (XMVPACKET_HEADER *)pPacket;
                pDecoder->m_pHeader = pHeader;
                pDecoder->m_TimeLoaded += pHeader->Duration;
                pPacket += 8 + pHeader->VideoBytes;     /* 8: VideoBytes counts from AudioBytes on */

                for (i = 0; i < pDecoder->m_AudioStreamCount; i++) {
                    if (pDecoder->m_pTrackOn[i]) {
                        if (!pDecoder->m_pTrackPlays[i]) {      /* the first sound: hold it back until all begin together (IDirectSound_SynchPlayback
                                                                   below) */
                            struct IDirectSoundStream *pStream = pDecoder->m_ppStreams[i];

                            hr = IDirectSoundStream_Pause(pStream, DSSTREAMPAUSE_SYNCHPLAYBACK);
                            if (hr < 0)
                                return hr;
                            Start = 1;
                        }
                        Packet.pvBuffer = pPacket;
                        Packet.dwMaxSize = pHeader->AudioBytes[i];
                        Packet.pdwCompletedSize = &pDecoder->m_pBytesLoaded[i];
                        Packet.pdwStatus = &pDecoder->m_pStatusLoaded[i];
                        if (i == pDecoder->m_FirstTrack)
                            Packet.pContext = (void *)pDecoder->m_TimeLoaded;
                        else
                            Packet.pContext = 0;
                        hr = pDecoder->m_ppStreams[i]->pMethods->Process(pDecoder->m_ppStreams[i], &Packet, 0);
                        if (hr < 0)
                            return hr;
                        pDecoder->m_pTrackPlays[i] = 1;
                    } else if (pDecoder->m_pTrackPlays[i]) {    /* never reached: nothing in this program switches a track off again */
                        hr = pDecoder->m_ppStreams[i]->pMethods->Discontinuity(pDecoder->m_ppStreams[i]);
                        if (hr < 0)
                            return hr;
                        pDecoder->m_pTrackPlays[i] = 0;
                    }
                    pPacket += (pHeader->AudioBytes[i] + 3) & ~3;
                }
            }
        }
    }

    /* loaded to decoding: begin with the frames of the packet */
    if (pDecoder->m_pLoaded && !pDecoder->m_pDecoding) {
        pDecoder->m_pDecoding = pDecoder->m_pLoaded;
        pDecoder->m_pLoaded = 0;
        pDecoder->m_pStatusDecoding = pDecoder->m_pStatusLoaded;
        pDecoder->m_pStatusLoaded = 0;
        pDecoder->m_pBytesDecoding = pDecoder->m_pBytesLoaded;
        pDecoder->m_pBytesLoaded = 0;
        pDecoder->m_LastPacket = pDecoder->m_NextPacketSize == 0 || pDecoder->m_Stop;
        if (pDecoder->m_LastPacket)
            pDecoder->m_TimeOfEnd = pDecoder->m_TimeLoaded;

        pPacket = (BYTE *)&pDecoder->m_pHeader->AudioBytes[pDecoder->m_AudioStreamCount];
        if (pDecoder->m_pHeader->HasSwitches) {
            pDecoder->m_HasFinerMotion = ((XMVSWITCHES *)pPacket)->FinerMotion;
            pDecoder->m_SmoothEdges = ((XMVSWITCHES *)pPacket)->SmoothEdges;
            pDecoder->m_HasHalfTransforms = ((XMVSWITCHES *)pPacket)->HalfTransforms;
            pDecoder->m_HasOtherKeyPictures = ((XMVSWITCHES *)pPacket)->OtherKeyPictures;
            pDecoder->m_HasMotionChoice = ((XMVSWITCHES *)pPacket)->MotionChoice;
            pDecoder->m_HasCodesPerBlock = ((XMVSWITCHES *)pPacket)->CodesPerBlock;
            pDecoder->m_Slices = ((XMVSWITCHES *)pPacket)->Slices;
            pPacket += 4;
        }
        pDecoder->Bits.pNext = (DWORD *)pPacket;
        pDecoder->m_FramesLeft = pDecoder->m_pHeader->FrameCount;
    }

    /* Decode until a frame waits for its time. There is room for two: the old one, which is shown or still to be shown (m_Shown), and the new one
       (m_TimeNew), which is made from it. Once the old one has been shown the two change places. */
    do {
        if (pDecoder->m_TimeNew == NO_PICTURE && pDecoder->m_FramesLeft) {
            XMVPICTURE_HEADER *pFrame = (XMVPICTURE_HEADER *)pDecoder->Bits.pNext;
            BYTE *pPicture;

            Bytes = pFrame->Words * 4 + 4;      /* how long the frame is behind its head; a frame need not be read to its end */
            pDecoder->m_TimeNew = pFrame->Later + pDecoder->m_TimeOld;
            pPicture = (BYTE *)(pFrame + 1);
            pDecoder->Bits.pNext = (DWORD *)pPicture;
            pDecoder->Bits.BitsLeft = 0;        /* begin with a new word */
            DecodePicture(pDecoder);
            pDecoder->Bits.pNext = (DWORD *)(pPicture + Bytes);
            pDecoder->m_FramesLeft--;
        }

        D3DDevice_GetDisplayFieldStatus(&Status);
        /* m_StartField is 0 before the film begins; Fields is not looked at then */
        Fields = Status.VBlankCount - pDecoder->m_StartField;
        if (pDecoder->m_TimeNew != NO_PICTURE) {
            if (!pDecoder->m_Shown && pDecoder->m_StartTime) {      /* the old frame was not shown yet, and the time of the new one has come too:
                                                                       leave the old one out */
                Time = pDecoder->m_TimeElapsed + pDecoder->m_TimeNew;
                DueField = (DWORD)(((LONGLONG)Time * TIME_ONE + TIME_ONE - 1) / pDecoder->m_TimePerField);     /* rounded up */
                if (DueField <= Fields)
                    pDecoder->m_Shown = 1;
            }
            if (pDecoder->m_Shown) {
                pSwap = pDecoder->m_pOldY;
                pDecoder->m_pOldY = pDecoder->m_pNewY;
                pDecoder->m_pNewY = pSwap;
                pSwap = pDecoder->m_pOldU;
                pDecoder->m_pOldU = pDecoder->m_pNewU;
                pDecoder->m_pNewU = pSwap;
                pSwap = pDecoder->m_pOldV;
                pDecoder->m_pOldV = pDecoder->m_pNewV;
                pDecoder->m_pNewV = pSwap;
                pDecoder->m_TimeOld = pDecoder->m_TimeNew;
                pDecoder->m_TimeNew = NO_PICTURE;
                pDecoder->m_Shown = 0;
            }
        }
        if (!pDecoder->m_Shown && pDecoder->m_StartTime) {
            Time = pDecoder->m_TimeOld + pDecoder->m_TimeElapsed;
            DueField = (DWORD)(((LONGLONG)Time * TIME_ONE + TIME_ONE - 1) / pDecoder->m_TimePerField);
            if (DueField <= Fields)
                break;
        }
    } while (pDecoder->m_TimeNew == NO_PICTURE && pDecoder->m_FramesLeft);

    /* The clock of the film starts when a frame is ready behind the first one, or the packet has no more. Not in an odd field: with an interlaced
       display a film begins with an even one */
    if (pDecoder->m_StartTime == 0 && pDecoder->m_pDecoding && (pDecoder->m_TimeNew != NO_PICTURE || !pDecoder->m_FramesLeft) && Status.Field != D3DFIELD_ODD) {
        QueryPerformanceCounter(&pDecoder->m_StartTime);
        pDecoder->m_StartField = Status.VBlankCount;
        Start = 1;
    }

    if (pDecoder->m_StartTime) {
        if (Start) {                    /* let all streams that were held back begin at the same time */
            hr = DirectSoundCreate(0, &pSound, 0);
            if (hr < 0)
                return hr;
            hr = IDirectSound_SynchPlayback(pSound);
            IDirectSound_Release(pSound);
            if (hr < 0)
                return hr;
        }
        if (!pDecoder->m_Shown && pSurface && pDecoder->m_Width && ((pDecoder->m_Flags & DECODER_SHOW_AT_ONCE) || DueField <= Fields)) {
            ShowPicture(pDecoder, pSurface);
            pDecoder->m_Shown = 1;
            if (pTime)
                *pTime = Time;
            *pResult = XMV_NEWFRAME;
        }
    }

    /* decoding to playing: all frames of the packet are decoded. It stays until its sound has been played */
    if (!pDecoder->m_FramesLeft && pDecoder->m_pDecoding && !pDecoder->m_pPlaying) {
        pDecoder->m_pPlaying = pDecoder->m_pDecoding;
        pDecoder->m_pDecoding = 0;
        pDecoder->m_pStatusPlaying = pDecoder->m_pStatusDecoding;
        pDecoder->m_pStatusDecoding = 0;
        pDecoder->m_pBytesPlaying = pDecoder->m_pBytesDecoding;
        pDecoder->m_pBytesDecoding = 0;
        pDecoder->m_SoundPlayed = 0;
        /* Nothing more will be decoded. The last frame usually still waits here for its time; now it gets the end of the film in place of it, and is
           shown only then */
        if (pDecoder->m_LastPacket)
            pDecoder->m_TimeNew = pDecoder->m_TimeOfEnd;
    }
    if (pDecoder->m_pPlaying) {
        if (!pDecoder->m_SoundPlayed) {
            DirectSoundDoWork();
            pDecoder->m_SoundPlayed = 1;
            for (i = 0; i < pDecoder->m_AudioStreamCount; i++) {
                if (pDecoder->m_pStatusPlaying[i] == XMEDIAPACKET_STATUS_PENDING) {
                    pDecoder->m_SoundPlayed = 0;
                    break;
                }
            }
        }

        /* playing to free: give it back to the caller and say which packet to read into its place */
        if (pDecoder->m_SoundPlayed && !pDecoder->m_pFree) {
            pDecoder->m_pFree = pDecoder->m_pPlaying;
            pDecoder->m_pPlaying = 0;
            pDecoder->m_pStatusFree = pDecoder->m_pStatusPlaying;
            pDecoder->m_pStatusPlaying = 0;
            pDecoder->m_pBytesFree = pDecoder->m_pBytesPlaying;
            pDecoder->m_pBytesPlaying = 0;

            if (pDecoder->m_NextPacketSize == 0 || pDecoder->m_Stop) {
                if ((pDecoder->m_Flags & DECODER_LOOP) && !pDecoder->m_StopLooping && !pDecoder->m_Stop) {
                    pDecoder->m_NextPacketSize = pDecoder->m_FirstPacketSize;
                    pDecoder->m_NextPacketOffset = 0;
                    pDecoder->m_Skip = pDecoder->m_FirstSkip;
                } else {
                    pDecoder->m_NextPacketSize = 0;
                    for (i = 0; i < pDecoder->m_AudioStreamCount; i++) {
                        if (pDecoder->m_pTrackOn[i]) {
                            hr = pDecoder->m_ppStreams[i]->pMethods->Discontinuity(pDecoder->m_ppStreams[i]);
                            if (hr < 0)
                                return hr;
                        }
                    }
                }
            }
            if (pDecoder->m_BeginAgain) {
                pDecoder->m_BeginAgain = 0;
                pDecoder->m_NextPacketSize = pDecoder->m_FirstPacketSize;
                pDecoder->m_NextPacketOffset = 0;
                pDecoder->m_Skip = pDecoder->m_FirstSkip;
            }
            hr = pDecoder->m_pReleasePacket(pDecoder->m_Context, pDecoder->m_NextPacketOffset, pDecoder->m_NextPacketSize);
            if (hr < 0)
                return hr;
        }
    }

    if (*pResult == XMV_WORKING)
        *pResult = XMV_NOFRAME;
    return 0;
}
