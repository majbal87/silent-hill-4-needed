// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* The class exception and the three exceptions that the runtime itself throws for dynamic_cast and typeid. The classes are declared in the kit's headers exception and typeinfo.h; the source of the functions
   does not ship with the compiler. Written from the library's code. */
#define _USE_ANSI_CPP                   /* keeps the headers from telling the linker to take the C++ library libcpmt too; Microsoft's object does not say that */
#include <typeinfo.h>
#include <malloc.h>
#include <string.h>

/* ---- exception. _m_what: the text, _m_doFree: it is a copy of our own that must be given back.
   If there is no memory for the copy, _m_what stays NULL, and what() gives its own text */
exception::exception()
{
    _m_what = NULL;
    _m_doFree = 0;
}

exception::exception(const char *const &what)
{
    _m_what = (char *)malloc(strlen(what) + 1);
    if (_m_what != NULL)
        strcpy((char *)_m_what, what);
    _m_doFree = 1;
}

exception::exception(const exception &that)
{
    _m_doFree = that._m_doFree;
    if (_m_doFree) {
        _m_what = (char *)malloc(strlen(that._m_what) + 1);
        if (_m_what != NULL)
            strcpy((char *)_m_what, that._m_what);
    } else
        _m_what = that._m_what;
}

exception &exception::operator=(const exception &that)
{
    if (this != &that) {
        /* destroyed and made again in the same place */
        this->exception::~exception();
        this->exception::exception(that);
    }
    return *this;
}

exception::~exception()
{
    if (_m_doFree)
        free((char *)_m_what);
}

const char *exception::what() const
{
    if (_m_what != NULL)
        return _m_what;
    return "Unknown exception";
}

/* ---- bad_cast: dynamic_cast to a reference, and the object is no such thing */
bad_cast::bad_cast(const char *_Message)
    : exception(_Message)
{
}

bad_cast::bad_cast(const bad_cast &that)
    : exception(that)
{
}

bad_cast::~bad_cast()
{
}

/* ---- bad_typeid: typeid of what a null pointer points to */
bad_typeid::bad_typeid(const char *_Message)
    : exception(_Message)
{
}

bad_typeid::bad_typeid(const bad_typeid &that)
    : exception(that)
{
}

bad_typeid::~bad_typeid()
{
}

/* ---- __non_rtti_object: the pointer leads to no object, or to one without a description of its type */
__non_rtti_object::__non_rtti_object(const char *_Message)
    : bad_typeid(_Message)
{
}

__non_rtti_object::__non_rtti_object(const __non_rtti_object &that)
    : bad_typeid(that)
{
}

__non_rtti_object::~__non_rtti_object()
{
}
