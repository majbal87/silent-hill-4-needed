/* What the file routines take from the system. */
DWORD __stdcall SetFilePointer(HANDLE, long, long *, DWORD);
int __stdcall WriteFile(HANDLE, const void *, DWORD, DWORD *, void *);
int __stdcall FlushFileBuffers(HANDLE);
int __stdcall CloseHandle(HANDLE);
#define NO_ERROR 0
#define FILE_END 2
