; pow, acos and the like come here when something went wrong: fills the struct _exception of math.h on the stack and calls _87except.
; Written from the program's instructions; the published source does not have it. Most likely hand-written in the original as well: the numbers come
; and go on the x87, which no C routine does. The names of the labels are ours, those of the routines come from patterns in Ghidra or are ours (see
; places.tsv).
        include runtime.inc
extern  _87except:proc
public  _startOneArgErrorHandling
public  _startTwoArgErrorHandling

        CODESEG
; In: eax the kind of error (math.h; 7 and 8: 87except.c), ecx the name of the function, edx its number (fpieee.h), st the result. On the stack behind
; the return address: the caller's control word, the return address of the function, its arguments. Out: st the result, which _87except may have
; changed; the control word is set again
_startTwoArgErrorHandling proc
        push    ebp
        mov     ebp, esp
        add     esp, -20h
        mov     dword ptr [ebp - 20h], eax ; the kind of error; the struct begins here
        mov     eax, dword ptr [ebp + 18h]
        mov     dword ptr [ebp - 10h], eax ; the second number
        mov     eax, dword ptr [ebp + 1ch]
        mov     dword ptr [ebp - 0ch], eax
        jmp     short common
_startTwoArgErrorHandling endp

_startOneArgErrorHandling proc
        push    ebp
        mov     ebp, esp
        add     esp, -20h
        mov     dword ptr [ebp - 20h], eax
common::
        fstp    qword ptr [ebp - 8]     ; the result
        mov     dword ptr [ebp - 1ch], ecx ; the name of the function
        mov     eax, dword ptr [ebp + 10h]
        mov     ecx, dword ptr [ebp + 14h]
        mov     dword ptr [ebp - 18h], eax ; the first number
        mov     dword ptr [ebp - 14h], ecx
        lea     eax, [ebp + 8]
        lea     ecx, [ebp - 20h]
        push    eax
        push    ecx
        push    edx                     ; the number of the function
        call    _87except               ; it may put another result in
        add     esp, 0ch
        fld     qword ptr [ebp - 8]
        cmp     word ptr [ebp + 8], 27fh
        je      short cw_right
        fldcw   word ptr [ebp + 8]
cw_right::
        leave
        ret
_startOneArgErrorHandling endp
        end
