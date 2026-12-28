/* Gives a piece of memory back to the program's heap. */
typedef void *HANDLE;
#define NULL 0

extern HANDLE XapiProcessHeap;
unsigned char __stdcall RtlFreeHeap(HANDLE HeapHandle, unsigned long Flags, void *BaseAddress);

HANDLE __stdcall LocalFree(HANDLE hMem)
{
    return RtlFreeHeap(XapiProcessHeap, 0, hMem) ? NULL : hMem;
}
