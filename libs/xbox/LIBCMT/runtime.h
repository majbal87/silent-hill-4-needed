/* What the files of the runtime share among themselves and do not show to programs. Names and values are those of the runtime's published source (Visual C++ 7.0, crt/src: internal.h, mtdll.h,
   file2.h, msdos.h, rterr.h, winheap.h), cut down to what the Xbox version uses. Sizes that differ there (a lock has 28 bytes, not 24) are read off the program.
   Out of the published source of the runtime (Visual C++ 7.0, crt/src), shortened. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#ifndef RUNTIME_H
#define RUNTIME_H
#ifndef _MT
#define _MT                     /* the runtime for several threads */
#endif
#include <stddef.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <malloc.h>
#include <errno.h>
#include <wchar.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef unsigned long DWORD;
typedef void *HANDLE;
#define TRUE 1
#define FALSE 0
#define INVALID_HANDLE_VALUE ((HANDLE)-1)

/* ---- the system */
typedef struct {                /* RTL_CRITICAL_SECTION as the Xbox kernel has it */
    unsigned long Synchronization[4];
    long LockCount;
    long RecursionCount;
    HANDLE OwningThread;
} CRITICAL_SECTION, *PCRITICAL_SECTION;

__declspec(dllimport) void __stdcall RtlEnterCriticalSection(PCRITICAL_SECTION);
__declspec(dllimport) void __stdcall RtlLeaveCriticalSection(PCRITICAL_SECTION);
__declspec(dllimport) void __stdcall RtlInitializeCriticalSection(PCRITICAL_SECTION);
__declspec(dllimport) void __stdcall KeBugCheck(unsigned long code);
DWORD __stdcall GetLastError(void);
void __stdcall SetLastError(DWORD);
DWORD __stdcall GetCurrentThreadId(void);

/* ---- the heap */
#define BYTES_PER_PARA 16
#define __SYSTEM_HEAP 1
#define __V6_HEAP 3             /* the runtime's own heap for small blocks. The Xbox version has only what is left when its functions are taken out */
#define HEAP_ZERO_MEMORY 8
extern int __active_heap;
extern int _newmode;
HANDLE __stdcall GetProcessHeap(void);
void *__stdcall RtlAllocateHeap(HANDLE, DWORD, size_t);
void *__stdcall RtlReAllocateHeap(HANDLE, DWORD, void *, size_t);
int __stdcall HeapFree(HANDLE, DWORD, void *);
size_t __stdcall RtlSizeHeap(HANDLE, DWORD, const void *);
#define _crtheap GetProcessHeap()
void *__cdecl _nh_malloc(size_t, int);
int __cdecl _callnewh(size_t);

/* ---- the locks */
#define _HEAP_LOCK 4
#define _IOB_SCAN_LOCK 1
#define _EXIT_LOCK1 8
#define _LOCKTAB_LOCK 10
#define _OSFHND_LOCK 11
#define _MB_CP_LOCK 13
#define _STREAM_LOCKS 16        /* one for each of _iob[] from here on */
#define _TOTAL_LOCKS (_STREAM_LOCKS + _IOB_ENTRIES)
#define _CRT_SPINCOUNT 4000
void __cdecl _lock(int);
void __cdecl _unlock(int);
int __cdecl _mtinitlocknum(int);
int __cdecl __crtInitCritSecAndSpinCount(PCRITICAL_SECTION, DWORD);
void __cdecl _lock_file(void *);
void __cdecl _unlock_file(void *);
void __cdecl _lock_file2(int, void *);
void __cdecl _unlock_file2(int, void *);
int __cdecl _lock_fhandle(int);
void __cdecl _unlock_fhandle(int);

/* ---- streams */
#define _IOYOURBUF 0x0100
#define _IOSETVBUF 0x0400
#define _IOFLRTN 0x1000
#define _IOCTRLZ 0x2000
#define _IOCOMMIT 0x4000
#define inuse(s) ((s)->_flag & (_IOREAD | _IOWRT | _IORW))
#define mbuf(s) ((s)->_flag & _IOMYBUF)
#define bigbuf(s) ((s)->_flag & (_IOMYBUF | _IOYOURBUF))
#define anybuf(s) ((s)->_flag & (_IOMYBUF | _IONBF | _IOYOURBUF))
#define _INTERNAL_BUFSIZ 4096
#define _putc_lk(c, stream) (--(stream)->_cnt >= 0 ? 0xff & (*(stream)->_ptr++ = (char)(c)) : _flsbuf((c), (stream)))
typedef struct {                /* a stream outside of _iob[] carries its own lock */
    FILE f;
    CRITICAL_SECTION lock;
} _FILEX;
extern void **__piob;
extern int _nstream;
extern int _cflush;
int __cdecl _output(FILE *, const char *, va_list);
int __cdecl _woutput(FILE *, const wchar_t *, va_list);
int __cdecl _flswbuf(int, FILE *);
wint_t __cdecl _putwc_lk(wchar_t, FILE *);
int __cdecl _stbuf(FILE *);
void __cdecl _ftbuf(int, FILE *);
int __cdecl _flush(FILE *);
int __cdecl _fflush_lk(FILE *);
int __cdecl _fclose_lk(FILE *);
void __cdecl _getbuf(FILE *);
void __cdecl _freebuf(FILE *);

/* ---- file numbers */
typedef struct {
    int osfhnd;                 /* the system's handle */
    char osfile;                /* FOPEN and so on */
    char pipech;
    int lockinitflag;
    CRITICAL_SECTION lock;
} ioinfo;
#define FOPEN 0x01
#define FEOFLAG 0x02
#define FCRLF 0x04
#define FPIPE 0x08
#define FNOINHERIT 0x10
#define FAPPEND 0x20
#define FDEV 0x40
#define FTEXT 0x80
#define IOINFO_L2E 5
#define IOINFO_ARRAY_ELTS (1 << IOINFO_L2E)
#define IOINFO_ARRAYS 64
extern ioinfo *__pioinfo[IOINFO_ARRAYS];
extern ioinfo __badioinfo;
extern int _nhandle;
#define _pioinfo(i) (__pioinfo[(i) >> IOINFO_L2E] + ((i) & (IOINFO_ARRAY_ELTS - 1)))
#define _osfhnd(i) (_pioinfo(i)->osfhnd)
#define _osfile(i) (_pioinfo(i)->osfile)
#define _pioinfo_safe(i) (((i) != -1) ? _pioinfo(i) : &__badioinfo)
#define _osfile_safe(i) (_pioinfo_safe(i)->osfile)
int __cdecl _isatty(int);
int __cdecl _write(int, const void *, unsigned int);
int __cdecl _write_lk(int, const void *, unsigned int);
long __cdecl _lseek(int, long, int);
long __cdecl _lseek_lk(int, long, int);
__int64 __cdecl _lseeki64(int, __int64, int);
__int64 __cdecl _lseeki64_lk(int, __int64, int);
int __cdecl _close(int);
int __cdecl _close_lk(int);
int __cdecl _commit(int);
int __cdecl _get_osfhandle(int);
int __cdecl _free_osfhnd(int);
void __cdecl _dosmaperr(unsigned long);

/* ---- the data of each thread */
typedef struct {
    int refcount;
    int mbcodepage;
    int ismbcodepage;
    int mblcid;
    unsigned short mbulinfo[6];
    unsigned char mbctype[257];
    unsigned char mbcasemap[256];
} threadmbcinfo;
extern threadmbcinfo *__ptmbcinfo;

struct _tiddata {
    unsigned long _tid;
    unsigned long _thandle;
    int _terrno;                /* +08 */
    unsigned long _tdoserrno;
    unsigned int _fpds;
    unsigned long _holdrand;    /* +14: the last number of rand */
    char *_token;
    wchar_t *_wtoken;
    unsigned char *_mtoken;
    char *_errmsg;              /* +24 */
    wchar_t *_werrmsg;
    char *_namebuf0;            /* +2c */
    wchar_t *_wnamebuf0;
    char *_namebuf1;            /* +34 */
    wchar_t *_wnamebuf1;
    char *_asctimebuf;          /* +3c */
    wchar_t *_wasctimebuf;
    void *_gmtimebuf;           /* +44 */
    char *_cvtbuf;
    void *_initaddr;
    void *_initarg;
    void *_pxcptacttab;         /* +54 */
    void *_tpxcptinfoptrs;
    int _tfpecode;
    threadmbcinfo *ptmbcinfo;   /* +60 */
    unsigned long _NLG_dwCode;
    void *_terminate;           /* +68, for the exceptions of C++ */
    void *_unexpected;
    void *_translator;
    void *_curexception;
    void *_curcontext;
    int _ProcessingThrow;
    void *_pFrameInfoChain;
    int unknown_84;             /* 0x88 bytes are asked for; what the last four are for is not known */
};
typedef struct _tiddata *_ptiddata;
_ptiddata __cdecl _getptd(void);

/* ---- start, end, errors */
typedef void(__cdecl *_PVFV)(void);
typedef int(__cdecl *_PIFV)(void);
extern _PVFV *__onexitbegin;
extern _PVFV *__onexitend;
extern char _exitflag;
void __cdecl _lockexit(void);
void __cdecl _unlockexit(void);
#define _RT_THREAD 16
#define _RT_LOCK 17
#define _RT_ONEXIT 24
#define _RT_STDIOINIT 26
void __cdecl _amsg_exit(int);
void __cdecl _FF_MSGBANNER(void);
void __cdecl _NMSG_WRITE(int);

#ifdef __cplusplus
}
#endif
#endif
