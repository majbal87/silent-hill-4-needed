# What is worded for the bytes in the PC library sources

Dec 27, 2026. For whoever asks: "How many of the library functions that match are natural source, and how many only give the right bytes? And what is assembly?" The same page for the Xbox: `../xbox/forms-for-the-bytes.md`.

A function *matches* when the compiler turns our text into the same bytes as Microsoft's library and the program have. Often several wordings would do. Sometimes only one does, and it is odd. The full list, one line for each place: [forms-for-the-bytes.tsv](forms-for-the-bytes.tsv). At the place itself a comment says so.

**What this page is about.** The 1,067 functions that match come from three places: sources of ours in `libs/pc`, sources of ours in `libs/xbox` that are used unchanged (their forms are on the Xbox's page), and Microsoft's own files, compiled from where they lie in the compiler's kit (nothing to say about those). Here are the first ones. What is odd in the text of zlib, libpng and libjpeg itself is not listed.

## In short
- **47 of the 1,067 functions rest on a trick:** a form that the bytes need and that nobody would write for themselves. 35 of the 47 hang on one single word, the `volatile` in `F2I` (`D3DX8/tex/f2i.h`), which turns a float into a whole number: nearly every function that writes a picture format uses it.
- **The list has 22 lines of tricks.** 11 change functions of the program, 7 only functions that the linker left out, 2 only constants that nobody reads, 2 only an order.
- **13 of the 22 stand for the compiler, not for the author:** D3DX was made by an older compiler than ours (README.md), and these texts make ours do what the older one did by itself.
- **No function is hidden in assembly or in numbers.** For 18 files the library's own objects say that they were assembly. For the 150 functions and macros with `__asm` in C and C++ files the instructions speak for it; for one of them (`_ms_p5_test_fdiv`) it is not known.

`grep -v '^#' libs/pc/forms-for-the-bytes.tsv | cut -f1 | sort | uniq -c` counts the kinds again.

| Kind | Lines | What it is |
|---|---|---|
| trick | 22 | needed for the bytes, and nobody would write it so. A statement that is there only for the compiler is one, whatever its comment says |
| ordinary | 12 | plain wording or a setting, but it was the bytes that chose it among others just as plain |
| shown | 10 | odd, and the library itself has the odd thing |
| memory | 6 | variables that nobody reads, but that the library has |
| numbers for code | 2 | bytes that the assembler cannot write otherwise |
| not equal | 2 | functions that are not equal yet; neither is in the program |
| assembly | 168 | 18 `.asm` files, one line each; 150 functions and macros in C and C++ files, one line each |

## The tricks
| Where | What stands there | Functions of the program that hang on it | Whose doing |
|---|---|---|---|
| `D3DX8/tex/f2i.h`, F2I | `volatile` | 35 (36 names; two stand at one address, 0x0058d6f0) | not known. In the original too it was `__asm`; what the C around it looked like cannot be seen. The Xbox's library needs the same word, compiled with 7.1 |
| `D3DX8/math/d3dxmath.cpp`, c_D3DXPlaneTransform | a second pointer to the same plane | 1 | not known. A reference does it too |
| `D3DX8/math/cpudetect.cpp`, IsIntelSSEProcessor | names of local variables, picked | 1 | the compiler lays out the variables of a function without optimisation by a number that it makes from their names |
| `D3DX8/math/cpudetect.cpp`, isX3Dprocessor | a pragma that keeps it out of its caller | 2 (it, and D3DXIsProcessorFeaturePresent) | the older compiler, or a word in the original |
| `LIBCMT/libm_error.c`, __libm_error_support | an array that nothing uses | 1 | something in the original made the compiler guard the stack |
| `D3DX8/jpeg/jdhuff.cpp` | a function that nothing calls, which names two tables and process_restart | 2 (process_restart, decode_mcu) | not known. Our guess: the original had a rest of a faster decoder in assembly there, which the compiler left out |
| `D3DX8/jpeg/pifst.cpp`, `piint.cpp`: numbers | `N_...` in the instructions in place of the constants' names | 1 and 1 | the older compiler |
| `D3DX8/jpeg/pifst.cpp`, `piint.cpp`: a function that nothing calls | names 4 and 15 constants, so that they stay | none; 19 constants | the older compiler kept them by itself |
| `D3DX8/png/pngrtran.cpp`, png_do_unpack | `6 - (x << 1)` for `(3 - x) << 1` | 1 | the older compiler |
| `D3DX8/math/x3d_inline.h`, for x3d_D3DXVec3Project | two pragmas | 1 | the older compiler |
| `#pragma inline_depth(0)` round `delete`, in seven files | the compiler's own function for `delete` is called, not written out | 1 (CD3DXImage::Load); 10 more that are not in the program | the older compiler |
| `D3DX8/core/d3dx8core.cpp`, D3DXGetErrorStringW | `volatile` for a number that nobody reads | none (not in the program) | not known |
| `D3DX8/tex/cd3dxcodec.cpp` | how lines are divided at a few places | none; the order of the pieces | see below |
| `D3DX8/asm/cd3dxassembler.cpp` | `= 0` behind ten variables | none; their order | probably a yacc of this kind writes these lines the other way round; not checked |

None of this shows that no plain text exists. What was tried stands in the last column of the list.

## Why the division into lines can count
A member of the library is *equal as a whole* only if its functions stand in the library's order too. The program does not need it: the linker takes the order from the library file or from `frames.tsv`.

How the compiler comes to its order was measured. `cl /Bk<name>` keeps the files that its front half leaves for its back half. One is the text of all functions as the back half reads it; another says at which byte of it each function begins. With precompiled headers the inline functions of the headers have a text of their own, counted from 0 as well. The back half goes through both rows as one, by that number, and leaves a function for the next round when it calls one that is not out yet. So the order in an object tells how many bytes stood in front of a function: every statement counts, and every line that has a statement counts five bytes more (three, if its number is below 128).

In `cd3dxcodec.obj` nine functions of the file stand among 105 inline ones of its header, and each must fall into a gap of 153 or 253 bytes. That says a little about the original: `Create` stood in front of the functions for YUV, `QuantizeColorKey` behind the destructor of DXT. The rest is chosen by us, and other divisions would do it too.

**Open: four members whose functions match, but stand in another order:** `d3dxmath` and `cd3dxblt`, and `cd3dxbuffer` and `cd3dxsprite`, of which nothing is in the program. The same numbers tell something about the headers of the original. In `d3dxmath.obj` the inline functions of `math.h` begin some 3,500 bytes later than ours, so `windows.h` stood in front of `math.h`; and the sums fit only with `WIN32_LEAN_AND_MEAN`. Tried on copies: with that word and `windows.h` first, `cd3dxsprite` and `cd3dxrendertoenvmap` come nearer to the library's order (4 lines of the list in place of 6 and 10), and with some more headers of Windows `d3dxmath` does too (2 in place of 12). Which headers they were is not known. Headers that nothing needs were not put into the sources for the sake of an order. If one day the right set is found, `cd3dxcodec.cpp` must be divided anew, because its numbers rest on the headers it has now.

## Ordinary wording, and what the library shows
- **Ordinary:** plain words, but the bytes chose them among others just as plain: a constant on the left of a comparison, brackets, a macro for a sum that is needed ten times, settings of single files.
- **Shown:** odd, and the library itself has the odd thing: a pointer deleted that is always NULL, four calls of `GetLastError` whose answer nobody looks at, a value stored twice, a function that is not optimised.
- **Memory:** variables that nobody reads, but that the library has.

## Assembly
- **Proved, 18 files:** the record `@comp.id` in the library's object names the assembler (`members.tsv`, "made by ML").
- **The signs speak for it, 149:** AMD's 3DNow! instructions in functions without a frame (98 in `x3d*`), `cpuid`, `fs:[0]`, the control word of the x87, MMX, `ffree`. For one function (x3d_D3DXVec2Transform) the functions of `mm3dnow.h` that the compiler offers for 3DNow! were tried: the shape is another. For the others that was not tried.
- **Not known, 1:** `_ms_p5_test_fdiv`, five instructions of one sum. About 110 texts in C did not give them.
- **Code written as numbers:** 22 bytes at 15 places, each with its reason in `LIBCMT/as-numbers.tsv`.

## Not equal: 2
Two functions of members that we wrote are not the library's bytes. Neither is in the program: the linker left them out. Their text is therefore not proven, only read.
- `CD3DXRenderToEnvMap::Setup` (`D3DX8/core/cd3dxrendertoenvmap.cpp`): 3,887 bytes against 3,892.
- `CD3DXAssembler::Token` (`D3DX8/asm/cd3dxassembler.cpp`): 1,309 bytes against 1,304.

The comment at each says which instructions differ and what was tried. For Setup there is a trace: if `6 * v1` and `6 * v0` go through an array, the compiler works the sum out in the library's way. So something in the original kept these two products apart until late.

## How whole this is
- The list may lack places. All files were searched by script for it, and many were read.
- Each trial changed one place and compared the member again, with the judge's own code. For most tricks only a few plain texts were tried.
- The kinds are a judgement. Whoever counts every form that steers the compiler, settings and constants on the left included, comes to more.
