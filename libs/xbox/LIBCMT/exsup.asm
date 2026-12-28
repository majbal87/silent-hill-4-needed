; Running the __finally parts on the way out of functions with __try. Most likely hand-written in the original as well: they use the list of blocks in
; fs:[0] and the frames of other functions. The PC's libcmt.lib has a member of this name, and its record says that the assembler made it. Written
; from the program's instructions; the published source does not have them. What a block and a table hold: see exsup3.asm
LINE4   equ     1
        include runtime.inc
extern  RtlUnwind@16:near

UNWINDING       equ     6
TRYLEVEL_NONE   equ     -1

        .data
; for debuggers that step over a jump which is not in the text: a mark, where it goes, why, and the frame
public  _NLG_Destination
_NLG_Destination dd     19930520h, 0, 0, 0

        CODESEG
; (block): ends all functions that were called from the one with this block
_global_unwind2 proc
        push    ebp
        mov     ebp, esp
        push    ebx
        push    esi
        push    edi
        push    ebp
        push    0
        push    0
        push    offset back
        push    dword ptr [ebp + 8]
        call    RtlUnwind@16
back:
        pop     ebp
        pop     edi
        pop     esi
        pop     ebx
        mov     esp, ebp
        pop     ebp
        ret
_global_unwind2 endp

; The handler of _local_unwind2 itself: gets an exception that happens in a __finally part while it runs.
; (exception, block, context, where to write the block to go on with)
_unwind_handler proc
        mov     ecx, [esp + 4]
        test    dword ptr [ecx + 4], UNWINDING
        mov     eax, 1                  ; not ours
        jz      short uh_return
        mov     eax, [esp + 8]
        mov     edx, [esp + 16]
        mov     [edx], eax
        mov     eax, 3                  ; two at once
uh_return:
        ret
_unwind_handler endp

; (block, stop): runs the __finally parts of one function from the inside out, up to the __try with the number stop
_local_unwind2 proc
        push    ebx
        push    esi
        push    edi
        mov     eax, [esp + 16]
        push    eax
        push    -2
        push    offset _unwind_handler
        push    dword ptr fs:[0]
        mov     fs:[0], esp
nexttry:                                ; eax the block, ebx its table, esi the number of the __try; the place for the next one is written back before each part runs
        mov     eax, [esp + 32]
        mov     ebx, [eax + 8]
        mov     esi, [eax + 12]
        cmp     esi, TRYLEVEL_NONE
        je      short done
        cmp     esi, [esp + 36]
        je      short done
        lea     esi, [esi + esi*2]
        mov     ecx, [ebx + esi*4]
        mov     [esp + 8], ecx
        mov     [eax + 12], ecx
        cmp     dword ptr [ebx + esi*4 + 4], 0
        jne     short notfinally        ; it has a filter, so it is an __except
        push    101h
        mov     eax, [ebx + esi*4 + 8]
        call    _NLG_Notify
        call    dword ptr [ebx + esi*4 + 8]
notfinally:
        jmp     short nexttry
done:
        pop     dword ptr fs:[0]
        add     esp, 12
        pop     edi
        pop     esi
        pop     ebx
        ret
_local_unwind2 endp

; Returns 1 if the __finally part that asks runs because of an exception or a jump, 0 if its __try came to its end (AbnormalTermination in C)
_abnormal_termination proc
        xor     eax, eax
        mov     ecx, fs:[0]
        cmp     dword ptr [ecx + 4], offset _unwind_handler
        jne     short at_done
        mov     edx, [ecx + 12]
        mov     edx, [edx + 12]
        cmp     [ecx + 8], edx
        jne     short at_done
        mov     eax, 1
at_done:
        ret
_abnormal_termination endp

; Tell the debugger where a jump goes. eax: where to, on the stack: why; the first one has the frame in ecx, the second one in the function's
; argument
_NLG_Notify1 proc
        push    ebx
        push    ecx
        mov     ebx, offset _NLG_Destination
        jmp     short NLG_Common
_NLG_Notify1 endp

_NLG_Notify proc
        push    ebx
        push    ecx
        mov     ebx, offset _NLG_Destination
        mov     ecx, [ebp + 8]
NLG_Common::
        mov     [ebx + 8], ecx
        mov     [ebx + 4], eax
        mov     [ebx + 12], ebp
        pop     ecx
        pop     ebx
        ret     4
_NLG_Notify endp
        end
