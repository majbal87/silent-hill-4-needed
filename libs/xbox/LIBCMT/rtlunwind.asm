; RtlUnwind of the kernel, for callers that were built without knowing that it lies there. The linker takes such a jump from the kernel's list of functions; no compiler writes it.
        .586p
extern  __imp__RtlUnwind@16:dword

_TEXT   segment word public use32 'CODE'     ; on a line of 2 bytes
        assume  cs:_TEXT, ds:nothing
        public  _RtlUnwind@16
_RtlUnwind@16 proc near
        jmp     dword ptr ds:[__imp__RtlUnwind@16]
_RtlUnwind@16 endp
_TEXT   ends
        end
