; _EH_prolog: the beginning of a C++ function that has something to clean up when an exception passes, for functions that are made small (/O1). The compiler puts the address of the
; function's own handler into eax and calls this instead of writing it all out.
; Hand-written in the original too (the record in the object says ML): it builds the frame of its caller. Its source does not ship with the compiler; written from the library's code.
        .386
        .model  flat, c
        .code
        assume  fs:nothing

; After it the caller's frame is: [ebp] the old ebp, [ebp - 4] the state (-1: nothing to clean up yet), [ebp - 8] the handler, [ebp - 12] the next block of fs:[0]
_EH_prolog proc
        push    -1
        push    eax
        mov     eax, fs:[0]
        push    eax
        mov     eax, [esp + 12]         ; where to go back; the old ebp goes into its place
        mov     fs:[0], esp
        mov     [esp + 12], ebp
        lea     ebp, [esp + 12]
        push    eax
        ret
_EH_prolog endp
        end
