/* The start of the program. The console calls mainCRTStartup; that starts a thread, and the thread calls the game's main.
   In between, in this order: the kernel is repaired (krnlfix.c), the heap and the drives are made ready (xapiinit.c), the runtime begins and the global
   objects are made (xapicrt.c). The game's main is not meant to return; if it does, the console goes back to its own menu with an error.
   (The reference: Xapi/xapi0.c.) */
#include "xapip.h"
#include "dm.h"

#define XLD_LAUNCH_DASHBOARD_ERROR 1
#define XLD_ERROR_INVALID_XBE      1

typedef DWORD (WINAPI *LPTHREAD_START_ROUTINE)(LPVOID lpThreadParameter);
HANDLE WINAPI CreateThread(LPSECURITY_ATTRIBUTES, DWORD, LPTHREAD_START_ROUTINE, LPVOID, DWORD, LPDWORD);
BOOL WINAPI CloseHandle(HANDLE);
void WINAPI XapiInitProcess(void);
void WINAPI XapiBootToDash(DWORD dwReason, DWORD dwParameter1, DWORD dwParameter2);
void WINAPI XapiPatchKernel(void);                       /* our name: 0x1755b3 changes one instruction in old versions of the kernel */
void WINAPI _cinit(void);
void WINAPI _rtinit(void);
int __cdecl main(int argc, char **argv, char **envp);

/* where the linker puts the start values of the threads' own variables */
extern const struct {
    ULONG StartAddressOfRawData;
    ULONG EndAddressOfRawData;
    LONG *AddressOfIndex;
    PVOID AddressOfCallBacks;
    ULONG SizeOfZeroFill;
    ULONG Characteristics;
} _tls_used;
extern LONG XapiTlsSize;
extern __declspec(thread) DWORD XapiLastErrorCode;

typedef struct { char before[0x28]; PVOID TlsData; } KTHREAD, *PKTHREAD;
/* From the segment fs. Assembly as in error.c; read from C (__readfsdword) the bytes are others. */
static __forceinline PKTHREAD KeGetCurrentThread(void) { __asm mov eax, fs:[28h] }

/* What the debugger wants to know of this library */
typedef struct _DMXAPI {
    BOOLEAN XapiStarted;
    ULONG LastErrorTlsOff;
} DMXAPI, *PDMXAPI;
#define DM_XAPI_DATA 0x24                                 /* our name: where the pointer to it stands in the debugger's data */

static __forceinline PDMXAPI DmGetCurrentXapi(void)
{
    PCHAR pdmi = KeGetCurrentPrcb()->DebugMonitorData;
    return pdmi ? *(PDMXAPI *)(pdmi + DM_XAPI_DATA) : NULL;
}

/* The head of the program in memory */
#define XBE_BASE 0x10000
#define XBE_SIZE_OF_HEADERS (*(ULONG *)0x10108)
#define XBE_CERTIFICATE (*(ULONG **)0x10118)              /* its first number is its size */

/* The game's first thread */
DWORD WINAPI mainXapiStartup(LPVOID lpThreadParameter)
{
    XapiPatchKernel();
    XapiInitProcess();

    /* tell the debugger, if there is one, that the library runs, and where in a thread's own variables the last error stands */
    {
        PDMXAPI pdmxapi = DmGetCurrentXapi();

        if (pdmxapi) {
            pdmxapi->LastErrorTlsOff = (ULONG_PTR)&XapiLastErrorCode - (ULONG_PTR)KeGetCurrentThread()->TlsData;
            pdmxapi->XapiStarted = TRUE;
        }
    }

    _rtinit();
    _cinit();

    main(0, NULL, NULL);

    XapiBootToDash(XLD_LAUNCH_DASHBOARD_ERROR, XLD_ERROR_INVALID_XBE, 0);

    return 0;
}

/* The entry of the program. Works out how much room each thread needs for its own variables, and starts the first thread */
void __cdecl mainCRTStartup(void)
{
    HANDLE hThread;
    ULONG cbCertificate;

    /* The certificate may say that it is longer than what the headers hold of it */
    cbCertificate = XBE_BASE + XBE_SIZE_OF_HEADERS - (ULONG)XBE_CERTIFICATE;
    if (cbCertificate < *XBE_CERTIFICATE)
        *XBE_CERTIFICATE = cbCertificate;

    /* One word, which leads to the variables (XapiThreadStartup sets it), and the variables, in steps of 16 bytes. The compiler's code reads that word as
       entry _tls_index of the list at fs:[4] (atlssup.asm). The index is negative and leads back by the whole size: so the block must end where fs:[4]
       points, and the word is its first */
    XapiTlsSize = 4 + (((_tls_used.EndAddressOfRawData - _tls_used.StartAddressOfRawData) + _tls_used.SizeOfZeroFill + 15) & ~15);
    *_tls_used.AddressOfIndex = XapiTlsSize / -4;

    hThread = CreateThread(NULL, 0, mainXapiStartup, NULL, 0, NULL);
    if (hThread == NULL)
        XapiBootToDash(XLD_LAUNCH_DASHBOARD_ERROR, XLD_ERROR_INVALID_XBE, 0);

    CloseHandle(hThread);
}
