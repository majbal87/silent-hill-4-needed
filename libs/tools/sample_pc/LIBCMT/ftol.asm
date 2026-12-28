; ftol.asm: the older helper that turns a float into a whole number, cutting off what stands behind the point: takes the number from the top of the floating-point stack, gives it in edx:eax.
; Its source does not ship with the compiler; written anew from the library's code, which was assembly in the original too (made with ML, by the record in the object). Only D3DX calls it, because an
; older compiler made D3DX; what our compiler makes calls _ftol2.
        .386p
        .387
_TEXT   segment dword public use32 'CODE'
        assume  cs:flat, ds:flat, ss:flat

        public  __ftol
__ftol  proc near
        local   old_control:word, new_control:word, result:qword

        fstcw   old_control
        fwait
        mov     ax, old_control
        or      ah, 0ch                 ; cut off, do not round
        mov     new_control, ax
        fldcw   new_control
        fistp   result
        fldcw   old_control
        mov     eax, dword ptr result
        mov     edx, dword ptr result + 4
        ret
__ftol  endp
_TEXT   ends
_DATA   segment dword public 'DATA'
_DATA   ends                            ; empty: the member has such a section too
        end
