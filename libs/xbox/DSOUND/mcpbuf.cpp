/* DirectSound, mcpbuf.cpp: a buffer on the sound chip, 0x1b84b6 to 0x1b90a1. A buffer is a voice that plays one piece of memory, once or in a loop.
   The chip plays from it by itself: ActivateBuffer enters the memory in the chip's table of pages (AttachBuffer), PlayFromStart gives begin, end and
   loop as registers, and nothing more is to do until the chip reports the end (ServiceVoiceInterrupt) or the program calls Stop. A buffer with
   DSBCAPS_LOCDEFER holds hardware voices and pages only from Play to its end; the game's sounds in space are such.
   The events for places in the sound (ServiceNotifies and the two functions below it) are not used in this program: nothing sets any, so
   m_dwNotifyCount is always 0.
   Written from the program's bytes. The names Play, Stop, Pause, GetStatus, GetCurrentPosition, SetPlayRegion, SetLoopRegion, SetBufferData come from
   an open set of byte patterns (libs/README.md, "Names"); the others are ours. */
#include "segments.h"
#include "dsapi.h"
#include "mcpx.h"

using namespace DirectSound;

#define VOICE_IS_PLAYING() ((m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON))

CMcpxBuffer::CMcpxBuffer(CMcpxAPU *pMcpxApu, CDirectSoundBufferSettings *pSettings)
    : CMcpxVoiceClient(pMcpxApu, pSettings)
{
    DWORD i;

    m_pSettings = ADDREF(pSettings);

    for(i = 0; i < NUMELMS(m_aCommands); i++) {
        m_aCommands[i].dwCommand = i;
        InitializeListHead(&m_aCommands[i].le);
        m_aCommands[i].pVoice = this;
    }

    // these three are left to DirectSoundDoWork, because they wait for the chip, unlock memory or set events; and they are run again with each one until
    // they take themselves off the list
    m_aCommands[MCPX_COMMAND_CHECK_VOICE_OFF].dwFlags |= DEFERRED_COMMAND_LOW | DEFERRED_COMMAND_PERSIST;
    m_aCommands[MCPX_COMMAND_VOICE_OFF].dwFlags |= DEFERRED_COMMAND_LOW | DEFERRED_COMMAND_PERSIST;
    m_aCommands[MCPX_COMMAND_NOTIFY].dwFlags |= DEFERRED_COMMAND_LOW | DEFERRED_COMMAND_PERSIST;
}

// Waits until the chip has let go of the sound.
CMcpxBuffer::~CMcpxBuffer(void)
{
    DWORD i;

    DeactivateBuffer();
    for(i = 0; i < NUMELMS(m_aCommands); i++) {
        RemoveDeferredCommand(i);
    }
    RELEASE(m_pSettings);
}

// Without DSBCAPS_LOCDEFER the hardware voices are taken here already, so a buffer that was made never lacks them.
HRESULT CMcpxBuffer::Initialize(void)
{
    HRESULT hr = CMcpxVoiceClient::Initialize(FALSE);

    if(SUCCEEDED(hr) && !(m_pSettings->m_dwFlags & DSBCAPS_LOCDEFER)) {
        hr = ActivateBuffer();
    }
    return hr;
}

// Takes the hardware voices, and the pages for the sound if it has one already. What it has it keeps, so Play can call this every time.
HRESULT CMcpxBuffer::ActivateBuffer(void)
{
    HRESULT hr = ActivateVoice();

    if(SUCCEEDED(hr)) {
        if(!(m_pSettings->m_dwFlags & DSBCAPS_MIXIN)) {
            if(m_pSettings->m_dwFlags & (DSBCAPS_FXIN | DSBCAPS_FXIN2)) {
                AttachMixBin();
            } else if(m_pSettings->m_pvBufferData && m_pSettings->m_dwBufferSize) {
                hr = AttachBuffer();
            }
        }
    }
    return hr;
}

// Stops the voice, waits until the chip has let go of it, and gives the pages and the hardware voices back.
void CMcpxBuffer::DeactivateBuffer(void)
{
    DWORD i;

    Stop(0);
    WaitForVoiceOff();

    for(i = 0; i < NUMELMS(m_aCommands); i++) {
        if(m_aCommands[i].dwFlags & DEFERRED_COMMAND_LOW) {
            RemoveDeferredCommand(i);
        }
    }

    DetachBuffer();
    AndStatus(&m_dwStatus, MCPX_VOICE_KEPT_WHEN_OFF);
    DeactivateVoice();
}

// Stops the sound. If the new format needs another number of hardware voices, the old ones go back first.
HRESULT CMcpxBuffer::SetFormat(void)
{
    HRESULT hr;
    BOOL fActive = m_dwStatus & MCPX_VOICE_ACTIVE;

    if(fActive) {
        hr = Stop(0);
        if(FAILED(hr)) {
            return hr;
        }
        WaitForVoiceOff();
        if((BYTE)(((m_pSettings->m_fmt.nChannels - 1) >> 1) + 1) != m_bVoiceCount) {
            DeactivateBuffer();
        }
    }

    hr = CMcpxVoiceClient::SetFormat();
    if(SUCCEEDED(hr) && fActive) {
        hr = ActivateBuffer();
    }
    return hr;
}

// Enters the sound's memory in the chip's table of pages. E_OUTOFMEMORY: the table has no room.
HRESULT CMcpxBuffer::AttachBuffer(void)
{
    HRESULT hr = DS_OK;

    if(!(m_dwStatus & MCPX_VOICE_ATTACHED)) {
        OrStatus(&m_dwStatus, MCPX_VOICE_ATTACHED);
        m_pBufferContext = m_pMcpxApu->m_BufferManager.Attach(m_pSettings->m_pvBufferData, m_pSettings->m_dwBufferSize);

        if(!m_pBufferContext) {
            hr = E_OUTOFMEMORY;
        }
        if(SUCCEEDED(hr)) {
            SetBufferBase(m_pSettings->m_dwPlayStart);
        } else {
            DetachBuffer();
        }
    }
    return hr;
}

// For DSBCAPS_FXIN and FXIN2: the voice plays what comes out of the effects, the memory of one output, one frame of 32 samples round and round. The
// outputs lie there side by side from DSMIXBIN_FIRST_IN_MEMORY on.
void CMcpxBuffer::AttachMixBin(void)
{
    DWORD dwSize;

    if(!(m_dwStatus & MCPX_VOICE_ATTACHED)) {
        OrStatus(&m_dwStatus, MCPX_VOICE_ATTACHED);
        dwSize = SamplesToBytes(MCPX_SAMPLES_PER_FRAME);
        m_pSettings->SetBufferData((BYTE *)CMcpxCore::m_aMemory[MCPX_MEMORY_MIXBINS].VirtualAddress + (m_pSettings->m_dwInputMixBin - DSMIXBIN_FIRST_IN_MEMORY) * dwSize, dwSize);
        SetBufferBase(m_pSettings->m_dwPlayStart);
    }
}

// Takes the sound's memory out of the chip's table, after the voice has stopped.
void CMcpxBuffer::DetachBuffer(void)
{
    Stop(0);
    WaitForVoiceOff();

    if(m_dwStatus & MCPX_VOICE_ATTACHED) {
        AndStatus(&m_dwStatus, ~MCPX_VOICE_ATTACHED);

        if(m_pBufferContext) {
            m_pMcpxApu->m_BufferManager.Release(m_pBufferContext);
            m_pBufferContext = NULL;
        }
    }
}

// Works out m_dwBufferBase, where the voice begins to play, dwOffset bytes behind the buffer's begin. The chip does not know addresses here but
// counts by its own table of pages.
void CMcpxBuffer::SetBufferBase(DWORD dwOffset)
{
    DWORD dwPage;
    AutoIrql();

    if(m_pSettings->m_dwFlags & (DSBCAPS_FXIN | DSBCAPS_FXIN2)) {
        dwOffset = (DWORD)m_pSettings->m_pvBufferData & (MCPX_PAGE_SIZE - 1);
        dwPage = MCPX_MIXBIN_PAGE;
    } else {
        dwOffset += (DWORD)m_pSettings->m_pvBufferData & (MCPX_PAGE_SIZE - 1);
        dwPage = m_pBufferContext->wFirstPage + (dwOffset >> 12);
        dwOffset &= MCPX_PAGE_SIZE - 1;
    }
    m_dwBufferBase = (dwPage << 12) | dwOffset;
}

// The settings hold a new sound. With DSBCAPS_LOCDEFER the hardware voices wait for Play.
HRESULT CMcpxBuffer::SetBufferData(void)
{
    HRESULT hr = DS_OK;

    m_dwStoppedPosition = 0;
    if(!(m_pSettings->m_dwFlags & DSBCAPS_LOCDEFER)) {
        hr = ActivateBuffer();
    }
    return hr;
}

// Lets go of the sound before the settings free or change it. fChanging: a new one follows, so the hardware voices can stay.
HRESULT CMcpxBuffer::ReleaseBufferData(BOOL fChanging)
{
    if(!fChanging && (m_pSettings->m_dwFlags & DSBCAPS_LOCDEFER)) {
        DeactivateBuffer();
    } else {
        DetachBuffer();
    }
    m_dwStoppedPosition = 0;
    return DS_OK;
}

// Another part of the buffer is to be played. A buffer that plays begins at once with the new part.
HRESULT CMcpxBuffer::SetPlayRegion(void)
{
    HRESULT hr = DS_OK;
    DWORD dwFlags;

    m_dwStoppedPosition = 0;
    if(m_dwStatus & MCPX_VOICE_ATTACHED) {
        SetBufferBase(m_pSettings->m_dwPlayStart);
    }
    if(VOICE_IS_PLAYING()) {
        dwFlags = DSBPLAY_FROMSTART;
        if(m_dwStatus & MCPX_VOICE_LOOPING) {
            dwFlags |= DSBPLAY_LOOPING;
        }
        hr = Play(dwFlags);
    }
    return hr;
}

// Another loop. A buffer that plays goes on where it is.
HRESULT CMcpxBuffer::SetLoopRegion(void)
{
    HRESULT hr = DS_OK;

    if(VOICE_IS_PLAYING()) {
        hr = Play((m_dwStatus & MCPX_VOICE_LOOPING) ? DSBPLAY_LOOPING : 0);
    }
    return hr;
}

// Plays at a time; at once if that is 0 or over already.
HRESULT CMcpxBuffer::Play(REFERENCE_TIME rtTimeStamp, DWORD dwFlags)
{
    HRESULT hr = DS_OK;

    if(!rtTimeStamp || !ScheduleDeferredCommand(MCPX_COMMAND_PLAY, rtTimeStamp, dwFlags)) {
        hr = Play(dwFlags);
    }
    return hr;
}

// dwFlags: DSBPLAY_... A buffer that was stopped goes on where it stood; with DSBPLAY_FROMSTART or DSBPLAY_SYNCHPLAYBACK it begins at its first
// sample. On one that plays already this only takes over the loop, or with DSBPLAY_FROMSTART begins again.
HRESULT CMcpxBuffer::Play(DWORD dwFlags)
{
    HRESULT hr;
    DWORD dwPosition;

    if(m_pSettings->m_dwFlags & (DSBCAPS_SUBMIXMASK | DSBCAPS_FXIN2)) {
        dwFlags = DSBPLAY_LOOPING;
    }

    hr = ActivateBuffer();

    if(SUCCEEDED(hr)) {
        if((dwFlags & DSBPLAY_SYNCHPLAYBACK) && !(m_dwStatus & (MCPX_VOICE_ON | MCPX_VOICE_PAUSE_SYNCH))) {
            hr = PauseVoice(MCPX_VOICE_PAUSE_SYNCH);
        }
    }

    if(SUCCEEDED(hr)) {
        if(m_pSettings->m_dwFlags & DSBCAPS_MIXIN) {
            VoiceOn();
        } else {
            if(!(dwFlags & DSBPLAY_FROMSTART) && !(m_dwStatus & (MCPX_VOICE_ON | MCPX_VOICE_PAUSE_MASK))) {
                dwPosition = m_dwStoppedPosition;
            } else {
                dwPosition = 0;
            }
            m_dwStoppedPosition = 0;

            if(dwPosition) {
                PlayFromPosition(dwPosition, dwFlags);
            } else {
                PlayFromStart(dwFlags);
            }

            if(m_pSettings->m_dwNotifyCount) {
                ScheduleDeferredCommand(MCPX_COMMAND_NOTIFY, 0, 0);
            }
        }
    }
    return hr;
}

// Gives the chip begin, end and loop, and puts the voice into its list. A voice that is in the list already plays on with the new values; only
// DSBPLAY_FROMSTART sets it back to its first sample.
void CMcpxBuffer::PlayFromStart(DWORD dwFlags)
{
    DWORD dwLoopStart;
    DWORD dwEnd;
    DWORD dwVoiceSize;
    DWORD i;
    CIrql Irql;

    Irql.Raise();

    if(dwFlags & DSBPLAY_LOOPING) {
        m_dwCfgFmt |= NV_VOICE_CFG_FMT_LOOP;
        dwLoopStart = BytesToSamples(m_pSettings->m_dwLoopStart);
        dwEnd = BytesToSamples(m_pSettings->m_dwLoopStart + m_pSettings->m_dwLoopLength);
        OrStatus(&m_dwStatus, MCPX_VOICE_LOOPING);
    } else {
        m_dwCfgFmt &= ~NV_VOICE_CFG_FMT_LOOP;
        dwLoopStart = 0;
        dwEnd = BytesToSamples(m_pSettings->m_dwPlayLength);
        AndStatus(&m_dwStatus, ~MCPX_VOICE_LOOPING);
    }
    dwEnd--;                                            // the chip wants the number of the last sample
    // the samples of all channels lie one behind the other; each hardware voice begins two channels further on
    dwVoiceSize = m_pSettings->m_fmt.wBitsPerSample * 2 / 8;

    MCPX_WAIT_PIO(m_bVoiceCount * 8);

    for(i = 0; i < m_bVoiceCount; i++) {
        MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
        MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_BUF_BASE) = m_dwBufferBase + i * dwVoiceSize;
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_BUF_EBO) = dwEnd;
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_BUF_LBO) = dwLoopStart;
        if(dwFlags & DSBPLAY_FROMSTART) {
            MCPX_REG(NV1BA0_PIO_SET_VOICE_BUF_CBO) = 0;
        }
        MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
    }

    Irql.Lower();

    VoiceOn();
    RemoveDeferredCommand(MCPX_COMMAND_VOICE_OFF);
}

// The chip begins every voice at its first sample. So the voice first plays the sound's first samples, 0 to 32, in a loop at the lowest volume. When
// the chip has begun with it, it gets the real end and loop, and then its place and its volume.
void CMcpxBuffer::PlayFromPosition(DWORD dwPosition, DWORD dwFlags)
{
    MCPX_VOICE_VOLUME Volumes;
    DWORD i;
    CIrql Irql;

    memset(&Volumes, 0xff, sizeof(Volumes));            // every volume 0xfff, silent

    Irql.Raise();
    m_dwCfgFmt |= NV_VOICE_CFG_FMT_LOOP;
    MCPX_WAIT_PIO(m_bVoiceCount * 10);

    for(i = 0; i < m_bVoiceCount; i++) {
        MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
        MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_FMT) = GetCfgFmt(i);
        MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLA) = Volumes.TarVOLA[i];
        MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLB) = Volumes.TarVOLB[i];
        MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLC) = Volumes.TarVOLC[i];
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_BUF_BASE) = m_dwBufferBase;
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_BUF_EBO) = MCPX_SAMPLES_PER_FRAME;
        MCPX_REG(NV1BA0_PIO_SET_VOICE_CFG_BUF_LBO) = 0;
        MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
    }
    Irql.Lower();

    VoiceOn();
    while(McpxGetVoice(m_ahVoices[m_bVoiceCount - 1])->dwParState & NV_VOICE_PAR_STATE_NEW_VOICE);

    PlayFromStart(dwFlags);

    Irql.Raise();
    ConvertVolumeValues(&Volumes);
    dwPosition = BytesToSamples(dwPosition);
    MCPX_WAIT_PIO(m_bVoiceCount * 7);

    for(i = 0; i < m_bVoiceCount; i++) {
        MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
        MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
        MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLA) = Volumes.TarVOLA[i];
        MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLB) = Volumes.TarVOLB[i];
        MCPX_REG(NV1BA0_PIO_SET_VOICE_TAR_VOLC) = Volumes.TarVOLC[i];
        MCPX_REG(NV1BA0_PIO_SET_VOICE_BUF_CBO) = dwPosition;
        MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
    }
    Irql.Lower();
}

// dwFlags: DSBSTOPEX_...; 0 stops at once and remembers the place for the next Play. The program can only ask for 0 here: IDirectSoundBuffer_StopEx
// is not in it.
HRESULT CMcpxBuffer::Stop(DWORD dwFlags)
{
    HRESULT hr = DS_OK;

    if(VOICE_IS_PLAYING()) {
        if(dwFlags & DSBSTOPEX_ENVELOPE) {
            if((dwFlags & DSBSTOPEX_RELEASEWAVEFORM) && (m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON | MCPX_VOICE_LOOPING)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON | MCPX_VOICE_LOOPING)) {
                hr = Play(0);                           // takes the loop away: the sound goes on to its end
            }
            if(SUCCEEDED(hr)) {
                ReleaseVoice();
            }
        } else {
            if(!(m_pSettings->m_dwFlags & (DSBCAPS_SUBMIXMASK | DSBCAPS_FXIN2))) {
                GetCurrentPosition(&m_dwStoppedPosition, NULL);
            }
            VoiceOff(FALSE);
            ServiceNotifies();
            if(m_pSettings->m_dwFlags & DSBCAPS_LOCDEFER) {
                ScheduleDeferredCommand(MCPX_COMMAND_VOICE_OFF, 0, 0);
            }
        }
    }
    return hr;
}

// dwPause: DSBPAUSE_... Counts only for a buffer that plays.
// BUG (original): for any other hr is never set, and the caller gets a number without a meaning. The game does not look at it.
HRESULT CMcpxBuffer::Pause(DWORD dwPause)
{
    HRESULT hr;
    AutoIrql();

    if(VOICE_IS_PLAYING()) {
        if(dwPause == DSBPAUSE_RESUME) {
            hr = PauseVoice(m_dwStatus & ~(MCPX_VOICE_PAUSE | MCPX_VOICE_PAUSE_SYNCH));
        } else if(dwPause == DSBPAUSE_PAUSE) {
            hr = PauseVoice((m_dwStatus & ~MCPX_VOICE_PAUSE_SYNCH) | MCPX_VOICE_PAUSE);
        } else if(dwPause == DSBPAUSE_SYNCHPLAYBACK) {
            hr = PauseVoice((m_dwStatus & ~MCPX_VOICE_PAUSE) | MCPX_VOICE_PAUSE_SYNCH);
        } else {
            hr = DSERR_GENERIC;
        }
    }
    return hr;
}

// *pdwStatus: DSBSTATUS_... A paused buffer is PAUSED and not PLAYING. One that was told to stop still counts as PLAYING until the chip has let go of it.
HRESULT CMcpxBuffer::GetStatus(LPDWORD pdwStatus)
{
    DWORD dwStatus = m_dwStatus;

    if((dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
        if(dwStatus & MCPX_VOICE_PAUSE_MASK) {
            *pdwStatus = DSBSTATUS_PAUSED;
        } else {
            *pdwStatus = DSBSTATUS_PLAYING;
        }
        if(dwStatus & MCPX_VOICE_LOOPING) {
            *pdwStatus |= DSBSTATUS_LOOPING;
        }
    } else {
        *pdwStatus = ((dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_OFF_PENDING)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_OFF_PENDING)) ? DSBSTATUS_PLAYING : 0;
    }
    return DS_OK;
}

// Where the buffer plays, and from where on it is safe to write new sound, in bytes; either can be NULL. A buffer that does not play stands where
// Stop left off.
// BUG (original): in a loop that does not begin at 0 the write cursor comes out wrong, because the loop's begin is added but not taken off before the
// division. Nothing in this program asks for the write cursor.
HRESULT CMcpxBuffer::GetCurrentPosition(LPDWORD pdwPlayCursor, LPDWORD pdwWriteCursor)
{
    DWORD dwPlayCursor;
    DWORD dwWriteCursor;
    AutoIrql();

    if(VOICE_IS_PLAYING()) {
        dwPlayCursor = GetPosition();
        if(pdwPlayCursor) {
            *pdwPlayCursor = dwPlayCursor;
        }
        if(pdwWriteCursor) {
            // a guess: the chip has read this far ahead
            dwWriteCursor = SamplesToBytes(MCPX_SAMPLES_PER_FRAME);
            if(dwWriteCursor < m_pSettings->m_fmt.nBlockAlign) {
                dwWriteCursor = m_pSettings->m_fmt.nBlockAlign;
            }
            *pdwWriteCursor = dwWriteCursor + dwPlayCursor;

            if((m_dwStatus & MCPX_VOICE_LOOPING) && dwPlayCursor >= m_pSettings->m_dwLoopStart && dwPlayCursor < m_pSettings->m_dwLoopStart + m_pSettings->m_dwLoopLength) {
                *pdwWriteCursor %= m_pSettings->m_dwLoopLength;
                *pdwWriteCursor += m_pSettings->m_dwLoopStart;
            } else {
                *pdwWriteCursor %= m_pSettings->m_dwBufferSize;
            }
        }
    } else {
        if(pdwPlayCursor) {
            *pdwPlayCursor = m_dwStoppedPosition;
        }
        if(pdwWriteCursor) {
            *pdwWriteCursor = m_dwStoppedPosition;
        }
    }
    return DS_OK;
}

// Is the sound at its end? Then the voice stops. Returns TRUE in that case.
BOOL CMcpxBuffer::ServiceVoiceInterrupt(void)
{
    BOOL fDone = m_Notifier.GetStatus(MCPX_VOICE_NOTIFIER_OFF);

    if(fDone) {
        m_Notifier.SetStatus(MCPX_VOICE_NOTIFIER_OFF, MCPX_NOTIFIER_STATUS_IN_PROGRESS);
        VoiceOff(FALSE);
        if(m_pSettings->m_dwFlags & DSBCAPS_LOCDEFER) {
            ScheduleDeferredCommand(MCPX_COMMAND_VOICE_OFF, 0, 0);
        }
    }
    return fDone;
}

// Sets the events of all places that the sound has passed since the last time. If it stands before the place of last time, the loop has gone round:
// first come the events up to the loop's end, then those from its begin on. Once the voice is off, the events for the end follow.
void CMcpxBuffer::ServiceNotifies(void)
{
    DWORD dwStart;
    DWORD dwEnd;
    DWORD dwPosition;

    if(m_pSettings->m_dwNotifyCount) {
        if(m_dwCfgFmt & NV_VOICE_CFG_FMT_LOOP) {
            dwStart = m_pSettings->m_dwLoopStart;
            dwEnd = m_pSettings->m_dwLoopStart + m_pSettings->m_dwLoopLength;
        } else {
            dwStart = 0;
            dwEnd = m_pSettings->m_dwPlayLength;
        }

        GetCurrentPosition(&dwPosition, NULL);

        if(dwPosition > m_dwNotifyPosition || m_dwNotifyPosition > dwEnd) {
            SignalNotifies(dwPosition, TRUE);
        } else if(dwPosition < m_dwNotifyPosition) {
            SignalNotifies(dwEnd, TRUE);
            m_dwNotify = 0;
            SignalNotifies(dwStart, FALSE);
            SignalNotifies(dwPosition, TRUE);
        }

        if(!(m_dwStatus & (MCPX_VOICE_ON | MCPX_VOICE_OFF_PENDING))) {
            RemoveDeferredCommand(MCPX_COMMAND_NOTIFY);
            SignalStopNotifies();
        }
    }
}

// Goes on in the list of events, which is sorted by place, up to dwPosition. fSignal FALSE: passes them over without setting them.
void CMcpxBuffer::SignalNotifies(DWORD dwPosition, BOOL fSignal)
{
    const DSBPOSITIONNOTIFY *pNotify;

    while(m_dwNotify < m_pSettings->m_dwNotifyCount) {
        pNotify = &m_pSettings->m_paNotifies[m_dwNotify];

        if(pNotify->dwOffset == DSBPN_OFFSETSTOP || pNotify->dwOffset >= dwPosition) {
            break;
        }
        if(fSignal) {
            NtSetEvent(pNotify->hEventNotify, NULL);
        }
        m_dwNotify++;
    }
    m_dwNotifyPosition = dwPosition;
}

// The events for the end (DSBPN_OFFSETSTOP) stand last in the list, because their number is the largest.
void CMcpxBuffer::SignalStopNotifies(void)
{
    DWORD i;

    for(i = m_pSettings->m_dwNotifyCount; i > 0; i--) {
        if(m_pSettings->m_paNotifies[i - 1].dwOffset != DSBPN_OFFSETSTOP) {
            break;
        }
        NtSetEvent(m_pSettings->m_paNotifies[i - 1].hEventNotify, NULL);
    }
}

// Each command exists once, so a second call before the first was run changes its time and its context. Returns FALSE if the time is over already.
BOOL CMcpxBuffer::ScheduleDeferredCommand(DWORD dwCommand, REFERENCE_TIME rtTimeStamp, DWORD dwContext)
{
    CMcpxDeferredCommand *pCommand = &m_aCommands[dwCommand];

    pCommand->rtTimeStamp = rtTimeStamp;
    pCommand->dwContext = dwContext;
    return m_pMcpxApu->ScheduleDeferredCommand(pCommand);
}

void CMcpxBuffer::RemoveDeferredCommand(DWORD dwCommand)
{
    m_pMcpxApu->RemoveDeferredCommand(&m_aCommands[dwCommand]);
}

// Runs a command that was put off: from the timer or from DirectSoundDoWork (CMcpxAPU).
void CMcpxBuffer::ServiceDeferredCommand(DWORD dwCommand, DWORD dwContext)
{
    switch(dwCommand) {
    case MCPX_COMMAND_CHECK_VOICE_OFF:
        CheckVoiceOff();
        break;
    case MCPX_COMMAND_VOICE_OFF:
        ServiceVoiceOff();
        break;
    case MCPX_COMMAND_NOTIFY:
        ServiceNotifies();
        break;
    case MCPX_COMMAND_PLAY:
        Play(dwContext);
        break;
    case MCPX_COMMAND_STOP:
        Stop(dwContext);
        break;
    case MCPX_COMMAND_PAUSE:
        Pause(dwContext);
        break;
    }
}

// A buffer with DSBCAPS_LOCDEFER gives everything back once the chip has let go of it. Until then the command stays on the list.
void CMcpxBuffer::ServiceVoiceOff(void)
{
    if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        if(!(m_dwStatus & (MCPX_VOICE_ON | MCPX_VOICE_OFF_PENDING))) {
            DeactivateBuffer();
        }
    } else {
        RemoveDeferredCommand(MCPX_COMMAND_VOICE_OFF);
    }
}
