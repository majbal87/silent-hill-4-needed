/* The film decoder's own types, constants and functions. It plays the .xmv files of the game: the caller hands over the file packet by packet, the
   decoder gives the sound to DirectSound, decodes the frames and writes each into a surface when its time has come. All names here are ours, but for
   those of the functions with XMVDecoder_ in front.

   The video is of the family of Windows Media Video 8: the six switches of XMVSWITCHES, the way run and level are coded and the filters fit what is
   publicly known of that format (open decoders call it WMV2). That is general knowledge, but it was tried: ffmpeg takes the films of the game for WMV2
   and gives good pictures (four films tried). So a port can use such a decoder in place of this library.

   Words used in the names and comments of this folder, and what books on video call them:
     block           a macroblock: 16 by 16 pixels, made of six squares
     square          a block of 8 by 8 pixels, the unit of the transform. Four are luma (Y), one each is U and V, which have half the resolution in
                     both directions
     number          a transform coefficient (DCT), quantised in the film. The first number is the DC coefficient, a level is a number's size, a run
                     counts the zeros before it
     key picture     an intra frame (I-frame): stands for itself
     moved picture   a predicted frame (P-frame): made from the frame before by moving squares and adding differences
     pattern         the coded block pattern: which squares of a block have numbers
     smoothing       the deblocking filter

   The way of a frame: XMVDecoder_GetNextFrame (decoder.c), DecodePicture (blocks.c), then DecodeKeyPicture, DecodeMovedPicture or
   DecodeOtherKeyPicture (otherkey.c), and ShowPicture (convert.c). The 14 films on the American disc set the switches FinerMotion,
   HalfTransforms, MotionChoice and CodesPerBlock and have one slice (looked up in every packet). None sets SmoothEdges or OtherKeyPictures, so
   smooth.c and otherkey.c never run in this game. */
#pragma once
#include "bits.h"

/* A set of codes for the numbers of a square. Each code stands for three things: how many zeros come first (run), the number behind them without its
   sign (level), and whether it is the last one. */
typedef struct {
    const WORD *pCodes;             /* the decode table, for ReadCode (bits.c) */
    DWORD Escape;                   /* this code says that run and level are written in another way */
    DWORD FirstLast;                /* the codes from this one on stand for a last number */
    const BYTE *pRun;               /* run of each code */
    const BYTE *pMaxRun;            /* by level: the longest run that has a code; numbers that are not the last */
    const BYTE *pMaxRunLast;        /* the same for the last number */
    const signed char *pLevel;      /* level of each code */
    const BYTE *pMaxLevel;          /* by run: the greatest level that has a code */
    const BYTE *pMaxLevelLast;
} RUNLEVELCODES;                    /* 0x24 bytes */

/* Which of a block's six squares have numbers of their own: the four of the luma (left above, right above, left below, right below) and the two
   chroma planes. */
typedef union {
    BYTE All;
    struct { BYTE V : 1, U : 1, Y3 : 1, Y2 : 1, Y1 : 1, Y0 : 1; } Has;
} PATTERN;

typedef struct { signed char X, Y; } MOTION;        /* where a square is taken from in the frame before, seen from its own place, in half pixels */

/* XMVAUDIO_DESC.Speakers and XMVFILE_STREAM.Speakers */
#define SPEAKERS_FRONT 1
#define SPEAKERS_MIDDLE 2               /* centre and low frequencies */
#define SPEAKERS_BACK 4
#define SPEAKERS_MASK 7

/* What a sound track is like, 0x14 bytes. */
typedef struct {
    DWORD Format;                       /* 1: PCM; FORMAT_ADPCM (0x69): the Xbox's ADPCM */
    DWORD Channels;
    DWORD SamplesPerSecond;
    DWORD BitsPerSample;
    DWORD Speakers;                     /* SPEAKERS_...: this track is one pair of a sound for six speakers. 0: a sound of its own */
} XMVAUDIO_DESC;

typedef struct { DWORD Width, Height, NotFilledIn, AudioStreamCount; } XMVVIDEO_DESC;     /* what the frames are like, 0x10 bytes; the decoder never
                                                                                             writes the third number */

/* The head of a film: the first bytes of the file. The library reads only some of it; the other names come from the game, which reads MaxPacketSize,
   and from the 14 films on the disc, where they fit. */
typedef struct { WORD Format, Channels; DWORD SamplesPerSecond; WORD BitsPerSample, Speakers; } XMVFILE_STREAM;
typedef struct {
    DWORD NextPacketSize;               /* +00: the size of the second packet; not read here; the first packet says it again behind this head */
    DWORD ThisPacketSize;               /* +04: the size of the first packet, this head included */
    DWORD MaxPacketSize;                /* +08: the size of the largest packet */
    DWORD Magic;                        /* +0c: the letters xobX */
    DWORD Version;                      /* +10: 4 in all films of the game */
    DWORD Width;                        /* +14 */
    DWORD Height;                       /* +18 */
    DWORD Duration;                     /* +1c: of the whole film, in milliseconds (in five of the 14 films a little more than its packets have
                                           together); not read here */
    WORD AudioStreamCount;              /* +20 */
    WORD unknown_22;                    /* +22: 0 in all films of the game */
    XMVFILE_STREAM AudioStreams[1];       /* +24: one for each sound track */
} XMVFILE_HEADER;

/* The head of a packet. Four bytes that say the size of the next packet stand in front of it (0: there is none), and in front of those, in the first
   packet only, the head of the film. Behind it come the frames, and then the sound of each track, filled up to a multiple of 4 bytes. */
typedef struct {
    DWORD VideoBytes : 23;              /* the size of the video, counted from AudioBytes on */
    DWORD FrameCount : 8;
    DWORD HasSwitches : 1;              /* an XMVSWITCHES stands behind AudioBytes, in front of the first frame */
    DWORD Duration;                     /* in milliseconds */
    DWORD AudioBytes[1];                /* one for each sound track */
} XMVPACKET_HEADER;

/* What the coder of this film made use of. Each is kept in the decoder, where it is explained (m_HasFinerMotion and the next ones). */
typedef struct {
    DWORD FinerMotion : 1, SmoothEdges : 1, HalfTransforms : 1, OtherKeyPictures : 1, MotionChoice : 1, CodesPerBlock : 1, Slices : 3;
} XMVSWITCHES;

/* The first word of a frame. */
typedef struct {
    DWORD Words : 17;                   /* how many words (4 bytes each) of the frame follow, less one */
    DWORD Later : 15;                   /* it is shown so many milliseconds later than the frame before it */
} XMVPICTURE_HEADER;

/* The caller reads the film and hands it over packet by packet.
   XMVGETPACKET: gives the next packet and its size, or 0 as its address if it has not been read yet.
   XMVRELEASEPACKET: the decoder does not need the oldest packet any more; the caller can read the packet at NextOffset into its place. NextSize 0:
   there is none. */
typedef long (__stdcall *XMVGETPACKET)(DWORD Context, void **ppPacket, DWORD *pSize);
typedef long (__stdcall *XMVRELEASEPACKET)(DWORD Context, LONGLONG NextOffset, DWORD NextSize);

struct IDirectSoundStream;

/* The decoder. A packet is in one of four states: loaded, being decoded (m_pDecoding), waiting until its sound has been played (m_pPlaying), free.
   Each state holds at most one packet, and a packet goes on when the next state is empty. For each state stand here the packet's address and two
   lists with an entry for each sound track, which DirectSound writes: the status of the packet's sound (XMEDIAPACKET_STATUS_PENDING until it has been
   played) and how many bytes of it were played. The lists move from state to state with the packet.
   Two packets are under way at a time. At the beginning a stand-in (the address 1) lies in the states playing and free, so that the first calls load
   the first packet and then ask the caller for the second one. */
typedef struct {
    BITSTREAM Bits;                     /* +00: where the video is being read */
    void *m_pMemory;                    /* +0c: all memory of the decoder: first the two frames, then this structure, then the lists below */
    void *m_pFileBuffer;                /* +10: this one, the next, m_File and m_Overlapped serve a decoder that reads the film itself; this program
                                           has none, so they stay 0 */
    DWORD m_FileBufferPhysical;         /* +14: 1: m_pFileBuffer is physical memory (the highest bit of what XMemFree gets) */
    DWORD m_Flags;                      /* +18: DECODER_... The game passes 4, which nothing in this library reads */
    XMVGETPACKET m_pGetPacket;          /* +1c */
    XMVRELEASEPACKET m_pReleasePacket;  /* +20 */
    DWORD m_Context;                    /* +24: the caller's own number for these two */
    DWORD m_FirstSkip;                  /* +28: how many bytes of the first packet are the head of the film */
    DWORD m_FirstPacketSize;            /* +2c */
    DWORD m_Skip;                       /* +30: the same for the packet that comes next: 0 but for the first one */
    BOOL m_BeginAgain;                  /* +34: go on with the first packet after those that are under way. Nothing in this program sets it */
    DWORD unknown_38;
    DWORD m_FramesLeft;                 /* +3c: frames of this packet that were not decoded yet */
    DWORD m_Width;                      /* +40 */
    DWORD m_Height;                     /* +44 */
    DWORD m_AudioStreamCount;           /* +48 */
    XMVAUDIO_DESC *m_pAudioStreams;     /* +4c */
    DWORD m_NextPacketSize;             /* +50: 0: there is none */
    LONGLONG m_NextPacketOffset;        /* +58: its place in the file: behind the packet that was loaded last */
    void *m_pLoaded;                    /* +60 */
    void *m_pDecoding;                  /* +64 */
    void *m_pPlaying;                   /* +68 */
    void *m_pFree;                      /* +6c */
    XMVPACKET_HEADER *m_pHeader;        /* +70: of the packet that was loaded last */
    BOOL m_SoundPlayed;                 /* +74: all sound of m_pPlaying has been played */
    BYTE m_Stop;                        /* +78: end the film with the packet that is there. Nothing in this program sets it, nor the next one */
    BYTE m_StopLooping;                 /* +79: play to the end, but do not begin again */
    void *m_File;                       /* +7c */
    DWORD unknown_80[3];
    DWORD m_Overlapped[5];              /* +8c */
    /* six switches that the film gives once at its beginning */
    BYTE m_HasFinerMotion;              /* +a0: a frame can say that its motion uses the better filter, with quarter pixels (MoveSquareFine) */
    BYTE m_SmoothEdges;                 /* +a1: the edges between squares are smoothed after decoding. Motion works on the smoothed frame */
    BYTE m_HasHalfTransforms;           /* +a2: a square can be written as two halves (8 by 4 or 4 by 8) */
    BYTE m_HasOtherKeyPictures;         /* +a3: a frame that stands for itself can be written in a second way */
    BYTE m_HasMotionChoice;             /* +a4: where the motion of the neighbours differs, a bit says which one is taken */
    BYTE m_HasCodesPerBlock;            /* +a5: each block can choose its set of codes */
    BYTE unknown_a6[2];
    DWORD m_Slices;                     /* +a8: into how many slices the frame is divided: the first row of each does not look at the motion above it */
    BOOL m_LastPacket;                  /* +ac: the packet being decoded is the last one */
    LONGLONG m_StartTime;               /* +b0: the clock when the film began; 0: not yet */
    DWORD m_StartField;                 /* +b8: the display's count of vertical blanks at that time */
    DWORD m_TimePerField;               /* +bc: the time from one vertical blank to the next, in milliseconds times 65536 */
    DWORD m_TimeLoaded;                 /* +c0: where in the film the last loaded packet ends, in milliseconds like all times below */
    DWORD m_TimeOfEnd;                  /* +c4: where the film ends; set with the last packet */
    DWORD m_TimeElapsed;                /* +c8: how far the clock runs ahead of the sound (UpdateTimeElapsed); each frame is shown later by this */
    DWORD m_WidthY, m_HeightY, m_WidthUV, m_HeightUV;   /* +cc: of the stored frames, in pixels: rounded up to whole blocks */
    DWORD m_BlocksPerRow;               /* +dc: a block is 16 by 16 pixels */
    DWORD m_BlockRows;                  /* +e0 */
    DWORD m_TimeOld;                    /* +e4: when the frame before is to be shown */
    BOOL m_Shown;                       /* +e8: it has been shown */
    BYTE *m_pOldY, *m_pOldU, *m_pOldV;  /* +ec: the frame before, the one that is shown: luma and two chroma planes */
    DWORD m_TimeNew;                    /* +f8: when the new frame is to be shown; NO_PICTURE: there is none, the next one can be decoded */
    BYTE *m_pNewY, *m_pNewU, *m_pNewV;  /* +fc: the frame that is being made */
    int (*m_pRowAboveY)[16];            /* +108: the first numbers of the squares in the row above, 8 for each square, two squares for a block */
    int (*m_pRowAboveU)[8];             /* +10c */
    int (*m_pRowAboveV)[8];             /* +110 */
    DWORD m_RoundDown;                  /* +114: how motion rounds halves; turns over with each moved picture, so that the errors do not add up. A key
                                           picture sets it to 0 */
    PATTERN *m_pPatterns;               /* +118: the patterns of the row above, one more on the left; key pictures only */
    BYTE *m_pEdgeAbove;                 /* +11c: for DecodeOtherSquare: the pixels above a square: 16 of the line above it, then 16 of the line above
                                           that */
    BYTE *m_pEdgeLeft;                  /* +120: the pixels on its left, from below upwards; it points to the pixel at the corner, behind 31 others */
    BYTE *m_pKinds;                     /* +124: for DecodeOtherSquare: for each luma square of two rows, how it was made and how many numbers it had */
    DWORD *m_pSkipped;                  /* +128: one bit for each block: nothing changed there */
    MOTION *m_pMotion;                  /* +12c: the motion of the row above, one more at each end */
    DWORD m_FirstTrack;                 /* +130: the first sound track that was switched on; its packets carry the time. NO_TRACK: none */
    struct IDirectSoundStream **m_ppStreams;    /* +134: for each sound track: what plays it */
    BOOL *m_pTrackOn;                   /* +138: XMVDecoder_EnableAudioStream was called for it */
    BOOL *m_pTrackPlays;                /* +13c: it has been given sound */
    DWORD *m_pStatusLoaded, *m_pStatusDecoding, *m_pStatusPlaying, *m_pStatusFree;      /* +140 */
    DWORD *m_pBytesLoaded, *m_pBytesDecoding, *m_pBytesPlaying, *m_pBytesFree;          /* +150 */
} XMVDecoder;                           /* 0x160 bytes */

/* m_Flags */
#define DECODER_SHOW_AT_ONCE 1          /* show each frame as soon as it is decoded, without waiting for its time */
#define DECODER_LOOP 2                  /* begin again at the end */

/* memory.c */
void __fastcall ZeroMemory(void *pWhere, DWORD Bytes);
void __fastcall Zero32(void *pWhere);
void __fastcall Zero64(void *pWhere);
void __fastcall Zero128(void *pWhere);
void __fastcall Zero256(void *pWhere);          /* pWhere on a 16-byte boundary */

/* convert.c */
void __stdcall ConvertToYUY2(DWORD BlocksPerRow, DWORD BlockRows, const BYTE *pY, const BYTE *pU, const BYTE *pV, DWORD Width, DWORD Height, BYTE *pPoints, int PitchPoints);

/* blocks.c */
void __stdcall CopyBlock(const BYTE *pOldY, const BYTE *pOldU, const BYTE *pOldV, BYTE *pNewY, BYTE *pNewU, BYTE *pNewV, DWORD PitchY, DWORD PitchUV);
void __stdcall CopyOverEdge(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int Outside, int Side, int Lines);

/* the inverse transforms: transform_mmx.c the first two, transform.c the others. A square is stored in the order that each one says at its text */
void __stdcall TransformKeySquare(BYTE *pNew, int Pitch, int *pSquare);
void __stdcall Transform8x8(short *pOut, short *pIn, DWORD Lines);
void __stdcall Transform8x4(short *pOut, short *pIn, DWORD Half);
void __stdcall Transform4x8(short *pOut, short *pIn, DWORD Half);

/* motion_mmx.c, and smooth.c (the last one) */
void __stdcall MoveSquare(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY);
void __stdcall MoveSquareRounded(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY);
void __stdcall MoveSquareFine(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY, int Quarter);
void __stdcall MoveSquareAdd(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY, short *pDifference);
void __stdcall MoveSquareRoundedAdd(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY, short *pDifference);
void __stdcall MoveSquareFineAdd(const BYTE *pSource, int PitchSource, BYTE *pDestination, int PitchDestination, int HalfX, int HalfY, int Quarter, short *pDifference);
void __stdcall SmoothEdges(BYTE *pY, BYTE *pU, BYTE *pV, DWORD Quant, int BlocksPerRow, int BlockRows);

/* otherkey.c */
void __stdcall DecodeOtherKeyPicture(XMVDecoder *pDecoder, DWORD Quant);

/* blocks.c, convert.c */
struct D3DSurface;
void __stdcall DecodePicture(XMVDecoder *pDecoder);
void __stdcall ShowPicture(XMVDecoder *pDecoder, struct D3DSurface *pSurface);

/* What XMVDecoder_GetNextFrame gives as its result. */
#define XMV_NOFRAME 0
#define XMV_NEWFRAME 1
#define XMV_ENDOFFILE 2
#define XMV_WORKING 3                   /* only inside XMVDecoder_GetNextFrame; the caller never sees it */
