; The lowest bit that is set in a number. In: ecx the number (not 0). Out: eax the bit. Most likely in assembly in the original as well: nothing but one instruction of the processor, and the line of 16 bytes
; on which it stands. (The reference: Xapi/bitmapa.asm.)
        .586p
_TEXT   segment para public use32 'CODE'
        assume  cs:_TEXT
        public  @RtlFindFirstSetRightMember@4
@RtlFindFirstSetRightMember@4 proc near
        bsf     eax, ecx
        ret
@RtlFindFirstSetRightMember@4 endp
_TEXT   ends
        end
