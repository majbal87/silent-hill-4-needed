/* Which bytes begin or end a letter of two bytes, in the code pages of East Asia. The Xbox version knows only the five of the table; it asks no system for others.
   After the published source of the runtime (Visual C++ 7.0, crt/src/mbctype.c), adapted. Copyright (c) 1985-2001, Microsoft Corporation. All rights reserved. */
#include "runtime.h"

int __cdecl __initmbctable(void);

#pragma data_seg(".CRT$XIC")    /* runs before main; crt0init.c says how */
static _PIFV pinit = __initmbctable;
#pragma data_seg()

#define _MS 0x01                /* a letter of one byte */
#define _MP 0x02                /* a sign of one byte */
#define _M1 0x04                /* the first of two bytes */
#define _M2 0x08                /* the second */
#define _MB_CP_SBCS 0           /* one byte for each letter */
#define _MB_CP_ANSI -3
#define _MB_CP_LOCALE -4

#define NUM_CHARS 257           /* -1 to 255 */
#define NUM_CTYPES 4
#define NUM_ULINFO 12           /* the table fills only 6 of them */

typedef struct {
    int code_page;
    unsigned short mbulinfo[NUM_ULINFO];
    unsigned char rgrange[NUM_CTYPES][8];
} code_page_info;

extern int __lc_codepage;

unsigned char _mbctype[NUM_CHARS];              /* for each byte the bits above. The first is for EOF */
unsigned char _mbcasemap[256];
int __mbcodepage;
int __ismbcodepage;                             /* 1: letters of two bytes */
int __mblcid;                                   /* the language */
unsigned short __mbulinfo[NUM_ULINFO];
threadmbcinfo *__ptmbcinfo;
extern int __mbctype_initialized;

static int fSystemSet;                          /* the code page was not named but "the one that is set" */

static char __rgctypeflag[NUM_CTYPES] = { _MS, _MP, _M1, _M2 };

static code_page_info __rgcode_page_info[] =
{
    {
      932, /* Kanji (Japanese) Code Page */
      { 0x8260, 0x8279,   /* Full-Width Latin Upper Range 1 */
        0x8281 - 0x8260,  /* Full-Width Latin Case Difference 1 */
        0x0000, 0x0000,   /* Full-Width Latin Upper Range 2 */
        0x0000            /* Full-Width Latin Case Difference 2 */
      },
      {
        { 0xA6, 0xDF, 0,    0,    0,    0,    0, 0, }, /* Single Byte Ranges */
        { 0xA1, 0xA5, 0,    0,    0,    0,    0, 0, }, /* Punctuation Ranges */
        { 0x81, 0x9F, 0xE0, 0xFC, 0,    0,    0, 0, }, /* Lead Byte Ranges */
        { 0x40, 0x7E, 0x80, 0xFC, 0,    0,    0, 0, }, /* Trail Byte Ranges */
      }
    },
    {
      936, /* Chinese Simplified (PRC) Code Page */
      { 0xA3C1, 0xA3DA,   /* Full-Width Latin Upper Range 1 */
        0xA3E1 - 0xA3C1,  /* Full-Width Latin Case Difference 1 */
        0x0000, 0x0000,   /* Full-Width Latin Upper Range 2 */
        0x0000            /* Full-Width Latin Case Difference 2 */
      },
      {
        { 0,    0,    0,    0,    0,    0,    0, 0, }, /* Single Byte Ranges */
        { 0,    0,    0,    0,    0,    0,    0, 0, }, /* Punctuation Ranges */
        { 0x81, 0xFE, 0,    0,    0,    0,    0, 0, }, /* Lead Byte Ranges */
        { 0x40, 0xFE, 0,    0,    0,    0,    0, 0, }, /* Trail Byte Ranges */
      }
    },
    {
      949, /* Wangsung (Korean) Code Page */
      { 0xA3C1, 0xA3DA,   /* Full-Width Latin Upper Range 1 */
        0xA3E1 - 0xA3C1,  /* Full-Width Latin Case Difference 1 */
        0x0000, 0x0000,   /* Full-Width Latin Upper Range 2 */
        0x0000            /* Full-Width Latin Case Difference 2 */
      },
      {
        { 0,    0,    0,    0,    0,    0,    0, 0, }, /* Single Byte Ranges */
        { 0,    0,    0,    0,    0,    0,    0, 0, }, /* Punctuation Ranges */
        { 0x81, 0xFE, 0,    0,    0,    0,    0, 0, }, /* Lead Byte Ranges */
        { 0x41, 0xFE, 0,    0,    0,    0,    0, 0, }, /* Trail Byte Ranges */
      }
    },
    {
      950, /* Chinese Traditional (Taiwan) Code Page */
      { 0xA2CF, 0xA2E4,   /* Full-Width Latin Upper Range 1 */
        0xA2E9 - 0xA2CF,  /* Full-Width Latin Case Difference 1 */
        0xA2E5, 0xA2E8,   /* Full-Width Latin Upper Range 2 */
        0xA340 - 0XA2E5   /* Full-Width Latin Case Difference 2 */
      },
      {
        { 0,    0,    0,    0,    0,    0,    0, 0, }, /* Single Byte Ranges */
        { 0,    0,    0,    0,    0,    0,    0, 0, }, /* Punctuation Ranges */
        { 0x81, 0xFE, 0,    0,    0,    0,    0, 0, }, /* Lead Byte Ranges */
        { 0x40, 0x7E, 0xA1, 0xFE, 0,    0,    0, 0, }, /* Trail Byte Ranges */
      }
    },
    {
      1361, /* Johab (Korean) Code Page */
      { 0xDA51, 0xDA5E,   /* Full-Width Latin Upper Range 1 */
        0xDA71 - 0xDA51,  /* Full-Width Latin Case Difference 1 */
        0xDA5F, 0xDA6A,   /* Full-Width Latin Upper Range 2 */
        0xDA91 - 0xDA5F   /* Full-Width Latin Case Difference 2 */
      },
      {
        { 0,    0,    0,    0,    0,    0,    0, 0, }, /* Single Byte Ranges */
        { 0,    0,    0,    0,    0,    0,    0, 0, }, /* Punctuation Ranges */
        { 0x81, 0xD3, 0xD8, 0xDE, 0xE0, 0xF9, 0, 0, }, /* Lead Byte Ranges */
        { 0x31, 0x7E, 0x81, 0xFE, 0,    0,    0, 0, }, /* Trail Byte Ranges */
      }
    }
};

static int __cdecl _setmbcp_lk(int codepage);

static __inline int getSystemCP(int codepage)
{
    fSystemSet = 0;
    if (codepage == _MB_CP_LOCALE) {
        fSystemSet = 1;
        return __lc_codepage;
    }
    return codepage;
}

static __inline int CPtoLCID(int codepage)
{
    switch (codepage) {
    case 932:
        return 0x411;           /* Japanese */
    case 936:
        return 0x804;           /* Chinese, simplified */
    case 949:
        return 0x412;           /* Korean */
    case 950:
        return 0x404;           /* Chinese, traditional */
    }
    return 0;
}

static void setSBCS(void)
{
    int i;

    for (i = 0; i < NUM_CHARS; i++)
        _mbctype[i] = 0;
    __mbcodepage = 0;
    __ismbcodepage = 0;
    __mblcid = 0;
    for (i = 0; i < NUM_ULINFO; i++)
        __mbulinfo[i] = 0;
}

int __cdecl _setmbcp(int codepage)
{
    int retcode = -1;
    threadmbcinfo *ptmbci;
    int i;

    _lock(_MB_CP_LOCK);
    __try {
        codepage = getSystemCP(codepage);
        if (codepage != __mbcodepage) {
            /* a new block if another thread still uses the old one */
            if ((ptmbci = __ptmbcinfo) == NULL || ptmbci->refcount != 0)
                ptmbci = malloc(sizeof(threadmbcinfo));
            if (ptmbci != NULL && (retcode = _setmbcp_lk(codepage)) == 0) {
                ptmbci->refcount = 0;
                ptmbci->mbcodepage = __mbcodepage;
                ptmbci->ismbcodepage = __ismbcodepage;
                ptmbci->mblcid = __mblcid;
                for (i = 0; i < 5; i++)
                    ptmbci->mbulinfo[i] = __mbulinfo[i];
                for (i = 0; i < 257; i++)
                    ptmbci->mbctype[i] = _mbctype[i];
                for (i = 0; i < 256; i++)
                    ptmbci->mbcasemap[i] = _mbcasemap[i];
                __ptmbcinfo = ptmbci;
            }
            if (retcode == -1 && ptmbci != __ptmbcinfo)
                free(ptmbci);
        } else {
            retcode = 0;
        }
    } __finally {
        _unlock(_MB_CP_LOCK);
    }
    return retcode;
}

static int __cdecl _setmbcp_lk(int codepage)
{
    unsigned int icp;
    unsigned int irg;
    unsigned int ich;
    unsigned char *rgptr;

    if (codepage == _MB_CP_SBCS) {
        setSBCS();
        return 0;
    }
    for (icp = 0; icp < (sizeof(__rgcode_page_info) / sizeof(code_page_info)); icp++) {
        if (__rgcode_page_info[icp].code_page == codepage) {
            for (ich = 0; ich < NUM_CHARS; ich++)
                _mbctype[ich] = 0;
            for (irg = 0; irg < NUM_CTYPES; irg++) {
                for (rgptr = (unsigned char *)__rgcode_page_info[icp].rgrange[irg]; rgptr[0] && rgptr[1]; rgptr += 2) {
                    for (ich = rgptr[0]; ich <= rgptr[1]; ich++)
                        _mbctype[ich + 1] |= __rgctypeflag[irg];
                }
            }
            __mbcodepage = codepage;
            __ismbcodepage = 1;
            __mblcid = CPtoLCID(__mbcodepage);
            for (irg = 0; irg < NUM_ULINFO; irg++)
                __mbulinfo[irg] = __rgcode_page_info[icp].mbulinfo[irg];
            return 0;
        }
    }
    if (fSystemSet) {           /* the one that is set is not in the table: then none */
        setSBCS();
        return 0;
    }
    return -1;
}

int __cdecl __initmbctable(void)
{
    if (__mbctype_initialized == 0) {
        __mbcodepage = _MB_CP_ANSI;             /* so that the next line has something to change */
        _setmbcp(_MB_CP_SBCS);
        __mbctype_initialized = 1;
    }
    return 0;
}
