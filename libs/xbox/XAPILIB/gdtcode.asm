; Puts another entry for code into the processor's table of segments (the second one, selector 8) and gives the old one back. In: the two halves of the new entry. Out: edx:eax the old one.
; Most likely in assembly in the original as well: sgdt, cli, sti and a jump that loads the code segment again. Only the program of the console's owner may do that; the library uses it at the start (0x17554f),
; and at the shutdown to set the old entry back. The name is ours.
;
; The far jump stands here as numbers: neither ml.exe nor the compiler's __asm can write a far jump to a fixed selector. The line in as-numbers.tsv says so to judge.py.
        .586p
_TEXT   segment byte public use32 'CODE'
        assume  cs:_TEXT, ds:nothing, ss:nothing
        public  _XapiSwapCodeSegment@8
_XapiSwapCodeSegment@8 proc near
        mov     ecx, [esp + 4]
        mov     edx, [esp + 8]
        sgdt    fword ptr [esp + 6]             ; the length into the upper half of the first argument, the address over the second
        mov     eax, [esp + 8]
        cli
        xchg    [eax + 8], ecx
        xchg    [eax + 12], edx
        sti
        db      0eah                            ; jmp far 8:reloaded
        dd      offset reloaded
        dw      8
reloaded:
        mov     eax, ecx
        ret     8
_XapiSwapCodeSegment@8 endp
_TEXT   ends
        end
