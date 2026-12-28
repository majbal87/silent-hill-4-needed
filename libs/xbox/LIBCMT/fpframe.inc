; The frame of the mathematical functions that are called over a table (87cintr.asm makes it, 87cdisp.asm, 87tran.asm and 87fsinh.asm work in it; ebp
; stands on it), and that table. The names are ours.
NUMBER  equ     <[ebp - 2d0h]>          ; the result as a double, to see whether it fits
NUMBERH equ     <[ebp - 2cah]>          ; its upper 16 bits: sign, exponent
HOW     equ     <[ebp - 2c8h]>          ; bit 0: the arguments are stored in EXC already; bit 1: there are two
FCW     equ     <[ebp - 0a4h]>          ; the caller's control word
OURCW   equ     <[ebp - 0a2h]>          ; the one the function runs with
FSW     equ     <[ebp - 0a0h]>          ; the status word
FSWH    equ     <[ebp - 9fh]>           ; its upper byte, which says how two numbers compare
LDOUBLE equ     <[ebp - 9eh]>           ; room for a number of 80 bits
QUIET   equ     <[ebp - 97h]>           ; its byte with the bit (40h) that makes "no number" a quiet one
DESCR   equ     <[ebp - 94h]>           ; the table of the function
ERRTYPE equ     <[ebp - 90h]>           ; what went wrong: 1 _DOMAIN, 2 _SING, 3 _OVERFLOW, 4 _UNDERFLOW, 7 the argument was no number already, 8 not exact; 0 nothing; -1: look whether the result is too large, -2: or too small
EXC     equ     <[ebp - 8eh]>           ; the struct _exception of math.h for _87except: what went wrong
EXCNAME equ     <[ebp - 8ah]>           ;   the name of the function
EXCARG1 equ     <[ebp - 86h]>           ;   the arguments
EXCARG2 equ     <[ebp - 7eh]>
EXCRET  equ     <[ebp - 76h]>           ;   the result
; In cl and ch: the signs of the numbers.
; The table of a function: +0 the length of its name, +1 the name, +0dh how many numbers it takes, +0eh its number as in fpieee.h, from +10h on where
; to go: for an ordinary number, zero, no number, infinite
