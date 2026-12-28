; The frame of the runtime's older kind of mathematical function (exp, log, sin ... through a table), as 87disp.asm and 87tran.asm use it; ebp stands on it. Members of the library that this program does not
; have (_cintrindisp1 and its like) make it. The names are ours; the Xbox part has the whole frame, ../../xbox/LIBCMT/fpframe.inc.
CALLER_CW       equ     <[ebp - 0a4h]>          ; the caller's control word
OUR_CW          equ     <[ebp - 0a2h]>          ; the one the function runs with
STATUS          equ     <[ebp - 0a0h]>          ; the status word of the x87
STATUS_HIGH     equ     <[ebp - 9fh]>           ; its upper byte: how two numbers compare, what kind of number fxam found
LDOUBLE         equ     <[ebp - 9eh]>           ; room for a number of 80 bits
LDOUBLE_QUIET   equ     <[ebp - 97h]>           ; its byte with the bit (40h) that tells the quiet kind of "no number" from the signalling one
FUNCTION        equ     <[ebp - 94h]>           ; the table of the function
ERROR_KIND      equ     <[ebp - 90h]>           ; ERR_..., 0: nothing. LOOK_...: the result must be looked at first
LOOK_SMALL      equ     -2                      ; the result may be too large or too small for a double

; The table of a function
FUNCTAB struct
name_length     db      ?
func_name       db      12 dup (?)
arguments       db      ?                       ; how many numbers it takes
number          db      ?                       ; the function's number in fpieee.h
unused          db      ?
to_normal       dd      ?                       ; where to go: for an ordinary number
to_zero         dd      ?                       ;   for zero
to_nan          dd      ?                       ;   for no number
to_infinite     dd      ?                       ;   for an infinite one
FUNCTAB ends
OP_SQRT         equ     5
OP_EXP          equ     20
