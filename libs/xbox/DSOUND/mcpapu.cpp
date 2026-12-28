/* DirectSound, mcpapu.cpp: the sound chip as the voices use it. It hands out the hardware voices, serves the chip's interrupts and works off what the
   voices have put off for later. 0x1b4c22 to 0x1b589c.
   An interrupt runs in two steps. ServiceInterrupt, at the interrupt's own level, does what cannot wait: it takes voices that are at their end out of
   the chip's lists and starts a part of the chip again that has stopped. Then the DPC (ServiceDpc, ServiceVoices) asks every playing voice to look at
   its notifiers.
   Work for later is of two kinds. Commands with a time hang in m_lstCommands, the earliest in front, and a kernel timer goes off for the first one.
   The others wait in m_lstLowCommands until the program calls DirectSoundDoWork: most of them unlock memory, set events or call the program
   back, which must not happen in an interrupt.
   There is one object of this class. m_dwRegisterLock keeps the interrupt away from the lists of voices while somebody changes them. */
#include "segments.h"
#include "dsapi.h"

using namespace DirectSound;

#define SOFTWARE_METHOD_VOICE_OFF 0x8000                /* the chip has switched a hardware voice off; its number is the parameter */
#define INTERRUPT_LEVEL_APU 5
#define MCPX_FREE_VOICES_3D MCPX_HW_MAX_3D_VOICES
#define MCPX_FREE_VOICES_2D (MCPX_HW_MAX_VOICES - MCPX_HW_MAX_3D_VOICES)
#define MCPX_BUFFER_PAGES MCPX_MIXBIN_PAGE              /* all but the last page of the table, which has a use of its own */
#define MCPX_MAX_SYNCH_VOICES (MCPX_PIO_QUEUE_LENGTH - 3)       /* SynchPlayback sends one command for each and three around them, and all must have room in the queue */
#define MCPX_HEADROOM_MASK 7
/* the data of the reverb effect: its first part comes from the effect and is only read, but for the flags; from REVERB_PARAMS on it is ours */
#define REVERB_FLAGS_OFFSET 0x010                       /* DSFX_I3DL2REVERB_PARAMS.State.dwFlags */
#define REVERB_PARAMS_OFFSET 0x118                      /* DSFX_I3DL2REVERB_PARAMS.dwReflectionsInputDelay */
#define REVERB_FLAG_CHANGED 0x00000004                  /* ours, and a guess: set with every new set of data */

/* The kernel's own way to change a number in one step. Most likely assembly in the original as well: cmpxchg without lock, in a loop. */
__inline LONG InterlockedExchange(LONG *Target, LONG Value)
{
    __asm {
        mov edx, Value
        mov ecx, Target
        mov eax, [ecx]
    again:
        cmpxchg [ecx], edx
        jnz again
    }
}

KINTERRUPT CMcpxAPU::m_Interrupt;

CMcpxAPU::CMcpxAPU(CDirectSoundSettings *pSettings) : CMcpxCore(pSettings), m_dwFree2dVoices(g_DirectSoundUsage.dwFree2dVoices), m_dwFree3dVoices(g_DirectSoundUsage.dwFree3dVoices)
{
    DWORD i;

    for(i = 0; i < NUMELMS(m_alstActiveVoices); i++) {
        InitializeListHead(&m_alstActiveVoices[i]);
    }
    InitializeListHead(&m_lstIdleVoices);
    InitializeListHead(&m_lstCommands);
    InitializeListHead(&m_lstLowCommands);

    m_dwFree2dVoices = MCPX_FREE_VOICES_2D;
    m_dwFree3dVoices = MCPX_FREE_VOICES_3D;
}

// BUG (original): the line about m_TimerDpc turns the type of m_Dpc round, not its own. That one was turned round just above, so the timer's DPC
// keeps the type of one that is set up. Nothing comes of it, because the object is gone afterwards.
CMcpxAPU::~CMcpxAPU(void)
{
    Terminate();

    if(*(DWORD *)&m_Interrupt) {                        // its first member is not 0 once it is set up
        KeDisconnectInterrupt(&m_Interrupt);
        *(DWORD *)&m_Interrupt = 0;
    }

    KeCancelTimer(&m_Timer);
    if(m_Dpc.Type == DpcObject) {
        KeRemoveQueueDpc(&m_Dpc);
        m_Dpc.Type = ~m_Dpc.Type;
    }
    if(m_TimerDpc.Type == DpcObject) {
        KeRemoveQueueDpc(&m_TimerDpc);
        m_TimerDpc.Type = ~m_Dpc.Type;
    }

    if(m_ShutdownRegistration.NotificationRoutine) {
        HalRegisterShutdownNotification(&m_ShutdownRegistration, FALSE);
        m_ShutdownRegistration.NotificationRoutine = NULL;
    }

    m_dwFree2dVoices = 0;
    m_dwFree3dVoices = 0;
}

// Starts the chip and connects the interrupt. Only then does it let interrupts through, after it has cleared the old ones.
HRESULT CMcpxAPU::Initialize(void)
{
    HRESULT hr;
    ULONG dwVector;
    UCHAR Irql;
    DWORD i;

    hr = CMcpxCore::Initialize();

    if(SUCCEEDED(hr)) {
        hr = m_BufferManager.Initialize(MCPX_BUFFER_PAGES);
    }

    if(SUCCEEDED(hr)) {
        KeInitializeDpc(&m_Dpc, DpcHandler, this);
        KeInitializeTimerEx(&m_Timer, 0);
        KeInitializeDpc(&m_TimerDpc, TimerHandler, this);

        dwVector = HalGetInterruptVector(INTERRUPT_LEVEL_APU, &Irql);
        KeInitializeInterrupt(&m_Interrupt, InterruptHandler, this, dwVector, Irql, 0, TRUE);
        if(!KeConnectInterrupt(&m_Interrupt)) {
            hr = DSERR_GENERIC;
        }
    }

    if(SUCCEEDED(hr)) {
        MCPX_REG(NV_PAPU_ISTS) = 0xffffffff;            // clears all
        EnableInterrupts(TRUE);

        m_ShutdownRegistration.NotificationRoutine = ShutdownHandler;
        HalRegisterShutdownNotification(&m_ShutdownRegistration, TRUE);

        hr = SetHrtfHeadroom(0);
    }

    for(i = 0; i < DSMIXBIN_COUNT && SUCCEEDED(hr); i++) {
        hr = SetMixBinHeadroom(i);
    }

    return hr;
}

// Stops all voices and switches the chip off. Also when the console shuts down.
void CMcpxAPU::Terminate(void)
{
    DWORD i;
    PLIST_ENTRY ple;
    AutoIrql();

    m_dwRegisterLock += 1;
    for(i = 0; i < NUMELMS(m_alstActiveVoices); i++) {
        for(ple = m_alstActiveVoices[i].Flink; ple != &m_alstActiveVoices[i]; ple = ple->Flink) {
            CONTAINING_RECORD(ple, CMcpxVoiceClient, m_leActiveVoice)->VoiceOff(FALSE);
        }
    }
    m_dwRegisterLock -= 1;

    CMcpxCore::Terminate();
}

/* ---------------------------------------------------------------- the hardware voices */
// Gives a voice as many hardware voices as it needs, or none and DSERR_INVALIDCALL. Voices in space get theirs from the first 64, all others from the
// rest, and neither takes from the other.
HRESULT CMcpxAPU::AllocateVoices(CMcpxVoiceClient *pVoice)
{
    HRESULT hr;
    DWORD hFirstVoice = 0;
    WORD hVoice;
    BYTE i;
    DWORD *pdwFreeVoices;
    DWORD dwFreeVoices;
    AutoIrql();

    m_dwRegisterLock += 1;

    if(pVoice->m_pSettings->m_dwFlags & (DSBCAPS_CTRL3D | DSBCAPS_200000)) {
        pdwFreeVoices = &m_dwFree3dVoices;
    } else {
        pdwFreeVoices = &m_dwFree2dVoices;
        hFirstVoice = MCPX_FREE_VOICES_3D;
    }

    dwFreeVoices = *pdwFreeVoices;
    if(pVoice->m_bVoiceCount <= dwFreeVoices) {
        *pdwFreeVoices = dwFreeVoices - pVoice->m_bVoiceCount;
        for(i = 0, hVoice = (WORD)hFirstVoice; i < pVoice->m_bVoiceCount; hVoice++) {
            if(!m_apVoices[hVoice]) {
                pVoice->m_ahVoices[i] = hVoice;
                m_apVoices[hVoice] = pVoice;
                i++;
            }
        }
        hr = DS_OK;
    } else {
        hr = DSERR_INVALIDCALL;
    }

    m_dwRegisterLock -= 1;
    return hr;
}

void CMcpxAPU::FreeVoices(CMcpxVoiceClient *pVoice)
{
    WORD i;
    DWORD hVoice;
    AutoIrql();

    m_dwRegisterLock += 1;
    for(i = 0; i < pVoice->m_bVoiceCount; i++) {
        hVoice = pVoice->m_ahVoices[i];
        pVoice->m_ahVoices[i] = MCPX_HW_INVALID_VOICE;
        m_apVoices[hVoice] = NULL;
        if(hVoice < MCPX_FREE_VOICES_3D) {
            m_dwFree3dVoices += 1;
        } else {
            m_dwFree2dVoices += 1;
        }
    }
    m_dwRegisterLock -= 1;
}

/* ---------------------------------------------------------------- the interrupt */
UCHAR CMcpxAPU::InterruptHandler(KINTERRUPT *pInterrupt, LPVOID pvContext)
{
    return ((CMcpxAPU *)pvContext)->ServiceInterrupt();
}

// Returns 0 if the interrupt was not from this chip: others may share its line.
BOOL CMcpxAPU::ServiceInterrupt(void)
{
    DWORD dwInterrupts = MCPX_REG(NV_PAPU_ISTS);
    BOOL fOurs = dwInterrupts & NV_PAPU_ISTS_GLOBAL;

    if(fOurs) {
        MCPX_REG(NV_PAPU_ISTS) = dwInterrupts;
        m_dwInterrupts |= dwInterrupts;

        if(dwInterrupts & NV_PAPU_ISTS_FE_TRAP) {
            ServiceFrontEndTrap();
        }
        if(dwInterrupts & NV_PAPU_ISTS_SE_TRAP) {
            ServiceSetupEngineInterrupt();
        }
        if(dwInterrupts & NV_PAPU_ISTS_NOTIFY) {
            KeInsertQueueDpc(&m_Dpc, NULL, NULL);
        }
        MCPX_REG(NV_PAPU_ISTS);         // read for nothing. A guess: it makes sure that the write above has reached the chip before the handler returns
    }
    return fOurs;
}

/* The front end has stopped at a command that it leaves to the driver (a software method). Works it and lets the front end go on. */
void CMcpxAPU::ServiceFrontEndTrap(void)
{
    DWORD dwControl = MCPX_REG(NV_PAPU_FECTL);
    DWORD dwMethod = MCPX_REG(NV_PAPU_FEDECMETH);
    DWORD dwParam = MCPX_REG(NV_PAPU_FEDECPARAM);

    if((dwControl & NV_PAPU_FECTL_TRAP_REASON) == NV_PAPU_FECTL_TRAP_SOFTWARE_METHOD) {
        ServiceSoftwareMethod(dwMethod & 0xffff, dwParam);
    }

    SetFrontEndState(MCPX_FE_HALTED);
    SetFrontEndState(MCPX_FE_FREE_RUNNING);
}

void CMcpxAPU::ServiceSoftwareMethod(DWORD dwMethod, DWORD dwParam)
{
    if(dwMethod == SOFTWARE_METHOD_VOICE_OFF) {
        ServiceVoiceOff(dwParam);
    }
}

/* A hardware voice is off. When it is the last one of its voice, the voice is at its end and leaves the list. A voice that is to stay there (PERSIST)
   is left alone, and so is every voice while somebody changes the lists. */
void CMcpxAPU::ServiceVoiceOff(DWORD hVoice)
{
    CMcpxVoiceClient *pVoice;

    if(hVoice < MCPX_HW_MAX_VOICES && !m_dwRegisterLock) {
        if(!(McpxGetVoice(hVoice)->adwRegisters[MCPX_HW_VOICE_CFG_FMT] & NV_VOICE_CFG_FMT_PERSIST)) {
            pVoice = m_apVoices[hVoice];
            if(hVoice == pVoice->m_ahVoices[pVoice->m_bVoiceCount - 1]) {
                if(!IsListEmpty(&pVoice->m_leActiveVoice)) {
                    pVoice->RemoveActiveVoice(TRUE);
                }
            }
        }
    }
}

/* The setup engine has stopped; a guess: because the chip could not keep up. Everything behind the voices is started again: the counter of samples,
   the second signal processor, the output. */
void CMcpxAPU::ServiceSetupEngineInterrupt(void)
{
    g_DirectSoundUsage.dwSetupEngineTraps++;

    SetSetupEngineState(MCPX_SE_COUNTER_OFF);
    if(m_Ac97.GetChannel(AC97_CHANNEL_ANALOG)) {
        m_Ac97.GetChannel(AC97_CHANNEL_ANALOG)->Reset();
    }
    if(m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)) {
        m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)->Reset();
    }
    InitializeSetupEngine();
    MCPX_REG(NV_PAPU_EPRST) = MCPX_DSP_RESET_OFF;
    InitializeEP();
    if(m_Ac97.GetChannel(AC97_CHANNEL_ANALOG)) {
        m_Ac97.GetChannel(AC97_CHANNEL_ANALOG)->Run(AC97_RUN_WHERE_IT_STANDS);
    }
    if(m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)) {
        m_Ac97.GetChannel(AC97_CHANNEL_DIGITAL)->Run(AC97_RUN_WHERE_IT_STANDS);
    }
    SetSetupEngineState(MCPX_SE_COUNTER_1);
}

void CMcpxAPU::DpcHandler(KDPC *pDpc, LPVOID pvContext, LPVOID pv1, LPVOID pv2)
{
    ((CMcpxAPU *)pvContext)->ServiceDpc();
}

// Goes on until the interrupt has nothing new. TakeInterruptsHandler runs with the interrupt held off.
void CMcpxAPU::ServiceDpc(void)
{
    while(KeSynchronizeExecution(&m_Interrupt, TakeInterruptsHandler, this), m_dwServiced & NV_PAPU_ISTS_GLOBAL) {
        if(m_dwServiced & NV_PAPU_ISTS_NOTIFY) {
            ServiceVoices();
        }
        m_dwServiced = 0;
    }
}

UCHAR CMcpxAPU::TakeInterruptsHandler(LPVOID pvContext)
{
    CMcpxAPU *pThis = (CMcpxAPU *)pvContext;

    pThis->m_dwServiced |= InterlockedExchange(&pThis->m_dwInterrupts, 0);
    return TRUE;
}

/* Sends a number through the chip and waits until it has come back into memory: then everything before it is there too. */
void CMcpxAPU::WaitForFrontEnd(void)
{
    static DWORD dwNumber = 0;
    volatile DWORD *pdwNotifier = (volatile DWORD *)m_aMemory[MCPX_MEMORY_GP_NOTIFIER].VirtualAddress;
    DWORD dwTries = 100;

    dwNumber++;
    *pdwNotifier = ~dwNumber;

    EnableMemoryWrites(TRUE);
    MCPX_REG(NV_PAPU_FEMEMADDR) = m_aMemory[MCPX_MEMORY_GP_NOTIFIER].PhysicalAddress;
    MCPX_REG(NV_PAPU_FEMEMDATA) = dwNumber;
    EnableMemoryWrites(FALSE);

    while(*pdwNotifier != dwNumber && dwTries--) {
        KeStallExecutionProcessor(1);
    }
}

// Lets every voice that plays look at its notifiers, then every voice that RemoveActiveVoice has put on the list of idle ones.
void CMcpxAPU::ServiceVoices(void)
{
    DWORD i;
    PLIST_ENTRY ple;
    PLIST_ENTRY pleNext;

    WaitForFrontEnd();

    for(i = 0; i < NUMELMS(m_alstActiveVoices); i++) {
        for(ple = m_alstActiveVoices[i].Flink; ple != &m_alstActiveVoices[i];) {
            CONTAINING_RECORD(ple, CMcpxVoiceClient, m_leActiveVoice)->ServiceVoiceInterrupt();

            // It may have left the list; then its links lead to itself, and we begin again.
            m_dwRegisterLock += 1;
            pleNext = ple->Flink;
            if(pleNext != ple) {
                ple = pleNext;
            } else {
                ple = m_alstActiveVoices[i].Flink;
            }
            m_dwRegisterLock -= 1;
        }
    }

    do {
        m_dwRegisterLock += 1;
        ple = RemoveEntryList(m_lstIdleVoices.Flink);
        m_dwRegisterLock -= 1;
        if(&m_lstIdleVoices != ple) {
            CONTAINING_RECORD(ple, CMcpxVoiceClient, m_leIdleVoice)->ServiceVoiceInterrupt();
        }
    } while(&m_lstIdleVoices != ple);
}

/* ---------------------------------------------------------------- commands for later */
// Puts a command on one of the two lists. Returns FALSE if it did not, because its time is over or it has none; then the caller does the work at once.
BOOL CMcpxAPU::ScheduleDeferredCommand(CMcpxDeferredCommand *pCommand)
{
    BOOL fScheduled;
    AutoIrql();

    if(pCommand->dwFlags & DEFERRED_COMMAND_LOW) {
        fScheduled = ScheduleLowCommand(pCommand);
    } else {
        fScheduled = ScheduleTimedCommand(pCommand);
    }
    if(fScheduled) {
        pCommand->dwFlags |= DEFERRED_COMMAND_SCHEDULED;
    }
    return fScheduled;
}

/* A time below zero counts from now on (in units of 100 nanoseconds, as all kernel times). Returns FALSE if the time is over already, or if there is
   none (0). A command that is on the list already is moved. */
BOOL CMcpxAPU::ScheduleTimedCommand(CMcpxDeferredCommand *pCommand)
{
    BOOL fScheduled;
    LARGE_INTEGER liNow;
    PLIST_ENTRY ple;

    if(pCommand->rtTimeStamp) {
        KeQuerySystemTime(&liNow);
        if(pCommand->rtTimeStamp <= 0) {
            pCommand->rtTimeStamp = liNow.QuadPart - pCommand->rtTimeStamp;
        }
        if(fScheduled = (pCommand->rtTimeStamp > liNow.QuadPart)) {
            if(pCommand->dwFlags & DEFERRED_COMMAND_SCHEDULED) {
                RemoveDeferredCommand(pCommand);
            }
            for(ple = m_lstCommands.Flink; ple != &m_lstCommands; ple = ple->Flink) {
                if(((CMcpxDeferredCommand *)ple)->rtTimeStamp > pCommand->rtTimeStamp) {
                    break;
                }
            }
            InsertTailList(ple, &pCommand->le);         // directly before the first later one, or at the end

            if(&pCommand->le == m_lstCommands.Flink) {
                KeSetTimer(&m_Timer, *(LARGE_INTEGER *)&pCommand->rtTimeStamp, &m_TimerDpc);
            }
        }
    } else {
        fScheduled = FALSE;
    }
    return fScheduled;
}

// A command that waits already keeps its place, but the caller has given it the new context.
BOOL CMcpxAPU::ScheduleLowCommand(CMcpxDeferredCommand *pCommand)
{
    if(!(pCommand->dwFlags & DEFERRED_COMMAND_SCHEDULED)) {
        InsertTailList(&m_lstLowCommands, &pCommand->le);
    }
    return TRUE;
}

void CMcpxAPU::RemoveDeferredCommand(CMcpxDeferredCommand *pCommand)
{
    AutoIrql();

    if(pCommand->dwFlags & DEFERRED_COMMAND_SCHEDULED) {
        if(pCommand->dwFlags & DEFERRED_COMMAND_LOW) {
            RemoveEntryList(&pCommand->le);
        } else {
            RemoveTimedCommand(pCommand);
        }
    }
    pCommand->dwFlags &= ~DEFERRED_COMMAND_SCHEDULED;
}

// The list goes by time. If the first one is taken out, the timer is set to the next; with none left it is stopped. (A command begins with its place
// in the list, so the casts.)
void CMcpxAPU::RemoveTimedCommand(CMcpxDeferredCommand *pCommand)
{
    BOOL fFirst = (&pCommand->le == m_lstCommands.Flink);

    RemoveEntryList(&pCommand->le);

    if(IsListEmpty(&m_lstCommands)) {
        KeCancelTimer(&m_Timer);
        KeRemoveQueueDpc(&m_TimerDpc);
    } else if(fFirst) {
        KeSetTimer(&m_Timer, *(LARGE_INTEGER *)&((CMcpxDeferredCommand *)m_lstCommands.Flink)->rtTimeStamp, &m_TimerDpc);
    }
}

void CMcpxAPU::TimerHandler(KDPC *pDpc, LPVOID pvContext, LPVOID pv1, LPVOID pv2)
{
    ((CMcpxAPU *)pvContext)->ServiceDeferredCommands();
}

// From the timer: runs all commands whose time has come and sets the timer for the next one. Each is off the list before it runs, so it can put
// itself on it again.
void CMcpxAPU::ServiceDeferredCommands(void)
{
    CMcpxDeferredCommand *pCommand;
    LARGE_INTEGER liNow;
    AutoIrql();

    while((pCommand = (CMcpxDeferredCommand *)m_lstCommands.Flink) != (CMcpxDeferredCommand *)&m_lstCommands) {
        KeQuerySystemTime(&liNow);
        if(pCommand->rtTimeStamp > liNow.QuadPart) {
            KeSetTimer(&m_Timer, *(LARGE_INTEGER *)&pCommand->rtTimeStamp, &m_TimerDpc);
            break;
        }
        pCommand->dwFlags &= ~DEFERRED_COMMAND_SCHEDULED;
        RemoveEntryList(&pCommand->le);
        pCommand->pVoice->ServiceDeferredCommand(pCommand->dwCommand, pCommand->dwContext);
    }
}

/* From DirectSoundDoWork. Takes the whole list first, so that what comes in meanwhile waits for the next time. A command with PERSIST goes back on
   the list before it runs, and it can take itself off there. The commands themselves run at the interrupt level of the caller. */
void CMcpxAPU::ServiceDeferredCommandsLow(void)
{
    LIST_ENTRY lst;
    CMcpxDeferredCommand *pCommand;
    CIrql Irql;

    InitializeListHead(&lst);

    Irql.Raise();
    while(m_lstLowCommands.Flink != &m_lstLowCommands) {
        MoveToTail(&lst, m_lstLowCommands.Flink);
    }
    while((pCommand = (CMcpxDeferredCommand *)RemoveEntryList(lst.Flink)) != (CMcpxDeferredCommand *)&lst) {
        if(pCommand->dwFlags & DEFERRED_COMMAND_PERSIST) {
            InsertTailList(&m_lstLowCommands, &pCommand->le);
        } else {
            pCommand->dwFlags &= ~DEFERRED_COMMAND_SCHEDULED;
        }
        Irql.Lower();
        pCommand->pVoice->ServiceDeferredCommand(pCommand->dwCommand, pCommand->dwContext);
        Irql.Raise();
    }
    Irql.Lower();
}

/* ---------------------------------------------------------------- settings of the whole chip */
// How much room for loud sums the chip keeps: here for the voices in space, below for each output. 0 to 7.
HRESULT CMcpxAPU::SetHrtfHeadroom(DWORD dwHeadroom)
{
    AutoIrql();

    MCPX_WAIT_PIO(1);
    MCPX_REG(NV1BA0_PIO_SET_HRTF_HEADROOM) = dwHeadroom & MCPX_HEADROOM_MASK;
    return DS_OK;
}

HRESULT CMcpxAPU::SetMixBinHeadroom(DWORD dwMixBin)
{
    AutoIrql();

    MCPX_WAIT_PIO(1);
    MCPX_REG(NV1BA0_PIO_SET_SUBMIX_HEADROOM0 + dwMixBin * 4) = m_pSettings->m_abMixBinHeadroom[dwMixBin] & MCPX_HEADROOM_MASK;
    return DS_OK;
}

// Counts a voice that will wait for SynchPlayback. DSERR_INVALIDCALL: there are too many.
HRESULT CMcpxAPU::AddSynchVoice(CMcpxVoiceClient *pVoice)
{
    HRESULT hr = DS_OK;

    if(m_dwSynchVoices + pVoice->m_bVoiceCount > MCPX_MAX_SYNCH_VOICES) {
        hr = DSERR_INVALIDCALL;
    } else {
        m_dwSynchVoices += pVoice->m_bVoiceCount;
    }
    return hr;
}

void CMcpxAPU::RemoveSynchVoice(CMcpxVoiceClient *pVoice)
{
    m_dwSynchVoices -= pVoice->m_bVoiceCount;
}

/* Lets all voices that wait for it begin in the same frame: while the first of them is locked, the commands for all go into the queue. Voices that
   have another reason for a pause besides only lose the mark, and stay paused. */
HRESULT CMcpxAPU::SynchPlayback(void)
{
    HRESULT hr = DS_OK;
    DWORD dwCount;
    DWORD dwPause = 0;
    WORD *phVoices = NULL;
    CMcpxVoiceClient *pVoice;
    DWORD i;
    DWORD j;

    if(m_dwSynchVoices) {
        hr = HRFROMP(phVoices = MEMALLOC(WORD, m_dwSynchVoices));
        if(SUCCEEDED(hr)) {
            AutoIrql();

            m_dwRegisterLock += 1;
            for(i = 0, dwCount = 0; i < NUMELMS(m_apVoices); i++) {
                if(pVoice = m_apVoices[i]) {
                    if((pVoice->m_dwStatus & (MCPX_VOICE_PAUSE_MASK | MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) == (MCPX_VOICE_PAUSE_SYNCH | MCPX_VOICE_ACTIVE | MCPX_VOICE_ON)) {
                        for(j = 0; j < pVoice->m_bVoiceCount; j++) {
                            phVoices[dwCount++] = pVoice->m_ahVoices[j];
                        }
                    }
                    pVoice->m_dwStatus &= ~MCPX_VOICE_PAUSE_SYNCH;
                }
            }
            m_dwSynchVoices = 0;

            MCPX_WAIT_PIO(dwCount + 3);
            MCPX_REG(NV1BA0_PIO_SET_CURRENT_VOICE) = phVoices[0];
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 1;
            for(j = 0; j < dwCount; j++) {
                dwPause = (dwPause & 0xffff0000) | phVoices[j];         // without NV1BA0_PIO_VOICE_PAUSE_ACTION: go on
                MCPX_REG(NV1BA0_PIO_VOICE_PAUSE) = dwPause;
            }
            MCPX_REG(NV1BA0_PIO_VOICE_LOCK) = 0;
            m_dwRegisterLock -= 1;
        }
    }
    if(!phVoices) {
        return hr;
    }
    CMemoryManager::MemFree(phVoices);
    return hr;
}

/* Calculates the reverb of the listener's room again if something about it has changed, and hands it to the effect on the first signal processor.
   Does nothing without an effects image that has a reverb. The lengths of the delay lines come from the effect itself, so its data are read first. */
void CMcpxAPU::Commit3dSettings(void)
{
    DSFX_I3DL2REVERB_PARAMS Params;
    AutoFpState();

    if((m_pSettings->m_3dParams.I3dl2Params.dwParameterMask & I3DL2CHANGE_LISTENER_ALL) && m_pSettings->m_EffectLocations.dwI3DL2ReverbIndex != DSFX_IMAGELOC_UNUSED) {
        if(SUCCEEDED(m_pGpDspManager->GetEffectData(m_pSettings->m_EffectLocations.dwI3DL2ReverbIndex, 0, &Params, REVERB_PARAMS_OFFSET))) {
            CDirectSound3DCalculator::GetI3dl2ListenerData(&m_pSettings->m_3dParams.I3dl2Params, &Params);
            Params.State.dwFlags |= REVERB_FLAG_CHANGED;
            m_pGpDspManager->SetEffectData(m_pSettings->m_EffectLocations.dwI3DL2ReverbIndex, REVERB_FLAGS_OFFSET, &Params.State.dwFlags, sizeof(DWORD), GP_DEFERRED);
            m_pGpDspManager->SetEffectData(m_pSettings->m_EffectLocations.dwI3DL2ReverbIndex, REVERB_PARAMS_OFFSET, Params.dwReflectionsInputDelay, sizeof(Params) - REVERB_PARAMS_OFFSET, GP_DEFERRED);
            m_pGpDspManager->CommitChanges(0, 0);
        }
    }
}

// The console shuts down. From now on every method that the program calls returns at once (ENTER_EXTERNAL_METHOD).
void CMcpxAPU::ShutdownHandler(HAL_SHUTDOWN_REGISTRATION *pRegistration)
{
    CMcpxAPU *pThis = CONTAINING_RECORD(pRegistration, CMcpxAPU, m_ShutdownRegistration);

    g_fDirectSoundInFinalRelease = TRUE;
    pThis->Terminate();
}
