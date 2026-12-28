/* The locks of the runtime: a table of 36. Some are made at the start, the others when they are first asked for.
   After the published source of the runtime (Visual C++ 7.0, crt/src/mlock.c), adapted. Copyright (c) 1987-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

#define NUM_STD_FILE_LOCKS 3
#define NUM_NON_PREALLOC_LOCKS 5
#define NUM_PREALLOC_LOCKS (_STREAM_LOCKS + NUM_STD_FILE_LOCKS - NUM_NON_PREALLOC_LOCKS)

static CRITICAL_SECTION lclcritsects[NUM_PREALLOC_LOCKS];       /* those that are made at the start */

static struct {
    PCRITICAL_SECTION lock;
    enum { lkNormal = 0, lkPrealloc, lkDeleted } kind;
} _locktable[_TOTAL_LOCKS] = {
    { NULL, lkPrealloc },       /* 0: signal */
    { NULL, lkPrealloc },       /* 1: _IOB_SCAN_LOCK */
    { NULL, lkNormal },         /* 2: tmpnam */
    { NULL, lkPrealloc },       /* 3: the console */
    { NULL, lkPrealloc },       /* 4: _HEAP_LOCK */
    { NULL, lkNormal },         /* 5: unDName */
    { NULL, lkPrealloc },       /* 6: time */
    { NULL, lkPrealloc },       /* 7: the environment */
    { NULL, lkPrealloc },       /* 8: _EXIT_LOCK1 */
    { NULL, lkNormal },         /* 9: popen */
    { NULL, lkPrealloc },       /* 10: _LOCKTAB_LOCK */
    { NULL, lkNormal },         /* 11: _OSFHND_LOCK */
    { NULL, lkPrealloc },       /* 12: setlocale */
    { NULL, lkPrealloc },       /* 13: _MB_CP_LOCK */
    { NULL, lkPrealloc },       /* 14: type_info */
    { NULL, lkNormal },         /* 15: debugging */
    { NULL, lkPrealloc },       /* 16: stdin */
    { NULL, lkPrealloc },       /* 17: stdout */
    { NULL, lkPrealloc },       /* 18: stderr */
};

int __cdecl _mtinitlocks(void)
{
    int locknum;
    int idxPrealloc = 0;

    for (locknum = 0; locknum < _TOTAL_LOCKS; locknum++) {
        if (_locktable[locknum].kind == lkPrealloc) {
            _locktable[locknum].lock = &lclcritsects[idxPrealloc++];
            if (!__crtInitCritSecAndSpinCount(_locktable[locknum].lock, _CRT_SPINCOUNT)) {
                _locktable[locknum].lock = NULL;
                return FALSE;
            }
        }
    }
    return TRUE;
}

/* The kernel wants nothing done to a lock that goes away, so of the second loop over the prepared locks nothing is left. */
void __cdecl _mtdeletelocks(void)
{
    int locknum;

    for (locknum = 0; locknum < _TOTAL_LOCKS; locknum++) {
        if (_locktable[locknum].lock != NULL && _locktable[locknum].kind != lkPrealloc) {
            PCRITICAL_SECTION pcs = _locktable[locknum].lock;

            free(pcs);
            _locktable[locknum].lock = NULL;
        }
    }
}

void __cdecl _unlock(int locknum)
{
    RtlLeaveCriticalSection(_locktable[locknum].lock);
}

int __cdecl _mtinitlocknum(int locknum)
{
    PCRITICAL_SECTION pcs;

    if (_locktable[locknum].lock != NULL)
        return TRUE;
    if ((pcs = malloc(sizeof(CRITICAL_SECTION))) == NULL) {
        errno = ENOMEM;
        return FALSE;
    }
    _lock(_LOCKTAB_LOCK);
    __try {
        if (_locktable[locknum].lock == NULL) {
            if (!__crtInitCritSecAndSpinCount(pcs, _CRT_SPINCOUNT)) {
                free(pcs);
                errno = ENOMEM;
                return FALSE;
            }
            _locktable[locknum].lock = pcs;
        } else {
            free(pcs);          /* another thread was faster */
        }
    } __finally {
        _unlock(_LOCKTAB_LOCK);
    }
    return TRUE;
}

void __cdecl _lock(int locknum)
{
    if (_locktable[locknum].lock == NULL) {
        if (!_mtinitlocknum(locknum))
            _amsg_exit(_RT_LOCK);
    }
    RtlEnterCriticalSection(_locktable[locknum].lock);
}
