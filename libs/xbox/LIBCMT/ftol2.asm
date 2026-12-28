; __ftol2: the number on top of the x87 becomes a 64-bit whole number in edx:eax, cut off towards zero. The compiler calls it for each (int)x, so the
; x87 may stay set to round to the nearest. Most likely hand-written in the original as well: the argument is on the x87. The PC's libcmt.lib has a
; member of this name, and its record says that the assembler made it. Written from the program's instructions; the published source does not have it.
LINE4   equ     1
        include runtime.inc

; On the stack (on a line of 16 bytes): esp+18h the number as a float, esp+10h the rounded 64-bit number, esp the rest
        CODESEG
_ftol2 proc
        push    ebp
        mov     ebp, esp
        sub     esp, 20h
        and     esp, -10h
        fld     st                      ; the number twice
        fst     dword ptr [esp + 18h]   ; its sign, as a float
        fistp   qword ptr [esp + 10h]   ; rounded to the nearest
        fild    qword ptr [esp + 10h]   ; and back, to see how far off that is
        mov     edx, dword ptr [esp + 18h]
        mov     eax, dword ptr [esp + 10h]
        test    eax, eax
        je      short zero_or_none
notzero::
        fsubp   st(1), st               ; number - rounded
        test    edx, edx
        jns     short positive
        fstp    dword ptr [esp]
        mov     ecx, dword ptr [esp]
        xor     ecx, 80000000h          ; negative: one too low if the rest is above zero
        add     ecx, 7fffffffh
        adc     eax, 0
        mov     edx, dword ptr [esp + 14h]
        adc     edx, 0
        jmp     short done
positive::
        fstp    dword ptr [esp]
        mov     ecx, dword ptr [esp]
        add     ecx, 7fffffffh          ; one too high if the rest is below zero
        sbb     eax, 0
        mov     edx, dword ptr [esp + 14h]
        sbb     edx, 0
        jmp     short done
zero_or_none::
        mov     edx, dword ptr [esp + 14h]
        test    edx, 7fffffffh          ; 0, or 8000000000000000h, which stands for "no such number"
        jne     short notzero
        fstp    dword ptr [esp + 18h]   ; take both numbers off the x87
        fstp    dword ptr [esp + 18h]
done::
        leave
        ret
_ftol2 endp
        end
