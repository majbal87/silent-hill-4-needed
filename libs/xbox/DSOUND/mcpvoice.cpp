/* DirectSound, mcpvoice.cpp: a voice on the sound chip, 0x1b6de3 to 0x1b84b5. One voice has one hardware voice for each two channels.
   The life of a voice: ActivateVoice takes hardware voices and loads their registers; VoiceOn puts them into one of the chip's three lists, and from
   then on they are heard. VoiceOff asks the chip to stop. That takes a while: MCPX_VOICE_OFF_PENDING is set until the chip has reported
   (CMcpxAPU::ServiceVoiceOff, RemoveActiveVoice), or until half a second is over (CheckVoiceOff). DeactivateVoice gives the hardware voices back.
   PauseVoice leaves the voice in its list and only holds it still.
   The Convert... functions turn settings into register values; SetVolume, SetPitch, SetMixBins and SetFilter write them if the voice is active, else
   ActivateVoice does it later.
   The parts about voices that play into other voices (m_pMixinBuffer, DSBCAPS_MIXIN) are never reached here: nothing in this program connects two
   voices.
   ConvertVolumeValues is the text of the reference (an older version); everything else is written from the program's bytes. Names of the functions
   are ours, but for those that come from an open set of byte patterns (libs/README.md, "Names": SetFilter, SetMixBins, SetVolume, SetPitch). */
#include "segments.h"
#include "dsapi.h"
#include "mcpx.h"

using namespace DirectSound;

#define VOICE_IS(flags) ((m_dwStatus & (flags)) == (flags))
#define VOICE_OFF_TIMEOUT 5000000                       /* half a second, in units of 100 nanoseconds */
#define NV_VOICE_VOLUME_DB_SHIFT 6                      /* the chip has 64 steps for a decibel */
#define HRIR_REGISTERS 15                               /* registers with two samples for each ear; the 31st sample shares a register with the delay */
#define HRIR_DELAY 31                                   /* where the delay stands in a filter, behind its 31 samples */

extern const DWORD g_dwFirst2dVoice = 64;               // nothing in this file reads it: the first 64 hardware voices are the ones for sounds in space

/* the registers that hold a list's first voice, the one the chip works on and the next one */
static const struct { DWORD dwTop, dwCurrent, dwNext; } g_aVoiceListRegisters[3] = {
    { NV_PAPU_TVL2D, NV_PAPU_CVL2D, NV_PAPU_NVL2D },
    { NV_PAPU_TVL3D, NV_PAPU_CVL3D, NV_PAPU_NVL3D },
    { NV_PAPU_TVLMP, NV_PAPU_CVLMP, NV_PAPU_NVLMP }
};

/* the filter of a voice that is not in space, the same for both ears: 31 samples and a delay, bit 7 of a sample is the minus (hrtffilters.cpp) */
static const BYTE g_abFlatHrtfFilter[32] = {
    0x00, 0x55, 0x55, 0x9f, 0x22, 0x41, 0x06, 0xa4, 0x11, 0x27, 0xaa, 0xb2, 0x2d, 0x2d, 0x09, 0x0d,
    0x92, 0x96, 0x13, 0x0b, 0x9b, 0x81, 0x0d, 0x91, 0x07, 0x16, 0x05, 0x05, 0x06, 0x06, 0x02, 0x00
};

// how often StopIdleVoice had to end a voice by hand; nothing in the program reads it
DWORD g_dwIdleVoicesStopped;

// Takes the notifiers from number dwFirst on, in the memory that the chip writes.
void CMcpxNotifier::Initialize(DWORD dwFirst, DWORD dwCount)
{
    m_paNotifiers = (MCPX_NOTIFIER *)CMcpxCore::m_aMemory[MCPX_MEMORY_NOTIFIERS].VirtualAddress + dwFirst;
    m_dwCount = dwCount;
    Reset();
}

// The four notifiers of a hardware voice.
void CMcpxNotifier::Initialize(WORD hVoice)
{
    Initialize(hVoice * MCPX_NOTIFIERS_PER_VOICE + MCPX_FIRST_VOICE_NOTIFIER, MCPX_NOTIFIERS_PER_VOICE);
}

// Marks all as not written yet.
void CMcpxNotifier::Reset(void)
{
    DWORD i;

    for(i = 0; i < m_dwCount; i++) {
        m_paNotifiers[i].bStatus = MCPX_NOTIFIER_STATUS_IN_PROGRESS;
    }
}

CMcpxVoiceClient::CMcpxVoiceClient(CMcpxAPU *pMcpxApu, CDirectSoundVoiceSettings *pSettings)
{
    DWORD i;

    m_pMcpxApu = ADDREF(pMcpxApu);
    m_pSettings = ADDREF(pSettings);
    InitializeListHead(&m_leActiveVoice);
    InitializeListHead(&m_leIdleVoice);
    InitializeListHead(&m_leSource);
    InitializeListHead(&m_lstSources);
    m_bVoiceList = MCPX_VOICE_LIST_NONE;
    for(i = 0; i < 3; i++) {
        m_ahVoices[i] = MCPX_HW_INVALID_VOICE;
    }
}

CMcpxVoiceClient::~CMcpxVoiceClient(void)
{
    DisconnectVoice();
    RELEASE(m_pSettings);
    RELEASE(m_pMcpxApu);
}

// Sets what follows from the kind of the voice and never changes, then the format.
HRESULT CMcpxVoiceClient::Initialize(BOOL fStream)
{
    HRESULT hr = DS_OK;

    if(fStream) {
        m_dwCfgFmt |= NV_VOICE_CFG_FMT_DATA_TYPE_STREAM;
    }
    if(m_pSettings->m_dwFlags & DSBCAPS_MIXIN) {
        // plays the output DSMIXBIN_SUBMIX, into which its sources play, and clears it for the next frame
        m_dwCfgFmt |= NV_VOICE_CFG_FMT_CLEAR_MIX | NV_VOICE_CFG_FMT_MULTIPASS | MCPX_MAKE_REG_VALUE(DSMIXBIN_SUBMIX, NV_VOICE_CFG_FMT_SAMPLES_PER_BLOCK);
    }
    if(fStream) {
        m_dwCfgMisc |= 0x00800000;                      // what this bit does is not known
    }
    if(!(m_pSettings->m_dwFlags & (DSBCAPS_SUBMIXMASK | DSBCAPS_FXIN2))) {
        m_dwCfgFmt |= 0x0000e000;                       // nor these three; all plain voices have them, voices that play an output do not
    }
    if(m_pSettings->m_dwFlags & DSBCAPS_MIXIN) {
        m_bVoiceCount = 1;
    } else {
        hr = SetFormat();
    }
    return hr;
}

// Takes over the format of the settings. An active voice can change it only if it needs as many hardware voices as before, else DSERR_INVALIDCALL;
// the buffer and the stream deactivate it first if need be. Sizes other than 8, 16, 24 and 32 bits leave the old size in place.
HRESULT CMcpxVoiceClient::SetFormat(void)
{
    HRESULT hr = DS_OK;
    BYTE bVoiceCount;
    DWORD i;
    AutoIrql();

    bVoiceCount = ((m_pSettings->m_fmt.nChannels - 1) >> 1) + 1;        // one for two channels, rounded up

    if(bVoiceCount != m_bVoiceCount) {
        if(m_dwStatus & MCPX_VOICE_ACTIVE) {
            hr = DSERR_INVALIDCALL;
        } else {
            m_bVoiceCount = bVoiceCount;
        }
    }

    if(SUCCEEDED(hr)) {
        switch(m_pSettings->m_fmt.wFormatTag) {
        case WAVE_FORMAT_PCM:
            switch(m_pSettings->m_fmt.wBitsPerSample) {
            case 8:
                MCPX_SET_REG_FIELD(m_dwCfgFmt, NV_VOICE_CFG_FMT_SIZE_U8, NV_VOICE_CFG_FMT_SIZE);
                break;
            case 16:
                MCPX_SET_REG_FIELD(m_dwCfgFmt, NV_VOICE_CFG_FMT_SIZE_S16, NV_VOICE_CFG_FMT_SIZE);
                break;
            case 24:
                MCPX_SET_REG_FIELD(m_dwCfgFmt, NV_VOICE_CFG_FMT_SIZE_S24, NV_VOICE_CFG_FMT_SIZE);
                break;
            case 32:
                MCPX_SET_REG_FIELD(m_dwCfgFmt, NV_VOICE_CFG_FMT_SIZE_S32, NV_VOICE_CFG_FMT_SIZE);
                break;
            }
            break;
        case WAVE_FORMAT_XBOX_ADPCM:
            MCPX_SET_REG_FIELD(m_dwCfgFmt, NV_VOICE_CFG_FMT_SIZE_ADPCM, NV_VOICE_CFG_FMT_SIZE);
            break;
        }

        MCPX_SET_REG_FIELD(m_dwCfgFmt, m_pSettings->m_fmt.nChannels - 1, NV_VOICE_CFG_FMT_SAMPLES_PER_BLOCK);

        if(m_pSettings->m_fmt.nChannels == 1) {
            m_dwCfgFmt &= ~NV_VOICE_CFG_FMT_STEREO;
        } else {
            m_dwCfgFmt |= NV_VOICE_CFG_FMT_STEREO;
        }

        if(m_dwStatus & MCPX_VOICE_ACTIVE) {
            MCPX_WAIT_PIO(m_bVoiceCount * 2);

            for(i = 0; i < m_bVoiceCount; i++) {
                MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
            }
        }
    }
    return hr;
}

// Takes hardware voices and loads their registers with all that the program has set. Does nothing if the voice has them already; DSERR_INVALIDCALL if
// too few are free.
HRESULT CMcpxVoiceClient::ActivateVoice(void)
{
    HRESULT hr = DS_OK;
    MCPX_VOICE_VOLUME Volumes;
    DWORD dwCfgVbin;
    DWORD dwTarPitch;
    DWORD i;
    AutoIrql();

    if(!(m_dwStatus & MCPX_VOICE_ACTIVE)) {
        hr = m_pMcpxApu->AllocateVoices(this);

        if(SUCCEEDED(hr)) {
            m_Notifier.Initialize(m_ahVoices[0]);
            OrStatus(&m_dwStatus, MCPX_VOICE_ACTIVE);

            ConvertMixBinValues(&dwCfgVbin, &m_dwCfgFmt);
            ConvertVolumeValues(&Volumes);
            ConvertPitchValue(&dwTarPitch);

            for(i = 0; i < m_bVoiceCount; i++) {
                MCPX_WAIT_PIO(18);                      // one for each register below

                MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_MISC) = m_dwCfgMisc;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_ENV0) = m_dwCfgEnv0;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_ENVA) = m_dwCfgEnvA;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_ENV1) = m_dwCfgEnv1;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_ENVF) = m_dwCfgEnvF;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CUR_350) = m_dwCur350;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_LFO_ENV) = m_dwLfoEnv;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_LFO_MOD) = m_dwLfoMod;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_FCA) = m_dwTarFca;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_FCB) = m_dwTarFcb;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_VBIN) = dwCfgVbin;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLA) = Volumes.TarVOLA[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLB) = Volumes.TarVOLB[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLC) = Volumes.TarVOLC[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_PITCH) = dwTarPitch;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_HRTF) = NV1BA0_PIO_SET_VOICE_TAR_HRTF_NONE;
            }

            if(m_pSettings->m_dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_200000)) {
                LoadHrtfFilter(NULL, NULL);
            }
        }
    }
    return hr;
}

// Gives the hardware voices back. Whoever calls this must have waited until the chip no longer plays them (WaitForVoiceOff): their memory is cleared
// here.
void CMcpxVoiceClient::DeactivateVoice(void)
{
    DWORD i;
    AutoIrql();

    if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        for(i = 0; i < m_bVoiceCount; i++) {
            memset(McpxGetVoice(m_ahVoices[i]), 0, sizeof(MCPX_HW_VOICE));
            McpxGetVoice(m_ahVoices[i])->dwPitchLink = m_ahVoices[i];   // a voice that is in no list leads to itself
        }

        m_Notifier.Free();
        m_pMcpxApu->FreeVoices(this);
        AndStatus(&m_dwStatus, MCPX_VOICE_PERSIST);     // everything else goes
    }
}

// Which of the chip's three lists the voice goes into, and behind which voice (NULL: at the front). A voice that plays into another one stands
// directly before that one, so that its sound is there when the chip comes to the other.
void CMcpxVoiceClient::GetVoiceList(BYTE *pbVoiceList, CMcpxVoiceClient **ppAntecedent)
{
    CMcpxVoiceClient *pTarget;

    if(m_pSettings->m_pMixinBuffer && (pTarget = m_pSettings->m_pMixinBuffer->m_pBuffer) && (pTarget->m_pSettings->m_dwFlags & DSBCAPS_SUBMIXMASK)) {
        *pbVoiceList = MCPX_VOICE_LIST_MP;

        if(&m_pMcpxApu->m_alstActiveVoices[MCPX_VOICE_LIST_MP] == pTarget->m_leActiveVoice.Blink) {
            *ppAntecedent = NULL;
        } else {
            *ppAntecedent = CONTAINING_RECORD(pTarget->m_leActiveVoice.Blink, CMcpxVoiceClient, m_leActiveVoice);
        }
    } else {
        if(m_pSettings->m_dwFlags & (DSBCAPS_SUBMIXMASK | DSBCAPS_FXIN2)) {
            *pbVoiceList = MCPX_VOICE_LIST_MP;
            *ppAntecedent = NULL;
        } else if(m_pSettings->m_dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_200000)) {
            *pbVoiceList = MCPX_VOICE_LIST_3D;
            *ppAntecedent = NULL;
        } else {
            *pbVoiceList = MCPX_VOICE_LIST_2D;
            *ppAntecedent = NULL;
        }
    }
}

// Lets the voice play: the chip puts it into its list. The voice must be active. If it was told to stop a moment ago, this waits until it has. A
// voice with a reason for a pause goes into the list too, but stands still there.
void CMcpxVoiceClient::VoiceOn(void)
{
    BYTE bVoiceList;
    CMcpxVoiceClient *pAntecedent;
    DWORD dwAntecedent;
    DWORD dwVoiceOn;
    DWORD dwPause;
    int i;
    CIrql Irql;

    if(m_dwStatus & MCPX_VOICE_ON) {
        return;
    }

    WaitForVoiceOff();
    OrStatus(&m_dwStatus, MCPX_VOICE_ON);

    if(m_pSettings->m_dwFlags & DSBCAPS_CTRL3D) {
        Commit3dSettings();
    }

    if(m_pSettings->m_pMixinBuffer && m_pSettings->m_pMixinBuffer->m_pBuffer && (m_pSettings->m_pMixinBuffer->m_pBuffer->m_pSettings->m_dwFlags & DSBCAPS_SUBMIXMASK)) {
        m_pSettings->m_pMixinBuffer->m_pBuffer->Play(0);
    }

    Irql.Raise();

    // from here on the interrupt must not touch the lists
    MCPX_WAIT_PIO(MCPX_PIO_QUEUE_LENGTH);
    m_pMcpxApu->m_dwRegisterLock++;

    m_Notifier.Reset();

    if(m_dwStatus & MCPX_VOICE_PERSIST) {
        m_dwCfgFmt |= NV_VOICE_CFG_FMT_PERSIST;
    } else {
        m_dwCfgFmt &= ~NV_VOICE_CFG_FMT_PERSIST;
    }

    GetVoiceList(&bVoiceList, &pAntecedent);

    if(pAntecedent) {
        dwAntecedent = pAntecedent->m_ahVoices[pAntecedent->m_bVoiceCount - 1];
    } else {
        dwAntecedent = MCPX_MAKE_REG_VALUE(bVoiceList + 1, NV1BA0_PIO_SET_ANTECEDENT_VOICE_LIST) | MCPX_HW_INVALID_VOICE;
    }

    dwPause = (m_dwStatus & MCPX_VOICE_PAUSE_MASK) ? NV1BA0_PIO_VOICE_PAUSE_ACTION : 0;

    MCPX_WAIT_PIO(m_bVoiceCount * 7);

    // from the last to the first: each goes directly behind the antecedent, so in the end they stand there in order
    for(i = m_bVoiceCount - 1; i >= 0; i--) {
        dwVoiceOn = (m_dwVoiceOn & 0xffff0000) | m_ahVoices[i];
        dwPause = (dwPause & 0xffff0000) | m_ahVoices[i];

        MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
        MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
        MCPX_REG(NV1BA0_PIO_SET_ANTECEDENT_VOICE) = dwAntecedent;
        MCPX_REG(NV1BA0_PIO_VOICE_ON) = dwVoiceOn;
        MCPX_REG(NV1BA0_PIO_VOICE_PAUSE) = dwPause;
        MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
    }

    // our own list, the same as the chip's
    if(pAntecedent) {
        InsertHeadList(&pAntecedent->m_leActiveVoice, &m_leActiveVoice);
    } else {
        InsertHeadList(&m_pMcpxApu->m_alstActiveVoices[bVoiceList], &m_leActiveVoice);
    }
    m_bVoiceList = bVoiceList;

    MCPX_WAIT_PIO(MCPX_PIO_QUEUE_LENGTH);
    m_pMcpxApu->m_dwRegisterLock--;

    Irql.Lower();
    m_dwStatus;         // the program reads it here and does nothing with it; perhaps what was left of a check
}

// Tells the chip to stop the voice, and does not wait for it unless fWait is set. The chip does it in its own time and reports it by an
// interrupt; only then is the voice taken out of the list (CMcpxAPU::ServiceVoiceOff). In case the report never comes, a command for DirectSoundDoWork
// looks after it: CheckVoiceOff.
void CMcpxVoiceClient::VoiceOff(BOOL fWait)
{
    DWORD i;
    CMcpxBuffer *pTarget;
    PLIST_ENTRY ple;
    CIrql Irql;

    PauseVoice(m_dwStatus & ~MCPX_VOICE_PAUSE_SYNCH);

    if((m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
        Irql.Raise();
        m_pMcpxApu->m_dwRegisterLock++;
        AndStatus(&m_dwStatus, MCPX_VOICE_KEPT_WHEN_OFF);
        m_dwCfgFmt &= ~(NV_VOICE_CFG_FMT_PERSIST | NV_VOICE_CFG_FMT_LOOP);

        if(m_bVoiceList < MCPX_VOICE_LIST_COUNT) {
            OrStatus(&m_dwStatus, MCPX_VOICE_OFF_PENDING);
            MCPX_WAIT_PIO(m_bVoiceCount * 3);

            for(i = 0; i < m_bVoiceCount; i++) {
                MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
                MCPX_REG(NV1BA0_PIO_VOICE_OFF) = m_ahVoices[i];
            }
        }
        m_pMcpxApu->m_dwRegisterLock--;

        KeQuerySystemTime(&m_liStopTime);

        if(!fWait) {
            ScheduleDeferredCommand(MCPX_COMMAND_CHECK_VOICE_OFF, 0, 0);
        }

        // the voice that this one plays into has nothing more to play when no other voice feeds it
        if(m_pSettings->m_pMixinBuffer && (pTarget = m_pSettings->m_pMixinBuffer->m_pBuffer) && (pTarget->m_pSettings->m_dwFlags & DSBCAPS_SUBMIXMASK)) {
            BOOL fStop = TRUE;

            for(ple = pTarget->m_lstSources.Flink; ple != &pTarget->m_lstSources; ple = ple->Flink) {
                if((CONTAINING_RECORD(ple, CMcpxVoiceClient, m_leSource)->m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
                    fStop = FALSE;
                    break;
                }
            }
            if(fStop) {
                pTarget->Stop(0);
            }
        }
        Irql.Lower();
    } else if(!(m_dwStatus & MCPX_VOICE_OFF_PENDING)) {
        RemoveDeferredCommand(MCPX_COMMAND_CHECK_VOICE_OFF);
    }

    if(fWait) {
        WaitForVoiceOff();
    }
}

// Adds up all that makes the voice quieter, for each of its outputs, and packs it as the chip wants it: how much quieter, 64 steps for a decibel,
// 0xfff (64 decibels) is silence. Inside the settings a volume is 0 or below it, in hundredths of a decibel; here the sign is turned.
void CMcpxVoiceClient::ConvertVolumeValues(LPMCPX_VOICE_VOLUME pVolumeRegisters)
{
    static const DWORD dwMcpxMaxAttenuation = MCPX_GET_REG_VALUE(~0UL, NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME0);
    DWORD adwVolumes[MCPX_HW_MAX_VOICE_MIXBINS];
    BOOL f3dVolume = FALSE;
    LONG l3dVolume;
    LONG l3dFront;
    LONG l3dRear;
    LONG l3dCenter;
    LONG l3dReverb;
    DWORD dwPerVoiceBins;
    DWORD dwVoiceIndex;
    DWORD i;

    // Distance and cone count for every output; the front, the back, the middle and the reverb have something of their own besides.
    if(m_pSettings->m_p3dVoiceData && (m_pSettings->m_dwFlags & DSBCAPS_VOICEDATA)) {
        l3dVolume = m_pSettings->m_p3dVoiceData->lConeVolume + m_pSettings->m_p3dVoiceData->lDistanceVolume;
        CHECKRANGE(l3dVolume, DSBVOLUME_MIN, DSBVOLUME_MAX);

        l3dFront = m_pSettings->m_p3dVoiceData->lI3dl2DirectVolume + m_pSettings->m_p3dVoiceData->lSideVolume + m_pSettings->m_p3dVoiceData->lFrontVolume + l3dVolume;
        CHECKRANGE(l3dFront, DSBVOLUME_MIN, DSBVOLUME_MAX);

        l3dRear = m_pSettings->m_p3dVoiceData->lI3dl2DirectVolume + m_pSettings->m_p3dVoiceData->lRearVolume + l3dVolume;
        CHECKRANGE(l3dRear, DSBVOLUME_MIN, DSBVOLUME_MAX);

        l3dCenter = m_pSettings->m_p3dVoiceData->lI3dl2DirectVolume + m_pSettings->m_p3dVoiceData->lCenterVolume + m_pSettings->m_p3dVoiceData->lFrontVolume + l3dVolume;
        CHECKRANGE(l3dCenter, DSBVOLUME_MIN, DSBVOLUME_MAX);

        l3dReverb = m_pSettings->m_p3dVoiceData->lI3dl2RoomVolume + l3dVolume;
        CHECKRANGE(l3dReverb, DSBVOLUME_MIN, DSBVOLUME_MAX);

        f3dVolume = TRUE;
    }

    // The hardware voices of a voice with more than two channels all have the same outputs: each is silent at those that belong to the others.
    dwPerVoiceBins = m_pSettings->m_dwMixBinCount / m_bVoiceCount;

    for(dwVoiceIndex = 0; dwVoiceIndex < m_bVoiceCount; dwVoiceIndex++) {
        for(i = 0; i < NUMELMS(adwVolumes); i++) {
            if((i < (dwPerVoiceBins * dwVoiceIndex)) || (i >= (dwPerVoiceBins * (dwVoiceIndex + 1)))) {
                adwVolumes[i] = dwMcpxMaxAttenuation;
                continue;
            }

            adwVolumes[i] = -m_pSettings->m_lVolume;
            adwVolumes[i] -= m_pSettings->m_alMixBinVolumes[m_pSettings->m_abMixBins[i]];

            if(f3dVolume) {
                switch(m_pSettings->m_abMixBins[i]) {
                case DSMIXBIN_FRONT_CENTER:
                    adwVolumes[i] -= l3dCenter;
                    break;
                case DSMIXBIN_3D_FRONT_LEFT:
                case DSMIXBIN_3D_FRONT_RIGHT:
                    adwVolumes[i] -= l3dFront;
                    break;
                case DSMIXBIN_3D_BACK_LEFT:
                case DSMIXBIN_3D_BACK_RIGHT:
                    adwVolumes[i] -= l3dRear;
                    break;
                case DSMIXBIN_I3DL2:
                    adwVolumes[i] -= l3dReverb;
                    break;
                default:
                    adwVolumes[i] -= l3dVolume;
                    break;
                }
            }

            adwVolumes[i] <<= NV_VOICE_VOLUME_DB_SHIFT;
            adwVolumes[i] /= 100;
            CHECKRANGE(adwVolumes[i], 0, dwMcpxMaxAttenuation);
        }

        // eight numbers of 12 bits in three registers (mcpx.h)
        pVolumeRegisters->TarVOLA[dwVoiceIndex] = MCPX_MAKE_REG_VALUE(adwVolumes[0], NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME0);
        pVolumeRegisters->TarVOLA[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[1], NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME1);
        pVolumeRegisters->TarVOLA[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[6], NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME6_B3_0);
        pVolumeRegisters->TarVOLA[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[7], NV1BA0_PIO_SET_VOICE_TAR_VOLA_VOLUME7_B3_0);

        pVolumeRegisters->TarVOLB[dwVoiceIndex] = MCPX_MAKE_REG_VALUE(adwVolumes[2], NV1BA0_PIO_SET_VOICE_TAR_VOLB_VOLUME2);
        pVolumeRegisters->TarVOLB[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[3], NV1BA0_PIO_SET_VOICE_TAR_VOLB_VOLUME3);
        pVolumeRegisters->TarVOLB[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[6] >> 4, NV1BA0_PIO_SET_VOICE_TAR_VOLB_VOLUME6_B7_4);
        pVolumeRegisters->TarVOLB[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[7] >> 4, NV1BA0_PIO_SET_VOICE_TAR_VOLB_VOLUME7_B7_4);

        pVolumeRegisters->TarVOLC[dwVoiceIndex] = MCPX_MAKE_REG_VALUE(adwVolumes[4], NV1BA0_PIO_SET_VOICE_TAR_VOLC_VOLUME4);
        pVolumeRegisters->TarVOLC[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[5], NV1BA0_PIO_SET_VOICE_TAR_VOLC_VOLUME5);
        pVolumeRegisters->TarVOLC[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[6] >> 8, NV1BA0_PIO_SET_VOICE_TAR_VOLC_VOLUME6_B11_8);
        pVolumeRegisters->TarVOLC[dwVoiceIndex] |= MCPX_MAKE_REG_VALUE(adwVolumes[7] >> 8, NV1BA0_PIO_SET_VOICE_TAR_VOLC_VOLUME7_B11_8);
    }
}

// The outputs of the voice, five bits for each of eight: 0 to 5 go into CFG_VBIN, three in each half, 6 and 7 into the lowest bits of CFG_FMT. The
// places that the program left open are filled with outputs that the voice does not use otherwise; ConvertVolumeValues makes it silent there.
void CMcpxVoiceClient::ConvertMixBinValues(DWORD *pdwCfgVbin, DWORD *pdwCfgFmt)
{
    DWORD adwMixBins[MCPX_HW_MAX_VOICE_MIXBINS];
    DWORD dwMixBin;
    DWORD i;
    DWORD j;

    for(i = 0; i < m_pSettings->m_dwMixBinCount; i++) {
        adwMixBins[i] = m_pSettings->m_abMixBins[i];
    }

    for(dwMixBin = 0; i < MCPX_HW_MAX_VOICE_MIXBINS; dwMixBin++) {
        for(j = 0; j < i; j++) {
            if(dwMixBin == adwMixBins[j]) {
                break;
            }
        }
        if(j >= i) {
            adwMixBins[i++] = dwMixBin;
        }
    }

    *pdwCfgVbin = 0;
    for(i = 0; i < 3; i++) {
        *pdwCfgVbin |= adwMixBins[i] << (i * 5);
    }
    for(; i < 6; i++) {
        *pdwCfgVbin |= adwMixBins[i] << (i * 5 + 1);
    }

    *pdwCfgFmt &= ~NV_VOICE_CFG_FMT_MIXBINS_6_7;
    for(; i < 8; i++) {
        *pdwCfgFmt |= adwMixBins[i] << ((i - 6) * 5);
    }
}

// The pitch of the voice and of the one it plays into, with what the movement (Doppler) adds. 4096 steps are an octave, 0 is 48000 Hz. The highest
// pitch is just below two octaves up.
void CMcpxVoiceClient::ConvertPitchValue(DWORD *pdwTarPitch)
{
    LONG lPitch;
    CMcpxBuffer *pTarget;

    if(m_pSettings->m_dwFlags & (DSBCAPS_SUBMIXMASK | DSBCAPS_FXIN2)) {
        lPitch = 0;
    } else {
        lPitch = m_pSettings->m_lPitch;

        if(m_pSettings->m_p3dVoiceData && (m_pSettings->m_dwFlags & DSBCAPS_VOICEDATA)) {
            lPitch += m_pSettings->m_p3dVoiceData->lDopplerPitch;
        }

        if(m_pSettings->m_pMixinBuffer && (pTarget = m_pSettings->m_pMixinBuffer->m_pBuffer)) {
            lPitch += pTarget->m_pSettings->m_lPitch;

            if(pTarget->m_pSettings->m_p3dVoiceData) {
                lPitch += pTarget->m_pSettings->m_p3dVoiceData->lDopplerPitch;
            }
        }
        CHECKRANGE(lPitch, -32767, 8191);
    }
    *pdwTarPitch = lPitch << 16;
}

// Takes the voice out of the chip's list by changing the links in the chip's memory and the registers that walk through the list. The chip must not
// be working on the lists meanwhile: its front end has stopped for the interrupt (CMcpxAPU::ServiceVoiceOff), or SetIdleVoice holds it (StopIdleVoice).
// If VoiceOff was waiting for this, only its mark is cleared. Else the sound came to its end by itself: the voice's last notifier says so, and with
// fNotify a DPC calls ServiceVoiceInterrupt soon.
void CMcpxVoiceClient::RemoveActiveVoice(BOOL fNotify)
{
    DWORD dwTop = MCPX_REG(g_aVoiceListRegisters[m_bVoiceList].dwTop);
    DWORD dwCurrent = MCPX_REG(g_aVoiceListRegisters[m_bVoiceList].dwCurrent);
    DWORD dwNext = MCPX_REG(g_aVoiceListRegisters[m_bVoiceList].dwNext);
    PLIST_ENTRY pList = &m_pMcpxApu->m_alstActiveVoices[m_bVoiceList];
    CMcpxVoiceClient *pPreviousVoice;
    CMcpxVoiceClient *pNextVoice;
    DWORD hPrevious;
    DWORD hNext;
    DWORD dwLink;
    BOOL fCurrent;
    BOOL fNext;
    DWORD i;

    if(pList == m_leActiveVoice.Blink) {
        pPreviousVoice = NULL;
        hPrevious = MCPX_HW_INVALID_VOICE;
    } else {
        pPreviousVoice = CONTAINING_RECORD(m_leActiveVoice.Blink, CMcpxVoiceClient, m_leActiveVoice);
        hPrevious = pPreviousVoice->m_ahVoices[pPreviousVoice->m_bVoiceCount - 1];
    }

    if(pList == m_leActiveVoice.Flink) {
        pNextVoice = NULL;
        hNext = MCPX_HW_INVALID_VOICE;
    } else {
        pNextVoice = CONTAINING_RECORD(m_leActiveVoice.Flink, CMcpxVoiceClient, m_leActiveVoice);
        hNext = pNextVoice->m_ahVoices[0];
    }

    // the voice in front leads past this one now; without one, the list begins behind it
    if(pPreviousVoice) {
        dwLink = McpxGetVoice(hPrevious)->dwPitchLink;
        dwLink = (dwLink & 0xffff0000) | hNext;
        McpxGetVoice(hPrevious)->dwPitchLink = dwLink;
    } else {
        dwTop = hNext;
        MCPX_REG(g_aVoiceListRegisters[m_bVoiceList].dwTop) = hNext;
    }

    // the voice's own links lead back to itself
    for(i = 0, fCurrent = FALSE, fNext = FALSE; i < m_bVoiceCount; i++) {
        if(dwCurrent == m_ahVoices[i]) {
            fCurrent = TRUE;
        }
        if(dwNext == m_ahVoices[i]) {
            fNext = TRUE;
        }
        dwLink = McpxGetVoice(m_ahVoices[i])->dwPitchLink;
        dwLink = (dwLink & 0xffff0000) | m_ahVoices[i];
        McpxGetVoice(m_ahVoices[i])->dwPitchLink = dwLink;
    }

    // the chip was at this voice, or about to come to it: it goes on with the one behind, and after the last one with the first
    if(fCurrent) {
        if(pNextVoice) {
            dwCurrent = hNext;
            dwLink = McpxGetVoice(hNext)->dwPitchLink;
            dwLink &= 0xffff;                           // a line of its own: for the compiler and our guess
            if(dwLink == MCPX_HW_INVALID_VOICE) {
                dwLink = dwTop;
            }
            dwNext = dwLink;
        } else {
            dwCurrent = MCPX_HW_INVALID_VOICE;
            dwNext = dwTop;
        }
        MCPX_REG(g_aVoiceListRegisters[m_bVoiceList].dwCurrent) = dwCurrent;
        MCPX_REG(g_aVoiceListRegisters[m_bVoiceList].dwNext) = dwNext;
    } else if(fNext) {
        if(pNextVoice) {
            dwNext = hNext;
        } else {
            dwNext = dwTop;
        }
        MCPX_REG(g_aVoiceListRegisters[m_bVoiceList].dwNext) = dwNext;
    }

    RemoveEntryList(&m_leActiveVoice);
    m_bVoiceList = MCPX_VOICE_LIST_NONE;

    if(m_dwStatus & MCPX_VOICE_OFF_PENDING) {
        AndStatus(&m_dwStatus, ~MCPX_VOICE_OFF_PENDING);
    } else {
        m_Notifier.SetStatus(MCPX_VOICE_NOTIFIER_OFF, MCPX_NOTIFIER_STATUS_DONE);
        if(fNotify) {
            InsertTailList(&m_pMcpxApu->m_lstIdleVoices, &m_leIdleVoice);
            m_pMcpxApu->m_dwInterrupts |= NV_PAPU_ISTS_NOTIFY;
            KeInsertQueueDpc(&m_pMcpxApu->m_Dpc, NULL, NULL);
        }
    }
}

// Ends a voice that should be off by now but for which the chip has not reported it: holds the chip, takes the voice out of its list by hand and lets
// the chip go on.
void CMcpxVoiceClient::StopIdleVoice(void)
{
    BOOL fIdle;
    AutoIrql();

    g_dwIdleVoicesStopped++;
    fIdle = m_pMcpxApu->SetIdleVoice(TRUE);

    if(VOICE_IS(MCPX_VOICE_ACTIVE | MCPX_VOICE_OFF_PENDING)) {
        RemoveActiveVoice(FALSE);
    }

    if(fIdle) {
        m_pMcpxApu->SetIdleVoice(FALSE);
    }
    ServiceVoiceInterrupt();
}

// Lets the voice fade out as its envelope says. In this program all envelopes are 0, and nobody asks for it: that needs DSBSTOPEX_ENVELOPE or
// DSSTREAMFLUSHEX_ENVELOPE.
void CMcpxVoiceClient::ReleaseVoice(void)
{
    DWORD i;
    AutoIrql();

    if((m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
        OrStatus(&m_dwStatus, MCPX_VOICE_FADING);
        m_dwCfgFmt &= ~NV_VOICE_CFG_FMT_PERSIST;
        MCPX_WAIT_PIO(m_bVoiceCount * 3);

        for(i = 0; i < m_bVoiceCount; i++) {
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
            MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
            MCPX_REG(NV1BA0_PIO_VOICE_RELEASE) = m_ahVoices[i];
        }
    }
}

// Ends the voice by hand if the chip has not reported it as off half a second after VoiceOff. Once it is off, the command that calls this is taken
// from the list.
void CMcpxVoiceClient::CheckVoiceOff(void)
{
    LARGE_INTEGER liNow;

    KeQuerySystemTime(&liNow);

    if(VOICE_IS(MCPX_VOICE_ACTIVE | MCPX_VOICE_OFF_PENDING)) {
        if(liNow.QuadPart >= m_liStopTime.QuadPart + VOICE_OFF_TIMEOUT) {
            StopIdleVoice();
        }
    } else {
        RemoveDeferredCommand(MCPX_COMMAND_CHECK_VOICE_OFF);
    }
}

// Returns when the chip no longer plays the voice, after half a second at the latest.
void CMcpxVoiceClient::WaitForVoiceOff(void)
{
    if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        while(m_dwStatus & MCPX_VOICE_OFF_PENDING) {
            CheckVoiceOff();
        }
    }
}

// dwPause: the new reasons for a pause, out of MCPX_VOICE_PAUSE_MASK; other bits are ignored, so callers can pass m_dwStatus with a bit changed. The
// voice stands still while there is a reason. Returns DSERR_INVALIDCALL if too many voices wait for SynchPlayback; the pause is set all the same.
HRESULT CMcpxVoiceClient::PauseVoice(DWORD dwPause)
{
    HRESULT hr = DS_OK;
    DWORD dwVoicePause;
    DWORD i;
    AutoIrql();

    dwPause &= MCPX_VOICE_PAUSE_MASK;

    if((m_dwStatus & MCPX_VOICE_PAUSE_MASK) != dwPause) {
        if((dwPause & MCPX_VOICE_PAUSE_SYNCH) != (m_dwStatus & MCPX_VOICE_PAUSE_SYNCH)) {
            if(dwPause & MCPX_VOICE_PAUSE_SYNCH) {
                hr = m_pMcpxApu->AddSynchVoice(this);
            } else {
                m_pMcpxApu->RemoveSynchVoice(this);
            }
        }

        // the chip needs to hear only of the first reason and of the last
        if(!!(m_dwStatus & MCPX_VOICE_PAUSE_MASK) != !!dwPause) {
            if((m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
                dwVoicePause = dwPause ? NV1BA0_PIO_VOICE_PAUSE_ACTION : 0;
                MCPX_WAIT_PIO(m_bVoiceCount);

                for(i = 0; i < m_bVoiceCount; i++) {
                    MCPX_REG(NV1BA0_PIO_VOICE_PAUSE) = (dwVoicePause & 0xffff0000) | m_ahVoices[i];
                }
            }
        }

        AndStatus(&m_dwStatus, ~MCPX_VOICE_PAUSE_MASK);
        OrStatus(&m_dwStatus, (WORD)dwPause);
    }
    return hr;
}

// Loads the filters of both ears for the direction that the sound comes from. NULL takes the voice's own values; a voice without any, or one with
// DS3DMODE_DISABLE, gets the filter that has no direction. Each voice has two places for a filter in the chip: the new one goes into the place that
// is not in use, and the chip goes over to it.
void CMcpxVoiceClient::LoadHrtfFilter(const HRTFSOURCEPARAMS *pParams, const DS3DVOICEDATA *pVoiceData)
{
    HRTFFILTERPAIR FilterPair;
    DWORD dwEntry;
    DWORD dwSample;
    int i;
    LONG lDelay;
    AutoIrql();

    if(!pParams && m_pSettings->m_p3dParams) {
        pParams = &m_pSettings->m_p3dParams->HrtfParams;
    }
    if(!pVoiceData && m_pSettings->m_p3dVoiceData) {
        pVoiceData = m_pSettings->m_p3dVoiceData;
    }

    if(pVoiceData && !(pParams && pParams->Params.dwMode == DS3DMODE_DISABLE)) {
        CHrtfSource::GetFilterPair(pVoiceData->flAzimuth, pVoiceData->flElevation, (DSSPEAKER_BASIC(g_dwDirectSoundSpeakerConfig) == DSSPEAKER_SURROUND) || (g_dwDirectSoundSpeakerConfig & DSSPEAKER_ENABLE_AC3), &FilterPair);
    } else {
        FilterPair.pLeft = FilterPair.pRight = g_abFlatHrtfFilter;
    }

    dwEntry = m_ahVoices[0] * 2 + m_bHrtfEntry;
    m_bHrtfEntry = !m_bHrtfEntry;

    MCPX_WAIT_PIO(19);

    MCPX_REG(NV1BA0_PIO_SET_CURRENT_HRTF_ENTRY) = dwEntry & 0xffff;

    for(i = 0; i < HRIR_REGISTERS; i++) {
        dwSample = (((((FilterPair.pRight[i * 2 + 1] << 8) | FilterPair.pLeft[i * 2 + 1]) << 8) | FilterPair.pRight[i * 2]) << 8) | FilterPair.pLeft[i * 2];
        MCPX_REG(NV1BA0_PIO_SET_HRIR + i * 4) = dwSample;
    }

    // the 31st sample, and above it by how many samples the far ear hears the sound later: above 0 for a sound from the right, below for one from the
    // left
    dwSample = (FilterPair.pRight[i * 2] << 8) | FilterPair.pLeft[i * 2];
    if(pVoiceData) {
        if(pVoiceData->flAzimuth >= 0.0f) {
            lDelay = FilterPair.pLeft[HRIR_DELAY];
        } else {
            lDelay = -FilterPair.pRight[HRIR_DELAY];
        }
    } else {
        lDelay = 0;
    }
    MCPX_REG(NV1BA0_PIO_SET_HRIR_X) = (lDelay << 25) | dwSample;
    MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[0];
    MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_HRTF) = dwEntry & 0xffff;
}

// Sets the voice's filter. NULL keeps its mode and its coefficients and only takes over what the 3D calculation has changed; no other call is left in
// this program (Commit3dVoiceData). For a voice in space the last two coefficients always are those of the room: for the direct sound and for its
// share of the reverb.
HRESULT CMcpxVoiceClient::SetFilter(LPCDSFILTERDESC pFilterDesc)
{
    DSFILTERDESC FilterDesc;
    DWORD i;
    AutoIrql();

    if(pFilterDesc) {
        FilterDesc = *pFilterDesc;
    } else {
        FilterDesc.dwMode = MCPX_GET_REG_VALUE(m_dwCfgMisc, NV_VOICE_CFG_MISC_FILTER_MODE);
        FilterDesc.dwQCoefficient = MCPX_GET_REG_VALUE(m_dwCfgMisc, NV_VOICE_CFG_MISC_FILTER_Q);
        FilterDesc.adwCoefficients[0] = MCPX_GET_REG_VALUE(m_dwTarFca, NV_VOICE_TAR_FC_LOW);
        FilterDesc.adwCoefficients[1] = MCPX_GET_REG_VALUE(m_dwTarFca, NV_VOICE_TAR_FC_HIGH);
        FilterDesc.adwCoefficients[2] = MCPX_GET_REG_VALUE(m_dwTarFcb, NV_VOICE_TAR_FC_LOW);
        FilterDesc.adwCoefficients[3] = MCPX_GET_REG_VALUE(m_dwTarFcb, NV_VOICE_TAR_FC_HIGH);
    }

    // a voice in space needs the filter for the room
    if((m_pSettings->m_dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_200000)) && !FilterDesc.dwMode) {
        FilterDesc.dwMode = DSFILTER_MODE_MULTI;
    }

    m_dwCfgMisc &= ~NV_VOICE_CFG_MISC_FILTER;
    m_dwCfgMisc |= MCPX_MAKE_REG_VALUE(FilterDesc.dwMode, NV_VOICE_CFG_MISC_FILTER_MODE);
    m_dwCfgMisc |= MCPX_MAKE_REG_VALUE(FilterDesc.dwQCoefficient, NV_VOICE_CFG_MISC_FILTER_Q);
    m_dwTarFca = MCPX_MAKE_REG_VALUE(FilterDesc.adwCoefficients[0], NV_VOICE_TAR_FC_LOW);
    m_dwTarFca |= MCPX_MAKE_REG_VALUE(FilterDesc.adwCoefficients[1], NV_VOICE_TAR_FC_HIGH);

    if(m_pSettings->m_p3dVoiceData && (m_pSettings->m_dwFlags & DSBCAPS_VOICEDATA)) {
        m_dwTarFcb = MCPX_MAKE_REG_VALUE(m_pSettings->m_p3dVoiceData->dwI3dl2DirectIir, NV_VOICE_TAR_FC_LOW);
        m_dwTarFcb |= MCPX_MAKE_REG_VALUE(m_pSettings->m_p3dVoiceData->dwI3dl2RoomIir, NV_VOICE_TAR_FC_HIGH);
    } else {
        m_dwTarFcb = MCPX_MAKE_REG_VALUE(FilterDesc.adwCoefficients[2], NV_VOICE_TAR_FC_LOW);
        m_dwTarFcb |= MCPX_MAKE_REG_VALUE(FilterDesc.adwCoefficients[3], NV_VOICE_TAR_FC_HIGH);
    }

    if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        MCPX_WAIT_PIO(m_bVoiceCount * 6);

        for(i = 0; i < m_bVoiceCount; i++) {
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
            MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_MISC) = m_dwCfgMisc;
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_FCA) = m_dwTarFca;
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_FCB) = m_dwTarFcb;
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
        }
    }
    return DS_OK;
}

// Returns how far the voice has played, in bytes from the begin of what it plays; 0 if it is not active or the chip has not begun with it.
DWORD CMcpxVoiceClient::GetPosition(void)
{
    DWORD dwPosition = 0;
    AutoIrql();

    if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        if(!(McpxGetVoice(m_ahVoices[m_bVoiceCount - 1])->dwParState & NV_VOICE_PAR_STATE_NEW_VOICE)) {
            MCPX_WAIT_PIO(3);
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[0];
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
            dwPosition = McpxGetVoice(m_ahVoices[0])->dwParOffset & 0x00ffffff;
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
            dwPosition = SamplesToBytes(dwPosition);
        }
    }
    return dwPosition;
}

// The next three write settings that have changed into the registers. While the voice is not active they do nothing: ActivateVoice will. They always
// return DS_OK.
HRESULT CMcpxVoiceClient::SetMixBins(void)
{
    MCPX_VOICE_VOLUME Volumes;
    DWORD dwCfgVbin;
    DWORD i;
    AutoIrql();

    if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        ConvertMixBinValues(&dwCfgVbin, &m_dwCfgFmt);
        ConvertVolumeValues(&Volumes);
        MCPX_WAIT_PIO(m_bVoiceCount * 8);

        for(i = 0; i < m_bVoiceCount; i++) {
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
            MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_VBIN) = dwCfgVbin;
            MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLA) = Volumes.TarVOLA[i];
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLB) = Volumes.TarVOLB[i];
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLC) = Volumes.TarVOLC[i];
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
        }
    }
    return DS_OK;
}

HRESULT CMcpxVoiceClient::SetVolume(void)
{
    MCPX_VOICE_VOLUME Volumes;
    DWORD i;
    AutoIrql();

    if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        ConvertVolumeValues(&Volumes);
        MCPX_WAIT_PIO(m_bVoiceCount * 6);

        for(i = 0; i < m_bVoiceCount; i++) {
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLA) = Volumes.TarVOLA[i];
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLB) = Volumes.TarVOLB[i];
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLC) = Volumes.TarVOLC[i];
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
        }
    }
    return DS_OK;
}

// A voice that others play into has no pitch of its own: it is added to the pitch of the others (ConvertPitchValue), so they are set again.
HRESULT CMcpxVoiceClient::SetPitch(void)
{
    DWORD dwTarPitch;
    PLIST_ENTRY ple;
    DWORD i;
    AutoIrql();

    if(m_pSettings->m_dwFlags & (DSBCAPS_SUBMIXMASK | DSBCAPS_FXIN2)) {
        for(ple = m_lstSources.Flink; ple != &m_lstSources; ple = ple->Flink) {
            CONTAINING_RECORD(ple, CMcpxVoiceClient, m_leSource)->SetPitch();
        }
    } else if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        ConvertPitchValue(&dwTarPitch);
        MCPX_WAIT_PIO(m_bVoiceCount * 2);

        for(i = 0; i < m_bVoiceCount; i++) {
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
            MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_PITCH) = dwTarPitch;
        }
    }
    return DS_OK;
}

// Hands the chip what the 3D calculation has changed.
void CMcpxVoiceClient::Commit3dVoiceData(void)
{
    if(m_pSettings->m_p3dVoiceData->dwChangeMask & (DS3DVOICE_DISTANCE | DS3DVOICE_CONE | DS3DVOICE_FRONTREAR | DS3DVOICE_CENTER | DS3DVOICE_I3DL2VOLUME)) {
        SetVolume();
    }
    if(m_pSettings->m_p3dVoiceData->dwChangeMask & DS3DVOICE_DOPPLER) {
        SetPitch();
    }
    if(m_pSettings->m_p3dVoiceData->dwChangeMask & DS3DVOICE_FILTER) {
        LoadHrtfFilter(NULL, NULL);
    }
    if(m_pSettings->m_p3dVoiceData->dwChangeMask & DS3DVOICE_I3DL2IIR) {
        SetFilter(NULL);
    }
    m_pSettings->m_p3dVoiceData->dwChangeMask = 0;
}

// Calculates again what has changed for a voice in space and hands it to the chip. Does nothing while the voice does not play: the changes stay
// marked, and VoiceOn comes here once more. That holds for the voice's own changes. Those of the listener are forgotten by then
// (CDirectSound::CommitDeferredSettings clears their marks), so if he has moved meanwhile the program must set the voice's place again before Play; the
// game does. That does not help if he has only turned: the angles are calculated again only when the line from him to the voice has changed.
// Only for voices with DSBCAPS_CTRL3D; the others have no m_p3dParams.
void CMcpxVoiceClient::Commit3dSettings(void)
{
    AutoFpState();

    if((m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
        CDirectSound3DCalculator::Calculate3D(&m_pMcpxApu->m_pSettings->m_3dParams.HrtfParams, &m_pSettings->m_p3dParams->HrtfParams);
        CDirectSound3DCalculator::GetVoiceData(&m_pMcpxApu->m_pSettings->m_3dParams.HrtfParams, &m_pSettings->m_p3dParams->HrtfParams,
            &m_pMcpxApu->m_pSettings->m_3dParams.I3dl2Params, &m_pSettings->m_p3dParams->I3dl2Params, m_pSettings->m_p3dVoiceData);
        m_pSettings->m_p3dParams->HrtfParams.dwParameterMask = 0;
        m_pSettings->m_p3dParams->I3dl2Params.dwParameterMask = 0;
        Commit3dVoiceData();
    }
}

// Ends the way into another voice, stops this one and gives it outputs, volumes and pitch of its own again. Only the destructor calls it here, and
// never with a target, so it does nothing in this program.
HRESULT CMcpxVoiceClient::DisconnectVoice(void)
{
    MCPX_VOICE_VOLUME Volumes;
    DWORD dwCfgVbin;
    DWORD dwTarPitch;
    DWORD i;
    AutoIrql();

    if(m_pSettings->m_pMixinBuffer && m_pSettings->m_pMixinBuffer->m_pBuffer) {
        if((m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
            VoiceOff(FALSE);
        }
        RemoveEntryList(&m_leSource);

        if(m_dwStatus & MCPX_VOICE_ACTIVE) {
            ConvertMixBinValues(&dwCfgVbin, &m_dwCfgFmt);
            ConvertVolumeValues(&Volumes);
            ConvertPitchValue(&dwTarPitch);
            MCPX_WAIT_PIO(m_bVoiceCount * 9);

            for(i = 0; i < m_bVoiceCount; i++) {
                MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
                MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_VBIN) = dwCfgVbin;
                MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLA) = Volumes.TarVOLA[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLB) = Volumes.TarVOLB[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLC) = Volumes.TarVOLC[i];
                MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_PITCH) = dwTarPitch;
                MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
            }
        }
    }
    return DS_OK;
}
