/* DirectSound, ac97.cpp: the way of the finished sound out of the box, 0x1bab52 to 0x1bb398.
   Two channels: the analog output and the digital one. Each plays from a list of up to 32 pieces of memory (PRDs) and can raise an interrupt behind
   each.
   The class knows two ways: a queue of pieces that are played once (AC97_CHANNEL_MODE_QUEUE), and pieces that go round and round. DirectSound uses
   only the second one, with one piece for each channel: the FIFO that the second signal processor fills (CMcpxCore::InitializeAc97). It wants no
   callback, so its interrupts only count samples.
   The registers stand in the same order as in the AC97 controllers of the PC's chipsets, so public descriptions of those help to read this file.
   Written from the program's bytes; all names are ours. */
#include "segments.h"
#include "dsapi.h"
#include "mcpx.h"

using namespace DirectSound;

/* the next three are only read by the compiler, which wrote them into the instructions, or by nobody */
extern BYTE *const g_pbAc97Codec = (BYTE *)AC97_REG_BASE;
extern BYTE *const g_pbAc97Controller = (BYTE *)(AC97_REG_BASE + 0x100);
extern const WAVEFORMATEX g_wfxAc97 = { WAVE_FORMAT_PCM, 2, 48000, 192000, 4, 16, 0 };      // what both channels play

/* what to add to AC97_CHANNEL_... for each channel: the analog one's registers begin at 0x110, the digital one's at 0x170 */
static const DWORD g_adwChannelRegisters[AC97_CHANNEL_COUNT] = { 0x10, 0x70 };
extern const DWORD g_dwAc97BufferSize = 0x2000;
/* the bit of each channel in the controller's status */
static const DWORD g_adwChannelInterrupts[AC97_CHANNEL_COUNT] = { 0x40, 0x10 };

#define INTERRUPT_LEVEL_AC97 6
#define CODEC_TRIES 1000                                /* so often the codec is asked, 20 microseconds apart */
#define INTERRUPT_SERVICED 0x80000000                   /* what CAc97Device::ServiceInterrupt returns besides the channels */

/* the registers of this channel */
#define CHANNEL_REG32(offset) AC97_REG32(g_adwChannelRegisters[m_dwChannel] + (offset))
#define CHANNEL_REG16(offset) AC97_REG16(g_adwChannelRegisters[m_dwChannel] + (offset))
#define CHANNEL_REG8(offset) AC97_REG8(g_adwChannelRegisters[m_dwChannel] + (offset))

CAc97Device *CAc97Device::m_pDevice;
KINTERRUPT CAc97Device::m_Interrupt;

CAc97Device::CAc97Device(void)
{
    m_pDevice = this;
}

CAc97Device::~CAc97Device(void)
{
    Terminate();
    m_pDevice = NULL;
}

// Wakes controller and codec, connects the interrupt and sets the codec's volumes. The channels come later (CreateChannel). dwFlags: AC97_DEVICE_...
HRESULT CAc97Device::Initialize(DWORD dwFlags)
{
    HRESULT hr;
    ULONG ulVector;
    UCHAR Irql;
    DWORD i;

    m_dwFlags = dwFlags;

    hr = DS_OK;
    if(!ResetController()) {
        hr = DSERR_NODRIVER;
    }

    if(SUCCEEDED(hr)) {
        hr = InitializeCodec();
    }

    if(SUCCEEDED(hr)) {
        for(i = 0; i < AC97_CHANNEL_COUNT; i++) {
            AC97_REG8(g_adwChannelRegisters[i] + AC97_CHANNEL_CONTROL) = AC97_CHANNEL_CONTROL_RESET;
        }

        if(!(m_dwFlags & AC97_DEVICE_NO_DPC)) {
            KeInitializeDpc(&m_Dpc, DpcHandler, this);
        }

        ulVector = HalGetInterruptVector(INTERRUPT_LEVEL_AC97, &Irql);
        KeInitializeInterrupt(&m_Interrupt, InterruptHandler, this, ulVector, Irql, 0, TRUE);
        if(!KeConnectInterrupt(&m_Interrupt)) {
            hr = DSERR_GENERIC;
        }

        // the codec's volumes: the first register for everything, the other for the sound that comes from here
        if(SUCCEEDED(hr)) {
            if(!WriteCodec(AC97_CODEC_MASTER_VOLUME, 0)) {
                hr = DSERR_GENERIC;
            }
        }
        if(SUCCEEDED(hr)) {
            if(!WriteCodec(AC97_CODEC_PCM_OUT_VOLUME, AC97_CODEC_PCM_OUT_VOLUME_0DB)) {
                hr = DSERR_GENERIC;
            }
        }

        if(SUCCEEDED(hr)) {
            m_ShutdownRegistration.NotificationRoutine = ShutdownHandler;
            HalRegisterShutdownNotification(&m_ShutdownRegistration, TRUE);
        }
    }
    return hr;
}

// Disconnects the interrupt and deletes the channels, whose destructor stops them. Can be called twice.
void CAc97Device::Terminate(void)
{
    DWORD i;
    AutoIrql();

    if(*(DWORD *)&m_Interrupt) {
        KeDisconnectInterrupt(&m_Interrupt);
        *(DWORD *)&m_Interrupt = 0;
    }

    if(m_Dpc.Type == DpcObject) {
        KeRemoveQueueDpc(&m_Dpc);
        m_Dpc.Type = ~m_Dpc.Type;
    }

    if(m_ShutdownRegistration.NotificationRoutine) {
        HalRegisterShutdownNotification(&m_ShutdownRegistration, FALSE);
        m_ShutdownRegistration.NotificationRoutine = NULL;
    }

    for(i = 0; i < AC97_CHANNEL_COUNT; i++) {
        ReleaseChannel(i);
    }
}

// Makes one of the two channels; it belongs to the device. ppChannel can be NULL.
HRESULT CAc97Device::CreateChannel(DWORD dwChannel, CAc97Channel **ppChannel)
{
    HRESULT hr;
    AutoIrql();

    m_apChannels[dwChannel] = NEW(CAc97Channel(dwChannel, this));
    hr = HRFROMP(m_apChannels[dwChannel]);

    if(SUCCEEDED(hr) && ppChannel) {
        *ppChannel = m_apChannels[dwChannel];
    }
    return hr;
}

void CAc97Device::ReleaseChannel(DWORD dwChannel)
{
    AutoIrql();

    DELETE_(m_apChannels[dwChannel]);
}

// Takes the codec out of reset, switches the line to it on, and waits until it is there: 20 milliseconds at most. Returns FALSE if it does not come.
BOOL CAc97Device::ResetController(void)
{
    BOOL fReady = TRUE;
    DWORD dwControl = AC97_REG32(AC97_GLOBAL_CONTROL);
    DWORD dwTimeout = CODEC_TRIES;

    if(!(dwControl & AC97_GLOBAL_CONTROL_RESET_OFF)) {
        dwControl |= AC97_GLOBAL_CONTROL_RESET_OFF;
        AC97_REG32(AC97_GLOBAL_CONTROL) = dwControl;
    }
    if(dwControl & AC97_GLOBAL_CONTROL_LINK_OFF) {
        dwControl &= ~(AC97_GLOBAL_CONTROL_LINK_OFF | AC97_GLOBAL_CONTROL_WARM_RESET);
        AC97_REG32(AC97_GLOBAL_CONTROL) = dwControl;
    }

    while(!(AC97_REG32(AC97_GLOBAL_STATUS) & AC97_GLOBAL_STATUS_CODEC_READY)) {
        if(!dwTimeout--) {
            fReady = FALSE;
            break;
        }
        KeStallExecutionProcessor(20);
    }
    return fReady;
}

// The codec takes one access at a time. Returns FALSE if it is still busy after 20 milliseconds.
BOOL CAc97Device::WaitForCodec(void)
{
    DWORD dwTimeout = CODEC_TRIES;
    BOOL fReady = TRUE;

    while(AC97_REG8(AC97_CODEC_BUSY) & 0x01) {
        if(!dwTimeout--) {
            fReady = FALSE;
            break;
        }
        KeStallExecutionProcessor(20);
    }
    return fReady;
}

// dwRegister: AC97_CODEC_... Returns FALSE if the codec does not answer.
BOOL CAc97Device::WriteCodec(DWORD dwRegister, WORD wValue)
{
    BOOL fReady = WaitForCodec();

    if(fReady) {
        AC97_REG16(dwRegister * 2) = wValue;
    }
    return fReady;
}

// Switches all parts of the codec on.
HRESULT CAc97Device::InitializeCodec(void)
{
    HRESULT hr = DS_OK;

    if(!WriteCodec(AC97_CODEC_POWER, 0)) {
        hr = DSERR_GENERIC;
    }
    return hr;
}

/* ---------------------------------------------------------------- interrupts */
// Looks which channels have come to the end of a piece, and serves them here or leaves them to the DPC. Returns 0 if the interrupt was not from this
// device, else INTERRUPT_SERVICED and a bit for each channel: 1 the analog one, 2 the digital one.
DWORD CAc97Device::ServiceInterrupt(void)
{
    DWORD dwStatus = AC97_REG32(AC97_GLOBAL_STATUS) & AC97_GLOBAL_STATUS_INTERRUPTS;
    DWORD dwServiced;
    DWORD dwChannelStatus;
    DWORD i;

    if(dwStatus) {
        dwServiced = INTERRUPT_SERVICED;

        for(i = 0; i < AC97_CHANNEL_COUNT; i++) {
            if((dwStatus & g_adwChannelInterrupts[i]) && m_apChannels[i]) {
                dwChannelStatus = AC97_REG16(g_adwChannelRegisters[m_apChannels[i]->m_dwChannel] + AC97_CHANNEL_STATUS);

                if(dwChannelStatus & AC97_CHANNEL_STATUS_COMPLETE) {
                    dwServiced |= 1 << i;

                    if(m_dwFlags & AC97_DEVICE_NO_DPC) {
                        m_apChannels[i]->ServiceInterrupt();
                    } else {
                        m_aInterrupts[i].bNew++;
                    }
                }
                AC97_REG16(g_adwChannelRegisters[m_apChannels[i]->m_dwChannel] + AC97_CHANNEL_STATUS) = (WORD)dwChannelStatus;
            }
        }

        if(!(m_dwFlags & AC97_DEVICE_NO_DPC) && (dwServiced & 0x3)) {
            KeInsertQueueDpc(&m_Dpc, NULL, NULL);
        }
        AC97_REG32(AC97_GLOBAL_STATUS) = dwStatus & ~0x1;
    } else {
        dwServiced = 0;
    }
    return dwServiced;
}

// Not used by DirectSound, which sets AC97_DEVICE_NO_DPC.
void CAc97Device::ServiceDpc(void)
{
    BOOL fServiced;
    DWORD i;

    do {
        KeSynchronizeExecution(&m_Interrupt, TakeInterruptsHandler, this);
        fServiced = FALSE;

        for(i = 0; i < AC97_CHANNEL_COUNT; i++) {
            if(m_aInterrupts[i].bWaiting) {
                fServiced = TRUE;

                if(m_apChannels[i]) {
                    do {
                        m_apChannels[i]->ServiceInterrupt();
                    } while(--m_aInterrupts[i].bWaiting);
                } else {
                    m_aInterrupts[i].bWaiting = 0;
                }
            }
        }
    } while(fServiced);
}

// While the interrupt is held off: hands its counters over.
void CAc97Device::TakeInterrupts(void)
{
    DWORD i;

    for(i = 0; i < AC97_CHANNEL_COUNT; i++) {
        m_aInterrupts[i].bWaiting += m_aInterrupts[i].bNew;
        m_aInterrupts[i].bNew = 0;
    }
}

UCHAR CAc97Device::InterruptHandler(KINTERRUPT *pInterrupt, LPVOID pvContext)
{
    return ((CAc97Device *)pvContext)->ServiceInterrupt() != 0;
}

UCHAR CAc97Device::TakeInterruptsHandler(LPVOID pvContext)
{
    ((CAc97Device *)pvContext)->TakeInterrupts();
    return TRUE;
}

void CAc97Device::DpcHandler(KDPC *pDpc, LPVOID pvContext, LPVOID pv1, LPVOID pv2)
{
    ((CAc97Device *)pvContext)->ServiceDpc();
}

void CAc97Device::ShutdownHandler(HAL_SHUTDOWN_REGISTRATION *pRegistration)
{
    CONTAINING_RECORD(pRegistration, CAc97Device, m_ShutdownRegistration)->Terminate();
}

/* ---------------------------------------------------------------- a channel */
CAc97Channel::~CAc97Channel(void)
{
    AutoIrql();

    Stop(TRUE);
    PHYSICALFREE(m_paPrds);
    PHYSICALFREE(m_pvBuffer);
    m_dwPrdAddress = 0;
}

// dwMode: AC97_CHANNEL_MODE_... The callback is called behind each piece. A queue gets a buffer of its own; nothing in the program uses it.
HRESULT CAc97Channel::Initialize(DWORD dwMode, LPFNAC97CHANNELCALLBACK pfnCallback, LPVOID pvContext)
{
    HRESULT hr;
    AutoIrql();

    m_dwMode = dwMode;
    m_pfnCallback = pfnCallback;
    m_pvContext = pvContext;

    m_paPrds = (AC97_PRD *)CMemoryManager::PhysicalAlloc(AC97_PRD_COUNT * sizeof(AC97_PRD), MCPX_PAGE_SIZE, PAGE_READWRITE, TRUE);
    hr = HRFROMP(m_paPrds);

    if(SUCCEEDED(hr)) {
        m_dwPrdAddress = MmGetPhysicalAddress(m_paPrds);

        if(dwMode & AC97_CHANNEL_MODE_QUEUE) {
            m_pvBuffer = CMemoryManager::PhysicalAlloc(g_dwAc97BufferSize, MCPX_PAGE_SIZE, PAGE_READWRITE, TRUE);
            hr = HRFROMP(m_pvBuffer);
        }
    }

    if(SUCCEEDED(hr)) {
        Reset();
    }
    return hr;
}

// Stops the channel, sets its registers back and loads them again: the list of the pieces, which one is at work, which is the last.
void CAc97Channel::Reset(void)
{
    AutoIrql();

    CHANNEL_REG8(AC97_CHANNEL_CONTROL) = AC97_CHANNEL_CONTROL_RESET;
    while(CHANNEL_REG8(AC97_CHANNEL_CONTROL) & AC97_CHANNEL_CONTROL_RESET);

    CHANNEL_REG32(AC97_CHANNEL_PRD_ADDRESS) = m_dwPrdAddress;
    if(m_dwChannel == AC97_CHANNEL_DIGITAL) {
        AC97_REG32(AC97_SPDIF_FORMAT) = m_dwSpdifFormat;
    }
    SetPrds(m_bCurrentPrd, m_bPrdCount, TRUE, TRUE);
}

// Holds the channel still where it is; Run lets it go on.
void CAc97Channel::Pause(void)
{
    AutoIrql();

    CHANNEL_REG8(AC97_CHANNEL_CONTROL) = 0;
}

// Lets the channel play. dwPosition: where in the current piece it begins, in bytes, or AC97_RUN_WHERE_IT_STANDS.
void CAc97Channel::Run(DWORD dwPosition)
{
    AutoIrql();

    if(CHANNEL_REG8(AC97_CHANNEL_STATUS) & AC97_CHANNEL_STATUS_HALTED) {
        Reset();
    }
    if(dwPosition != AC97_RUN_WHERE_IT_STANDS) {
        SetPosition(dwPosition);
    }
    CHANNEL_REG8(AC97_CHANNEL_CONTROL) = AC97_CHANNEL_CONTROL_RUN;
}

// Stops the channel and forgets its pieces. fReset: the count of played samples begins at 0 again too.
void CAc97Channel::Stop(BOOL fReset)
{
    AutoIrql();

    Pause();
    Reset();
    SetPrds(0, 0, TRUE, TRUE);
    m_dwMode &= ~AC97_CHANNEL_MODE_2;

    if(fReset) {
        m_dwPosition = 0;
        m_dwUnused2c = 0;
    }
}

// Puts a piece of sound behind the others. dwAddress: the physical address; dwSize: in bytes. Whether the list of 32 is full is not checked.
void CAc97Channel::AttachBuffer(DWORD dwAddress, DWORD dwSize)
{
    BYTE bPrd;
    AutoIrql();

    if(m_dwMode & AC97_CHANNEL_MODE_2) {
        m_dwMode &= ~AC97_CHANNEL_MODE_2;
        m_bPrdCount--;
    }

    bPrd = (m_bCurrentPrd + m_bPrdCount) & (AC97_PRD_COUNT - 1);
    m_paPrds[bPrd].dwAddress = dwAddress;
    m_paPrds[bPrd].dwLength = dwSize / 2;               // samples of 16 bits, both channels counted
    m_paPrds[bPrd].dwReserved = 0;
    m_paPrds[bPrd].fPolicy = TRUE;
    m_paPrds[bPrd].fInterrupt = TRUE;

    SetPrds(m_bCurrentPrd, m_bPrdCount + 1, FALSE, TRUE);
}

// Notes which piece plays and how many there are from it on. fCurrent, fLast: writes the number of the one that plays, of the last one, into the
// controller's registers too. In a queue the numbers go round after 32, else after as many as there are.
void CAc97Channel::SetPrds(BYTE bCurrent, BYTE bCount, BOOL fCurrent, BOOL fLast)
{
    BYTE bLast;
    AutoIrql();

    if(bCount) {
        bLast = bCurrent + bCount - 1;

        if(m_dwMode & AC97_CHANNEL_MODE_QUEUE) {
            bCurrent &= AC97_PRD_COUNT - 1;
            bLast &= AC97_PRD_COUNT - 1;
        } else {
            bCurrent %= bCount;
            bLast %= bCount;
        }
    } else {
        bCurrent = 0;
        bLast = 0;
    }

    if(fCurrent) {
        CHANNEL_REG8(AC97_CHANNEL_CURRENT) = bCurrent;
    }
    if(fLast) {
        CHANNEL_REG8(AC97_CHANNEL_LAST) = bLast;
    }
    m_bCurrentPrd = bCurrent;
    m_bPrdCount = bCount;
}

// The controller counts what is still to come, in samples; dwPosition is in bytes from the begin of the piece. Nothing in this program sets a position.
void CAc97Channel::SetPosition(DWORD dwPosition)
{
    CHANNEL_REG16(AC97_CHANNEL_POSITION) = (WORD)m_paPrds[m_bCurrentPrd].dwLength - (WORD)(dwPosition / 2);
    m_dwUnused2c = 0;
}

// Counts only for the digital channel.
void CAc97Channel::SetSpdifFormat(DWORD dwFormat)
{
    AutoIrql();

    if(m_dwChannel == AC97_CHANNEL_DIGITAL) {
        m_dwSpdifFormat = dwFormat;
        AC97_REG32(AC97_SPDIF_FORMAT) = dwFormat;
    }
}

// A piece is at its end: the next one is on. A queue stops by itself when only one piece is left.
void CAc97Channel::ServiceInterrupt(void)
{
    if(m_bPrdCount) {
        m_dwPosition += m_paPrds[m_bCurrentPrd].dwLength;

        if(m_dwMode & AC97_CHANNEL_MODE_QUEUE) {
            if(m_bPrdCount > 2) {
                SetPrds(m_bCurrentPrd + 1, m_bPrdCount - 1, FALSE, FALSE);
            } else {
                Stop(FALSE);
            }
        } else {
            SetPrds(m_bCurrentPrd + 1, m_bPrdCount, FALSE, FALSE);
        }

        if(m_pfnCallback) {
            m_pfnCallback(m_pvContext);
        }
    }
}
