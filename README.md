# What the Silent Hill 4 decompilation needs besides

The project [silent-hill-4-decomp](https://github.com/majbal87/silent-hill-4-decomp) writes the programs of Silent Hill 4: The Room (Konami, 2004) for the PC and for the Xbox back as C and C++ and proves them with the compilers of that time. This is its second repository. It holds two kinds of things:
- **Files of other people that the project needs,** unchanged: Microsoft's compilers, libraries, headers and published source, three public libraries, and files that GOG laid beside the PC game. **None of them is ours.** Nobody here can give you any rights to them, and none are given: no
  license, no permission to pass them on. (The three public libraries have licenses of their own; they lie beside them.)
- **`libs/`: the source of Microsoft's library code inside the two programs.** Konami's linker put ready-made code of Microsoft into both: the C runtime, D3DX, and on the Xbox also Direct3D, sound, films and the controller. This folder is this project's decompilation of it, kept apart from the source of the game.

**The game is not here:** not its programs, no picture, sound, film or text of it. You bring your own copy.

## How to use it
Not by hand. The README of the first repository has the few lines that build the game, under "Build it"; the one that reads this repository is, in the first repository's folder:
```
python3 -I tools/setup.py --fetch --check --game "<the folder with SILENT HILL 4.exe>"      # the PC version
python3 -I tools/setup.py --fetch --check --xbox "<the disc image, or default.xbe>"         # the Xbox version
```
It loads what the version needs from here, compares size and SHA-256, and puts each file where the tools look for it; then it builds the game and compares it with yours. **For these two builds nothing of `libs/` is needed or loaded.** The library source is a second, optional step:
```
python3 -I tools/setup.py --fetch --library-source
```
"Build it with the library source" in the README of the first repository goes on from there.

**From a clone of this repository** in place of the web: `--fetch <the folder of the clone>`, the rest as above.

Three lists name every file for programs: path, bytes, sha256, owner, from, needed for, goes to (the place in the first repository).

| List | For | Files | Bytes |
|---|---|---|---|
| [files.tsv](files.tsv) | the PC version, and its folder `package/` | 403 | 82,436,209 |
| [files-xbox.tsv](files-xbox.tsv) | the Xbox version | 2, one of them also in the first list | 45,055,010 |
| [files-libraries.tsv](files-libraries.tsv) | a build with the library source | 3,196 | 65,034,778 |

To check a copy of this folder:
```
for l in files.tsv files-xbox.tsv files-libraries.tsv; do awk -F'\t' 'NR > 1 {print $3 "  " $1}' $l | shasum -a 256 -c --quiet; done
```
It says nothing if all is right. The checksums of the three lists stand in `tools/needed.txt` in the first repository. If a file or a list changes here, the new SHA-256 of the list must go there; until then it takes nothing from that list. (`.gitattributes` only keeps git from changing line ends.)

## What is here
| Folder | Whose | What | Files | Bytes |
|---|---|---|---|---|
| `compiler/` | Microsoft | two whole compilers with linkers and headers, as archives: `msvc7.0.tar.gz`, Visual Studio .NET 2002 (compiler 13.00.9466), for the PC version, and the Xbox version reads some headers of it; `msvc7.1.tar.gz`, Visual Studio .NET 2003 (13.10.3077), for the Xbox version | 2 | 45,055,010 |
| `visual-studio-net-2002/` | Microsoft | the same product as the first compiler (7.0.9466). For the PC version: libraries, headers, MFC and ATL, 230 files. For the library source: the published source of the C runtime (`Vc7/crt/src`, 918 files) and all other headers of `Vc7/include` and `Vc7/PlatformSDK/Include` (1,302 files) | 2,450 | 86,495,387 |
| `visual-studio-net-2003/` | Microsoft | 7.10.3077: the parts of compiler, linker, headers, ATL and libraries that `package/` uses | 63 | 12,980,083 |
| `directx-8.1-sdk/` | Microsoft | the DirectX 8.1 SDK: libraries, headers, source of the DirectShow base classes and of three sample files | 102 | 5,930,513 |
| `gog/` | GOG; one file Microsoft's | from the folder of the game as GOG sells it, version "1.0 GOG v7 (87116)" | 7 | 17,805,674 |
| `public-libraries/` | their makers | three public libraries, whole, with their own README and license files: `jpeg-6a` by the Independent JPEG Group, `libpng-1.0.5` by the authors of libpng, `zlib-1.1.4` by Jean-loup Gailly and Mark Adler. Microsoft built them into D3DX. They are only read, to check names in `libs/`; nothing of them is compiled from here | 315 | 3,935,821 |
| `libs/` | see below | the library source, its lists and its checking tools | 661 | 8,637,393 |

`package/` is a folder of the first repository: Konami's five small programs beside the PC game.

Of Microsoft's products mostly those files are here that are really read: those that the link takes and those that the compiler opens. The two folders of headers of Visual Studio .NET 2002 are here whole, because the check of the library source holds each of them against one checksum. The seven files of GOG's are read by no tool; they are for starting the game or a
program built from the sources. Whoever wants to compile something else with them needs the products themselves.

Not here, because it has a home of its own: [wibo](https://github.com/decompals/wibo/releases/tag/1.3.0), which runs the compilers without Windows (release 1.3.0, file `wibo-macos`).

Where each part was taken from, and how it is known to be the right one: [where-the-files-come-from.md](where-the-files-come-from.md).

## The library source, `libs/`
| Program | Library functions that match by their bytes | How it was checked |
|---|---|---|
| Xbox (`libs/xbox/`) | all 1,820 | `libs/tools/judge.py` compares every function with the program, byte for byte and link for link |
| PC (`libs/pc/`) | 1,067 of 1,142 | `libs/tools/judge_pc.py`, the same against the program and Microsoft's library files |
| PC (`libs/pc-by-behaviour/`) | the other 75, as 56 whole functions: proven by behaviour, not by bytes | `libs/pc-by-behaviour/tools/run.py` calls each with the same inputs as Microsoft's function, 200,000 of them (the two that only fill a table: once), and compares every bit |

(Dec 27, 2026.) Of the PC's 1,067, 167 are not decompiled: they are Microsoft's published source of the C runtime, compiled from `visual-studio-net-2002/Vc7/crt/src`. The other 75 are all in eight files of D3DX that Microsoft built with Intel's compilers, whose bytes Microsoft's compiler cannot give.
54 of these 56 functions gave the same in every bit; the two versions of `D3DXQuaternionRotationMatrix` differ in the bits of a NaN, in 29 and in 26 of the 200,000 inputs, and in nothing else.

**Whose it is.** The code follows Microsoft's and was worked out from the two programs and from Microsoft's library files; the parts that are libjpeg, libpng and zlib are their makers', with Microsoft's changes, part of the C runtime is adapted from Microsoft's published source, and 387 functions of the Xbox part rest on an outside decompilation of the same libraries in another game. No rights to any of that are claimed or given here.
The lists, the pages, the comments and the tools in `libs/tools/` are this project's.
[libs/README.md](libs/README.md) says for each part where its text comes from, and how to work on it. This folder by itself builds nothing: it belongs into the first repository, as its folder `libs/`.
