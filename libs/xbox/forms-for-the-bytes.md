# What is worded for the bytes in the Xbox library sources

Dec 27, 2026. For whoever asks: "How many of the library functions that match are natural source, and how many only give the right bytes? And what is assembly?" The same page about the game's own part: `docs/xbox/forms-for-the-bytes.md` in the game's repository.

A function *matches* when the compiler of 2003 turns our text into the same bytes as the program. Often several wordings would do. Sometimes only one does, and it is odd. The full list, one line for each function, helper or file: [forms-for-the-bytes.tsv](forms-for-the-bytes.tsv). At the place itself a comment says so, mostly with the words "for the compiler and our guess".

## In short
- **All 1,820 functions match. 32 of them rest on a trick** (1.8 %): a form that the bytes need and that nobody would write for themselves. 16 of the 32 hang on one single word, the `volatile` in `F2I`, which turns a float into a whole number (`D3DX8/tex`). Two more tricks change no byte of a function, only the order of variables or functions.
- **No function is hidden in assembly or in numbers.** 174 functions and helpers have assembly. For 12 a public source proves that the original was assembly, for 134 the instructions speak for it, for 20 it is only our inference, for one it is not known, and 7 are jumps that the linker makes.

`grep -v '^#' libs/xbox/forms-for-the-bytes.tsv | cut -f1 | sort | uniq -c` counts the kinds again:

| Kind | Lines | What it is |
|---|---|---|
| trick | 18 | needed for the bytes, and nobody would write it so |
| forced | 14 | `__forceinline` on a small function that the compiler would call otherwise |
| ordinary | 32 | plain wording, but it was the bytes that chose it among others just as plain |
| shown | 14 | odd, and the program itself has the odd thing |
| memory | 10 | variables that nobody reads, put where the program has them, or known by their size only |
| assembly | 125 | 94 functions and helpers in C and C++ files, one line each; 31 `.asm` files, one line each |

## The tricks: 18
For each the plainest text was compiled, and each time something was not right (last column of the list):
- **The bytes are others, for the plainest text and for at least one more plain text (10):** Allocate, Get1PoleLoPass, OHCD_FollowSoundClock, SetMaterialPower, SetExternalPortWithHub, StepShiftRegister, EnableAudioStream, DecodeMovedPicture (thousands of texts), the two macros, SetFilePointer.
- **The bytes are others, but only the plainest text was tried (5):** CaptureAfterSwap, RtlpRemoveFreeBlock, LazySetFog, CDevice::Init (one set of plain names), F2I (on the PC, where the same word stands, 16 other texts were tried).
- **The bytes of the functions are right without the trick, but something lies elsewhere than in the program (2):** the names in `capture.cpp` (the variables; four plain names tried), SwizzleJob (the order of two functions).
- **Without the word the bytes are others; with the function in a file of its own they are right, but the order of the functions is not (1):** D3DDevice_SetRenderStateNotInline.

None of this shows that no plain text exists.

| Where | What stands there | What it stands for |
|---|---|---|
| `D3D8/capture.cpp`, CaptureAfterSwap | Both ways of a question give the same number. The question is made up | The program shows that something was asked whose two ways came to the same. What was asked is not known |
| `DSOUND/heap.cpp`, CMcpxBufferManager::Allocate | Two branches with the same line, and a question whether the list is empty in front of a loop that finds that out itself | Not known. It turns two registers |
| `DSOUND/i3dl2.cpp`, CI3dl2Source::Get1PoleLoPass | Three questions that all give 0 | Most likely a text copied from the listener's function of the same name, where the three have three answers |
| `XPP/isr.cpp`, OHCD_FollowSoundClock | "> 3" and "< -3" as two questions with the same lines behind them | Perhaps the two had different messages in the developers' version. A guess |
| `D3D8/lazystate.cpp`, SetMaterialPower | The six numbers of the back go through a volatile pointer, those of the front do not | Not known. It changes when the last number is stored |
| `XPP/usbdev.cpp`, IUsbDevice::SetExternalPortWithHub | A question turned round, kept in a BOOL and asked at once | Not known. It decides which way stands first |
| `DSOUND/cipher.cpp`, StepShiftRegister | A 64-bit number copied as two halves, the upper first | Not known. Every whole copy takes the lower half first |
| `XAPILIB/heap.c`, macro RtlpRemoveFreeBlock in RtlReAllocateHeap | The answer of a comparison kept in a variable that nobody reads | Most likely a message of the developers' version that is switched off |
| `XMV/decoder.c`, XMVDecoder_EnableAudioStream | `__assume(pDecoder != 0);` | An ASSERT leaves this in a finished program. That the original had this one is a guess. It turns two registers in an address |
| `XMV/blocks.c`, DecodeMovedPicture | One store of a local as if it were volatile | Not known. The program keeps this variable in memory and reads it from there |
| `D3D8/state.cpp`, D3DDevice_SetRenderStateNotInline | `__declspec(noinline)`, for the bytes of D3DDevice_SetRenderState_ZBias | The function's own name says that it is not to be written in place. How the original kept it out is not known |
| `D3D8/lazystate.cpp`, LazySetFog | Start and End hold the fog's distances, then a factor and a sum | Perhaps the original did just that |
| `D3D8/lazystate.cpp`, FIXED_TEXTURE_MODE and ADJUST_TEXTURE_MODE, in LazySetShaderStageProgram | Two macros of 13 and 16 lines that write into a parameter | Not known; as functions the bytes are others |
| `D3D8/dxgcreate.cpp`, CDevice::Init | 22 local objects whose names a search found | The compiler lays such variables out by a number that it makes from each name. The original had other names with the same effect |
| `D3D8/capture.cpp`, the twelve static variables of the film | Names picked for their order | The same. No function changes with other names, but the variables lie otherwise |
| `XGRAPHC/swizzle.h`, SwizzleJob | An empty constructor, written out | Only the order of XGSwizzleRect and XGUnswizzleRect in the file |
| `D3DX8/tex/cd3dxcodec.cpp` and `cd3dxblt.cpp`, F2I | `volatile` for the whole number that comes out of the x87 | Not known. 16 functions hang on it: 14 that write a picture format, one that writes DXT blocks, one of the linear filter. The PC's library needs the same word |
| `XAPILIB/filehops.c`, SetFilePointer and SetFilePointerEx | An empty statement behind `default:`, in front of `case FILE_CURRENT` | The program asks for 1 (FILE_CURRENT) although every other number goes the same way. So something stood behind `default:`, perhaps a message of the developers' version. An empty block, a jump or `dwMoveMethod = FILE_CURRENT;` in its place gives the same bytes |

**F2I has the same word on both pages, and it is a trick on both.** The program shows that the number is written to memory (`fistp` can do nothing else) and read back at once. It does not show why: `volatile` is our guess.

**The names are the worst to read:** `UnitRop`, `BetaFourWorker` or `WriteInfo` tell roughly what the object is, and no more. Whoever reads CDevice::Init goes by the constants in the calls.

## Forced into place: 14
Small functions marked `__forceinline`; with `__inline` the compiler would call them, and the program has them in place: `SendPicture`, `GPUCopyVideoRectangle`, `FinishFifo`, `GetWidth`, `GetHeight`, `SwapFlipValue` (D3D8), `operator delete`, `operator delete[]`, `CreateTexture`, `GetSurfaceLevel` (D3DX8), `_ptdslot` (LIBCMT), `XapiIsXapiThread` (`error.c`), `DmTell` (XAPILIB), `LinearToMillibels` (DSOUND). A macro with the same lines does as well, and libraries of that time have both, so they are not counted as tricks. Whoever counts every form that steers the compiler counts them, and the functions that use them. The other functions marked so do not need the word (each was tried); it does no harm there.

## Ordinary wording: 32
Most are a value worked out in two lines where one line gives other bytes (17), the order of lines (4), or which question or loop was written (4). Any of them could stand in a program that nobody ever compared with anything.

**Near the tricks:** `OHCD_ScheduleInitialize` has a pointer of its own for two fields, and `OHCD_fProgramTransfer` a block round two variables. Both could be called tricks. They are not counted so here, because the first is written the same way in `OHCD_ScheduleAddEndpointPeriodic`, further down in the same file, and the second is only an order of lines. `SmoothEdges` (under "shown") is a third such place; the program itself takes 16 away and then adds 4. Counted so strictly, it is 21 lines.

**Two settings of files.** Four files of D3D8 are built for size in a library built for speed (a `#pragma`, or /O1 for the file, which cannot be told apart). `convert.cpp` has /arch:SSE. D3D8 is built without /Ob1: with it ten functions of three files would want exceptions or an `inline`; without it one function wants a word.

## Shown by the program: 14
These look odd, and the instructions are there: a register read for nothing (`OHCD_RootHubProcessInterrupt`), an empty question (`SetLastError`), a status that the next line writes over (`OHCD_fProcessFailedTD`), the levels of a depth of 1 counted for nobody (`D3DXCheckTextureRequirements`), a loop that never runs (`MoveSquare`). Only our way to get them is a choice.

## Memory: 10
Values that nothing in the program reads (9 lines), and two structures of the USB driver that a C file defines as rows of numbers, because only C has the kind of variable that the program shows. That says also that this driver was C in the original; our files of it are C++.

## Assembly
**In numbers.** `.asm` files: 31 with 80 functions, 6,126 bytes (a 32nd, `atlssup.asm`, holds only a number). C and C++ files: 94 functions and helpers with `__asm`, 53 of them nothing but assembly (11,549 bytes) and 41 with C around it (18,972 bytes, C and assembly together); two blocks of `XMV/convert.inl` that are written by a macro are not in these bytes, nor are the small helpers that stand only inside their callers.

| How sure is it that the original was assembly? | in `.asm` files | in C and C++ files |
|---|---|---|
| **Proved:** the runtime's published source has the function as assembly | 12 | |
| **The signs speak for it** | 60 | 74 |
| **Only our inference** | 1 | 19 |
| **Not known** | | 1 |
| No source at all: jumps that the linker takes from the kernel's list (`imports.asm`, `rtlunwind.asm`) | 7 | |

**Proved, 12:** `_stricmp`, `_strnicm`, `chkstk`, `lldiv`, `llmul`, `llshl`, `memmove`, `strncpy`, `ulldiv`, `ulldvrm`, `ullrem`, `ullshr`.

**The signs:**
- The rest of the runtime (`87*.asm`, `pow`, `acos`, `ftol2`, `exsup`, `exsup3`, `sehprolg`, `setjmp3`, `longjmp`): numbers handed over on the x87 or in registers, work in the frames of other functions, `fs:[0]`. No C function can do that. For nine of these files (`87tran`, `acos`, `pow`, `exsup`, `exsup3`, `ftol2`, `longjmp`, `sehprolg`, `setjmp3`) there is one sign more: the PC's `libcmt.lib` has a member of the same name, and its record says that the assembler made it (`libs/pc/members.tsv`). That library is an older version (7.0), so it is no proof for this program.
- MMX and SSE (XMV, XGRAPHC, the pictures of D3DX, drawing in D3D8): loops set on lines of 16 bytes, `prefetchnta`, `movntq`, registers kept over calls, a jump back through `ebx`. The compiler can also write MMX and SSE through functions of its own (`mmintrin.h`, `xmmintrin.h`). Whether such a text would give the bytes was **not tried**; that these were `__asm` is what the shape of the code says, no proof.
- `pidct8x8aan` and `pidct8x8llm`: halves of registers, instructions in pairs for the Pentium, readings only to fill the cache.
- `rdtsc`, `wbinvd`, `cpuid`, the control word of the x87, `frndint`, `f2xm1`, `fyl2x`, `sgdt`: this compiler has no word for them.
- `D3DDevice_SetRenderState_Simple`: a loop back to the top, and two registers kept over a call.

**Only our inference, 20:** single instructions that this compiler could also write from C, by functions that it has built in: reading through `fs`, `bsf`, `int 3`, `sfence`, `emms`, and `and` or `or` straight into memory. We tried those functions at each place but one (`RtlFindFirstSetRightMember` in `bitmapa.asm`), and for `and` and `or` plain C, and the bytes are others, there or at the callers. So the original did not have them, at least not in our wording, and `__asm` is the likely answer. For `cli` and `sti` the built-in functions give the same bytes, so the sources have them, and no assembly.

**Not known, 1:** `FloatToLong` in DSOUND. `return (long)x;` with /arch:SSE gives the same bytes. In D3D8 it is written so. In DSOUND it cannot be, because that setting changes other functions of the files, and the callers know which registers it leaves alone.

**Code written as numbers:** 15 bytes at two places, each with its reason in `as-numbers.tsv`: a far jump to a fixed selector, for which the assembler has no way to write it, and eight letters in front of `__except_handler3`.

## How whole this is
- **The list may lack places.** All files were searched by script for it, and about twenty were read nearly whole. In the others more of the ordinary kind can be there, and perhaps a trick.
- **The trials** were judged by `libs/tools/judge.py` on a copy, one change at a time. The tricks (but for `filehops.c`, which was tried last, seven other texts) and most of the ordinary forms of D3D8 were tried with the settings of today; the others were tried when D3D8 was still built with /Ob1.
- **Some comments say "for the compiler and our guess" of a thing that is not in the list,** for instance two in `XAPILIB/heap.c`. Not all of these were tried, so such a comment can be wrong.
- **The kinds are a judgement.** Another reader may move lines between "trick", "ordinary" and "shown".
