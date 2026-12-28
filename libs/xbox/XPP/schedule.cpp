/* Which endpoint the USB chip serves when. Control and bulk endpoints stand in two plain lists, which the chip goes through when it has time. Those that are
   asked at fixed times stand in a tree of 64 places (InterruptSchedule), and a share of each frame is set aside for them; one that does not fit in any more
   is refused.
   The chip knows no tree. It has a table of 32 lists, takes the next one in each frame, and follows each list to its end. The tree is how the 32 lists run
   together: an endpoint in the lowest row is in one list, the one at the top (place 1) in all of them, so it is served in every frame. Place 0 comes behind
   the top. OHCD_ScheduleAddEndpointPeriodic says more on the places.
   (The reference: Usb/schedule.cpp, which says that its names and layouts come from the records in Microsoft's debug library of the kit 4361.) */
#include "ohcd.h"

#define OHCD_GET_PARENT_INTERRUPT_INDEX(_index_)    ((_index_) >> 1)
#define OHCD_GET_CHILD1_INTERRUPT_INDEX(_index_)    ((_index_) << 1)
#define OHCD_GET_CHILD2_INTERRUPT_INDEX(_index_)    (((_index_) << 1) + 1)
#define OHCD_GET_SIBLING_INTERRUPT_INDEX(_index_)   ((_index_) ^ 1)

// Empties the lists in the chip and notes how much of a frame may be given away. The chip must have been reset, and must not run yet.
// `schedule` is there for the compiler, and is our guess: with the two stores through a pointer it reads the address of the registers anew after the first, as the program does.
extern "C" void __fastcall OHCD_ScheduleInitialize(OHCD_DEVICE_EXTENSION *DeviceExtension)
{
    OHCD_ENDPOINT_SCHEDULE *schedule = &DeviceExtension->Schedule;

    DeviceExtension->OperationalRegisters->HcHCCA = (ULONG)DeviceExtension->HCCA - OHCD_GlobalPool.VirtualToPhysical;
    DeviceExtension->OperationalRegisters->HcPeriodCurrentED = 0;
    DeviceExtension->OperationalRegisters->HcControlHeadED = 0;
    DeviceExtension->OperationalRegisters->HcControlCurrentED = 0;
    DeviceExtension->OperationalRegisters->HcBulkHeadED = 0;
    DeviceExtension->OperationalRegisters->HcBulkCurrentED = 0;
    DeviceExtension->OperationalRegisters->HcDoneHead = 0;
    schedule->BandwidthTotal = OHCD_FRAME_DATA;
    DeviceExtension->OperationalRegisters->HcPeriodicStart = OHCD_PERIODIC_START;
    schedule->BandwidthPeriodic = OHCD_FRAME_PERIODIC;
    /* the chip begins a packet for a slow device only if so much of the frame is left: room for the largest one, 8 bytes */
    DeviceExtension->OperationalRegisters->HcLSThreshold = USBD_CalculateUsbBandwidth(8, USB_ENDPOINT_TYPE_INTERRUPT, TRUE);
}

extern "C" {
void __fastcall OHCD_HookNewEndpointToChildren(OHCD_DEVICE_EXTENSION *DeviceExtension, ULONG PhysicalAddress, UCHAR Index);
ULONG __fastcall OHCD_ReverseBits(ULONG Count, ULONG Value);
}

/* Puts an endpoint at the front of the chip's list. That is safe while the chip runs: the new one leads on to the old first one before the chip can see it */
extern "C" void __fastcall OHCD_ScheduleAddEndpointControlOrBulk(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint)
{
    OHCD_ENDPOINT **head;
    ULONG *headRegister;

    if (Endpoint->EndpointType == USB_ENDPOINT_TYPE_CONTROL) {
        head = &DeviceExtension->Schedule.ControlHead;
        headRegister = &DeviceExtension->OperationalRegisters->HcControlHeadED;
    } else {
        head = &DeviceExtension->Schedule.BulkHead;
        headRegister = &DeviceExtension->OperationalRegisters->HcBulkHeadED;
    }
    Endpoint->Next = *head;
    *head = Endpoint;
    if (Endpoint->Next == NULL) {
        Endpoint->HcEndpointDescriptor.NextED = 0;
    } else {
        Endpoint->HcEndpointDescriptor.NextED = Endpoint->Next->PhysicalAddress;
    }
    *headRegister = Endpoint->PhysicalAddress;
}

/* Takes it out again. The chip may still stand at it, so its memory must stay as it is until the endpoint has been paused (OHCD_fCloseEndpoint) */
extern "C" void __fastcall OHCD_ScheduleRemoveEndpointControlOrBulk(OHCD_DEVICE_EXTENSION *DeviceExtension, OHCD_ENDPOINT *Endpoint)
{
    OHCD_ENDPOINT **head;
    ULONG *headRegister;
    OHCD_ENDPOINT *previous;
    OHCD_ENDPOINT *current;

    if (Endpoint->EndpointType == USB_ENDPOINT_TYPE_CONTROL) {
        head = &DeviceExtension->Schedule.ControlHead;
        headRegister = &DeviceExtension->OperationalRegisters->HcControlHeadED;
    } else {
        head = &DeviceExtension->Schedule.BulkHead;
        headRegister = &DeviceExtension->OperationalRegisters->HcBulkHeadED;
    }
    previous = NULL;
    current = *head;
    do {
        if (Endpoint == current) {
            break;
        }
        previous = current;
        current = current->Next;
    } while (current != NULL);
    if (previous != NULL) {
        previous->Next = current->Next;
        previous->HcEndpointDescriptor.NextED = current->HcEndpointDescriptor.NextED;
    } else {
        *head = current->Next;
        *headRegister = current->HcEndpointDescriptor.NextED;
    }
}

/* The lowest Count bits of Value in reversed order */
extern "C" ULONG __fastcall OHCD_ReverseBits(ULONG Count, ULONG Value)
{
    ULONG result = 0;

    if (Count > 0) {
        do {
            result = (Value & 1) + result * 2;
            Value >>= 1;
        } while (--Count != 0);
    }
    return result;
}

// Lets the chip find an endpoint: whatever lies below the place Index of the tree goes on to it at its end. An empty place hands the call down to both places below it.
// Below the lowest row stands the chip's own table of 32 entries, in the order of the reversed bits: so the two lists that meet in a place are as far apart
// in time as they can be.
// The macros write `<< 1`; with `* 2` the compiler works both numbers out together, and the registers are others.
extern "C" void __fastcall OHCD_HookNewEndpointToChildren(OHCD_DEVICE_EXTENSION *DeviceExtension, ULONG PhysicalAddress, UCHAR Index)
{
    UCHAR pass;
    UCHAR node;

    if (Index >= 0x20) {
        DeviceExtension->HCCA->InterruptTable[OHCD_ReverseBits(5, Index - 0x20)] = PhysicalAddress;
        return;
    }
    for (node = OHCD_GET_CHILD2_INTERRUPT_INDEX(Index), pass = 0; pass < 2; pass++) {
        OHCD_INTERRUPT_SCHEDULE_NODE *scheduleNode = &DeviceExtension->Schedule.InterruptSchedule[node];

        if (scheduleNode->EndpointHead == NULL) {
            OHCD_HookNewEndpointToChildren(DeviceExtension, PhysicalAddress, node);
        } else {
            scheduleNode->EndpointTail->HcEndpointDescriptor.NextED = PhysicalAddress;
        }
        node = OHCD_GET_CHILD1_INTERRUPT_INDEX(Index);
        if (node == 0) {
            break;
        }
    }
}

// Gives an endpoint that is asked at fixed times its place in the tree. Place 1 is served in every frame, 2 and 3 in every second one, 4 to 7 in every fourth ... 32 to 63 in every 32nd;
// below place n lie 2n and 2n + 1. Place 0 is for the endpoints with a steady stream (sound) and is served behind all the others.
// Among the places that are served often enough the one with the least to do is taken: its own share of the frame, the largest below it and all above it.
// Returns USBD_STATUS_NO_BANDWIDTH if even there the frame would be too full. A PollingInterval of 0 is not caught: nodeMax becomes 255, and the loop over
// the places does not end.
extern "C" USBD_STATUS __fastcall OHCD_ScheduleAddEndpointPeriodic(POHCD_DEVICE_EXTENSION DeviceExtension, POHCD_ENDPOINT Endpoint)
{
    POHCD_ENDPOINT_SCHEDULE schedule = &DeviceExtension->Schedule;
    UCHAR   node, nodeTemp, nodeMin, nodeMax, nodeBest;
    USHORT  bestBandwidth, nodeBandwidth;

    if(USB_ENDPOINT_TYPE_INTERRUPT == Endpoint->EndpointType)
    {
        for(nodeMin = 32; nodeMin > Endpoint->PollingInterval; nodeMin >>= 1);
        nodeMax = 2*nodeMin - 1;
        bestBandwidth = 12000;  /* a frame has 12,000 bits, so every place is better than this */
        for(node = nodeMin; node <= nodeMax; node++)
        {
            nodeBandwidth = schedule->InterruptSchedule[node].BandwidthChildren +
                            schedule->InterruptSchedule[node].Bandwidth +
                            schedule->InterruptSchedule[node].BandwidthParents;
            if(nodeBandwidth < bestBandwidth)
            {
                bestBandwidth = nodeBandwidth;
                nodeBest = node;
            }
        }
    }
    else
    {
        bestBandwidth = schedule->InterruptSchedule[0].BandwidthChildren +
                        schedule->InterruptSchedule[0].Bandwidth;
        nodeBest = 0;
    }

    if( (bestBandwidth + Endpoint->Bandwidth) > schedule->BandwidthPeriodic )
    {
        return USBD_STATUS_NO_BANDWIDTH;
    }

    /* Note the share here, as "above" in each place below, and as "largest below" on the way up, as far as this side is the fuller one */
    Endpoint->ScheduleIndex = nodeBest;
    schedule->InterruptSchedule[nodeBest].Bandwidth += Endpoint->Bandwidth;

    if(nodeBest == 0)
    {
        nodeMin = nodeMax = 1;
    }
    else
    {
        nodeMin = OHCD_GET_CHILD1_INTERRUPT_INDEX(nodeBest);
        nodeMax = OHCD_GET_CHILD2_INTERRUPT_INDEX(nodeBest);
    }
    while(nodeMax <=64)
    {
        for(node = nodeMin; node <= nodeMax; node++)
        {
            schedule->InterruptSchedule[node].BandwidthParents += Endpoint->Bandwidth;
        }
        nodeMin = OHCD_GET_CHILD1_INTERRUPT_INDEX(nodeMin);
        nodeMax = OHCD_GET_CHILD2_INTERRUPT_INDEX(nodeMax);
    }

    node = nodeBest;
    while(node > 1)
    {
        nodeTemp = OHCD_GET_SIBLING_INTERRUPT_INDEX(node);
        if(
            (schedule->InterruptSchedule[node].BandwidthChildren
            + schedule->InterruptSchedule[node].Bandwidth)
            <=
            (schedule->InterruptSchedule[nodeTemp].BandwidthChildren
            + schedule->InterruptSchedule[nodeTemp].Bandwidth)
        ) break;
        nodeTemp = OHCD_GET_PARENT_INTERRUPT_INDEX(node);
        schedule->InterruptSchedule[nodeTemp].BandwidthChildren =
            schedule->InterruptSchedule[node].BandwidthChildren +
            schedule->InterruptSchedule[node].Bandwidth;
        node = nodeTemp;
    }
    if(node == 1)
    {
        schedule->InterruptSchedule[0].BandwidthChildren =
                schedule->InterruptSchedule[1].BandwidthChildren +
                schedule->InterruptSchedule[1].Bandwidth;
    }

    /* Hang it in. The first one of a place leads on to the nearest place above that has one; a further one goes in front of the others */
    if(NULL == schedule->InterruptSchedule[nodeBest].EndpointHead)
    {
        node = OHCD_GET_PARENT_INTERRUPT_INDEX(nodeBest);
        while( !schedule->InterruptSchedule[node].EndpointHead && node)
        {
            node = OHCD_GET_PARENT_INTERRUPT_INDEX(node);
        }
        if(schedule->InterruptSchedule[node].EndpointHead)
        {
            Endpoint->HcEndpointDescriptor.NextED = schedule->InterruptSchedule[node].EndpointHead->PhysicalAddress;
        }
        schedule->InterruptSchedule[nodeBest].EndpointHead = Endpoint;
        schedule->InterruptSchedule[nodeBest].EndpointTail = Endpoint;
        Endpoint->Next = NULL;
    }
    else
    {
        Endpoint->Next = schedule->InterruptSchedule[nodeBest].EndpointHead;
        schedule->InterruptSchedule[nodeBest].EndpointHead = Endpoint;
        Endpoint->HcEndpointDescriptor.NextED = Endpoint->Next->PhysicalAddress;
    }

    OHCD_HookNewEndpointToChildren(DeviceExtension, Endpoint->PhysicalAddress, nodeBest);
    return USBD_STATUS_SUCCESS;
}

/* The way back: takes the endpoint out of its place, lets what led to it lead on to what follows, and corrects the three sums. As with the other lists its
   memory must stay as it is for a while */
extern "C" void __fastcall OHCD_ScheduleRemoveEndpointPeriodic(POHCD_DEVICE_EXTENSION DeviceExtension, POHCD_ENDPOINT Endpoint)
{
    POHCD_ENDPOINT_SCHEDULE schedule = &DeviceExtension->Schedule;
    UCHAR node = Endpoint->ScheduleIndex;
    UCHAR nodeMin, nodeMax, nodeTemp, nodeParent;
    POHCD_ENDPOINT previousEndpoint, currentEndpoint;
    ULONG nextPhysicalAddress;
    USHORT endpointBandwidth = Endpoint->Bandwidth;

    previousEndpoint = NULL;
    currentEndpoint = schedule->InterruptSchedule[node].EndpointHead;
    do
    {
        if(currentEndpoint == Endpoint) break;
        previousEndpoint = currentEndpoint;
        currentEndpoint = currentEndpoint->Next;
    } while(currentEndpoint);

    if(NULL == currentEndpoint->Next)
    {
        schedule->InterruptSchedule[node].EndpointTail = previousEndpoint;
        nextPhysicalAddress = 0;
        if(node)  /* the chip serves place 0 last: behind its last endpoint nothing follows */
        {
            nodeTemp = OHCD_GET_PARENT_INTERRUPT_INDEX(node);
            while( !schedule->InterruptSchedule[nodeTemp].EndpointHead && nodeTemp)
            {
                nodeTemp = OHCD_GET_PARENT_INTERRUPT_INDEX(nodeTemp);
            }
            if(schedule->InterruptSchedule[nodeTemp].EndpointHead)
            {
                nextPhysicalAddress = schedule->InterruptSchedule[nodeTemp].EndpointHead->PhysicalAddress;
            }
        }
    } else
    {
        nextPhysicalAddress = currentEndpoint->Next->PhysicalAddress;
    }

    if(NULL == previousEndpoint)
    {
        schedule->InterruptSchedule[node].EndpointHead = currentEndpoint->Next;
        OHCD_HookNewEndpointToChildren(
                    DeviceExtension,
                    nextPhysicalAddress,
                    node
                    );
    }
    else
    {
        previousEndpoint->Next = currentEndpoint->Next;
        previousEndpoint->HcEndpointDescriptor.NextED = nextPhysicalAddress;
    }

    schedule->InterruptSchedule[node].Bandwidth -= endpointBandwidth;
    if(node == 0)
    {
        nodeMin = nodeMax = 1;
    }
    else
    {
        nodeMin = OHCD_GET_CHILD1_INTERRUPT_INDEX(node);
        nodeMax = OHCD_GET_CHILD2_INTERRUPT_INDEX(node);
    }
    while(nodeMax <=64)
    {
        for(nodeTemp = nodeMin; nodeTemp <= nodeMax; nodeTemp++)
        {
            schedule->InterruptSchedule[nodeTemp].BandwidthParents -= Endpoint->Bandwidth;
        }
        nodeMin = OHCD_GET_CHILD1_INTERRUPT_INDEX(nodeMin);
        nodeMax = OHCD_GET_CHILD2_INTERRUPT_INDEX(nodeMax);
    }
    while(node > 1)
    {
        nodeTemp = OHCD_GET_SIBLING_INTERRUPT_INDEX(node);
        nodeParent = OHCD_GET_PARENT_INTERRUPT_INDEX(node);
        if(
            (schedule->InterruptSchedule[node].BandwidthChildren
            + schedule->InterruptSchedule[node].Bandwidth)
            <=
            (schedule->InterruptSchedule[nodeTemp].BandwidthChildren
            + schedule->InterruptSchedule[nodeTemp].Bandwidth)
        )
        {
            if(
                (schedule->InterruptSchedule[nodeTemp].BandwidthChildren + schedule->InterruptSchedule[nodeTemp].Bandwidth)
                == schedule->InterruptSchedule[nodeParent].BandwidthChildren
            ) {
             break;
            } else
            {
                node = nodeTemp;
            }
        }
        schedule->InterruptSchedule[nodeParent].BandwidthChildren =
            schedule->InterruptSchedule[node].BandwidthChildren +
            schedule->InterruptSchedule[node].Bandwidth;
        node = nodeParent;
    }
    if(node == 1)
    {
        schedule->InterruptSchedule[0].BandwidthChildren =
                schedule->InterruptSchedule[1].BandwidthChildren +
                schedule->InterruptSchedule[1].Bandwidth;
    }
}
