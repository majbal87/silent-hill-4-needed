; The entrances of sinh, cosh and tanh (their bodies: 87fsinh.asm): for C, and for the compiler's own calls with the number on the x87.
; Written from the program's instructions; the published source does not have it. Most likely hand-written in the original as well: the numbers come
; and go on the x87, which no C routine does. The names of the labels are ours, those of the routines come from patterns in Ghidra or are ours (see
; places.tsv).
LINE4   equ     1
        include runtime.inc
extern  _ctrandisp1:near
extern  _cintrindisp1:near
extern  _sinhtable:byte
extern  _coshtable:byte
extern  _tanhtable:byte
public  sinh
public  cosh
public  tanh
public  _CIsinh
public  _CIcosh
public  _CItanh

        CODESEG
sinh proc
        mov     edx, offset _sinhtable
c_go::
        jmp     _ctrandisp1
cosh::
        mov     edx, offset _coshtable
        jmp     short c_go
tanh::
        mov     edx, offset _tanhtable
        jmp     short c_go

sinh endp

_CIsinh proc
        mov     edx, offset _sinhtable
ci_go::
        jmp     _cintrindisp1
_CIcosh::
        mov     edx, offset _coshtable
        jmp     short ci_go
_CItanh::
        mov     edx, offset _tanhtable
        jmp     short ci_go
_CIsinh endp
        end
