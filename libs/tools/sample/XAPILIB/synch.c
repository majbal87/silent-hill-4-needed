/* Waiting for an object of the kernel. */
typedef void *HANDLE;
typedef unsigned long DWORD;
typedef int BOOL;
#define FALSE 0

DWORD __stdcall WaitForSingleObjectEx(HANDLE hHandle, DWORD dwMilliseconds, BOOL bAlertable);

DWORD __stdcall WaitForSingleObject(HANDLE hHandle, DWORD dwMilliseconds)
{
    return WaitForSingleObjectEx(hHandle, dwMilliseconds, FALSE);
}
