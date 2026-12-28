/* Closes a handle of the kernel. (The reference: Xapi/handle.c.) */
#include "xapip.h"

BOOL WINAPI CloseHandle(HANDLE hObject)
{
    NTSTATUS Status;

    Status = NtClose(hObject);
    if ( NT_SUCCESS(Status) ) {
        return TRUE;
        }
    else {
        XapiSetLastNTError(Status);
        return FALSE;
        }
}

