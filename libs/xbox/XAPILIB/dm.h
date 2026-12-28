/* the debugger's data, which hang on the processor block (fs:[20h]). Where these names come from was not written down: in part perhaps from the reference (libs/README.md) */
typedef struct _DM_DATA { char before[0x14]; ULONG (NTAPI *TellRoutine)(ULONG, PVOID); } DM_DATA, *PDMINIT;
typedef struct _KPRCB { char before[0x250]; PVOID DebugMonitorData; } KPRCB, *PKPRCB;

/* From the segment fs. Assembly as in error.c; read from C (__readfsdword) the bytes are others. */
__forceinline PKPRCB KeGetCurrentPrcb(void)
{
    __asm mov eax, fs:[20h]
}
#define DmGetCurrentDmi() ((PDMINIT)KeGetCurrentPrcb()->DebugMonitorData)
__forceinline ULONG DmTell(ULONG ulCode, PVOID pvData)
{
    PDMINIT pdmi = DmGetCurrentDmi();
    if (pdmi)
        return pdmi->TellRoutine(ulCode, pvData);
    else
        return 0;
}
