/* The registers and tables of the USB chip and what its driver keeps for them. The chip follows the public standard OHCI, whose words the structures use.
   The chip reads and writes memory itself. An endpoint is a block that it knows (OHCI_ENDPOINT_DESCRIPTOR); on it hangs a chain of transfer descriptors.
   This driver makes one for each packet (only isoch.cpp puts up to eight into one). It puts new ones at the end (TailP), the chip works from the front
   (HeadP) up to TailP, which it does not touch, and hangs what is done on a list that the processor gets with an interrupt (OHCI_HCCA::DoneHead).
   All links that the chip follows are physical addresses: OHCD_GlobalPool.VirtualToPhysical is what must be added to get ours. The driver's own part stands
   behind the chip's in each block.
   (The reference: Usb/ohcd.h, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#ifndef OHCD_H
#define OHCD_H
#include "usb.h"

/* The chip's reasons to call the processor, bits of HcInterruptStatus, HcInterruptEnable and HcInterruptDisable. Our names, after the words of the public OHCI standard. */
#define OHCI_INTERRUPT_SCHEDULING_OVERRUN   0x00000001
#define OHCI_INTERRUPT_DONE_HEAD            0x00000002      /* finished descriptors hang on the list */
#define OHCI_INTERRUPT_START_OF_FRAME       0x00000004
#define OHCI_INTERRUPT_UNRECOVERABLE        0x00000010
#define OHCI_INTERRUPT_FRAME_OVERFLOW       0x00000020      /* the frame number's highest bit has changed */
#define OHCI_INTERRUPT_ROOT_HUB             0x00000040
#define OHCI_INTERRUPT_MASTER               0x80000000      /* all of them on or off */
/* Those that the driver wants; the root hub asks for its own (roothub.cpp) */
#define OHCD_INTERRUPTS (OHCI_INTERRUPT_MASTER | OHCI_INTERRUPT_FRAME_OVERFLOW | OHCI_INTERRUPT_UNRECOVERABLE | OHCI_INTERRUPT_DONE_HEAD | OHCI_INTERRUPT_SCHEDULING_OVERRUN)
/* Bits of HcCommandStatus */
#define OHCI_COMMAND_RESET                  0x1
#define OHCI_COMMAND_CONTROL_LIST_FILLED    0x2
#define OHCI_COMMAND_BULK_LIST_FILLED       0x4
/* What the chip must know of an endpoint. Direction: USB_TRANSFER_DIRECTION_, or 0 if each descriptor says it (endpoint 0). Skip: the chip leaves it alone.
   Format: 1 for a steady stream (isoch.cpp) */
typedef union _OHCI_ENDPOINT_CONTROL {
    ULONG ul;
    struct {
        ULONG FunctionAddress : 7; ULONG EndpointAddress : 4; ULONG Direction : 2; ULONG Speed : 1;
        ULONG Skip : 1; ULONG Format : 1; ULONG MaximumPacketSize : 11; ULONG FutureSoftwareUse : 5;
    };
} OHCI_ENDPOINT_CONTROL;
typedef struct _OHCI_ENDPOINT_DESCRIPTOR { OHCI_ENDPOINT_CONTROL Control; ULONG TailP; ULONG HeadPHaltCarry; ULONG NextED; } OHCI_ENDPOINT_DESCRIPTOR;

/* The address of an endpoint's first descriptor. Its lower four bits are the chip's; the names of the two are ours */
#define OHCI_HEADP_HALTED               1       /* the endpoint has stopped */
#define OHCI_HEADP_TOGGLE               2       /* which of the two kinds of packets comes next */
#define WRITE_HEADP(_endpoint_descriptor_pointer_, _HeadP_)\
            (_endpoint_descriptor_pointer_)->HeadPHaltCarry = (_HeadP_ & 0xFFFFFFF0) | \
            ((_endpoint_descriptor_pointer_)->HeadPHaltCarry & 0x0000000F);
#define READ_HEADP(_endpoint_descriptor_pointer_) ((_endpoint_descriptor_pointer_)->HeadPHaltCarry & 0xFFFFFFF0)

/* ConditionCode: how a descriptor ended. The numbers that are not here are errors; usb.h explains them at USBD_STATUS_CRC. The first two names are ours */
#define OHCI_CC_NO_ERROR                0
#define OHCI_CC_DATA_UNDERRUN           9       /* the device sent less than was asked for */
#define OHCI_CC_NOT_ACCESSED            0xE
#define OHCI_CC_NOT_ACCESSED2           0xF
/* Direction_PID: USB_TRANSFER_DIRECTION_, or this for the question of a control transfer. The names are ours, as are those of DataToggle: which of the two
   kinds of packets it is. 0 and 1 say that the endpoint keeps count (OHCI_HEADP_TOGGLE) */
#define OHCI_TD_DIRECTION_SETUP         0
#define OHCI_TD_DATA0                   2
#define OHCI_TD_DATA1                   3
/* One packet. The chip moves CurrentBufferPointer forward, and sets it to 0 when all of the packet is moved. BufferEnd is the address of the last byte.
   BufferRounding: less data than asked for is no error */
typedef struct _OHCI_TRANSFER_DESCRIPTOR {
    ULONG FutureSoftwareUse1 : 16; ULONG Format : 1; ULONG FutureSoftwareUse2 : 1; ULONG BufferRounding : 1;
    ULONG Direction_PID : 2; ULONG DelayInterrupt : 3; ULONG DataToggle : 2; ULONG ErrorCount : 2; ULONG ConditionCode : 4;
    ULONG CurrentBufferPointer;
    union { ULONG NextTD; struct _OHCI_TRANSFER_DESCRIPTOR *NextTDVirtual; };
    ULONG BufferEnd;
} OHCI_TRANSFER_DESCRIPTOR;
/* The chip's own table in memory: where the endpoints begin that it serves in a frame (the entry with the frame's number modulo 32), the number of the
   frame, and the list of what is done, the newest first */
typedef struct _OHCI_HCCA { ULONG InterruptTable[32]; USHORT FrameNumber; USHORT Pad1; ULONG DoneHead; UCHAR Reserved[120]; } OHCI_HCCA;

typedef struct _OHCD_ENDPOINT {
    OHCI_ENDPOINT_DESCRIPTOR HcEndpointDescriptor;
    UCHAR Flags;                                /* OHCD_ENDPOINT_FLAG_ */
    UCHAR EndpointType;                         /* USB_ENDPOINT_TYPE_ */
    UCHAR ScheduleIndex;                        /* its place in the tree (schedule.cpp), if it is asked at fixed times */
    UCHAR PollingInterval;                      /* in frames */
    ULONG PhysicalAddress;                      /* of this block */
    struct _OHCD_ENDPOINT *Next;                /* in the chip's list, or in that of the free ones */
    ULONG PauseFrame;                           /* from this frame on the chip has let go of it (OHCD_fPauseEndpoint) */
    UCHAR PendingPauseCount;                    /* how many wait for that; the chip may go on when none is left */
    UCHAR Padding;
    USHORT Bandwidth;                           /* what it takes of a frame, in bits (USBD_CalculateUsbBandwidth) */
    USHORT TDInUseCount;                        /* only for reports: how many descriptors the chip has of it */
    UCHAR QueuedUrbCount;                       /* requests that wait ... */
    UCHAR ProgrammedUrbCount;                   /* ... and those that the chip has */
    URB *PendingUrbHeadP; URB *PendingUrbTailP; /* the queue, only for reports; control and bulk requests wait in the queues of OHCD_DEVICE_EXTENSION */
} OHCD_ENDPOINT, *POHCD_ENDPOINT;

#define OHCD_ENDPOINT_FLAG_CLOSING      0x10
#define OHCD_ENDPOINT_FLAG_PAUSING      0x20
#define OHCD_ENDPOINT_FLAG_DELAY_PAUSE  0x40    /* paused while an interrupt was waiting */
/* URB_HCD_AREA::HcdUrbFlags, what has become of a request. The names are ours */
#define OHCD_URB_CANCELED               1
#define OHCD_URB_QUEUED                 2       /* it waits */
#define OHCD_URB_PROGRAMMED             4       /* the chip has it */
#define OHCD_URB_DONE                   8
/* OHCD_TRANSFER_DESCRIPTOR::Type, what it is for. A control transfer has the first three kinds, all others only data. These names and the next three are
   ours */
#define OHCD_TD_DATA                    0
#define OHCD_TD_SETUP                   1       /* the question */
#define OHCD_TD_STATUS                  2       /* the empty packet that closes a control transfer */
#define OHCD_TD_EMPTY                   3       /* the one at the end of the chain, not filled in yet */
#define OHCD_TD_FLAG_LAST               2       /* in Flags: the last one of its request */
/* HostControllerNumber: the number of the chip, or one of these. Nothing here reads it */
#define OHCD_TD_FREE                    0xFF
#define OHCD_TD_SETUP_BUFFER            0xFE    /* minus the number of the chip: it holds only the 8 bytes of a question */
typedef struct _OHCD_TRANSFER_DESCRIPTOR {
    OHCI_TRANSFER_DESCRIPTOR HcTransferDescriptor;
    ULONG PhysicalAddress;                      /* of this block */
    union { struct _OHCD_TRANSFER_DESCRIPTOR *NextFree; OHCD_ENDPOINT *Endpoint; };
    URB *Urb;                                   /* the request that it belongs to */
    UCHAR Flags;
    UCHAR Bytes;                                /* how many of the request's data the packet has, 0 for a question */
    UCHAR Type; UCHAR HostControllerNumber;
} OHCD_TRANSFER_DESCRIPTOR, *POHCD_TRANSFER_DESCRIPTOR;
/* The memory that the chip works in; pool.cpp divides it up. FirstTD to LostMinimumDoneListLength are only filled in: nothing in this program reads them */
typedef struct _OHCD_POOL {
    ULONG VirtualToPhysical;                    /* our address of the memory minus the chip's */
    OHCI_HCCA *Hcca[1];
    OHCD_ENDPOINT *FreeEndpoints;
    OHCD_TRANSFER_DESCRIPTOR *FreeTDs;
    OHCD_TRANSFER_DESCRIPTOR *FirstTD;
    OHCD_TRANSFER_DESCRIPTOR *LastTD;
    ULONG LostDoneHeadCount;
    ULONG LostMinimumDoneListLength;
    /* how many descriptors all control and all bulk requests together may occupy, and what is left of it */
    USHORT ControlQuota; USHORT ControlQuotaRemaining; USHORT BulkQuota; USHORT BulkQuotaRemaining;
    ULONG IsochFreeEndpoints;                   /* a list of its own: each has a ring of IsochMaxBuffers descriptors in front of it */
    ULONG IsochMaxBuffers;
} OHCD_POOL;
extern "C" OHCD_POOL OHCD_GlobalPool;            /* in ohcddata.c, as is OHCD_InterruptObject */

#define OHCD_PoolTDFromPhysicalAddress(PhysicalAddress) \
            ((POHCD_TRANSFER_DESCRIPTOR)(OHCD_GlobalPool.VirtualToPhysical + (PhysicalAddress)))

typedef union _HC_CONTROL_REGISTER {
    ULONG ul;
    struct {
        ULONG ControlBulkServiceRatio : 2;
        ULONG PeriodicListEnable : 1;
        ULONG IsochronousEnable : 1;
        ULONG ControlListEnable : 1;
        ULONG BulkListEnable : 1;
        ULONG HostControllerFunctionalState : 2;
        ULONG InterruptRouting : 1;
        ULONG RemoteWakeupConnected : 1;
        ULONG RemoteWakeupEnable : 1;
        ULONG Reserved : 21;
    };
} HC_CONTROL_REGISTER;
#define HC_OPSTATE_USB_RESET        0
#define HC_OPSTATE_USB_RESUME       1
#define HC_OPSTATE_USB_OPERATIONAL  2
#define HC_OPSTATE_USB_SUSPEND      3
/* The same register as a number: the four lists that the chip works through, and where the state stands in it. Of the control and the bulk list it serves so
   many control endpoints for each bulk endpoint.
   Our names, after the words of the public OHCI standard */
#define OHCI_CONTROL_BULK_RATIO_3_TO_1  0x02
#define OHCI_CONTROL_PERIODIC_LIST      0x04
#define OHCI_CONTROL_ISOCHRONOUS        0x08
#define OHCI_CONTROL_CONTROL_LIST       0x10
#define OHCI_CONTROL_BULK_LIST          0x20
#define OHCI_CONTROL_STATE(_State_)     ((_State_) << 6)
typedef union _HC_COMMAND_STATUS {
    ULONG ul;
    struct {
        ULONG HostControllerReset : 1;
        ULONG ControlListFilled : 1;
        ULONG BulkListFilled : 1;
        ULONG OwnershipChangeRequest : 1;
        ULONG Reserved : 12;
        ULONG SchedulingOverrunCount : 2;
        ULONG Reserved2 : 14;
    };
} HC_COMMAND_STATUS;
/* Lengths in bits of a frame, which has 12,000 by the standard. The names are ours */
#define OHCD_FRAME_LENGTH       0x2ED8      /* at the start; the register holds one less than the length. OHCD_FollowSoundClock changes it later by some bits */
#define OHCD_FRAME_DATA         0x2772      /* 10,098: (length - 210) * 6 / 7, as the OHCI standard has it. The most that may be moved in one go */
#define OHCD_FRAME_PERIODIC     0x236F      /* 9,071: so much is given away to endpoints that are asked at fixed times */
#define OHCD_PERIODIC_START     0x2A29      /* 10,793, nine tenths of the length. The chip counts down; from here on those endpoints come first */
typedef union _HC_FRAME_INTERVAL {
    ULONG ul;
    struct { ULONG FrameInterval : 14; ULONG Reserved : 2; ULONG FSLargestDataPacket : 15; ULONG FrameIntervalToggle : 1; };
} HC_FRAME_INTERVAL;
/* Where the chip is: its registers and its interrupt. Not asked of the hardware here, HCD_EnumHardware writes it down */
typedef struct _PCI_DEVICE_ADDRESS { UCHAR Type; UCHAR Pad[3]; ULONG Base; ULONG Length; } PCI_DEVICE_ADDRESS;
typedef struct _PCI_DEVICE_DESCRIPTOR {
    ULONG Bus; ULONG Slot; USHORT VendorID; USHORT DeviceID; UCHAR BaseClass; UCHAR SubClass; UCHAR ProgIf; UCHAR Reserved[1];
    struct {
        PCI_DEVICE_ADDRESS Address[1];
        struct { ULONG Vector; ULONG Affinity; UCHAR Irql; } Interrupt;
    } ResourceData;
} PCI_DEVICE_DESCRIPTOR;
typedef struct _KINTERRUPT {
    BOOLEAN (__stdcall *ServiceRoutine)(struct _KINTERRUPT *, PVOID);
    PVOID ServiceContext; ULONG BusInterruptLevel; KIRQL Irql; BOOLEAN Connected; BOOLEAN ShareVector; UCHAR Mode;
    ULONG ServiceCount; UCHAR DispatchCode[0x5C];
} KINTERRUPT;
extern "C" KINTERRUPT OHCD_InterruptObject[1];
/* The chip's own sockets, its "root hub". Our names, after the words of the public OHCI standard */
#define OHCI_RH_NO_POWER_SWITCHING              0x00000200      /* HcRhDescriptorA: the sockets always have power */
#define OHCI_RH_NO_OVER_CURRENT_PROTECTION      0x00001000
#define OHCI_RH_CLEAR_REMOTE_WAKEUP_ENABLE      0x80000000      /* written to HcRhStatus */
/* HcRhPortStatus is read as the bits USB_PORT_ (usb.h), but written as orders, and there the bits mean something else. In the upper half a 1 clears the note
   that something has changed */
#define OHCI_PORT_CLEAR_ENABLE                  0x0001
#define OHCI_PORT_SET_RESET                     0x0010
typedef union _HC_RH_DESCRIPTOR_A { ULONG ul; struct { UCHAR NumberDownstreamPorts; UCHAR Flags; UCHAR Reserved; UCHAR PowerOnToPowerGoodTime; }; } HC_RH_DESCRIPTOR_A;
typedef union _HC_RH_DESCRIPTOR_B { ULONG ul; struct { USHORT DeviceRemovable; USHORT PortPowerControlMask; }; } HC_RH_DESCRIPTOR_B;
typedef union _HC_RH_STATUS { ULONG ul; struct { USHORT HubStatus; USHORT HubStatusChange; }; } HC_RH_STATUS;
typedef union _HC_RH_PORT_STATUS { ULONG ul; struct { USHORT PortStatus; USHORT PortStatusChange; }; } HC_RH_PORT_STATUS;
/* The sound chip counts the samples it has played, 48 in a millisecond. (Our name) */
#define SOUND_SAMPLE_COUNTER (*(volatile ULONG *)0xFE80200C)
typedef struct _OHCI_OPERATIONAL_REGISTERS {
    ULONG HcRevision; HC_CONTROL_REGISTER HcControl; HC_COMMAND_STATUS HcCommandStatus;
    ULONG HcInterruptStatus; ULONG HcInterruptEnable; ULONG HcInterruptDisable; ULONG HcHCCA;
    ULONG HcPeriodCurrentED; ULONG HcControlHeadED; ULONG HcControlCurrentED; ULONG HcBulkHeadED;
    ULONG HcBulkCurrentED; ULONG HcDoneHead; HC_FRAME_INTERVAL HcFmInterval; ULONG HcFmRemaining;
    ULONG HcFmNumber; ULONG HcPeriodicStart; ULONG HcLSThreshold; HC_RH_DESCRIPTOR_A HcRhDescriptorA;
    HC_RH_DESCRIPTOR_B HcRhDescriptorB; HC_RH_STATUS HcRhStatus; HC_RH_PORT_STATUS HcRhPortStatus[4];
} OHCI_OPERATIONAL_REGISTERS;

/* The timetable of the endpoints that are asked at fixed times, a tree (schedule.cpp). Bandwidth counts bits of a frame */
typedef struct _OHCD_INTERRUPT_SCHEDULE_NODE {
    UCHAR RegisterHead; UCHAR Pad;
    USHORT Bandwidth;                           /* the endpoints of this place together */
    USHORT BandwidthChildren;                   /* the fullest way down from here, without this place */
    USHORT BandwidthParents;                    /* all places above it together */
    OHCD_ENDPOINT *EndpointHead; OHCD_ENDPOINT *EndpointTail;
} OHCD_INTERRUPT_SCHEDULE_NODE, *POHCD_INTERRUPT_SCHEDULE_NODE;
typedef struct _OHCD_ENDPOINT_SCHEDULE {
    OHCD_INTERRUPT_SCHEDULE_NODE InterruptSchedule[64];
    OHCD_ENDPOINT *ControlHead; OHCD_ENDPOINT *BulkHead;
    USHORT BandwidthPeriodic;                   /* so much of a frame may be given away at fixed times */
    USHORT BandwidthTotal;                      /* nothing in this program reads it */
} OHCD_ENDPOINT_SCHEDULE, *POHCD_ENDPOINT_SCHEDULE;
typedef struct _HAL_SHUTDOWN_REGISTRATION {
    void (__stdcall *NotificationRoutine)(struct _HAL_SHUTDOWN_REGISTRATION *); LONG Priority; LIST_ENTRY ListEntry;
} HAL_SHUTDOWN_REGISTRATION;
typedef struct _OHCD_ROOT_HUB_OBJECT {
    UCHAR NumberOfPorts;
    UCHAR DeviceDetectedBitmap;                 /* the sockets with a device that was reported, bit 0 for socket 1 */
    LARGE_INTEGER PowerOnToGoodTime;            /* not used here */
    void (__stdcall *ResetComplete)(LONG, PVOID); PVOID ResetContext;   /* who asked for a reset; NULL when none is under way */
    KTIMER ResetTimeoutTimer; KDPC ResetTimeoutDPC;
} OHCD_ROOT_HUB_OBJECT;
/* All that the driver keeps for one chip. The class drivers' side hands it around as "HcdExtension" */
typedef struct _OHCD_DEVICE_EXTENSION {
    OHCI_OPERATIONAL_REGISTERS *OperationalRegisters;
    ULONG OperationalRegistersLength;
    OHCI_HCCA *HCCA;
    OHCD_ENDPOINT_SCHEDULE Schedule;
    ULONG FrameHighPart;                         /* the chip counts frames in 16 bits only; this is the rest (OHCD_Get32BitFrameNumber) */
    URB *ControlUrbHeadP; URB *ControlUrbTailP; URB *BulkUrbHeadP; URB *BulkUrbTailP;   /* two queues of requests that wait for free descriptors */
    URB *PendingCancels; URB *PendingAborts; URB *PendingCloses;                        /* these wait until the chip has let go of their endpoint */
    struct { ULONG InterruptsSignaled; ULONG Frame; } IsrDpc_Context;
    KDPC IsrDpc;
    ULONG HostControllerNumber;
    OHCD_ROOT_HUB_OBJECT RootHubObject;
    HAL_SHUTDOWN_REGISTRATION ShutdownRegistration;
    LONG ClockStart;                             /* these three are for OHCD_FollowSoundClock (names ours): the difference of the two clocks when the comparing began, in samples ... */
    LONG ClockDrift;                             /* ... by how many ms it has changed since ... */
    ULONG ClockCheckFrame;                       /* ... and in which frame that changed last, or was last corrected */
} OHCD_DEVICE_EXTENSION, *POHCD_DEVICE_EXTENSION;

extern "C" {
USHORT __stdcall USBD_CalculateUsbBandwidth(USHORT MaxPacketSize, UCHAR EndpointType, UCHAR LowSpeed);
void __stdcall OHCD_PoolFreeTD(OHCD_TRANSFER_DESCRIPTOR *TD);
void __stdcall USBD_CompleteRequest(URB *Urb);
ULONG __fastcall OHCD_Get32BitFrameNumber(OHCD_DEVICE_EXTENSION *DeviceExtension);
void __fastcall OHCD_ScheduleRemoveEndpointControlOrBulk(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
void __fastcall OHCD_ScheduleRemoveEndpointPeriodic(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint);
__declspec(dllimport) KIRQL __stdcall KeRaiseIrqlToDpcLevel(void);
__declspec(dllimport) KIRQL __fastcall KfRaiseIrql(KIRQL NewIrql);
__declspec(dllimport) void __fastcall KfLowerIrql(KIRQL NewIrql);
}

#endif
