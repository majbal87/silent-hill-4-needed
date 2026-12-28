# The libraries inside the PC program, as source

**What it is.** About a tenth of `SILENT HILL 4.exe` is not Konami's: the C runtime, D3DX with zlib, libpng and the JPEG library in it, tables of DirectInput, identifiers. Konami took them ready-made from Microsoft's library files, and so does the project's ordinary PC build (`docs/libraries.md`). Here the same parts are source, for a build of its own (`tools/link/complete.py`). Where this source lives and how to get it: [../README.md](../README.md).

**How much of it is source** (Dec 27, 2026, `python3 -I libs/tools/judge_pc.py -q`): 1,067 of 1,142 library functions match, 218,286 of 228,814 bytes of code.
- **167 of the 1,067 are Microsoft's own published source, compiled:** the C runtime's source came with the compiler, and nothing of it is copied here (`LIBCMT/from-kit.tsv`). 240 come from files of the Xbox part, used unchanged, and 660 from the files in this folder. Among both are the public libraries zlib, libpng and the JPEG library.
- **The other 75 are proven by behaviour, not by bytes. All of them are in eight files of D3DX that Microsoft built with Intel's compilers** (`ssefasttable`, `d3dxmathsse`, `d3dxquatsse`, `d3dxtrigsse`, and the same four with a 2 at the end): D3DX's fast mathematics for processors with SSE and SSE2, 10,528 bytes of code.
  They are in the PC program, and it uses them: the first time D3DX's mathematics is called, `D3DX8/math/cpudetect.cpp` asks which processor it is, and on one with SSE2 or SSE (and without AMD's 3DNow!) it fills the table of functions with these. Microsoft's compiler gives other bytes for such code.
  So they stand apart, as C that does the same, in [../pc-by-behaviour/](../pc-by-behaviour/README.md): 56 whole functions, which the judge counts as 75 entries. Each was called with the same inputs as Microsoft's function, 200,000 of them (the two that only fill a table: once). 54 gave the same in every bit; the two versions of `D3DXQuaternionRotationMatrix` differ only in the bits of a NaN, in 29 and in 26 of the 200,000.
  Plain versions of most of them match by their bytes, because D3DX has those too, for all other processors: `D3DX8/math/d3dxmath.cpp`. Without one are only what fills the table and three helpers for sine and cosine. In a build the bytes of the eight files come from Microsoft's library file, or from your copy of the program.
- More on what stays Microsoft's and why: `docs/pc-library-part.md` in the game's repository.

**The rule.** As for the Xbox (`../README.md`): a function counts only when the judge says MATCH.

**What is easier here than on the Xbox.** Microsoft's library files came with its kits, so they are at hand. A library file is a row of *members*, the object files that Microsoft's compiler made, with all names, borders and links. So each source of ours stands for one member and has its name (`tex/dxtn.cpp` for `dxtn.obj`), and names and addresses need not be found out.

## The judge
From the folder of the game's repository:
- `python3 -I libs/tools/judge_pc.py` compiles everything and compares it (15 to 30 seconds). With `LIBCMT` or `D3DX8` behind it only that library.
- `-d <name>` shows ours beside Microsoft's, with the names. It works for a member without a source too: then it shows what is to be written.
- `-q` leaves out what matches, `-v` also shows what the linker left out and a line for every member. `--accept` writes `matched.txt`, `--accept --give-up <member:name>` lets wrong data wait, `--give-up <member:whole>` lets go that a member is equal as a whole.
- `python3 -I libs/tools/prove_judge_pc.py` plants 124 errors and rare right things and shows that the judge sees them (five to fifteen minutes). Run it after every change of the judge. Its sample, `../tools/sample_pc/`, stays as it is.
- The words and the exit status are those of the Xbox judge as far as they fit; the first lines of `judge_pc.py` say them all.

**MATCH means** three things: the bytes are the member's; each link stands at the same place, is of the same kind and leads to the same name (where the compiler made up the name, to equal contents); and the bytes are the program's. A function must also be `inline` or not as in the member (the object says of each piece what the linker may do with several copies), and none of its bytes may stand in the source as numbers; Microsoft's own source from the kit is looked at like ours. That the program has the member, and that each of the member's own links leads there to the right place, is held against the program anew in every run (`pieces.tsv`, 2,044 pieces with 6,248 links). The places can be worked out: the linker lays the pieces of a group member by member, in the order of the list, each on the first line behind the one in front of it. So a wrong place is a `FAULT` even where the same bytes stand elsewhere too, or only zeros, and so is a piece that is missing or wrongly called `shared`. A line of `names.tsv` or `taken.tsv` that nothing needs is a `FAULT` as well.

**A member "equal as a whole"** has everything the library's has and nothing more, no variable without a value and no empty section either; all pieces stand in the same order, those that the linker left out too; it asks other files for the same names in the same order, defines the same public names at the same places (also those that are only a name for a number, as `__except_list`), and gives the linker the same orders (`.drectve`, for instance "take uuid.lib too"). At the end the judge compares all that a linker reads of the two objects once more, in one piece (`view`): a link cannot tell them apart. `matched.txt` keeps these members, and a run in which one is no longer equal as a whole ends with `LOST`. **"But for the order"** means the same, only that pieces which the linker left out, or which go into different parts of the program, stand in another order in the object, or an empty section is missing. No byte of the program can show that; such members are counted apart (`-v` says what differs). **"In all that the program has of them"** means that only things are missing that the linker left out.

**What only the link shows** (`tools/link/complete.py` in the game's repository, page `docs/pc-complete-file.md`): whether a member of ours can take the place of Microsoft's in the program, whether the linker really takes every member of `taken.tsv`, and whether as many bytes come from source as in the last accepted run (`tools/link/accepted.tsv`; the file is equal also where Microsoft's files give the most of it, so "equal" says little without that number). Two things the judge lets pass are named there: a function or an identifier that the linker left out, but that removed code still asks for by name; and pieces that are all right but stand in another order than Microsoft's.

**Not checked:** the records for the debugger; the names that the compiler makes up for static things (`$T...`, `$L...`); whether two members stand in `pieces.tsv` in the order in which the linker took them, where only variables of zeros to which no link leads would show it. Whether the compiler, the assembler and the headers of the DirectX kit are the right ones: only the runtime's source and the headers of Visual Studio are held against the archive in which they came (`kit-files.tsv`).

## How an object is built
A build from these sources must do what the judge does (`compile` in `judge_pc.py`; `tools/link/complete.py` takes the judge's objects):
- `cl.exe` or `ml.exe` of the folder `toolchain/msvc7.0`, with the settings of `flags.txt` or of the file's first line. `ml.exe` gets our files as copies with CR LF line ends, under the same names (`assemble` in `judge.py`).
- **`/Yc` in the settings (D3DX8): precompiled headers.** The headers at the head of a file are compiled beforehand, in one step with the file; the judge puts the name of the last one behind `/Yc`. The library was made so. It changes no function, but the order in which the compiler puts the pieces down: the inline functions of the headers come among the others, and a function that calls one further down comes later. The compiler then asks Windows' ADVAPI32.dll for a random number, which wibo does not have; the project's stand-in (`../../tools/link/advapi32.c`) must lie in the folder where the compiler is started.
- **A line `; editbin: ...` in an assembly file (`math.asm`).** The two sections of `math.obj` stand on a line of 64 bytes, and ML 7.0 can only say 16 or 4096. `EDITBIN.EXE` from the same folder sets it in the finished object, with the words of that line; nothing else than the line of a section may stand there.
- **`/Zl`:** no names of default libraries in the object. The members have none.

## What lies here
| | |
|---|---|
| `members.tsv` | every member that the linker took: sizes, which compiler made it, where its source is |
| `pieces.tsv`, `names.tsv`, `taken.tsv` | what stands where in the program. Made once, from the result of `tools/link/konami.py`; the judge proves each line of the first two in each run, and of the third that some member asks for it; that the linker takes it, `tools/link/complete.py` shows |
| `frames.tsv` | what else a linker sees of each member besides its bytes: names, links, the line on which a piece stands, what it asks other files for. With it `../../tools/link/complete.py --without` builds the program without Microsoft's library files. Written once from the files (`--write-frames`); the judge holds each line against them in every run. `../tools/frames.py` reads it. It does not depend on our sources |
| `LIBCMT/from-kit.tsv` | members whose source ships with the compiler. It is Microsoft's and is **not copied into this repository**: it is compiled from where it lies in the compiler's kit. Its last lines say which members have no source there: 54, and all of them have one of ours. The list takes files of `crt/src` only |
| `kit-files.tsv` | the names, sizes and checksums of the sources and headers in `crt/src` (not of the compiled files that lie among them), and one sum for each of the two folders of Visual Studio's headers, as they are in the archive in which the kit came. The judge holds the unpacked files against it in every run. `judge_pc.py --write-kit` writes it from the archive |
| `LIBCMT/from-xbox.tsv`, `D3DX8/from-xbox.tsv` | members whose source is a file of `../xbox/`, unchanged. Whoever changes such a file runs both judges |
| `imports.tsv` | the functions of Windows and DirectX that the program takes from DLLs. `../../tools/link/ourlibs.py` writes import libraries from it; the judge does not read it |
| `D3DX8/asm/shadergrammar.txt` | the grammar of D3DX's shader assembler. `../tools/yacc_tables.py --write` makes the parser's tables from it (`shadertables.inc`); without `--write` it says whether the two still fit |
| `D3DX8/segments.h` | empty on purpose: it stands in the way of the Xbox's file of this name |
| [`forms-for-the-bytes.md`](forms-for-the-bytes.md), `.tsv` | which places in our sources are worded for the bytes, what was tried, and what is assembly |
| everything else | our own sources. `flags.txt` holds the settings, a first line `// flags: ...` replaces them for one file |

## Three things to know before writing
- **D3DX was made by an older compiler** (13.00.9176) than the one we have (13.00.9466). It gives other bytes in few places. Known so far, with what stands in for it:
  - `_ftol` for `_ftol2`: the setting `/d2QIftol`.
  - Numbers put straight into an `__asm` instruction that names a constant: the number is written there (`jpeg/pifst.cpp`, `jpeg/piint.cpp`).
  - `(3 - x) << 1` worked out as `6 - (x << 1)`: written so (`png/pngrtran.cpp`).
  - `delete` of an object with an ordinary destructor calls the function that the compiler makes for it (`??_G...`), ours writes that function out in place: `#pragma inline_depth(0)` around the function (`tex/cd3dximage.cpp`, `core/`, `text/`).
  - What an inline function in assembly reads through its arguments: ours believes that nobody reads it and throws away the stores in front of it. Two pragmas (`math/x3d_inline.h`).
  - At three more places we do not know whether the compiler is the reason or a text that we have not found: a number that is taken out of memory at once (`volatile` in `tex/f2i.h`), a function that is called once and still stands by itself (`math/cpudetect.cpp`), tables that nothing reads and an argument on the stack (`jpeg/jdhuff.cpp`).

  Look there before you search long.
- **Static functions take their arguments in registers** (`Decode565` in `tex/dxtn.cpp`), so whether a function is `static` changes its bytes. The member says it: the judge names it.
- **Headers:** Direct3D's and D3DX's own come from the DirectX 8.1 SDK, those of zlib, libpng and the JPEG library from `../xbox/D3DX8`.
