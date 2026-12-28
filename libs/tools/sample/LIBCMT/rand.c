/* Random numbers from 0 to 32767. Each thread has its own row of them. */
struct _tiddata {
    int before[5];              /* not needed here */
    unsigned long _holdrand;    /* +14: the last number of the row */
};

struct _tiddata *__cdecl _getptd(void);

int __cdecl rand(void)
{
    struct _tiddata *ptd = _getptd();

    return ((ptd->_holdrand = ptd->_holdrand * 214013L + 2531011L) >> 16) & 0x7fff;
}
