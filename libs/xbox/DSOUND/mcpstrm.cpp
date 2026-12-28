/* DirectSound, mcpstrm.cpp: a stream on the sound chip. The program hands over packets; the chip plays them from two lists of pieces that take turns,
   and the packets are given back when they have been played.
   The way of a packet: SubmitPacket takes a free entry for it and puts it on m_lstWaiting; ServiceLists fills an empty list from there (FillList,
   SubmitList). When the chip has played a list, it writes the list's notifier; the interrupt's DPC comes to ServiceVoiceInterrupt, which empties the
   list and fills it again. The packets go on m_lstDone, and DirectSoundDoWork gives them back to the program (ServiceDonePackets), by a callback or
   an event.
   If no packet waits when the last list ends, the voice pauses (STARVED) until the next one comes; after Discontinuity it stops instead.
   Two users: the game's streams (its pc/sound/sound_stream.cpp) and the sound of the films. Both ask only for DSSTREAMFLUSHEX_ASYNC and set no flags,
   so the fading out and DSSTREAMCAPS_... are not used.
   0x1b589d to 0x1b667a. The public descriptions give the names of the packet, its states and the flags; the other names are ours. */
#include "segments.h"
#include "dsapi.h"
#include "mcpx.h"

using namespace DirectSound;

#define VOICE_IS_PLAYING() (((BYTE)m_dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON))
#define OTHER_LIST(dwList) (((dwList) - 1) & 1)         /* 0 and 1 change places */

/* what a stream uses the number of MCPX_COMMAND_PLAY for: gives all packets back once the voice is off */
#define STREAM_COMMAND_FLUSH MCPX_COMMAND_PLAY

/* flags of FlushEx */
#define DSSTREAMFLUSHEX_ASYNC 0x00000001                /* stops at once, but gives the packets back only with a later DirectSoundDoWork */
#define DSSTREAMFLUSHEX_ENVELOPE 0x00000002             /* the same after fading out */
#define DSSTREAMFLUSHEX_ENVELOPE2 0x00000004            /* fades out while the packets play on; the stream then reports DSSTREAMSTATUS_ENVELOPECOMPLETE */

/* flags of the voice */
#define DSSTREAMCAPS_ACCURATENOTIFY 0x40000000          /* one packet in a list, so that each is given back at its own end */
#define DSSTREAMCAPS_20000000 0x20000000                /* ours. One packet in a list too, but given back by DirectSoundDoWork as usual */

/* what ServiceLists has done */
#define LIST_COMPLETED 0x00000001
#define LIST_SUBMITTED 0x00000002

/* The pieces of all streams stand in one table of the chip (MCPX_MEMORY_VP_PACKETS): for each hardware voice two lists of 16. A piece is a physical
   address and a length in samples. */
#define NV1BA0_PIO_SET_CURRENT_SSL 0x20190              /* which 64 pieces the next registers mean */
#define NV_SSL_GROUP 0x003fffc0                         /* the two parts of a piece's number: which 64, and which of them */
#define NV_SSL_PLACE 0x0000003f
#define NV1BA0_PIO_SET_SSL_SEGMENT_OFFSET 0x20600       /* the address of piece 0; eight bytes on, that of piece 1 */
#define NV1BA0_PIO_SET_SSL_SEGMENT_LENGTH 0x20604
#define NV_SSL_MAX_SAMPLES 0xffff                       /* the length stands in the lower half */
#define NV1BA0_PIO_SET_VOICE_SSL_A 0x20320              /* hands the voice its first list, and its second */
#define NV1BA0_PIO_SET_VOICE_SSL_B 0x2035c
#define NV_VOICE_SSL_BASE 0x00ffff00                    /* the number of the list's first piece; it is a multiple of 16, so the list's number goes in 12 bits up */
#define NV_VOICE_SSL_BASE_SHIFT 12
#define NV_VOICE_SSL_COUNT 0x000000ff                   /* how many pieces it has */

/* the upper half of a piece's length */
#define NV_SSL_FORMAT_CONTAINER 17:16
#define NV_SSL_FORMAT_CONTAINER_8 0
#define NV_SSL_FORMAT_CONTAINER_16 1
#define NV_SSL_FORMAT_CONTAINER_ADPCM 2
#define NV_SSL_FORMAT_CONTAINER_32 3
#define NV_SSL_FORMAT_SAMPLES_PER_BLOCK 22:18
#define NV_SSL_FORMAT_STEREO 0x00800000

/* Tells the program that the packet is on its way. */
__inline void __stdcall StartPacket(LPCXMEDIAPACKET pPacket)
{
    if(pPacket->pdwCompletedSize) {
        *pPacket->pdwCompletedSize = 0;
    }
    if(pPacket->pdwStatus) {
        *pPacket->pdwStatus = XMEDIAPACKET_STATUS_PENDING;
    }
}

/* Tells the program that the library is done with the packet: size and status, then the callback, or without one the event. */
__inline void __stdcall EndPacket(LPCXMEDIAPACKET pPacket, DWORD dwCompletedSize, LPFNXMEDIAOBJECTCALLBACK pfnCallback, LPVOID pvContext, DWORD dwStatus)
{
    if(pPacket->pdwCompletedSize) {
        *pPacket->pdwCompletedSize = dwCompletedSize;
    }
    if(pPacket->pdwStatus) {
        *pPacket->pdwStatus = dwStatus;
    }
    if(pfnCallback) {
        pfnCallback(pvContext, pPacket->pContext, dwStatus);
    } else if(pPacket->hCompletionEvent) {
        NtSetEvent(pPacket->hCompletionEvent, NULL);
    }
}

/* Moves the first entry of one list to the end of another and returns it; returns the head of the first list if that is empty. */
__inline PLIST_ENTRY __stdcall MoveFirstToTail(PLIST_ENTRY ListHead, PLIST_ENTRY FromHead)
{
    PLIST_ENTRY Entry = FromHead->Flink;

    if(Entry != FromHead) {
        MoveToTail(ListHead, Entry);
    }
    return Entry;
}

CMcpxStream::CMcpxStream(CMcpxAPU *pMcpxApu, CDirectSoundStreamSettings *pSettings) : CMcpxVoiceClient(pMcpxApu, pSettings)
{
    DWORD i;

    m_pSettings = ADDREF(pSettings);

    InitializeListHead(&m_lstFree);
    InitializeListHead(&m_lstWaiting);
    InitializeListHead(&m_lstDone);
    for(i = 0; i < NUMELMS(m_aLists); i++) {
        InitializeListHead(&m_aLists[i].lstPackets);
    }
    for(i = 0; i < NUMELMS(m_aCommands); i++) {
        m_aCommands[i].dwCommand = i;
        InitializeListHead(&m_aCommands[i].le);
        m_aCommands[i].pVoice = this;
    }
    m_aCommands[MCPX_COMMAND_CHECK_VOICE_OFF].dwFlags |= DEFERRED_COMMAND_LOW | DEFERRED_COMMAND_PERSIST;
    m_aCommands[MCPX_COMMAND_VOICE_OFF].dwFlags |= DEFERRED_COMMAND_LOW;
    m_aCommands[MCPX_COMMAND_NOTIFY].dwFlags |= DEFERRED_COMMAND_LOW | DEFERRED_COMMAND_PERSIST;
    m_aCommands[STREAM_COMMAND_FLUSH].dwFlags |= DEFERRED_COMMAND_LOW | DEFERRED_COMMAND_PERSIST;

    OrStatus(&m_dwStatus, MCPX_VOICE_PERSIST);
}

/* All packets go back to the program first. */
CMcpxStream::~CMcpxStream(void)
{
    DWORD i;

    for(i = 0; i < NUMELMS(m_aCommands); i++) {
        RemoveDeferredCommand(i);
    }
    Flush(FALSE);
    DeactivateStream();
    RELEASE(m_pSettings);
    MEMFREE(m_paPackets);
}

/* Allocates the entries for as many packets as the program asked for. */
HRESULT CMcpxStream::Initialize(void)
{
    HRESULT hr;
    DWORD i;

    hr = CMcpxVoiceClient::Initialize(TRUE);
    if(SUCCEEDED(hr)) {
        hr = HRFROMP(m_paPackets = MEMALLOC(CMcpxStreamPacket, m_pSettings->m_dwMaxAttachedPackets));
    }
    if(SUCCEEDED(hr)) {
        for(i = 0; i < m_pSettings->m_dwMaxAttachedPackets; i++) {
            AppendToList(&m_lstFree, &m_paPackets[i].le);
        }
        if(!(m_pSettings->m_dwFlags & DSBCAPS_LOCDEFER)) {
            hr = ActivateVoice();
        }
    }
    return hr;
}

// All packets are given back first. Besides the voice's own format the pieces have one too, because they say themselves how their samples lie.
HRESULT CMcpxStream::SetFormat(void)
{
    HRESULT hr;
    BOOL fActive;

    if(fActive = m_dwStatus & MCPX_VOICE_ACTIVE) {
        Flush(FALSE);
        if((BYTE)(((m_pSettings->m_fmt.nChannels - 1) >> 1) + 1) != m_bVoiceCount) {
            DeactivateStream();
        }
    }

    hr = CMcpxVoiceClient::SetFormat();

    if(SUCCEEDED(hr)) {
        switch(m_pSettings->m_fmt.wFormatTag) {
        case WAVE_FORMAT_PCM:
            switch(m_pSettings->m_fmt.wBitsPerSample) {
            case 8:
                MCPX_SET_REG_FIELD(m_dwPieceFormat, NV_SSL_FORMAT_CONTAINER_8, NV_SSL_FORMAT_CONTAINER);
                break;
            case 16:
                MCPX_SET_REG_FIELD(m_dwPieceFormat, NV_SSL_FORMAT_CONTAINER_16, NV_SSL_FORMAT_CONTAINER);
                break;
            case 32:
                MCPX_SET_REG_FIELD(m_dwPieceFormat, NV_SSL_FORMAT_CONTAINER_32, NV_SSL_FORMAT_CONTAINER);
                break;
            }
            break;
        case WAVE_FORMAT_XBOX_ADPCM:
            MCPX_SET_REG_FIELD(m_dwPieceFormat, NV_SSL_FORMAT_CONTAINER_ADPCM, NV_SSL_FORMAT_CONTAINER);
            break;
        }

        MCPX_SET_REG_FIELD(m_dwPieceFormat, m_pSettings->m_fmt.nChannels - 1, NV_SSL_FORMAT_SAMPLES_PER_BLOCK);

        if(m_pSettings->m_fmt.nChannels > 1) {
            m_dwPieceFormat |= NV_SSL_FORMAT_STEREO;
        } else {
            m_dwPieceFormat &= ~NV_SSL_FORMAT_STEREO;
        }

        if(fActive) {
            hr = ActivateVoice();
        }
    }
    return hr;
}

/* ---------------------------------------------------------------- what the program asks for */
// *pdwStatus: DSSTREAMSTATUS_... Every packet that is not given back yet takes an entry; READY means that one is free.
HRESULT CMcpxStream::GetStatus(LPDWORD pdwStatus)
{
    DWORD dwStatus = m_dwStatus;

    if(!IsListEmpty(&m_lstFree)) {
        *pdwStatus = DSSTREAMSTATUS_READY;
    } else {
        *pdwStatus = 0;
    }

    if(dwStatus & MCPX_VOICE_ENVELOPE_COMPLETE) {
        *pdwStatus |= DSSTREAMSTATUS_ENVELOPECOMPLETE;
    }
    if((dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
        if(dwStatus & MCPX_VOICE_PAUSE_MASK) {
            *pdwStatus |= DSSTREAMSTATUS_PAUSED;
            if(dwStatus & MCPX_VOICE_PAUSE_STARVED) {
                *pdwStatus |= DSSTREAMSTATUS_STARVED;
            }
        } else {
            *pdwStatus |= DSSTREAMSTATUS_PLAYING;
        }
    } else if((dwStatus & (MCPX_VOICE_ACTIVE | MCPX_VOICE_OFF_PENDING)) == (MCPX_VOICE_ACTIVE | MCPX_VOICE_OFF_PENDING)) {
        *pdwStatus |= DSSTREAMSTATUS_PLAYING;
    }
    return DS_OK;
}

// Takes a packet and starts the stream if it does not play. The caller must have seen DSSTREAMSTATUS_READY: whether an entry is free is not checked
// here. The memory of the packet is locked and must stay as it is until the packet comes back.
HRESULT CMcpxStream::SubmitPacket(LPCXMEDIAPACKET pPacket)
{
    HRESULT hr;
    CMcpxStreamPacket *pEntry;
    CIrql Irql;

    StartPacket(pPacket);

    // the stream was about to end; now it goes on
    if(!(m_dwStatus & MCPX_VOICE_ENVELOPE_COMPLETE)) {
        AndStatus(&m_dwStatus, (WORD)~MCPX_VOICE_LAST_PACKET);
        RemoveDeferredCommand(STREAM_COMMAND_FLUSH);
        RemoveDeferredCommand(MCPX_COMMAND_VOICE_OFF);
    }

    hr = ActivateVoice();
    if(SUCCEEDED(hr)) {
        Irql.Raise();
        pEntry = (CMcpxStreamPacket *)RemoveEntryList(m_lstFree.Flink);
        Irql.Lower();

        pEntry->Packet = *pPacket;
        pPacket = &pEntry->Packet;
        pEntry->dwPosition = 0;
        pEntry->dwStatus = XMEDIAPACKET_STATUS_PENDING;
        MmLockUnlockBufferPages(pEntry->Packet.pvBuffer, pPacket->dwMaxSize, FALSE);

        Irql.Raise();
        InsertTailList(&m_lstWaiting, &pEntry->le);
        Irql.Lower();

        if(!(m_dwStatus & MCPX_VOICE_PAUSE_NOACTIVATE)) {
            ServiceLists();
        }
    }
    return hr;
}

// No packet follows on those handed over so far: the stream stops behind the last one instead of waiting for more.
HRESULT CMcpxStream::Discontinuity(void)
{
    HRESULT hr = DS_OK;

    if(HasPackets()) {
        OrStatus(&m_dwStatus, MCPX_VOICE_LAST_PACKET);
    } else {
        hr = Stop(DSSTREAMFLUSHEX_ASYNC);
    }
    return hr;
}

// dwPause: DSSTREAMPAUSE_... PAUSENOACTIVATE on a stream that plays already lets it go on.
HRESULT CMcpxStream::Pause(DWORD dwPause)
{
    HRESULT hr;

    if(dwPause == DSSTREAMPAUSE_RESUME) {
        if(m_dwStatus & MCPX_VOICE_PAUSE_NOACTIVATE) {
            m_dwStatus &= ~MCPX_VOICE_PAUSE_NOACTIVATE;
            ServiceLists();
        }
        hr = PauseVoice(m_dwStatus & ~(MCPX_VOICE_PAUSE | MCPX_VOICE_PAUSE_SYNCH));
    } else if(dwPause == DSSTREAMPAUSE_PAUSE) {
        hr = PauseVoice((m_dwStatus & ~MCPX_VOICE_PAUSE_SYNCH) | MCPX_VOICE_PAUSE);
    } else if(dwPause == DSSTREAMPAUSE_SYNCHPLAYBACK) {
        hr = PauseVoice((m_dwStatus & ~MCPX_VOICE_PAUSE) | MCPX_VOICE_PAUSE_SYNCH);
    } else if(dwPause == DSSTREAMPAUSE_PAUSENOACTIVATE) {
        if(VOICE_IS_PLAYING()) {
            hr = PauseVoice(m_dwStatus & ~(MCPX_VOICE_PAUSE | MCPX_VOICE_PAUSE_SYNCH));
        } else {
            m_dwStatus |= MCPX_VOICE_PAUSE_NOACTIVATE;
            hr = DS_OK;
        }
    } else {
        hr = DSERR_GENERIC;
    }
    return hr;
}

// Stops at a time; at once if that is 0 or over already.
HRESULT CMcpxStream::Stop(REFERENCE_TIME rtTimeStamp, DWORD dwFlags)
{
    HRESULT hr = DS_OK;

    if(!rtTimeStamp || !ScheduleDeferredCommand(MCPX_COMMAND_STOP, rtTimeStamp, dwFlags)) {
        hr = Stop(dwFlags);
    }
    return hr;
}

// dwFlags: DSSTREAMFLUSHEX_... Only asks the chip to stop. The packets come back when it has: then STREAM_COMMAND_FLUSH does its work.
HRESULT CMcpxStream::Stop(DWORD dwFlags)
{
    AutoIrql();

    if(VOICE_IS_PLAYING()) {
        if(dwFlags & (DSSTREAMFLUSHEX_ENVELOPE | DSSTREAMFLUSHEX_ENVELOPE2)) {
            if(dwFlags & DSSTREAMFLUSHEX_ENVELOPE2) {
                m_dwStatus |= MCPX_VOICE_ENVELOPE;
            } else {
                m_dwStatus &= ~MCPX_VOICE_ENVELOPE;
            }
            ReleaseVoice();
        } else {
            VoiceOff(FALSE);
        }
        if(!(dwFlags & DSSTREAMFLUSHEX_ENVELOPE2)) {
            ScheduleDeferredCommand(STREAM_COMMAND_FLUSH, 0, 0);
        }
    }
    return DS_OK;
}

/* Stops, waits for the chip and gives all packets back, those of the lists before those that waited. fKeepEnd: what was noted about the envelope's
   end stays. In a DPC the hardware voices (with DSBCAPS_LOCDEFER) and the packets are given back only by the next DirectSoundDoWork. */
void CMcpxStream::Flush(BOOL fKeepEnd)
{
    UCHAR bIrql = KeGetCurrentIrql();
    CIrql Irql;
    DWORD dwList;
    DWORD i;

    if(m_dwStatus & MCPX_VOICE_ACTIVE) {
        Irql.Raise();
        for(i = 0; i < NUMELMS(m_aCommands); i++) {
            RemoveDeferredCommand(i);
        }
        for(i = 0, dwList = m_dwCurrentList; i < NUMELMS(m_aLists); i++) {
            CompleteList(dwList, XMEDIAPACKET_STATUS_FLUSHED);
            dwList = OTHER_LIST(dwList);
        }
        m_dwCurrentList = 0;
        VoiceOff(FALSE);
        Irql.Lower();

        WaitForVoiceOff();
        CompletePackets(&m_lstWaiting, XMEDIAPACKET_STATUS_FLUSHED);

        if(m_pSettings->m_dwFlags & DSBCAPS_LOCDEFER) {
            if(bIrql == PASSIVE_LEVEL) {
                DeactivateStream();
            } else {
                ScheduleDeferredCommand(MCPX_COMMAND_VOICE_OFF, 0, 0);
            }
        }
        if(bIrql == PASSIVE_LEVEL) {
            ServiceDonePackets();
        } else {
            ScheduleDeferredCommand(MCPX_COMMAND_NOTIFY, 0, 0);
        }
    }
    if(!fKeepEnd) {
        m_dwStatus &= ~(MCPX_VOICE_ENVELOPE | MCPX_VOICE_ENVELOPE_COMPLETE);
    }
}

/* Stops, waits for the chip and gives the hardware voices back. */
void CMcpxStream::DeactivateStream(void)
{
    DWORD i;

    VoiceOff(TRUE);
    for(i = 0; i < NUMELMS(m_aCommands); i++) {
        if(m_aCommands[i].dwFlags & DEFERRED_COMMAND_LOW) {
            RemoveDeferredCommand(i);
        }
    }
    AndStatus(&m_dwStatus, MCPX_VOICE_KEPT_WHEN_OFF);
    DeactivateVoice();
}

/* ---------------------------------------------------------------- the two lists */
/* Puts as much of a packet into a list as it takes and returns how many bytes that were. A piece must lie in one stretch of the physical memory and
   have at most 65535 samples, so a packet can need several. A packet that is in the list as a whole moves from m_lstWaiting to the list; the rest of
   a cut one goes into the next list. */
DWORD CMcpxStream::FillList(DWORD dwList, CMcpxStreamPacket *pPacket)
{
    CMcpxStreamList *pList = &m_aLists[dwList];
    DWORD dwDone = 0;
    BYTE *pbData = (BYTE *)pPacket->Packet.pvBuffer;
    DWORD dwSize = pPacket->Packet.dwMaxSize;
    DWORD dwMaxPiece;
    DWORD dwPiece;
    DWORD dwAddress;
    DWORD dwSamples;
    DWORD dwVoiceBytes;
    DWORD dwEntry;
    DWORD dwPlace;
    DWORD dwLength;
    DWORD i;

    if(pPacket->dwPosition) {
        pbData += pPacket->dwPosition;
        dwSize -= pPacket->dwPosition;
    }
    dwMaxPiece = SamplesToBytes(NV_SSL_MAX_SAMPLES);

    while(dwDone < dwSize) {
        if(pList->dwPieceCount >= MCPX_STREAM_LIST_PIECES) {
            break;
        }
        dwAddress = CMcpxCore::GetPhysicalAddress(pbData + dwDone, min(dwSize - dwDone, dwMaxPiece), NULL, &dwPiece);
        dwSamples = BytesToSamples(dwPiece);
        dwPiece = SamplesToBytes(dwSamples);
        if(!dwSamples) {
            break;                                      // less than one block of the format
        }

        // Each hardware voice plays two channels; the samples of all channels lie one behind the other.
        dwVoiceBytes = m_pSettings->m_fmt.wBitsPerSample * 2 / 8;
        MCPX_WAIT_PIO(m_bVoiceCount * 3);
        for(i = 0; i < m_bVoiceCount; i++) {
            dwEntry = (m_ahVoices[i] * MCPX_STREAM_LISTS + dwList) * MCPX_STREAM_LIST_PIECES + pList->dwPieceCount;
            dwPlace = dwEntry & NV_SSL_PLACE;
            dwLength = (m_dwPieceFormat & 0xffff0000) | dwSamples;
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_SSL) = dwEntry & NV_SSL_GROUP;
            MCPX_REG(NV1BA0_PIO_SET_SSL_SEGMENT_OFFSET + dwPlace * 8) = dwAddress;
            MCPX_REG(NV1BA0_PIO_SET_SSL_SEGMENT_LENGTH + dwPlace * 8) = dwLength;
            dwAddress += dwVoiceBytes;
        }

        dwDone += dwPiece;
        pList->dwBytes += dwPiece;
        pList->dwPieceCount++;
    }

    if(dwDone >= dwSize) {
        MoveToTail(&pList->lstPackets, &pPacket->le);
    } else {
        pPacket->dwPosition += dwDone;
    }
    return dwDone;
}

/* Hands a filled list to the chip and sees to it that the voice plays. */
void CMcpxStream::SubmitList(DWORD dwList)
{
    DWORD dwBase;
    DWORD i;

    MCPX_WAIT_PIO(m_bVoiceCount * 2);
    for(i = 0; i < m_bVoiceCount; i++) {
        dwBase = (((m_ahVoices[i] * MCPX_STREAM_LISTS + dwList) << NV_VOICE_SSL_BASE_SHIFT) & NV_VOICE_SSL_BASE) | (m_aLists[dwList].dwPieceCount & NV_VOICE_SSL_COUNT);
        MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
        if(!dwList) {
            MCPX_REG(NV1BA0_PIO_SET_VOICE_SSL_A) = dwBase;
        } else {
            MCPX_REG(NV1BA0_PIO_SET_VOICE_SSL_B) = dwBase;
        }
    }

    m_Notifier.SetStatus(dwList, MCPX_NOTIFIER_STATUS_IN_PROGRESS);
    if(!m_dwActiveLists++) {
        m_dwCurrentList = dwList;
    }
    if(!(m_pSettings->m_dwFlags & DSSTREAMCAPS_ACCURATENOTIFY)) {
        ScheduleDeferredCommand(MCPX_COMMAND_NOTIFY, 0, 0);
    }
    VoiceOn();
    PauseVoice(m_dwStatus & ~MCPX_VOICE_PAUSE_STARVED);
}

/* Fills a list from the waiting packets if it is empty. Returns TRUE if the chip has got it. */
BOOL CMcpxStream::ServiceList(DWORD dwList)
{
    BOOL fFilled = FALSE;

    if(!m_aLists[dwList].dwPieceCount) {
        while(m_aLists[dwList].dwPieceCount < MCPX_STREAM_LIST_PIECES && !IsListEmpty(&m_lstWaiting)) {
            if(!FillList(dwList, (CMcpxStreamPacket *)m_lstWaiting.Flink)) {
                break;
            }
            fFilled = TRUE;
            if(m_pSettings->m_dwFlags & (DSSTREAMCAPS_ACCURATENOTIFY | DSSTREAMCAPS_20000000)) {
                break;
            }
        }
        if(fFilled) {
            SubmitList(dwList);
        }
    }
    return fFilled;
}

/* Empties a list that the chip has played or that is given up, here and in the chip. Its packets go on m_lstDone with this status. */
void CMcpxStream::CompleteList(DWORD dwList, DWORD dwStatus)
{
    DWORD i;
    DWORD dwBase;
    AutoIrql();

    if(m_aLists[dwList].dwPieceCount) {
        MCPX_WAIT_PIO(m_bVoiceCount * 2);
        for(i = 0; i < m_bVoiceCount; i++) {
            dwBase = ((m_ahVoices[i] * MCPX_STREAM_LISTS + dwList) << NV_VOICE_SSL_BASE_SHIFT) & NV_VOICE_SSL_BASE;         // no pieces
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = m_ahVoices[i];
            if(!dwList) {
                MCPX_REG(NV1BA0_PIO_SET_VOICE_SSL_A) = dwBase;
            } else {
                MCPX_REG(NV1BA0_PIO_SET_VOICE_SSL_B) = dwBase;
            }
        }
        CompletePackets(&m_aLists[dwList].lstPackets, dwStatus);
        m_aLists[dwList].dwBytes = 0;
        m_aLists[dwList].dwPieceCount = 0;
        m_dwActiveLists--;
        m_dwCurrentList = OTHER_LIST(m_dwCurrentList);
    }
}

/* Takes back what has been played and fills up again, until neither goes any further. Returns LIST_... */
DWORD CMcpxStream::ServiceLists(void)
{
    DWORD dwResult = 0;
    BOOL fAgain = TRUE;
    DWORD dwList;
    DWORD i;
    AutoIrql();

    do {
        dwList = m_dwCurrentList;
        for(i = 0; i < NUMELMS(m_aLists); i++) {
            if(!m_Notifier.GetStatus(dwList)) {
                break;
            }
            CompleteList(dwList, XMEDIAPACKET_STATUS_SUCCESS);
            dwResult |= LIST_COMPLETED;
            // what the chip writes into this byte is not known; 0 is taken for the end of the envelope
            if((m_dwStatus & MCPX_VOICE_ENVELOPE) && !m_Notifier.GetInfo(dwList)) {
                m_dwStatus &= ~MCPX_VOICE_ENVELOPE;
                m_dwStatus |= MCPX_VOICE_ENVELOPE_COMPLETE;
            }
            dwList = OTHER_LIST(dwList);
        }

        if(m_dwStatus & MCPX_VOICE_ENVELOPE_COMPLETE) {
            break;
        }

        dwList = (m_dwActiveLists + m_dwCurrentList) & 1;
        for(i = 0; i < NUMELMS(m_aLists); i++) {
            if(!ServiceList(dwList)) {
                fAgain = FALSE;
                break;
            }
            dwResult |= LIST_SUBMITTED;
            dwList = OTHER_LIST(dwList);
        }
    } while(fAgain);

    if(m_pSettings->m_dwFlags & DSSTREAMCAPS_ACCURATENOTIFY) {
        ServiceDonePackets();
    }
    return dwResult;
}

/* A notifier was written, of this voice or of another. Either this voice is off without having been told to (RemoveActiveVoice has noted it), then
   everything is given back; or one of its lists may have been played. Returns TRUE always. */
BOOL CMcpxStream::ServiceVoiceInterrupt(void)
{
    if(m_Notifier.GetStatus(MCPX_VOICE_NOTIFIER_OFF)) {
        m_Notifier.SetStatus(MCPX_VOICE_NOTIFIER_OFF, MCPX_NOTIFIER_STATUS_IN_PROGRESS);
        if(m_dwStatus & MCPX_VOICE_ENVELOPE) {
            m_dwStatus &= ~MCPX_VOICE_ENVELOPE;
            m_dwStatus |= MCPX_VOICE_ENVELOPE_COMPLETE;
        }
        Flush(TRUE);
    } else if(VOICE_IS_PLAYING()) {
        if((ServiceLists() & (LIST_COMPLETED | LIST_SUBMITTED)) == LIST_COMPLETED) {
            if(!m_dwActiveLists) {
                if(m_dwStatus & (MCPX_VOICE_LAST_PACKET | MCPX_VOICE_ENVELOPE_COMPLETE)) {
                    ServiceStop();
                } else if(!(m_dwStatus & MCPX_VOICE_PAUSE_STARVED)) {
                    PauseVoice(MCPX_VOICE_PAUSE_STARVED);       // now the only reason: others that were set are gone
                }
            }
        }
    }
    return TRUE;
}

/* The last packet has been played, or the fading out is over. */
void CMcpxStream::ServiceStop(void)
{
    VoiceOff(FALSE);
    m_dwCurrentList = 0;
    if(m_pSettings->m_dwFlags & DSBCAPS_LOCDEFER) {
        ScheduleDeferredCommand(MCPX_COMMAND_VOICE_OFF, 0, 0);
    }
}

/* ---------------------------------------------------------------- giving packets back */
/* Gives one packet back to the program. dwStatus counts only for a packet that has none of its own yet. */
void CMcpxStream::CompletePacket(CMcpxStreamPacket *pPacket, DWORD dwStatus)
{
    if(pPacket->dwStatus != XMEDIAPACKET_STATUS_PENDING) {
        dwStatus = pPacket->dwStatus;
    }
    MmLockUnlockBufferPages(pPacket->Packet.pvBuffer, pPacket->Packet.dwMaxSize, TRUE);
    EndPacket(&pPacket->Packet, pPacket->Packet.dwMaxSize, (LPFNXMEDIAOBJECTCALLBACK)m_pSettings->m_lpfnCallback, m_pSettings->m_lpvContext, dwStatus);
}

/* Does one of two things. The packets of m_lstDone go back to the program, one by one and at the interrupt level of the caller, because its
   callback may take its time. Those of any other list only move to m_lstDone and note their status. */
void CMcpxStream::CompletePackets(PLIST_ENTRY plstPackets, DWORD dwStatus)
{
    PLIST_ENTRY ple;
    CIrql Irql;

    if(&m_lstDone == plstPackets) {
        for(;;) {
            Irql.Raise();
            ple = MoveFirstToTail(&m_lstFree, plstPackets);
            Irql.Lower();
            if(ple == plstPackets) {
                break;
            }
            CompletePacket((CMcpxStreamPacket *)ple, dwStatus);
        }
    } else {
        Irql.Raise();
        while((ple = MoveFirstToTail(&m_lstDone, plstPackets)) != plstPackets) {
            ((CMcpxStreamPacket *)ple)->dwStatus = dwStatus;
        }
        Irql.Lower();
    }
}

/* From DirectSoundDoWork: gives back all packets that are done. While the stream plays the command stays on the list. */
void CMcpxStream::ServiceDonePackets(void)
{
    if(!VOICE_IS_PLAYING()) {
        RemoveDeferredCommand(MCPX_COMMAND_NOTIFY);
    }
    CompletePackets(&m_lstDone, XMEDIAPACKET_STATUS_PENDING);
}

/* ---------------------------------------------------------------- commands for later */
BOOL CMcpxStream::ScheduleDeferredCommand(DWORD dwCommand, REFERENCE_TIME rtTimeStamp, DWORD dwContext)
{
    CMcpxDeferredCommand *pCommand = &m_aCommands[dwCommand];

    pCommand->rtTimeStamp = rtTimeStamp;
    pCommand->dwContext = dwContext;
    return m_pMcpxApu->ScheduleDeferredCommand(pCommand);
}

void CMcpxStream::RemoveDeferredCommand(DWORD dwCommand)
{
    m_pMcpxApu->RemoveDeferredCommand(&m_aCommands[dwCommand]);
}

/* STREAM_COMMAND_FLUSH: tried until the chip has let go of the voice; Flush takes the command off the list. */
void CMcpxStream::ServiceVoiceOff(void)
{
    if(!(m_dwStatus & (MCPX_VOICE_ON | MCPX_VOICE_OFF_PENDING))) {
        Flush(FALSE);
    }
}

/* Runs a command that was put off: from the timer or from DirectSoundDoWork (CMcpxAPU). */
void CMcpxStream::ServiceDeferredCommand(DWORD dwCommand, DWORD dwContext)
{
    switch(dwCommand) {
    case MCPX_COMMAND_CHECK_VOICE_OFF:
        CheckVoiceOff();
        break;
    case MCPX_COMMAND_VOICE_OFF:
        DeactivateStream();
        break;
    case MCPX_COMMAND_NOTIFY:
        ServiceDonePackets();
        break;
    case STREAM_COMMAND_FLUSH:
        ServiceVoiceOff();
        break;
    case MCPX_COMMAND_STOP:
        Stop(dwContext);
        break;
    case MCPX_COMMAND_PAUSE:
        Pause(dwContext);
        break;
    }
}
