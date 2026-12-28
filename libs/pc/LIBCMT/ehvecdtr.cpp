// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* Destroying an array of objects, from the last to the first. If one destructor throws, the others still run; if a second one throws while they do, the program ends. The source does not ship with the
   compiler; written from the library's code. The names are Microsoft's, from the library and its records for the debugger. */
#include "cxxeh.h"

void __stdcall __ArrayUnwind(void *ptr, size_t size, int count, void (__thiscall *pDtor)(void *));

/* An exception of a destructor, while the array is being destroyed because of another one: C++ wants terminate(). What is not C++'s own goes on */
static int ArrayUnwindFilter(EXCEPTION_POINTERS *pExPtrs)
{
    EHExceptionRecord *pExcept = (EHExceptionRecord *)pExPtrs->ExceptionRecord;

    switch (PER_CODE(pExcept)) {
    case EH_EXCEPTION_NUMBER:
        terminate();
    default:
        return EXCEPTION_CONTINUE_SEARCH;
    }
}

/* The compiler calls it for `delete[]` and at the end of an array's life: the address, the size of one, how many, and the class's destructor. The linker's name is ??_M ("eh vector destructor
   iterator") */
void __stdcall __ehvec_dtor(void *ptr, size_t size, int count, void (__thiscall *pDtor)(void *))
{
    int success = 0;

    ptr = (char *)ptr + size * count;           /* behind the last */
    __try {
        while (--count >= 0) {
            ptr = (char *)ptr - size;
            (*pDtor)(ptr);
        }
        success = 1;
    } __finally {
        if (!success)
            __ArrayUnwind(ptr, size, count, pDtor);
    }
}

/* the rest of an array, after something was thrown in the middle of it */
void __stdcall __ArrayUnwind(void *ptr, size_t size, int count, void (__thiscall *pDtor)(void *))
{
    __try {
        while (--count >= 0) {
            ptr = (char *)ptr - size;
            (*pDtor)(ptr);
        }
    } __except (ArrayUnwindFilter(GetExceptionInformation())) {
    }
}
