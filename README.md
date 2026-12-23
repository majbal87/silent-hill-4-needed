# What the Silent Hill 4 decompilation needs besides

The project [silent-hill-4-decomp](https://github.com/majbal87/silent-hill-4-decomp) writes the program of Silent Hill 4 (PC, Konami, 2004) back as C and C++ and proves it with the compiler of that time. This is its second repository: the files
that it needs for that and that are other people's work. **None of these files is ours.** The files are Microsoft's and GOG's, and we changed nothing in them. Nobody here can give you any rights to them, and none are given: no
license, no permission to pass them on.

**The game is not here:** not its program, no picture, sound, film or text of it. You bring your own copy.

## How to use it
Not by hand. The README of the first repository has the few lines that build the game, under "Build it"; the one that reads this repository is, in the first repository's folder:
```
python3 -I tools/setup.py --fetch --check --game "<the folder with SILENT HILL 4.exe>"
```
It loads each file from here, compares size and SHA-256, and puts it where the tools look for it; then it builds the game and compares it with yours. Address and checksum of the list stand there in `tools/needed.txt`.

[files.tsv](files.tsv) is the same list for programs: path, bytes, sha256, owner, from, needed for, goes to (the place in the first repository). To check a copy of this folder:
```
awk -F'\t' 'NR > 1 {print $3 "  " $1}' files.tsv | shasum -a 256 -c
```
If a file or `files.tsv` changes, `tools/needed.txt` in the first repository needs the new SHA-256 of `files.tsv`; until then it takes nothing from here. (`.gitattributes` only keeps git from changing line ends.)

## What is here: 403 files, 82,436,209 bytes
| Folder | Whose | From | How much |
|---|---|---|---|
| `compiler/` | Microsoft | Visual Studio .NET 2002, as first released (7.0.9466) | 1 file, 11,686,116 bytes |
| `visual-studio-net-2002/` | Microsoft | the same product: libraries, headers, MFC and ATL | 230 files, 34,033,823 bytes |
| `visual-studio-net-2003/` | Microsoft | Visual Studio .NET 2003 (7.10.3077): compiler, linker, headers, ATL, libraries | 63 files, 12,980,083 bytes |
| `directx-8.1-sdk/` | Microsoft | the DirectX 8.1 SDK | 102 files, 5,930,513 bytes |
| `gog/` | GOG; one file Microsoft's | the folder of the game as GOG sells it, version "1.0 GOG v7 (87116)" | 7 files, 17,805,674 bytes |

They serve two things in the first repository: the game itself, and its folder `package/`, which holds Konami's five small programs beside the game. Where the list says "`package/`", it means those.

Of Microsoft's products only the files that are really read: those that the link takes and those that the compiler opens. The seven files of GOG's are read by no tool; they are for starting the game or a
program built from the sources. Whoever wants to compile something else with them needs the products themselves.

**Every single file**, with its size, its SHA-256, whose it is, where it is from, what it is needed for and where it goes: [files.tsv](files.tsv).

Not here, because they have a home of their own: [wibo](https://github.com/decompals/wibo/releases/tag/1.3.0), which runs the compiler without Windows (release 1.3.0, file `wibo-macos`), and the other free programs
that the README of the first repository names.

Where each part was taken from, and how it is known to be the right one: [where-the-files-come-from.md](where-the-files-come-from.md).
