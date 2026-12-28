/* test.cpp: calls Microsoft's functions and ours with the same inputs and compares every bit of what they leave behind. run.py builds it: it takes Microsoft's eight members out of the owner's d3dx8.lib and writes their
 * names with SSE_ and SSE2_ in capitals, so that both sides can stand in one program.
 *
 * One input is a piece of memory (the arena) with a place for each argument, and what does not belong to an argument filled with random numbers too. Microsoft's function runs on it, the result is kept; the arena is put back
 * as it was and ours runs on it, at the same addresses. Then the whole arena must be equal, so a write to a wrong place shows as well, and so must be what the function returns.
 * Varied at random: where the arguments lie to a line of 16 bytes, where the stack lies, whether the result goes over one of the inputs, whether the optional pointer is NULL, and how exactly the x87 rounds (24, 53 or
 * 64 bits: Direct3D sets it to 24, a program starts with 53). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cases.h"

#define SLOTS       8                   /* most arguments that a function has, and one */
#define SLOT_FLOATS 24                  /* a matrix, three floats of shift, the rest is there to be watched */

static __declspec(align(16)) DWORD s_dwArena[SLOTS * SLOT_FLOATS];
static DWORD s_dwBefore[SLOTS * SLOT_FLOATS], s_dwTheirs[SLOTS * SLOT_FLOATS];

/* ---------------------------------------------------------------- numbers at random */
static DWORD s_dwSeed = 1;

static DWORD Random()                   /* xorshift, 32 bits */
{
    s_dwSeed ^= s_dwSeed << 13;
    s_dwSeed ^= s_dwSeed >> 17;
    s_dwSeed ^= s_dwSeed << 5;
    return s_dwSeed;
}

static DWORD Bits(float f) { return *(DWORD *)&f; }

/* zeros, infinities, NaNs of several kinds, the smallest and biggest numbers with and without full precision, and numbers at which something in these functions changes */
static const DWORD s_dwSpecial[] = {
    0x00000000, 0x80000000, 0x7f800000, 0xff800000, 0x7fc00000, 0xffc00000, 0x7f800001, 0xffbfffff, 0x7fc12345, 0xffd54321, 0x00000001, 0x80000001, 0x007fffff, 0x807fffff, 0x00800000, 0x80800000,
    0x7f7fffff, 0xff7fffff, 0x3f800000, 0xbf800000, 0x3f800001, 0x3f7fffff, 0x3f000000, 0x40000000, 0x40400000, 0x34000000, 0x28800000, 0x27800000, 0x3fc90fdb, 0x40490fdb, 0x4096cbe4, 0x40c90fdb,
    0x3f490fdb, 0xbf490fdb, 0x4b000000, 0x4b800000, 0x5f000000, 0x1f800000, 0x20000000, 0x60000000
};

static DWORD Special() { return s_dwSpecial[Random() % (sizeof(s_dwSpecial) / sizeof(DWORD))]; }

static float Even(float fMost)          /* evenly between -fMost and fMost */
{
    return ((int)(Random() >> 8) - 0x800000) * (fMost / 0x800000);
}

/* A float of one of the kinds: 0, 1, 2 usual sizes; 3 any size between 2^-20 and 2^20; 4 an angle at or near a border between two quarters; 5 every second one special; 6 only special ones; 7 any 32 bits */
static DWORD Number(int nKind)
{
    switch (nKind) {
    case 0: return Bits(Even(1.0f));
    case 1: return Bits(Even(10.0f));
    case 2: return Bits(Even(1000.0f));
    case 3: return (Random() & 0x807fffff) | ((107 + Random() % 41) << 23);
    case 4: return Bits((float)((int)(Random() % 65) - 32) * 0.785398163f) + Random() % 9 - 4;
    case 5: return Random() & 1 ? Special() : Bits(Even(10.0f));
    case 6: return Special();
    }
    return Random();
}

/* A matrix that is something: identity, zeros, one number everywhere, rows that depend on each other, a scale with zeros in it, the smallest numbers, a turn by 90 or 180 degrees */
static void Matrix(DWORD *pdw)
{
    float *m = (float *)pdw;
    int nWhat = Random() % 9, i, j;
    float f;

    for (i = 0; i < 16; i++)
        m[i] = Even(4.0f);
    switch (nWhat) {
    case 0:
        for (i = 0; i < 16; i++) m[i] = i % 5 ? 0.0f : 1.0f;
        break;
    case 1:
        for (i = 0; i < 16; i++) m[i] = 0.0f;
        break;
    case 2:
        for (i = 1; i < 16; i++) m[i] = m[0];
        break;
    case 3:                             /* two equal rows */
        i = Random() % 4; j = Random() % 4;
        memcpy(m + 4 * i, m + 4 * j, 16);
        break;
    case 4:                             /* whole numbers, one row the sum of two others: the determinant is exactly 0 */
        for (i = 0; i < 16; i++) m[i] = (float)(int)(Random() % 9) - 4.0f;
        for (i = 0; i < 4; i++) m[12 + i] = m[i] + m[4 + i];
        break;
    case 5:
        for (i = 0; i < 16; i++) if (i % 5 || Random() % 4 == 0) m[i] = 0.0f;
        break;
    case 6:
        for (i = 0; i < 16; i++) pdw[i] = Random() & 0x807fffff;
        break;
    case 7:                             /* every row and column has one 1 or -1 */
        for (i = 0; i < 16; i++) m[i] = 0.0f;
        j = Random() % 4;
        for (i = 0; i < 4; i++) m[4 * i + (i ^ j)] = Random() & 1 ? 1.0f : -1.0f;
        break;
    case 8:                             /* whole numbers, all of one far size: determinants that run over or under */
        f = Random() & 1 ? 1e10f : 1e-10f;
        for (i = 0; i < 16; i++) m[i] = ((float)(int)(Random() % 9) - 4.0f) * f;
        break;
    }
}

/* ---------------------------------------------------------------- the call */
struct RESULT
{
    DWORD dwEax;
    BYTE bFloat[10];                    /* what a function that returns a float leaves in the x87, in full */
};

/* Calls pfn with the arguments on a stack that lies nPad * 4 bytes further down. Whether the function takes its arguments off the stack itself does not matter */
static void Call(const void *pfn, const DWORD *pdwArgs, int nArgs, int nPad, BOOL bFloat, RESULT *pResult)
{
    memset(pResult, 0, sizeof(*pResult));
    __asm {
        mov     edi, esp
        and     esp, 0xfffffff0
        mov     eax, nPad
        shl     eax, 2
        sub     esp, eax
        mov     esi, pdwArgs
        mov     ecx, nArgs
next:   dec     ecx
        js      done
        push    dword ptr [esi + ecx * 4]
        jmp     next
done:   call    pfn
        mov     esp, edi
        mov     edx, pResult
        cmp     bFloat, 0
        jne     get
        mov     [edx], eax
        jmp     over
get:    fstp    tbyte ptr [edx + 4]
over:
    }
}

static BOOL IsNaN(DWORD dw) { return (dw & 0x7fffffff) > 0x7f800000; }

static BOOL IsFinite(DWORD dw) { return (dw & 0x7f800000) != 0x7f800000; }

static void Show(const CASE *pCase, const char *pszArgs, const DWORD *pdwArgs, const RESULT *pTheirs, const RESULT *pOurs)
{
    int i, j;

    printf("  %s(%s)\n", pCase->pszName, pszArgs);
    for (i = 0; pszArgs[i]; i++) {
        DWORD dw = pdwArgs[i];

        printf("    argument %d '%c' %08x", i, pszArgs[i], dw);
        if (pszArgs[i] != 'f' && dw) {
            int nAt = (int)((DWORD *)dw - s_dwArena), n = pszArgs[i] == 'm' || pszArgs[i] == 'o' ? 16 : 4;

            for (j = 0; j < n; j++) printf("%s%08x", j % 4 ? " " : "\n        before ", s_dwBefore[nAt + j]);
            if (pszArgs[i] == 'o' || pszArgs[i] == 'd') {
                for (j = 0; j < n; j++) printf("%s%08x", j % 4 ? " " : "\n        theirs ", s_dwTheirs[nAt + j]);
                for (j = 0; j < n; j++) printf("%s%08x", j % 4 ? " " : "\n        ours   ", s_dwArena[nAt + j]);
            }
        }
        printf("\n");
    }
    printf("    returned: theirs %08x, ours %08x\n", pTheirs->dwEax, pOurs->dwEax);
}

/* ---------------------------------------------------------------- one function */
/* The letters of pszArgs: 2, 3, 4 and m: a pointer to so many floats or a matrix, read; f: a float; o: where the result goes; d: the same, but it may be NULL. A small a in front: all pointers aligned to 16 bytes */
static BOOL Test(const CASE *pCase, DWORD dwInputs, int nShow)
{
    static const WORD wControl[3] = { 0x007f, 0x027f, 0x037f };
    const char *pszArgs = pCase->pszArgs;
    BOOL bAligned = *pszArgs == 'a', bReturnsFloat = pCase->bReturnsFloat;
    DWORD n, dwBad = 0, dwNaN = 0, dwFinite = 0, dwNumbers = 0;
    int nArgs, i, j;

    if (bAligned) pszArgs++;
    nArgs = strlen(pszArgs);
    for (n = 0; n < dwInputs; n++) {
        DWORD dwArgs[SLOTS], dwFirst = 0;
        int nKind = Random() % 8, nPad = Random() % 4;
        WORD wNow = wControl[Random() % 3], wOld;
        BOOL bFinite = TRUE, bSame = TRUE, bOnlyNaN = TRUE, bResultFinite = TRUE;
        RESULT Theirs, Ours;

        for (i = 0; i < SLOTS * SLOT_FLOATS; i++) s_dwBefore[i] = Number(nKind);
        for (i = 0; i < nArgs; i++) {
            DWORD *pdw = s_dwArena + i * SLOT_FLOATS + (bAligned || Random() & 1 ? 0 : Random() % 4);
            DWORD *pdwInput = s_dwBefore + (pdw - s_dwArena);
            int nFloats = 0;

            switch (pszArgs[i]) {
            case 'f': dwArgs[i] = *pdwInput; bFinite &= IsFinite(*pdwInput); continue;
            case 'd': if (Random() % 4 == 0) pdw = NULL; break;
            case 'm': nFloats = 16; if (Random() % 3 == 0) Matrix(pdwInput); break;
            case '2': case '3': case '4':
                nFloats = pszArgs[i] - '0';
                if (Random() % 32 == 0) for (j = 0; j < nFloats; j++) pdwInput[j] = 0;
                break;
            }
            for (j = 0; j < nFloats; j++) bFinite &= IsFinite(pdwInput[j]);
            dwArgs[i] = (DWORD)pdw;
        }
        if (Random() % 4 == 0) {                /* the result over an input */
            i = Random() % nArgs; j = Random() % nArgs;
            if (pszArgs[i] == 'o' && pszArgs[j] >= '2' && pszArgs[j] <= 'm' && pszArgs[j] != 'f' && pszArgs[j] != 'd') dwArgs[i] = dwArgs[j];
        }

        __asm { fnstcw wOld }
        __asm { fldcw wNow }
        memcpy(s_dwArena, s_dwBefore, sizeof(s_dwArena));
        Call(pCase->pTheirs, dwArgs, nArgs, nPad, bReturnsFloat, &Theirs);
        memcpy(s_dwTheirs, s_dwArena, sizeof(s_dwArena));
        memcpy(s_dwArena, s_dwBefore, sizeof(s_dwArena));
        Call(pCase->pOurs, dwArgs, nArgs, nPad, bReturnsFloat, &Ours);
        __asm { fldcw wOld }

        for (i = 0; i < SLOTS * SLOT_FLOATS; i++) {
            if (s_dwTheirs[i] != s_dwBefore[i]) { dwNumbers++; bResultFinite &= IsFinite(s_dwTheirs[i]); }
            if (s_dwTheirs[i] == s_dwArena[i]) continue;
            bSame = FALSE;
            if (!IsNaN(s_dwTheirs[i]) || !IsNaN(s_dwArena[i])) bOnlyNaN = FALSE;
        }
        if (!pCase->bNoReturn && memcmp(&Theirs, &Ours, sizeof(Ours))) {
            bSame = FALSE;
            if (!bReturnsFloat || (*(WORD *)(Theirs.bFloat + 8) & 0x7fff) != 0x7fff || (*(WORD *)(Ours.bFloat + 8) & 0x7fff) != 0x7fff) bOnlyNaN = FALSE;
        }
        dwFinite += bFinite && bResultFinite;
        if (!bSame) {
            if (bOnlyNaN) dwNaN++; else dwBad++;
            if (nShow > 0 && (!bOnlyNaN || nShow > 1000)) { nShow--; Show(pCase, pszArgs, dwArgs, &Theirs, &Ours); }
        }
    }
    printf("%s\t%s\t%lu\t%lu\t%lu\t%lu\t%lu\n", pCase->pszMember, pCase->pszName, dwInputs, dwFinite, dwNumbers, dwBad, dwNaN);
    fflush(stdout);
    return dwBad == 0 && dwNaN == 0;
}

/* ---------------------------------------------------------------- the two tables */
/* Lets both functions fill a table in which every place holds the same number. A place is equal if both left it alone, or if one put in Microsoft's version of a function and the other ours of the same function */
static BOOL TestTable(const char *pszMember, const char *pszName, void (*pTheirs)(D3DXFASTTABLE *), void (*pOurs)(D3DXFASTTABLE *))
{
    const int nPlaces = sizeof(D3DXFASTTABLE) / sizeof(DWORD);
    DWORD dwTheirs[sizeof(D3DXFASTTABLE) / sizeof(DWORD) + 2], dwOurs[sizeof(D3DXFASTTABLE) / sizeof(DWORD) + 2], dwBad = 0, dwFilled = 0;
    int i, j;

    for (i = 0; i < nPlaces + 2; i++) dwTheirs[i] = dwOurs[i] = 0x12345678;
    pTheirs((D3DXFASTTABLE *)(dwTheirs + 1));
    pOurs((D3DXFASTTABLE *)(dwOurs + 1));
    for (i = 0; i < nPlaces + 2; i++) {
        if (dwTheirs[i] != 0x12345678) dwFilled++;
        if (dwTheirs[i] == dwOurs[i]) continue;
        for (j = 0; j < CASES; j++) if (dwTheirs[i] == (DWORD)g_Cases[j].pTheirs && dwOurs[i] == (DWORD)g_Cases[j].pOurs) break;
        if (j == CASES) dwBad++;
    }
    printf("%s\t%s\t1\t1\t%lu\t%lu\t0\n", pszMember, pszName, dwFilled, dwBad);
    return dwBad == 0;
}

static BOOL Wanted(int argc, char **argv, const char *pszMember, const char *pszName)
{
    int j;

    for (j = 4; j < argc; j++) if (!strcmp(argv[j], pszName) || !strcmp(argv[j], pszMember)) return TRUE;
    return argc <= 4;
}

/* test.exe <inputs for each function> <seed> <how many differences to show> [names] */
int main(int argc, char **argv)
{
    DWORD dwInputs = argc > 1 ? atoi(argv[1]) : 100000, dwSeed = argc > 2 ? atoi(argv[2]) : 1;
    int nShow = argc > 3 ? atoi(argv[3]) : 0, i;
    BOOL bGood = TRUE;

    for (i = 0; i < CASES; i++) {
        if (!Wanted(argc, argv, g_Cases[i].pszMember, g_Cases[i].pszName)) continue;
        s_dwSeed = dwSeed * 2654435761u + i * 40503u + 1;
        if (!s_dwSeed) s_dwSeed = 1;
        bGood &= Test(&g_Cases[i], dwInputs, nShow);
    }
    if (Wanted(argc, argv, "ssefasttable", "sse_D3DXInitFastTable")) bGood &= TestTable("ssefasttable", "sse_D3DXInitFastTable", SSE_D3DXInitFastTable, sse_D3DXInitFastTable);
    if (Wanted(argc, argv, "ssefasttable2", "sse2_D3DXInitFastTable")) bGood &= TestTable("ssefasttable2", "sse2_D3DXInitFastTable", SSE2_D3DXInitFastTable, sse2_D3DXInitFastTable);
    return bGood ? 0 : 1;
}
