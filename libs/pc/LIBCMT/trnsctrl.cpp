// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* C++ exceptions, the part that knows the processor: whatever changes the stack pointer, ebp or the list of blocks in fs:[0]. frame.cpp decides, this file does. The assembly is the original's own: it lies
   inside C++ functions, and no C++ text can say it. The source does not ship with the compiler; written from the library's code. The names of functions, arguments, variables and types are Microsoft's, from
   the library and its records for the debugger. */
#include "cxxeh.h"
#include <mtdll.h>
#include <setjmp.h>

#pragma warning(disable: 4731)                  /* assembly changes ebp: that is the purpose */

extern "C" void __stdcall RtlUnwind(void *TargetFrame, void *TargetIp, PEXCEPTION_RECORD ExceptionRecord, void *ReturnValue);

/* Two blocks that stand in the list only while other code runs. They begin like every block (the next one, its handler); what follows is for that handler */
struct CatchGuardRN {                           /* while a catch block runs */
    EHRegistrationNode *pNext;
    void *pFrameHandler;
    FuncInfo *pFuncInfo;
    EHRegistrationNode *pRN;                    /* the block of the function to which the catch block belongs */
    int CatchDepth;                             /* in how many catch blocks of that function we are */
};

struct TranslatorGuardRN {                      /* while the program's translator runs, which makes a C++ exception out of a system exception */
    EHRegistrationNode *pNext;
    void *pFrameHandler;
    FuncInfo *pFuncInfo;
    EHRegistrationNode *pRN;
    int CatchDepth;
    EHRegistrationNode *pMarkerRN;
    void *pContinue;                            /* if the translator throws and nobody in that function catches it: go on here, with this esp and ebp */
    void *ESP;
    void *EBP;
    BOOL DidUnwind;                             /* the way back has passed this block */
};

static EXCEPTION_DISPOSITION __cdecl CatchGuardHandler(EHExceptionRecord *pExcept, CatchGuardRN *pRN, void *pContext, void *);
static EXCEPTION_DISPOSITION __cdecl TranslatorGuardHandler(EHExceptionRecord *pExcept, TranslatorGuardRN *pRN, void *pContext, void *);

/* The catch block is done: on in the function that has it, at the place the catch block named, with that function's frame. Does not come back */
void __stdcall _JumpToContinuation(void *target, EHRegistrationNode *pRN)
{
    long targetEBP = (long)pRN + sizeof(EHRegistrationNode);

    __asm {
        mov     ebx, fs:[0]             // the first block in the list is the system's own (see _UnwindNestedFrames); nobody needs it any more
        mov     eax, [ebx]
        mov     fs:[0], eax
        mov     eax, target
        mov     ebx, pRN
        mov     esp, [ebx - 4]          // the function keeps its esp in front of its block
        mov     ebp, targetEBP
        jmp     eax
    }
}

/* Call a member function (a destructor, a copy constructor) of which only the address is known: `this` goes into ecx, both addresses leave the stack, and the rest of the arguments lies right */
__declspec(naked) void __stdcall _CallMemberFunction0(void *pthis, void *pmfn)
{
    __asm {
        pop     eax                     // where to go back
        pop     ecx                     // pthis
        xchg    eax, [esp]              // pmfn; the way back into its place
        jmp     eax
    }
}

__declspec(naked) void __stdcall _CallMemberFunction1(void *pthis, void *pmfn, void *pthat)
{
    __asm {
        pop     eax
        pop     ecx
        xchg    eax, [esp]
        jmp     eax
    }
}

__declspec(naked) void __stdcall _CallMemberFunction2(void *pthis, void *pmfn, void *pthat, int val2)
{
    __asm {
        pop     eax
        pop     ecx
        xchg    eax, [esp]
        jmp     eax
    }
}

/* End all functions between here and the one with this block: the system calls each handler once more, with the flag for the way back. The system takes their blocks out of the list, and also the one that it
   made itself when it called us; that one is still needed and goes in again.
   optimize("g", off), here and at _CallSETranslator: both functions go on at a label to which no jump in the text leads. The optimizer does not know that and would throw away what is only needed there. (That
   the original has it too is read off its code: nothing is kept from one statement to the next.) */
#pragma optimize("g", off)
void __stdcall _UnwindNestedFrames(EHRegistrationNode *pRN, EHExceptionRecord *pExcept)
{
    void *pReturnPoint;
    EHRegistrationNode *pDispatcherRN;

    __asm {
        mov     esi, fs:[0]
        mov     pDispatcherRN, esi
        mov     pReturnPoint, offset ReturnPoint
    }
    RtlUnwind(pRN, pReturnPoint, (PEXCEPTION_RECORD)pExcept, NULL);

ReturnPoint:
    PER_FLAGS(pExcept) &= ~EXCEPTION_UNWINDING;
    __asm {
        mov     edi, fs:[0]
        mov     ebx, pDispatcherRN
        mov     [ebx], edi
        mov     fs:[0], ebx
    }
}
#pragma optimize("", on)

/* The handler of every C++ function: the function's own few instructions put the address of its tables into eax and jump here. eax must be fetched
   before anything else changes it, so the beginning is written by hand, and with it the end */
extern "C" __declspec(naked) EXCEPTION_DISPOSITION __cdecl __CxxFrameHandler(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, void *pContext, void *pDC)
{
    FuncInfo *pFuncInfo;
    EXCEPTION_DISPOSITION result;

    __asm {
        push    ebp
        mov     ebp, esp
        sub     esp, __LOCAL_SIZE
        push    ebx
        push    esi
        push    edi
        cld
        mov     pFuncInfo, eax
    }
    result = __InternalCxxFrameHandler(pExcept, pRN, (CONTEXT *)pContext, pDC, pFuncInfo, 0, NULL, FALSE);
    __asm {
        pop     edi
        pop     esi
        pop     ebx
        mov     eax, result
        mov     esp, ebp
        pop     ebp
        ret     0
    }
}

/* longjmp out of a C++ function: its objects are destroyed, down to the state that setjmp wrote down */
extern "C" void __stdcall __CxxLongjmpUnwind(_JUMP_BUFFER *jbuf)
{
    __FrameUnwindToState((EHRegistrationNode *)jbuf->Registration, NULL, (FuncInfo *)jbuf->UnwindData[0], jbuf->TryLevel);
}

/* An exception comes out of a catch block: the function with the catch block looks for another one, further out than those it is in */
static EXCEPTION_DISPOSITION __cdecl CatchGuardHandler(EHExceptionRecord *pExcept, CatchGuardRN *pRN, void *pContext, void *)
{
    __asm cld
    return __InternalCxxFrameHandler(pExcept, pRN->pRN, (CONTEXT *)pContext, NULL, pRN->pFuncInfo, pRN->CatchDepth, (EHRegistrationNode *)pRN, FALSE);
}

/* The translator has thrown: that function looks for a catch block for the new exception. If none takes it (or the catch block throws it again), we go back into _CallSETranslator, and the system asks the
   functions further out about the first exception */
static EXCEPTION_DISPOSITION __cdecl TranslatorGuardHandler(EHExceptionRecord *pExcept, TranslatorGuardRN *pRN, void *pContext, void *)
{
    __asm cld
    if (IS_UNWINDING(PER_FLAGS(pExcept))) {
        pRN->DidUnwind = TRUE;
        return ExceptionContinueSearch;
    }
    __InternalCxxFrameHandler(pExcept, pRN->pRN, (CONTEXT *)pContext, NULL, pRN->pFuncInfo, pRN->CatchDepth, pRN->pMarkerRN, TRUE);
    if (!pRN->DidUnwind)
        _UnwindNestedFrames((EHRegistrationNode *)pRN, pExcept);
    __asm {
        mov     ebx, pRN                // back into _CallSETranslator
        mov     esp, [ebx]TranslatorGuardRN.ESP
        mov     ebp, [ebx]TranslatorGuardRN.EBP
        jmp     [ebx]TranslatorGuardRN.pContinue
    }
    return ExceptionContinueSearch;     // never comes here
}

/* Which entries of the table of try blocks can have the right catch block. From inside a catch block (CatchDepth of them, one in the other) only those that lie around the outermost one count. Gives the
   first, and the numbers of the first and of the one behind the last. The table goes from the inside out */
TryBlockMapEntry *_GetRangeOfTrysToCheck(FuncInfo *pFuncInfo, int CatchDepth, int curState, unsigned int *pStart, unsigned int *pEnd)
{
    TryBlockMapEntry *pEntry = pFuncInfo->pTryBlockMap;
    unsigned int start = pFuncInfo->nTryBlocks;
    unsigned int end = start;
    unsigned int end1 = end;

    while (CatchDepth >= 0) {
        if (start == -1)
            _inconsistency();
        start--;
        if ((pEntry[start].tryHigh < curState && curState <= pEntry[start].catchHigh) || start == -1) {
            CatchDepth--;
            end = end1;
            end1 = start;
        }
    }
    *pStart = ++start;
    *pEnd = end;
    if (end > pFuncInfo->nTryBlocks || start > end)
        _inconsistency();
    return &pEntry[start];
}

/* ---- the list of the exceptions that are being handled */
FrameInfo *_CreateFrameInfo(FrameInfo *pFrameInfo, void *pExceptionObject)
{
    pFrameInfo->pExceptionObject = pExceptionObject;
    pFrameInfo->pNext = pFrameInfoChain;
    pFrameInfoChain = pFrameInfo;
    return pFrameInfo;
}

/* no if somebody further out still handles the same object */
BOOL IsExceptionObjectToBeDestroyed(void *pExceptionObject)
{
    FrameInfo *pFrameInfo;

    for (pFrameInfo = pFrameInfoChain; pFrameInfo != NULL; pFrameInfo = pFrameInfo->pNext) {
        if (pFrameInfo->pExceptionObject == pExceptionObject)
            return FALSE;
    }
    return TRUE;
}

void _FindAndUnlinkFrame(FrameInfo *pFrameInfo)
{
    if (pFrameInfo == pFrameInfoChain) {
        pFrameInfoChain = pFrameInfo->pNext;
        return;
    }
    for (FrameInfo *p = pFrameInfoChain; p->pNext != NULL; p = p->pNext) {
        if (pFrameInfo == p->pNext) {
            p->pNext = pFrameInfo->pNext;
            return;
        }
    }
    _inconsistency();
}

/* Runs a catch block, with a guard in the list for what it throws. Gives back where the function goes on */
void *_CallCatchBlock2(EHRegistrationNode *pRN, FuncInfo *pFuncInfo, void *handlerAddress, int CatchDepth, unsigned long NLGCode)
{
    CatchGuardRN CGRN = { NULL, (void *)CatchGuardHandler, pFuncInfo, pRN, CatchDepth + 1 };
    void *continuationAddress;

    __asm {
        mov     eax, fs:[0]
        mov     CGRN.pNext, eax
        lea     eax, CGRN
        mov     fs:[0], eax
    }
    continuationAddress = _CallSettingFrame(handlerAddress, pRN, NLGCode);
    __asm {
        mov     eax, CGRN.pNext
        mov     fs:[0], eax
    }
    return continuationAddress;
}

/* Lets the program's translator (_set_se_translator) make a C++ exception out of a system exception. It does that by throwing; then TranslatorGuardHandler takes over, and either a catch block runs and we
   never come back, or we come back to ExceptionContinuation. -> TRUE if the translator threw */
#pragma optimize("g", off)
BOOL _CallSETranslator(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, void *pContext, void *pDC, FuncInfo *pFuncInfo, int CatchDepth, EHRegistrationNode *pMarkerRN)
{
    TranslatorGuardRN TGRN = { NULL, (void *)TranslatorGuardHandler, pFuncInfo, pRN, CatchDepth, pMarkerRN, NULL, NULL, NULL, FALSE };
    BOOL DidTranslate;
    _EXCEPTION_POINTERS pointers;

    __asm {
        mov     TGRN.pContinue, offset ExceptionContinuation
        mov     TGRN.ESP, esp
        mov     TGRN.EBP, ebp
        mov     eax, fs:[0]
        mov     TGRN.pNext, eax
        lea     eax, TGRN
        mov     fs:[0], eax
    }
    DidTranslate = TRUE;
    pointers.ExceptionRecord = (PEXCEPTION_RECORD)pExcept;
    pointers.ContextRecord = (PCONTEXT)pContext;
    __pSETranslator(PER_CODE(pExcept), &pointers);
    DidTranslate = FALSE;               // it came back like any function: it did not want this exception

ExceptionContinuation:
    if (TGRN.DidUnwind) {               /* a catch block took the translator's exception and threw it again: our guard is out of the list already */
        __asm {
            mov     ebx, fs:[0]         // the system's block for the translator's exception: what comes behind it...
            mov     eax, [ebx]
            mov     ebx, TGRN.pNext     // ... goes behind the block that was the first when we began, and that one is the first again
            mov     [ebx], eax
            mov     fs:[0], ebx
        }
    } else {
        __asm {
            mov     eax, TGRN.pNext
            mov     fs:[0], eax
        }
    }
    return DidTranslate;
}
#pragma optimize("", on)
