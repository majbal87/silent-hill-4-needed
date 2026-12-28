/* The data of each thread: made when a thread first asks for them, given back when it ends. A thread of the kernel has no such place; all of those share one.
   After the published source of the runtime (Visual C++ 7.0, crt/src/tidtable.c), adapted. Copyright (c) 1989-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"
#define DISPATCH_LEVEL 2
#define IRQL_NOT_LESS_OR_EQUAL 0x0000000A

typedef struct { char before[0x28]; void *TlsData; } KTHREAD;

/* The kernel keeps these two in the segment fs. In assembly as in XAPILIB/error.c. */
static __forceinline unsigned char KeGetCurrentIrql(void) { __asm movzx eax, byte ptr fs:[24h] }
static __forceinline KTHREAD *KeGetCurrentThread(void) { __asm mov eax, fs:[28h] }

/* The program wants to know when a thread begins and ends (XRegisterThreadNotifyRoutine). */
typedef struct {
    void *Flink, *Blink;
    void(__stdcall *pfnNotifyRoutine)(int fCreate);
} XTHREAD_NOTIFICATION;
void __stdcall XRegisterThreadNotifyRoutine(XTHREAD_NOTIFICATION *, int fRegister);
void __stdcall _mtxthreadnotification(int fCreate);

int __cdecl _mtinit(void);
int __cdecl _mtinitlocks(void);        /* mlock.c */
void __cdecl _mtdeletelocks(void);

#pragma data_seg(".CRT$RIC")    /* runs before main, first of all; crt0init.c says how */
static _PIFV pinit = _mtinit;
#pragma data_seg()

extern char _XcptActTab[];      /* what to do at which exception */

static __declspec(thread) _ptiddata _tls_ptd;   /* the names of these three are mine */
_ptiddata _kernel_ptd;
static XTHREAD_NOTIFICATION _notification;

static __forceinline _ptiddata *_ptdslot(void)
{
    if (KeGetCurrentIrql() >= DISPATCH_LEVEL)
        KeBugCheck(IRQL_NOT_LESS_OR_EQUAL);
    return KeGetCurrentThread()->TlsData != NULL ? &_tls_ptd : &_kernel_ptd;
}

static __forceinline void _initptd(_ptiddata ptd)
{
    ptd->_pxcptacttab = (void *)_XcptActTab;
    ptd->_holdrand = 1L;
}

_ptiddata __cdecl _getptd(void)
{
    _ptiddata *slot = _ptdslot();
    _ptiddata ptd = *slot;

    if (ptd == NULL) {
        if ((ptd = calloc(1, sizeof(struct _tiddata))) != NULL) {
            *slot = ptd;
            _initptd(ptd);
            ptd->_tid = GetCurrentThreadId();
            ptd->_thandle = (unsigned long)(-1);
        } else {
            _amsg_exit(_RT_THREAD);
        }
    }
    return ptd;
}

void __stdcall _freeptdblock(_ptiddata ptd)     /* the name is mine */
{
    threadmbcinfo *ptmbci;

    if (ptd != NULL) {
        if (ptd->_errmsg)
            free(ptd->_errmsg);
        if (ptd->_namebuf0)
            free(ptd->_namebuf0);
        if (ptd->_namebuf1)
            free(ptd->_namebuf1);
        if (ptd->_asctimebuf)
            free(ptd->_asctimebuf);
        if (ptd->_gmtimebuf)
            free(ptd->_gmtimebuf);
        if (ptd->_cvtbuf)
            free(ptd->_cvtbuf);
        if (ptd->_pxcptacttab != _XcptActTab)
            free(ptd->_pxcptacttab);
        _lock(_MB_CP_LOCK);
        __try {
            if ((ptmbci = ptd->ptmbcinfo) != NULL && --(ptmbci->refcount) == 0 && ptmbci != __ptmbcinfo)
                free(ptmbci);
        } __finally {
            _unlock(_MB_CP_LOCK);
        }
        free(ptd);
    }
}

void __cdecl _freeptd(_ptiddata ptd)
{
    _ptiddata *slot = _ptdslot();

    if (ptd == NULL)
        ptd = *slot;
    _freeptdblock(ptd);
    *slot = NULL;
}

int __cdecl _mtinit(void)
{
    _ptiddata ptd;

    if (!_mtinitlocks()) {
        _mtdeletelocks();
        return FALSE;
    }
    _tls_ptd = ptd = calloc(1, sizeof(struct _tiddata));
    if (ptd == NULL)            /* a mistake in the original: this would write to address 0x54. It must have been meant the other way round */
        _initptd(ptd);
    ptd->_tid = GetCurrentThreadId();
    ptd->_thandle = (unsigned long)(-1);
    _notification.pfnNotifyRoutine = _mtxthreadnotification;
    XRegisterThreadNotifyRoutine(&_notification, TRUE);
    return FALSE;
}
