// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* The class type_info: what typeid gives. The compiler writes one object of it for each type that needs one; two are the same type if they have the same name. The class is declared in the kit's typeinfo.h;
   the source of its functions does not ship with the compiler. Written from the library's code. */
#define _USE_ANSI_CPP                   /* keeps the headers from telling the linker to take the C++ library libcpmt too; Microsoft's object does not say that */
#include <windows.h>
#include <typeinfo.h>
#include <mtdll.h>
#include <malloc.h>
#include <string.h>

type_info::~type_info()
{
    _mlock(_TYPEINFO_LOCK);
    if (_m_data != NULL)
        free(_m_data);                  /* the readable name, if name() made one */
    _munlock(_TYPEINFO_LOCK);
}

/* + 1: every name begins with a point */
int type_info::operator==(const type_info &rhs) const
{
    return strcmp(rhs._m_d_name + 1, _m_d_name + 1) ? 0 : 1;
}

int type_info::operator!=(const type_info &rhs) const
{
    return strcmp(rhs._m_d_name + 1, _m_d_name + 1) ? 1 : 0;
}

/* An order of all types: this one comes first by its name. The two are compared the other way round, therefore > 0 */
int type_info::before(const type_info &rhs) const
{
    return strcmp(rhs._m_d_name + 1, _m_d_name + 1) > 0;
}

/* The name as the linker has it, with the point in front */
const char *type_info::raw_name() const
{
    return _m_d_name;
}

/* private in the class: nobody may copy one */
type_info::type_info(const type_info &rhs)
{
}

type_info &type_info::operator=(const type_info &rhs)
{
    return *this;
}
