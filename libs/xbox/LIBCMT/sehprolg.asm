; __SEH_prolog and __SEH_epilog: what each C function with __try calls at its beginning and end, so that it need not carry these instructions itself.
; Most likely hand-written in the original as well: they build the frame of their caller. The PC's libcmt.lib has a member of this name, and its
; record says that the assembler made it. Written from the program's instructions; the published source does not have them.
LINE4   equ     1
        include runtime.inc
extern  _except_handler3:proc

        CODESEG
; On the stack: the bytes for the function's variables, then the address of its exception table. Afterwards ebp stands behind the block that the
; handler wants:
;   ebp-18h esp, -14h what happened, -10h the block of the caller, -0ch the handler, -8 the table, -4 in which __try we are (-1: in none)
_SEH_prolog proc
        push    offset _except_handler3
        mov     eax, fs:[0]
        push    eax
        mov     eax, [esp + 16]         ; the bytes for variables
        mov     [esp + 16], ebp
        lea     ebp, [esp + 16]
        sub     esp, eax
        push    ebx
        push    esi
        push    edi
        mov     eax, [ebp - 8]          ; where to go back to
        mov     [ebp - 24], esp
        push    eax
        mov     eax, [ebp - 4]          ; the table
        mov     dword ptr [ebp - 4], -1
        mov     [ebp - 8], eax
        lea     eax, [ebp - 16]
        mov     fs:[0], eax             ; from here on exceptions come to this block
        ret
_SEH_prolog endp

; Takes the block off again, gives ebx, esi, edi and ebp back and returns to the function, which then only has its ret left. Does not touch eax
_SEH_epilog proc
        mov     ecx, [ebp - 16]
        mov     fs:[0], ecx
        pop     ecx                     ; where to go back to
        pop     edi
        pop     esi
        pop     ebx
        leave
        push    ecx
        ret
_SEH_epilog endp
        end
