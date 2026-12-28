/* GUID_NULL, the identifier that means none: sixteen zeros. Microsoft's file has 182 identifiers; the program has only this one. */
#include <windows.h>
#define INITGUID
#include <guiddef.h>                                    /* once more: behind INITGUID, DEFINE_GUID is a definition */

DEFINE_GUID(GUID_NULL, 0x00000000, 0x0000, 0x0000, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00);
