/* DirectSound, globals.cpp: the library's ready-made values and its variables that are known everywhere. No code.
   Names and order of the constants: the reference (Jet2Decomp, DSound/globals.c, version 4134). Each is a piece of its own (selectany), so the linker
   keeps only what is used, and the compiler writes them last one first. */
#include "segments.h"
#include "dsapi.h"

#define DSGLOBAL extern "C" const __declspec(selectany)

/* Where the sound of a voice goes when the program does not say it, by the number of its channels (CDirectSoundVoiceSettings::SetMixBins). "Required"
   are the outputs of the voices in space that the chip itself is told (CMcpxCore::InitializeVoiceProcessor); the default adds the reverb to them. */
DSGLOBAL DSMIXBINVOLUMEPAIR DirectSoundDefaultMixBinVolumePairs_Stereo[] = { { DSMIXBIN_FRONT_LEFT, 0 }, { DSMIXBIN_FRONT_RIGHT, 0 } };
DSGLOBAL DSMIXBINVOLUMEPAIR DirectSoundDefaultMixBinVolumePairs_4Channel[] = { { DSMIXBIN_FRONT_LEFT, 0 }, { DSMIXBIN_FRONT_RIGHT, 0 }, { DSMIXBIN_BACK_LEFT, 0 }, { DSMIXBIN_BACK_RIGHT, 0 } };
DSGLOBAL DSMIXBINVOLUMEPAIR DirectSoundDefaultMixBinVolumePairs_6Channel[] = {
    { DSMIXBIN_FRONT_LEFT, 0 }, { DSMIXBIN_FRONT_RIGHT, 0 }, { DSMIXBIN_FRONT_CENTER, 0 }, { DSMIXBIN_LOW_FREQUENCY, 0 }, { DSMIXBIN_BACK_LEFT, 0 }, { DSMIXBIN_BACK_RIGHT, 0 }
};
DSGLOBAL DSMIXBINVOLUMEPAIR DirectSoundRequiredMixBinVolumePairs_3D[] = {
    { DSMIXBIN_3D_FRONT_LEFT, 0 }, { DSMIXBIN_3D_BACK_LEFT, 0 }, { DSMIXBIN_3D_FRONT_RIGHT, 0 }, { DSMIXBIN_3D_BACK_RIGHT, 0 }
};
DSGLOBAL DSMIXBINVOLUMEPAIR DirectSoundDefaultMixBinVolumePairs_3D[] = {
    { DSMIXBIN_3D_FRONT_LEFT, 0 }, { DSMIXBIN_3D_BACK_LEFT, 0 }, { DSMIXBIN_3D_FRONT_RIGHT, 0 }, { DSMIXBIN_3D_BACK_RIGHT, 0 }, { DSMIXBIN_I3DL2, 0 }
};

DSGLOBAL DSMIXBINS DirectSoundDefaultMixBins_Stereo = { 2, DirectSoundDefaultMixBinVolumePairs_Stereo };
DSGLOBAL DSMIXBINS DirectSoundDefaultMixBins_4Channel = { 4, DirectSoundDefaultMixBinVolumePairs_4Channel };
DSGLOBAL DSMIXBINS DirectSoundDefaultMixBins_6Channel = { 6, DirectSoundDefaultMixBinVolumePairs_6Channel };
DSGLOBAL DSMIXBINS DirectSoundRequiredMixBins_3D = { 4, DirectSoundRequiredMixBinVolumePairs_3D };
DSGLOBAL DSMIXBINS DirectSoundDefaultMixBins_3D = { 5, DirectSoundDefaultMixBinVolumePairs_3D };

/* a voice in space before the program has set anything: at the origin, heard all round, as loud as it is within one meter. The order of the values:
   dsound.h */
DSGLOBAL DS3DBUFFER DirectSoundDefault3DBuffer = {
    sizeof(DS3DBUFFER),
    {
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        360,
        360,
        { 0.0f, 0.0f, 1.0f },
        DSBVOLUME_MAX,
        1.0f,
        1e+09f,
        DS3DMODE_NORMAL,
        1.0f,
        1.0f,
        1.0f
    }
};

/* The room effect of such a voice: none. Nothing in this program changes it. */
DSGLOBAL DSI3DL2BUFFER DirectSoundDefaultI3DL2Buffer = { 0, 0, 0, 0, 0.0f, { 0, 0.0f }, { 0, 0.25f } };

/* the listener: at the origin, looks along z, y is up */
DSGLOBAL DS3DLISTENER DirectSoundDefault3DListener = {
    sizeof(DS3DLISTENER),
    {
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 0.0f },
        { 0.0f, 0.0f, 1.0f },
        { 0.0f, 1.0f, 0.0f },
        1.0f,
        1.0f,
        1.0f
    }
};

/* the room before the program chooses one */
DSGLOBAL DSI3DL2LISTENER DirectSoundI3DL2ListenerPreset_Default = { -1000, -100, 0.0f, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100.0f, 100.0f, 5000.0f };

// Four numbers that no function of the program reads. The section .XTLID of the program (the kit's own number and the address of each public name
// that was linked) has three of them, with 0xb0034, 0xb0033 and 0xb0035. These numbers follow the alphabet, and there they stand between
// DirectSoundUseFullHRTF (0xb002f) and IDirectSound_CommitDeferredSettings (0xb0037): so the three names begin with a letter from D to I. That fits
// the two names that the debugging version of the library is known for: what it reports, and at what it stops. The names are from memory and not
// proved; the last two are ours.
extern "C" {
DWORD g_dwDirectSoundDebugLevel = 3;                    // 0x1ce0b4
DWORD g_dwDirectSoundDebugBreakLevel = 2;               // 0x1ce0b8
DWORD g_dwUnread1ce0bc = 9;                             // not in .XTLID
DWORD g_dwUnread1ce0c0 = 0;                             // in .XTLID
}
extern "C" DIRECTSOUNDUSAGE g_DirectSoundUsage = { 0 };
DWORD g_dwDirectSoundSpeakerConfig = 0;
DWORD g_dwDirectSoundOverrideSpeakerConfig = 0xffffffff;
BOOL g_fDirectSoundInFinalRelease = FALSE;
BOOL g_fUnused_1ce0f4 = FALSE;                          // ours; no instruction of the program leads to it
BOOL g_fInitializeI3dl2Data = FALSE;                    // ours. Nothing in the program sets it
// Ready from the start, so nobody has to set it up: free, an empty list of waiters, no owner.
RTL_CRITICAL_SECTION g_DirectSoundCriticalSection = {
    { 1, 0, 4, 0, 0, { &g_DirectSoundCriticalSection.Event.WaitListHead, &g_DirectSoundCriticalSection.Event.WaitListHead } },
    -1,
    0,
    0
};
