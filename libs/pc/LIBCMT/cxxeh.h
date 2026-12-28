/* What the exception files of the C++ runtime share: the tables that the compiler writes for every function with try, catch or objects to destroy, and the runtime's own functions.
   Microsoft's own header for this does not ship with the compiler. The names of the types, of their fields and of the functions are Microsoft's: they stand in the library itself, in the records for
   the debugger. The names of the numbers and of the small macros (EH_..., HT_..., CT_..., TI_..., NLG_..., PER_...) stand nowhere in it. Of these the compiler's kit has one, EH_MAGIC_NUMBER1 (crt/src/exsup.inc).
   The others are, as far as is known, those of Microsoft's own header of later years, ehdata.h, which was not at hand; so that is not checked. What the numbers mean was read from
   the code that uses them. The comments are ours. */
#pragma once
#include <windows.h>
#include <eh.h>

#define EH_EXCEPTION_NUMBER     0xE06D7363      /* the code of every C++ exception: 'msc' with E0 in front */
#define EH_MAGIC_NUMBER1        0x19930520      /* the date that marks what this compiler family made; a table with another number is not ours */
#define EH_EXCEPTION_PARAMETERS 3
#define EH_EMPTY_STATE          -1              /* nothing to clean up */

#define EXCEPTION_UNWINDING     0x02            /* a flag of an exception: the system is ending functions (RtlUnwind) */
#define EXCEPTION_UNWIND        0x66            /* any of these flags: nobody searches any more, the handlers only clean up */
#define IS_UNWINDING(flags)     (((flags) & EXCEPTION_UNWIND) != 0)

#pragma pack(push, ehdata, 4)
#pragma warning(disable: 4200)                  /* tables without a fixed length at the end of a struct */

/* ---- the types of a program */
struct TypeDescriptor {                         /* one for each type that is thrown or caught: the same object that typeid gives (type_info, typinfo.cpp), so: */
    unsigned long hash;                         /* the address of type_info's virtual functions; nobody here reads it */
    void *spare;                                /* the readable name, once somebody has asked for it */
    char name[];                                /* the type's name as the linker has it */
};

struct PMD {                                    /* where a base class lies inside an object */
    int mdisp;                                  /* so many bytes from the start */
    int pdisp;                                  /* a virtual base: where the pointer to its table lies; -1: not virtual */
    int vdisp;                                  /* and where in that table */
};

/* ---- a throw */
typedef void (*_PMFN)(void);

typedef const struct _s_CatchableType {         /* one of the types as which a thrown object can be caught */
    unsigned int properties;                    /* CT_... */
    TypeDescriptor *pType;
    PMD thisDisplacement;
    int sizeOrOffset;
    _PMFN copyFunction;                         /* the copy constructor, or 0: copy the bytes */
} CatchableType;
#define CT_IsSimpleType         1               /* a number or a pointer */
#define CT_ByReferenceOnly      2
#define CT_HasVirtualBase       4

typedef const struct _s_CatchableTypeArray {
    int nCatchableTypes;
    CatchableType *arrayOfCatchableTypes[];
} CatchableTypeArray;

typedef const struct _s_ThrowInfo {
    unsigned int attributes;                    /* TI_... */
    _PMFN pmfnUnwind;                           /* the destructor of the thrown object */
    int (__cdecl *pForwardCompat)(...);
    CatchableTypeArray *pCatchableTypeArray;
} ThrowInfo;
#define TI_IsConst              1
#define TI_IsVolatile           2

struct EHExceptionRecord {                      /* an exception as the system carries it, when it is one of ours */
    DWORD ExceptionCode;
    DWORD ExceptionFlags;
    struct _EXCEPTION_RECORD *ExceptionRecord;
    PVOID ExceptionAddress;
    DWORD NumberParameters;
    struct EHParameters {
        DWORD magicNumber;
        void *pExceptionObject;
        ThrowInfo *pThrowInfo;                  /* 0 in `throw;`, which throws the last one again */
    } params;
};
#define PER_CODE(e)             ((e)->ExceptionCode)
#define PER_FLAGS(e)            ((e)->ExceptionFlags)
#define PER_IS_MSVC_EH(e)       ((e)->ExceptionCode == EH_EXCEPTION_NUMBER && (e)->NumberParameters == EH_EXCEPTION_PARAMETERS && (e)->params.magicNumber == EH_MAGIC_NUMBER1)
#define PER_IS_RETHROW(e)       (PER_IS_MSVC_EH(e) && (e)->params.pThrowInfo == NULL)

/* ---- a function */
typedef const struct _s_UnwindMapEntry {        /* leaving a state: what to run, and in which state one is then */
    int toState;
    void (*action)(void);
} UnwindMapEntry;

typedef const struct _s_HandlerType {           /* one catch */
    unsigned int adjectives;                    /* HT_... */
    TypeDescriptor *pType;                      /* 0 in catch (...) */
    int dispCatchObj;                           /* where in the frame the caught object goes, 0: nowhere */
    void *addressOfHandler;
} HandlerType;
#define HT_IsConst              1
#define HT_IsVolatile           2
#define HT_IsReference          8
#define HT_IsManaged            0x80000000      /* the catch block is one of managed code (__CxxExceptionFilter below); it gives the place for the object itself */
#define HT_IS_TYPE_ELLIPSIS(h)  ((h).pType == NULL || (h).pType->name[0] == '\0')      /* catch (...) */

typedef const struct _s_TryBlockMapEntry {      /* one try: the states inside it, and the states of its catch blocks */
    int tryLow;
    int tryHigh;
    int catchHigh;
    int nCatches;
    HandlerType *pHandlerArray;
} TryBlockMapEntry;

typedef const struct _s_FuncInfo {              /* the tables of one function; the compiler hands their address over in eax (__CxxFrameHandler) */
    unsigned int magicNumber : 29;              /* EH_MAGIC_NUMBER1 */
    unsigned int bbtFlags : 3;                  /* nobody here reads it */
    int maxState;                               /* how many states there are: 0 to maxState - 1 */
    UnwindMapEntry *pUnwindMap;                 /* one for each state */
    unsigned int nTryBlocks;
    TryBlockMapEntry *pTryBlockMap;             /* the inner try blocks stand before those around them */
    unsigned int nIPMapEntries;                 /* nobody here reads these two */
    void *pIPtoStateMap;
} FuncInfo;

struct EHRegistrationNode {                     /* the block of a function in the list that begins at fs:[0]; directly behind it lies the frame, where the function's ebp points */
    EHRegistrationNode *pNext;
    void *frameHandler;
    int state;                                  /* the function's own code writes it whenever an object is made or a try block begins,
                                                   and frame.cpp when it cleans up or runs a catch block; EH_EMPTY_STATE: nothing to destroy */
};

struct FrameInfo {                              /* the runtime keeps a list of the exceptions that are being handled, so that one of them is not destroyed while an outer catch block still needs it */
    void *pExceptionObject;
    FrameInfo *pNext;
};

#pragma pack(pop, ehdata)

/* what each thread keeps for itself (mtdll.h) */
#define __pSETranslator         ((_se_translator_function)_getptd()->_translator)
#define pFrameInfoChain         (*(FrameInfo **)&_getptd()->_pFrameInfoChain)
#define _pCurrentException      (*(EHExceptionRecord **)&_getptd()->_curexception)
#define _pCurrentExContext      (*(CONTEXT **)&_getptd()->_curcontext)
#define __ProcessingThrow       (_getptd()->_ProcessingThrow)   /* how many exceptions are on their way and not yet in a catch block */

/* ---- frame.cpp */
extern "C" EXCEPTION_DISPOSITION __cdecl __InternalCxxFrameHandler(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, CONTEXT *pContext, void *pDC, FuncInfo *pFuncInfo, int CatchDepth,
    EHRegistrationNode *pMarkerRN, BOOLEAN recursive);
extern "C" void __cdecl __FrameUnwindToState(EHRegistrationNode *pRN, void *pDC, FuncInfo *pFuncInfo, int targetState);
extern "C" void __cdecl __DestructExceptionObject(EHExceptionRecord *pExcept, BOOLEAN fThrowNotAllowed);

/* ---- trnsctrl.cpp: whatever touches the stack or fs:[0] */
void __stdcall _JumpToContinuation(void *target, EHRegistrationNode *pRN);
void __stdcall _CallMemberFunction0(void *pthis, void *pmfn);
void __stdcall _CallMemberFunction1(void *pthis, void *pmfn, void *pthat);
void __stdcall _CallMemberFunction2(void *pthis, void *pmfn, void *pthat, int val2);
void __stdcall _UnwindNestedFrames(EHRegistrationNode *pRN, EHExceptionRecord *pExcept);
TryBlockMapEntry *_GetRangeOfTrysToCheck(FuncInfo *pFuncInfo, int CatchDepth, int curState, unsigned int *pStart, unsigned int *pEnd);
FrameInfo *_CreateFrameInfo(FrameInfo *pFrameInfo, void *pExceptionObject);
BOOL IsExceptionObjectToBeDestroyed(void *pExceptionObject);
void _FindAndUnlinkFrame(FrameInfo *pFrameInfo);
void *_CallCatchBlock2(EHRegistrationNode *pRN, FuncInfo *pFuncInfo, void *handlerAddress, int CatchDepth, unsigned long NLGCode);
BOOL _CallSETranslator(EHExceptionRecord *pExcept, EHRegistrationNode *pRN, void *pContext, void *pDC, FuncInfo *pFuncInfo, int CatchDepth, EHRegistrationNode *pMarkerRN);

/* ---- lowhelpr.asm */
extern "C" void *__stdcall _CallSettingFrame(void *funclet, EHRegistrationNode *pRN, unsigned long dwInCode);
#define NLG_CATCH_ENTER         0x100           /* dwInCode, for the debugger: we go into a catch block, */
#define NLG_DESTRUCTOR_ENTER    0x103           /* or into the clean-up of a state */

/* ---- validate.cpp */
BOOL _ValidateRead(const void *data, unsigned int size = 1);
BOOL _ValidateWrite(void *data, unsigned int size = 1);
BOOL _ValidateExecute(FARPROC code);

/* ---- hooks.cpp */
void __cdecl _inconsistency(void);

/* ---- unhandld.cpp */
LONG WINAPI __CxxUnhandledExceptionFilter(LPEXCEPTION_POINTERS pPtrs);
