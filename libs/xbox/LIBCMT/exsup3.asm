; __except_handler3: gets every exception that happens in a C function with __try, asks its filters one after the other and goes to the first one that
; wants it. Most likely hand-written in the original as well: it runs pieces of other functions with their frame. The PC's libcmt.lib has a member of
; this name, and its record says that the assembler made it. Written from the program's instructions; the published source does not have it. In front
; of it stand the eight letters VC20XC00, by which debuggers know the handler. They are no code; as-numbers.tsv says so to judge.py.
;
; The block of a function (address in ebx): +0 the next block, +4 this handler, +8 the table, +0ch in which __try, +10h ebp of the function; -4: where
; the addresses of the exception and of the context stand (GetExceptionInformation)
; The table, 12 bytes for each __try: +0 the __try around it, +4 the filter (0: it is a __finally), +8 the __except or __finally part
LINE4   equ     1
        include runtime.inc
extern  _global_unwind2:proc
extern  _local_unwind2:proc
extern  _NLG_Notify:proc

UNWINDING       equ     6               ; in the flags of the exception: the way back has begun
DISPOSITION_CONTINUE    equ     0       ; go on where it happened
DISPOSITION_SEARCH      equ     1       ; not ours, ask the next one

        CODESEG
        db      'VC20XC00'
; (exception, block, context, not used)
_except_handler3 proc
        push    ebp
        mov     ebp, esp
        sub     esp, 8
        push    ebx
        push    esi
        push    edi
        push    ebp
        cld
        mov     ebx, [ebp + 12]
        mov     eax, [ebp + 8]
        test    dword ptr [eax + 4], UNWINDING
        jnz     unwind
        mov     [ebp - 8], eax          ; for GetExceptionInformation: the exception and the context
        mov     eax, [ebp + 16]
        mov     [ebp - 4], eax
        lea     eax, [ebp - 8]
        mov     [ebx - 4], eax
        mov     esi, [ebx + 12]
        mov     edi, [ebx + 8]
nexttry:
        cmp     esi, -1
        je      short notours
        lea     ecx, [esi + esi*2]
        mov     eax, [edi + ecx*4 + 4]
        or      eax, eax
        jz      short outward           ; a __finally has no filter
        push    esi
        push    ebp
        lea     ebp, [ebx + 16]         ; the filter runs with the frame of its function
        xor     ebx, ebx
        xor     ecx, ecx
        xor     edx, edx
        xor     esi, esi
        xor     edi, edi
        call    eax
        pop     ebp
        pop     esi
        mov     ebx, [ebp + 12]
        or      eax, eax
        jz      short outward
        js      short goon
        mov     edi, [ebx + 8]          ; it wants it: first all __finally parts further in
        push    ebx
        call    _global_unwind2
        add     esp, 4
        lea     ebp, [ebx + 16]
        push    esi
        push    ebx
        call    _local_unwind2
        add     esp, 8
        lea     ecx, [esi + esi*2]
        push    1
        mov     eax, [edi + ecx*4 + 8]
        call    _NLG_Notify
        mov     eax, [edi + ecx*4]
        mov     [ebx + 12], eax
        mov     eax, [edi + ecx*4 + 8]
        xor     ebx, ebx
        xor     ecx, ecx
        xor     edx, edx
        xor     esi, esi
        xor     edi, edi
        call    eax                     ; the __except part; it does not come back
outward:
        mov     edi, [ebx + 8]
        lea     ecx, [esi + esi*2]
        mov     esi, [edi + ecx*4]
        jmp     short nexttry
goon:
        mov     eax, DISPOSITION_CONTINUE
        jmp     short return
notours:
        mov     eax, DISPOSITION_SEARCH
        jmp     short return
unwind:
        push    ebp
        lea     ebp, [ebx + 16]
        push    -1
        push    ebx
        call    _local_unwind2
        add     esp, 8
        pop     ebp
        mov     eax, DISPOSITION_SEARCH
return:
        pop     ebp
        pop     edi
        pop     esi
        pop     ebx
        mov     esp, ebp
        pop     ebp
        ret
_except_handler3 endp

; (jump buffer): longjmp out of a function with __try: runs its __finally parts
_seh_longjmp_unwind@4 proc
        push    ebp
        mov     ecx, [esp + 8]
        mov     ebp, [ecx]
        mov     eax, [ecx + 28]         ; up to this __try
        push    eax
        mov     eax, [ecx + 24]         ; the block
        push    eax
        call    _local_unwind2
        add     esp, 8
        pop     ebp
        ret     4
_seh_longjmp_unwind@4 endp
        end
