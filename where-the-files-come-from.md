# Where the files come from

For whoever wants to know where each part of this repository was taken from and how it is known to be the right one. Nobody needs this page to build: [README.md](README.md) says how.

- **The compiler of the PC version** (`compiler/msvc7.0.tar.gz`). Microsoft's. The archive is the one of github.com/roblabla/MSVC-7.0-Portable, release "release", as it lies there: compiler 13.00.9466, linker 7.00.9466 and the headers. Some of the
  headers in it also name others as authors, among others: P.J. Plauger and Hewlett-Packard (the C++ library), Intel, AMD, Digital, Silicon Graphics (OpenGL; `GL.H` and `GLU.H` call themselves its unpublished
  proprietary source code), Data Connection, and the Regents of the University of California (parts of the WinSock headers).
- **The compiler of the Xbox version** (`compiler/msvc7.1.tar.gz`). Microsoft's. Visual Studio .NET 2003: compiler 13.10.3077, linker 7.10.3077, headers, MFC and ATL; 33,368,894 bytes, SHA-256
  `49eba7f9f72644f6f872a4176baeac544e8b5dfb2be1f47bb4d439b1136ffeac`. It is the archive that "Visual Studio .NET 2003", below, speaks of, whole. github.com/OmniBlade/decomp.me has the same file in its release "msvcwin9x", where it is called
  `msvc7.0.tar.gz`, though it holds 7.1; here it has a name that says so. That it is the right one is proven by the program: compiled with it, all 7,853 compared functions of the game have the Xbox program's bytes.
- **Visual Studio .NET 2002** (`visual-studio-net-2002/`). Microsoft's. Version 7.0.9466, as first released. The files were copied from github.com/ifarbod/msvc700 (commit 97fe4cd), not from a disc. That they are the ones
  Konami linked with is proven for the libraries: no part of them that is in the game differs from it in a byte (`oldnames.lib` and `oleaut32.lib` leave no trace in it). For the headers there is no such proof; but
  `strmbase.lib` and `movie_graph.cpp`, compiled with them, give the game's bytes. For `package/` the folder also holds MFC and ATL with their headers, and more libraries and headers of Windows; these are proven in the same
  way: the linked programs are Konami's files, byte for byte. Five of the import libraries leave no trace in them (`MSImg32.Lib`, `Odbc32.Lib`, `OdbcCP32.Lib`, `Urlmon.Lib`, `WinInet.Lib`); the link asks for them all the
  same. Many of the headers lie in the compiler's archive as well; they are here because the tools look for them in this place. `WinSock.h` and `WinSock2.h` also name the Regents of the University of California.
  For the library source the folder also holds `Vc7/crt/src`, the source of the C runtime that Microsoft gave out with the product, and the two folders of headers whole. They are from the same place. The files between them that are compiled (`.lib`, `.obj`, `.tlb` and the like) were left out. Compiled with the settings of
  Microsoft's own makefile, 133 members of `libcmt.lib` come out of this source as they are in Microsoft's library file.
- **The DirectX 8.1 SDK** (`directx-8.1-sdk/`). Microsoft's. Out of `DX81SDK_FULL.exe` (173,778,784 bytes, SHA-256 `73f6791e0ae7f8a1d74f71d8ebe517a79c0cbf03fd344424696fd7a3816d2d02`), once a free download. `d3dx8.lib` holds
  three free libraries by others: libpng 1.0.5, zlib 1.1.3 and the JPEG library of the Independent JPEG Group.
- **Visual Studio .NET 2003** (`visual-studio-net-2003/`). Microsoft's. Version 7.10.3077: compiler 13.10.3077, linker 7.10.3077. Konami made one file of the package with it, `drc.dll`, and this folder has only the parts for that; for the Xbox version the whole archive lies in `compiler/`. The copies
  come from two places on the web, not from a disc. Compiler, linker, headers and ATL (`Bin`, `Include`, `MFC`; 48 files) are out of an archive of 33,368,894 bytes, SHA-256
  `49eba7f9f72644f6f872a4176baeac544e8b5dfb2be1f47bb4d439b1136ffeac`. Where it was downloaded was not written down; the file that github.com/OmniBlade/decomp.me has in its release "msvcwin9x" is the same, byte for byte
  (compared on Dec 23, 2026). There it is called `msvc7.0.tar.gz`, though it holds the version of 2003. The C runtime and the imports of Windows (`Vc7`; 15 files) are from github.com/archaic-msvc/msvc710 (commit 2932d76),
  put there by the same person as the files of 2002; all files of the archive above are there too, with the same bytes. That they are the right ones is proven by `drc.dll`: linked with them it is Konami's file, byte for
  byte. `Gdi32.Lib`, `WinSpool.Lib`, `ComDlg32.Lib`, `Shell32.Lib`, `odbc32.lib` and `odbccp32.lib` leave no trace in it, but the link asks for them; `oldnames.lib` shows only in the header.
- **GOG's files** (`gog/`). GOG laid these beside the game so that it runs on today's Windows; the game of 2004 did not have them. **Whoever has the game from GOG has them already**, in the game's folder. No tool of the
  first repository reads them: they are for running the game or a program built from the sources, and belong into the folder with that program. `d3d8.dll` 1.0.0.6361 (in it Microsoft's D3DX 9 with libpng, zlib and the
  JPEG library), `dxcfg.exe` 1.1.0.0, `dinput8.dll` 1.0.0.8538, `dshow.dll` 1.0.0.2398. `dshow.dll` is for the most part FFmpeg (libavformat, libavcodec, libavutil, libswscale, libswresample), a free project with its own
  license; which license this build falls under is not said in the file or beside it. `D3DCompiler_47.dll` is Microsoft's, version 6.3.9600.16384; `d3d8.dll` looks for it to rewrite the game's shaders.
- **Three public libraries** (`public-libraries/`). Each folder is what its makers' archive holds, every file, unchanged: `jpeg-6a` from `jpegsrc.v6a.tar.gz` (SHA-256 `0e963fdd29d5049f61f3dc137bdc9437473a0ad505dbcfc8925f0fcad46c5929`), `libpng-1.0.5` from `libpng-1.0.5.tar.gz`
  (`b253ab276870c43f9e0e3cb1084f92fd4d11d9d8d250be48504e04336974de63`), `zlib-1.1.4` from `zlib-1.1.4.tar.gz` (`9e3e973174f9910fd51539ef9ce94c86a3943d4f897fab8e9adf4b19e6a8291e`). Where the archives were downloaded was not written down. Their licenses: `README` in `jpeg-6a`, `LICENSE` in `libpng-1.0.5`, `README` and `zlib.h` in `zlib-1.1.4`.
- **The library source** (`libs/`). Written in this project. What it follows, part by part: `libs/README.md`, "Where the text comes from", and `libs/pc/README.md`.
