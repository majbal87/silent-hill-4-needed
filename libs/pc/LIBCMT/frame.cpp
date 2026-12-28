// flags: /Zelp8 /W3 /GFy /DWIN32 /GB /Gi- /GS /Zc:wchar_t /Zc:forScope /DWIN32_LEAN_AND_MEAN /DNOSERVICE /D_MBCS /D_MB_MAP_DIRECT /D_CRTBLD /DWINHEAP /D_RTC /D_MT /O1 /GR /GX /d1Binl
/* C++ exceptions, the part that decides: is there a catch block for this exception in this function, what is destroyed on the way to it, and what becomes of the thrown object. Whatever touches the stack
   itself is in trnsctrl.cpp. The source does not ship with the compiler; written from the library's code. The names of functions, arguments, variables and types are Microsoft's, from the library and its
   records for the debugger; the order in the file and all comments are ours.

   How an exception goes. `throw` raises a system exception (throw.cpp). The system goes through the list in fs:[0] and asks the handler of each function; for C++ functions that is __InternalCxxFrameHandler.
   The compiler gives every point of a function a number, its state. A try block is a range of states, and a table says for each state what must be destroyed when it is left. If a catch block fits, CatchIt
   copies the object into its variable, ends the functions further in, destroys what was made in the try block, runs the catch block, and goes on behind it. */
#include "cxxeh.h"
#include <mtdll.h>
#include <string.h>
#include <stddef.h>

/* this file too makes sure that the filter in unhandld.cpp is in the program */
static void *pMyUnhandledExceptionFilter = &__CxxUnhandledExceptionFilter;

static void FindHandler(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, void *pDC, FuncInfo *pFuncInfo, BOOLEAN recursive, int CatchDepth, EHRegistrationNode *pMarkerRN);
static void FindHandlerForForeignException(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, void *pDC, FuncInfo *pFuncInfo, int curState, int CatchDepth, EHRegistrationNode *pMarkerRN);
static inline int TypeMatch(HandlerType *pCatch, CatchableType *pCatchable, ThrowInfo *pThrow);
static void CatchIt(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, void *pDC, FuncInfo *pFuncInfo, HandlerType *pCatch, CatchableType *pConv, TryBlockMapEntry *pEntry, int CatchDepth,
    EHRegistrationNode *pMarkerRN, BOOLEAN IsRethrow);
static void *CallCatchBlock(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, FuncInfo *pFuncInfo, void *handlerAddress, int CatchDepth, unsigned long NLGCode);
static void BuildCatchObject(EHExceptionRecord *pExcept, void *pRN, HandlerType *pCatch, CatchableType *pConv);
static void *AdjustPointer(void *pThis, const PMD &pmd);
static int ExFilterRethrow(EXCEPTION_POINTERS *pExPtrs);

/* The system asks a C++ function: do you take this exception, or, on the way back, clean up. CatchDepth: in how many of the function's catch blocks the exception began; pMarkerRN: the block of the guard that
   passed it on (trnsctrl.cpp); recursive: the translator threw it */
extern "C" EXCEPTION_DISPOSITION __cdecl __InternalCxxFrameHandler(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, void *pDC, FuncInfo *pFuncInfo, int CatchDepth,
    EHRegistrationNode *pMarkerRN, BOOLEAN recursive)
{
    if (pFuncInfo->magicNumber != EH_MAGIC_NUMBER1)
        _inconsistency();

    if (IS_UNWINDING(PER_FLAGS(pExcept))) {
        if (pFuncInfo->maxState != 0 && CatchDepth == 0)
            __FrameUnwindToState(pRN, pDC, pFuncInfo, EH_EMPTY_STATE);
        return ExceptionContinueSearch;
    }
    if (pFuncInfo->nTryBlocks != 0) {
        /* thrown by code of a later compiler: that one's own handler comes with the exception */
        if (PER_CODE(pExcept) == EH_EXCEPTION_NUMBER && pExcept->params.magicNumber > EH_MAGIC_NUMBER1 && pExcept->params.pThrowInfo->pForwardCompat != NULL)
            return (EXCEPTION_DISPOSITION)(*pExcept->params.pThrowInfo->pForwardCompat)(pExcept, pRN, pContext, pDC, pFuncInfo, CatchDepth, pMarkerRN, recursive);
        FindHandler(pExcept, pRN, pContext, pDC, pFuncInfo, recursive, CatchDepth, pMarkerRN);
    }
    return ExceptionContinueSearch;
}

/* Looks for a catch block of the function that fits. If one takes the exception for good, this does not come back */
static void FindHandler(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, void *pDC, FuncInfo *pFuncInfo, BOOLEAN recursive, int CatchDepth, EHRegistrationNode *pMarkerRN)
{
    BOOLEAN IsRethrow = FALSE;
    int curState = pRN->state;

    if (curState < EH_EMPTY_STATE || curState >= pFuncInfo->maxState)
        _inconsistency();

    if (PER_IS_RETHROW(pExcept)) {      /* `throw;` means the exception that is being handled */
        if (_pCurrentException == NULL)
            return;
        pExcept = _pCurrentException;
        pContext = _pCurrentExContext;
        IsRethrow = TRUE;
        if (!_ValidateRead(pExcept))
            _inconsistency();
        if (PER_IS_RETHROW(pExcept))
            _inconsistency();
    }

    if (PER_IS_MSVC_EH(pExcept)) {
        TryBlockMapEntry *pEntry;
        HandlerType *pCatch;
        CatchableType *const *ppCatchable;
        CatchableType *pCatchable;
        unsigned int curTry, end;
        int catches, catchables;

        for (pEntry = _GetRangeOfTrysToCheck(pFuncInfo, CatchDepth, curState, &curTry, &end); curTry < end; curTry++, pEntry++) {
            if (pEntry->tryLow > curState || curState > pEntry->tryHigh)
                continue;
            pCatch = pEntry->pHandlerArray;
            for (catches = pEntry->nCatches; catches > 0; catches--, pCatch++) {
                ppCatchable = pExcept->params.pThrowInfo->pCatchableTypeArray->arrayOfCatchableTypes;
                for (catchables = pExcept->params.pThrowInfo->pCatchableTypeArray->nCatchableTypes; catchables > 0; catchables--, ppCatchable++) {
                    pCatchable = *ppCatchable;
                    if (!TypeMatch(pCatch, pCatchable, pExcept->params.pThrowInfo))
                        continue;
                    CatchIt(pExcept, pRN, pContext, pDC, pFuncInfo, pCatch, pCatchable, pEntry, CatchDepth, pMarkerRN, IsRethrow);
                    goto NextTryBlock;  /* the catch block threw the same again */
                }
            }
NextTryBlock:;
        }
        if (recursive)
            __DestructExceptionObject(pExcept, TRUE);
    } else {
        if (!recursive)
            FindHandlerForForeignException(pExcept, pRN, pContext, pDC, pFuncInfo, curState, CatchDepth, pMarkerRN);
        else
            terminate();
    }
}

/* An exception that is not C++'s own (a bad address, a division by zero): the program's translator may make one of it, else only catch (...) takes it */
static void FindHandlerForForeignException(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, void *pDC, FuncInfo *pFuncInfo, int curState, int CatchDepth, EHRegistrationNode *pMarkerRN)
{
    TryBlockMapEntry *pEntry;
    unsigned int curTry, end;

    if (PER_CODE(pExcept) == STATUS_BREAKPOINT)         /* that is for the debugger */
        return;
    if (__pSETranslator != NULL) {
        if (_CallSETranslator(pExcept, pRN, pContext, pDC, pFuncInfo, CatchDepth, pMarkerRN))
            return;
    }

    for (pEntry = _GetRangeOfTrysToCheck(pFuncInfo, CatchDepth, curState, &curTry, &end); curTry < end; curTry++, pEntry++) {
        if (curState < pEntry->tryLow || curState > pEntry->tryHigh)
            continue;
        if (!HT_IS_TYPE_ELLIPSIS(pEntry->pHandlerArray[pEntry->nCatches - 1]))          /* catch (...) is always the last */
            continue;
        CatchIt(pExcept, pRN, pContext, pDC, pFuncInfo, &pEntry->pHandlerArray[pEntry->nCatches - 1], NULL, pEntry, CatchDepth, pMarkerRN, TRUE);
    }
}

/* Does this catch take the thrown object as this one of its types? */
static inline int TypeMatch(HandlerType *pCatch, CatchableType *pCatchable, ThrowInfo *pThrow)
{
    if (HT_IS_TYPE_ELLIPSIS(*pCatch))
        return TRUE;
    if (pCatch->pType != pCatchable->pType && strcmp(pCatch->pType->name, pCatchable->pType->name) != 0)
        return FALSE;
    return (!(pCatchable->properties & CT_ByReferenceOnly) || (pCatch->adjectives & HT_IsReference))
        && (!(pThrow->attributes & TI_IsConst) || (pCatch->adjectives & HT_IsConst))
        && (!(pThrow->attributes & TI_IsVolatile) || (pCatch->adjectives & HT_IsVolatile));
}

/* A destructor threw while an exception was on its way: C++ wants terminate(). What is not C++'s own goes on */
static int FrameUnwindFilter(EXCEPTION_POINTERS *pExPtrs)
{
    EHExceptionRecord *pExcept = (EHExceptionRecord *)pExPtrs->ExceptionRecord;

    switch (PER_CODE(pExcept)) {
    case EH_EXCEPTION_NUMBER:
        __ProcessingThrow = 0;
        terminate();
    default:
        return EXCEPTION_CONTINUE_SEARCH;
    }
}

/* Destroys objects of the function, from its state down to targetState */
extern "C" void __cdecl __FrameUnwindToState(EHRegistrationNode *pRN, void *pDC, FuncInfo *pFuncInfo, int targetState)
{
    int curState = pRN->state;

    __ProcessingThrow++;
    __try {
        while (curState != targetState) {
            if (curState <= EH_EMPTY_STATE || curState >= pFuncInfo->maxState)
                _inconsistency();
            int nxtState = pFuncInfo->pUnwindMap[curState].toState;
            __try {
                if (pFuncInfo->pUnwindMap[curState].action != NULL) {
                    pRN->state = nxtState;              /* first: if the destructor throws, it does not run again */
                    _CallSettingFrame((void *)pFuncInfo->pUnwindMap[curState].action, pRN, NLG_DESTRUCTOR_ENTER);
                }
            } __except (FrameUnwindFilter(GetExceptionInformation())) {
            }
            curState = nxtState;
        }
    } __finally {
        if (__ProcessingThrow > 0)
            __ProcessingThrow--;
    }
    if (curState != targetState)
        _inconsistency();
    pRN->state = curState;
}

/* The catch block is found: makes its variable, ends and destroys everything up to its try block, runs it, and goes on where it says. pConv: as which type, 0 for catch (...). Comes back only if the catch
   block threw the same exception again */
static void CatchIt(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, void *pDC, FuncInfo *pFuncInfo, HandlerType *pCatch, CatchableType *pConv, TryBlockMapEntry *pEntry, int CatchDepth,
    EHRegistrationNode *pMarkerRN, BOOLEAN IsRethrow)
{
    void *continuationAddress;

    if (pConv != NULL)
        BuildCatchObject(pExcept, pRN, pCatch, pConv);
    if (pMarkerRN == NULL)
        _UnwindNestedFrames(pRN, pExcept);
    else
        _UnwindNestedFrames(pMarkerRN, pExcept);
    __FrameUnwindToState(pRN, pDC, pFuncInfo, pEntry->tryLow);
    pRN->state = pEntry->tryHigh + 1;                   /* the first state of the catch blocks */
    continuationAddress = CallCatchBlock(pExcept, pRN, pContext, pFuncInfo, pCatch->addressOfHandler, CatchDepth, NLG_CATCH_ENTER);
    if (continuationAddress != NULL)
        _JumpToContinuation(continuationAddress, pRN);
}

/* Runs a catch block and keeps the books: which exception is being handled, and the end of the thrown object. -> where to go on, 0 if the catch block said `throw;` */
static void *CallCatchBlock(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, FuncInfo *pFuncInfo, void *handlerAddress, int CatchDepth, unsigned long NLGCode)
{
    EHExceptionRecord *pSaveException;
    CONTEXT *pSaveExContext;
    void *continuationAddress = handlerAddress;
    FrameInfo FrameInfo;
    BOOL ExceptionObjectDestroyed = FALSE;              /* nothing ever sets it; it is in Microsoft's code */
    void *saveESP = ((void **)pRN)[-1];                 /* the function keeps its esp there; the catch block may change it */
    struct FrameInfo *pFrameInfo;

    pFrameInfo = _CreateFrameInfo(&FrameInfo, pExcept->params.pExceptionObject);
    pSaveException = _pCurrentException;
    pSaveExContext = _pCurrentExContext;
    _pCurrentException = pExcept;
    _pCurrentExContext = pContext;

    __try {
        __try {
            continuationAddress = _CallCatchBlock2(pRN, pFuncInfo, handlerAddress, CatchDepth, NLGCode);
        } __except (ExFilterRethrow(GetExceptionInformation())) {
            /* `throw;`: out of the catch block, to the state in front of its try block */
            UnwindMapEntry *pUnwindMap = pFuncInfo->pUnwindMap;
            int cState = pRN->state;
            TryBlockMapEntry *pTryBlockMap = pFuncInfo->pTryBlockMap;

            for (unsigned int i = 0; i < pFuncInfo->nTryBlocks; i++) {
                if (cState > pTryBlockMap[i].tryHigh && cState <= pTryBlockMap[i].catchHigh) {
                    cState = pTryBlockMap[i].tryHigh + 1;
                    cState = pUnwindMap[cState].toState;
                    break;
                }
            }
            __FrameUnwindToState(pRN, NULL, pFuncInfo, cState);
            continuationAddress = NULL;
        }
    } __finally {
        ((void **)pRN)[-1] = saveESP;
        _FindAndUnlinkFrame(pFrameInfo);
        _pCurrentException = pSaveException;
        _pCurrentExContext = pSaveExContext;
        if (PER_IS_MSVC_EH(pExcept) && !ExceptionObjectDestroyed && continuationAddress != NULL && IsExceptionObjectToBeDestroyed(pExcept->params.pExceptionObject))
            __DestructExceptionObject(pExcept, (BOOLEAN)AbnormalTermination());
    }
    return continuationAddress;
}

/* Does the exception that comes out of a catch block come from `throw;`? */
static int ExFilterRethrow(EXCEPTION_POINTERS *pExPtrs)
{
    EHExceptionRecord *pExcept = (EHExceptionRecord *)pExPtrs->ExceptionRecord;

    if (PER_IS_RETHROW(pExcept))
        return EXCEPTION_EXECUTE_HANDLER;
    return EXCEPTION_CONTINUE_SEARCH;
}

/* Puts the thrown object into the catch block's variable. pRN: the function's block (or, for managed code, the place itself); pConv: as which type the object is taken */
static void BuildCatchObject(EHExceptionRecord *pExcept, void *pRN, HandlerType *pCatch, CatchableType *pConv)
{
    void **pCatchBuffer;

    if (HT_IS_TYPE_ELLIPSIS(*pCatch) || (pCatch->dispCatchObj == 0 && !(pCatch->adjectives & HT_IsManaged)))
        return;                         /* nothing to fill */
    if (pCatch->adjectives & HT_IsManaged)
        pCatchBuffer = (void **)pRN;
    else
        pCatchBuffer = (void **)((char *)pRN + sizeof(EHRegistrationNode) + pCatch->dispCatchObj);

    __try {
        if (pCatch->adjectives & HT_IsReference) {
            if (_ValidateRead(pExcept->params.pExceptionObject) && _ValidateWrite(pCatchBuffer)) {
                *pCatchBuffer = pExcept->params.pExceptionObject;
                *pCatchBuffer = AdjustPointer(*pCatchBuffer, pConv->thisDisplacement);
            } else
                _inconsistency();
        } else if (pConv->properties & CT_IsSimpleType) {
            if (_ValidateRead(pExcept->params.pExceptionObject) && _ValidateWrite(pCatchBuffer)) {
                memmove(pCatchBuffer, pExcept->params.pExceptionObject, pConv->sizeOrOffset);
                if (pConv->sizeOrOffset == sizeof(void *) && *pCatchBuffer != NULL)     /* a pointer: to the base class that the catch wants */
                    *pCatchBuffer = AdjustPointer(*pCatchBuffer, pConv->thisDisplacement);
            } else
                _inconsistency();
        } else if (pConv->copyFunction == NULL) {
            if (_ValidateRead(pExcept->params.pExceptionObject) && _ValidateWrite(pCatchBuffer))
                memmove(pCatchBuffer, AdjustPointer(pExcept->params.pExceptionObject, pConv->thisDisplacement), pConv->sizeOrOffset);
            else
                _inconsistency();
        } else {
            if (_ValidateRead(pExcept->params.pExceptionObject) && _ValidateWrite(pCatchBuffer) && _ValidateExecute((FARPROC)pConv->copyFunction)) {
                if (pConv->properties & CT_HasVirtualBase)
                    _CallMemberFunction2(pCatchBuffer, (void *)pConv->copyFunction, AdjustPointer(pExcept->params.pExceptionObject, pConv->thisDisplacement), 1);
                else
                    _CallMemberFunction1(pCatchBuffer, (void *)pConv->copyFunction, AdjustPointer(pExcept->params.pExceptionObject, pConv->thisDisplacement));
            } else
                _inconsistency();
        }
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        terminate();                    /* the copy constructor threw */
    }
}

/* Destroys the thrown object. fThrowNotAllowed: if its destructor throws, the program ends */
extern "C" void __cdecl __DestructExceptionObject(EHExceptionRecord *pExcept, BOOLEAN fThrowNotAllowed)
{
    if (pExcept != NULL && pExcept->params.pThrowInfo->pmfnUnwind != NULL) {
        __try {
            _CallMemberFunction0(pExcept->params.pExceptionObject, (void *)pExcept->params.pThrowInfo->pmfnUnwind);
        } __except (fThrowNotAllowed ? EXCEPTION_EXECUTE_HANDLER : EXCEPTION_CONTINUE_SEARCH) {
            terminate();
        }
    }
}

/* From a pointer to an object to a pointer to one of its base classes */
static void *AdjustPointer(void *pThis, const PMD &pmd)
{
    char *pRet = (char *)pThis + pmd.mdisp;

    if (pmd.pdisp >= 0) {               /* a virtual base: the object has a pointer to a table that says how far away it lies */
        pRet += *(ptrdiff_t *)(*(char **)((char *)pThis + pmd.pdisp) + pmd.vdisp);
        pRet += pmd.pdisp;
    }
    return pRet;
}

/* Is an exception on its way? (For std::uncaught_exception) */
bool __uncaught_exception()
{
    return __ProcessingThrow != 0;
}

/* ---- For managed code (.NET), which catches C++ exceptions in its own way and tells us so; that this is what they are for is our reading of the code. The linker leaves these functions out of the program. */

/* What they keep for one catch block, in a place that the caller gives */
struct ManagedFrame {                   /* the name is ours */
    FrameInfo frame;
    EHExceptionRecord *pSaveException;
    CONTEXT *pSaveExContext;
};
#define NOTHING_SAVED   (-1)

/* A catch block begins */
extern "C" int __cdecl __CxxRegisterExceptionObject(void *ppExcept, void *pStorage)
{
    FrameInfo *pFrameInfo = &((ManagedFrame *)pStorage)->frame;
    EHExceptionRecord **ppSaveException = &((ManagedFrame *)pStorage)->pSaveException;
    CONTEXT **ppSaveExContext = &((ManagedFrame *)pStorage)->pSaveExContext;
    EHExceptionRecord *pExcept;

    if (ppExcept != NULL && *(EHExceptionRecord **)ppExcept != NULL) {
        pExcept = *(EHExceptionRecord **)ppExcept;
        if (PER_IS_RETHROW(pExcept))
            pExcept = _pCurrentException;
        _CreateFrameInfo(pFrameInfo, pExcept->params.pExceptionObject);
        *ppSaveException = _pCurrentException;
        *ppSaveExContext = _pCurrentExContext;
        _pCurrentException = pExcept;
    } else {
        *ppSaveException = (EHExceptionRecord *)NOTHING_SAVED;
        *ppSaveExContext = (CONTEXT *)NOTHING_SAVED;
    }
    __ProcessingThrow--;
    if (__ProcessingThrow < 0)
        __ProcessingThrow = 0;
    return 1;
}

/* Is it `throw;`? */
extern "C" int __cdecl __CxxDetectRethrow(void *ppExcept)
{
    EHExceptionRecord *pExcept;

    if (ppExcept == NULL)
        return 0;
    pExcept = *(EHExceptionRecord **)ppExcept;
    if (PER_IS_RETHROW(pExcept))
        return 1;
    return 0;
}

/* The catch block is over */
extern "C" void __cdecl __CxxUnregisterExceptionObject(void *pStorage, int rethrow)
{
    ManagedFrame *pManaged = (ManagedFrame *)pStorage;

    if (pManaged->pSaveException != (EHExceptionRecord *)NOTHING_SAVED) {
        _FindAndUnlinkFrame(&pManaged->frame);
        if (!rethrow && PER_IS_MSVC_EH(_pCurrentException) && IsExceptionObjectToBeDestroyed(_pCurrentException->params.pExceptionObject))
            __DestructExceptionObject(_pCurrentException, TRUE);
        _pCurrentException = pManaged->pSaveException;
        _pCurrentExContext = pManaged->pSaveExContext;
    }
}

/* How much room pStorage needs */
extern "C" int __cdecl __CxxQueryExceptionSize(void)
{
    return sizeof(ManagedFrame);
}

/* Destroying one object, or an array, while an exception is on its way */
extern "C" void __cdecl __CxxCallUnwindDtor(void (__thiscall *pDtor)(void *), void *pThis)
{
    __try {
        (*pDtor)(pThis);
    } __except (FrameUnwindFilter(GetExceptionInformation())) {
    }
}

extern "C" void __cdecl __CxxCallUnwindVecDtor(void (__stdcall *pVecDtor)(void *, size_t, int, void (__thiscall *)(void *)), void *ptr, size_t size, int count, void (__thiscall *pDtor)(void *))
{
    __try {
        (*pVecDtor)(ptr, size, count, pDtor);
    } __except (FrameUnwindFilter(GetExceptionInformation())) {
    }
}

/* The filter of such a catch block: does it take the exception as pType? If so, the object goes to pBuildObj */
extern "C" int __cdecl __CxxExceptionFilter(void *ppExcept, void *pType, int adjectives, void *pBuildObj)
{
    EHExceptionRecord *pExcept;
    CatchableType *const *ppCatchable;
    CatchableType *pCatchable;
    int catchables;
    struct _s_HandlerType pCatch;

    if (ppExcept == NULL)
        return EXCEPTION_CONTINUE_SEARCH;
    pExcept = *(EHExceptionRecord **)ppExcept;
    if (pType == NULL || ((TypeDescriptor *)pType)->name[0] == '\0') {
        if (PER_IS_RETHROW(pExcept) && _pCurrentException == NULL)
            return EXCEPTION_CONTINUE_SEARCH;
        __ProcessingThrow++;
        return EXCEPTION_EXECUTE_HANDLER;
    }
    if (PER_IS_MSVC_EH(pExcept)) {
        if (pExcept->params.pThrowInfo == NULL) {
            if (_pCurrentException == NULL)
                return EXCEPTION_CONTINUE_SEARCH;
            pExcept = _pCurrentException;
        }
        pCatch.pType = (TypeDescriptor *)pType;
        pCatch.adjectives = adjectives | HT_IsManaged;
        ppCatchable = pExcept->params.pThrowInfo->pCatchableTypeArray->arrayOfCatchableTypes;
        for (catchables = pExcept->params.pThrowInfo->pCatchableTypeArray->nCatchableTypes; catchables > 0; catchables--, ppCatchable++) {
            pCatchable = *ppCatchable;
            if (TypeMatch(&pCatch, pCatchable, pExcept->params.pThrowInfo)) {
                __ProcessingThrow++;
                if (pBuildObj != NULL)
                    BuildCatchObject(pExcept, pBuildObj, &pCatch, pCatchable);
                return EXCEPTION_EXECUTE_HANDLER;
            }
        }
    }
    return EXCEPTION_CONTINUE_SEARCH;
}
