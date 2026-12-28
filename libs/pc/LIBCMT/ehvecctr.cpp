// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* Making an array of objects that have a destructor: if one constructor throws, the objects made so far are destroyed. The source does not ship with the compiler; written from the library's code. The
   names are Microsoft's, from the library and its records for the debugger. (The word __thiscall is refused by this compiler, unless the setting /d1Binl is given.) */
#include <stddef.h>

void __stdcall __ArrayUnwind(void *ptr, size_t size, int count, void (__thiscall *pDtor)(void *));

/* The compiler calls it when it meets `new T[n]` or an array of T: the address, the size of one, how many, and the class's constructor and destructor. The linker's name is ??_L ("eh vector constructor
   iterator") */
void __stdcall __ehvec_ctor(void *ptr, size_t size, int count, void (__thiscall *pCtor)(void *), void (__thiscall *pDtor)(void *))
{
    int i;
    int success = 0;

    __try {
        for (i = 0; i < count; i++) {
            (*pCtor)(ptr);
            ptr = (char *)ptr + size;
        }
        success = 1;
    } __finally {
        if (!success)
            __ArrayUnwind(ptr, size, i, pDtor);
    }
}
