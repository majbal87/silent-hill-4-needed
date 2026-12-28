/* The heap: memory in pieces for the library and the game. It is the heap of Windows NT 5 without tags, lookaside lists and the debugging version; blocks are counted in units of 16 bytes.
   A heap has up to 64 segments, stretches of address space of which only a part has memory (is "committed"). The memory is one row of blocks without gaps:
   each begins with a HEAP_ENTRY of 16 bytes, which has its own size and that of the block in front, so that both neighbours can be found.
   HEAP_ENTRY_LAST_ENTRY marks the last block before a stretch without memory. Such stretches are noted in a list of each segment, in order of address
   (HEAP_UNCOMMMTTED_RANGE, "UCR").
   Free blocks hang in 128 lists: list n has the blocks of n units, list 0 all with 128 and more, the smallest in front. For each list but list 0 a bit
   says whether there is anything in it.
   The ways in are RtlAllocateHeap, RtlFreeHeap, RtlReAllocateHeap and RtlSizeHeap: for LocalAlloc and HeapFree (heapapi.c), XMemAlloc (xmem.c) and the
   runtime's malloc and realloc (libs/xbox/LIBCMT). All but the last take the heap's lock; the functions Rtlp... expect that it is held.
   (The reference: Xapi/heap.c. New here: every piece given out or taken back is told to the debugger, and three functions differ for it.) */
#include "xapip.h"
#include "dm.h"

typedef struct _LIST_ENTRY {
    struct _LIST_ENTRY *Flink;
    struct _LIST_ENTRY *Blink;
} LIST_ENTRY, *PLIST_ENTRY;

/* The head of every block. The address that the caller gets is the one behind it */
typedef struct _HEAP_ENTRY {
    USHORT Size;                        /* in units of 16 bytes, with this head */
    USHORT PreviousSize;                /* of the block in front; 0 if there is none */
    UCHAR SegmentIndex;
    UCHAR Flags;                        /* HEAP_ENTRY_ */
    UCHAR UnusedBytes;                  /* of a used block: how much longer it is than what was asked for, the head included */
    UCHAR SmallTagIndex;
    ULONGLONG Reserved1;
} HEAP_ENTRY, *PHEAP_ENTRY;

#define ROUND_UP_TO_POWER2(x, n) (((ULONG_PTR)(x) + ((n) - 1)) & ~((ULONG_PTR)(n) - 1))

typedef double QUAD;

typedef SIZE_T *PSIZE_T;

/* A note: from Address on, Size bytes of the segment have no memory */
typedef struct _HEAP_UNCOMMMTTED_RANGE {
    struct _HEAP_UNCOMMMTTED_RANGE *Next;
    ULONG Address;
    ULONG Size;
    ULONG filler;
} HEAP_UNCOMMMTTED_RANGE, *PHEAP_UNCOMMMTTED_RANGE;

/* Memory out of which such notes are cut, when the eight at the front of the heap are used up */
typedef struct _HEAP_UCR_SEGMENT {
    struct _HEAP_UCR_SEGMENT *Next;
    ULONG ReservedSize;
    ULONG CommittedSize;
    ULONG filler;
} HEAP_UCR_SEGMENT, *PHEAP_UCR_SEGMENT;

struct _HEAP;
typedef struct _HEAP_SEGMENT {
    HEAP_ENTRY Entry;
    ULONG Signature;
    ULONG Flags;
    struct _HEAP *Heap;
    ULONG LargestUnCommittedRange;      /* in bytes */
    PVOID BaseAddress;
    ULONG NumberOfPages;
    PHEAP_ENTRY FirstEntry;
    PHEAP_ENTRY LastValidEntry;         /* the end of the segment, behind its last page */
    ULONG NumberOfUnCommittedPages;
    ULONG NumberOfUnCommittedRanges;
    PHEAP_UNCOMMMTTED_RANGE UnCommittedRanges;
    USHORT AllocatorBackTraceIndex;
    USHORT Reserved;
    PHEAP_ENTRY LastEntryInSegment;     /* a block with HEAP_ENTRY_LAST_ENTRY, most likely; looked at first when such a one is wanted */
} HEAP_SEGMENT, *PHEAP_SEGMENT;

typedef NTSTATUS (NTAPI *PRTL_HEAP_COMMIT_ROUTINE)(PVOID Base, PVOID *CommitAddress, PULONG CommitSize);

#define HEAP_MAXIMUM_FREELISTS 128
#define HEAP_MAXIMUM_SEGMENTS 64

typedef struct _HEAP_PSEUDO_TAG_ENTRY {
    ULONG Allocs;
    ULONG Frees;
    SIZE_T Size;
} HEAP_PSEUDO_TAG_ENTRY, *PHEAP_PSEUDO_TAG_ENTRY;

typedef struct _HEAP {
    HEAP_ENTRY Entry;
    ULONG Signature;
    ULONG Flags;
    ULONG ForceFlags;
    ULONG VirtualMemoryThreshold;       /* in units; a larger block gets pages of its own */
    ULONG SegmentReserve;               /* how much address space the next segment gets, and how much memory at once; both in bytes */
    ULONG SegmentCommit;
    ULONG DeCommitFreeBlockThreshold;   /* in units: a free block of at least so many goes back to the system ... */
    ULONG DeCommitTotalFreeThreshold;   /* ... if all free blocks together have at least so many */
    ULONG TotalFreeSize;                /* in units */
    ULONG MaximumAllocationSize;
    USHORT ProcessHeapsListIndex;
    USHORT HeaderValidateLength;
    PVOID HeaderValidateCopy;
    USHORT NextAvailableTagIndex;
    USHORT MaximumTagIndex;
    PVOID TagEntries;
    PHEAP_UCR_SEGMENT UCRSegments;
    PHEAP_UNCOMMMTTED_RANGE UnusedUnCommittedRanges;    /* notes that are free */
    ULONG AlignRound;
    ULONG AlignMask;
    LIST_ENTRY VirtualAllocdBlocks;     /* the blocks with pages of their own */
    PHEAP_SEGMENT Segments[HEAP_MAXIMUM_SEGMENTS];
    union {
        ULONG FreeListsInUseUlong[HEAP_MAXIMUM_FREELISTS / 32];
        UCHAR FreeListsInUseBytes[HEAP_MAXIMUM_FREELISTS / 8];
    } u;
    USHORT FreeListsInUseTerminate;
    USHORT AllocatorBackTraceIndex;
    ULONG Reserved1[2];
    PHEAP_PSEUDO_TAG_ENTRY PseudoTagEntries;
    LIST_ENTRY FreeLists[HEAP_MAXIMUM_FREELISTS];
    PVOID LockVariable;
    PRTL_HEAP_COMMIT_ROUTINE CommitRoutine;
    PVOID Lookaside;
    ULONG LookasideLockCount;
} HEAP, *PHEAP;

/* A free block: behind its head, where a used one has its content, it keeps its place in a list. */
typedef struct _HEAP_FREE_ENTRY {
    USHORT Size;
    USHORT PreviousSize;
    UCHAR SegmentIndex;
    UCHAR Flags;
    UCHAR Index;
    UCHAR Mask;
    LIST_ENTRY FreeList;
    ULONGLONG Reserved1;
} HEAP_FREE_ENTRY, *PHEAP_FREE_ENTRY;

NTKERNELAPI ULONG NTAPI RtlCompareMemoryUlong(PVOID Source, ULONG Length, ULONG Pattern);

#define HEAP_ENTRY_BUSY 0x01
#define HEAP_ENTRY_EXTRA_PRESENT 0x02           /* it has a HEAP_ENTRY_EXTRA */
#define HEAP_ENTRY_FILL_PATTERN 0x04            /* it was filled with FREE_HEAP_FILL when it became free; nothing in this program does that */
#define HEAP_ENTRY_VIRTUAL_ALLOC 0x08           /* it has pages of its own (HEAP_VIRTUAL_ALLOC_ENTRY) */
#define HEAP_ENTRY_LAST_ENTRY 0x10              /* behind it there is no memory, or the segment ends */
/* Three bits that whoever asks for the block may choose, in the block and in the call. */
#define HEAP_ENTRY_SETTABLE_FLAGS 0xE0
#define HEAP_SETTABLE_USER_FLAGS 0x00000E00
#define HEAP_GRANULARITY_SHIFT 4
#define HEAP_MAXIMUM_BLOCK_SIZE 0xFF00          /* in units, because Size has 16 bits */
#define HEAP_NUMBER_OF_PSEUDO_TAG (HEAP_MAXIMUM_FREELISTS + 1)
#define FREE_HEAP_FILL 0xFEEEFEEE

/* Sixteen bytes more that a used block can have at its end. */
typedef struct _HEAP_ENTRY_EXTRA {
    union {
        struct {
            USHORT AllocatorBackTraceIndex;
            USHORT TagIndex;
            ULONG Settable;
        };
        ULONGLONG ZeroInit;
    };
    ULONGLONG ZeroInit1;
} HEAP_ENTRY_EXTRA, *PHEAP_ENTRY_EXTRA;

/* And what is left of them when the block is free again: its last four bytes. */
typedef struct _HEAP_FREE_ENTRY_EXTRA {
    USHORT TagIndex;
    USHORT FreeBackTraceIndex;
} HEAP_FREE_ENTRY_EXTRA, *PHEAP_FREE_ENTRY_EXTRA;

/* A large block gets pages of its own from the system. This stands in front of it. */
typedef struct _HEAP_VIRTUAL_ALLOC_ENTRY {
    LIST_ENTRY Entry;
    HEAP_ENTRY_EXTRA ExtraStuff;
    ULONG CommitSize;
    ULONG ReserveSize;
    HEAP_ENTRY BusyBlock;
} HEAP_VIRTUAL_ALLOC_ENTRY, *PHEAP_VIRTUAL_ALLOC_ENTRY;

#define HEAP_GROWABLE 0x00000002
#define HEAP_ZERO_MEMORY 0x00000008
#define STATUS_NO_MEMORY ((NTSTATUS)0xC0000017L)
#define MEM_DECOMMIT 0x4000
void *memset(void *, int, unsigned int);
#pragma intrinsic(memset)

#define FIELD_OFFSET(type, field) ((long)(long *)&(((type *)0)->field))
#define CONTAINING_RECORD(address, type, field) ((type *)((PCHAR)(address) - (ULONG_PTR)(&((type *)0)->field)))

#define IsListEmpty(ListHead) ((ListHead)->Flink == (ListHead))

/* An empty list leads to itself. (Both links in one statement: that gives the order of the two stores.) */
#define InitializeListHead(ListHead) ((ListHead)->Flink = (ListHead)->Blink = (ListHead))

/* Puts an entry at the end of a list. */
#define InsertTailList(ListHead, Entry) {     PLIST_ENTRY _EX_Blink;     PLIST_ENTRY _EX_ListHead;     _EX_ListHead = (ListHead);     _EX_Blink = _EX_ListHead->Blink;     (Entry)->Flink = _EX_ListHead;     (Entry)->Blink = _EX_Blink;     _EX_Blink->Flink = (Entry);     _EX_ListHead->Blink = (Entry); }

/* For each of the lists with blocks of one size a bit says whether there is anything in it. */
#define SET_FREELIST_BIT(H, FB) \
{ \
    ULONG _Index_; \
    ULONG _Bit_; \
    _Index_ = (FB)->Size >> 3; \
    _Bit_ = (1 << ((FB)->Size & 7)); \
    (H)->u.FreeListsInUseBytes[_Index_] |= _Bit_; \
}

#define CLEAR_FREELIST_BIT(H, FB) \
{ \
    ULONG _Index_; \
    ULONG _Bit_; \
    _Index_ = (FB)->Size >> 3; \
    _Bit_ = (1 << ((FB)->Size & 7)); \
    (H)->u.FreeListsInUseBytes[_Index_] ^= _Bit_; \
}

#define RemoveEntryList(Entry) \
{ \
    PLIST_ENTRY _EX_Blink; \
    PLIST_ENTRY _EX_Flink; \
    _EX_Flink = (Entry)->Flink; \
    _EX_Blink = (Entry)->Blink; \
    _EX_Blink->Flink = _EX_Flink; \
    _EX_Flink->Blink = _EX_Blink; \
}

/* Puts a free block into its list. SIZE counts units of 16 bytes: up to 127 each size has a list of its own, all larger ones share list 0, the smallest in front. */
#define RtlpInsertFreeBlockDirect(H, FB, SIZE) \
{ \
    PLIST_ENTRY _HEAD, _NEXT; \
    PHEAP_FREE_ENTRY _FB1; \
    (FB)->Flags &= ~(HEAP_ENTRY_FILL_PATTERN | HEAP_ENTRY_EXTRA_PRESENT | HEAP_ENTRY_BUSY); \
    if ((SIZE) < HEAP_MAXIMUM_FREELISTS) { \
        _HEAD = &(H)->FreeLists[(SIZE)]; \
        if (IsListEmpty(_HEAD)) { \
            SET_FREELIST_BIT(H, FB); \
        } \
    } else { \
        _HEAD = &(H)->FreeLists[0]; \
        _NEXT = _HEAD->Flink; \
        while (_HEAD != _NEXT) { \
            _FB1 = CONTAINING_RECORD(_NEXT, HEAP_FREE_ENTRY, FreeList); \
            if ((SIZE) <= _FB1->Size) { \
                break; \
            } else { \
                _NEXT = _NEXT->Flink; \
            } \
        } \
        _HEAD = _NEXT; \
    } \
    InsertTailList(_HEAD, &(FB)->FreeList); \
}

/* The same, as two macros for the two kinds of lists; of the block's flags only "the last one" stays. */
#define RtlpFastInsertFreeBlockDirect(H, FB, SIZE) \
{ \
    if ((SIZE) < HEAP_MAXIMUM_FREELISTS) { \
        RtlpFastInsertDedicatedFreeBlockDirect(H, FB, SIZE); \
    } else { \
        RtlpFastInsertNonDedicatedFreeBlockDirect(H, FB, SIZE); \
    } \
}

#define RtlpFastInsertDedicatedFreeBlockDirect(H, FB, SIZE) \
{ \
    PLIST_ENTRY _HEAD; \
    (FB)->Flags &= HEAP_ENTRY_LAST_ENTRY; \
    _HEAD = &(H)->FreeLists[(SIZE)]; \
    if (IsListEmpty(_HEAD)) { \
        SET_FREELIST_BIT(H, FB); \
    } \
    InsertTailList(_HEAD, &(FB)->FreeList); \
}

#define RtlpFastInsertNonDedicatedFreeBlockDirect(H, FB, SIZE) \
{ \
    PLIST_ENTRY _HEAD, _NEXT; \
    PHEAP_FREE_ENTRY _FB1; \
    (FB)->Flags &= (HEAP_ENTRY_LAST_ENTRY); \
    _HEAD = &(H)->FreeLists[0]; \
    _NEXT = _HEAD->Flink; \
    while (_HEAD != _NEXT) { \
        _FB1 = CONTAINING_RECORD(_NEXT, HEAP_FREE_ENTRY, FreeList); \
        if ((SIZE) <= _FB1->Size) { \
            break; \
        } else { \
            _NEXT = _NEXT->Flink; \
        } \
    } \
    InsertTailList(_NEXT, &(FB)->FreeList); \
}

/* Takes a free block out of its list. */
#define RtlpFastRemoveFreeBlock(H, FB) \
{ \
    PLIST_ENTRY _EX_Blink; \
    PLIST_ENTRY _EX_Flink; \
    _EX_Flink = (FB)->FreeList.Flink; \
    _EX_Blink = (FB)->FreeList.Blink; \
    _EX_Blink->Flink = _EX_Flink; \
    _EX_Flink->Blink = _EX_Blink; \
    if ((_EX_Flink == _EX_Blink) && \
        ((FB)->Size < HEAP_MAXIMUM_FREELISTS)) { \
        CLEAR_FREELIST_BIT(H, FB); \
    } \
}

#define RtlpFastRemoveDedicatedFreeBlock(H, FB) \
{ \
    PLIST_ENTRY _EX_Blink; \
    PLIST_ENTRY _EX_Flink; \
    _EX_Flink = (FB)->FreeList.Flink; \
    _EX_Blink = (FB)->FreeList.Blink; \
    _EX_Blink->Flink = _EX_Flink; \
    _EX_Flink->Blink = _EX_Blink; \
    if (_EX_Flink == _EX_Blink) { \
        CLEAR_FREELIST_BIT(H, FB); \
    } \
}

#define RtlpFastRemoveNonDedicatedFreeBlock(H, FB) \
{ \
    RemoveEntryList(&(FB)->FreeList); \
}

/* The same, and if the block was filled with a pattern when it became free, a look whether anybody wrote into it. What the library would do about that is not in this program: the
   comparison is made and nothing follows. */
#define RtlpRemoveFreeBlock(H, FB) \
{ \
    RtlpFastRemoveFreeBlock(H, FB) \
    if ((FB)->Flags & HEAP_ENTRY_FILL_PATTERN) { \
        SIZE_T cb, cbEqual; \
        cb = ((FB)->Size << HEAP_GRANULARITY_SHIFT) - sizeof(*(FB)); \
        if ((FB)->Flags & HEAP_ENTRY_EXTRA_PRESENT && \
            cb > sizeof(HEAP_FREE_ENTRY_EXTRA)) { \
            cb -= sizeof(HEAP_FREE_ENTRY_EXTRA); \
        } \
        cbEqual = RtlCompareMemoryUlong((PCHAR)((FB) + 1), cb, FREE_HEAP_FILL); \
    } \
}
#define PAGE_SIZE 0x1000
#define MEM_COMMIT 0x1000
#define MEM_RESERVE 0x2000
#define MEM_RELEASE 0x8000
#define MEM_FREE 0x10000

#define HEAP_NO_SERIALIZE 0x00000001
#define HEAP_GENERATE_EXCEPTIONS 0x00000004
#define HEAP_REALLOC_IN_PLACE_ONLY 0x00000010
#define HEAP_TAIL_CHECKING_ENABLED 0x00000020
#define HEAP_FREE_CHECKING_ENABLED 0x00000040
#define HEAP_DISABLE_COALESCE_ON_FREE 0x00000080
#define HEAP_CREATE_ALIGN_16 0x00010000
#define HEAP_VALIDATE_ALL_ENABLED 0x20000000
#define HEAP_VALIDATE_PARAMETERS_ENABLED 0x40000000
#define HEAP_LOCK_USER_ALLOCATED 0x80000000
#define HEAP_SEGMENT_USER_ALLOCATED 1
#define HEAP_GRANULARITY 16
#define FLG_HEAP_ENABLE_TAGGING 0x00000800
#define FLG_HEAP_DISABLE_COALESCING 0x00200000
#define EXCEPTION_EXECUTE_HANDLER 1

typedef struct _RTL_HEAP_PARAMETERS {
    ULONG Length;
    ULONG SegmentReserve;
    ULONG SegmentCommit;
    ULONG DeCommitFreeBlockThreshold;
    ULONG DeCommitTotalFreeThreshold;
    ULONG MaximumAllocationSize;
    ULONG VirtualMemoryThreshold;
    ULONG InitialCommit;
    ULONG InitialReserve;
    PRTL_HEAP_COMMIT_ROUTINE CommitRoutine;
    ULONG Reserved[2];
} RTL_HEAP_PARAMETERS, *PRTL_HEAP_PARAMETERS;

typedef struct _RTL_CRITICAL_SECTION {
    ULONG RawEvent[4];
    LONG LockCount;
    LONG RecursionCount;
    PVOID OwningThread;
} RTL_CRITICAL_SECTION, *PRTL_CRITICAL_SECTION;

NTKERNELAPI NTSTATUS NTAPI NtQueryVirtualMemory(PVOID BaseAddress, PMEMORY_BASIC_INFORMATION Information);
NTKERNELAPI void NTAPI RtlInitializeCriticalSection(PVOID CriticalSection);
NTKERNELAPI void NTAPI RtlEnterCriticalSection(PVOID CriticalSection);
NTKERNELAPI void NTAPI RtlLeaveCriticalSection(PVOID CriticalSection);
#define STATUS_SUCCESS ((NTSTATUS)0x00000000L)
void *__cdecl memmove(void *, const void *, unsigned int);
unsigned long __cdecl _exception_code(void);
#define GetExceptionCode _exception_code

/* What a heap gets if its maker does not say otherwise, in bytes */
ULONG MmHeapSegmentReserve = 0x100000;
ULONG MmHeapSegmentCommit = 0x2000;
ULONG MmHeapDeCommitTotalFreeThreshold = 0x10000;
ULONG MmHeapDeCommitFreeBlockThreshold = 0x1000;
ULONG NtGlobalFlag;                     /* 0xfb9350. In the kernel of Windows it switches the tests of the heap on; here it stays 0 */
#define PAGE_READWRITE 4
/* Numbers of the heap. The names are ours */
#define UCR_SEGMENT_SIZE 0x10000                /* of HEAP_UCR_SEGMENT */
#define HEAP_SIGNATURE 0xEEFFEEFF
#define HEAP_SEGMENT_SIGNATURE 0xFFEEFFEE
#define HEAP_LARGEST_THRESHOLD 0xFF000          /* the most that VirtualMemoryThreshold can be, in bytes: the size of a block in units must fit into 16 bits */
#define HEAP_DEFAULT_MAXIMUM_ALLOCATION 0x7FFDEFFF
#define MEM_PAGES_AS_THEY_ARE 0x800000          /* for NtAllocateVirtualMemory: given exactly when the caller did not ask for zeros */

NTKERNELAPI VOID NTAPI RtlFillMemoryUlong(PVOID Destination, ULONG Length, ULONG Pattern);

// An empty note for a stretch of address space that has no memory yet. When there are none left, another page is cut into notes; for these the heap has pieces of 64 KB of their own.
PHEAP_UNCOMMMTTED_RANGE RtlpCreateUnCommittedRange(PHEAP_SEGMENT Segment)
{
    NTSTATUS Status;
    PVOID FirstEntry, LastEntry;
    PHEAP_UNCOMMMTTED_RANGE UnCommittedRange, *pp;
    ULONG ReserveSize, CommitSize;
    PHEAP_UCR_SEGMENT UCRSegment;
    PHEAP Heap = Segment->Heap;

    pp = &Heap->UnusedUnCommittedRanges;
    if (*pp == NULL) {
        UCRSegment = Heap->UCRSegments;
        if (UCRSegment == NULL || UCRSegment->CommittedSize == UCRSegment->ReservedSize) {
            ReserveSize = UCR_SEGMENT_SIZE;
            UCRSegment = NULL;
            Status = NtAllocateVirtualMemory((PVOID *)&UCRSegment, 0, &ReserveSize,
                                             MEM_RESERVE, PAGE_READWRITE);
            if (!NT_SUCCESS(Status)) {
                return NULL;
            }
            CommitSize = PAGE_SIZE;
            Status = NtAllocateVirtualMemory((PVOID *)&UCRSegment, 0, &CommitSize,
                                             MEM_COMMIT, PAGE_READWRITE);
            if (!NT_SUCCESS(Status)) {
                NtFreeVirtualMemory((PVOID *)&UCRSegment, &ReserveSize, MEM_RELEASE);
                return NULL;
            }
            UCRSegment->Next = Segment->Heap->UCRSegments;
            Segment->Heap->UCRSegments = UCRSegment;
            UCRSegment->ReservedSize = ReserveSize;
            UCRSegment->CommittedSize = CommitSize;
            FirstEntry = (PVOID)(UCRSegment + 1);
        } else {
            CommitSize = PAGE_SIZE;
            FirstEntry = (PVOID)((char *)UCRSegment + UCRSegment->CommittedSize);
            Status = NtAllocateVirtualMemory(&FirstEntry, 0, &CommitSize,
                                             MEM_COMMIT, PAGE_READWRITE);
            if (!NT_SUCCESS(Status)) {
                return NULL;
            }
            UCRSegment->CommittedSize += CommitSize;
        }
        LastEntry = (char *)UCRSegment + UCRSegment->CommittedSize;
        UnCommittedRange = (PHEAP_UNCOMMMTTED_RANGE)FirstEntry;
        pp = &Segment->Heap->UnusedUnCommittedRanges;
        while ((char *)UnCommittedRange < (char *)LastEntry) {
            *pp = UnCommittedRange;
            pp = &UnCommittedRange->Next;
            UnCommittedRange++;
        }
        *pp = NULL;
        pp = &Segment->Heap->UnusedUnCommittedRanges;
    }

    UnCommittedRange = *pp;
    *pp = UnCommittedRange->Next;
    return UnCommittedRange;
}

/* The note is not needed any more: back to the empty ones */
VOID RtlpDestroyUnCommittedRange(PHEAP_SEGMENT Segment, PHEAP_UNCOMMMTTED_RANGE UnCommittedRange)
{
    UnCommittedRange->Next = Segment->Heap->UnusedUnCommittedRanges;
    Segment->Heap->UnusedUnCommittedRanges = UnCommittedRange;
    UnCommittedRange->Address = 0;
    UnCommittedRange->Size = 0;
}

/* Notes that this stretch has no memory. If it touches one that is noted already, the two become one. If there is no memory for a new note, the stretch is
   forgotten, and lost for the heap */
VOID RtlpInsertUnCommittedPages(PHEAP_SEGMENT Segment, ULONG Address, ULONG Size)
{
    PHEAP_UNCOMMMTTED_RANGE UnCommittedRange, *pp;

    pp = &Segment->UnCommittedRanges;
    while ((UnCommittedRange = *pp) != NULL) {
        if (UnCommittedRange->Address > Address) {
            if (Address + Size == UnCommittedRange->Address) {
                UnCommittedRange->Address = Address;
                UnCommittedRange->Size += Size;
                if (UnCommittedRange->Size > Segment->LargestUnCommittedRange) {
                    Segment->LargestUnCommittedRange = UnCommittedRange->Size;
                }
                return;
            }
            break;
        }
        if (UnCommittedRange->Address + UnCommittedRange->Size == Address) {
            Address = UnCommittedRange->Address;
            Size += UnCommittedRange->Size;
            *pp = UnCommittedRange->Next;
            RtlpDestroyUnCommittedRange(Segment, UnCommittedRange);
            Segment->NumberOfUnCommittedRanges -= 1;
            if (Size > Segment->LargestUnCommittedRange) {
                Segment->LargestUnCommittedRange = Size;
            }
        } else {
            pp = &UnCommittedRange->Next;
        }
    }

    UnCommittedRange = RtlpCreateUnCommittedRange(Segment);
    if (UnCommittedRange == NULL) {
        return;
    }
    UnCommittedRange->Address = Address;
    UnCommittedRange->Size = Size;
    UnCommittedRange->Next = *pp;
    *pp = UnCommittedRange;
    Segment->NumberOfUnCommittedRanges += 1;
    if (Size >= Segment->LargestUnCommittedRange) {
        Segment->LargestUnCommittedRange = Size;
    }
}

// Gets memory from the system for the first stretch without any that is long enough (or for the one at AddressWanted) and makes one block of it, joined to the row of blocks in front.
PHEAP_FREE_ENTRY RtlpFindAndCommitPages(PHEAP Heap, PHEAP_SEGMENT Segment, PSIZE_T Size, PVOID AddressWanted)
{
    NTSTATUS Status;
    PHEAP_ENTRY FirstEntry, LastEntry, PreviousLastEntry;
    PHEAP_UNCOMMMTTED_RANGE PreviousUnCommittedRange, UnCommittedRange, *pp;
    ULONG_PTR Address;

    PreviousUnCommittedRange = NULL;
    pp = &Segment->UnCommittedRanges;

    while (UnCommittedRange = *pp) {
        if ((UnCommittedRange->Size >= *Size) &&
            (!ARGUMENT_PRESENT(AddressWanted) || (UnCommittedRange->Address == (ULONG_PTR)AddressWanted))) {
            Address = UnCommittedRange->Address;

            if (Heap->CommitRoutine != NULL) {
                Status = (Heap->CommitRoutine)(Heap, (PVOID *)&Address, Size);
            } else {
                Status = NtAllocateVirtualMemory((PVOID *)&Address, 0, Size, MEM_COMMIT, PAGE_READWRITE);
            }

            if (!NT_SUCCESS(Status)) {
                return NULL;
            }

            Segment->NumberOfUnCommittedPages -= (ULONG)(*Size / PAGE_SIZE);

            if (Segment->LargestUnCommittedRange == UnCommittedRange->Size) {
                Segment->LargestUnCommittedRange = 0;
            }

            FirstEntry = (PHEAP_ENTRY)Address;

            /* Look for the block that ends where the new memory begins: LastEntryInSegment if that is the one, else go through the blocks from the stretch
               in front (or from the first) up to the mark */
            if ((Segment->LastEntryInSegment->Flags & HEAP_ENTRY_LAST_ENTRY) &&
                (ULONG_PTR)(Segment->LastEntryInSegment + Segment->LastEntryInSegment->Size) == UnCommittedRange->Address) {
                LastEntry = Segment->LastEntryInSegment;
            } else {
                if (PreviousUnCommittedRange == NULL) {
                    LastEntry = Segment->FirstEntry;
                } else {
                    LastEntry = (PHEAP_ENTRY)(PreviousUnCommittedRange->Address +
                                              PreviousUnCommittedRange->Size);
                }

                while (!(LastEntry->Flags & HEAP_ENTRY_LAST_ENTRY)) {
                    PreviousLastEntry = LastEntry;
                    LastEntry += LastEntry->Size;

                    if (((PCHAR)LastEntry >= (PCHAR)Segment->LastValidEntry) || (LastEntry->Size == 0)) {
                        if (LastEntry == (PHEAP_ENTRY)Address) {
                            LastEntry = PreviousLastEntry;
                            break;
                        }

                        return NULL;
                    }
                }
            }

            LastEntry->Flags &= ~HEAP_ENTRY_LAST_ENTRY;

            UnCommittedRange->Address += *Size;
            UnCommittedRange->Size -= *Size;

            if (UnCommittedRange->Size == 0) {
                if (UnCommittedRange->Address == (ULONG_PTR)Segment->LastValidEntry) {
                    FirstEntry->Flags = HEAP_ENTRY_LAST_ENTRY;
                    Segment->LastEntryInSegment = FirstEntry;
                } else {
                    FirstEntry->Flags = 0;
                    Segment->LastEntryInSegment = Segment->FirstEntry;
                }

                *pp = UnCommittedRange->Next;
                RtlpDestroyUnCommittedRange(Segment, UnCommittedRange);
                Segment->NumberOfUnCommittedRanges -= 1;
            } else {
                FirstEntry->Flags = HEAP_ENTRY_LAST_ENTRY;
                Segment->LastEntryInSegment = FirstEntry;
            }

            FirstEntry->SegmentIndex = LastEntry->SegmentIndex;
            FirstEntry->Size = (USHORT)(*Size >> HEAP_GRANULARITY_SHIFT);
            FirstEntry->PreviousSize = LastEntry->Size;

            if (!(FirstEntry->Flags & HEAP_ENTRY_LAST_ENTRY)) {
                (FirstEntry + FirstEntry->Size)->PreviousSize = FirstEntry->Size;
            }

            /* the largest stretch was the one that has just been cut: find the largest anew */
            if (Segment->LargestUnCommittedRange == 0) {
                UnCommittedRange = Segment->UnCommittedRanges;

                while (UnCommittedRange != NULL) {
                    if (UnCommittedRange->Size >= Segment->LargestUnCommittedRange) {
                        Segment->LargestUnCommittedRange = UnCommittedRange->Size;
                    }

                    UnCommittedRange = UnCommittedRange->Next;
                }
            }

            return (PHEAP_FREE_ENTRY)FirstEntry;
        } else {
            PreviousUnCommittedRange = UnCommittedRange;
            pp = &UnCommittedRange->Next;
        }
    }

    return NULL;
}

// Makes one block of a free one and its free neighbours, as long as it does not get too large for the 16-bit size. *FreeSize: in and out, the size.
// RemoveFromFreeList: the block is in a list already and must be taken out first.
PHEAP_FREE_ENTRY RtlpCoalesceFreeBlocks(PHEAP Heap, PHEAP_FREE_ENTRY FreeBlock, PULONG FreeSize,
                                        BOOLEAN RemoveFromFreeList)
{
    PHEAP_FREE_ENTRY FreeBlock1, NextFreeBlock;

    /* the block in front (with PreviousSize 0 this is the block itself) */
    FreeBlock1 = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)FreeBlock - FreeBlock->PreviousSize);
    if (FreeBlock1 != FreeBlock && !(FreeBlock1->Flags & HEAP_ENTRY_BUSY) &&
        (*FreeSize + FreeBlock1->Size) <= HEAP_MAXIMUM_BLOCK_SIZE) {
        if (RemoveFromFreeList) {
            RtlpRemoveFreeBlock(Heap, FreeBlock);
            Heap->TotalFreeSize -= FreeBlock->Size;
            RemoveFromFreeList = FALSE;
        }
        RtlpRemoveFreeBlock(Heap, FreeBlock1);
        FreeBlock1->Flags = FreeBlock->Flags & HEAP_ENTRY_LAST_ENTRY;
        if (FreeBlock1->Flags & HEAP_ENTRY_LAST_ENTRY) {
            Heap->Segments[FreeBlock1->SegmentIndex]->LastEntryInSegment = (PHEAP_ENTRY)FreeBlock1;
        }
        *FreeSize += FreeBlock1->Size;
        Heap->TotalFreeSize -= FreeBlock1->Size;
        FreeBlock = FreeBlock1;
        FreeBlock->Size = (USHORT)*FreeSize;
        if (!(FreeBlock->Flags & HEAP_ENTRY_LAST_ENTRY)) {
            ((PHEAP_ENTRY)FreeBlock + *FreeSize)->PreviousSize = (USHORT)*FreeSize;
        }
    }

    /* the one behind */
    if (!(FreeBlock->Flags & HEAP_ENTRY_LAST_ENTRY)) {
        NextFreeBlock = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)FreeBlock + *FreeSize);
        if (!(NextFreeBlock->Flags & HEAP_ENTRY_BUSY) &&
            (*FreeSize + NextFreeBlock->Size) <= HEAP_MAXIMUM_BLOCK_SIZE) {
            if (RemoveFromFreeList) {
                RtlpRemoveFreeBlock(Heap, FreeBlock);
                Heap->TotalFreeSize -= FreeBlock->Size;
            }
            FreeBlock->Flags = NextFreeBlock->Flags & HEAP_ENTRY_LAST_ENTRY;
            if (FreeBlock->Flags & HEAP_ENTRY_LAST_ENTRY) {
                Heap->Segments[FreeBlock->SegmentIndex]->LastEntryInSegment = (PHEAP_ENTRY)FreeBlock;
            }
            RtlpRemoveFreeBlock(Heap, NextFreeBlock);
            *FreeSize += NextFreeBlock->Size;
            Heap->TotalFreeSize -= NextFreeBlock->Size;
            FreeBlock->Size = (USHORT)*FreeSize;
            if (!(FreeBlock->Flags & HEAP_ENTRY_LAST_ENTRY)) {
                ((PHEAP_ENTRY)FreeBlock + *FreeSize)->PreviousSize = (USHORT)*FreeSize;
            }
        }
    }
    return FreeBlock;
}

// Puts a free stretch of any size into the lists, cut into blocks that are not too large. If a single unit would be left over, the block in front of it
// is made smaller.
VOID RtlpInsertFreeBlock(PHEAP Heap, PHEAP_FREE_ENTRY FreeBlock, ULONG FreeSize)
{
    UCHAR SegmentIndex;
    UCHAR Flags;
    USHORT Size;
    PHEAP_SEGMENT Segment;
    PLIST_ENTRY FreeListHead, Next;
    USHORT PreviousSize;

    SegmentIndex = FreeBlock->SegmentIndex;
    PreviousSize = FreeBlock->PreviousSize;
    Segment = Heap->Segments[SegmentIndex];
    Flags = FreeBlock->Flags;
    Heap->TotalFreeSize += FreeSize;

    while (FreeSize != 0) {
        if (FreeSize > HEAP_MAXIMUM_BLOCK_SIZE) {
            Size = HEAP_MAXIMUM_BLOCK_SIZE;
            if (FreeSize == (ULONG)HEAP_MAXIMUM_BLOCK_SIZE + 1) {
                Size -= 16;
            }
            FreeBlock->Flags = 0;
        } else {
            Size = (USHORT)FreeSize;
            FreeBlock->Flags = Flags;
        }

        FreeBlock->Flags &= ~(HEAP_ENTRY_BUSY | HEAP_ENTRY_EXTRA_PRESENT | HEAP_ENTRY_FILL_PATTERN);
        FreeBlock->PreviousSize = PreviousSize;
        FreeBlock->SegmentIndex = SegmentIndex;
        FreeBlock->Size = Size;

        if (Size < HEAP_MAXIMUM_FREELISTS) {
            FreeListHead = &Heap->FreeLists[Size];
            if (FreeListHead->Flink == FreeListHead) {
                Heap->u.FreeListsInUseBytes[Size >> 3] |= (UCHAR)(1 << (Size & 7));
            }
        } else {
            FreeListHead = &Heap->FreeLists[0];
            Next = FreeListHead->Flink;
            while (FreeListHead != Next &&
                   Size > CONTAINING_RECORD(Next, HEAP_FREE_ENTRY, FreeList)->Size) {
                Next = Next->Flink;
            }
            FreeListHead = Next;
        }
        InsertTailList(FreeListHead, &FreeBlock->FreeList);

        PreviousSize = Size;
        FreeSize -= Size;
        FreeBlock = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)FreeBlock + Size);
        if ((PHEAP_ENTRY)FreeBlock >= Segment->LastValidEntry) {
            return;
        }
    }

    if (!(Flags & HEAP_ENTRY_LAST_ENTRY)) {
        FreeBlock->PreviousSize = PreviousSize;
    }
}

// Where a used block has its sixteen bytes more: at its end, a large one with pages of its own in front of it.
PVOID RtlpGetExtraStuffPointer(PHEAP_ENTRY BusyBlock)
{
    if (BusyBlock->Flags & HEAP_ENTRY_VIRTUAL_ALLOC) {
        return (char *)BusyBlock - (FIELD_OFFSET(HEAP_VIRTUAL_ALLOC_ENTRY, BusyBlock) - FIELD_OFFSET(HEAP_VIRTUAL_ALLOC_ENTRY, ExtraStuff));
    }
    return (char *)(BusyBlock + (BusyBlock->Size)) - sizeof(HEAP_ENTRY_EXTRA);
}

/* The size in use of a block that came straight from virtual memory. Its Size is not its size, but how much longer it is than what was asked for, in bytes */
static __forceinline ULONG RtlpGetSizeOfBigBlock(PHEAP_ENTRY BusyBlock)
{
    PHEAP_VIRTUAL_ALLOC_ENTRY VirtualAllocBlock;

    VirtualAllocBlock = CONTAINING_RECORD(BusyBlock, HEAP_VIRTUAL_ALLOC_ENTRY, BusyBlock);
    return VirtualAllocBlock->CommitSize - BusyBlock->Size;
}

// Makes a used block larger where it stands: with the free block behind it, or, if it is the last one, with new memory from the system. What is left over of that becomes a free block.
// Gives back FALSE if there is no room.
BOOLEAN RtlpGrowBlockInPlace(PHEAP Heap, ULONG Flags, PHEAP_ENTRY BusyBlock, ULONG Size,
                             ULONG AllocationIndex)
{
    ULONG FreeSize;
    ULONG OldSize;
    UCHAR EntryFlags, FreeFlags;
    PHEAP_FREE_ENTRY FreeBlock, SplitBlock, SplitBlock2;
    PHEAP_ENTRY_EXTRA OldExtraStuff, NewExtraStuff;

    if (AllocationIndex > Heap->VirtualMemoryThreshold) {
        return FALSE;
    }

    EntryFlags = BusyBlock->Flags;
    FreeBlock = (PHEAP_FREE_ENTRY)(BusyBlock + BusyBlock->Size);

    if (EntryFlags & HEAP_ENTRY_LAST_ENTRY) {
        FreeSize = (AllocationIndex - BusyBlock->Size) << HEAP_GRANULARITY_SHIFT;
        FreeSize = (FreeSize + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
        FreeBlock = RtlpFindAndCommitPages(Heap, Heap->Segments[BusyBlock->SegmentIndex], &FreeSize,
                                           (PHEAP_ENTRY)FreeBlock);
        if (FreeBlock == NULL) {
            return FALSE;
        }
        FreeSize = FreeSize >> HEAP_GRANULARITY_SHIFT;
        FreeBlock = RtlpCoalesceFreeBlocks(Heap, FreeBlock, &FreeSize, FALSE);
        FreeFlags = FreeBlock->Flags;
        /* Still too small: the new memory stays as a free block. A slip of the original: RtlpInsertFreeBlock has added its size to TotalFreeSize already, so
           it is counted twice, and the heap gives memory back to the system sooner than it was meant to */
        if ((FreeSize + BusyBlock->Size) < AllocationIndex) {
            RtlpInsertFreeBlock(Heap, FreeBlock, FreeSize);
            Heap->TotalFreeSize += FreeSize;
            return FALSE;
        }
        FreeSize += BusyBlock->Size;
    } else {
        FreeFlags = FreeBlock->Flags;
        if (FreeFlags & HEAP_ENTRY_BUSY) {
            return FALSE;
        }
        FreeSize = BusyBlock->Size + FreeBlock->Size;
        if (FreeSize < AllocationIndex) {
            return FALSE;
        }
        RtlpRemoveFreeBlock(Heap, FreeBlock);
        Heap->TotalFreeSize -= FreeBlock->Size;
    }

    OldSize = (BusyBlock->Size << HEAP_GRANULARITY_SHIFT) - BusyBlock->UnusedBytes;
    FreeSize -= AllocationIndex;
    if (FreeSize <= 2) {                        /* so little is not worth a block of its own */
        AllocationIndex += FreeSize;
        FreeSize = 0;
    }

    if (EntryFlags & HEAP_ENTRY_EXTRA_PRESENT) {
        OldExtraStuff = (PHEAP_ENTRY_EXTRA)(BusyBlock + BusyBlock->Size - 1);
        NewExtraStuff = (PHEAP_ENTRY_EXTRA)(BusyBlock + AllocationIndex - 1);
        *NewExtraStuff = *OldExtraStuff;
    }

    if (FreeSize == 0) {
        BusyBlock->Flags |= FreeFlags & HEAP_ENTRY_LAST_ENTRY;
        BusyBlock->Size = (USHORT)AllocationIndex;
        BusyBlock->UnusedBytes = (UCHAR)((AllocationIndex << HEAP_GRANULARITY_SHIFT) - Size);
        if (!(FreeFlags & HEAP_ENTRY_LAST_ENTRY)) {
            (BusyBlock + BusyBlock->Size)->PreviousSize = BusyBlock->Size;
        } else {
            PHEAP_SEGMENT Segment;

            Segment = Heap->Segments[BusyBlock->SegmentIndex];
            Segment->LastEntryInSegment = BusyBlock;
        }
    } else {
        BusyBlock->Size = (USHORT)AllocationIndex;
        BusyBlock->UnusedBytes = (UCHAR)((AllocationIndex << HEAP_GRANULARITY_SHIFT) - Size);
        SplitBlock = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)BusyBlock + AllocationIndex);
        SplitBlock->PreviousSize = (USHORT)AllocationIndex;
        SplitBlock->SegmentIndex = BusyBlock->SegmentIndex;
        if (FreeFlags & HEAP_ENTRY_LAST_ENTRY) {
            PHEAP_SEGMENT Segment;

            Segment = Heap->Segments[SplitBlock->SegmentIndex];
            Segment->LastEntryInSegment = (PHEAP_ENTRY)SplitBlock;
            SplitBlock->Flags = FreeFlags;
            SplitBlock->Size = (USHORT)FreeSize;
            RtlpInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
            Heap->TotalFreeSize += FreeSize;
        } else {
            SplitBlock2 = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)SplitBlock + FreeSize);
            if (SplitBlock2->Flags & HEAP_ENTRY_BUSY) {
                SplitBlock->Flags = FreeFlags & (~HEAP_ENTRY_LAST_ENTRY);
                SplitBlock->Size = (USHORT)FreeSize;
                ((PHEAP_ENTRY)SplitBlock + FreeSize)->PreviousSize = (USHORT)FreeSize;
                RtlpInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
                Heap->TotalFreeSize += FreeSize;
            } else {
                FreeFlags = SplitBlock2->Flags;
                RtlpRemoveFreeBlock(Heap, SplitBlock2);
                Heap->TotalFreeSize -= SplitBlock2->Size;
                FreeSize += SplitBlock2->Size;
                SplitBlock->Flags = FreeFlags;
                if (FreeSize <= HEAP_MAXIMUM_BLOCK_SIZE) {
                    SplitBlock->Size = (USHORT)FreeSize;
                    if (!(FreeFlags & HEAP_ENTRY_LAST_ENTRY)) {
                        ((PHEAP_ENTRY)SplitBlock + FreeSize)->PreviousSize = (USHORT)FreeSize;
                    } else {
                        PHEAP_SEGMENT Segment;

                        Segment = Heap->Segments[SplitBlock->SegmentIndex];
                        Segment->LastEntryInSegment = (PHEAP_ENTRY)SplitBlock;
                    }
                    RtlpInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
                    Heap->TotalFreeSize += FreeSize;
                } else {
                    RtlpInsertFreeBlock(Heap, SplitBlock, FreeSize);
                }
            }
        }
    }

    if (Flags & HEAP_ZERO_MEMORY) {
        if (Size > OldSize) {
            memset((PCHAR)(BusyBlock + 1) + OldSize, 0, Size - OldSize);
        }
    }

    BusyBlock->Flags &= ~HEAP_ENTRY_SETTABLE_FLAGS;
    BusyBlock->Flags |= ((Flags & HEAP_SETTABLE_USER_FLAGS) >> 4);      /* the same three bits, four places lower in a block */
    return TRUE;
}

// How many bytes were asked for when the block was given out; -1 if it is not in use.
ULONG RtlSizeHeap(PVOID HeapHandle, ULONG Flags, PVOID BaseAddress)
{
    PHEAP_ENTRY BusyBlock = (PHEAP_ENTRY)BaseAddress - 1;

    if (!(BusyBlock->Flags & HEAP_ENTRY_BUSY)) {
        return (ULONG)-1;
    }
    if (BusyBlock->Flags & HEAP_ENTRY_VIRTUAL_ALLOC) {
        return RtlpGetSizeOfBigBlock(BusyBlock);
    }
    return (BusyBlock->Size << HEAP_GRANULARITY_SHIFT) - BusyBlock->UnusedBytes;
}

// Makes one of the heap's pieces of address space ready: its head, one free block over all that has memory, and a note for the rest.
// That Flags and SegmentIndex are set first is for the compiler and our guess: it decides which registers are left for the other values.
BOOLEAN RtlpInitializeHeapSegment(PHEAP Heap, PHEAP_SEGMENT Segment, UCHAR SegmentIndex,
                                  ULONG Flags, PVOID BaseAddress, PVOID UnCommittedAddress,
                                  PVOID CommitLimitAddress)
{
    NTSTATUS Status;
    PHEAP_ENTRY FirstEntry;
    USHORT Size;
    ULONG NumberOfPages;
    ULONG CommitSize;
    USHORT PreviousSize;
    ULONG NumberOfUnCommittedPages;

    NumberOfPages = ((PCHAR)CommitLimitAddress - (PCHAR)BaseAddress) / PAGE_SIZE;
    FirstEntry = (PHEAP_ENTRY)(((ULONG)Segment + sizeof(HEAP_SEGMENT) + 15) & ~15);

    if ((PVOID)Heap == BaseAddress) {
        PreviousSize = Heap->Entry.Size;
    } else {
        PreviousSize = 0;
    }
    Size = (USHORT)(((PCHAR)FirstEntry - (PCHAR)Segment) >> HEAP_GRANULARITY_SHIFT);

    /* there must be memory at least for the head of the first block */
    if ((PCHAR)(FirstEntry + 1) >= (PCHAR)UnCommittedAddress) {
        if ((PCHAR)(FirstEntry + 1) >= (PCHAR)CommitLimitAddress) {
            return FALSE;
        }
        CommitSize = (PCHAR)(FirstEntry + 1) - (PCHAR)UnCommittedAddress;
        Status = NtAllocateVirtualMemory(&UnCommittedAddress, 0, &CommitSize,
                                         MEM_COMMIT, PAGE_READWRITE);
        if (!NT_SUCCESS(Status)) {
            return FALSE;
        }
        UnCommittedAddress = (PVOID)((PCHAR)UnCommittedAddress + CommitSize);
    }

    NumberOfUnCommittedPages = ((PCHAR)CommitLimitAddress - (PCHAR)UnCommittedAddress) / PAGE_SIZE;

    Segment->Entry.Flags = HEAP_ENTRY_BUSY;
    Segment->Entry.SegmentIndex = SegmentIndex;
    Segment->Entry.PreviousSize = PreviousSize;
    Segment->Entry.Size = Size;
    Segment->Flags = Flags;
    Segment->Heap = Heap;
    Segment->BaseAddress = BaseAddress;
    Segment->LastValidEntry = (PHEAP_ENTRY)((PCHAR)BaseAddress + (NumberOfPages * PAGE_SIZE));
    Segment->Signature = HEAP_SEGMENT_SIGNATURE;
    Segment->FirstEntry = FirstEntry;
    Segment->NumberOfPages = NumberOfPages;
    Segment->NumberOfUnCommittedPages = NumberOfUnCommittedPages;
    if (NumberOfUnCommittedPages) {
        RtlpInsertUnCommittedPages(Segment, (ULONG)UnCommittedAddress, NumberOfUnCommittedPages * PAGE_SIZE);
    }

    Heap->Segments[SegmentIndex] = Segment;
    PreviousSize = Segment->Entry.Size;
    FirstEntry->Flags = HEAP_ENTRY_LAST_ENTRY;
    Segment->LastEntryInSegment = FirstEntry;
    FirstEntry->PreviousSize = PreviousSize;
    FirstEntry->SegmentIndex = SegmentIndex;
    RtlpInsertFreeBlock(Heap, (PHEAP_FREE_ENTRY)FirstEntry,
                        ((PCHAR)UnCommittedAddress - (PCHAR)FirstEntry) >> HEAP_GRANULARITY_SHIFT);
    return TRUE;
}

// The lists have nothing large enough: gets more memory, first in the pieces that the heap has, then as a new piece. If the system does not have that much, half of it is asked for, and
// so on down to what is needed. Gives back the new free block, or NULL.
PHEAP_FREE_ENTRY RtlpExtendHeap(PHEAP Heap, ULONG AllocationSize)
{
    NTSTATUS Status;
    PHEAP_SEGMENT Segment;
    PHEAP_FREE_ENTRY FreeBlock;
    UCHAR SegmentIndex, EmptySegmentIndex;
    ULONG NumberOfPages;
    ULONG CommitSize;
    ULONG ReserveSize;
    ULONG FreeSize;

    NumberOfPages = ((AllocationSize + PAGE_SIZE - 1) / PAGE_SIZE);
    FreeSize = NumberOfPages * PAGE_SIZE;

    EmptySegmentIndex = HEAP_MAXIMUM_SEGMENTS;
    for (SegmentIndex = 0; SegmentIndex < HEAP_MAXIMUM_SEGMENTS; SegmentIndex++) {
        Segment = Heap->Segments[SegmentIndex];
        if (Segment) {
            if (NumberOfPages <= Segment->NumberOfUnCommittedPages &&
                FreeSize <= Segment->LargestUnCommittedRange) {
                FreeBlock = RtlpFindAndCommitPages(Heap, Segment, &FreeSize, NULL);
                if (FreeBlock != NULL) {
                    FreeSize = FreeSize >> HEAP_GRANULARITY_SHIFT;
                    FreeBlock = RtlpCoalesceFreeBlocks(Heap, FreeBlock, &FreeSize, FALSE);
                    RtlpInsertFreeBlock(Heap, FreeBlock, FreeSize);
                    return FreeBlock;
                }
            }
        } else if (EmptySegmentIndex == HEAP_MAXIMUM_SEGMENTS) {
            EmptySegmentIndex = SegmentIndex;
        }
    }

    if (EmptySegmentIndex != HEAP_MAXIMUM_SEGMENTS && (Heap->Flags & HEAP_GROWABLE)) {
        Segment = NULL;
        if ((AllocationSize + PAGE_SIZE) > Heap->SegmentReserve) {
            ReserveSize = (AllocationSize + PAGE_SIZE);
        } else {
            ReserveSize = Heap->SegmentReserve;
        }

        Status = NtAllocateVirtualMemory((PVOID *)&Segment, 0, &ReserveSize,
                                         MEM_RESERVE, PAGE_READWRITE);
        while (!NT_SUCCESS(Status) && ReserveSize != (AllocationSize + PAGE_SIZE)) {
            ReserveSize = ReserveSize >> 1;
            if (ReserveSize < (AllocationSize + PAGE_SIZE)) {
                ReserveSize = (AllocationSize + PAGE_SIZE);
            }
            Status = NtAllocateVirtualMemory((PVOID *)&Segment, 0, &ReserveSize,
                                             MEM_RESERVE, PAGE_READWRITE);
        }

        if (NT_SUCCESS(Status)) {
            Heap->SegmentReserve += ReserveSize;            /* the next segment will be larger by this one's size */
            if ((AllocationSize + PAGE_SIZE) > Heap->SegmentCommit) {
                CommitSize = (AllocationSize + PAGE_SIZE);
            } else {
                CommitSize = Heap->SegmentCommit;
            }
            Status = NtAllocateVirtualMemory((PVOID *)&Segment, 0, &CommitSize,
                                             MEM_COMMIT, PAGE_READWRITE);
            if (NT_SUCCESS(Status)) {
                if (!RtlpInitializeHeapSegment(Heap, Segment, EmptySegmentIndex, 0, Segment,
                                               (PCHAR)Segment + CommitSize,
                                               (PCHAR)Segment + ReserveSize)) {
                    Status = STATUS_NO_MEMORY;
                }
            }
            if (NT_SUCCESS(Status)) {
                return (PHEAP_FREE_ENTRY)Segment->FirstEntry;
            }
            NtFreeVirtualMemory((PVOID *)&Segment, &ReserveSize, MEM_RELEASE);
        }
    }
    return NULL;
}

// Gives the memory of a large free block back to the system, that is all whole pages in it. What stands in front of the first page and behind the last one stays as free blocks.
// Two things are for the compiler and our guess: that Size is set beside the macro and not in it, and that the way without a note has a call and a return of its own, though it does
// the same as the end of the function. Both decide the registers.
VOID RtlpDeCommitFreeBlock(PHEAP Heap, PHEAP_FREE_ENTRY FreeBlock, ULONG FreeSize)
{
    NTSTATUS Status;
    ULONG DeCommitAddress, DeCommitSize;
    USHORT LeadingFreeSize, TrailingFreeSize;
    PHEAP_SEGMENT Segment;
    PHEAP_FREE_ENTRY LeadingFreeBlock, TrailingFreeBlock;
    PHEAP_ENTRY LeadingBusyBlock, TrailingBusyBlock;
    PHEAP_UNCOMMMTTED_RANGE UnCommittedRange;

    if (Heap->CommitRoutine != NULL) {          /* the memory came from the heap's owner, not from the system */
        RtlpInsertFreeBlock(Heap, FreeBlock, FreeSize);
        return;
    }

    Segment = Heap->Segments[FreeBlock->SegmentIndex];

    /* The first whole page. What is in front of it must be a block of at least two units, or nothing */
    LeadingBusyBlock = NULL;
    LeadingFreeBlock = FreeBlock;
    DeCommitAddress = ((ULONG)LeadingFreeBlock + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
    LeadingFreeSize = (USHORT)(((PHEAP_ENTRY)DeCommitAddress - (PHEAP_ENTRY)LeadingFreeBlock));
    if (LeadingFreeSize == 1) {
        DeCommitAddress += PAGE_SIZE;
        LeadingFreeSize += (USHORT)(PAGE_SIZE >> HEAP_GRANULARITY_SHIFT);
    } else if (LeadingFreeBlock->PreviousSize != 0) {
        if (DeCommitAddress == (ULONG)LeadingFreeBlock) {
            LeadingBusyBlock = (PHEAP_ENTRY)LeadingFreeBlock - LeadingFreeBlock->PreviousSize;
        }
    }

    /* the same at the end; DeCommitSize is the address of the end first, and the size only further down */
    TrailingBusyBlock = NULL;
    TrailingFreeBlock = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)FreeBlock + FreeSize);
    DeCommitSize = (ULONG)TrailingFreeBlock & ~(PAGE_SIZE - 1);
    TrailingFreeSize = (USHORT)(((PHEAP_ENTRY)TrailingFreeBlock - (PHEAP_ENTRY)DeCommitSize));
    if (TrailingFreeSize == 1) {
        DeCommitSize -= PAGE_SIZE;
        TrailingFreeSize += (USHORT)(PAGE_SIZE >> HEAP_GRANULARITY_SHIFT);
    } else if (TrailingFreeSize == 0 && !(FreeBlock->Flags & HEAP_ENTRY_LAST_ENTRY)) {
        TrailingBusyBlock = (PHEAP_ENTRY)TrailingFreeBlock;
    }

    TrailingFreeBlock = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)TrailingFreeBlock - TrailingFreeSize);

    if (DeCommitSize > DeCommitAddress) {
        DeCommitSize -= DeCommitAddress;
    } else {
        DeCommitSize = 0;
    }

    /* A note is taken before the memory goes and given back after it: so there is one for RtlpInsertUnCommittedPages, which cannot say that it failed */
    if (DeCommitSize != 0) {
        UnCommittedRange = RtlpCreateUnCommittedRange(Segment);
        if (UnCommittedRange == NULL) {
            RtlpInsertFreeBlock(Heap, FreeBlock, FreeSize);
            return;
        }
        Status = NtFreeVirtualMemory((PVOID *)&DeCommitAddress, &DeCommitSize, MEM_DECOMMIT);
        RtlpDestroyUnCommittedRange(Segment, UnCommittedRange);
        if (NT_SUCCESS(Status)) {
            RtlpInsertUnCommittedPages(Segment, DeCommitAddress, DeCommitSize);
            Segment->NumberOfUnCommittedPages += DeCommitSize / PAGE_SIZE;

            if (LeadingFreeSize != 0) {
                FreeBlock->Flags = HEAP_ENTRY_LAST_ENTRY;
                FreeBlock->Size = LeadingFreeSize;
                Heap->TotalFreeSize += LeadingFreeSize;
                Segment->LastEntryInSegment = (PHEAP_ENTRY)FreeBlock;
                RtlpInsertFreeBlockDirect(Heap, FreeBlock, LeadingFreeSize);
            } else if (LeadingBusyBlock != NULL) {
                LeadingBusyBlock->Flags |= HEAP_ENTRY_LAST_ENTRY;
                Segment->LastEntryInSegment = LeadingBusyBlock;
            } else {
                if ((ULONG)Segment->LastEntryInSegment >= DeCommitAddress &&
                    (ULONG)Segment->LastEntryInSegment < DeCommitAddress + DeCommitSize) {
                    Segment->LastEntryInSegment = Segment->FirstEntry;
                }
            }

            if (TrailingFreeSize != 0) {
                TrailingFreeBlock->PreviousSize = 0;
                TrailingFreeBlock->SegmentIndex = Segment->Entry.SegmentIndex;
                TrailingFreeBlock->Flags = 0;
                TrailingFreeBlock->Size = TrailingFreeSize;
                ((PHEAP_ENTRY)TrailingFreeBlock + TrailingFreeSize)->PreviousSize = TrailingFreeSize;
                RtlpInsertFreeBlockDirect(Heap, TrailingFreeBlock, TrailingFreeSize);
                Heap->TotalFreeSize += TrailingFreeSize;
            } else if (TrailingBusyBlock != NULL) {
                TrailingBusyBlock->PreviousSize = 0;
            }
            return;
        }
    }

    RtlpInsertFreeBlock(Heap, FreeBlock, FreeSize);
}

// Makes a heap, in memory of the caller's (HeapBase) or in new memory: the head, eight notes for stretches without memory, the empty lists, the lock, and the first piece.
// Parameters is read inside a __try, so a bad address gives NULL and not the end of the program.
PVOID NTAPI RtlCreateHeap(ULONG Flags, PVOID HeapBase, SIZE_T ReserveSize, SIZE_T CommitSize,
                          PVOID Lock, PRTL_HEAP_PARAMETERS Parameters)
{
    MEMORY_BASIC_INFORMATION MemoryInformation;
    ULONG SegmentFlags;
    PHEAP Heap = NULL;
    PVOID CommittedBase;
    ULONG SizeOfHeapHeader;
    RTL_HEAP_PARAMETERS TempParameters;
    PVOID UnCommittedBase;
    NTSTATUS Status;
    PHEAP_UNCOMMMTTED_RANGE UnCommittedRange, *pp;
    PLIST_ENTRY FreeListHead;
    PVOID NextHeapHeaderAddress;
    ULONG InitialCountOfUnusedUnCommittedRanges;
    ULONG n;

    Status = 0;
    memset(&TempParameters, 0, sizeof(TempParameters));
    if (ARGUMENT_PRESENT(Parameters)) {
        __try {
            if (Parameters->Length == sizeof(RTL_HEAP_PARAMETERS)) {
                memmove(&TempParameters, Parameters, sizeof(RTL_HEAP_PARAMETERS));
            }
        } __except (EXCEPTION_EXECUTE_HANDLER) {
            Status = GetExceptionCode();
        }
        if (!NT_SUCCESS(Status)) {
            return NULL;
        }
    }

    if (NtGlobalFlag & FLG_HEAP_DISABLE_COALESCING) {
        Flags |= HEAP_DISABLE_COALESCE_ON_FREE;
    }

    if (TempParameters.SegmentReserve == 0) {
        TempParameters.SegmentReserve = MmHeapSegmentReserve;
    }
    if (TempParameters.SegmentCommit == 0) {
        TempParameters.SegmentCommit = MmHeapSegmentCommit;
    }
    if (TempParameters.DeCommitFreeBlockThreshold == 0) {
        TempParameters.DeCommitFreeBlockThreshold = MmHeapDeCommitFreeBlockThreshold;
    }
    if (TempParameters.DeCommitTotalFreeThreshold == 0) {
        TempParameters.DeCommitTotalFreeThreshold = MmHeapDeCommitTotalFreeThreshold;
    }
    if (TempParameters.MaximumAllocationSize == 0) {
        TempParameters.MaximumAllocationSize = HEAP_DEFAULT_MAXIMUM_ALLOCATION;
    }
    if (TempParameters.VirtualMemoryThreshold == 0 ||
        TempParameters.VirtualMemoryThreshold > HEAP_LARGEST_THRESHOLD) {
        TempParameters.VirtualMemoryThreshold = HEAP_LARGEST_THRESHOLD;
    }

    if (CommitSize == 0) {
        CommitSize = PAGE_SIZE;
        if (ReserveSize == 0) {
            ReserveSize = 64 * PAGE_SIZE;
        } else {
            ReserveSize = (ReserveSize + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
        }
    } else {
        CommitSize = (CommitSize + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
        if (ReserveSize == 0) {
            ReserveSize = (CommitSize + 0xFFFF) & 0xFFFF0000;
        } else {
            ReserveSize = (ReserveSize + PAGE_SIZE - 1) & ~(PAGE_SIZE - 1);
        }
    }

    SizeOfHeapHeader = sizeof(HEAP);
    if (!(Flags & HEAP_NO_SERIALIZE)) {
        if (Lock != NULL) {
            Flags |= HEAP_LOCK_USER_ALLOCATED;
        } else {
            SizeOfHeapHeader += sizeof(RTL_CRITICAL_SECTION);
            Lock = (PVOID)-1;
        }
    } else if (Lock != NULL) {
        return NULL;
    }

    /* The caller's memory: either he gives more himself when asked (CommitRoutine), or the system is asked how much of it there is */
    if (HeapBase != NULL) {
        if (TempParameters.CommitRoutine != NULL) {
            if (TempParameters.InitialCommit == 0 || TempParameters.InitialReserve == 0 ||
                TempParameters.InitialCommit > TempParameters.InitialReserve ||
                (Flags & HEAP_GROWABLE)) {
                return NULL;
            }
            CommittedBase = HeapBase;
            UnCommittedBase = (PCHAR)CommittedBase + TempParameters.InitialCommit;
            ReserveSize = TempParameters.InitialReserve;
            memset(CommittedBase, 0, PAGE_SIZE);
        } else {
            Status = NtQueryVirtualMemory(HeapBase, &MemoryInformation);
            if (!NT_SUCCESS(Status)) {
                return NULL;
            }
            if (MemoryInformation.BaseAddress != HeapBase) {
                return NULL;
            }
            if (MemoryInformation.State == MEM_FREE) {
                return NULL;
            }
            CommittedBase = MemoryInformation.BaseAddress;
            if (MemoryInformation.State == MEM_COMMIT) {
                memset(CommittedBase, 0, PAGE_SIZE);
                CommitSize = MemoryInformation.RegionSize;
                UnCommittedBase = (PCHAR)CommittedBase + CommitSize;
                Status = NtQueryVirtualMemory(UnCommittedBase, &MemoryInformation);
                ReserveSize = CommitSize;
                if (NT_SUCCESS(Status) && MemoryInformation.State == MEM_RESERVE) {
                    ReserveSize += MemoryInformation.RegionSize;
                }
            } else {
                CommitSize = PAGE_SIZE;
                UnCommittedBase = CommittedBase;
            }
        }
        SegmentFlags = HEAP_SEGMENT_USER_ALLOCATED;
        Heap = (PHEAP)HeapBase;
    } else {
        if (TempParameters.CommitRoutine != NULL) {
            return NULL;
        }
        Status = NtAllocateVirtualMemory((PVOID *)&Heap, 0, &ReserveSize, MEM_RESERVE, PAGE_READWRITE);
        if (!NT_SUCCESS(Status)) {
            return NULL;
        }
        SegmentFlags = 0;
        if (CommitSize == 0) {
            CommitSize = PAGE_SIZE;
        }
        UnCommittedBase = Heap;
        CommittedBase = UnCommittedBase;
    }

    if (CommittedBase == UnCommittedBase) {
        Status = NtAllocateVirtualMemory(&CommittedBase, 0, &CommitSize, MEM_COMMIT, PAGE_READWRITE);
        if (!NT_SUCCESS(Status)) {
            if (HeapBase == NULL) {
                NtFreeVirtualMemory((PVOID *)&Heap, &ReserveSize, MEM_RELEASE);
            }
            return NULL;
        }
        UnCommittedBase = (PVOID)((PCHAR)UnCommittedBase + CommitSize);
    }

    /* Behind the HEAP come, in this order: eight empty notes, the counters for tags if NtGlobalFlag asks for them, the lock */
    NextHeapHeaderAddress = Heap + 1;
    UnCommittedRange = (PHEAP_UNCOMMMTTED_RANGE)ROUND_UP_TO_POWER2(NextHeapHeaderAddress, sizeof(QUAD));
    InitialCountOfUnusedUnCommittedRanges = 8;
    SizeOfHeapHeader += InitialCountOfUnusedUnCommittedRanges * sizeof(*UnCommittedRange);
    pp = &Heap->UnusedUnCommittedRanges;
    while (InitialCountOfUnusedUnCommittedRanges--) {
        *pp = UnCommittedRange;
        pp = &UnCommittedRange->Next;
        UnCommittedRange += 1;
    }
    NextHeapHeaderAddress = UnCommittedRange;
    *pp = NULL;

    if (NtGlobalFlag & FLG_HEAP_ENABLE_TAGGING) {
        Heap->PseudoTagEntries = (PHEAP_PSEUDO_TAG_ENTRY)ROUND_UP_TO_POWER2(NextHeapHeaderAddress, sizeof(QUAD));
        SizeOfHeapHeader += HEAP_NUMBER_OF_PSEUDO_TAG * sizeof(HEAP_PSEUDO_TAG_ENTRY);
        NextHeapHeaderAddress = (PHEAP_PSEUDO_TAG_ENTRY)Heap->PseudoTagEntries + HEAP_NUMBER_OF_PSEUDO_TAG;
    }

    SizeOfHeapHeader = (ULONG)ROUND_UP_TO_POWER2(SizeOfHeapHeader, HEAP_GRANULARITY);
    Heap->Entry.Size = (USHORT)(SizeOfHeapHeader >> HEAP_GRANULARITY_SHIFT);
    Heap->Entry.Flags = HEAP_ENTRY_BUSY;
    Heap->Signature = HEAP_SIGNATURE;
    Heap->Flags = Flags;
    Heap->ForceFlags = Flags & (HEAP_NO_SERIALIZE | HEAP_GENERATE_EXCEPTIONS | HEAP_ZERO_MEMORY |
                                HEAP_REALLOC_IN_PLACE_ONLY | HEAP_VALIDATE_PARAMETERS_ENABLED |
                                HEAP_VALIDATE_ALL_ENABLED | HEAP_TAIL_CHECKING_ENABLED |
                                HEAP_FREE_CHECKING_ENABLED | HEAP_CREATE_ALIGN_16);
    Heap->FreeListsInUseTerminate = 0xFFFF;
    Heap->HeaderValidateLength = (USHORT)((PCHAR)NextHeapHeaderAddress - (PCHAR)Heap);
    Heap->HeaderValidateCopy = NULL;

    FreeListHead = &Heap->FreeLists[0];
    n = HEAP_MAXIMUM_FREELISTS;
    while (n--) {
        InitializeListHead(FreeListHead);
        FreeListHead++;
    }

    InitializeListHead(&Heap->VirtualAllocdBlocks);

    if (Lock == (PVOID)-1) {                    /* the heap's own lock, see above */
        Lock = NextHeapHeaderAddress;
        RtlInitializeCriticalSection(Lock);
    }
    Heap->LockVariable = Lock;

    if (!RtlpInitializeHeapSegment(Heap, (PHEAP_SEGMENT)((PCHAR)Heap + SizeOfHeapHeader), 0,
                                   SegmentFlags, CommittedBase, UnCommittedBase,
                                   (PCHAR)CommittedBase + ReserveSize)) {
        return NULL;
    }

    Heap->ProcessHeapsListIndex = 0;
    Heap->SegmentReserve = TempParameters.SegmentReserve;
    Heap->SegmentCommit = TempParameters.SegmentCommit;
    Heap->DeCommitFreeBlockThreshold = TempParameters.DeCommitFreeBlockThreshold >> HEAP_GRANULARITY_SHIFT;
    Heap->DeCommitTotalFreeThreshold = TempParameters.DeCommitTotalFreeThreshold >> HEAP_GRANULARITY_SHIFT;
    Heap->MaximumAllocationSize = TempParameters.MaximumAllocationSize;
    Heap->VirtualMemoryThreshold =
        (TempParameters.VirtualMemoryThreshold + HEAP_GRANULARITY - 1) >> HEAP_GRANULARITY_SHIFT;
    Heap->CommitRoutine = TempParameters.CommitRoutine;
    if (Flags & HEAP_CREATE_ALIGN_16) {
        Heap->AlignRound = 15 + sizeof(HEAP_ENTRY);
        Heap->AlignMask = (ULONG)~15;
    } else {
        Heap->AlignRound = HEAP_GRANULARITY - 1 + sizeof(HEAP_ENTRY);
        Heap->AlignMask = (ULONG)~(HEAP_GRANULARITY - 1);
    }
    return (PVOID)Heap;
}

typedef struct _EXCEPTION_RECORD {
    ULONG ExceptionCode;
    ULONG ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    ULONG NumberParameters;
    ULONG ExceptionInformation[15];
} EXCEPTION_RECORD;

signed char __fastcall RtlFindFirstSetRightMember(ULONG Set);
NTKERNELAPI VOID NTAPI RtlRaiseException(EXCEPTION_RECORD *ExceptionRecord);
#define STATUS_BUFFER_TOO_SMALL ((NTSTATUS)0xC0000023L)

// RtlAllocateHeap, below: gives out a block. Looked for in this order: a free block of the very size, the next larger one of the lists with one size, list 0; then the heap gets more memory.
// What is too large for the heap gets pages of its own. A block that is too large is cut, and the rest is free again.
// For the compiler and our guess: every place that puts a rest into a list does it with a macro of its own, each with its own variable for the head of the list, and a large block is written through
// VirtualAllocBlock alone. Otherwise the variables lie elsewhere on the stack and the registers are others.
/* Every block that is given out or taken back is told to the debugger, if one is there. (New since the reference's version; the names are ours.) */
#define DMTELL_ALLOCATE 10
#define DMTELL_FREE 11
typedef struct _DM_ALLOCATION { PVOID Address; SIZE_T Size; ULONG Reserved; } DM_ALLOCATION;

static __forceinline void RtlpTellAllocation(ULONG Code, PVOID Address, SIZE_T Size)
{
    DM_ALLOCATION Told;

    Told.Address = Address;
    Told.Size = Size;
    Told.Reserved = 0;
    DmTell(Code, &Told);
}

PVOID NTAPI RtlAllocateHeap(PVOID HeapHandle, ULONG Flags, ULONG Size)
{
    PHEAP Heap = (PHEAP)HeapHandle;
    PULONG FreeListsInUse;
    ULONG FreeListsInUseUlong;
    ULONG AllocationSize;
    ULONG AllocationIndex;
    ULONG InUseIndex;
    ULONG FreeSize;
    PLIST_ENTRY FreeListHead, Next;
    PHEAP_ENTRY BusyBlock;
    PHEAP_FREE_ENTRY FreeBlock, SplitBlock, SplitBlock2;
    EXCEPTION_RECORD ExceptionRecord;
    PVOID ReturnValue;
    NTSTATUS Status;
    BOOLEAN LockAcquired = FALSE;
    UCHAR FreeFlags;

    Flags |= Heap->ForceFlags;

    AllocationSize = ((Size ? Size : 1) + sizeof(HEAP_ENTRY) + HEAP_GRANULARITY - 1) & ~(HEAP_GRANULARITY - 1);
    AllocationIndex = AllocationSize >> HEAP_GRANULARITY_SHIFT;

    __try {
        if (!(Flags & HEAP_NO_SERIALIZE)) {
            RtlEnterCriticalSection(Heap->LockVariable);
            LockAcquired = TRUE;
        }

        if (AllocationIndex < HEAP_MAXIMUM_FREELISTS) {
            FreeListHead = &Heap->FreeLists[AllocationIndex];
            if (FreeListHead->Flink != FreeListHead) {
                FreeBlock = CONTAINING_RECORD(FreeListHead->Blink, HEAP_FREE_ENTRY, FreeList);
                FreeFlags = FreeBlock->Flags;
                RtlpFastRemoveDedicatedFreeBlock(Heap, FreeBlock);
                Heap->TotalFreeSize -= AllocationIndex;
                BusyBlock = (PHEAP_ENTRY)FreeBlock;
                BusyBlock->Flags = HEAP_ENTRY_BUSY | (FreeFlags & HEAP_ENTRY_LAST_ENTRY);
                BusyBlock->UnusedBytes = (UCHAR)(AllocationSize - Size);
                BusyBlock->SmallTagIndex = 0;
                goto HaveBlock;
            }

            /* The bits of the lists, 32 at a time, without those of smaller sizes. The first bit that is set is the list with the next larger size */
            InUseIndex = AllocationIndex >> 5;
            FreeListsInUse = &Heap->u.FreeListsInUseUlong[InUseIndex];
            FreeListsInUseUlong = *FreeListsInUse++ & ~((1 << (AllocationIndex & 0x1F)) - 1);

            switch (InUseIndex) {
            case 0:
                if (FreeListsInUseUlong) {
                    FreeListHead = &Heap->FreeLists[0];
                    break;
                }
                FreeListsInUseUlong = *FreeListsInUse++;
            case 1:
                if (FreeListsInUseUlong) {
                    FreeListHead = &Heap->FreeLists[32];
                    break;
                }
                FreeListsInUseUlong = *FreeListsInUse++;
            case 2:
                if (FreeListsInUseUlong) {
                    FreeListHead = &Heap->FreeLists[64];
                    break;
                }
                FreeListsInUseUlong = *FreeListsInUse++;
            case 3:
                if (FreeListsInUseUlong) {
                    FreeListHead = &Heap->FreeLists[96];
                    break;
                }
            default:
                goto LookInNonDedicatedList;
            }

            FreeListHead += RtlFindFirstSetRightMember(FreeListsInUseUlong);
            FreeBlock = CONTAINING_RECORD(FreeListHead->Blink, HEAP_FREE_ENTRY, FreeList);
            RtlpFastRemoveDedicatedFreeBlock(Heap, FreeBlock);
            goto SplitFreeBlock;
        } else if (AllocationIndex <= Heap->VirtualMemoryThreshold) {
LookInNonDedicatedList:
            FreeListHead = &Heap->FreeLists[0];
            /* the largest is at the end; only if that is large enough go through the list */
            Next = FreeListHead->Blink;
            if (FreeListHead != Next) {
                FreeBlock = CONTAINING_RECORD(Next, HEAP_FREE_ENTRY, FreeList);
                if (FreeBlock->Size >= AllocationIndex) {
                    Next = FreeListHead->Flink;
                    while (FreeListHead != Next) {
                        FreeBlock = CONTAINING_RECORD(Next, HEAP_FREE_ENTRY, FreeList);
                        if (FreeBlock->Size >= AllocationIndex) {
                            RtlpFastRemoveNonDedicatedFreeBlock(Heap, FreeBlock);
                            goto SplitFreeBlock;
                        }
                        Next = Next->Flink;
                    }
                }
            }

            FreeBlock = RtlpExtendHeap(Heap, AllocationSize);
            if (FreeBlock != NULL) {
                RtlpFastRemoveNonDedicatedFreeBlock(Heap, FreeBlock);

SplitFreeBlock:
                FreeFlags = FreeBlock->Flags;
                Heap->TotalFreeSize -= FreeBlock->Size;
                BusyBlock = (PHEAP_ENTRY)FreeBlock;
                BusyBlock->Flags = HEAP_ENTRY_BUSY;
                FreeSize = BusyBlock->Size - AllocationIndex;
                BusyBlock->Size = (USHORT)AllocationIndex;
                BusyBlock->UnusedBytes = (UCHAR)(AllocationSize - Size);
                BusyBlock->SmallTagIndex = 0;

                if (FreeSize != 0) {
                    if (FreeSize == 1) {        /* a free block needs two units: the one goes with the block */
                        BusyBlock->Size += 1;
                        BusyBlock->UnusedBytes += sizeof(HEAP_ENTRY);
                    } else {
                        SplitBlock = (PHEAP_FREE_ENTRY)(BusyBlock + AllocationIndex);
                        SplitBlock->Flags = FreeFlags;
                        SplitBlock->PreviousSize = (USHORT)AllocationIndex;
                        SplitBlock->SegmentIndex = BusyBlock->SegmentIndex;
                        SplitBlock->Size = (USHORT)FreeSize;

                        if (FreeFlags & HEAP_ENTRY_LAST_ENTRY) {
                            RtlpFastInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
                            Heap->TotalFreeSize += FreeSize;
                        } else {
                            SplitBlock2 = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)SplitBlock + FreeSize);
                            if (SplitBlock2->Flags & HEAP_ENTRY_BUSY) {
                                SplitBlock2->PreviousSize = (USHORT)FreeSize;
                                RtlpFastInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
                                Heap->TotalFreeSize += FreeSize;
                            } else {
                                SplitBlock->Flags = SplitBlock2->Flags;
                                RtlpFastRemoveFreeBlock(Heap, SplitBlock2);
                                Heap->TotalFreeSize -= SplitBlock2->Size;
                                FreeSize += SplitBlock2->Size;
                                if (FreeSize <= HEAP_MAXIMUM_BLOCK_SIZE) {
                                    SplitBlock->Size = (USHORT)FreeSize;
                                    if (!(SplitBlock->Flags & HEAP_ENTRY_LAST_ENTRY)) {
                                        ((PHEAP_FREE_ENTRY)((PHEAP_ENTRY)SplitBlock + FreeSize))->PreviousSize = (USHORT)FreeSize;
                                    }
                                    RtlpFastInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
                                    Heap->TotalFreeSize += FreeSize;
                                } else {
                                    RtlpInsertFreeBlock(Heap, SplitBlock, FreeSize);
                                }
                            }
                        }

                        FreeFlags = 0;
                        if (SplitBlock->Flags & HEAP_ENTRY_LAST_ENTRY) {
                            PHEAP_SEGMENT Segment = Heap->Segments[SplitBlock->SegmentIndex];
                            Segment->LastEntryInSegment = (PHEAP_ENTRY)SplitBlock;
                        }
                    }
                }

                if (FreeFlags & HEAP_ENTRY_LAST_ENTRY) {
                    BusyBlock->Flags |= HEAP_ENTRY_LAST_ENTRY;
                }

HaveBlock:
                ReturnValue = BusyBlock + 1;
                if (LockAcquired) {
                    RtlLeaveCriticalSection(Heap->LockVariable);
                    LockAcquired = FALSE;
                }
                if (Flags & HEAP_ZERO_MEMORY) {
                    memset(ReturnValue, 0, Size);
                }
            } else {
                Status = STATUS_NO_MEMORY;
                goto Failed;
            }
        } else if (Heap->Flags & HEAP_GROWABLE) {
            PHEAP_VIRTUAL_ALLOC_ENTRY VirtualAllocBlock = NULL;

            AllocationSize += FIELD_OFFSET(HEAP_VIRTUAL_ALLOC_ENTRY, BusyBlock);
            Status = NtAllocateVirtualMemory((PVOID *)&VirtualAllocBlock, 0, &AllocationSize,
                                             MEM_COMMIT | (~(Flags << 20) & MEM_PAGES_AS_THEY_ARE), PAGE_READWRITE);      /* HEAP_ZERO_MEMORY << 20 is the same bit */
            if (!NT_SUCCESS(Status)) {
                goto Failed;
            }
            memset(VirtualAllocBlock, 0, sizeof(HEAP_VIRTUAL_ALLOC_ENTRY));
            VirtualAllocBlock->BusyBlock.Size = (USHORT)(AllocationSize - Size);
            VirtualAllocBlock->BusyBlock.Flags = HEAP_ENTRY_VIRTUAL_ALLOC | HEAP_ENTRY_EXTRA_PRESENT | HEAP_ENTRY_BUSY;
            VirtualAllocBlock->CommitSize = AllocationSize;
            VirtualAllocBlock->ReserveSize = AllocationSize;
            InsertTailList(&Heap->VirtualAllocdBlocks, &VirtualAllocBlock->Entry);
            ReturnValue = (PVOID)(VirtualAllocBlock + 1);
        } else {
            Status = STATUS_BUFFER_TOO_SMALL;
Failed:
            if (Flags & HEAP_GENERATE_EXCEPTIONS) {
                ExceptionRecord.ExceptionCode = STATUS_NO_MEMORY;
                ExceptionRecord.ExceptionRecord = NULL;
                ExceptionRecord.NumberParameters = 1;
                ExceptionRecord.ExceptionFlags = 0;
                ExceptionRecord.ExceptionInformation[0] = AllocationSize;
                RtlRaiseException(&ExceptionRecord);
            }
            ReturnValue = NULL;
        }
    } __finally {
        if (LockAcquired) {
            RtlLeaveCriticalSection(Heap->LockVariable);
        }
    }

    if (ReturnValue) {
        RtlpTellAllocation(DMTELL_ALLOCATE, ReturnValue, Size);
    }
    return ReturnValue;
}

#define HEAP_TAG_SHIFT 18
#define HEAP_MAXIMUM_TAG 0x0FFF
#define HEAP_TAG_MASK (HEAP_MAXIMUM_TAG << HEAP_TAG_SHIFT)
#define HEAP_SETTABLE_USER_VALUE 0x00000100
#define HEAP_PSEUDO_TAG_FLAG 0x8000
#define HEAP_NEED_EXTRA_FLAGS 0x3C000100
#define EXCEPTION_CONTINUE_SEARCH 0

// Takes a block back. It is joined with its free neighbours and goes into a list; if that makes much free memory, the pages go back to the system. A block with pages of its own goes there at once.
BOOLEAN NTAPI RtlFreeHeap(PVOID HeapHandle, ULONG Flags, PVOID BaseAddress)
{
    NTSTATUS Status;
    PHEAP Heap = (PHEAP)HeapHandle;
    PHEAP_ENTRY BusyBlock;
    SIZE_T FreeSize;
    BOOLEAN LockAcquired = FALSE;
    BOOLEAN ReturnValue = TRUE;

    if (BaseAddress == NULL) {
        return TRUE;
    }

    RtlpTellAllocation(DMTELL_FREE, BaseAddress, 0);

    Flags |= Heap->ForceFlags;

    BusyBlock = (PHEAP_ENTRY)BaseAddress - 1;

    __try {
        if (!(Flags & HEAP_NO_SERIALIZE)) {
            RtlEnterCriticalSection(Heap->LockVariable);
            LockAcquired = TRUE;
        }

        if (!(BusyBlock->Flags & HEAP_ENTRY_VIRTUAL_ALLOC)) {
            FreeSize = BusyBlock->Size;

            BusyBlock = (PHEAP_ENTRY)RtlpCoalesceFreeBlocks(Heap, (PHEAP_FREE_ENTRY)BusyBlock, &FreeSize, FALSE);

            if (FreeSize < HEAP_MAXIMUM_FREELISTS) {
                RtlpFastInsertDedicatedFreeBlockDirect(Heap, (PHEAP_FREE_ENTRY)BusyBlock, (USHORT)FreeSize);
                Heap->TotalFreeSize += FreeSize;
            } else if ((FreeSize < Heap->DeCommitFreeBlockThreshold) ||
                       ((Heap->TotalFreeSize + FreeSize) < Heap->DeCommitTotalFreeThreshold)) {
                if (FreeSize <= (ULONG)HEAP_MAXIMUM_BLOCK_SIZE) {
                    RtlpFastInsertNonDedicatedFreeBlockDirect(Heap, (PHEAP_FREE_ENTRY)BusyBlock, (USHORT)FreeSize);
                    Heap->TotalFreeSize += FreeSize;
                } else {
                    RtlpInsertFreeBlock(Heap, (PHEAP_FREE_ENTRY)BusyBlock, FreeSize);
                }
            } else {
                RtlpDeCommitFreeBlock(Heap, (PHEAP_FREE_ENTRY)BusyBlock, FreeSize);
            }
        } else {
            PHEAP_VIRTUAL_ALLOC_ENTRY VirtualAllocBlock;

            VirtualAllocBlock = CONTAINING_RECORD(BusyBlock, HEAP_VIRTUAL_ALLOC_ENTRY, BusyBlock);
            RemoveEntryList(&VirtualAllocBlock->Entry);

            if (LockAcquired) {
                RtlLeaveCriticalSection(Heap->LockVariable);
                LockAcquired = FALSE;
            }

            FreeSize = 0;
            Status = NtFreeVirtualMemory((PVOID *)&VirtualAllocBlock, &FreeSize, MEM_RELEASE);

            if (!NT_SUCCESS(Status)) {
                ReturnValue = FALSE;
            }
        }
    } __finally {
        if (LockAcquired) {
            RtlLeaveCriticalSection(Heap->LockVariable);
        }
    }

    return ReturnValue;
}

// Makes a block larger or smaller. Smaller: its end becomes free, or its pages go back to the system. Larger: where it stands if there is room, else a new block, a copy, and the old one is freed.
// No memory gives NULL, or an exception if the caller chose HEAP_GENERATE_EXCEPTIONS. An address that is no block in use comes back as it is.
PVOID NTAPI RtlReAllocateHeap(PVOID HeapHandle, ULONG Flags, PVOID BaseAddress, SIZE_T Size)
{
    PHEAP Heap = (PHEAP)HeapHandle;
    SIZE_T AllocationSize;
    PHEAP_ENTRY BusyBlock, NewBusyBlock;
    PHEAP_ENTRY_EXTRA OldExtraStuff, NewExtraStuff;
    SIZE_T FreeSize;
    BOOLEAN LockAcquired = FALSE;
    PVOID NewBaseAddress;
    PHEAP_FREE_ENTRY SplitBlock, SplitBlock2;
    SIZE_T OldSize;
    SIZE_T AllocationIndex;
    SIZE_T OldAllocationIndex;
    UCHAR FreeFlags;
    NTSTATUS Status;
    PVOID DeCommitAddress;
    SIZE_T DeCommitSize;
    EXCEPTION_RECORD ExceptionRecord;
    PVOID OldBaseAddress;                /* our name */

    if (BaseAddress == NULL) {
        return NULL;
    }

    OldBaseAddress = BaseAddress;

    Flags |= Heap->ForceFlags;

    if (Size > 0x7FFFFFFF) {                    /* negative as a signed number */
        return NULL;
    }

    AllocationSize = ((Size ? Size : 1) + Heap->AlignRound) & Heap->AlignMask;

    if ((Flags & HEAP_NEED_EXTRA_FLAGS) ||
        (Heap->PseudoTagEntries != NULL) ||
        ((((PHEAP_ENTRY)BaseAddress) - 1)->Flags & HEAP_ENTRY_EXTRA_PRESENT)) {
        AllocationSize += sizeof(HEAP_ENTRY_EXTRA);
    }

    __try {
        if (!(Flags & HEAP_NO_SERIALIZE)) {
            RtlEnterCriticalSection(Heap->LockVariable);
            LockAcquired = TRUE;
            Flags ^= HEAP_NO_SERIALIZE;         /* the functions called below need not take the lock again */
        }

        __try {
            BusyBlock = (PHEAP_ENTRY)BaseAddress - 1;

            if (!(BusyBlock->Flags & HEAP_ENTRY_BUSY)) {
                __leave;
            } else if (BusyBlock->Flags & HEAP_ENTRY_VIRTUAL_ALLOC) {
                OldSize = RtlpGetSizeOfBigBlock(BusyBlock);
                OldAllocationIndex = (OldSize + BusyBlock->Size) >> HEAP_GRANULARITY_SHIFT;
                AllocationSize += FIELD_OFFSET(HEAP_VIRTUAL_ALLOC_ENTRY, BusyBlock);
                AllocationSize = ROUND_UP_TO_POWER2(AllocationSize, PAGE_SIZE);
            } else {
                OldAllocationIndex = BusyBlock->Size;
                OldSize = (OldAllocationIndex << HEAP_GRANULARITY_SHIFT) - BusyBlock->UnusedBytes;
            }

            AllocationIndex = AllocationSize >> HEAP_GRANULARITY_SHIFT;

            if (AllocationIndex <= OldAllocationIndex) {
                if (AllocationIndex + 1 == OldAllocationIndex) {
                    AllocationIndex += 1;
                    AllocationSize += sizeof(HEAP_ENTRY);
                }

                if (BusyBlock->Flags & HEAP_ENTRY_VIRTUAL_ALLOC) {
                    BusyBlock->Size = (USHORT)(AllocationSize - Size);
                } else if (BusyBlock->Flags & HEAP_ENTRY_EXTRA_PRESENT) {
                    OldExtraStuff = (PHEAP_ENTRY_EXTRA)(BusyBlock + BusyBlock->Size - 1);
                    NewExtraStuff = (PHEAP_ENTRY_EXTRA)(BusyBlock + AllocationIndex - 1);
                    *NewExtraStuff = *OldExtraStuff;
                    BusyBlock->UnusedBytes = (UCHAR)(AllocationSize - Size);
                } else {
                    BusyBlock->UnusedBytes = (UCHAR)(AllocationSize - Size);
                }

                if (Size > OldSize) {
                    if (Flags & HEAP_ZERO_MEMORY) {
                        memset((PCHAR)BaseAddress + OldSize, 0, Size - OldSize);
                    }
                }

                if (AllocationIndex != OldAllocationIndex) {
                    FreeFlags = BusyBlock->Flags & ~HEAP_ENTRY_BUSY;

                    if (FreeFlags & HEAP_ENTRY_VIRTUAL_ALLOC) {
                        PHEAP_VIRTUAL_ALLOC_ENTRY VirtualAllocBlock;

                        VirtualAllocBlock = CONTAINING_RECORD(BusyBlock, HEAP_VIRTUAL_ALLOC_ENTRY, BusyBlock);
                        DeCommitAddress = (PCHAR)VirtualAllocBlock + AllocationSize;
                        DeCommitSize = (OldAllocationIndex << HEAP_GRANULARITY_SHIFT) - AllocationSize;
                        Status = NtFreeVirtualMemory((PVOID *)&DeCommitAddress, &DeCommitSize, MEM_RELEASE);
                        if (NT_SUCCESS(Status)) {
                            VirtualAllocBlock->CommitSize -= DeCommitSize;
                        }
                    } else {
                        /* the end becomes a free block, together with a free one behind it */
                        SplitBlock = (PHEAP_FREE_ENTRY)(BusyBlock + AllocationIndex);
                        SplitBlock->Flags = FreeFlags;
                        SplitBlock->PreviousSize = (USHORT)AllocationIndex;
                        SplitBlock->SegmentIndex = BusyBlock->SegmentIndex;
                        FreeSize = BusyBlock->Size - AllocationIndex;
                        BusyBlock->Size = (USHORT)AllocationIndex;
                        BusyBlock->Flags &= ~HEAP_ENTRY_LAST_ENTRY;

                        if (FreeFlags & HEAP_ENTRY_LAST_ENTRY) {
                            PHEAP_SEGMENT Segment;

                            Segment = Heap->Segments[SplitBlock->SegmentIndex];
                            Segment->LastEntryInSegment = (PHEAP_ENTRY)SplitBlock;
                            SplitBlock->Size = (USHORT)FreeSize;
                            RtlpInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
                            Heap->TotalFreeSize += FreeSize;
                        } else {
                            SplitBlock2 = (PHEAP_FREE_ENTRY)((PHEAP_ENTRY)SplitBlock + FreeSize);

                            if (SplitBlock2->Flags & HEAP_ENTRY_BUSY) {
                                SplitBlock->Size = (USHORT)FreeSize;
                                ((PHEAP_FREE_ENTRY)((PHEAP_ENTRY)SplitBlock + FreeSize))->PreviousSize = (USHORT)FreeSize;
                                RtlpInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
                                Heap->TotalFreeSize += FreeSize;
                            } else {
                                SplitBlock->Flags = SplitBlock2->Flags;
                                RtlpRemoveFreeBlock(Heap, SplitBlock2);
                                Heap->TotalFreeSize -= SplitBlock2->Size;
                                FreeSize += SplitBlock2->Size;

                                if (FreeSize <= HEAP_MAXIMUM_BLOCK_SIZE) {
                                    SplitBlock->Size = (USHORT)FreeSize;

                                    if (!(SplitBlock->Flags & HEAP_ENTRY_LAST_ENTRY)) {
                                        ((PHEAP_FREE_ENTRY)((PHEAP_ENTRY)SplitBlock + FreeSize))->PreviousSize = (USHORT)FreeSize;
                                    } else {
                                        PHEAP_SEGMENT Segment;

                                        Segment = Heap->Segments[SplitBlock->SegmentIndex];
                                        Segment->LastEntryInSegment = (PHEAP_ENTRY)SplitBlock;
                                    }

                                    RtlpInsertFreeBlockDirect(Heap, SplitBlock, (USHORT)FreeSize);
                                    Heap->TotalFreeSize += FreeSize;
                                } else {
                                    RtlpInsertFreeBlock(Heap, SplitBlock, FreeSize);
                                }
                            }
                        }
                    }
                }
            } else {
                if ((BusyBlock->Flags & HEAP_ENTRY_VIRTUAL_ALLOC) ||
                    !RtlpGrowBlockInPlace(Heap, Flags, BusyBlock, Size, AllocationIndex)) {
                    if (Flags & HEAP_REALLOC_IN_PLACE_ONLY) {
                        BaseAddress = NULL;
                    } else {
                        /* A new block, and the content goes over. The old one's three bits and its tag are put into Flags as well, but RtlAllocateHeap does
                           nothing with them here */
                        Flags &= ~HEAP_TAG_MASK;

                        if (BusyBlock->Flags & HEAP_ENTRY_EXTRA_PRESENT) {
                            Flags &= ~HEAP_SETTABLE_USER_FLAGS;
                            Flags |= HEAP_SETTABLE_USER_VALUE |
                                     ((BusyBlock->Flags & HEAP_ENTRY_SETTABLE_FLAGS) << 4);
                            OldExtraStuff = RtlpGetExtraStuffPointer(BusyBlock);

                            __try {
                                if ((OldExtraStuff->TagIndex != 0) &&
                                    !(OldExtraStuff->TagIndex & HEAP_PSEUDO_TAG_FLAG)) {
                                    Flags |= OldExtraStuff->TagIndex << HEAP_TAG_SHIFT;
                                }
                            } __except (EXCEPTION_EXECUTE_HANDLER) {
                                BusyBlock->Flags &= ~HEAP_ENTRY_EXTRA_PRESENT;
                            }
                        } else if (BusyBlock->SmallTagIndex != 0) {
                            Flags |= BusyBlock->SmallTagIndex << HEAP_TAG_SHIFT;
                        }

                        NewBaseAddress = RtlAllocateHeap(HeapHandle, Flags & ~HEAP_ZERO_MEMORY, Size);

                        if (NewBaseAddress != NULL) {
                            NewBusyBlock = (PHEAP_ENTRY)NewBaseAddress - 1;

                            if (NewBusyBlock->Flags & HEAP_ENTRY_EXTRA_PRESENT) {
                                NewExtraStuff = RtlpGetExtraStuffPointer(NewBusyBlock);

                                if (BusyBlock->Flags & HEAP_ENTRY_EXTRA_PRESENT) {
                                    OldExtraStuff = RtlpGetExtraStuffPointer(BusyBlock);
                                    NewExtraStuff->Settable = OldExtraStuff->Settable;
                                } else {
                                    memset(NewExtraStuff, 0, sizeof(*NewExtraStuff));
                                }
                            }

                            memmove(NewBaseAddress, BaseAddress, Size < OldSize ? Size : OldSize);

                            if (Size > OldSize && (Flags & HEAP_ZERO_MEMORY)) {
                                memset((PCHAR)NewBaseAddress + OldSize, 0, Size - OldSize);
                            }

                            RtlFreeHeap(HeapHandle, Flags, BaseAddress);
                        }

                        BaseAddress = NewBaseAddress;
                    }
                }
            }

            if ((BaseAddress == NULL) && (Flags & HEAP_GENERATE_EXCEPTIONS)) {
                ExceptionRecord.ExceptionCode = STATUS_NO_MEMORY;
                ExceptionRecord.ExceptionRecord = (EXCEPTION_RECORD *)NULL;
                ExceptionRecord.NumberParameters = 1;
                ExceptionRecord.ExceptionFlags = 0;
                ExceptionRecord.ExceptionInformation[0] = AllocationSize;
                RtlRaiseException(&ExceptionRecord);
            }
        } __except (GetExceptionCode() == STATUS_NO_MEMORY ? EXCEPTION_CONTINUE_SEARCH :
                                                             EXCEPTION_EXECUTE_HANDLER) {
            BaseAddress = NULL;
        }
    } __finally {
        if (LockAcquired) {
            RtlLeaveCriticalSection(Heap->LockVariable);
        }
    }

    if (OldBaseAddress == BaseAddress) {              /* the size was changed in place; otherwise the two functions above have told it */
        RtlpTellAllocation(DMTELL_FREE, BaseAddress, 0);
        RtlpTellAllocation(DMTELL_ALLOCATE, BaseAddress, Size);
    }
    return BaseAddress;
}
