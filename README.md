# What the Silent Hill 4 decompilation needs besides

The project [silent-hill-4-decomp](https://github.com/majbal87/silent-hill-4-decomp) writes the program of Silent Hill 4 (PC, Konami, 2004) back as C and C++ and proves it with the compiler of that time. This is its second repository: the files
that it needs for that and that are other people's work. **None of these files is ours.** The files are Microsoft's and GOG's, and we changed nothing in them. Nobody here can give you any rights to them, and none are given: no
license, no permission to pass them on.

**The game is not here:** not its program, no picture, sound, film or text of it. You bring your own copy.

## How to use it
Not by hand. In the folder of the first repository:
```
python3 -I tools/setup.py --fetch --game "<the folder with SILENT HILL 4.exe>"
```
It loads each file from here, compares size and SHA-256, and puts it where the tools look for it. Address and checksum of the list stand there in `tools/needed.txt`.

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

They serve two things in the first repository: the game itself, and its folder `package/`, which holds Konami's five small programs beside the game. Where a table says "`package/`", it means those.

Of Microsoft's products only the files that are really read: those that the link takes and those that the compiler opens. The seven files of GOG's are read by no tool; they are for starting the game or a
program built from the sources. Whoever wants to compile something else with them needs the products themselves.

Not here, because they have a home of their own: [wibo](https://github.com/decompals/wibo/releases/tag/1.3.0), which runs the compiler without Windows (release 1.3.0, file `wibo-macos`), and the other free programs
that the README of the first repository names.

## The compiler
Microsoft's. The archive is the one of github.com/roblabla/MSVC-7.0-Portable, release "release", as it lies there: compiler 13.00.9466, linker 7.00.9466 and the headers. Some of the headers in it also name others as
authors, among others: P.J. Plauger and Hewlett-Packard (the C++ library), Intel, AMD, Digital, Silicon Graphics (OpenGL; `GL.H` and `GLU.H` call themselves its unpublished proprietary source code),
Data Connection, and the Regents of the University of California (parts of the WinSock headers).

| File | Bytes | SHA-256 | Needed for |
|---|---:|---|---|
| `compiler/msvc7.0.tar.gz` | 11,686,116 | `9b995af7ff4b31f7d8cc91194f54e21a0a07ff6be360a94e9aa3686649b3f072` | every check: it compiles and links the sources; for `package/` too, four of the five programs |

## Visual Studio .NET 2002
Microsoft's. Version 7.0.9466, as first released. The files were copied from github.com/ifarbod/msvc700 (commit 97fe4cd), not from a disc. That they are the ones Konami linked with is proven for the libraries:
no part of them that is in the game differs from it in a byte (`oldnames.lib` and `oleaut32.lib` leave no trace in it). For the headers there is no such proof; but `strmbase.lib` and `movie_graph.cpp`, compiled with them, give the game's bytes. `WinSock.h` also names the Regents of the University of California.

| File | Bytes | SHA-256 | Needed for |
|---|---:|---|---|
| `Vc7/lib/libcmt.lib` | 2,835,338 | `8815af7b9b6e0e28b77708ede25ab7ecfc4b05e1d8811f092c516cff5ce19d94` | the link: the C runtime, static, multi-threaded; `package/` too |
| `Vc7/lib/oldnames.lib` | 65,372 | `61d891d7f53dee0b38d22d6dce04374ce85e101a5a1b6c981269274979f073c5` | the link: old names of C runtime functions (_access for access); `package/` too |
| `Vc7/PlatformSDK/lib/Kernel32.Lib` | 182,168 | `96bacd10af0d93868e98a9d06ebe22b72f0b2be6b74dbb5abf2095caf3618c83` | the link: imports; `package/` too |
| `Vc7/PlatformSDK/lib/User32.Lib` | 139,502 | `63be347f100033196dee223bf4772779ec4cfc6f05e081368f7649578130a40c` | the link: imports; `package/` too |
| `Vc7/PlatformSDK/lib/Gdi32.Lib` | 80,910 | `b7bf99bcb8732411b37d2233cd6ea233820b811a2628cbe23ccd11abb8d29836` | the link: imports; `package/` too |
| `Vc7/PlatformSDK/lib/AdvAPI32.Lib` | 150,902 | `e720f1eb75e81c0219918fee6b7b7fc5dd2360e6e1c5da8d7440e4c82c0348ba` | the link: imports; `package/` too |
| `Vc7/PlatformSDK/lib/Ole32.Lib` | 78,144 | `ab8b125800130de625f68dab1df2d236fa6c6ac94b64b0bd4564431285a262a2` | the link: imports; `package/` too |
| `Vc7/PlatformSDK/lib/OleAut32.Lib` | 84,486 | `edf7ae847586021b64175fd8b501119b78cc5a3ca148462bd4389df84ade2b75` | the link: imports that only code of strmbase asks for which the linker then removes: nothing of it is in the game, but the link stops without it; `package/` too |
| `Vc7/PlatformSDK/lib/WinMM.Lib` | 46,562 | `64e7af332c3c9f8a8337630b2536761323b8f6b23a76e7bf068d58a3a06796e1` | the link: imports |
| `Vc7/PlatformSDK/lib/Imm32.Lib` | 19,946 | `0aba49fc6d97141302aafbc4ff51d65dbf178f1da8a284732171fe4edc647c07` | the link: imports |
| `Vc7/PlatformSDK/lib/Uuid.Lib` | 1,265,694 | `89bc37c453ac94b903478c4901ea41dacb61b3b6c7972dfcfd0e8309abfd526b` | the link: identifiers of Windows' interfaces; `package/` too |

The headers, in `visual-studio-net-2002/` too:

| File | Bytes | SHA-256 | Needed for |
|---|---:|---|---|
| `Vc7/atlmfc/include/atlbase.h` | 163,336 | `f9efa12254cbac9acc9e370f21aed69e9ea8b82583a0d2eedf16b87c9e7f8e68` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atlbase.inl` | 10,561 | `9e50ba0232fd6ba8bdf4fcf368f4ce91cd68b10361d97c6120aeda6cbebf69f0` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atlcomcli.h` | 52,866 | `7da68eb1540007c6abef03f45ec066df3336c5e1762996bec28239c42c9ca1fa` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atlconv.h` | 21,334 | `db8654ac553ce2f6bb8b907d6d8c2f7999c4b1f606b81c3bdc8afd1b38cd5900` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atlcore.h` | 15,344 | `46f065ca53e5741f21b222c196db5e0887262952e37ea93f8d32d47834badea9` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atldef.h` | 7,239 | `17ee1da1faae65afa152a40d40bb09670a573d4ae2d1238d8550dd927b6bcd1e` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atlexcept.h` | 2,298 | `c212f055a8f0fa10ca1cd03face85595825d00dd50b28abe48c7fdd94b875b46` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atliface.h` | 92,414 | `d8b9053d7114088829989029b22828398e67c0013ab8f7f6a9db3f22fc26694c` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atlrc.h` | 963 | `148e83c6a5fc418af03ccdd369d8abb251c4f075e2283f98c594212a0e26c491` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atlsimpcoll.h` | 9,498 | `29b27ad030ad7a202d655978ee13e2393612ad7f58f985fb4b9cec2deb3948f8` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/atltrace.h` | 10,917 | `4e8018772b26c62caa91640e8256c3bf63019478998176fa2f7b327e52422d6e` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/atlmfc/include/statreg.h` | 32,221 | `5506909486d1d1d1eccac61a345efe2410c05f53626ffcb12e914a15ecccde16` | compiling src/pc/movie_graph.cpp; `package/` too |
| `Vc7/include/ctype.h` | 9,969 | `5872bf5564aced8eeacd6fea07bacd6fbe99dfd431946d58ce6d1ec381fe77a1` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/include/excpt.h` | 3,569 | `ab38ae3d19f7cf7e9ae08e624ed320baecc6d47d26f0ed4a94ec7005ea8a973d` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/include/float.h` | 11,292 | `f71a5f869a5c2af1289eed4d4e9c2e43fb429f1bf6cd057394a8f913fed26c0d` | compiling the SDK's three sample files; `package/` too |
| `Vc7/include/limits.h` | 4,117 | `8104bad5bcc01dea0f1e4fa6c6a88ffedfd698fe0ac4fce0127ca8fba8f38414` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/include/math.h` | 21,414 | `45636258c2ffccc6d0bb8d605b0e0cfd3924837b731928e1d65436be8b5292ab` | compiling the SDK's three sample files; `package/` too |
| `Vc7/include/mbstring.h` | 7,388 | `b1b3bd22c9a199a8aca770ee50f8a82b3e21025ac456b75e460a650ccece0841` | compiling strmbase.lib; `package/` too |
| `Vc7/include/stdarg.h` | 6,132 | `d72c8ddf96f0ffd41caf2a96a032af21fc8df6273283fda4c054a282cb6235dc` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/include/stdio.h` | 11,976 | `a98351be2d430c0c8f8e1052bc5c582b5b6842844c53f1266b5e093bf69845b0` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/include/stdlib.h` | 14,185 | `54932368bd473eebf853db9e4d83507a6fbd6ccca530e1f7fb8223465417a176` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/include/string.h` | 7,707 | `838ab315ee7dd5fb1f4c2b0e9077d7ba3d52c3a10fb8ea55ba88e5c6bd2b0cb6` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/include/tchar.h` | 29,475 | `048c9940cfae1150676e80dc9a78a2a95757328b4533ac389854ecf5a1d8a52e` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/include/tvout.h` | 3,917 | `0856762e9e868c79bfa6fe6a80c5bf860ea6c45110d327329cdf5a7eb9dd527e` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/BaseTsd.h` | 6,820 | `7048efb55beccbfdc8f65eec7c6da9e62fbeca2bc27bbb61594d2e1a35cc7df4` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/CdErr.h` | 2,242 | `bf32afdc975ba03781b01dfc7b3a450787cc213257a3f4b7f53ec168ce07dd7c` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/CGuid.h` | 3,975 | `8d50856479fe2fc4d14430b4b3c940487919d391a4312bf298835770e31f7a44` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/CommDlg.h` | 73,255 | `d4817259ee3e94e5c45e866b55fc7bac48dde7ebc9059b9f71518ef528ee75e6` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Dde.h` | 5,491 | `b6cb1b3bdb2e0538f4d632b23fe0cc14b783bf38ef89b19a80407ab98fd201fc` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Ddeml.h` | 18,232 | `dc22392cdafe53ee531017b58d22075f1ca747b9124c36b88a7f031763fc2c94` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Dlgs.h` | 6,136 | `5e71a1cf7217ff00f008eed8abef8b63d2308b1afeb4a6274ad55104a17a679d` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Guiddef.h` | 5,079 | `acfa27cc0b8b66d475f26808a51698ccf6c37c526220b0b97271cf788afe3db2` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Imm.h` | 26,346 | `957f5c5bae35ab1789e752e65ab52705bd505d45028a04cb2463c1f3d475b4f3` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/InitGuid.h` | 816 | `422ebcf50b8e8ad2f21a06e7281540f759237eabe37e445605fc45cc45d88314` | compiling strmbase.lib |
| `Vc7/PlatformSDK/Include/LZExpand.h` | 1,818 | `9e14cae95284c4b5cf5272aab41d50b9dfe2d413041815e9aad86dc890a247a6` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Mcx.h` | 24,465 | `a01f5381c7d65fc7a0b8945821d2f02ef953814a243e92237bad97b5239921a2` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/MMReg.h` | 150,711 | `a9601a781b7d27374abb8dce9d49ce4518ae9433110e22b6b8c9d8d5a5bcc72f` | compiling strmbase.lib |
| `Vc7/PlatformSDK/Include/MMSystem.h` | 175,167 | `71688839895a783fc4a6630c314050d7c66f06daf8037ed8bb96e4fe1dda9bc5` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/MsXml.h` | 459,160 | `b174264f630921ec25088049cb3e03db81be24e8fc3230b4008b92d0abdf45e5` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Nb30.h` | 12,842 | `06ea9809f8ab6c0fc57f89b225b70c1a254310e7c16b8c4ec9626fd718fc543b` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/OAIdl.h` | 212,712 | `e1c00448d5c85c3de34a8836b52ca28e01c776eafca14621b868e63baeb26e4d` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/ObjBase.h` | 31,179 | `0bde478e49bf1cf1c926283b56ea9ede0da377f570358d799377b52243c30387` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/ObjIdl.h` | 428,520 | `554e6ce1b92558b36012c8628b80babfa37b81b9d5ac82b6e50836f193610923` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/OCIdl.h` | 240,818 | `f5f89a60415afbf9ebfac7bfcc1c02967daefe4e23be668d4983ace4ad278caf` | compiling strmbase.lib; `package/` too |
| `Vc7/PlatformSDK/Include/Ole2.h` | 15,919 | `1face3bf34a5cc01c05f642f748d2f7b79fb86c2df371c70eb3baaf1797beef8` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/OleAuto.h` | 48,141 | `75f9d08192505cf21d6f73c271b74ce7088d8dbb5235cc15596546536408e5c3` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/OleCtl.h` | 22,388 | `6512332215547cf503871378581b9dc4d5822421eba5394c12088878028d42ea` | compiling strmbase.lib; `package/` too |
| `Vc7/PlatformSDK/Include/OleIdl.h` | 146,593 | `ccc73b65d19ab9da5e79fa35dfa726039edaf760b498d9d9f171d3166702c86a` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/PopPack.h` | 1,018 | `829888e896f9400c936d4afb89e070160e2a9626c9ecece624ed3f6943b7868b` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/PropIdl.h` | 44,698 | `9ff57c0172112024f3387a9285ed83fa2c6e16baa7f8c9e83d505ef221cc3e07` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/PrSht.h` | 35,937 | `72fa913ef3c665492a5675d06dab8b19fb214ab71d7ff823b78dc782744f4324` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/PshPack1.h` | 915 | `32f8fb0648db4564c4e0501b2a5b1f1bcac3f89aa808bbd873f327561d184dbb` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/PshPack2.h` | 915 | `8c3a4e2bab10c86d007c872ef0196599beb892f793cc3a92bd09866886e72e2c` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/PshPack4.h` | 915 | `73595d2f1bdc362ddf962cc9721832960df69dd53221820053d83e9466ed239d` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/PshPack8.h` | 915 | `d9195e68f7a9e618533d1dfb5917cde890aa1a4f47c32e3a7ed0dd7b542636ce` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Reason.h` | 3,180 | `874bc02b59d176d65d50b8321ee2e110fbff9c971eb69407b39faf94dfb597a3` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Rpc.h` | 3,726 | `769cd17b4992b2297f5d662832ca1bf20f83f00245e68f0825d0d5857de8dffd` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/RpcAsync.h` | 9,001 | `1e96c9922b958b730d5446a67f1810ca6667c8bdfe7909e278d6e77b9e67601f` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/RpcDce.h` | 48,638 | `c26da42997b779ea9cc0bf50658faec01f2627938aa0be73728160597b0489cb` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/RpcDceP.h` | 16,546 | `d5c15b942e3e9419d234a304fe46c3bfd29847127b8dd957250d1849ed698cdd` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/RpcNdr.h` | 75,998 | `77976cfe96a86b3bf2797bff212a7a9ea308c518823623ed99a1e3a72ead5cc8` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/RpcNsi.h` | 16,403 | `0ea9d4546b524a4f220d108d10c041d820f2b6fbc56338cc72d460e04b7af2f5` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/RpcNsip.h` | 1,310 | `081c562c4dcdce78cf4904b30e08baa10364c5c7dace5d8ee005344029fb8f0e` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/RpcNtErr.h` | 1,927 | `777beed6d3eaaa39ee0f9b08fe64093649378ad8a69d93bcf844c1c213a2d28c` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/ServProv.h` | 7,139 | `851231e38b04a9beca72bb8d59741865b25664f6c644cca3d94f8f5251c6fae1` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/ShellAPI.h` | 30,832 | `5e4136f1f38ff3c8fc421758c4bbe3acb99e22185ad89e8f5fb41aaec45af789` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/StrAlign.h` | 12,253 | `791fd09c603ea4636b275982f322a2a0459410ed3570514c5a8b9f69266936bf` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Unknwn.h` | 16,410 | `2d75cedc107962d5d1736d5abd8f2e48a8bbf7ddc3890dcac16adb4b3e5147b6` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/UrlMon.h` | 235,662 | `852f76d326e495c2e50911811f19f609f3a9856068a9011be20aee20d3cc7bc1` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinBase.h` | 207,701 | `05fdf5fc2ed3145ffd0175e31a0f7b00cc314128b7b302320832206f40c76772` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinCon.h` | 18,211 | `eedd44db20190825063a6f92c7266d148186e3f85515e90720f09c18cbe498fd` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinCrypt.h` | 648,795 | `630192c808346711a792bf258d23d691c81245114a4ed33344479f64ec7ab3ca` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinDef.h` | 9,001 | `9ae342ce3716afc44178473eabb692b99807d4a083ec7275689438f557f291cf` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/Windows.h` | 6,334 | `c5ae461b1a3cbee914eec883ef55bd7dfd3eb287a8f178c0ed71eb3d1b1fb6f1` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WindowsX.h` | 75,186 | `af54405ccb149aadb9ab8b6b96d34e1ca3675cbc1a27c4b6aa51d3321f9d4af1` | compiling strmbase.lib |
| `Vc7/PlatformSDK/Include/WinEFS.h` | 4,967 | `a7c556afe0d591bf0a76b6181869c517d37d7790026c376c8d85e78430cfa73a` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinError.h` | 595,881 | `27b4a1fc6bb7719b09f098e0b5af8a6d52c1fc21f802f6e2e268694c715bc5c7` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinGDI.h` | 182,769 | `8c4372f6a0e4afc5b87d776f9b8fe23882bd2653b2510bd9fcc50b990cdffd66` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinIoCtl.h` | 123,645 | `856f14ed28fa3d8d33806147e65163cee7c27d60d2ef55a8348fc36a2e0d4139` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinNetWk.h` | 25,799 | `5bbd10f956229ebffdb17adca2bbe04af89c633cc7b79055b00e7f742aec94db` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinNls.h` | 58,057 | `e5ee5ab6814367250396df8d981bc046c0fa6e8af780e521c2ef4604d0117bb0` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinNT.h` | 299,907 | `973647f7e3397f96e6b4f990c367b744e2fbffc4a6033cd4015ce48d5c56a746` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinPerf.h` | 33,038 | `5e4cd5db368ed6206edeb88ea751fe93bceec0b74fb33c557ace62d576129a9f` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinReg.h` | 17,860 | `58f78e9e5b195e50ea2faf7ff5ae5b7b1a6a62fe1da4a1ea863b04da36506c61` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinSCard.h` | 38,912 | `d2aca4b69f798781f265caec4a667cb564f67fff589fbb4ea7c9fd10ce82b3d7` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinSmCrd.h` | 13,083 | `d76aa6f2bec67a388de742be4cfe37e97d8955694bc4d39fb9dfd15a77fcbff1` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinSock.h` | 37,653 | `019ff0d4bd8f2d3551ea6a8631cafc463d2168b8d17ced8031622ec088140b92` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinSpool.h` | 77,212 | `80e915d166a8aacc4f5e2d723ee9c81ee39fc98b2f172e9a5675521a2d50fe34` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinSvc.h` | 26,780 | `20a2cf9c5f245eebf0f6e2527dedb8be599bfe7b87c20aa52693b4b15d57d2e8` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinUser.h` | 280,124 | `3981dc7c57f67be9df401a62112c3a29c5ac0d5c47c2d2467011069bbcfec235` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WinVer.h` | 9,721 | `4286e90e1c5e0f053559c15fb636cb50627b937576233f518cd27e43df1edaab` | compiling strmbase.lib and the SDK's three sample files; `package/` too |
| `Vc7/PlatformSDK/Include/WTypes.h` | 30,546 | `23761d92a5aca9ae202f5153ed7aa0e7d2b2e8cefe29bba03c6eb31d89c6c97c` | compiling strmbase.lib and the SDK's three sample files; `package/` too |

For `package/`, in `visual-studio-net-2002/` too: MFC and ATL with their headers, more libraries and headers of Windows. The compiler, linker and resource compiler for them come in the
archive of `compiler/`. Many of the headers lie in it as well; they are here because the tools look for them in this place. MFC, ATL and the C runtime are proven as above: the linked programs
are Konami's files, byte for byte. Five of the import libraries leave no trace in them: `MSImg32.Lib`, `Odbc32.Lib`, `OdbcCP32.Lib`, `Urlmon.Lib` and
`WinInet.Lib`; the link asks for them all the same. `WinSock2.h` also names the Regents of the University of California.

| File | Bytes | SHA-256 | Needed for |
|---|---:|---|---|
| `Vc7/PlatformSDK/Include/ComCat.h` | 31,502 | `9ad1e71dbc4419f5cb1a75315479ff8e294e5e388db7b7cf64830cb2a0630d9f` | compiling CheckSpec.dll, sh4check.exe, SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/CommCtrl.h` | 327,926 | `a427dcdf2df1c779b73fa54503d48d009d2d470ec9a547bfbd3c8d70317ac157` | compiling sh4check.exe, SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/CommCtrl.rh` | 8,401 | `828762f2dc60260337f0adac9619c0b983e63f23dde82b46439cb7e4790b2ba7` | the resources of SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/Dde.rh` | 801 | `ca9ee69286b7f8bd7e15cef7e34e2587aeb88e49673fff436f2e811c6f513c85` | the resources of SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/Dimm.h` | 210,703 | `32ae576a96e158500535d359f1407b1c08dd55809b4afee4fe708f8e980bef6c` | compiling drc.dll |
| `Vc7/PlatformSDK/Include/DocObj.h` | 48,352 | `fe196083abc2306a7af2d50d3c9c95f828ffbc2ade8cd5912428cc07e7c288a6` | compiling sh4check.exe, SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/ExDisp.h` | 251,128 | `732bacafb93a0978f447bdeac2920a95f4e79878c4853367908a471e65c40e20` | compiling sh4check.exe, SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/HtmlHelp.h` | 18,327 | `cd856c0f811b3589802f56fce45651e4a41c83a1ef00d586526f1074cc917f78` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/IsGuids.h` | 747 | `ba8aa910d46338c174a3f025e055e35e78eacd8f3eeb35f0775f4629e3490abd` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/MsHTML.h` | 1,928,205 | `be6f4bae3db5fd624111b048c80a7c5bb72e025cb98af0516b9d1937e7f0c610` | compiling drc.dll |
| `Vc7/PlatformSDK/Include/MsHtmHst.h` | 43,784 | `2615aaf7c72d3ba420f0f76565f4f467d59732ca5e683aef4951b07b40a38499` | compiling drc.dll |
| `Vc7/PlatformSDK/Include/OleAcc.h` | 72,275 | `d35c6bf23772c0db64215a9fa131f116e5ecf54663d7cb3411e3cdc422fac026` | compiling CheckSpec.dll, sh4check.exe, SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/Qos.h` | 7,287 | `c96e94cca8e62a3dabf61c8cbf84863084e748d6c4734dc43a64f6a2008463bf` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/Richedit.h` | 36,833 | `565fa30a765249cd89e594918578c85d3d1a98371ac03fca4cb8d481c60a9f79` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/ShLwApi.h` | 58,594 | `c1a98268476f47a9bc3c090258da73d5ae9bd0e07e49beb1f2869c81b423547a` | compiling CheckSpec.dll, sh4check.exe, SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/ShObjIdl.h` | 292,498 | `18ec0e88bc95776d26b9b526030146217604d4763861f0361e30cd22b6f7b470` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/ShTypes.h` | 6,486 | `86115fb60db50fcfa3af5782103fb0432b176251d1fde7d53775c686212a75f2` | compiling CheckSpec.dll, sh4check.exe, SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/ShlDisp.h` | 304,826 | `da2c1cfe17d1aab0f65d2fe72afda17a2af59668151af825b40c035eb9a9d021` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/ShlGuid.h` | 26,839 | `9770c47e8fd4cda101b94057851a2862878116a2e10358e25671cb7cbf339154` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/ShlObj.h` | 144,876 | `81b622958a99fcc882345e1f2a585c48f81bdfa3634071e5f50482491e107b44` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/WinNT.rh` | 12,766 | `a19c373f1a62407f5a0d88f2eefcfbcef7ab43f1fdabb0587c983bb9449ccbcf` | the resources of SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/WinResrc.h` | 622 | `37196b88339f4f21451e10866c6b65c6a408688c3f6ae55e2759d9b53bc55406` | the resources of SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/WinSock2.h` | 105,695 | `ac34f9787634ef85cf6dc998e626130ac5398ce6849682232e8173c211b1ba6f` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/Include/WinUser.rh` | 49,453 | `a92f5218e17e55660ebb050625e8cd6169d26613c7c88c79483b2a2b209e419f` | the resources of SH4Config.exe and drc.dll |
| `Vc7/PlatformSDK/Include/zmouse.h` | 7,297 | `6607d6de98850856b261efb6dfd3500f4d7d8cb939af28b2d6fdad2c1fad87a3` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/lib/ComCtl32.Lib` | 22,306 | `dca9909ba049befc8b4026972f77dda9fdb2c95af961aea6d5a255e8f85ff915` | the link of SH4Config.exe |
| `Vc7/PlatformSDK/lib/ComDlg32.Lib` | 7,220 | `f4a248085f77d15a2aac6b50ad96d00ea81f0a2db9853856415d91c665609cab` | the link of checkdx.dll, CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/lib/MSImg32.Lib` | 2,150 | `bc6dbd5ba59ff86a436c477c31281c2f2ec0ec7d1cf42b5ebf1574ec02610236` | the link of SH4Config.exe |
| `Vc7/PlatformSDK/lib/Odbc32.Lib` | 40,532 | `780acebeeeaa8d24202f0bb1534cfe69cfdc7dfa95f7b2b3a8d3e411c5144ded` | the link of checkdx.dll, CheckSpec.dll and sh4check.exe |
| `Vc7/PlatformSDK/lib/OdbcCP32.Lib` | 64,818 | `0a7aaffeb34ae96c84b5210a826435eea12de300f6cdf76635096d77303962d8` | the link of checkdx.dll, CheckSpec.dll and sh4check.exe |
| `Vc7/PlatformSDK/lib/OleAcc.Lib` | 5,178 | `a765fdd30097cd28b21ff8ecf4ce4540ff5533bb1142825855147c176c9056be` | the link of SH4Config.exe |
| `Vc7/PlatformSDK/lib/OleDlg.Lib` | 6,678 | `8c2b580812ffad1f064548365a2177efaa28ac1b06924c63f86090156da70876` | the link of SH4Config.exe |
| `Vc7/PlatformSDK/lib/ShLwApi.Lib` | 64,890 | `7f0639869c17c704a040b12b1df57d51f0b70d82d27bbd2badabd1c64a550ac0` | the link of CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/lib/Shell32.Lib` | 77,128 | `5840cfc2846bd43833ff01f460992fa9be4ec0179e11f2d6eb31b693cf66f85d` | the link of checkdx.dll, CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/PlatformSDK/lib/Urlmon.Lib` | 16,964 | `2d1f861f01df0ef21ff345fd3ae477535b252b700d745c7995c1d12b1f157b2f` | the link of SH4Config.exe |
| `Vc7/PlatformSDK/lib/WinInet.Lib` | 61,346 | `9c4423ec440a7454196479e159a01444a1909d16c970772b08e2d34b030517ea` | the link of SH4Config.exe |
| `Vc7/PlatformSDK/lib/WinSpool.Lib` | 46,230 | `adba7183c4a36cb07bfd81057c32f3ddffa1c2bd5809cff5366c4ee348428e3a` | the link of checkdx.dll, CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/ATLComMem.h` | 3,005 | `ec2cc4511ba4ec9d1d053eff2e20f5ee89bed6d26ad61e1be1c6911e28036efa` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/ATLComTime.h` | 10,861 | `16a57c1016bc11f31c13db68263b124b5182621c4aebea257abd15cfe1b7d540` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/ATLComTime.inl` | 15,784 | `64fe667805fc7f99cc253174748888a9c96423a8c082276af1bd48df541facd7` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afx.h` | 55,165 | `e07659c0ab790ac23d068df9557c5711709e90e125f5a22620a4578ad7889451` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afx.inl` | 11,314 | `4db8d8606755dc7ad0ba84a468a3a9db9a2f3625dfbe261a6479cf11cd27c988` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxadv.h` | 4,879 | `4f7c6743826985a444b4434588c33e1e5833513584b948b70911b2a0978bf9bf` | compiling SH4Config.exe |
| `Vc7/atlmfc/include/afxcmn.h` | 55,420 | `f3fff9a5d7ed3c2d55ef7684e5f062d5774b3e7807dc4b9442cd9aa45c978203` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxcmn.inl` | 57,352 | `f6d0ee6587c7542147feeb26cba3d6bbe7a151accd0b09f92c88067ee487be8e` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxcmn2.inl` | 26,679 | `398222df59b12053cd4d51ae71e1e1981bba3def22850c95ddb1b2c71bcf93d0` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxcmn3.inl` | 10,496 | `ed23a4af4502afc8857fc00b43303b7cbee2e04174e973ab9d87551a14a86b6f` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxcoll.h` | 36,749 | `6d5aea9c4e75260d2e14bcef9ac4dbb2d10477697421bf6b6619b9be62ecad6e` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxcoll.inl` | 23,073 | `3ef051bbf4ef9f3f83f09f9db4c4ea61d2f37eb1d528e29fd3fa747654a80a74` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxconv.h` | 2,016 | `5379a442f882b803558f7d64b9581a10a4afdff2fbcd6441107a08693f4a8157` | compiling SH4Config.exe |
| `Vc7/atlmfc/include/afxdd_.h` | 5,598 | `4df6f500ad36444a7738c4e01e7fedb7969c089fbbd8f6a09186d4521816f171` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxdisp.h` | 43,024 | `4825c52622fb12aedb4a937fdbaf2baa9b11a1a3a0da53caa2d52cac30b47a3b` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxdlgs.h` | 24,227 | `b428d9028cd2a54bd7aa1fd1d35b5701d66548fc03e6af320ea2829f2fed16d9` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxdlgs.inl` | 6,175 | `6a78ae35aabc441a8a2b6ff167cc2768b334f194f7aeb8045a85eb85fd8c6e48` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxdtctl.h` | 5,433 | `21567d3ec29f51c65d6f704672622dae694999dd4e16c6731e63014753a667b9` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxdtctl.inl` | 4,461 | `8b96f97c052ddebb824031b642e254e67c44c004781b52ec920093fda2996879` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxext.h` | 38,585 | `fca30d92f95f65e214eaecf87897d6315b77b342e348431613bc71ecafc14710` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxext.inl` | 6,404 | `5cf05d12d419ac65d8dc33e07ccb92ab50dc5d6e73d8429afd5e900cffd6d185` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxmsg_.h` | 45,355 | `29ffc81138d63fb764690ba49be14fae40cfcf274051e61328d0e45391d7e2c7` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxole.inl` | 14,193 | `d5b599e07b83e016e8e9c0145220cac5b72ccfaf647a93018a19d32b35c09d7b` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxplex_.h` | 1,376 | `d1d6ffc755448091e8131ee61efc5651e7676ebb96dd10cbdca5e4e1a6d437fd` | compiling sh4check.exe |
| `Vc7/atlmfc/include/afxpriv.h` | 26,604 | `236c3033399e445a535fcd81f615db6e8fa2ad99c0325d466a79122a14ae9452` | compiling SH4Config.exe |
| `Vc7/atlmfc/include/afxpriv2.h` | 5,810 | `f6e6e4dd57f0e18966ac5fca5b40f1127423409787f8cad06847aee04be70c47` | compiling SH4Config.exe |
| `Vc7/atlmfc/include/afxres.h` | 34,259 | `18b46db69987fed44caba777066e9ad4b913f6d16e7066d9148243689bf42fb8` | compiling sh4check.exe and SH4Config.exe, the resources of SH4Config.exe |
| `Vc7/atlmfc/include/afxres.rc` | 10,927 | `51ad4379bdeb070c739aaf0196b4ce03cc79b0ff4350f7ef8de0c57de7e69d31` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/afxstat_.h` | 10,533 | `4484365f5f98cd38321466d81c13615409721ca11455ec1456fee5468588c0d3` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxstr.h` | 3,461 | `e662ae92aa78056f672694e20424ce01c523ff6a214a3c3a45ecb257dfc2ebd4` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxtempl.h` | 56,372 | `39be2386895c0155adead0f3d2134448703dc4d5ce2f67b413d5904e88a4688a` | compiling sh4check.exe |
| `Vc7/atlmfc/include/afxtls_.h` | 6,845 | `1d1e8cb13df1b7ed764a6f6718bf4a4e6f6f639bf9e18a843ddcf836c60c1d31` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxv_w32.h` | 6,204 | `52c80458250e08c4bdf1f65b013a4b490871f9bdae517f605a5774eff48601e0` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxver_.h` | 12,193 | `33bc37f6794f494828a2dd847d77621b21eff4fb421ff2d801e646d40d0f0d2b` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxwin.h` | 168,881 | `353a658d88a98798c9ad06258943c02621da6fb180cd0169cefb81d782f20359` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxwin1.inl` | 51,530 | `b612d356556af9c54be20f796f8fffbab16ea23b52392385dadc9354979dea74` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxwin2.inl` | 61,069 | `e087f4c628daa4962430dcbb80aa8974f735b72a44593a2a7ef78f08ccb8702a` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxwin3.inl` | 1,545 | `4423ba159b803983ebfb6d8ea6c12ba3d3fc4b2f10e27b2004d10ecbfdcc21aa` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/afxwin4.inl` | 6,362 | `94f06b8c2e49daa9c5debf33bf48f415ae871b94236cdb54541ccc924e99b535` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/atlfile.h` | 16,014 | `f8886ca188db2b06c51201ab058f44093fdf967d5d93292bbd2e3b482f7f28f6` | compiling SH4Config.exe |
| `Vc7/atlmfc/include/atlmem.h` | 4,208 | `4ad720ce1eb0d306dd14575375b2d3ee366f1594e54859d88fc6762b6dcb9ab2` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/atlsimpstr.h` | 19,728 | `8a6ed6c2261f395f1814e564f4d84250d41864ad491bb70c8aeaf81277dfcc13` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/atlstr.h` | 24,038 | `f184b03a27f3ed6a164939de276614ccb62959eea4189d0da01e69aa2b061a9f` | compiling CheckSpec.dll and sh4check.exe |
| `Vc7/atlmfc/include/atltime.h` | 10,823 | `fa53aad7348a3f0df67a42bd7e21d595ffda961c13e587bfc50335ee87e78dc4` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/atltime.inl` | 13,274 | `f62ccbc224bdea0d2371dc0c095c3022c2691b396e66486146ab988d703ce1e8` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/atltypes.h` | 8,234 | `61dec2fbea8cc3e534a4b6a54b82e54cdc7bba15f758b33785ff1c55faa5ffe4` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/atltypes.inl` | 11,314 | `114a09b5bded1c929ac6f059bdc1ecd9b73b168a07a66eb2ec8a82a2f9d81628` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/cstringt.h` | 63,224 | `e22ec4c8bf94c142629212092dd29176e0efeff9297770d954723cdb32b8813f` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/cstringt.inl` | 2,121 | `50375a1685b238fa47e57ab9fe522beb090632b522b8c586818675d9c9149912` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/include/res/95check.bmp` | 338 | `d4f6f3f9bf38396dfe3e590650308c81395f9873ae257ae639cb3b63b150bb10` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/help.cur` | 518 | `f243815541b6b77a91bed8d2408c9d6e56eb99448bf5087411b70d7691da12ca` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_orgh.cur` | 326 | `02d2504097bf062cb644f618ed3decc0f33f497cfbac802a17629fd2c6d08cec` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_orghv.cur` | 326 | `3488a52e2ecdc241046ed1b82f6017c8690816a01e72166e4077e6791019f96f` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_orgv.cur` | 326 | `4e4fee1a029e05a4e8ca9b6ef962870c26375dde3ab5b354e749a8050c3a5bd3` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_pane.cur` | 326 | `7925bce3335ab07187e3d490008ddc5ed6abb6215eb6d63e3f2172db1453306d` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_panh.cur` | 326 | `7c622c249874e85ce88cdb2545765fa1a943d54ba949b8bb526976816bee6e49` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_panhv.cur` | 326 | `1af8086b4f11bfb44c8149d85bb21b188cbb7ceb707308303c9fb8ecd59d7716` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_pann.cur` | 326 | `ced0e3e7959652d7285a2cb696a6b662652d0464f5711449317f7f514309cb03` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_panne.cur` | 326 | `ab328914e1f55f5570f5c9c67fbedc58bf0d7d6c9353fe43bfa39fa264f57da8` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_pannw.cur` | 326 | `7d09cd4123947036b33f88efbae169b6ac8a93d1e091976c9533bcdc9792c0e4` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_pans.cur` | 326 | `068f34753ed9af92357cf5a16751a8ffc322e318ef1f529239ce7bdfaa3a5b7a` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_panse.cur` | 326 | `cd1582f4852f973c65124f02f246fd0e0290498c0e4b7f42eb088b8fcb91e317` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_pansw.cur` | 326 | `6d895b51e5f8c9f9bf39401d27f1bbd0cce7d598cef02a9eab8010f02b912238` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_panv.cur` | 326 | `fef106bcb17473db9b00c9c3cde652cf2634709778695798e9711f7315370182` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/im_panw.cur` | 326 | `18bad2b97fb836fc9dc130f75d47c6ffff01afaadec43ce7a1fc4ee9007c2ade` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/minifwnd.bmp` | 198 | `baf0520b920913155bcbede3d0ff5fae3a3506566de13a501f9aca07c15f9745` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/move4way.cur` | 518 | `084f182ffa817f29fb71a516185ac186341f88d32be4a946e354cdfce22c608e` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/nodrop.cur` | 518 | `f2bd3664bad34a3068b3290cae026ff5333feae416e1e59f6574f6d29ed34a36` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/sarrows.cur` | 518 | `a2bcd104cf45f2f46750e97051f35568fe10efd05238899677c63a589669a13c` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/splith.cur` | 518 | `481f69b4db9f712336cee2720f79e1f4bd7d285e8a9e99d056e262c0de26e43d` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/splitv.cur` | 518 | `0fca15e1097001fd2afd3cfbbbf96a4bb3a29171f01156617b15c3007ea5f65a` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/trck4way.cur` | 518 | `06741d6b71f0e624aa906601c089d9d76542410ac8df4331e8b4ee7e359b0f5b` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/trcknesw.cur` | 722 | `229ef75d125cb8b9e74263921a3712e2b689a89f9d28ee781f5e5b29aa83c767` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/trckns.cur` | 722 | `48fa5dc00d1d1ebbf9b7d5b9d19159a40f186c57ae59e4ca19e10f6cd5eed69f` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/trcknwse.cur` | 722 | `8cfb5e3e623a19924891bc1667b9109a7d22be2476a46bfe498ec0e54293db8a` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/res/trckwe.cur` | 722 | `0e74d8d773bc2871b8bb754b67f162ea8e903eafdd7f123c6c3d09bb8cb347d2` | the resources of SH4Config.exe |
| `Vc7/atlmfc/include/winres.h` | 1,151 | `c128d739f510b3f74b2a47b058ea371c51a24dabe24e21f2abacf2bb5b94945b` | the resources of SH4Config.exe and drc.dll |
| `Vc7/atlmfc/lib/atls.lib` | 932,792 | `e0d6d9bff24a1685afb5129acb2b96d91fbb34f3c0011ef936802c4998f872a8` | the link of CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/atlmfc/lib/nafxcw.lib` | 16,465,766 | `5c790fb05e41ea06edae2c4990f16c78224ec4ab99c459c0a6ba47bda2f0001e` | the link of SH4Config.exe |
| `Vc7/include/crtdbg.h` | 18,203 | `8ca3d402b67ee0dc02456020b05aaea33b71b3622a541ade51b05f5ac9878aa9` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/include/errno.h` | 2,422 | `d6e8bc6a655f1f66cfbe8a2a5dab28938355e2554d078defd5b4449fb0a2b652` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/include/io.h` | 8,403 | `b38743f69ce01df42a904458255975391e0c1f1e64a04222ab41d3871de12266` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/include/malloc.h` | 4,242 | `feb3688e6253c9d27abb8caf7d0e18b84f0d5710664e09766be5e544997b9d9f` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/include/mbctype.h` | 3,904 | `e9ce604ca41456b5c95e6c192e498d083fd17f55d2c68afe605ad6e97f5f5b31` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/include/new.h` | 3,316 | `ab717add7c888a20f3c80e02f469a84030954547073873be29b944eeb9168210` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/include/process.h` | 9,063 | `b6c9e02e8903191b0b0dbd2d5bcd5aeba291d302fc895c9f468bc71be5226277` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/include/stddef.h` | 2,698 | `cf9f45a16c327bbfc8f969d986901b8ea920d7a453ebe3c0f5025340d9d656ae` | compiling CheckSpec.dll, sh4check.exe and SH4Config.exe |
| `Vc7/include/sys/stat.h` | 4,698 | `347056bb5e49c2d595d91983c33f00b8bf87f2bfe50f11b0c9ffa3387780108c` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/include/sys/types.h` | 1,551 | `453dd3382bfc7dd0086cdec4648a0b667e1ff8277e34cff3213c737d1e7e247a` | compiling sh4check.exe and SH4Config.exe |
| `Vc7/include/time.h` | 5,639 | `727f559cd09a039bdd0461aa7391bc6e648fb4aa54ec642c9c01491ce49540d9` | compiling sh4check.exe and SH4Config.exe |

## The DirectX 8.1 SDK
Microsoft's. Out of `DX81SDK_FULL.exe` (173,778,784 bytes, SHA-256 `73f6791e0ae7f8a1d74f71d8ebe517a79c0cbf03fd344424696fd7a3816d2d02`), once a free download. `d3dx8.lib` holds three free libraries by others: libpng 1.0.5, zlib 1.1.3 and the
JPEG library of the Independent JPEG Group.

| File | Bytes | SHA-256 | Needed for |
|---|---:|---|---|
| `lib/d3d8.lib` | 2,466 | `5f410143bdc4fd43a2de62f03837aae135009952c08a1dfef19dcf2d898e75f7` | the link: imports; `package/` too |
| `lib/dinput8.lib` | 19,978 | `1aefd62d9df8a26aa312817bd98b2fc3340477b238c918fc9edc04f7498a5b34` | the link: imports, and the tables of mouse, keyboard and joystick data; `package/` too |
| `lib/dsound.lib` | 4,042 | `3149b985832bd620623630ac45a7dee69aa9fb61cba3a2991f438c360d2da449` | the link: imports; `package/` too |
| `lib/d3dx8.lib` | 2,150,226 | `39a8e21889a7c1f0b966f04a9e7d392de14ddebb3e091dfa1e5ce3e19564fc28` | the link: D3DX 8, with libpng, zlib and the JPEG library inside |
| `lib/dxguid.lib` | 104,752 | `73a147b9ff6e4527e543e9a436cb244adcdae4ad89b89df51a0634f9a8c13682` | the link: identifiers of DirectX's interfaces; `package/` too |
| `lib/strmiids.lib` | 262,536 | `7026a267078cf2a4b98f6b0abaff33cb9a0f2a65a65f98dcbc829dcd2dc74e55` | the link: identifiers of DirectShow's interfaces |

Headers and source, in `directx-8.1-sdk/` too:

| File | Bytes | SHA-256 | Needed for |
|---|---:|---|---|
| `include/Amvideo.h` | 19,849 | `6877b152ec8cdc50f1450256efca000dd0fa1372ceed0b3202efa65e29f8b5f1` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/audevcod.h` | 1,532 | `146ce761e08f94e9b2d3dd708099f8abbfcd26aa6768d33fdae7e97b5160d948` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/basetsd.h` | 6,820 | `7048efb55beccbfdc8f65eec7c6da9e62fbeca2bc27bbb61594d2e1a35cc7df4` | compiling strmbase.lib, the SDK's three sample files and src/pc/movie_graph.cpp; `package/` too |
| `include/comlite.h` | 944 | `f970f2bad71a3fe496f23bbd7fef89b1527564c02baa8cf57eaf2fd7b2386b76` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/control.h` | 178,266 | `cc9bba7524630e6e46d96cb1351dbb6f7553961d32e8c2d9754037785e84e5bd` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/d3d8.h` | 72,256 | `f7aa8a20fc0cf04e30e0faa8d2954c5a2bf9d34a1471a093e7cb36bbb0cba1df` | compiling the SDK's three sample files and src/pc/movie_graph.cpp; `package/` too |
| `include/d3d8caps.h` | 16,041 | `62ac869f16080b54185fd68b80a7d2829c49881adb6be6dc901cd99e7548fcc4` | compiling the SDK's three sample files and src/pc/movie_graph.cpp; `package/` too |
| `include/d3d8types.h` | 63,576 | `5fb192baaf08da895ec37e367d9e5e97dde5fb59ecf353d48aa93455abd968ef` | compiling the SDK's three sample files and src/pc/movie_graph.cpp; `package/` too |
| `include/d3dx8.h` | 893 | `67abeede962f8d5ea879d45617d17265be883abf547cb7af7ab8b679874fc8af` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/d3dx8core.h` | 17,103 | `31dc4b256fa533ea2dcdf2b80bf1d5a52f247ec5e2b647cec137e6ed619e9ef0` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/d3dx8effect.h` | 7,269 | `5c62ffbd8b584f0a281f9f9acbf9be568016146d163926d1cb8f43963e917f59` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/d3dx8math.h` | 38,828 | `bfdca3f289819c319375c9052d192f1d05aed71ada6547b1b576d97b95fe91c1` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/d3dx8math.inl` | 36,201 | `fc3d59fe5db1ccdbdceb3179f1d28f05a1bbd4d1b5d03a95d41a7603319f5688` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/d3dx8mesh.h` | 29,121 | `f8352e32755f8245a571cb01edc5ca5c630718ff67fe632f41a36022cf254e89` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/d3dx8shape.h` | 7,941 | `4e6cb1a06dc360af7c50ada9d60bce21772028dea13d10f82fae4ee42ac7c2c7` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/d3dx8tex.h` | 56,011 | `758a424d3b22264fd9d2cb6ae9be1d2e3589ef5e95321db8f25afc6a4b3d60be` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/ddraw.h` | 241,643 | `04f347740614bbb1b547e94b2cad2cb67b23d9ba7e40b123fc0f44a43ea25c5e` | compiling strmbase.lib and src/pc/movie_graph.cpp; `package/` too |
| `include/dsound.h` | 110,604 | `680de80c97445f92a34afbbad0042d4ba6037dfaa7336f02f93ec68ca60bd6f2` | compiling src/pc/movie_graph.cpp; `package/` too |
| `include/dvdmedia.h` | 18,139 | `18691a5a98bae0ee5e8a5152c2da2eacae73d320ee5d06ffeec340ab63014155` | compiling strmbase.lib |
| `include/dxfile.h` | 8,155 | `058f336ccf0af82b21112086306fe8b51610eab3ad47ba586711d49a313cf045` | compiling the SDK's three sample files and src/pc/movie_graph.cpp |
| `include/edevdefs.h` | 26,958 | `64248e2102a84be3f8e3df40f387e9e0b6aa4cf2859b23e075d3c9344894cfc2` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/errors.h` | 1,279 | `d0197734d07976e371d328f089cc71825545071fdc23a8b9e8ecf3041a910105` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/evcode.h` | 17,136 | `e8a2fc364bd03dd80a1ea8e9bb53ed81b415ed1aee40ef6c4bbf82dfeea24c54` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/ksuuids.h` | 8,405 | `9d91b66b1d1a9ae1b9b7040db51cc9de0016f6107c071848155e8cdfe7244e67` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/strmif.h` | 863,589 | `85d7ea54f8d35034161b4ca54481b1d15fb1fa1357475c5b74060884a61d9c95` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/uuids.h` | 56,111 | `2cffd1ce94655494ce05b19a3612f3cc05e71082a33002b4e5d1ef259cd5fcc3` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/vfwmsgs.h` | 30,757 | `bf2d3d91491e2b77c4b9431f490b5bf2116b3106884ff119afff96c5cb681086` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/Common/include/d3dfont.h` | 2,487 | `c6cae64b1e2e23f2e1b318a7047c7e9ce18442d5b02776826db1fcf45004da9d` | compiling the SDK's three sample files |
| `samples/Multimedia/Common/include/d3dutil.h` | 10,718 | `d2d6cbca35f517a15d59e16be84c87177eeab159a97d71a34eeaa18ec26e048b` | compiling the SDK's three sample files |
| `samples/Multimedia/Common/include/dxutil.h` | 5,147 | `d9adc327e0d51639c0481e93cbed2188b385e67af5319c90f2bff61656a800c3` | compiling the SDK's three sample files |
| `samples/Multimedia/Common/src/d3dfont.cpp` | 23,795 | `48fb0f8295b3f019d240c774d89badcf4d2616335300b33b94069a7ec36b05dc` | compiling the SDK's three sample files |
| `samples/Multimedia/Common/src/d3dutil.cpp` | 23,266 | `81a27578fc0bae71bfa7312dfcdff6b17cbf8ee5801d393efa7b4a0edce4908a` | compiling the SDK's three sample files |
| `samples/Multimedia/Common/src/dxutil.cpp` | 23,668 | `2a0f759c55d06c6d3f460679562de6185217fccf00e0c49e275d05b3e8852551` | compiling the SDK's three sample files |
| `samples/Multimedia/DirectShow/BaseClasses/amextra.cpp` | 3,095 | `f3cecebd2bdb12fd5c594ab7332d7ddae941f89af622cb51c0971dec4bf49c65` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/amextra.h` | 1,570 | `8dcf31001879c3a018d93313205c899bae2b9e028be678d3017168f0726d19fb` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/amfilter.cpp` | 152,645 | `f960871403a242e6f50798ebaa441ec8d0b504f5270d7f945c39e78698a3557b` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/amfilter.h` | 57,158 | `25f6a2c7e6cb5b9a655371b1d5b0e9d6bd039ce9baf3d317ad86cdd3b4b1a637` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/amvideo.cpp` | 9,611 | `48981c184299465778dbeac20037b31d31d92f5f767ddbe9230555b2686fd303` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/cache.h` | 2,883 | `7e97e72b50aa0ab3a6a477b03079e9a2808fd7b457a9d6a89b58a6d346b008de` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/combase.cpp` | 7,555 | `019040f0ac56ff7ccc39971bf243e80063814c296b245fe7723965fea96d669c` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/combase.h` | 10,716 | `81da1493928f066bf3bdee9a1981ca24b5176121e1f9675f6e9ea1abd1262e14` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/cprop.cpp` | 10,416 | `0098b1d106f405fa10eb614769c7bf825db0524633d955cae2a7c26fc8ff89fe` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/cprop.h` | 4,268 | `2a8dea4bb97d3fc679bf48658d28a5f6be02395ff586737eb6a7b1702f256b34` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/ctlutil.cpp` | 56,635 | `157bf5924b0847355da6989b8018a368d6da578694ff2340146bfcfa8cb4c423` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/ctlutil.h` | 26,828 | `f53442b0767be147e968cc2d9e7b4a84459dd9cd633844bc1739270c62627d28` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/ddmm.cpp` | 3,455 | `9d115f5d07ae6912c0e777927a76189a0077e1dd2eeeedfbe66012f325d93161` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/ddmm.h` | 972 | `4bbbc28ef205f5bfa00d965274b96a6bda7043c3b4e8c814fa42621574d7b18f` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/dllentry.cpp` | 9,306 | `a1bd177b4e2a21c9b4cfa8e68b0868cd98e4ae6fa5439c7214f0c8163f8a5dcf` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/dllsetup.cpp` | 18,051 | `b459d67c821978df5671af2b50924aa5e4620117e6b4aefc27d95565aaf8af7c` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/dllsetup.h` | 1,414 | `5439f60b0fbbe9249b727c66fcddb0930bb94db7fc6eea92514b256abf5bbded` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/dsschedule.h` | 4,431 | `714d0f362b9a4561c992fa4e6f021fb255e299b6f54d92a83ff3454c1c014867` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/fourcc.h` | 2,080 | `f32e56cfe478b6cee5c3accf56bd47de9afe27a3e0454559002161b64f0c6968` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/measure.h` | 8,163 | `4485f154144e56ca20164dc2394475617711ed8738305af32adef8cb3b34dcf9` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/msgthrd.h` | 3,515 | `21adb1f2b45dd26deab4e8ef09bc5e2c7b4f11b6a8821c162d40aa72641c9332` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/mtype.cpp` | 12,053 | `9901b398255b9bf5bdb59b55612e3d39a53eca9ef5028faa9bb6debcc4ebf978` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/mtype.h` | 2,995 | `c52fceaeea8df38c38737e2593645ff4abc8ea60cb9db50cbd4ba44716975b37` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/outputq.cpp` | 23,872 | `e22367d2fc3e4c5e3d1bbcde71d2ffa47083876c88c97eb149d42758cfd037c3` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/outputq.h` | 4,707 | `8548053943a3742808c31b71ca9d223719d093ee3ffb0f8921dd0ba73b038948` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/pstream.cpp` | 4,786 | `34c5237552cdf228e7a5f7196eb6b44d5618e1a28c44ff0c1903dc99705125b7` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/pstream.h` | 4,235 | `9be3cb6a5220d6221d9feb16d4be34cdf05f0513d99056fbf553d7abd0b4a93f` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/pullpin.cpp` | 11,818 | `6190d8f1be1a2d7830bce34565defdb77b451e585bdcae4f8dc2c2217f7545aa` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/pullpin.h` | 4,554 | `6a0f7cff4425de2bb8df2f5ed6ae4f0d286e0832b53528d6199059d95409da83` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/refclock.cpp` | 10,706 | `8f5c08842e5113fea0b8ca22618d59570edfdcf6df46e34af08ebf60d129c7a2` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/refclock.h` | 7,143 | `ceff6a3e04d70e4809a6fca4f5b7233b404ebdac0bd0f97aeeda3a98d8563d93` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/reftime.h` | 2,867 | `adb0a259121c9ec5193a6d9ea3cd291848be56d26c3e3ed0ece79145b35dc21b` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/renbase.cpp` | 98,926 | `6fbb44887ba0692686f6782f5c8587187f5c6e24f2e3823744dde728764f9433` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/renbase.h` | 20,844 | `75d7ef2aea6180905700c505e1b1d84ff0001d7e046417aade5eacc073b7fef0` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/schedule.cpp` | 7,859 | `0447f1c225ceb26c8ba724935702c934cd4fcd50bd44c78ab6ed1f3b5bcff292` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/seekpt.cpp` | 2,519 | `37e6fe82e16ee604d5cad74ce0af46dbcbd968e3bbd9a94d2961e1dca2bdde01` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/seekpt.h` | 812 | `afcd9dbff2cbd54be49bb859ccf9d7f0eeb68d3856100cdca8e41dcbdf3d40c0` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/source.cpp` | 13,074 | `f94c39fb363fa6f697450d8d7839e9728b7519bffa153fd7719738379545971b` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/source.h` | 5,765 | `f3479b62a458de8a6b20064a1447bc094e92eeca1b8122e68c9fa7dd580e470e` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/streams.h` | 6,659 | `ad68ce5eaaba997df9acba80199da38dfc2d9ea5d957851143ec13cd75924588` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/strmctl.cpp` | 13,616 | `70287adfd830320b3586143161cab80183324faff4d86812450ef4076a68ee84` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/strmctl.h` | 6,486 | `c5c11ad5bb682c67fed508dd12a93d372f7124ef4ee4ab9d19b971c82a4c7104` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/sysclock.cpp` | 2,047 | `d476fabb8f55cf5410dc5441e0d83678e994acad379d0bf6442e4991ab8e6bb2` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/sysclock.h` | 1,238 | `d727f5db2b1d24cab84815f5373f00be834a48fc821d92c269ca0ceca957b4ba` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/transfrm.cpp` | 28,030 | `4332a875cd81f3795b76693551911f2b83708111eab3bc287e0e8a3cc6ae271a` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/transfrm.h` | 9,591 | `18b7f2dce1bdfaba1fc04a4f8b15b0d2c5523c2aaf566fde8e9671cad2862734` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/transip.cpp` | 32,325 | `c090efee7092376c11f1df09f48f1cd225dabc4be03c0c602b0b9db41256934a` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/transip.h` | 8,588 | `c9ce9b2051512f12b741fd12b61c00dd3a2bc32581c677aa560e32cca54ebbc5` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/videoctl.cpp` | 21,553 | `8fd05da240499969dd7ae19def5512ad686279cda832935633e2d31e3a209cd9` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/videoctl.h` | 7,794 | `901646516d824b72f3e137d5978c0873f13efed1fa171333bd7e2f5da8e70c45` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/vtrans.cpp` | 17,945 | `0be785df8697d81ebb3865eee03a847f79259ebdf2d9ebe82954e647e1d2ffd3` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/vtrans.h` | 6,778 | `6704666aa45de60ef9c768679a4ebd35905b74cdbb1ebf83abdbcbc641a7d79d` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/winctrl.cpp` | 66,346 | `37ddfa0a24fdef7b90753ca5d713dacd3636c24d3bed7da42be69c03e048d5f2` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/winctrl.h` | 10,083 | `324e0ef3446cad5ef66497d1c712f25aefa6acaa341c0acbc128e0d897f87856` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/winutil.cpp` | 94,504 | `d248aabe3ea0d0e23de57e6d2d2ab8c158b3fe5713132bfd204d6ddfe308cb0f` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/winutil.h` | 16,451 | `8b409a3976849751e75d7b61e05f8ca81e3395ba60d58e48aa1dc87521762f1b` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/wxdebug.cpp` | 44,386 | `7a5a34b9c47ae3a03581ee81fb1242292c8335ca815c0a46dad7ccf4c9b73b3e` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/wxdebug.h` | 13,462 | `b017ea08919cf95246fe9e86cca9fcbadf472ad4efa3a7c3c6656b5bc5521b92` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/wxlist.cpp` | 24,621 | `5a02a1547db77f5c1dfa7bd49d1b52f96db142ed2581695599abf74332271db4` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/wxlist.h` | 19,672 | `e2e20505034dfa54d827ac13ce20005eb755b7a673785a406e5741a50e7d706e` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `samples/Multimedia/DirectShow/BaseClasses/wxutil.cpp` | 33,080 | `bba9809961c54d0d388316132e18a3eaba9c1e2b321a3aea0af6a069b5d29d3c` | compiling strmbase.lib |
| `samples/Multimedia/DirectShow/BaseClasses/wxutil.h` | 15,626 | `add38b7c8d372ce7495db87866694b1601c06498f41652597bcf00d53a288b9f` | compiling strmbase.lib and src/pc/movie_graph.cpp |
| `include/dinput.h` | 226,822 | `6e967680e4661fa9cc97f2039251870ac5f16e9b020f3bfc61d79f14a1049946` | `package/`: compiling checkdx.dll, CheckSpec.dll, sh4check.exe and SH4Config.exe |

## Visual Studio .NET 2003
Microsoft's. Version 7.10.3077: compiler 13.10.3077, linker 7.10.3077. Konami made one file of the package with it, `drc.dll`; nothing else here needs it. Our copies come from two places on the web, not from a disc:

- **Compiler, linker, headers, ATL** (`Bin`, `Include`, `MFC`; 48 files) are out of an archive of 33,368,894 bytes, SHA-256 `49eba7f9f72644f6f872a4176baeac544e8b5dfb2be1f47bb4d439b1136ffeac`. Where it was downloaded was not written down;
  the file that github.com/OmniBlade/decomp.me has in its release "msvcwin9x" is the same, byte for byte (compared on Dec 23, 2026). There it is called `msvc7.0.tar.gz`, though it holds the version of 2003.
- **The C runtime and the imports of Windows** (`Vc7`; 15 files) are from github.com/archaic-msvc/msvc710 (commit 2932d76), put there by the same person as the files of 2002. All files of the archive above are there too, with the same bytes.

That they are the right ones is proven by `drc.dll`: linked with them it is Konami's file, byte for byte.

| File | Bytes | SHA-256 | Needed for |
|---|---:|---|---|
| `Bin/c1xx.dll` | 2,207,744 | `353f3d5dcd050b876e1c044b99c4bf47958d255f395a4919f406a19921be4dfa` | compiling drc.dll |
| `Bin/c2.dll` | 1,867,776 | `bcd28f39b1798b07989c30a1df471cf87fc20e3802d130901a08f83800e6b81e` | compiling drc.dll |
| `Bin/cl.exe` | 86,016 | `2ecf86a3edfd3deae498e08298e210e984537ce9e11759930561e43f40bd2515` | compiling drc.dll |
| `Bin/cvtres.exe` | 28,672 | `c08ec0a3053434a0ba017d50cf1fcd8a3bcc32cb67e43a2aefe3c01a41eedbf7` | the link of drc.dll |
| `Bin/link.exe` | 647,168 | `0d5f9712d0da843d787bf4ce4e678abc6b737940996706b2c86101eac9df3e3c` | the link of drc.dll |
| `Bin/msobj71.dll` | 73,728 | `19ce191c44e783e70c762ef13c1e918fc07745c8f64fcfc7b217e73ef667c168` | the link of drc.dll |
| `Bin/mspdb71.dll` | 241,664 | `85ebd7dcbe1b9fa756f23e5f811d7dfeccdac0de14271f2c18affbf918d8cb79` | compiling drc.dll, the link of drc.dll |
| `Include/crtdbg.h` | 18,648 | `f87428316871be9496f15882eb4b049f194547f954e46743d88d1fecf46666d4` | compiling drc.dll |
| `Include/ctype.h` | 9,911 | `b1aeb8f4c91ed630b87acf94a5a4f16d21ff4bfc9eaa7eed85bb562eb64dbca0` | compiling drc.dll |
| `Include/errno.h` | 2,411 | `a9bf2d226c4f33948b72c8eb65a4ec16a08275c25c8aa1a0dd61fc0eb3893774` | compiling drc.dll |
| `Include/excpt.h` | 3,558 | `6a357ada5e2ac00e45396f7a228740d1b4cbea4e4dd6159a4b61d12efd120fbd` | compiling drc.dll |
| `Include/limits.h` | 4,465 | `d3ad33ce7c8eb1c3f7c5f151339efdcd44ae1d76506a314f0b91daf26c004522` | compiling drc.dll |
| `Include/malloc.h` | 4,456 | `17db7a5b4e0e10327f09721fe9c4ff499fa9e4a20c80f39548d3572a4a17ad4e` | compiling drc.dll |
| `Include/mbstring.h` | 7,377 | `bf0175418af1a4e623e9ed04b2a7e5c85175e4261b8e9672d154441b16305703` | compiling drc.dll |
| `Include/new.h` | 3,305 | `8e1737b7550dcc14cb91143b57a2d7c67cb9a55cd84fe7ebe763ec1db57dd356` | compiling drc.dll |
| `Include/process.h` | 9,052 | `7036254c85141a75002c1453d3600f25eaf9bbebf73a30c1de7b02cc5d2a05a1` | compiling drc.dll |
| `Include/stdarg.h` | 6,121 | `adf6c92304eb851dc17249502e2437f70347138396d824ec8a5e5135fc128134` | compiling drc.dll |
| `Include/stddef.h` | 2,687 | `491ce357cd01c533b07664fb9a97403a172e277096ee58a924696c0046a96afe` | compiling drc.dll |
| `Include/stdio.h` | 12,532 | `96f0b2c746b580b6a5d9a13f9a221275d210de79ef832e2265e0ed70b0c914e1` | compiling drc.dll |
| `Include/stdlib.h` | 14,580 | `64ff5e0893b39638f7f8e510b7992f8f9c9bb09c046c9747072c44b3348cf946` | compiling drc.dll |
| `Include/string.h` | 7,696 | `b68e9db97d695655abe65dd36d9fc0f92e5bc304371eb9c8a9d2144e55eb8c37` | compiling drc.dll |
| `Include/tchar.h` | 29,854 | `8644c13c6a34b3e380db52fc565b3cea2e013ad78a925f975d857bba2305fbf5` | compiling drc.dll |
| `Include/tvout.h` | 3,917 | `0856762e9e868c79bfa6fe6a80c5bf860ea6c45110d327329cdf5a7eb9dd527e` | compiling drc.dll |
| `MFC/include/ATLComMem.h` | 3,271 | `9a1351b0004b2b139d7bba87760d72044e8bc3a70c65109269da549a25f2373b` | compiling drc.dll |
| `MFC/include/atlalloc.h` | 9,562 | `9e2cc9480cedc6759bb9e47fc3934ed7b2390468aad2d5097a1d6b92e9c95760` | compiling drc.dll |
| `MFC/include/atlbase.h` | 170,850 | `b9f124f4428b84b1852ed4577d1447a05680ce5931d85afab8098b80ef002cb7` | compiling drc.dll |
| `MFC/include/atlbase.inl` | 11,229 | `3559f38408235a652454cc28ebb808f5996166ee78cb2d43543a04bdbbed6b65` | compiling drc.dll |
| `MFC/include/atlcoll.h` | 96,472 | `c827487850f116e06ecda2d60adbdb989b52902ac283139d13b3d489d1ef587f` | compiling drc.dll |
| `MFC/include/atlcom.h` | 164,586 | `7762265b163e3608950a554634d4cd754f8e23bd577795774cd305a8efe647f2` | compiling drc.dll |
| `MFC/include/atlcomcli.h` | 54,043 | `5153ba23da4ef85ef5fea84c3040b819ecb6d6e64eca071759f08cadfdab3842` | compiling drc.dll |
| `MFC/include/atlconv.h` | 27,708 | `78ea8d11067fdf159d960a5929ae8f88e4c53070c14747c281fd64f31f159376` | compiling drc.dll |
| `MFC/include/atlcore.h` | 9,531 | `3713366ab19be8b8abdebb278d47a6ba64bea41b4baae9b3e068c680cc9dcf8b` | compiling drc.dll |
| `MFC/include/atldef.h` | 7,569 | `1f898796aed363ee6b8d6282eceb1afc00e5e94cf9d915f75c6cfdc705298016` | compiling drc.dll |
| `MFC/include/atlexcept.h` | 2,848 | `cb933c3dae828d8a4871922c4e837c106eb689b61ad2ce0bda412c3b908d5e5f` | compiling drc.dll |
| `MFC/include/atlfile.h` | 16,027 | `12590d265af2d00a34ab1ff593e5e01ab5cab9b864db7f9954bf4563393008e1` | compiling drc.dll |
| `MFC/include/atlhost.h` | 76,317 | `7b24a5f38ebbaf908eb2557dfbde14664da9dd96cc3e4b04bbe0dce7f179233e` | compiling drc.dll |
| `MFC/include/atliface.h` | 92,404 | `5cf916ab48ffa87904f4b78d7f177eeb4f1c84c573a3a4c79fad034dc4a74d57` | compiling drc.dll |
| `MFC/include/atlmem.h` | 4,206 | `03f56f9c33cd31dd608ad570e0dde5abb4ddadb3385dfcc813d254028e0ab92d` | compiling drc.dll |
| `MFC/include/atlrc.h` | 953 | `6a552626c4294111e9f19df4e4e4349aac67940b6af65b0ae91cdc26981a65a3` | compiling drc.dll |
| `MFC/include/atlsimpcoll.h` | 9,649 | `870af29c7f2781a66d13b2d4331236e16067b0d4f8205417a5c71149cee8aea6` | compiling drc.dll |
| `MFC/include/atlsimpstr.h` | 21,846 | `e6daa9fb1202c68818543c93a77ac785f42a5cf5c41bd7359e727e6be3629884` | compiling drc.dll |
| `MFC/include/atlstr.h` | 24,013 | `f2fa29af5c2323643c90c679d1049f4f5578b6f9daea9f8bad057e545ad567e1` | compiling drc.dll |
| `MFC/include/atltrace.h` | 10,700 | `15788fb6ff536430303146cea0881721d20946e4e8a0e97e4dbdfec1fe5b41c9` | compiling drc.dll |
| `MFC/include/atlwin.h` | 128,268 | `cb896d9fd920be56f87eeafd9fddc7751e9900fe831bb1bcd20cc9dc0e727d8e` | compiling drc.dll |
| `MFC/include/cstringt.h` | 66,734 | `62ed04e818c587991008e57339889fee32c1114fa24324ec52f026cafc3ec87e` | compiling drc.dll |
| `MFC/include/cstringt.inl` | 2,111 | `2620fc4c49b52850ca5efde35b4dabe77cbbbf08121fb380f7e64d55d2ced746` | compiling drc.dll |
| `MFC/include/statreg.h` | 34,206 | `fa1ab5db49035db5d42a97235c679f22bfb322fb3a789c68038f7495ca918bf2` | compiling drc.dll |
| `MFC/lib/atls.lib` | 1,199,632 | `8b352ea9c19c64d158086b50041d604d8b0a20930c74feedfa5a2c831ba31bf4` | the link of drc.dll |

The libraries, in `visual-studio-net-2003/` too. No part of them that is in `drc.dll` differs from it. `Gdi32.Lib`, `WinSpool.Lib`, `ComDlg32.Lib`, `Shell32.Lib`, `odbc32.lib` and `odbccp32.lib` leave no trace in it, but the link asks for them.
`oldnames.lib` shows only in the header.

| File | Bytes | SHA-256 | Needed for |
|---|---:|---|---|
| `Vc7/PlatformSDK/Lib/AdvAPI32.Lib` | 150,732 | `faf95352b1d6070d22334384f7b3be9c5499d8095e00fa9dd9c956f6e019ae6d` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/ComDlg32.Lib` | 7,220 | `e3011fee53038cf3eed973c9fa86c0ed87e85a58694d982c87266b7c7062a0ce` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/Gdi32.Lib` | 80,910 | `52afc34ebfb1ee7b699cf3f36da11b963db1a754a725437c48c4c1f082b5041b` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/Kernel32.Lib` | 191,866 | `4c6f8667c02e990c496b1054429e01f3d7d1160323ac46b7771013ceaa4cb389` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/Ole32.Lib` | 73,416 | `83795e2baf174b00420286efeed81cc775f0305dabbf51f591c43ebcdd420301` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/OleAut32.Lib` | 84,486 | `3dde229ef75816c1b83a8e664dc50afbec091d766374c754c59db4f023231e8c` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/ShLwApi.Lib` | 65,380 | `ef04c51e92e64ce60b66586891c310fd8520b2c08ceca19881fc87f2623e9c1c` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/Shell32.Lib` | 116,044 | `79c02c68b7315f5ece8bebcdde88155b448f940f396e3dd9fd031078d8eb78cc` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/User32.Lib` | 141,666 | `8096fb794ee3a86d690f400d9ac7a043a3a047421e46b45bc069efc325473593` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/Uuid.Lib` | 1,371,486 | `91e2caa3832f1574ee317ca53fe3db8b389856d2da5e138a20805ac1399b4bab` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/WinSpool.Lib` | 46,702 | `fbcda33ae99535827373ea8d384e541233a0b1a3e2d982b133be7544d244490e` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/odbc32.lib` | 40,532 | `780acebeeeaa8d24202f0bb1534cfe69cfdc7dfa95f7b2b3a8d3e411c5144ded` | the link of drc.dll |
| `Vc7/PlatformSDK/Lib/odbccp32.lib` | 64,818 | `0a7aaffeb34ae96c84b5210a826435eea12de300f6cdf76635096d77303962d8` | the link of drc.dll |
| `Vc7/lib/libcmt.lib` | 2,937,240 | `6e2b3742e58245de52149137f64281b73db1487a07a31e165fff269fbf9b2ee8` | the link of drc.dll |
| `Vc7/lib/oldnames.lib` | 69,512 | `ace6ebf2ef319936a64b7e1a27f508a2c03c4838908f12e790b6c198845cc6cb` | the link of drc.dll |

## GOG's files
GOG laid these beside the game so that it runs on today's Windows; the game of 2004 did not have them. **Whoever has the game from GOG has them already**, in the game's folder. No tool of the first repository reads them: they are for running the
game or a program built from the sources, and belong into the folder with that program.

| File | Whose | Bytes | SHA-256 | Needed for |
|---|---|---:|---|---|
| `d3d8.dll` | GOG | 1,441,792 | `4343428b4977a6145525ba12053c7b6188df2efbdc1c8e8136205d3a593be8fe` | the running game: Direct3D 8 on today's Windows |
| `D3DCompiler_47.dll` | Microsoft | 3,466,856 | `61dd8e1f6f0cc0c14e57371843c086674b3b7ca5db05381bb42e026c3fdd8686` | GOG's d3d8.dll, which rewrites the game's shaders with it |
| `dxcfg.exe` | GOG | 942,416 | `a26742510c847518992cc7d53682b32d72a8138b403c6b4da8716086737bbde9` | setting up d3d8.dll: it writes dxcfg.ini |
| `dxcfg.ini` | GOG | 210 | `bda52aec18ba5b0ccd52cdfbb555ad03b50352e9709dcbcc2e3800d8b1848d44` | the settings d3d8.dll reads |
| `dinput8.dll` | GOG | 608,256 | `643799ef9d51b9db98f10e0cb5d525ae6e9be7aff8ea5829cf3e991e0684e32c` | the running game: keyboard, mouse and pads |
| `goginput.ini` | GOG | 38,112 | `7b9bbe3e9f2d047f5703ae29873533d0b62320533b4bb7c660e6aa18e42ab3d8` | the list of pads dinput8.dll reads |
| `dshow.dll` | GOG | 11,308,032 | `da0db97f3e6762e30336b4492874dc43d33c8c01a7f13ae9e0c3a9bd451e7de6` | the running game: the films |

- `d3d8.dll` 1.0.0.6361 (in it Microsoft's D3DX 9 with libpng, zlib and the JPEG library), `dxcfg.exe` 1.1.0.0, `dinput8.dll` 1.0.0.8538, `dshow.dll` 1.0.0.2398.
- `dshow.dll` is for the most part FFmpeg (libavformat, libavcodec, libavutil, libswscale, libswresample), a free project with its own license. Which license this build falls under is not said in the file or beside it.
- `D3DCompiler_47.dll` is Microsoft's, version 6.3.9600.16384. `d3d8.dll` looks for it to rewrite the game's shaders.
