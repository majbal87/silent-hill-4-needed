"""Does the PC judge see errors? Plants one error at a time into a copy of libs/tools/sample_pc/ and looks whether judge_pc.py names it. In the manner of prove_judge.py.
The sample is a small part of libs/pc/ as it was on Dec 26, 2026 (seven members compiled from the owner's kit, six files of ours), and four files more as they were a day later (floor_pentium4, exsup, math,
x3d_vec3). It stays as it is while the real sources grow. The lists of what stands where (pieces.tsv, names.tsv, taken.tsv), the
members' frames (frames.tsv) and the checksums of the kit's files (kit-files.tsv) are taken from libs/pc/ as they are.
  python3 -I libs/tools/prove_judge_pc.py [words of a plant ...]        without words: all of them, some minutes
  ... --judge <file>                                                    another judge in place of libs/tools/judge_pc.py: one that is being changed, before it takes the old one's place
An error counts as found only if all this is so: the judge prints every line that is expected; the function (or piece of data) is no MATCH any more; the exit status is the expected one; and --accept writes
nothing, or, where the status is 0, leaves that name out of matched.txt. Where only the member as a whole is wrong, the line LOST with its name is what must be printed. The trials that begin with RIGHT are the other way round: something right and rare that the judge must let pass.
First the copy is judged as it is and accepted: it must end with 0, else nothing that follows would mean anything.
Exit status: 0 every error was found. 1 one slipped through or could not be planted."""
import sys, re, os, shutil, pathlib, subprocess, concurrent.futures
if any(a in ('-h', '--help') for a in sys.argv[1:]): sys.exit(__doc__)
ROOT = pathlib.Path(__file__).resolve().parents[2]; SAMPLE = ROOT / 'libs/tools/sample_pc'; WORK = ROOT / f'work/pc-libs/build/prove-{os.getpid()}'; JUDGE = ROOT / 'libs/tools/judge_pc.py'; WORDS = sys.argv[1:]
if '--judge' in WORDS: i = WORDS.index('--judge'); JUDGE = pathlib.Path(WORDS[i + 1]).resolve(); del WORDS[i:i + 2]

# A plant: what it is, its changes, the line the judge must print (or several), the function or variable that must not be a MATCH afterwards ('' if only a list is wrong), the exit status if it must not be 1.
# A change is (file, old text, new text); new None deletes the file; old None makes it; old '' puts the new text at the end.
LOCK, TEX, DXTN, ZUTIL, X3D, FTOL, KIT = 'D3DX8/tex/cd3dxlock.cpp', 'D3DX8/tex/d3dx8tex.cpp', 'D3DX8/tex/dxtn.cpp', 'D3DX8/zlib/zutil.cpp', 'D3DX8/math/x3d_vec2.cpp', 'LIBCMT/ftol.asm', 'LIBCMT/from-kit.tsv'
UNLOCK, DXT3, NORMALIZE, INFO = '?Unlock@CD3DXLockSurface@@QAEJXZ', '?D3DXDecodeDXT3@@YAJPAUD3DXCOLOR@@PBE@Z', '?x3d_D3DXVec2Normalize@@YGPAUD3DXVECTOR2@@PAU1@PBU1@@Z', '?D3DXGetFormatInfo@@YAPBU_D3DXFORMAT_INFO@@W4_D3DFORMAT@@@Z'
FLAG = lambda size: ('LIBCMT/87except.c', None, f'int _matherr_flag{size};\n')          # one variable without a value that two members of the library ask room for
FMUL = '        pfmul   mm0, mm0\n        mov     eax'; EMIT = '        _emit   0x0f\n        _emit   0x0f\n        _emit   0xc0\n        _emit   0xb4\n        mov     eax'          # the same instruction as numbers; the program has it at 0x5a24a5
OTHER = 'HRESULT D3DXDecodeDXT5(D3DXCOLOR *pColor, const BYTE *pBlock);\n\n/* DXT3: 16'
FLOOR, EXSUP, MATH, VEC3, PCFLAGS = 'LIBCMT/floor_pentium4.asm', 'LIBCMT/exsup.asm', 'D3DX8/math/math.asm', 'D3DX8/math/x3d_vec3.cpp', 'D3DX8/flags.txt'
ORDERS = '; editbin: /SECTION:.text,as /SECTION:.data,as\n'; LAST = '        mov     edx, dword ptr result + 4\n'          # _ftol's last instruction but the return, eight bytes in front of it
text = (SAMPLE / VEC3).read_text(); HEAD, FIRST, SECOND = (text.index(w) for w in ('/* pOut = (x, y, z, 1) * M */', '/* pOut = (x, y, z, 0) * M', '__declspec(naked) D3DXVECTOR3 *WINAPI x3d_D3DXVec3Normalize(')); FIRST, SECOND = text[HEAD:FIRST], text[FIRST:SECOND]          # its first two functions
# a macro with a name of its own that writes this instruction (the program has it at 0x5b5753), and the function's last two instructions, c9 c3, as numbers behind it
ZERROR, ZVERSION = 'const char * ZEXPORT zError(\n    int err)\n{\n    return ERR_MSG(err);\n}\n', 'const char * ZEXPORT zlibVersion()\n{\n    return ZLIB_VERSION;\n}\n'          # two functions that the linker left out
LINE = lambda name: next(l for l in (ROOT / 'libs/pc/pieces.tsv').read_text().splitlines(True) if l.endswith(f'\town\t{name}\n'))          # the line of pieces.tsv for this piece
THUS = lambda name, a, b: [('pieces.tsv', LINE(name), LINE(name).replace(a, b))]
GLUED = 'kind    textequ <d>\nsize1   textequ <b>\nstep    catstr  kind, size1\n'
LOCAL = 'upper   macro\n        local   here\nhere:   mov     edx, dword ptr result + 4\n        endm\n'; NUMBERS = [(FTOL, LAST + '        ret\n', '        upper\n        db      0c9h, 0c3h\n'), (FTOL, '__ftol  proc near', '        option  epilogue:none\n__ftol  proc near')]
# __ftol with five of its instructions as numbers, and a source that has both and asks which of them to show. Its processor goes to .686, for which ml.exe has no clocks
def two_faces(test, head='', cpu='.686'):
    both = lambda old, new, numbers: (FTOL, old, f'if {test}\n{new}else\n        db {numbers}\nendif\n'); same = lambda line, numbers: both(line, line, numbers)
    return [(FTOL, '        .386p\n        .387\n', f'        {cpu}\n{head}'), (FTOL, '__ftol  proc near', '        option  epilogue:none\n__ftol  proc near'), same('        fistp   result\n', '0dfh, 7dh, 0f4h'), same('        mov     eax, dword ptr result\n', '8bh, 45h, 0f4h'), both('        ret\n', '        leave\n        ret\n', '0c9h, 0c3h')]
PLANTS = [
    # what the instructions show
    ('a constant changed', [(DXTN, '& 63) * (1', '& 62) * (1')], r'DIFFERENT .* \?Decode565@\S+ .*first at \+0x', '?Decode565@@YAXPAUD3DXCOLOR@@G@Z', 0),
    ('a comparison one step off', [(DXTN, 'wColor[0] <= p->wColor[1]', 'wColor[0] < p->wColor[1]')], r'DIFFERENT .* \?D3DXDecodeDXT1@', '?D3DXDecodeDXT1@@YAJPAUD3DXCOLOR@@PBE@Z', 0),
    ('two members of a class exchanged', [('D3DX8/tex/cd3dxlock.h', 'IDirect3DSurface8 *m_pSurface; ', 'IDirect3DSurface8 *m_pCopy; '), ('D3DX8/tex/cd3dxlock.h', 'IDirect3DSurface8 *m_pCopy;         /* +8', 'IDirect3DSurface8 *m_pSurface;         /* +8')], r'DIFFERENT .* \?Unlock@', UNLOCK, 0),
    ('a statement left out', [(LOCK, '    m_pSurface = NULL;\n    return S_OK;', '    return S_OK;')], r'DIFFERENT .* \?Unlock@', UNLOCK, 0),
    ('one instruction in assembly changed', [(FTOL, 'or      ah, 0ch', 'or      ah, 0dh')], r'DIFFERENT .* __ftol .*first at \+0x11', '__ftol', 0),
    ('one instruction in an __asm block changed', [(X3D, 'pfmul   mm4, mm4', 'pfadd   mm4, mm4')], r'DIFFERENT .* \?x3d_D3DXVec2Normalize@\S+ .*first at \+0x2b', NORMALIZE, 0),
    ('one instruction more at the end', [(FTOL, '        ret\n__ftol  endp', '        ret\n        nop\n__ftol  endp')], r'DIFFERENT .* __ftol .*ours has 40 bytes, Microsoft\'s 39', '__ftol', 0),
    ('the last instruction missing', [(X3D, '        ret     8\n', '')], r'DIFFERENT .* \?x3d_D3DXVec2Normalize@\S+ .*ours has 64 bytes, Microsoft\'s 67', NORMALIZE, 0),
    # links: the bytes are equal, only the place is wrong
    ('a call of the wrong function', [(DXTN, '/* DXT3: 16', OTHER), (DXTN, 'hr = D3DXDecodeDXT1(pColor', 'hr = D3DXDecodeDXT5(pColor')], r'DIFFERENT .* \?D3DXDecodeDXT3@\S+ .*\+0x11: ours leads to \?D3DXDecodeDXT5@\S+ Microsoft\'s to \?D3DXDecodeDXT1@', DXT3, 0),
    ('another name of the runtime called', [(ZUTIL, '#include <stdlib.h>\n', '#include <stdlib.h>\nextern "C" void release(void *);\n'), (ZUTIL, '    free(ptr);', '    release(ptr);')], r'DIFFERENT .* \?zcfree@D3DX\S+ .*ours leads to _release, Microsoft\'s to _free', '?zcfree@D3DX@@YAXPAX0@Z', 0),
    ('the wrong entry of a table', [(TEX, 'g_pD3DXFormatInfo + sizeof(g_pD3DXFormatInfo) / sizeof(g_pD3DXFormatInfo[0])', 'g_pD3DXFormatInfo + sizeof(g_pD3DXFormatInfo) / sizeof(g_pD3DXFormatInfo[0]) - 1')], (r'DIFFERENT .* _g_pD3DXFormatInfoLim ', r'WRONG .*_g_pD3DXFormatInfoLim of d3dx8tex.obj'), '_g_pD3DXFormatInfoLim'),
    ('an address written as a number', [(TEX, '    return &g_D3DXFormatUnknown;', '    return (const D3DXFORMAT_INFO *) 0x5ce508;')], r'DIFFERENT .* \?D3DXGetFormatInfo@\S+ .*Microsoft\'s has a link there, ours a plain number', INFO),
    ('a variable of our own in place of that of another file', [(X3D, 'extern const __m64 const3dn_FltMin; ', 'extern const __m64 const3dn_FltMin = { 1 }; ')], r'DIFFERENT .* \?x3d_D3DXVec2Normalize@\S+ .*which another file defines', NORMALIZE, 0),
    ('a variable of another file in place of our own', [(TEX, 'static const D3DXFORMAT_INFO g_D3DXFormatUnknown =\n    { D3DFMT_UNKNOWN,               KIND_RGB,       32, 0,  8,  8,  8,  8, FALSE };', 'extern const D3DXFORMAT_INFO g_D3DXFormatUnknown;')], r'DIFFERENT .* \?D3DXGetFormatInfo@\S+ ', INFO),
    # tables, texts, numbers
    ('an entry of a table changed', [(TEX, 'KIND_BUMP,      16, 6,  0,  0,  5,  5, TRUE', 'KIND_BUMP,      16, 6,  0,  0,  5,  6, TRUE')], (r'DIFFERENT .* _g_pD3DXFormatInfo .*first at \+0x2c8', r'WRONG .*_g_pD3DXFormatInfo of d3dx8tex.obj'), '_g_pD3DXFormatInfo'),
    ('a table without its last entry', [(TEX, '    { D3DFMT_D3DX_A16R16G16B16,     KIND_RGB,       64, 0, 16, 16, 16, 16, FALSE },\n', '')], (r'DIFFERENT .* _g_pD3DXFormatInfo .*ours has 1512 bytes, Microsoft\'s 1548', r'WRONG .*_g_pD3DXFormatInfo of'), '_g_pD3DXFormatInfo'),
    ('a table four bytes further on in its block', [(TEX, 'static const D3DXFORMAT_INFO g_D3DXFormatUnknown', 'static const double g_planted[1] = { 1.0 };\nconst double *planted() { return g_planted; }\n\nstatic const D3DXFORMAT_INFO g_D3DXFormatUnknown')], (r'DIFFERENT .* _g_pD3DXFormatInfo .*it stands at \+0x30 of its block, Microsoft\'s at \+0x28', r'WRONG .*_g_pD3DXFormatInfo of'), '_g_pD3DXFormatInfo'),
    ('a letter of a text changed', [('D3DX8/zlib/zlib.h', 'ZLIB_VERSION "1.1.3"', 'ZLIB_VERSION "1.1.4"')], (r'NOT THERE .* \?\?_C@_05HBMFIKCP@\S+ ', r'DIFFERENT .* \?zlibVersion@\S+ .*first at \+0x4'), '??_C@_05HBMFIKCP@1?41?43?$AA@', 0),
    ('a letter changed in a text that a table leads to', [(ZUTIL, '"data error"', '"date error"')], (r'DIFFERENT .* \?z_errmsg@\S+ .*\+0x14: \?\?_C@\S+ is not Microsoft\'s \?\?_C@\S+ first at \+0x3', r'WRONG .*z_errmsg'), '?z_errmsg@D3DX@@3PAPBDA'),
    ('a number with a point changed', [(DXTN, '* (1.0f / 63.0f)', '* (1.0f / 64.0f)')], r'DIFFERENT .* \?Decode565@\S+ .*__real@\S+ is not Microsoft\'s __real@3c820821', '?Decode565@@YAXPAUD3DXCOLOR@@G@Z', 0),
    ('a value where the original has none', [('LIBCMT/87except.c', None, 'int _matherr_flag = 5;\n')], (r'DIFFERENT .* __matherr_flag .*has a value here', r'WRONG .*__matherr_flag of 87except.obj'), '__matherr_flag'),
    ('a variable without a value that is too long', [FLAG('[2]')], (r'DIFFERENT .* __matherr_flag .*4 bytes, ours 8', r'WRONG .*__matherr_flag'), '__matherr_flag'),
    # settings
    ('wrong settings for a library', [('D3DX8/flags.txt', '\n/O1 /Oi', '\n/O2')], r'DIFFERENT .* \?D3DXDecodeDXT1@', '?D3DXDecodeDXT1@@YAJPAUD3DXCOLOR@@PBE@Z', None),
    ('wrong settings for one file that give the same bytes', [(LOCK, '/* cd3dxlock.cpp', '// flags: /O2 /GX\n/* cd3dxlock.cpp')], r'EQUAL BUT .* \?\?0CD3DXLockSurface@\S+ .*on a line of 16 bytes, Microsoft\'s on one of 1', '??0CD3DXLockSurface@@QAE@XZ'),
    ('wrong settings for the kit\'s sources', [(KIT, '-Wp64\nsettings\tcpp', '-Wp64 -G5\nsettings\tcpp'), (KIT, '-D_MT -O1 -Z7 -Wp64 -G5', '-O1 -Z7 -Wp64')], (r'FAULT .*says `equal`, but rand.obj is not equal', r'DIFFERENT .* _rand '), '_rand'),
    ('a settings line in second place', [(LOCK, '/* cd3dxlock.cpp', '\n// flags: /O2\n/* cd3dxlock.cpp')], r'FAULT .*cd3dxlock.cpp line 2: settings count only in the first line', ''),
    # names
    ('a static function made public', [(DXTN, 'static void Decode565', 'void __fastcall Decode565')], r'(DIFFERENT|NOT THERE) .*Decode565', '?Decode565@@YAXPAUD3DXCOLOR@@G@Z', 0),
    ('a table made public, all bytes equal', [(TEX, 'static const D3DXFORMAT_INFO *g_pD3DXFormatInfoLim', 'extern "C" { const D3DXFORMAT_INFO *g_pD3DXFormatInfoLim'), (TEX, '/ sizeof(g_pD3DXFormatInfo[0]);', '/ sizeof(g_pD3DXFormatInfo[0]); }')], r'EQUAL BUT .* _g_pD3DXFormatInfoLim .*is public here, static in the member', '_g_pD3DXFormatInfoLim'),
    ('a function renamed in the source', [(FTOL, '__ftol', '__ftoi')], (r'NOT THERE .* __ftol ', r'LOST .*__ftol '), '__ftol'),
    ('a constant that the program can write to', [(TEX, 'static const D3DXFORMAT_INFO g_pD3DXFormatInfo[]', 'static D3DXFORMAT_INFO g_pD3DXFormatInfo[]')], r'NOT THERE .* _g_pD3DXFormatInfo ', '_g_pD3DXFormatInfo'),
    # code as numbers
    ('an instruction written as numbers', [(X3D, FMUL, EMIT)], r'EQUAL BUT .* \?x3d_D3DXVec2Normalize@\S+ .*4 bytes at \+0xa \(0x5a24a5\) are written as numbers', NORMALIZE),
    ('a jump of an assembly file written as numbers', [(FTOL, '        ret\n', '        db      0c9h, 0c3h\n'), (FTOL, '__ftol  proc near', '        option  epilogue:none\n__ftol  proc near')], r'EQUAL BUT .* __ftol .*2 bytes at \+0x25 .*written as numbers', '__ftol'),
    ('numbers behind an instruction of which ml.exe lists more bytes than there are', [(FLOOR, '        psrlq   xmm0, 52\n        movd    eax, xmm0 ', '        psrlq   xmm0, 52\n        db      66h, 0fh, 7eh, 0c0h ')], r'EQUAL BUT .* __floor_pentium4 .*4 bytes at \+0x1b \(0x5b57bb\) are written as numbers', '__floor_pentium4'),
    ('one byte as a number behind a 3DNow! instruction, the very one that ml.exe lists too much', [(FLOOR, '        movapd  xmm1, xmm0\n        movapd  xmm7', '        db      66h\n        movaps  xmm1, xmm0\n        movapd  xmm7')], r'EQUAL BUT .* __floor_pentium4 .*1 bytes at \+0xe \(0x5b57ae\) are written as numbers', '__floor_pentium4'),
    ('numbers behind a macro that has a name of its own, in a file whose lines end with LF', [(FTOL, '        assume  cs:flat', LOCAL + '        assume  cs:flat'), *NUMBERS], r'EQUAL BUT .* __ftol .*2 bytes at \+0x25 .*written as numbers', '__ftol'),
    ('numbers behind a macro of an included file', [('LIBCMT/planted.inc', None, LOCAL), (FTOL, '        assume  cs:flat', 'include planted.inc\n        assume  cs:flat'), *NUMBERS], r'EQUAL BUT .* __ftol .*(2 bytes at \+0x25 .*written as numbers|has bytes written as numbers, and the listing does not show which ones)', '__ftol'),
    ('numbers in assembly through a word that a macro puts together', [(FTOL, '        assume  cs:flat', GLUED + '        assume  cs:flat'), (FTOL, '        ret\n', '        step    0c9h, 0c3h\n'), (FTOL, '__ftol  proc near', '        option  epilogue:none\n__ftol  proc near')], r'EQUAL BUT .* __ftol .*2 bytes at \+0x25 .*written as numbers', '__ftol'),
    ('numbers in assembly behind the name of an instruction', [(FTOL, '        assume  cs:flat', '        option  nokeyword:<nop>\nnop     textequ <db 0c9h, 0c3h>\n        assume  cs:flat'), (FTOL, '        ret\n', '        nop\n'), (FTOL, '__ftol  proc near', '        option  epilogue:none\n__ftol  proc near')], r'EQUAL BUT .* __ftol .*2 bytes at \+0x25 .*written as numbers', '__ftol'),
    ('numbers in assembly, and instructions for a run under .686p (@Cpu)', two_faces('@Cpu and 80h'), (r'EQUAL BUT .* __ftol .*3 bytes at \+0x19 .*3 bytes at \+0x1f .*2 bytes at \+0x25 .*written as numbers', r'LOST .* __ftol '), '__ftol'),
    ('numbers in assembly, and instructions for a copy in another folder (@FileCur)', two_faces('@InStr(1, %path, <crlf>)', 'path    catstr <!">, @FileCur, <!">\n', '.586'), (r'EQUAL BUT .* __ftol .*3 bytes at \+0x19 .*3 bytes at \+0x1f .*2 bytes at \+0x25 .*written as numbers', r'LOST .* __ftol '), '__ftol'),
    ('numbers in assembly, and instructions for a copy with CR LF (a comma at the end of an argument)', two_faces('cr eq 2', 'tail    macro what:vararg\ncr      = @SizeStr(<what>)\n        endm\n        tail x,\n', '.586'), (r'EQUAL BUT .* __ftol .*nobody can see whether it has bytes written as numbers: the source gives something else when its lines end with CR LF', r'LOST .* __ftol '), '__ftol'),
    ('numbers in a header that only the settings name', [('D3DX8/zlib/words.h', None, '#define NUMBERED(name) __declspec(naked) void name(voidpf opaque, voidpf ptr) { __asm { push dword ptr [esp + 8] } __asm { call free } __asm { _emit 0x59 } __asm { _emit 0xc3 } }\n'), (ZUTIL, '/* Altered:', '// flags: /O1 /Oi /GX /d2QIftol /Zl /Yc /FIwords.h\n/* Altered:'), (ZUTIL, 'void  zcfree (\n    voidpf opaque,\n    voidpf ptr)\n{\n    free(ptr);\n}', 'NUMBERED(zcfree)')],
        r'EQUAL BUT .* \?zcfree@D3DX\S+ .*2 bytes at \+0x9 .*written as numbers', '?zcfree@D3DX@@YAXPAX0@Z'),
    ('a number that is repeated once, in front of an align', [(MATH, '        ret\n_a_sincos endp', '        db      1 dup (0c3h)\n_a_sincos endp')], r'EQUAL BUT .* _a_cos .*are written as numbers', '_a_cos'),
    ('numbers in C, the words for it put together by the preprocessor', [(ZUTIL, 'void  zcfree (\n    voidpf opaque,\n    voidpf ptr)\n{\n    free(ptr);\n}', '#define JOIN(a, b) a##b\n#define BLOCK JOIN(__as, m)\n#define PUT JOIN(_em, it)\n__declspec(naked) void zcfree(voidpf opaque, voidpf ptr)\n{\n    BLOCK {\n        push dword ptr [esp + 8]\n        call free\n        PUT 0x59\n        PUT 0xc3\n    }\n}')],
        r'EQUAL BUT .* \?zcfree@D3DX\S+ .*2 bytes at \+0x9 .*written as numbers', '?zcfree@D3DX@@YAXPAX0@Z'),
    ('a line in as-numbers.tsv that no source needs', [('D3DX8/as-numbers.tsv', None, '0x5a24a5\t4\tplanted\n')], r'FAULT .*as-numbers.tsv line 1: no source writes 4 bytes at 0x5a24a5 as numbers', ''),
    # the line of a section, which EDITBIN sets
    ('the words for EDITBIN missing', [(MATH, ORDERS, '')], r'EQUAL BUT .* _a_sin .*on a line of 4096 bytes, Microsoft\'s on one of 64', '_a_sin'),
    ('EDITBIN told another line', [(MATH, ORDERS, ORDERS.replace('.text,as', '.text,ap'))], r'EQUAL BUT .* _a_sin .*on a line of 16 bytes, Microsoft\'s on one of 64', '_a_sin'),
    ('EDITBIN told to do more than that', [(MATH, ORDERS, ORDERS.replace('.data,as', '.data,rw'))], (r'BUILD FAILED D3DX8/math/math.asm: error: `; editbin:` may only set the line of a section .*not /SECTION:.data,rw', r'LOST .* _a_sin '.replace(' ', ' *', 1)), '_a_sin'),
    ('EDITBIN told of a section that is not there', [(MATH, ORDERS, ORDERS.replace('.data,as', '.date,as'))], r'BUILD FAILED D3DX8/math/math.asm: error: EDITBIN .*', '_a_sin'),
    # what a link by names sees and no byte shows
    ('a public name for a number missing', [(EXSUP, 'public  _except_list\n', '')], r'LOST .*exsup.obj \(LIBCMT\): it was equal as a whole before .*the public name __except_list is not there, in the member the number 0x0', ''),
    ('a public name for a number that the member does not have', [(FTOL, '        public  __ftol\n', '        public  __ftol, planted\nplanted equ 5\n')], r'LOST .*ftol.obj .*the public name planted is the number 0x5, in the member not there', ''),
    ('a public name in the middle of a function', [(FTOL, '        fistp   result\n', 'planted label near\n        public  planted\n        fistp   result\n')], r'EQUAL BUT .* __ftol .*the public name planted at \+0x\w+ is here only', '__ftol'),
    ('an order to the linker that the member does not have', [(VEC3, '#include "x3d_inline.h"\n', '#include "x3d_inline.h"\n#pragma comment(lib, "planted.lib")\n')], r'LOST .*x3d_vec3.obj .*its orders to the linker are .*planted.lib', ''),
    ('names of default libraries in the objects', [(PCFLAGS, 'QIftol /Zl /Yc', 'QIftol /Yc')], r'LOST .*x3d_vec3.obj .*its orders to the linker are .*/DEFAULTLIB:"LIBC"', ''),
    ('a variable without a value that the member does not have', [(FTOL, '        public  __ftol\n', '        public  __ftol\n        comm    _planted:dword:1000\n')], r'LOST .*ftol.obj .*ours has more: _planted \(4000\)', ''),
    ('a variable with a value behind the right ones', [(ZUTIL, '\n#ifdef DEBUG\n\n#  ifndef verbose', '\nint planted = 5;\n#ifdef DEBUG\n\n#  ifndef verbose')], r'LOST .*zutil.obj .*ours has more: \?planted@D3DX@@3HA \(4\)', ''),
    ('a function behind the right one, in the same section', [(FTOL, '__ftol  endp\n', '__ftol  endp\n        public  _planted\n_planted proc near\n        mov     eax, 12345\n        ret\n_planted endp\n')], r'LOST .*ftol.obj .*ours has more: _planted \(6\)', ''),
    ('a section without a byte missing', [(FTOL, "_DATA   segment dword public 'DATA'\n_DATA   ends", '')], r'LOST .*ftol.obj .*the sections without a byte are not the same: none here, .data \(0xc0300040\) in the member', ''),
    ('a section without a byte on another line', [(FTOL, "_DATA   segment dword", "_DATA   segment para")], r'LOST .*ftol.obj .*the sections without a byte are not the same: .data \(0xc0500040\) here', ''),
    ('a plain function made `inline`, all bytes equal', [(DXTN, 'static void Decode565', 'static __inline void Decode565')], r'EQUAL BUT .* \?Decode565@\S+ .*to the linker it is an `inline` one .* here, a plain one .* in the member', '?Decode565@@YAXPAUD3DXCOLOR@@G@Z'),
    ('an `inline` function made a plain one, all bytes equal', [('D3DX8/math/x3d_inline.h', 'inline __declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixMultiply_inline', '__declspec(naked) D3DXMATRIX *WINAPI x3d_D3DXMatrixMultiply_inline')], r'EQUAL BUT .* \?x3d_D3DXMatrixMultiply_inline@\S+ .*to the linker it is a plain one .* here, an `inline` one .* in the member', '?x3d_D3DXMatrixMultiply_inline@@YGPAUD3DXMATRIX@@PAU1@PBU1@1@Z'),
    # the order of the pieces, which hangs on precompiled headers
    ('two functions that the linker left out in the other order', [(ZUTIL, ZERROR, '/* 1 */'), (ZUTIL, ZVERSION, ZERROR), (ZUTIL, '/* 1 */', ZVERSION)], (r'LOST .*zutil.obj .*the pieces stand in another order in the object, those that the linker left out and those of different groups counted: ', r'^total .* 12 of 251 members are equal as a whole, 1 more but for the order'), ''),
    ('the headers not compiled beforehand', [(PCFLAGS, 'QIftol /Zl /Yc', 'QIftol /Zl')], r'LOST .*x3d_vec3.obj .*the pieces of .text stand in another order', ''),
    ('two functions of a file in the other order, each of them right', [(VEC3, FIRST + SECOND, SECOND + FIRST)], r'LOST .*x3d_vec3.obj .*the pieces of .text stand in another order', ''),
    # the lists
    ('a place moved by one byte', [('pieces.tsv', '39\t0x5b5734', '39\t0x5b5735')], r'FAULT .*ftol.obj __ftol at 0x5b5735: the program has other bytes there', ''),
    ('a place moved to equal bytes elsewhere', [('pieces.tsv', '.bss\t8\t0x13d5128', '.bss\t8\t0x13d5120')], r'FAULT .*leads to ___fastflag, by the lists at 0x13d5120, but the program goes to 0x13d5128', ''),
    ('a piece missing from the list', [('pieces.tsv', 'LIBCMT\tftol.obj\t1\t.text\t39\t0x5b5734\town\t__ftol\n', '')], (r'FAULT .*__ftol, which has no place in the lists', r'FAULT .*\d+ bytes of library code from 0x5b5734 on'), '__ftol'),
    ('a piece of data missing from the list, to which nothing leads', [('pieces.tsv', '\t0x6a2fa4\town\t__fltused\n', '\t0x6a2fa4\town\t__fltused\n'), ('pieces.tsv', 'LIBCMT\tnlsdata1.obj', '# LIBCMT\tnlsdata1.obj')], r'LOST .*pieces.tsv has \d+ good lines, in the last accepted run it had 2044', ''),
    ('a piece with another number', [('pieces.tsv', 'LIBCMT\tftol.obj\t1\t.text\t39', 'LIBCMT\tftol.obj\t2\t.text\t39')], r'FAULT .*libcmt.lib has no member ftol.obj with these sections', '__ftol'),
    ('two pieces on the same bytes', [('pieces.tsv', '.bss\t4\t0x13d557c', '.bss\t4\t0x13d5578')], r'FAULT .*pieces.tsv: w_loc.obj \S+ \(0x13d5578 to 0x13d557c\) and a_loc.obj \S+ \(0x13d5578\) stand on the same bytes|FAULT .*a_loc.obj \S+ \(0x13d5578 to 0x13d557c\) and w_loc.obj \S+ \(0x13d5578\) stand on the same bytes', ''),
    ('the place of a variable moved', [('names.tsv', '__crtheap\t0x13dc53c', '__crtheap\t0x13dc540')], r'FAULT .*leads to __crtheap, by the lists at 0x13dc540, but the program goes to 0x13dc53c', ''),
    ('a name missing from the list', [('names.tsv', '_WinMain@16\t0x414a50', '_WinMain@8\t0x414a50')], r'FAULT .*leads to _WinMain@16, which has no place in the lists', ''),
    ('a line of a list cut in half', [('pieces.tsv', '', 'LIBCMT\tftol.obj\n')], r'FAULT .*pieces.tsv line \d+: must be library, member', ''),
    ('a member that is not there called taken', [('taken.tsv', '', 'LIBCMT\tplanted.obj\n')], r'FAULT .*taken.tsv: libcmt.lib has no member planted.obj', ''),
    ('a member called equal that is not', [(KIT, 'strlen.obj\tintel/strlen.asm\tasm', 'strlen.obj\tstrlen.c\tc')], (r'FAULT .*from-kit.tsv line \d+: says `equal`, but strlen.obj is not equal', r'NOT THERE .* _strlen '), '_strlen'),
    ('a source that the kit does not have', [(KIT, 'rand.obj\trand.c', 'rand.obj\trandom.c')], (r'FAULT .*there is no \S+/random.c', r'LOST .*_rand '), '_rand'),
    # every place in the lists can be worked out, and every line must be needed
    ('a variable moved to another place with the same bytes', THUS('__amblksiz', '0x6a3820', '0x5ff238'), r'FAULT .*pieces.tsv line \d+: __amblksiz of heapinit.obj cannot stand at 0x5ff238. .*that is 0x6a3820', ''),
    ('a table moved to another place with the same bytes, among the same group', THUS('_mul_9667', '0x6a6520', '0x6a63e0'), r'FAULT .*pieces.tsv line \d+: _mul_9667 of d3dxquatsse2.obj cannot stand at 0x6a63e0', ''),
    ('a variable of zeros to which nothing leads moved into a gap', THUS('___lc_id', '0x13d5494', '0x13d61e0'), r'FAULT .*pieces.tsv line \d+: ___lc_id of nlsdata3.obj cannot stand at 0x13d61e0', ''),
    ('data of the members\' own called `shared`', THUS('_mul_9667', '\town\t', '\tshared\t'), (r'FAULT .*_mul_9667 of d3dxquatsse2.obj is `shared`, but no other member has a piece of its own with 32 bytes at 0x6a6520', r'FAULT .*cannot stand at'), ''),
    ('the last variable of a group called `shared`', THUS('_newcw', '\town\t', '\tshared\t'), (r'FAULT .*_newcw of floor.obj is `shared`, but no other member', r'FAULT .*the pieces of .data end at 0x6a7d64, and must end at 0x6a7d74: some are missing'), ''),
    ('a variable without a value called `shared`', THUS('___lc_id', '\town\t', '\tshared\t'), r'FAULT .*___lc_id of nlsdata3.obj is `shared`, but no other member', ''),
    ('a function called `shared`', THUS('__ftol', '\town\t', '\tshared\t'), (r'FAULT .*__ftol of ftol.obj is `shared`, but no other member', r'FAULT .*\d+ bytes of library code from 0x5b5734 on'), ''),
    ('fewer bytes that are the members\' own than in the last accepted run', [('matched.txt', 'lists\t2044\t', 'lists\t2044\t9')], r'LOST .*by pieces.tsv [\d,]+ bytes of the program are the members\' own, in the last accepted run they were 9', ''),
    ('a name in the list to which nothing leads', [('names.tsv', '', '_planted\t0x401234\t7\n')], r'FAULT .*names.tsv line \d+: no link of a member leads to _planted, so the line must go', ''),
    ('a name with a wrong number of links', [('names.tsv', '_WinMain@16\t0x414a50\t1', '_WinMain@16\t0x414a50\t2')], r'FAULT .*names.tsv line \d+: 1 links lead to _WinMain@16, not 2', ''),
    ('a member called taken that nobody asks for', [('taken.tsv', '', 'LIBCMT\tfscanf.obj\n')], (r'FAULT .*taken.tsv line \d+: no member of the lists asks for anything of fscanf.obj', r'FAULT .*frames.tsv: fscanf.obj of LIBCMT is missing'), ''),
    # Microsoft's own source must be Microsoft's
    ('a file of ours, by its whole path, as a source of the kit', [('include/rand.c', None, 'int __cdecl rand(void) { return 5; }\n'), (KIT, 'rand.obj\trand.c', 'rand.obj\t/tmp/rand.c')], (r'FAULT .*from-kit.tsv line \d+: /tmp/rand.c is no place seen from \S+/crt/src, and this list takes files from there only', r'FAULT .*include/rand.c: nothing looked at it', r'LOST .*_rand '), '_rand'),
    ('the same by a way out of the kit\'s folder', [(KIT, 'rand.obj\trand.c', 'rand.obj\tintel/../../src/rand.c')], r'FAULT .*from-kit.tsv line \d+: intel/../../src/rand.c is no place seen from', '_rand'),
    ('a source of the kit by a name that the kit does not have', [(KIT, 'rand.obj\trand.c', 'rand.obj\tRand.C')], r'FAULT .*(Rand.C is none of the files that the archive of the kit has in crt/src|there is no \S+/Rand.C)', '_rand'),
    ('a source of the kit that is not what the archive has', [('kit-files.tsv', 'file\trand.c\t', 'file\trand.c\t1')], r'FAULT .*the kit\'s crt/src/rand.c is not as it was in the archive in which the kit came', ''),
    ('a file in the kit that the archive does not have', [('kit-files.tsv', 'file\trand.c\t', '# file\trand.c\t')], (r'FAULT .*the kit\'s crt/src/rand.c is no file of the archive in which the kit came', r'FAULT .*from-kit.tsv line \d+: rand.c is none of the files that the archive'), '_rand'),
    ('a file of the kit taken away', [('kit-files.tsv', '', 'file\tplanted.c\t5\tplanted\n')], r'FAULT .*the kit\'s crt/src/planted.c is not there', ''),
    ('a header of the kit that is not what the archive has', [('kit-files.tsv', 'folder\tinclude\t', 'folder\tinclude\t1')], r'FAULT .*the kit\'s folder include is not as it was in the archive', ''),
    ('the checksums of the kit taken away', [('kit-files.tsv', '', None)], r'FAULT .*kit-files.tsv is not there', None),
    # the frames: what a build without Microsoft's files knows of a member
    ('a link in the frames that leads to another name', [('frames.tsv', '1R=__cfltcvt_init 6R=__ms_p5_mp_test_fdiv', '1R=__cfltcvt_init 6R=__setdefaultprecision')], r'FAULT .*frames.tsv line \d+, fpinit.obj: has `6R=__setdefaultprecision` where the library\'s member has `6R=__ms_p5_mp_test_fdiv` \(piece 13\)', ''),
    ('a link in the frames one byte further on', [('frames.tsv', '\t2A=___security_cookie aR=_report_failure', '\t3A=___security_cookie aR=_report_failure')], r'FAULT .*frames.tsv line \d+, seccook.obj: has `3A=___security_cookie`', ''),
    ('two names that a member asks for exchanged in the frames', [('frames.tsv', 'asks\tu=__flsbuf u=__output', 'asks\tu=__output u=__flsbuf')], r'FAULT .*frames.tsv line \d+, sprintf.obj: has `u=__output` where the library\'s member has `u=__flsbuf`', ''),
    ('a piece on another line in the frames', [('frames.tsv', 'chkstk.obj\npiece\t1\t60500020', 'chkstk.obj\npiece\t1\t60300020')], r'FAULT .*frames.tsv line \d+, chkstk.obj: has `60300020` where the library\'s member has `60500020`', ''),
    ('a piece missing in the frames', [('frames.tsv', 'piece\t3\tc0300040\t0\tV0=___security_cookie\n', '')], r'FAULT .*frames.tsv line \d+, seccook.obj: has ', ''),
    ('a name in the frames that the member does not have', [('frames.tsv', 'besides\t2\t.text\t60101020\t1\t__copysign\n', 'besides\t2\t.text\t60101020\t1\t__planted\n')], r'FAULT .*frames.tsv line \d+, \S+: has ', ''),
    ('a member missing in the frames', [('frames.tsv', 'member\tLIBCMT\tsprintf.obj\t', 'member\tLIBCMT\tplanted.obj\t')], (r'FAULT .*frames.tsv: sprintf.obj of LIBCMT is missing', r'FAULT .*frames.tsv line \d+: planted.obj of LIBCMT is no member'), ''),
    ('the frames taken away', [('frames.tsv', '', None)], r'FAULT .*frames.tsv is not there', ''),
    # files
    ('two sources for one member', [('LIBCMT/rand.c', None, 'int planted;\n')], r'FAULT .*rand.obj has a source already', ''),
    ('a source for a member that the program does not have', [('LIBCMT/fscanf.c', None, 'int planted;\n')], r'FAULT .*no member fscanf.obj of libcmt.lib is in the program. The library has one, but the linker did not take it', ''),
    ('a source with a name that no member has', [('LIBCMT/planted.c', None, 'int planted;\n')], r'FAULT .*no member planted.obj', ''),
    ('a source that a dot hides', [('LIBCMT/.half.c', None, 'int planted;\n')], r'FAULT .*LIBCMT/.half.c: nothing looked at it, because .half.c begins with a dot', ''),
    ('files that nothing looks at', [('LIBCMT/ftol.txt.bak', None, 'x\n'), ('MSVCRT/ftol.c', None, 'x\n')], (r'FAULT .*ftol.txt.bak: nothing looked at it', r'FAULT .*MSVCRT: is no library'), ''),
    ('a file that does not compile', [(LOCK, 'm_pDevice = NULL;\n}', 'm_pDevice = NULL\n}')], (r'BUILD FAILED D3DX8/tex/cd3dxlock.cpp: .*error', r'LOST .*Unlock'), UNLOCK),
    ('a file taken away', [(FTOL, '', None)], r'LOST .*__ftol ', '__ftol'),
    ('matched.txt taken away', [('matched.txt', '', None)], r'LOST .*matched.txt is not there', ''),
    # what is right must pass
    ('RIGHT: an instruction as numbers with its line in as-numbers.tsv', [(X3D, FMUL, EMIT), ('D3DX8/as-numbers.tsv', None, '0x5a24a5\t4\tplanted\n')], (r'MATCH .* \?x3d_D3DXVec2Normalize@', r'^numbers +4 bytes at 1 places'), '', 0),
    ('RIGHT: a file whose lines end with CR LF', [(FLOOR, '\n', '\r\n')], r'MATCH .* __floor_pentium4 ', '', 0),
    ('RIGHT: a macro with a name of its own', [(FTOL, '        assume  cs:flat', LOCAL + '        assume  cs:flat'), (FTOL, LAST, '        upper\n')], (r'MATCH .* __ftol ', r'MEMBER .*ftol.obj +equal as a whole'), '', 0),
    ('RIGHT: the name of the last header written out behind /Yc', [(VEC3, '/* x3d_vec3.cpp', '// flags: /O1 /Oi /GX /d2QIftol /Zl /Ycx3d_inline.h\n/* x3d_vec3.cpp')], r'MEMBER .*x3d_vec3.obj +equal as a whole', '', 0),
    ('RIGHT: a variable without a value that two members of the library ask room for', [FLAG('')], r'MATCH .* __matherr_flag  4 bytes', '', 0),
    ('RIGHT: a function of a header that nothing calls', [(LOCK, '#include "cd3dxlock.h"\n', '#include "cd3dxlock.h"\ninline int planted() { return 5; }\nint (*const lead)() = 0;\n')], r'MATCH .* \?Unlock@', '', 0),
    ('RIGHT: a comment and other names for local variables', [(DXTN, 'DWORD dw;\n    HRESULT hr;', 'DWORD dw;          /* planted */\n    HRESULT hr;')], r'MATCH .* \?D3DXDecodeDXT3@', '', 0),
]
def plant(tree, changes):
    for name, old, new in changes:
        f = tree / name
        if new is None: f.unlink(); continue
        if old is None:
            if f.exists(): return f'{name} is there already'
            f.parent.mkdir(exist_ok=True); f.write_text(new); continue
        t = f.read_text() if f.exists() else ''
        if old and t.count(old) < 1 or old and t.count(old) > 1 and not name.endswith('.tsv') and old not in ('__ftol', '\n'): return f'{name} has the text {old!r} {t.count(old)} times'
        f.write_text(t.replace(old, new) if old else t + new)
    return ''
def judge(tree, *arguments, judge=JUDGE): return subprocess.run([sys.executable, '-I', str(judge), '--tree', str(tree.relative_to(ROOT)), *arguments], cwd=ROOT, capture_output=True, text=True)
def copy(name, source=None):
    tree = WORK / name; shutil.copytree(source or SAMPLE, tree, ignore=shutil.ignore_patterns('.*'))
    if source is None: [shutil.copy(ROOT / 'libs/pc' / f, tree / f) for f in ('pieces.tsv', 'names.tsv', 'taken.tsv', 'frames.tsv', 'kit-files.tsv')]
    return tree
def one(numbered):
    i, (what, changes, expected, name, *status) = numbered; want = status[0] if status else 1; tree = copy(f'{i:02}', WORK / 'clean'); why = plant(tree, changes)
    if name and want == 0 and not what.startswith('RIGHT') and name in (WORK / 'clean/matched.txt').read_text(): want = 1          # it matched before, so it is lost too
    if want is None: want = 1
    if why: return False, f'NOT PLANTED {what}: {why}. The sample has changed, this list must follow'
    lst = tree / 'matched.txt'; read = lambda: lst.read_text() if lst.exists() else ''; expected = [expected] if isinstance(expected, str) else expected
    r = judge(tree, '-v'); lines = r.stdout.splitlines(); hits = [next((l for l in lines if re.search(e, l)), None) for e in expected]; still = name and any(re.match(rf'MATCH\s+\S+\s+{re.escape(name)}\s', l) for l in lines)
    before = read(); a = judge(tree, '--accept'); after = read(); kept = a.returncode == want and (after == before if want else not name or f'\t{name}\t' not in after); shutil.rmtree(tree, ignore_errors=True)
    faults = [f'no line has {e!r}' for e, h in zip(expected, hits) if h is None] + ['it is still a MATCH'] * bool(still) + [f'exit status {r.returncode}, not {want}'] * (r.returncode != want) + ['--accept wrote the list all the same'] * (not kept)
    return (True, f'found       {what}: {" ".join(hits[0].split())[:200]}') if not faults else (False, f'NOT FOUND   {what}: {"; ".join(faults)}' + (r.stderr and f' [{r.stderr.strip()[-300:]}]'))
def other_files():
    """One byte changed in the program, and one in a library file: nothing may be judged. The judge is copied too, so that it finds the changed files and not the real ones"""
    bad = []
    for what in ('program', 'library'):
        top = WORK / f'top-{what}'; (top / 'libs').mkdir(parents=True); (top / 'work').mkdir(); shutil.copytree(ROOT / 'libs/tools', top / 'libs/tools', ignore=shutil.ignore_patterns('sample*', '__pycache__')); shutil.copytree(WORK / 'clean', top / 'libs/pc'); shutil.copy(JUDGE, top / 'libs/tools/judge_pc.py')
        os.symlink(ROOT / 'tools', top / 'tools'); os.symlink(ROOT / 'original', top / 'original'); shutil.copy(ROOT / 'work/sh4.exe', top / 'work/sh4.exe')
        if what == 'program': os.symlink(ROOT / 'toolchain', top / 'toolchain'); f = top / 'work/sh4.exe'; words = 'not the program this work is made from'
        else:
            (top / 'toolchain').mkdir(); [os.symlink(q, top / 'toolchain' / q.name) for q in (ROOT / 'toolchain').iterdir()]
            f = WORK / 'libcmt.lib'; f.write_bytes(b'!<arch>\n' + bytes(100)); words = 'another file than the one the game was linked with'
        b = bytearray(f.read_bytes()); b[len(b) // 2] ^= 1; f.write_bytes(b)
        if what == 'library':                            # tools/link/libs.py is asked for the file, so its answer is changed for this run
            run = f'import sys, runpy; sys.argv = ["judge_pc.py"]; sys.path[:0] = [{str(top / "libs/tools")!r}, {str(top / "tools/link")!r}, {str(top / "tools")!r}]\nimport libs, pathlib\nold = libs.member\nlibs.member = lambda folder, name: pathlib.Path({str(f)!r}) if name == "libcmt.lib" else old(folder, name)\nrunpy.run_path({str(top / "libs/tools/judge_pc.py")!r}, run_name="__main__")'
            r = subprocess.run([sys.executable, '-I', '-c', run], capture_output=True, text=True)
        else: r = subprocess.run([sys.executable, '-I', str(top / 'libs/tools/judge_pc.py')], capture_output=True, text=True)
        if r.returncode != 2 or words not in r.stderr: bad.append(f'{what}: exit status {r.returncode}, {r.stderr.strip()[-200:]}')
    return not bad, f'NOT FOUND   one byte of the program or of a library file changed: {"; ".join(bad)}' if bad else 'found       one byte of the program changed, and one of a library file: exit status 2 both times, nothing judged'
def shown():
    """-d marks what is different and nothing else"""
    tree = copy('shown', WORK / 'clean'); bad = []; r = judge(tree, '-d', 'D3DXDecodeDXT3')
    if r.returncode or not re.match(r'\?D3DXDecodeDXT3@\S+ of dxtn.obj .*: MATCH', r.stdout) or any(l.startswith('|') for l in r.stdout.splitlines()): bad.append('a function that matches is not shown as equal')
    plant(tree, [(DXTN, 'for (i = 8; i < 16;', 'for (i = 8; i < 15;')]); r = judge(tree, '-d', 'D3DXDecodeDXT3'); marked = [l for l in r.stdout.splitlines() if l.startswith('|')]
    if len(marked) != 1 or 'push 0x7' not in marked[0]: bad.append(f'{len(marked)} lines are marked, one is different')
    r = judge(tree, '-d', '__CIacos'); s = judge(tree, '-d', 'nobody')
    if r.returncode or 'no source of ours yet' not in r.stdout or s.returncode != 2: bad.append('a member without a source, or a name that no member has')
    return not bad, f'NOT SO      -d: {"; ".join(bad)}' if bad else 'right       -d shows a right function as equal, marks the one different instruction of a wrong one, and shows Microsoft\'s alone where ours has no source'
def given_up():
    """Wrong data stops --accept. With --give-up it is written down, the next run ends with 0, and when it is right again, the next --accept takes the line out"""
    tree = copy('given', WORK / 'clean'); plant(tree, [FLAG('[2]')]); lst = tree / 'matched.txt'; before = lst.read_text(); bad = []; what = 'wrong data given up on purpose, and mended later'
    if judge(tree, '--accept').returncode != 1 or lst.read_text() != before: bad.append('--accept alone takes it')
    if judge(tree, '--accept', '--give-up', '87except.obj:__matherr_flag').returncode or 'given-up\tLIBCMT\t87except.obj\t__matherr_flag' not in lst.read_text(): bad.append('--give-up does not write it down')
    if judge(tree).returncode or judge(tree, 'LIBCMT').returncode: bad.append('the next run does not end with 0')
    (tree / 'LIBCMT/87except.c').write_text('int _matherr_flag;\n')
    if judge(tree, '--accept').returncode or 'given-up' in lst.read_text(): bad.append('the line stays when all is right again')
    return not bad, f'NOT SO      {what}: {"; ".join(bad)}' if bad else f'right       {what}: written into matched.txt, and gone from it at the end'
def let_go():
    """A member that is no longer equal as a whole, though every piece matches, stops --accept. With --give-up <member>:whole its line is gone from matched.txt, and the next run ends with 0; mended, it is back"""
    tree = copy('let-go', WORK / 'clean'); lst = tree / 'matched.txt'; line = 'whole\tLIBCMT\texsup.obj\n'; bad = []; what = 'a member that was equal as a whole let go on purpose, and mended later'; was = (tree / EXSUP).read_text()
    if line not in lst.read_text(): bad.append('matched.txt does not have it')
    plant(tree, [(EXSUP, 'public  _except_list\n', '')])
    if judge(tree, '--accept').returncode != 1 or line not in lst.read_text(): bad.append('--accept alone takes it')
    if judge(tree, '--accept', '--give-up', 'exsup.obj:whole').returncode or line in lst.read_text(): bad.append('--give-up does not take its line out')
    if judge(tree).returncode: bad.append('the next run does not end with 0')
    (tree / EXSUP).write_text(was)
    if judge(tree, '--accept').returncode or line not in lst.read_text(): bad.append('it does not come back')
    return not bad, f'NOT SO      {what}: {"; ".join(bad)}' if bad else f'right       {what}: its line goes from matched.txt, and comes back at the end'
def older_list():
    """matched.txt as the judge wrote it before it looked at the order of what the linker left out: a member that is equal but for that order is a NOTE and not lost. As soon as the list is written anew, the member is out of it, and
    after that nothing is said any more; and one that is in the new list and falls behind is LOST"""
    tree = copy('older', WORK / 'clean'); lst = tree / 'matched.txt'; bad = []; what = 'a list of an older judge, with a member that is equal but for the order'; line = 'whole\tD3DX8\tzutil.obj\n'; order = [(ZUTIL, ZERROR, '/* 1 */'), (ZUTIL, ZVERSION, ZERROR), (ZUTIL, '/* 1 */', ZVERSION)]
    lst.write_text(re.sub(r'(?m)^(lists\t\d+)\t\d+$', r'\1', lst.read_text())); plant(tree, order); r = judge(tree)
    if line not in lst.read_text() or r.returncode or not re.search(r'(?m)^NOTE +1 members count as equal as a whole in matched.txt, which was written when .*: zutil.obj\. ', r.stdout): bad.append('the first run does not end with 0 and a NOTE')
    if judge(tree, '--accept').returncode or line in lst.read_text() or not re.search(r'(?m)^lists\t2044\t\d+$', lst.read_text()): bad.append('--accept leaves the member in the list, or does not write how many bytes are the members\' own')
    r = judge(tree)
    if r.returncode or 'NOTE' in r.stdout: bad.append('the run after it says something')
    return not bad, f'NOT SO      {what}: {"; ".join(bad)}' if bad else f'right       {what}: a NOTE, and gone from the list with the next --accept'
def side_by_side():
    """Several judges at once say what each says alone, nothing in the folder changes, and a broken line in one library is a NOTE in the other"""
    tree = copy('side', WORK / 'clean'); state = lambda: {str(q): q.read_bytes() for q in sorted(tree.rglob('*')) if q.is_file()}; before = state(); L = ['LIBCMT', 'D3DX8']; alone = {l: judge(tree, l).stdout for l in L}; bad = []; what = 'six judges at once'
    with concurrent.futures.ThreadPoolExecutor(6) as pool: many = list(pool.map(lambda l: (l, judge(tree, l)), L * 3))
    if any((r.returncode, r.stdout, r.stderr) != (0, alone[l], '') for l, r in many): bad.append('one of them says something else')
    if state() != before: bad.append('a file of the folder has changed')
    (tree / 'LIBCMT/half.c').write_text('int half(\n'); r = judge(tree, 'D3DX8'); q = judge(tree, 'LIBCMT')
    if r.returncode or q.returncode != 1: bad.append('a broken file in LIBCMT stops D3DX8, or does not stop LIBCMT')
    return not bad, f'NOT SO      {what}: {"; ".join(bad)}' if bad else f'right       {what}: the same words as alone, nothing in the folder written'
def main():
    clean = copy('clean'); r = judge(clean, '--accept')
    if r.returncode or judge(clean).returncode: print(r.stdout[-2500:] + r.stderr + '\nThe sample as it is does not end with 0, so planted errors would show nothing. First that must be mended'); return 1
    print('the sample as it is: ' + next(l for l in r.stdout.splitlines() if l.startswith('total')))
    chosen = [p for p in PLANTS if all(w.lower() in p[0].lower() for w in WORDS)]; todo = [other_files, shown, given_up, let_go, older_list, side_by_side] * (not WORDS)
    with concurrent.futures.ThreadPoolExecutor(4) as pool: results = list(pool.map(one, enumerate(chosen))) + [f() for f in todo]
    for _, text in results: print(text)
    bad = sum(not ok for ok, _ in results); print(f'{len(results)} trials, one at a time: {len(results) - bad} as they must be, {bad} not'); return int(bool(bad or not results))
if __name__ == '__main__':
    WORK.mkdir(parents=True)
    try: status = main()
    finally: [shutil.rmtree(q, ignore_errors=True) for q in [WORK, *WORK.parent.glob(f'tree-*prove-{os.getpid()}-*')]]
    sys.exit(status)
