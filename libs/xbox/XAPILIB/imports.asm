; The jumps to the kernel. A C file that calls a kernel function without __declspec(dllimport) calls such a jump. In the original no source file held them: they come out of the list of the
; kernel's functions (xboxkrnl.lib), one for each name, and the linker puts them at the end of the library. They are written here in assembly because the compiler never makes them.
        .586p
_TEXT   segment word public use32 'CODE'               ; on even addresses, as in the program
        assume  cs:_TEXT, ds:nothing

jump    macro   name:req
        extern  __imp_&name:dword
        public  name
name    proc    near
        jmp     dword ptr ds:[__imp_&name]
name    endp
        endm

        jump    _ExQueryNonVolatileSetting@20
        jump    _XcSHAUpdate@12
        jump    _XcSHAInit@4
        jump    _XcSHAFinal@8
        jump    _XcHMAC@28
        jump    _DbgPrint
_TEXT   ends
        end
