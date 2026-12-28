/* The list of functions that run at the end of the program. The whole file as the reference has it (CRT/onexit.c); functions.tsv counts the __finally part of _onexit as a function of its own. */
typedef unsigned int size_t;
typedef int (__cdecl *_onexit_t)(void);
typedef void (__cdecl *_PVFV)(void);
#define NULL 0
#define MININCR 4
#define MAXINCR 512
#define _RT_ONEXIT 24
#define __min(a, b) (((a) < (b)) ? (a) : (b))

extern _PVFV *__onexitbegin;    /* the first entry of the list */
extern _PVFV *__onexitend;      /* behind the last one */

size_t __cdecl _msize(void *memblock);
void *__cdecl realloc(void *memblock, size_t size);
void *__cdecl malloc(size_t size);
void __cdecl _lockexit(void);
void __cdecl _unlockexit(void);

/* Puts a function at the end of the list and makes the list larger if it is full. */
static _onexit_t __cdecl _onexit_lk(_onexit_t func)
{
    _PVFV *p;
    size_t oldsize;

    if ((oldsize = _msize(__onexitbegin)) < (size_t)((char *)__onexitend - (char *)__onexitbegin) + sizeof(_PVFV)) {
        if ((p = (_PVFV *)realloc(__onexitbegin, oldsize + __min(oldsize, MAXINCR * sizeof(_PVFV)))) == NULL) {
            if ((p = (_PVFV *)realloc(__onexitbegin, oldsize + MININCR * sizeof(_PVFV))) == NULL)
                return NULL;
        }
        __onexitend = p + (__onexitend - __onexitbegin);
        __onexitbegin = p;
    }
    *(__onexitend++) = (_PVFV)func;
    return func;
}

int __cdecl __onexitinit(void)
{
    if ((__onexitbegin = (_PVFV *)malloc(32 * sizeof(_PVFV))) == NULL)
        return _RT_ONEXIT;
    *__onexitbegin = (_PVFV)NULL;
    __onexitend = __onexitbegin;
    return 0;
}

_onexit_t __cdecl _onexit(_onexit_t func)
{
    _onexit_t retval;

    _lockexit();
    __try {
        retval = _onexit_lk(func);
    } __finally {
        _unlockexit();
    }
    return retval;
}

int __cdecl atexit(_PVFV func)
{
    return (_onexit((_onexit_t)func) == NULL) ? -1 : 0;
}
