"""Does the judge see errors? Plants one error at a time into a copy of libs/tools/sample/ and looks whether judge.py names it.
The sample is libs/xbox/ as it was on Dec 26, 2026 (40 functions and 2 variables, which all match, with their lists). It stays as it is while the real sources grow, so this proof does not depend on them.
  python3 -I libs/tools/prove_judge.py [words of a plant ...]        without words: all of them, three to four minutes
  ... --judge <file>                                                 another judge in place of libs/tools/judge.py: one that is being changed, before it takes the old one's place. It must lie in libs/tools/,
                                                                     because a judge finds the project two folders above itself
An error counts as found only if all this is so: the judge prints every line that is expected (their words stand in the list below); the function (or variable) is no MATCH any more; the exit
status is the expected one; and --accept writes nothing, or, where the status is 0, leaves that name out of matched.txt. The status is 1 where something that matched is lost or a list is wrong,
and 0 where only something new is wrong. The trials that begin with RIGHT are the other way round: something right and rare that the judge must let pass, and count as it should.
First the copy is judged as it is: it must end with 0, else nothing that follows would mean anything.
Exit status: 0 every error was found. 1 one slipped through or could not be planted."""
import sys, re, os, shutil, pathlib, subprocess, concurrent.futures
if any(a in ('-h', '--help') for a in sys.argv[1:]): sys.exit(__doc__)
ROOT = pathlib.Path(__file__).resolve().parents[2]; SAMPLE = ROOT / 'libs/tools/sample'; WORK = ROOT / f'work/xbox/libs-build/prove-{os.getpid()}'; JUDGE = ROOT / 'libs/tools/judge.py'; WORDS = sys.argv[1:]
if '--judge' in WORDS: i = WORDS.index('--judge'); JUDGE = pathlib.Path(WORDS[i + 1]).resolve(); del WORDS[i:i + 2]
if JUDGE.parents[2] != ROOT: sys.exit(f'{JUDGE}: a judge finds the project two folders above itself, so put it into libs/tools/')

# A plant: what it is, the library ('' for all), its changes, the line the judge must print (or several), the function or variable that must not be a MATCH afterwards ('' if only a list is wrong).
# A sixth entry is the exit status if it must not be 1.
# A change is (old text, new text): put in the one source file of the library that has the old text; or (file, old, new) with a file of the sample; new None deletes the file; old None makes it;
# old '' puts the new text at the end.
def asm(name, *lines): return '        .686\n        .xmm\n        .model flat, c\n        .code\n' + f'{name} proc\n' + ''.join(f'        {l}\n' if l[-1] != ':' else l + '\n' for l in lines) + f'{name} endp\n        end\n'
# two functions of the program that stand side by side, 0x1722b0 (17 bytes) and 0x1722c1 (20 bytes)
FIRST = ('mov ecx, dword ptr [esp + 4]', 'rdtsc', 'mov dword ptr [ecx], eax', 'mov dword ptr [ecx + 4], edx', 'xor eax, eax', 'inc eax', 'ret 4')
SECOND = ('mov eax, dword ptr [esp + 4]', 'and dword ptr [eax + 4], 0', 'mov dword ptr [eax], 2BB5C755h', 'xor eax, eax', 'inc eax', 'ret 4')
BYTES = '8b 4c 24 04 0f 31 89 01 89 51 04 33 c0 40 c2 04 00'.split()          # the first one's
def new(name, row, *more): return [(f'XAPILIB/{name}.asm', None, asm(name, *more)), ('XAPILIB/places.tsv', '', f'_{name}\t{row}\n')]
ADD_ONE = asm('add_one', 'test eax, 80000h', 'je go', 'mov eax, 7', 'ret', 'go:', 'fadd qword ptr [$one]', 'mov eax, 1', 'ret').replace('        .code', '        .const\n$one dq 1.0\n        .code')      # 0x17b580
def trees(tl, td): return [('D3DX8/planted.c', None, 'static unsigned int fixed_bl = 9;\nstatic unsigned int fixed_bd = 5;\nint __cdecl inflate_trees_fixed(unsigned int *bl, unsigned int *bd, char **tl, char **td, void *z)\n{\n'
    f'    *bl = fixed_bl; *bd = fixed_bd; *tl = {tl}; *td = {td};\n    return 0;\n}}\n'), ('D3DX8/places.tsv', '', '_inflate_trees_fixed\t0x1aa199\tfunction\n_fixed_bl\t0x32f0c0\tdata\tplanted.c\n_fixed_bd\t0x32f0c4\tdata\tplanted.c\n')]      # zlib; the program's tables have 4096 and 256 bytes
# the jump at 0x17823d that no assembler of the kit can write (libs/xbox/XAPILIB/gdtcode.asm), and a function in C whose __finally part begins by filling a register again (0x17eae3, libs/xbox/LIBCMT/fclose.c)
FAR = [('XAPILIB/far.asm', None, "        .586p\n_TEXT   segment byte public use32 'CODE'\n        assume  cs:_TEXT\nfar_jump proc near\n        mov ecx, [esp + 4]\n        mov edx, [esp + 8]\n        sgdt fword ptr [esp + 6]\n        mov eax, [esp + 8]\n        cli\n"
    '        xchg [eax + 8], ecx\n        xchg [eax + 12], edx\n        sti\n        db 0eah\n        dd offset reloaded\n        dw 8\nreloaded:\n        mov eax, ecx\n        ret 8\nfar_jump endp\n        public far_jump\n_TEXT   ends\n        end\n'), ('XAPILIB/places.tsv', '', 'far_jump\t0x178224\tfunction\n')]
FCLOSE = [('LIBCMT/planted.c', None, 'typedef struct { char *_ptr; int _cnt; char *_base; int _flag; } FILE;\nvoid __cdecl _lock_file(FILE *);\nvoid __cdecl _unlock_file(FILE *);\nint __cdecl _fclose_lk(FILE *);\nint __cdecl fclose(FILE *stream)\n{\n    int result = -1;\n    if (stream->_flag & 0x40) {\n'
    '        stream->_flag = 0;\n    } else {\n        _lock_file(stream);\n        __try {\n            result = _fclose_lk(stream);\n        } __finally {\n            _unlock_file(stream);\n        }\n    }\n    return result;\n}\n'),
    ('LIBCMT/places.tsv', '', '_fclose\t0x17eae3\tfunction\n__lock_file\t0x17bc07\tfunction\n__unlock_file\t0x17bc59\tfunction\n__fclose_lk\t0x17ea97\tfunction\n')]
EPILOG = [('LIBCMT/planted.asm', None, "        .586p\n_TEXT   segment byte public use32 'CODE'\n        assume  cs:_TEXT, fs:nothing\n        public  __SEH_epilog\n__SEH_epilog proc near\n        mov ecx, [ebp - 10h]\n        mov fs:[0], ecx\n        pop ecx\n        pop edi\n        pop esi\n        pop ebx\n        leave\n        push ecx\n        ret\n__SEH_epilog endp\n_TEXT   ends\n        end\n")]      # 0x17926f; behind it the letters VC20XC00
HANDLER = lambda letters: [('LIBCMT/handler.asm', None, asm('handler', 'ret').replace('        .code\n', f"        .code\n        db '{letters}'\n").replace('.686', '.386')), ('LIBCMT/places.tsv', '', '_handler\t0x179288\tfunction\n'), ('LIBCMT/as-numbers.tsv', None, '0x179280\t8\tplanted\n')]      # not the real function, only something behind the letters
HELPER = 'unsigned int helper(unsigned int a, unsigned int b)\n{\n    return a / (b * 5 + 1) ^ b;\n}\n'; SIGNATURE = 'void *png_get_signature(void *a, void *b)\n{\n    return a ? b : 0;\n}\n'
# a piece of the film player at 0x1cfa43 (229 bytes): it makes two rows of points out of brightness and colour. In the listing of ml.exe the second pshufw has a byte that is not there
POINTS = ('punpcklbw mm0, mm4; paddw mm0, mm7; pshufw mm1, mm0, 0fah; pshufw mm0, mm0, 50h; pmaddwd mm0, mm5; pmaddwd mm1, mm5; cvtpi2ps xmm0, mm0; cvtpi2ps xmm3, mm1; shufps xmm0, xmm3, 44h; movaps xmm3, xmm1; mulps xmm3, xmm4; addps xmm3, xmm0; '
    'cvtps2pi mm0, xmm3; psrad mm0, 15; packssdw mm0, mm4; packuswb mm0, mm4; punpcklbw mm0, mm4; punpcklwd mm0, mm4; shufps xmm3, xmm3, 2eh; cvtps2pi mm1, xmm3; psrad mm1, 15; packssdw mm1, mm4; packuswb mm1, mm4; punpcklbw mm1, mm4; punpcklwd mm1, mm4; '
    'movaps xmm3, xmm2; mulps xmm3, xmm7; addps xmm3, xmm0; cvtps2pi mm2, xmm3; psrad mm2, 15; packssdw mm2, mm4; packuswb mm2, mm4; punpcklbw mm2, mm4; punpcklwd mm2, mm4; psllq mm2, 16; por mm0, mm2; shufps xmm3, xmm3, 2eh; cvtps2pi mm2, xmm3; psrad mm2, 15; '
    'packssdw mm2, mm4; packuswb mm2, mm4; punpcklbw mm2, mm4; punpcklwd mm2, mm4; psllq mm2, 16; por mm1, mm2; movaps xmm3, xmm2; mulps xmm3, xmm5; addps xmm0, xmm3; movaps xmm3, xmm1; mulps xmm3, xmm6; addps xmm0, xmm3; cvtps2pi mm2, xmm0; psrad mm2, 15; '
    'packssdw mm2, mm4; packuswb mm2, mm4; punpcklbw mm2, mm4; punpcklwd mm2, mm4; psllq mm2, 8; por mm0, mm2; shufps xmm0, xmm0, 2eh; cvtps2pi mm2, xmm0; psrad mm2, 15; packssdw mm2, mm4; packuswb mm2, mm4; punpcklbw mm2, mm4; punpcklwd mm2, mm4; psllq mm2, 8; '
    'por mm1, mm2; jmp ebx; pop edi; pop esi; pop ebx; pop ebp; ret 28').split('; ')
def points(*body): return [('XMV/two_rows.asm', None, "        .686p\n        .xmm\n_TEXT   segment byte public use32 'CODE'\n        assume cs:_TEXT\n        public _two_rows\n_two_rows proc\n" + ''.join(f'        {l}\n' for l in body) + '_two_rows endp\n_TEXT   ends\n        end\n'), ('XMV/places.tsv', '', '_two_rows\t0x1cfa43\tfunction\n')]
# FIRST with its first instruction written by a macro that has a name of its own, and rdtsc behind it as numbers. Beside such a macro ml.exe shows the text of other lines, if the file's lines end with LF alone
FETCH = 'fetch   macro\n        local here\nhere:   mov ecx, dword ptr [esp + 4]\n        endm\n'
def behind_macro(where): return [('XAPILIB/macro.asm', None, asm('behind_macro', *FIRST).replace('        .code\n', (FETCH if where is None else f'        include {where}\n') + '        .code\n').replace('mov ecx, dword ptr [esp + 4]\n        rdtsc', 'fetch\n        db 0fh, 31h')), ('XAPILIB/places.tsv', '', '_behind_macro\t0x1722b0\tfunction\n')] + [(f'XAPILIB/{where}', None, FETCH)] * (where is not None)
# a piece out of the middle of a big function as a function of its own, by lines in borders.tsv: at, its bytes, the function's begin and bytes
def piece(at, n, a, size, *lines, library='D3D8'): return [(f'{library}/planted.asm', None, "        .586p\n        extrn _debug_get:proc, _extra_bits:near\n_TEXT   segment byte public use32 'CODE'\n        assume  cs:_TEXT\n_piece  proc near\n" + ''.join(f'        {l}\n' for l in lines) + '_piece  endp\n        public  _piece\n_TEXT   ends\n        end\n'),
    (f'{library}/places.tsv', '', f'_piece\t{at:#x}\tfunction\n_debug_get\t0x181650\tfunction\n_extra_bits\t0x1f6230\tdata\n'), (f'{library}/borders.tsv', None, ''.join(f'{p:#x}\t{k}\tfunction\tplanted\n' for p, k in ((a, at - a), (at, n), (at + n, a + size - at - n))))]
def debug_block(address): return piece(0x18a9fb, 14, 0x18a560, 1221, f'mov dword ptr [eax + 1ch], {address}', 'mov dword ptr [eax + 20h], 0abcdef00h')      # the end of the table that CDevice::Init fills for the kernel's debugger
# a table with a number and the address of four zeros behind it (0x1f645c in XPP), and the zeros
def report(size=4, zeros=0x1f6458): return [('XPP/planted.c', None, f'#pragma pack(1)\nstruct report {{ unsigned char bytes; const void *zeros; unsigned char rest[3]; }};\nunsigned long default_remote;\nstruct report remote_report = {{ {size}, &default_remote }};\n'), ('XPP/places.tsv', '', f'_default_remote\t{zeros:#x}\tdata\n_remote_report\t0x1f645c\tdata\n')]
# nine addresses of three tables in the film player (0x1f6230), the second of them zeros
EXTRA_BITS = [('XMV/planted.c', None, 'extern const unsigned char levels[], first[];\nunsigned char no_bits[12];\nconst unsigned char *extra_bits[9] = { levels, levels, levels, levels, no_bits, first, first, first, first };\n'), ('XMV/places.tsv', '', '_levels\t0x1d6bf0\tdata\n_first\t0x1d6c40\tdata\n_no_bits\t0x1d6c64\tdata\n')]
# two routines of the runtime's arithmetic that stand side by side in one assembly file, 0x17ca7d (18 bytes) and 0x17ca8f (17 bytes): the first calls the second, and the assembler fills that in without a link
def pair(name, *body): return [('LIBCMT/pair.asm', None, "        .586p\n_TEXT   segment byte public use32 'CODE'\n        assume cs:_TEXT\n        public __exphyp_plus, _" + name + '\n__exphyp_plus proc\n' + ''.join(f'        {l}\n' for l in (f'call _{name}', 'faddp st(1), st', 'or bh, bh', 'jne short done', 'fld1', 'fadd st(1), st', 'faddp st(1), st')) + 'done::\n        ret\n__exphyp_plus endp\n'
    + f'_{name} proc\n' + ''.join(l + '\n' if l[-1] == ':' else f'        {l}\n' for l in body) + f'_{name} endp\n_TEXT   ends\n        end\n'), ('LIBCMT/places.tsv', '', '__exphyp_plus\t0x17ca7d\tfunction\n')]
INVERSE = ('fld st', 'fld1', 'or bh, bh', 'jne short go', 'fadd st, st(1)', 'fchs', 'fxch st(1)', 'go::', 'fdivrp st(1), st', 'ret')
# a function that has no last word: `fstp st(0)` at 0x17b4da, and the program goes on into the next one at 0x17b4dc
RUNS_ON = [('LIBCMT/runs_on.asm', None, "        .586p\n_TEXT   segment byte public use32 'CODE'\n        assume cs:_TEXT\n        public _drop_one, _first_one\n_drop_one proc\n        fstp st(0)\n_drop_one endp\n_first_one proc\n" + ''.join(f'        {l}\n' for l in FIRST) + '_first_one endp\n_TEXT   ends\n        end\n'),
    ('LIBCMT/places.tsv', '', '_drop_one\t0x17b4da\tfunction\n_first_one\t0x1722b0\tfunction\n')]
# an inline function that another file may have too, and somebody who calls it
def inline(head, body, call, library='LIBCMT', first=''): return [(f'{library}/planted.c', None, f'{first}__declspec(noinline) __inline {head}\n{{\n    {body}\n}}\nint planted_caller(int *p)\n{{\n    return {call};\n}}\n')]
NUMBERED = '8b 48 14 69 c9 fd 43 03 00 81 c1 c3 9e 26 00 89 48 14 8b c1 c1 e8 10 25 ff 7f 00 00 c3'.split()            # all of rand behind its call
def rand(front, begin, word, back=''): return [('int __cdecl rand(void)\n{\n    struct _tiddata *ptd = _getptd();\n\n    return ((ptd->_holdrand = ptd->_holdrand * 214013L + 2531011L) >> 16) & 0x7fff;\n}', f'{front}__declspec(naked) int __cdecl rand(void)\n{{\n    {begin} {{\n        call _getptd\n' + ''.join(f'        {word} 0x{b}\n' for b in NUMBERED) + f'    }}\n}}\n{back}')]
HEAP = ('LIBCMT/planted.c', None, 'void *XapiProcessHeap;\n')               # its place stands in the list of XAPILIB, whose LocalFree leads there
# the last table of the section DOLBY; its last five words are zeros behind the end of the section's part in the file
STATE = '0x18, 1, 1, 0, 0, 7, 1, 0x1f, 9, 0, 1, 1, 0, 0, 1, 0xef, 0, 0x65ac8c, 2'
def state(numbers): return [('DSOUND/planted.c', None, f'#pragma const_seg("DOLBY")\nconst unsigned long ep_state[] = {{ {numbers} }};\n'), ('DSOUND/places.tsv', '', '_ep_state\t0xfc0900\tdata\n')]
def input_pass(address): return [('D3DX8/planted.c', None, f'struct info {{ char before[0x18c]; unsigned long *inputctl; }};\nvoid finish_input_pass(struct info *info)\n{{\n    *info->inputctl = {address};\n}}\n'), ('D3DX8/places.tsv', '', '_finish_input_pass\t0x19fffd\tfunction\n')]
# the three entries of the list of what runs before main (0x20fed4), each in a file of its own as in the runtime
ENTRIES = [('first', '__onexitinit', 0x20fed4, 0), ('second', '__initstdio', 0x20fed8, 0x17bb4a), ('third', '__initmbctable', 0x20fedc, 0x17de98)]
def entries(*parts, **others): return [(f'LIBCMT/{name}.c', None, f'int __cdecl {others.get(name, function)}(void);\n#pragma data_seg("{part}")\nint (__cdecl *{name})(void) = {others.get(name, function)};\n') for part, (name, function, _, _) in zip(parts, ENTRIES) if part] + [('LIBCMT/places.tsv', '', ''.join(f'_{name}\t{at:#x}\tdata\n' + f'_{function}\t{to:#x}\tfunction\n' * bool(to) for name, function, at, to in ENTRIES))]
WRONG_VALUE = ('extern LONGLONG g_TicksPerMillisecond;', 'LONGLONG g_TicksPerMillisecond = 5;')
# rand in assembly: its instructions behind the call, the same 29 bytes as numbers (the two structures make the listing show them as it shows the instructions), and a source that has both and asks which of them to show
WORDS_OF_RAND = ''.join(f'        {l}\n' for l in ('mov ecx, dword ptr [eax + 14h]', 'imul ecx, ecx, 343fdh', 'add ecx, 269ec3h', 'mov dword ptr [eax + 14h], ecx', 'mov eax, ecx', 'shr eax, 16', 'and eax, 7fffh', 'ret'))
BYTES_OF_RAND = ''.join(f'        {l}\n' for l in ('db 8bh, 48h, 14h', 'two4 <69h, 0c9h, 343fdh>', 'two4 <81h, 0c1h, 269ec3h>', 'db 89h, 48h, 14h', 'db 8bh, 0c1h', 'db 0c1h, 0e8h, 10h', 'one4 <25h, 7fffh>', 'db 0c3h'))
def rand_asm(body, head='', cpu='.686'): return [('LIBCMT/rand.c', '', None), ('LIBCMT/rand.asm', None, f"        {cpu}\none4    struct 1\none     db ?\nfour    dd ?\none4    ends\ntwo4    struct 1\none     db ?\ntwo     db ?\nfour    dd ?\ntwo4    ends\n{head}_TEXT   segment byte public use32 'CODE'\n        assume cs:_TEXT\n"
    f'extern  __getptd:near\n        public  _rand\n_rand   proc near\n{body}_rand   endp\n_TEXT   ends\n        end\n')]
CALL = '        call    __getptd\n'
def two_faces(test, head=''): return rand_asm(f'{CALL}if {test}\n{WORDS_OF_RAND}else\n{BYTES_OF_RAND}endif\n', head)
AS_BYTES = r'EQUAL BUT .* _rand .*has bytes written as numbers \(29 at 0x178d8b\)', r'LOST .* _rand '
# the numbers behind a line that only looks like the begin of a structure, and the same bytes as instructions in a segment for data, whose begin and end stand behind other names
ELSEWHERE = "ro      textequ <CONST segment dword use32 'CONST'>\nre      textequ <CONST ends>\nzzz     macro what\n        endm\n"; SWAPPED = f'{CALL}        ro\n        org     5\n{WORDS_OF_RAND}        re\nzzz     struct\n{BYTES_OF_RAND}zzz     ends\n'
PLANTS = [
    # what the instructions show
    ('a constant changed', 'LIBCMT', [('214013L', '214015L')], r'DIFFERENT .* _rand .*first at \+0x', '_rand'),
    ('two operands exchanged', 'LIBCMT', [('(int)(*src - *dst)', '(int)(*dst - *src)')], r'DIFFERENT .* _wcscmp ', '_wcscmp'),
    ('a comparison one step off', 'LIBCMT', [('else if (ret > 0)', 'else if (ret >= 0)')], r'DIFFERENT .* _wcscmp ', '_wcscmp'),
    ('a number with a sign for one without', 'XMV', [('DWORD Current;', 'long Current; ')], r'DIFFERENT .* @ReadOneBit@4 ', '@ReadOneBit@4'),
    ('a member of a structure moved by four bytes', 'XMV', [('char between2[0x10];', 'char between2[0x14];')], r'DIFFERENT .* _UpdateTimeElapsed@12 ', '_UpdateTimeElapsed@12'),
    ('two statements exchanged', 'D3DX8', [('    png_ptr->gamma = (float)file_gamma;\n    png_ptr->screen_gamma = (float)scrn_gamma;', '    png_ptr->screen_gamma = (float)scrn_gamma;\n    png_ptr->gamma = (float)file_gamma;')], r'DIFFERENT .* _png_set_gamma ', '_png_set_gamma'),
    ('a statement left out', 'D3DX8', [('    png_ptr->output_flush_fn = NULL;\n', '')], r'DIFFERENT .* _png_set_read_fn ', '_png_set_read_fn'),
    ('one instruction in assembly changed', 'LIBCMT', [('and     cl, 31', 'and     cl, 63')], r'DIFFERENT .* __allshl .*first at \+0x16', '__allshl'),
    ('one bit in an __asm block changed', 'XMV', [('movq mm3, [ebx + 8]', 'movq mm4, [ebx + 8]')], r'DIFFERENT .* _AddDCToBlock@16 ', '_AddDCToBlock@16'),
    # the length
    ('one instruction more at the end, equal to the filler behind the function', 'LIBCMT', [('        ret\n_allshl endp', '        ret\n        int     3\n_allshl endp')], r'EQUAL BUT .* __allshl .*ends with filler', '__allshl'),
    ('one instruction more in the middle', 'LIBCMT', [('        shld    edx, eax, cl', '        nop\n        shld    edx, eax, cl')], r'DIFFERENT .* __allshl ', '__allshl'),
    ('the last instruction missing, all others equal', 'LIBCMT', [('        ret\n_allshl endp', '_allshl endp')], r'DIFFERENT .* __allshl .*ours has 30 bytes, the program\'s function 31', '__allshl'),
    ('a function that goes on into the next one, all bytes equal', 'LIBCMT', [('LIBCMT/planted.asm', None, '        .686\n        .model flat, c\n        .code\ncontrolfp_long proc near\n        mov eax, [esp + 8]\n        and eax, 0fff7ffffh\n        push eax\n        push dword ptr [esp + 8]\n        db 0e8h, 0bbh, 0ffh, 0ffh, 0ffh\n        pop ecx\n        pop ecx\n        ret\n        xor eax, eax\ncontrolfp_long endp\n        end\n'),
        ('LIBCMT/places.tsv', '__controlfp\t0x17d3b3', '_controlfp_long\t0x17d3b3'), ('LIBCMT/controlfp.c', '', None)], r'DIFFERENT .* _controlfp_long .*runs 2 bytes into the function that begins at', '_controlfp_long'),
    # links: the bytes are equal, only the place is wrong
    ('a call of the wrong function', 'XMV', [('int __stdcall QueryPerformanceCounter(', 'int __stdcall QueryPerformanceFrequency('), ('        QueryPerformanceCounter(&Now)', '        QueryPerformanceFrequency(&Now)')], r'DIFFERENT .* _UpdateTimeElapsed@12 .*link at \+0x17: _QueryPerformanceFrequency@4 is at 0x1722c1, the program goes to 0x1722b0', '_UpdateTimeElapsed@12'),
    ('a call of the wrong function in a __finally part', 'LIBCMT', [('__finally {\n        _unlockexit();', '__finally {\n        _lockexit();')], r'DIFFERENT .* __onexit .*__lockexit is at 0x179a89, the program goes to 0x179a92', '__onexit'),
    ('two tables of the same kind exchanged', 'DSOUND', [('(g_aflCosine[nAzimuth] * g_aflCosine[nElevation])', '(g_aflSine[nAzimuth] * g_aflSine[nElevation])'), ('1.0f - g_aflSine[nAzimuth] * g_aflSine[nElevation]', '1.0f - g_aflCosine[nAzimuth] * g_aflCosine[nElevation]')], r'DIFFERENT .* \?GetCenterVolume\S+ .*g_aflSine\S+ is at 0x1bb7a8, the program goes to 0x1bb860', '?GetCenterVolume@CFullHRTFSource@DirectSound@@SGXMMPAJ0@Z'),
    ('the wrong entry of an array', 'D3D8', [('#define D3DRS_LINEWIDTH 157', '#define D3DRS_LINEWIDTH 156')], r'DIFFERENT .* _D3DDevice_SetRenderState_LineWidth@4 .*_D3D__RenderState', '_D3DDevice_SetRenderState_LineWidth@4'),
    ('the wrong function of the kernel', 'DSOUND', [('dllimport) void __stdcall RtlLeaveCriticalSection(', 'dllimport) void __stdcall RtlEnterCriticalSection('), ('if (m_fLocked) RtlLeaveCriticalSection(', 'if (m_fLocked) RtlEnterCriticalSection(')], r'DIFFERENT .* \?PlayEx\S+ .*__imp__RtlEnterCriticalSection@4', '?PlayEx@CDirectSoundBuffer@DirectSound@@QAGJ_JK@Z'),
    ('an address written as a number in place of the variable', 'D3D8', [('    CDevice *pDevice = D3D__pDevice;\n\n    pFieldStatus', '    CDevice *pDevice = *(CDevice **)0x1901c8;\n\n    pFieldStatus')], r'DIFFERENT .* _D3DDevice_GetDisplayFieldStatus@4 .*the program has the address 0x1901c8, ours a plain number', '_D3DDevice_GetDisplayFieldStatus@4'),
    # what the compiler put into other sections, and tables
    ('a letter of a text changed', 'D3DX8', [('Call to NULL read function', 'Call to NULL read Function')], r'DIFFERENT .* _png_read_data .*contents differ', '_png_read_data'),
    ('a text cut off by one letter', 'D3DX8', [('write_data_fn to NULL.")', 'write_data_fn to NULL")')], r'DIFFERENT .* _png_set_read_fn .*contents differ', '_png_set_read_fn'),
    ('a number with a point changed', 'D3DX8', [('#define PNG_GAMMA_THRESHOLD 0.05', '#define PNG_GAMMA_THRESHOLD 0.06')], r'DIFFERENT .* _png_set_gamma .*__real@\S+ ?.*contents differ', '_png_set_gamma'),
    ('an entry of a table changed', 'D3D8', [('0x800, 0xa00, 0xc00', '0x800, 0xa01, 0xc00')], r'DIFFERENT .* \?g_TilePitches\S+ .*contents differ from those at 0x18da40, first at \+0x1c', '?g_TilePitches@D3D@@3QBKB'),
    ('one case of a switch moved to another answer', 'XGRAPHC', [('case D3DFMT_YUY2: case D3DFMT_UYVY:\n        return 4;', 'case D3DFMT_UYVY:\n        return 4;\n    case D3DFMT_YUY2:')], r'DIFFERENT .* _XGBytesPerPixelFromFormat@4 .*first at \+0x5e', '_XGBytesPerPixelFromFormat@4'),
    ('a value where the program has none', 'XMV', [('extern LONGLONG g_TicksPerMillisecond;', 'LONGLONG g_TicksPerMillisecond = 5;')], (r'DIFFERENT .* _g_TicksPerMillisecond ', r'WRONG .* _g_TicksPerMillisecond: a variable or table that is DIFFERENT'), '_g_TicksPerMillisecond'),
    ('two variables of a file in the wrong order', 'LIBCMT', [('extern _PVFV *__onexitbegin;', '_PVFV *__onexitbegin = 0;'), ('extern _PVFV *__onexitend;', '_PVFV *__onexitend = 0;')], (r'DIFFERENT .* ___onexitend .*do not lie to each other as in the program', r'WRONG .* ___onexitend'), '___onexitend'),
    # calls that no link shows, and copies of inline functions
    ('a call inside an assembly file that leads to the wrong function', 'LIBCMT', pair('first_one', *FIRST) + [('LIBCMT/places.tsv', '', '_first_one\t0x1722b0\tfunction\n')], (r'DIFFERENT .* __exphyp_plus .*at \+0x0 the call leads to _first_one, which is at 0x1722b0; the program goes to 0x17ca8f', r'MATCH .* _first_one '), '__exphyp_plus', 0),
    ('a call inside an assembly file to a function without a place', 'LIBCMT', pair('nobody', *INVERSE), r'EQUAL BUT .* __exphyp_plus .*the call leads to _nobody, which has no place \(the program goes to 0x17ca8f\)', '__exphyp_plus', 0),
    ('a jump inside an assembly file to code that belongs to no function', 'XPP', [('XPP/front.asm', None, "        .586p\n_TEXT   segment byte public use32 'CODE'\n        assume cs:_TEXT\n        public _caller\nhelper: rept 358\n        nop\n        endm\n_caller proc\n        jmp helper\n_caller endp\n_TEXT   ends\n        end\n"), ('XPP/places.tsv', '', '_caller\t0x1f8dfa\tfunction\n')],
        r'EQUAL BUT .* _caller .*the jump leads out of the functions of its section, to 0x1f8c94 in the program', '_caller', 0),
    ('an assembly function that runs on into the wrong one', 'LIBCMT', RUNS_ON, r'DIFFERENT .* _drop_one .*the last instruction is no jump and no return, so it runs on and leads to _first_one, which is at 0x1722b0; the program goes to 0x17b4dc', '_drop_one', 0),
    ('a wrong inline function whose name only the game\'s list has', 'LIBCMT', inline('void __cdecl free(void *block)', '*(int *)block = 12345;', '(free(p), 1)'), r'DIFFERENT .* _free ', '_free', 0),
    ('a wrong copy of an inline function beside a right one in another file', 'LIBCMT', inline('unsigned int __cdecl wcslen(const unsigned short *s)', 'return *s + 3;', 'wcslen((void *)p)'), (r'DIFFERENT .* _wcslen .*planted.c', r'FAULT .*planted.c: its _wcslen is DIFFERENT, while LIBCMT/wcslen.c has the one that the program has at 0x00178558'), ''),
    ('a wrong copy of an inline function of the game', 'LIBCMT', inline('int __cdecl sgPolyPoolNPolygons(int *pool)', 'return pool[1];', 'sgPolyPoolNPolygons(p)'), (r'DIFFERENT .* _sgPolyPoolNPolygons ', r'FAULT .*its _sgPolyPoolNPolygons is not the one that the program has at 0x0014e700'), '_sgPolyPoolNPolygons'),
    ('an inline function of the game without its last instruction', 'LIBCMT', [('LIBCMT/planted.c', None, '__declspec(naked) __inline int __cdecl sgPolyPoolNPolygons(int *pool)\n{\n    __asm mov eax, [esp + 4]\n    __asm mov eax, [eax]\n}\nint planted_caller(int *p)\n{\n    return sgPolyPoolNPolygons(p);\n}\n')],
        (r'DIFFERENT .* _sgPolyPoolNPolygons .*ours has 6 bytes, the game\'s list says 7', r'FAULT .*its _sgPolyPoolNPolygons is not the one'), '_sgPolyPoolNPolygons'),
    ('a public name for a number that is another than the list has', 'XAPILIB', [('XAPILIB/planted.asm', None, '        .586p\n        public __tls_array\n__tls_array equ 2ch\n        end\n')], r'FAULT .*XAPILIB/planted.asm: __tls_array is the number 0x2c here, but 0x4 \(number\) in the lists', ''),
    # settings
    ('wrong settings for a library', 'D3DX8', [('D3DX8/flags.txt', '/O1 /Oi', '/O2')], r'DIFFERENT .* _D3DXMatrixTranspose@8 ', '_D3DXMatrixTranspose@8'),
    ('/arch:SSE', 'D3D8', [('D3D8/flags.txt', '\n/O2', '\n/O2 /arch:SSE')], r'DIFFERENT .* _D3DDevice_SetRenderState_LineWidth@4 ', '_D3DDevice_SetRenderState_LineWidth@4'),
    ('wrong settings for one file that give the same bytes', 'XMV', [('/* Reads the film\'s data', '// flags: /O2\n/* Reads the film\'s data')], r'EQUAL BUT .* @ReadOneBit@4 .*line of 16 bytes', '@ReadOneBit@4'),
    # the lists
    ('a function\'s place moved by one byte', 'LIBCMT', [('LIBCMT/places.tsv', '__controlfp\t0x17d3b3', '__controlfp\t0x17d3b4')], r'DIFFERENT .* __controlfp ', '__controlfp'),
    ('the place of a called function moved by one byte', 'LIBCMT', [('LIBCMT/places.tsv', '__getptd\t0x17bde2', '__getptd\t0x17bde3')], r'DIFFERENT .* _rand .*__getptd is at 0x17bde3, the program goes to 0x17bde2', '_rand'),
    ('the place of a variable moved by four bytes', 'XAPILIB', [('XAPILIB/places.tsv', '_XapiProcessHeap\t0xfb9354', '_XapiProcessHeap\t0xfb9358')], r'DIFFERENT .* _LocalFree@4 .*_XapiProcessHeap is at', '_LocalFree@4'),
    ('the distance of a thread variable changed', 'XAPILIB', [('XAPILIB/places.tsv', '_XapiLastErrorCode\t0x8', '_XapiLastErrorCode\t0xc')], r'DIFFERENT .* _GetLastError@0 .*_XapiLastErrorCode is 0xc in places.tsv, the program has 0x8', '_GetLastError@0'),
    ('the place of a called function missing', 'LIBCMT', [('LIBCMT/places.tsv', '__getptd\t0x17bde2\tfunction\n', '')], r'EQUAL BUT .* _rand .*not checked, __getptd has no place', '_rand'),
    ('a function\'s own place missing', 'XMV', [('XMV/places.tsv', '_IsFlat@36\t0x1d59f7\tfunction\n', '')], r'NO PLACE .* _IsFlat@36 ', '_IsFlat@36'),
    ('a static name without its file', 'LIBCMT', [('LIBCMT/places.tsv', 'function\tonexit.c', 'function')], r'NO PLACE .* __onexit_lk ', '__onexit_lk'),
    ('a function listed as a variable', 'LIBCMT', [('LIBCMT/places.tsv', '_wcslen\t0x178558\tfunction', '_wcslen\t0x178558\tdata')], r'DIFFERENT .* _wcslen .*places.tsv calls it data', '_wcslen'),
    ('two names on one place', 'LIBCMT', [('LIBCMT/places.tsv', '_wcslen\t0x178558\tfunction\n', '_wcslen\t0x178558\tfunction\n_lstrlenW\t0x178558\tfunction\n')], r'FAULT .*0x00178558: more than one function stands here in the lists: _lstrlenW, _wcslen', ''),
    ('one name on two places, in the lists of two libraries', 'LIBCMT', [('XMV/places.tsv', '_IsFlat@36', '__getptd\t0x17bde4\tfunction\n_IsFlat@36')], r'FAULT .*__getptd is function at 0x0017bde4 here, but function at 0x0017bde2', ''),
    ('a place that the game\'s proved list has elsewhere', 'LIBCMT', [('LIBCMT/places.tsv', '_rand\t0x178d86', '_rand\t0x178d73')], r'FAULT .*_rand is at 0x00178d73 here, but the game\'s proved list has rand at 0x00178d86', '_rand'),
    ('a second name that stands for no function', 'LIBCMT', [('LIBCMT/places.tsv', '_wcslen\t0x178558\tfunction\n', '_wcslen\t0x178558\tfunction\n_twin\t0x17858b\tmerged\n')], r'FAULT .*0x0017858b: _twin is `merged`, but no `function` and no `data` stands there', ''),
    ('two names for one variable', 'LIBCMT', [('LIBCMT/places.tsv', '___onexitend\t0xfb97d0\tdata\n', '___onexitend\t0xfb97d0\tdata\n_atexit_end\t0xfb97d0\tdata\n')], r'FAULT .*0x00fb97d0: more than one variable stands here in the lists: ___onexitend, _atexit_end', ''),
    ('a function that begins nowhere in functions.tsv', 'LIBCMT', [('LIBCMT/borders.tsv', None, '0x178558\t0\tfunction\tplanted\n')], (r'EQUAL BUT .* _wcslen .*no function that begins here', r'FAULT .*22 bytes at 0x178558 belong to no function any more'), '_wcslen'),
    ('a wrong length in borders.tsv', 'LIBCMT', [('LIBCMT/borders.tsv', None, '0x178558\t23\tfunction\tplanted\n')], r'DIFFERENT .* _wcslen .*ours has 22 bytes, borders.tsv says 23', '_wcslen'),
    # bytes for code
    ('a function written as numbers', 'LIBCMT', [('int __cdecl rand(void)\n{\n    struct _tiddata *ptd = _getptd();\n\n    return ((ptd->_holdrand = ptd->_holdrand * 214013L + 2531011L) >> 16) & 0x7fff;\n}',
        '__declspec(naked) int __cdecl rand(void)\n{\n    __asm {\n        call _getptd\n        _emit 0x8b\n        _emit 0x48\n        _emit 0x14\n        imul ecx, ecx, 0x343fd\n        add ecx, 0x269ec3\n        mov [eax + 0x14], ecx\n        mov eax, ecx\n        shr eax, 16\n        and eax, 0x7fff\n        ret\n    }\n}')],
        r'EQUAL BUT .* _rand .*LIBCMT/rand.c line \d+ has bytes written as numbers', '_rand'),
    ('a function written as numbers behind a text that looks like the begin of a comment', 'LIBCMT', rand('#define NOTE "/*"\n', '__asm', '_emit', '#define END "*/"\n'), r'EQUAL BUT .* _rand .*rand.c has bytes written as numbers \(29 at 0x178d8b\)', '_rand'),
    ('a function written as numbers, the word for it put together by the preprocessor', 'LIBCMT', rand('#define JOIN(a, b) a##b\n#define BLOCK JOIN(__as, m)\n#define PUT JOIN(_em, it)\n', 'BLOCK', 'PUT'), r'EQUAL BUT .* _rand .*rand.c has bytes written as numbers \(29 at 0x178d8b\)', '_rand'),
    ('a function written as numbers in assembly', 'XAPILIB', new('as_numbers', '0x1722b0\tfunction', 'dd 0' + 'h, 0'.join(''.join(BYTES[i:i + 4][::-1]) for i in range(0, 16, 4)) + 'h', 'BYTE 0' + BYTES[16] + 'h'), r'EQUAL BUT .* _as_numbers .*as_numbers.asm line 6 has bytes written as numbers', '_as_numbers', 0),
    ('a function written as numbers in a file that the source takes in', 'XAPILIB', [('XAPILIB/body.inl', None, '__declspec(naked) void as_numbers(void)\n{\n    __asm {\n' + ''.join(f'        _emit 0x{b}\n' for b in BYTES) + '    }\n}\n'),
        ('XAPILIB/planted.c', None, '#include "body.inl"\n'), ('XAPILIB/places.tsv', '', '_as_numbers\t0x1722b0\tfunction\n')], r'EQUAL BUT .* _as_numbers .*body.inl line 4 has bytes written as numbers', '_as_numbers', 0),
    ('a function written as numbers through a macro', 'XAPILIB', [('XAPILIB/macro.asm', None, asm('through_macro', *FIRST).replace('        .code', 'two     macro a, b\n        db a, b\n        endm\n        .code').replace('rdtsc', 'two 0fh, 31h')), ('XAPILIB/places.tsv', '', '_through_macro\t0x1722b0\tfunction\n')],
        r'EQUAL BUT .* _through_macro .*has bytes written as numbers \(2 at 0x1722b4\)', '_through_macro', 0),
    ('a function written as numbers through a second name for db', 'XAPILIB', [('XAPILIB/alias.asm', None, asm('through_alias', *FIRST).replace('        .code', 'put     textequ <db>\ntsc     equ 0fh\n        .code').replace('rdtsc', 'put tsc, 31h')), ('XAPILIB/places.tsv', '', '_through_alias\t0x1722b0\tfunction\n')],
        r'EQUAL BUT .* _through_alias .*has bytes written as numbers \(2 at 0x1722b4\)', '_through_alias', 0),
    ('a function written as numbers through a word that a macro puts together', 'XAPILIB', [('XAPILIB/glue.asm', None, asm('through_glue', *FIRST).replace('        .code', 'kind    textequ <d>\nsize1   textequ <b>\nstep    catstr  kind, size1\n        .code').replace('rdtsc', 'step 0fh, 31h')), ('XAPILIB/places.tsv', '', '_through_glue\t0x1722b0\tfunction\n')],
        r'EQUAL BUT .* _through_glue .*has bytes written as numbers \(2 at 0x1722b4\)', '_through_glue', 0),
    ('all of rand but its call as numbers, the word for them put together by a macro', 'LIBCMT', [('LIBCMT/rand.c', '', None), ('LIBCMT/rand.asm', None, "        .586p\nkind    textequ <d>\nsize1   textequ <b>\nstep    catstr  kind, size1\n_TEXT   segment byte public use32 'CODE'\n        assume cs:_TEXT\nextern  __getptd:near\n        public  _rand\n_rand   proc near\n        call    __getptd\n"
        '        step    ' + ', '.join(f'0{b}h' for b in NUMBERED) + '\n_rand   endp\n_TEXT   ends\n        end\n')], (r'EQUAL BUT .* _rand .*has bytes written as numbers \(29 at 0x178d8b\)', r'LOST .* _rand '), '_rand'),
    ('numbers behind the name of an instruction', 'XAPILIB', [('XAPILIB/mask.asm', None, asm('through_mask', *FIRST).replace('        .code', '        option nokeyword:<rdtsc>\nrdtsc   textequ <db 0fh, 31h>\n        .code')), ('XAPILIB/places.tsv', '', '_through_mask\t0x1722b0\tfunction\n')],
        r'EQUAL BUT .* _through_mask .*has bytes written as numbers \(2 at 0x1722b4\)', '_through_mask', 0),
    ('numbers through a type of our own', 'XAPILIB', [('XAPILIB/type.asm', None, asm('through_type', *FIRST).replace('        .code', 'pair    typedef word\n        .code').replace('rdtsc', 'pair 310fh')), ('XAPILIB/places.tsv', '', '_through_type\t0x1722b0\tfunction\n')],
        r'EQUAL BUT .* _through_type .*has bytes written as numbers \(2 at 0x1722b4\)', '_through_type', 0),
    ('numbers as a record', 'XAPILIB', [('XAPILIB/record.asm', None, asm('through_record', *FIRST).replace('        .code', 'pair    struct\none     db ?\ntwo     db ?\npair    ends\n        .code').replace('rdtsc', 'pair <0fh, 31h>')), ('XAPILIB/places.tsv', '', '_through_record\t0x1722b0\tfunction\n')],
        r'EQUAL BUT .* _through_record .*has bytes written as numbers \(2 at 0x1722b4\)', '_through_record', 0),
    ('numbers that the listing does not show', 'XAPILIB', [('XAPILIB/hidden.asm', None, asm('through_hidden', *FIRST).replace('        rdtsc\n', '        .nolist\n        db 0fh, 31h\n        .list\n')), ('XAPILIB/places.tsv', '', '_through_hidden\t0x1722b0\tfunction\n')],
        r'EQUAL BUT .* _through_hidden .*has bytes written as numbers', '_through_hidden', 0),
    ('all of rand but its call as numbers, and instructions for a run under .686p (@Cpu)', 'LIBCMT', two_faces('@Cpu and 80h'), AS_BYTES, '_rand'),
    ('the last instruction of rand as a number, and an instruction for a run under .686p (@Cpu)', 'LIBCMT', rand_asm(CALL + WORDS_OF_RAND.replace('        ret\n', 'if @Cpu and 80h\n        ret\nelse\n        db 0c3h\nendif\n')), (r'EQUAL BUT .* _rand .*has bytes written as numbers \(1 at 0x178da7\)', r'LOST .* _rand '), '_rand'),
    ('all of rand but its call as numbers, and instructions for a copy in another folder (@FileCur)', 'LIBCMT', two_faces('@InStr(1, %path, <crlf>)', 'path    catstr <!">, @FileCur, <!">\n'), AS_BYTES, '_rand'),
    ('all of rand but its call as numbers, and instructions for a copy with CR LF (a comma at the end of an argument)', 'LIBCMT', two_faces('cr eq 2', 'ends    macro what:vararg\ncr      = @SizeStr(<what>)\n        endm\n        ends x,\n'.replace('ends ', 'tail ')),
        (r'EQUAL BUT .* _rand +nobody can see whether LIBCMT/rand.asm has bytes written as numbers: the source gives something else when its lines end with CR LF', r'LOST .* _rand '), '_rand'),
    ('numbers behind the false begin of a structure, with instructions in another segment for them', 'LIBCMT', rand_asm(SWAPPED, ELSEWHERE), (r'EQUAL BUT .* _rand .*has bytes written as numbers', r'LOST .* _rand '), '_rand'),
    ('the same, all of it out of one macro', 'LIBCMT', rand_asm('        all\n', ELSEWHERE + "CONST   segment dword use32 'CONST'\n        db 5 dup (0)\nCONST   ends\nall     macro\n" + SWAPPED + '        endm\n', '.586'), (r'EQUAL BUT .* _rand .*has bytes written as numbers', r'LOST .* _rand '), '_rand'),
    ('long numbers with a name, whose bytes ml.exe lists on the next line', 'LIBCMT', rand_asm(CALL + 'a1      dt 81000343fdc96914488br\na2      dt 0c18b14488900269ec3c1r\n' + ''.join(WORDS_OF_RAND.splitlines(True)[5:])), (r'EQUAL BUT .* _rand .*has bytes written as numbers \(20 at 0x178d8b\)', r'LOST .* _rand '), '_rand'),
    ('instructions out of one macro under .686, where ml.exe names only the first', 'LIBCMT', rand_asm('        all\n', 'all     macro\n' + CALL + WORDS_OF_RAND + '        endm\n'), (r'EQUAL BUT .* _rand .*has bytes written as numbers \(29 at 0x178d8b\).*\(or a macro made it under .686: ', r'LOST .* _rand '), '_rand'),
    ('numbers behind an instruction of which ml.exe lists more bytes than there are', 'XMV', points(*POINTS[:3], 'db 0fh, 70h, 0c0h, 50h', *POINTS[4:]), r'EQUAL BUT .* _two_rows .*has bytes written as numbers \(4 at 0x1cfa4d\)', '_two_rows', 0),
    ('numbers behind a macro that has a name of its own, in a file whose lines end with LF', 'XAPILIB', behind_macro(None), r'EQUAL BUT .* _behind_macro .*has bytes written as numbers \(2 at 0x1722b4\)', '_behind_macro', 0),
    ('numbers behind such a macro of an included file', 'XAPILIB', behind_macro('fetch.inc'), r'EQUAL BUT .* _behind_macro .*has bytes written as numbers', '_behind_macro', 0),
    ('a jump as numbers without a line in as-numbers.tsv', 'XAPILIB', FAR, r'EQUAL BUT .* far_jump .*has bytes written as numbers \(7 at 0x17823d\)', 'far_jump', 0),
    ('a line in as-numbers.tsv that names too few bytes', 'XAPILIB', FAR + [('XAPILIB/as-numbers.tsv', None, '0x17823d\t5\tplanted\n')], (r'EQUAL BUT .* far_jump .*\(7 at 0x17823d\)', r'FAULT .*as-numbers.tsv line 1: the source writes 7 bytes at 0x17823d as numbers, not 5'), 'far_jump'),
    ('a whole function as numbers with a line in as-numbers.tsv', 'XAPILIB', new('as_numbers', '0x1722b0\tfunction', *(f'db 0{b}h' for b in BYTES)) + [('XAPILIB/as-numbers.tsv', None, '0x1722b0\t17\tplanted\n')], (r'EQUAL BUT .* _as_numbers ', r'FAULT .*17 bytes in the function at 0x1722b0. An instruction has 15 at most'), '_as_numbers'),
    ('a line in as-numbers.tsv that no source needs', 'XAPILIB', [('XAPILIB/as-numbers.tsv', None, '0x17823d\t7\tplanted\n')], r'FAULT .*as-numbers.tsv line 1: no source writes the bytes at 0x17823d as numbers', ''),
    ('a line in as-numbers.tsv without a reason', 'XAPILIB', FAR + [('XAPILIB/as-numbers.tsv', None, '0x17823d\t7\n')], r'FAULT .*as-numbers.tsv line 1: must be address, bytes and the reason', 'far_jump'),
    ('a mark between two functions with a wrong letter', 'LIBCMT', HANDLER('VC20XC01'), r'FAULT .*the 8 bytes in front of _handler are not those that the program has at 0x179280', ''),
    ('a function in front of a mark that no list names', 'LIBCMT', EPILOG, r'EQUAL BUT .* __SEH_epilog .*the program goes on after it with bytes that are no filler \(5643323058433030\)', '__SEH_epilog', 0),
    # what is not in the program
    ('a function that only the compiler needs, without its comment', 'XMV', [('XMV/planted.c', None, HELPER), ('XMV/places.tsv', '', '_helper\t0\tstand-in\n')], (r'STAND-IN .* _helper ', r'FAULT .*the lists have 1 `stand-in` here, but the source has 0 comments STAND-IN'), '_helper'),
    ('a function of the program called a stand-in', 'LIBCMT', [('LIBCMT/places.tsv', '_wcslen\t0x178558\tfunction', '_wcslen\t0\tstand-in'), ('LIBCMT/wcslen.c', '', '/* STAND-IN: not in the program; planted */\n')], (r'FAULT .*_wcslen is `stand-in` in the lists, but the program has these very bytes at 0x178558', r'LOST .* _wcslen '), '_wcslen'),
    ('a function that no public source has called left out by the linker', 'D3DX8', [('D3DX8/pngget.c', None, SIGNATURE.replace('signature', 'nothing')), ('D3DX8/places.tsv', '', '_png_get_nothing\t0\tleft-out\n')], r'FAULT .*_png_get_nothing is `left-out` in the lists, but no public source has png_get_nothing in a file pngget.c', '_png_get_nothing'),
    ('a stand-in with an address', 'XMV', [('XMV/planted.c', None, '/* STAND-IN: not in the program; planted */\n' + HELPER), ('XMV/places.tsv', '', '_helper\t0x1d2c0a\tstand-in\n')], r'FAULT .*XMV/places.tsv line \d+: must be name, address, kind', '_helper'),
    ('a call to something that is not in the program', 'XAPILIB', [('XAPILIB/error.c', 'DWORD __stdcall WaitForSingleObject(HANDLE', 'DWORD __stdcall SomethingElse(HANDLE'), ('WaitReturn = WaitForSingleObject(', 'WaitReturn = SomethingElse('), ('XAPILIB/places.tsv', '', '_SomethingElse@8\t0\tstand-in\n')],
        (r'EQUAL BUT .* _GetOverlappedResult@16 .*_SomethingElse@8 has no place \(places.tsv calls it `stand-in`\)', r'NOTE .*no source has _SomethingElse@8'), '_GetOverlappedResult@16'),
    # who claims what
    ('the same function in two files', 'LIBCMT', [('LIBCMT/planted.c', None, 'unsigned int __cdecl wcslen(const unsigned short *wcs)\n{\n    const unsigned short *eos = wcs;\n    while (*eos++)\n        ;\n    return (unsigned int)(eos - wcs - 1);\n}\n')], r'FAULT +CLASH _wcslen ', ''),
    ('a function that lies inside another', 'LIBCMT', [('LIBCMT/planted.asm', None, '        .686\n        .model flat, c\n        .code\ntail    proc near\n        xor eax, eax\n        xor edx, edx\n        ret\ntail    endp\n        end\n'), ('LIBCMT/places.tsv', '_wcslen\t', '_tail\t0x178dca\tfunction\n_wcslen\t')], r'FAULT +CLASH __allshl .*_tail', '_tail'),
    ('a function listed as `merged` that is longer than the first one', 'XAPILIB', new('first_only', '0x1722b0\tfunction', *FIRST) + [('XAPILIB/longer.asm', None, asm('longer', *FIRST, *SECOND)), ('XAPILIB/places.tsv', '', '_longer\t0x1722b0\tmerged\n')],
        (r'MATCH .* _first_only ', r'DIFFERENT .* _longer .*runs 20 bytes into', r'^XAPILIB +6 of 145 ', r'FAULT .*XAPILIB/longer.asm: its _longer is DIFFERENT, while XAPILIB/first_only.asm has the one that the program has at 0x001722b0, _first_only'), '_longer'),
    ('a wrong function under a name that the lists call `merged`, beside the right one', 'LIBCMT', [('LIBCMT/planted.c', None, 'unsigned int __cdecl twin(const unsigned short *s)\n{\n    return *s + 3;\n}\n'), ('LIBCMT/places.tsv', '', '_twin\t0x178558\tmerged\n')],
        (r'DIFFERENT .* _twin ', r'FAULT .*LIBCMT/planted.c: its _twin is DIFFERENT, while LIBCMT/wcslen.c has the one that the program has at 0x00178558, _wcslen. .*`merged`.*counts as one that does not match', r'^LIBCMT +9 of 263 '), '_twin'),
    ('a second function of the same kind written as numbers', 'XAPILIB', new('first_only', '0x1722b0\tfunction', *FIRST) + new('twin', '0x1722b0\tmerged', *FIRST[:1], 'db 0fh, 31h', *FIRST[2:]),
        (r'EQUAL BUT .* _twin .*has bytes written as numbers \(2 at 0x1722b4\)', r'FAULT .*XAPILIB/twin.asm: its _twin is EQUAL BUT, while XAPILIB/first_only.asm has', r'^XAPILIB +6 of 145 '), '_twin'),
    ('two functions of the program as one, with a label between them', 'XAPILIB', new('two_in_one', '0x1722b0\tfunction', *FIRST, 'public second', 'second::', *SECOND), (r'DIFFERENT .* _two_in_one .*runs 20 bytes into', r'^XAPILIB +6 of 145 '), '_two_in_one', 0),
    ('a tail of a function as a function of its own, with a line in borders.tsv', 'XAPILIB', new('tail_piece', '0x1722bb\tfunction', *FIRST[4:]) + [('XAPILIB/borders.tsv', None, '0x1722bb\t6\tfunction\tplanted\n')],
        r'FAULT .*the function at 0x1722b0 \(17 bytes\) runs into the one at 0x1722bb', ''),
    ('a function cut short, with a line in borders.tsv', 'XAPILIB', new('half', '0x1722b0\tfunction', *FIRST[:3]) + [('XAPILIB/borders.tsv', None, '0x1722b0\t8\tfunction\tplanted\n')], r'FAULT .*with its lines 9 bytes at 0x1722b8 belong to no function any more', ''),
    ('two functions of the program as one in an __asm block, with a label between them', 'XAPILIB', [('XAPILIB/planted.c', None, '__declspec(naked) void two_in_one(void)\n{\n    __asm {\n' + ''.join(f'        {l}\n' for l in (*FIRST, 'second:', *SECOND)).replace('2BB5C755h', '0x2BB5C755') + '    }\n}\n'), ('XAPILIB/places.tsv', '', '_two_in_one\t0x1722b0\tfunction\n')],
        (r'DIFFERENT .* _two_in_one .*runs 20 bytes into', r'^XAPILIB +6 of 145 '), '_two_in_one', 0),
    ('a function hidden under a longer one by a line with 0 bytes', 'XAPILIB', [('XAPILIB/borders.tsv', None, '0x1722b0\t37\tfunction\tplanted\n0x1722c1\t0\tfunction\tplanted\n')], (r'NOTE +0x001722c1: borders.tsv has 0 bytes .* it counts, as one that does not match', r'^XAPILIB +6 of 145 functions match, 258 of 24,526 bytes'), '', 0),
    ('a function hidden as data by a line with 0 bytes', 'XAPILIB', [('XAPILIB/borders.tsv', None, '0x1722b0\t0\tfunction\tplanted\n'), ('XAPILIB/places.tsv', '', '_no_function\t0x1722b0\tdata\n')], (r'NOTE +0x001722b0: borders.tsv has 0 bytes ', r'FAULT .*with its lines 17 bytes at 0x1722b0 belong to no function any more', r'^XAPILIB +6 of 145 functions match, 258 of 24,526 bytes'), ''),
    ('a function cut down to its first instructions, and the rest called data', 'XAPILIB', new('half', '0x1722b0\tfunction', *FIRST[:3]) + [('XAPILIB/borders.tsv', None, '0x1722b0\t8\tfunction\tplanted\n'), ('XAPILIB/places.tsv', '', '_the_rest\t0x1722b8\tdata\n')],
        (r'EQUAL BUT .* _half .*borders.tsv cuts it down to 8 bytes', r'FAULT .*with its lines 9 bytes at 0x1722b8 belong to no function any more', r'^XAPILIB +6 of 145 functions match, 258 of 24,526 bytes', r'^borders .* 9 bytes that functions.tsv counts belong to no function'), '_half'),
    ('a line with 0 bytes where functions.tsv has no function', 'XAPILIB', [('XAPILIB/borders.tsv', None, '0x1722b8\t0\tfunction\tplanted\n')], r'FAULT .*0 bytes at 0x1722b8 say that no function begins there, but functions.tsv has none there either', ''),
    # variables
    ('a table cut to its first entry', 'D3D8', [('g_TilePitches[26] = {\n    0x200, ', 'g_TilePitches[] = { 0x200 };\nstatic const DWORD rest[] = {\n    '), ('i < ARRAYSIZE(g_TilePitches)', 'i < 26')],
        (r'EQUAL BUT .* \?g_TilePitches\S+ .*ours ends after 4 bytes, but the program goes on: 100 more bytes', r'LOST .*g_TilePitches'), '?g_TilePitches@D3D@@3QBKB'),
    ('a table without its last entry', 'D3D8', [(', 0xc000, 0xe000', ', 0xc000'), ('g_TilePitches[26]', 'g_TilePitches[25]'), ('i < ARRAYSIZE(g_TilePitches)', 'i < 26')], r'EQUAL BUT .* \?g_TilePitches\S+ .*4 more bytes \(00e00000\)', '?g_TilePitches@D3D@@3QBKB'),
    ('a table without its last entry, with a line in borders.tsv', 'D3D8', [(', 0xc000, 0xe000', ', 0xc000'), ('g_TilePitches[26]', 'g_TilePitches[25]'), ('i < ARRAYSIZE(g_TilePitches)', 'i < 26'), ('D3D8/borders.tsv', None, '0x18da40\t100\tdata\tplanted\n')], r'LOST .*g_TilePitches\S+ .*with 104 bytes, now with 100', ''),
    ('a short text in place of a table of 4096 bytes', 'D3DX8', trees(r'"\x60\x07"', r'"\x50\x05"'), r'DIFFERENT .* _inflate_trees_fixed .*ours is a constant, but 0x32f0c8 lies in .data', '_inflate_trees_fixed', 0),
    ('a constant shorter than the program\'s', 'LIBCMT', [('LIBCMT/planted.asm', None, ADD_ONE), ('LIBCMT/places.tsv', '', '_add_one\t0x17b580\tfunction\n')],
        r'EQUAL BUT .* _add_one .*ours ends after 8 bytes, but the program goes on: 12 more bytes', '_add_one', 0),
    ('an address written as a number in a store', 'D3DX8', trees('(char *)0x32f0c8', '(char *)0x3300c8'), r'DIFFERENT .* _inflate_trees_fixed .*the program has the address 0x32f0c8, ours a plain number', '_inflate_trees_fixed', 0),
    ('the address of a function written as a number', 'D3DX8', input_pass('0x19ff33'), r'DIFFERENT .* _finish_input_pass .*at \+0xc the program has the address 0x19ff33, ours a plain number', '_finish_input_pass', 0),
    ('the address of a function written as a number that looks like an order to the graphics chip', 'D3D8', debug_block('181650h'), r'DIFFERENT .* _piece .*at \+0x3 the program has the address 0x181650, ours a plain number', '_piece', 0),
    ('an address written as a number in a table', 'XPP', [('XPP/planted.c', None, 'const unsigned long kind[11] = { 0x401, 0x1f63e8, 0x1f6408, 0x1f6414, 0x1f641c, 0, 0, 0, 0, 0x1f78f5, 0 };\n'), ('XPP/places.tsv', '', '_kind\t0x1f6420\tdata\n')], r'EQUAL BUT .* _kind .*has 0x\w+, which is the address of something, ours a plain number', '_kind', 0),
    ('a variable of the thread that nothing uses, with a made-up number', 'XMV', [('XMV/planted.c', None, '__declspec(thread) int nobody = 0;\n'), ('XMV/places.tsv', '', '_nobody\t0x3456\tnumber\n')], (r'EQUAL BUT .* _nobody .*nothing that matches leads there', r'^XMV .* 0 variables'), '_nobody', 0),
    ('a variable of zeros that nothing uses', 'XMV', [('XMV/planted.c', None, 'int nobody;\n'), ('XMV/places.tsv', '', '_nobody\t0xfb9400\tdata\n')], (r'EQUAL BUT .* _nobody .*nothing that matches leads there', r'^XMV .* 0 variables'), '_nobody', 0),
    ('a variable of zeros at a wrong place, four bytes behind the one that the function names', '', [HEAP, ('XAPILIB/places.tsv', '_XapiProcessHeap\t0xfb9354', '_XapiProcessHeap\t0xfb9358')], (r'EQUAL BUT .* _XapiProcessHeap .*nothing that matches leads there', r'DIFFERENT .* _LocalFree@4 .*_XapiProcessHeap is at'), '_XapiProcessHeap'),
    ('a variable of zeros in a table that is wrong itself', 'XPP', report(size=5), (r'EQUAL BUT .* _default_remote .*nothing that matches leads there', r'WRONG .* _remote_report'), '_default_remote'),
    ('a variable of zeros in a table that is cut short', 'XPP', [('XPP/planted.c', None, 'unsigned long remote_table[3];\nstruct { unsigned long kind; void *table; } remote_type = { 0x103, remote_table };\n'), ('XPP/places.tsv', '', '_remote_table\t0x1f644c\tdata\n_remote_type\t0x1f6468\tdata\n')],
        (r'EQUAL BUT .* _remote_table .*nothing that matches leads there', r'EQUAL BUT .* _remote_type .*ours ends after 8 bytes, but the program goes on'), '_remote_table', 0),
    ('a variable of zeros at another place than the table says', 'XPP', report(zeros=0x1f644c), (r'EQUAL BUT .* _default_remote .*nothing that matches leads there', r'DIFFERENT .* _remote_report .*_default_remote is at 0x1f644c, the program goes to 0x1f6458'), '_default_remote'),
    ('a variable of zeros for which only a lone address of ours speaks', 'XPP', [('XPP/planted.c', None, 'int nobody;\nint *holder = &nobody;\n'), ('XPP/places.tsv', '', '_nobody\t0x1f644c\tdata\n_holder\t0x1f646c\tdata\n'), ('XPP/borders.tsv', None, '0x1f646c\t4\tdata\tplanted\n')],
        (r'EQUAL BUT .* _nobody .*nothing that matches leads there', r'MATCH .* _holder ', r'^XPP .* 1 variables'), '_nobody', 0),
    ('a variable of zeros in a table of nothing but addresses, to which nothing leads', 'XMV', EXTRA_BITS + [('XMV/places.tsv', '', '_extra_bits\t0x1f6230\tdata\n')], (r'EQUAL BUT .* _no_bits .*nothing that matches leads there', r'MATCH .* _extra_bits +36 bytes'), '_no_bits', 0),
    ('a table without its zeros at the end, which stand in memory only', 'DSOUND', state(STATE), r'EQUAL BUT .* _ep_state .*ours ends after 76 bytes, but the program goes on: 20 more bytes \(0000000000000000\) up to 0xfc0960', '_ep_state', 0),
    ('a table with a number where the program has zeros in memory only', 'DSOUND', state(STATE + ', 0, 0, 0, 0, 1'), (r'DIFFERENT .* _ep_state .*the program has no such contents', r'WRONG .* _ep_state'), '_ep_state'),
    ('a table that is longer than the section', 'DSOUND', state(STATE + ', 0, 0, 0, 0, 0, 0'), (r'DIFFERENT .* _ep_state .*the program has no such contents', r'WRONG .* _ep_state'), '_ep_state'),
    ('an entry of a linker\'s list without the next one', 'LIBCMT', entries('.CRT$XIC', '.CRT$XIC', ''), (r'MATCH .* _first +4 bytes', r'EQUAL BUT .* _second .*ours ends after 4 bytes, but the program goes on: 4 more bytes \(98de1700\)'), '_second', 0),
    ('an entry of a linker\'s list in front of something that is no entry', 'LIBCMT', entries('.CRT$XIC', '.data', '.CRT$XIC'), r'EQUAL BUT .* _first .*ours ends after 4 bytes, but the program goes on', '_first', 0),
    ('an entry of a linker\'s list in front of an entry of another list', 'LIBCMT', entries('.CRT$XIC', '.OTHER$XIC', '.CRT$XIC'), r'EQUAL BUT .* _first .*ours ends after 4 bytes, but the program goes on', '_first', 0),
    ('two entries of a linker\'s list with names that the linker would sort the other way round', 'LIBCMT', entries('.CRT$XID', '.CRT$XIC', '.CRT$XID'), r'EQUAL BUT .* _first .*ours ends after 4 bytes, but the program goes on', '_first', 0),
    ('an entry of a linker\'s list in front of a wrong one', 'LIBCMT', entries('.CRT$XIC', '.CRT$XIC', '.CRT$XIC', second='__onexitinit'), (r'EQUAL BUT .* _first .*ours ends after 4 bytes, but the program goes on', r'WRONG .* _second'), '_first'),
    ('a variable on top of another one', 'XMV', [('XMV/planted.c', None, 'int on_top;\n'), ('XMV/places.tsv', '', '_on_top\t0xfb9354\tdata\n')], r'FAULT .*0x00fb9354: more than one variable stands here in the lists: _XapiProcessHeap, _on_top', '_on_top'),
    ('a variable that reaches into the next one', 'LIBCMT', [('extern _PVFV *__onexitend;', '_PVFV *__onexitend[2];'), ('__onexitend - (char *)', '*__onexitend - (char *)'), ('__onexitend = p + (__onexitend -', '*__onexitend = p + (*__onexitend -'), ('*(__onexitend++)', '*((*__onexitend)++)'), ('    __onexitend = __onexitbegin;', '    *__onexitend = __onexitbegin;')], r'EQUAL BUT .* ___onexitend .*the lists have ___onexitbegin inside it', '___onexitend', 0),
    ('one variable in two files, counted once', 'LIBCMT', [('extern _PVFV *__onexitbegin;', '_PVFV *__onexitbegin;'), ('LIBCMT/planted.c', None, 'int *__onexitbegin;\n')], (r'MATCH .* ___onexitbegin .*onexit.c', r'MATCH .* ___onexitbegin .*planted.c', r'^LIBCMT .* 1 variables'), '', 0),
    # names that are not what they are listed as
    ('a call to a wrong name that is listed as a variable', 'XAPILIB', [('XAPILIB/error.c', 'DWORD __stdcall WaitForSingleObject(HANDLE', 'DWORD __stdcall SomethingElse(HANDLE'), ('WaitReturn = WaitForSingleObject(', 'WaitReturn = SomethingElse('), ('XAPILIB/places.tsv', '', '_SomethingElse@8\t0x173d93\tdata\n')],
        (r'DIFFERENT .* _GetOverlappedResult@16 .*_SomethingElse@8 is `data` in the lists and cannot be called', r'FAULT .*_SomethingElse@8 is `data`, but 0x173d93 lies in the function at 0x173d93'), '_GetOverlappedResult@16'),
    ('a call to a wrong name that is listed as a label', 'XAPILIB', [('XAPILIB/error.c', 'DWORD __stdcall WaitForSingleObject(HANDLE', 'DWORD __stdcall SomethingElse(HANDLE'), ('WaitReturn = WaitForSingleObject(', 'WaitReturn = SomethingElse('), ('XAPILIB/places.tsv', '', '_SomethingElse@8\t0x173d93\tlabel\n')],
        r'FAULT .*_SomethingElse@8 is `label`, but the function _WaitForSingleObject@8 begins there', ''),
    ('a call to a second name that no source stands for is not proved by the first one', 'XAPILIB', [('XAPILIB/error.c', 'DWORD __stdcall WaitForSingleObject(HANDLE', 'DWORD __stdcall SomethingElse(HANDLE'), ('WaitReturn = WaitForSingleObject(', 'WaitReturn = SomethingElse('), ('XAPILIB/places.tsv', '', '_SomethingElse@8\t0x173d93\tmerged\n')],
        (r'MATCH .* _GetOverlappedResult@16 .*1 to a place with several names, 1 by the list alone', r'^names +1 of these links lead to a place with several names'), '', 0),
    ('a kernel function put into a list with the place of another', 'DSOUND', [('dllimport) void __stdcall RtlLeaveCriticalSection(', 'dllimport) void __stdcall RtlEnterCriticalSection('), ('if (m_fLocked) RtlLeaveCriticalSection(', 'if (m_fLocked) RtlEnterCriticalSection('), ('DSOUND/places.tsv', '', '__imp__RtlEnterCriticalSection@4\t0x1fc76c\tdata\n')],
        (r'DIFFERENT .* \?PlayEx\S+ .*__imp__RtlEnterCriticalSection@4', r'FAULT .*__imp__RtlEnterCriticalSection@4 does not belong into a list'), '?PlayEx@CDirectSoundBuffer@DirectSound@@QAGJ_JK@Z'),
    ('a name of ours on the table of kernel functions', 'DSOUND', [('DSOUND/places.tsv', '', '_leave\t0x1fc76c\tdata\n')], r'FAULT .*at 0x1fc76c stands the program\'s table of kernel functions', ''),
    ('a second name, listed as `merged`, for a variable that the program writes to', 'LIBCMT', [('LIBCMT/places.tsv', '', '_atexit_end\t0xfb97d0\tmerged\n')], r'FAULT .*0x00fb97d0: _atexit_end is `merged`, but the program can write to this place', ''),
    ('a place in the program listed as a number', 'XAPILIB', [('XAPILIB/places.tsv', '_XapiProcessHeap\t0xfb9354\tdata', '_XapiProcessHeap\t0xfb9354\tnumber')], r'FAULT .*0xfb9354 is a place in the program and no number', ''),
    ('a variable at a place outside the program', 'XMV', [('XMV/planted.c', None, 'int far_out = 5;\n'), ('XMV/places.tsv', '', '_far_out\t0x5000000\tdata\n')], r'FAULT .*the program has nothing at 0x5000000', '_far_out'),
    # what is right must pass: a judge that says no to everything would find all errors too
    ('RIGHT: a call inside an assembly file, to the function that the program calls', 'LIBCMT', pair('_exphyp_inv', *INVERSE) + [('LIBCMT/places.tsv', '', '__exphyp_inv\t0x17ca8f\tfunction\n')], (r'MATCH .* __exphyp_plus +18 bytes, 0 links and 1 that the assembler filled in', r'MATCH .* __exphyp_inv ', r'^links .* functions lead into each other at 1 more place, '), '', 0),
    ('RIGHT: a copy of an inline function of the game', 'LIBCMT', inline('int __cdecl sgPolyPoolNPolygons(int *pool)', 'return *pool;', 'sgPolyPoolNPolygons(p)'), (r'FROM GAME +0x0014e700 +_sgPolyPoolNPolygons +7 bytes, 0 links: equal to the game\'s', r'^LIBCMT +\d+ of 263 .* 0 different'), '_sgPolyPoolNPolygons', 0),
    ('RIGHT: a helper that the compiler makes by itself for an array of objects', 'D3DX8', [('D3DX8/planted.cpp', None, 'struct part { int a, b; part(); };\nvoid use(part *);\nvoid many() { part row[9]; use(row); }\n')], r'FROM GAME +0x000162f0 +\?\?_H\S+ +34 bytes, not equal to those of the program there \(48 by the game\'s list\)\. No source writes this function', '', 0),
    ('RIGHT: a __finally part that fills a register again before the place that the function calls', 'LIBCMT', FCLOSE, (r'MATCH .* _fclose .*with what functions.tsv has at 0x17eb2c as one more', r'^LIBCMT +12 of 263 '), '', 0),
    ('RIGHT: lines in borders.tsv for a __finally part, which the judge sees without them', 'LIBCMT', FCLOSE + [('LIBCMT/borders.tsv', None, '0x17eae3\t81\tfunction\tplanted\n0x17eb2c\t0\tfunction\tplanted\n')], (r'MATCH .* _fclose +81 bytes, 6 links, ', r'^LIBCMT +11 of 262 ', r'^listed +12 of 263 ', r'^borders .* 2 lines change nothing'), '', 0),
    ('RIGHT: a jump that must stand as numbers, with its line in as-numbers.tsv', 'XAPILIB', FAR + [('XAPILIB/as-numbers.tsv', None, '0x17823d\t7\tplanted\n')], (r'MATCH .* far_jump .*7 of them written as numbers', r'^numbers +7 bytes at 1 place .*0x17823d \(7, XAPILIB\)'), '', 0),
    ('RIGHT: a function in assembly with instructions of which ml.exe lists more bytes than there are', 'XMV', points(*POINTS), r'MATCH .* _two_rows ', '', 0),
    ('RIGHT: a function in assembly under .686, for which ml.exe has no clocks', 'LIBCMT', rand_asm(CALL + WORDS_OF_RAND), r'MATCH .* _rand +34 bytes, 1 link', '', 0),
    ('RIGHT: a function that one macro makes, under .686p', 'LIBCMT', rand_asm('        all\n', 'all     macro\n' + CALL + WORDS_OF_RAND + '        endm\n', '.686p'), r'MATCH .* _rand +34 bytes, 1 link', '', 0),
    ('RIGHT: a file of one line, taken in for each instruction', 'LIBCMT', rand_asm(CALL + ''.join(f'todo    textequ <{l.strip()}>\n        include step.inc\n' for l in WORDS_OF_RAND.splitlines()), cpu='.586') + [('LIBCMT/step.inc', None, '        todo\n')], r'MATCH .* _rand +34 bytes, 1 link', '', 0),
    ('RIGHT: data that ml.exe does not list, behind the definition of a macro', 'LIBCMT', rand_asm(CALL + WORDS_OF_RAND, 'nothing macro what\n        ; one\n        ; two\n        endm\n_DATA   segment dword public use32 \'DATA\'\nunlisted dq 2 dup (1.0)\n_DATA   ends\n'), r'MATCH .* _rand +34 bytes, 1 link', '', 0),
    ('RIGHT: a mark between two functions, with its line in as-numbers.tsv', 'LIBCMT', EPILOG + HANDLER('VC20XC00'), (r'MATCH .* __SEH_epilog +17 bytes, 0 links ', r'^numbers +8 bytes at 1 place .*0x179280 \(8, LIBCMT\)'), '', 0),
    ('RIGHT: a function beside one that is written as numbers', 'LIBCMT', [('LIBCMT/wcslen.c', '', '__declspec(naked) void nobody(void)\n{\n    __asm {\n        _emit 0x90\n        ret\n    }\n}\n')], (r'MATCH .* _wcslen ', r'NO PLACE .* _nobody '), '', 0),
    ('RIGHT: a function that only the compiler needs', 'XMV', [('XMV/planted.c', None, '/* STAND-IN: not in the program; planted */\n' + HELPER), ('XMV/places.tsv', '', '_helper\t0\tstand-in\n')], (r'STAND-IN .* _helper ', r'^XMV +5 of 73 .* 0 without a place, ', r'^stand-in 1 function \(\d+ bytes\) .*_helper \[XMV/planted.c\]'), '_helper', 0),
    ('RIGHT: a function of a public source that the linker left out', 'D3DX8', [('D3DX8/pngget.c', None, SIGNATURE), ('D3DX8/places.tsv', '', '_png_get_signature\t0\tleft-out\n')], (r'LEFT OUT .* _png_get_signature ', r'^D3DX8 +6 of 417 .* 0 without a place, ', r'^left out 1 function \(\d+ bytes\) .*D3DX8/pngget.c 1'), '_png_get_signature', 0),
    ('RIGHT: a wrong value that matched.txt lets wait', 'XMV', [WRONG_VALUE, ('matched.txt', '', 'given-up 0x001f6398 data XMV _g_TicksPerMillisecond\n')], (r'DIFFERENT .* _g_TicksPerMillisecond ', r'^given up 1 variable'), '_g_TicksPerMillisecond', 0),
    ('RIGHT: a variable of zeros to which only the game\'s code leads', 'XPP', [('XPP/planted.c', None, 'int XDEVICE_TYPE_GAMEPAD_TABLE[3];\n'), ('XPP/places.tsv', '', '_XDEVICE_TYPE_GAMEPAD_TABLE\t0x1f63e8\tdata\n')], (r'MATCH .* _XDEVICE_TYPE_GAMEPAD_TABLE .*the game\'s proved list has it there', r'^XPP .* 1 variables'), '', 0),
    ('RIGHT: a variable of zeros to which only a function of another library leads', '', [HEAP], (r'MATCH .* _XapiProcessHeap .*LIBCMT/planted.c', r'^LIBCMT .* 1 variables'), '', 0),
    ('RIGHT: a variable of zeros to which only a table of ours leads', 'XPP', report(), (r'MATCH .* _remote_report ', r'MATCH .* _default_remote .*our table at 0x1f645c leads there', r'^XPP .* 2 variables'), '', 0),
    ('RIGHT: a variable of zeros in a table of nothing but addresses, to which a function leads', 'XMV', piece(0x1d6208, 6, 0x1d5fae, 2234, 'mov eax, dword ptr [edi + _extra_bits]', library='XMV') + EXTRA_BITS, (r'MATCH .* _piece +6 bytes, 1 link', r'MATCH .* _no_bits .*our table at 0x1f6230 leads there'), '', 0),
    ('RIGHT: a table whose zeros at the end stand in memory only', 'DSOUND', state(STATE + ', 0, 0, 0, 0, 0'), (r'MATCH .* _ep_state +96 bytes', r'^DSOUND .* 1 variables'), '', 0),
    ('RIGHT: the address of a function by its name, in front of 0abcdef00h', 'D3D8', debug_block('offset _debug_get'), r'MATCH .* _piece +14 bytes, 1 link', '', 0),
    ('RIGHT: an order to the graphics chip that is the address of a function too', 'D3D8', piece(0x189bec, 7, 0x189bc0, 227, 'mov dword ptr [eax + 10h], 180190h'), r'MATCH .* _piece +7 bytes, 0 links', '', 0),
    ('RIGHT: the entries of a linker\'s list, each from a file of its own', 'LIBCMT', entries('.CRT$XIC', '.CRT$XIC', '.CRT$XIC'), (r'MATCH .* _first +4 bytes', r'MATCH .* _second +4 bytes', r'MATCH .* _third +4 bytes', r'^LIBCMT .* 3 variables'), '', 0),
    ('RIGHT: a line in borders.tsv for an entry of a linker\'s list, which the judge sees without it', 'LIBCMT', entries('.CRT$XIC', '.CRT$XIC', '.CRT$XIC') + [('LIBCMT/borders.tsv', None, '0x20fed4\t4\tdata\tplanted\n')], (r'MATCH .* _first +4 bytes of data  \[', r'^borders .* 1 lines change nothing'), '', 0),
    ('RIGHT: a function with a second entrance that functions.tsv counts as a function', 'XAPILIB', new('two_in_one', '0x1722b0\tfunction', *FIRST, 'public second', 'second::', *SECOND) + [('XAPILIB/places.tsv', '', '_second\t0x1722c1\tlabel\n')], (r'MATCH .* _two_in_one .*with what functions.tsv has at 0x1722c1', r'^XAPILIB +8 of 145 '), '', 0),
    ('RIGHT: two equal functions of which the linker kept one', 'XAPILIB', new('first_only', '0x1722b0\tfunction', *FIRST) + new('twin', '0x1722b0\tmerged', *FIRST), (r'MATCH .* _first_only ', r'MATCH .* _twin .*kept one for two', r'^XAPILIB +7 of 145 '), '', 0),
    ('RIGHT: a function that functions.tsv should have as two', 'XAPILIB', new('front', '0x1722b0\tfunction', *FIRST[:4]) + [('XAPILIB/planted.c', None, 'int __stdcall tail_piece(int x)\n{\n    return 1;\n}\n'), ('XAPILIB/places.tsv', '', '_tail_piece@4\t0x1722bb\tfunction\n'), ('XAPILIB/borders.tsv', None, '0x1722b0\t11\tfunction\tplanted\n0x1722bb\t6\tfunction\tplanted\n')], (r'MATCH .* _tail_piece@4 .*its end by borders.tsv alone', r'^XAPILIB +8 of 146 functions match, 275 of 24,526 bytes'), '', 0),
    ('RIGHT: two functions that functions.tsv should have as one', 'XAPILIB', new('whole', '0x1722b0\tfunction', *FIRST, *SECOND) + [('XAPILIB/borders.tsv', None, '0x1722b0\t37\tfunction\tplanted\n0x1722c1\t0\tfunction\tplanted\n')], (r'MATCH .* _whole .*its end by borders.tsv alone', r'^XAPILIB +7 of 144 functions match, 295 of 24,526 bytes'), '', 0),
    ('RIGHT: a constant whose end nothing shows, with a line in borders.tsv', 'LIBCMT', [('LIBCMT/planted.asm', None, ADD_ONE), ('LIBCMT/places.tsv', '', '_add_one\t0x17b580\tfunction\n'), ('LIBCMT/borders.tsv', None, '0x20f454\t8\tdata\tplanted\n')], r'MATCH .* _add_one ', '', 0),
    ('RIGHT: a file that changes its settings on the way is named', 'LIBCMT', [('LIBCMT/wcslen.c', 'unsigned int __cdecl wcslen(', '#pragma optimize("s", on)\nunsigned int __cdecl wcslen(')], (r'^settings 1 change them on the way, by #pragma optimize: LIBCMT/wcslen.c \("s", on\)', r'MATCH .* _wcslen '), '', 0),
    ('RIGHT: a second name for a constant table', 'D3D8', [('D3D8/planted.c', None, 'const unsigned long pitches[26] = {\n    0x200, 0x300, 0x400, 0x500, 0x600, 0x700, 0x800, 0xa00, 0xc00, 0xe00, 0x1000, 0x1400, 0x1800,\n    0x1c00, 0x2000, 0x2800, 0x3000, 0x3800, 0x4000, 0x5000, 0x6000, 0x7000, 0x8000, 0xa000, 0xc000, 0xe000\n};\n'), ('D3D8/places.tsv', '', '_pitches\t0x18da40\tmerged\n')], (r'MATCH .* _pitches +104 bytes', r'^D3D8 .* 1 variables'), '', 0),
    # files
    ('files that nothing looks at', '', [('XMV/broken.C', None, 'x\n'), ('XMV/broken.cc', None, 'x\n'), ('XNET/broken.c', None, 'x\n')], (r'FAULT .*XMV/broken\.C: nothing looked at it', r'FAULT .*XMV/broken\.cc: nothing', r'FAULT .*XNET: is no library'), ''),
    ('a source whose name begins with a dot', '', [('XMV/.broken.c', None, 'x\n')], r'FAULT .*XMV/\.broken\.c: nothing looked at it, because \.broken\.c begins with a dot', ''),
    ('a call of a function that nobody declared', 'XMV', [('XMV/planted.c', None, 'int planted_caller(void) { return nothing_said(3) + 1; }\n')], r'WARNING .*XMV/planted.c: planted.c\(1\) : warning C4013: \'nothing_said\' undefined', '', 0),
    ('a settings line in second place', 'XMV', [('/* Reads the film\'s data', '/* */\n// flags: /O2\n/* Reads the film\'s data')], r'FAULT .*XMV/bits.c line 2: settings count only in the first line', ''),
    ('a settings line behind a byte order mark is used', 'XMV', [('/* Reads the film\'s data', '\ufeff// flags: /O2\n/* Reads the film\'s data')], r'EQUAL BUT .* @ReadOneBit@4 .*line of 16 bytes', '@ReadOneBit@4'),
    ('matched.txt taken away and a function broken', 'LIBCMT', [('matched.txt', '', None), ('else if (ret > 0)', 'else if (ret >= 0)')], (r'DIFFERENT .* _wcscmp ', r'LOST .*matched.txt is not there'), '_wcscmp'),
    ('a file that does not compile', 'XPP', [('return ERROR_INVALID_PARAMETER;', 'return ERROR_INVALID_PARAMETER')], r'BUILD FAILED XPP/xid\.c: .*error', '_XInputSetState@8'),
    ('a file taken away', 'XPP', [('XPP/xid.c', '', None)], r'LOST .*_XInputSetState@8 ', '_XInputSetState@8'),
    ('a function renamed in the source', 'XMV', [('int __stdcall IsFlat(', 'int __stdcall IsSmooth(')], r'NO PLACE .* _IsSmooth@36 ', '_IsFlat@36'),
]

def plant(tree, library, changes):                     # -> '' or why it could not be planted
    for c in changes:
        if len(c) == 3:
            f = tree / c[0]; old, new = c[1:]
            if new is None: f.unlink(); continue
            if old is None:
                if f.exists(): return f'{c[0]} is there already'
                f.parent.mkdir(exist_ok=True); f.write_text(new); continue
            if old == '': f.write_text((f.read_text() if f.exists() else '') + new); continue
            if not f.exists() or f.read_text().count(old) != 1: return f'{c[0]} does not have the text {old!r} once'
        else:
            old, new = c; hits = [q for q in sorted((tree / library).rglob('*')) if q.suffix in ('.c', '.cpp', '.asm', '.h') and old in q.read_text(errors='replace')]
            if len(hits) != 1 or hits[0].read_text().count(old) != 1: return f'{len(hits)} files of {library} have the text {old!r}, one must have it once'
            f = hits[0]
        f.write_text(f.read_text().replace(old, new))
    return ''
def judge(tree, *arguments): return subprocess.run([sys.executable, '-I', str(JUDGE), '--tree', str(tree.relative_to(ROOT)), *arguments], cwd=ROOT, capture_output=True, text=True)
def copy(name): tree = WORK / name; shutil.copytree(SAMPLE, tree, ignore=shutil.ignore_patterns('.*')); return tree
def one(numbered):
    i, (what, library, changes, expected, name, *status) = numbered; want = status[0] if status else 1; tree = copy(f'{i:02}'); why = plant(tree, library, changes)
    if why: return False, f'NOT PLANTED {what}: {why}. The sample has changed, this list must follow'
    lst = tree / 'matched.txt'; read = lambda: lst.read_text() if lst.exists() else ''; expected = [expected] if isinstance(expected, str) else expected
    r = judge(tree, *[library] * bool(library)); lines = r.stdout.splitlines(); hits = [next((l for l in lines if re.search(e, l)), None) for e in expected]; still = name and any(re.match(rf'MATCH\s+\S+\s+{re.escape(name)}\s', l) for l in lines)
    before = read(); a = judge(tree, '--accept'); after = read(); kept = a.returncode == want and (after == before if want else not name or f' {name} ' not in after); shutil.rmtree(tree, ignore_errors=True)
    faults = [f'no line has {e!r}' for e, h in zip(expected, hits) if h is None] + ['the function is still a MATCH'] * bool(still) + [f'exit status {r.returncode}, not {want}'] * (r.returncode != want) + ['--accept wrote the list all the same'] * (not kept)
    return (True, f'found       {what}: {" ".join(hits[0].split())[:190]}') if not faults else (False, f'NOT FOUND   {what} ({library}): {"; ".join(faults)}' + (r.stderr and f' [{r.stderr.strip()[-200:]}]'))
def wrong_program():                                   # another program in the owner's place: one byte changed. The judge is copied too, so that it finds that program and not the real one
    top = WORK / 'program'; (top / 'libs/tools').mkdir(parents=True); (top / 'original/xbox-us').mkdir(parents=True); what = 'one byte of the program changed'
    for q in ('toolchain', 'tools', 'work', 'libs/tools/addresses.tsv'): os.symlink(ROOT / q, top / q)
    shutil.copytree(SAMPLE, top / 'libs/xbox', ignore=shutil.ignore_patterns('.*'))
    shutil.copy(ROOT / 'libs/xbox/functions.tsv', top / 'libs/xbox/functions.tsv'); shutil.copy(JUDGE, top / 'libs/tools/judge.py'); b = bytearray((ROOT / 'original/xbox-us/default.xbe').read_bytes()); b[0x200000] ^= 1; (top / 'original/xbox-us/default.xbe').write_bytes(b)
    r = subprocess.run([sys.executable, '-I', str(top / 'libs/tools/judge.py')], capture_output=True, text=True); ok = r.returncode == 2 and 'not the program' in r.stderr
    return ok, f'found       {what}: {r.stderr.strip()[-150:]}' if ok else f'NOT FOUND   {what}: exit status {r.returncode}'
def shorter_list():                                    # the list of the functions, against which everything is counted, with one line less: no total may come out of that
    tree = copy('list'); what = 'a line taken out of the list of the functions'; L = (ROOT / 'libs/xbox/functions.tsv').read_text().splitlines(True); (tree / 'functions.tsv').write_text(''.join(L[:-1])); r = judge(tree); ok = r.returncode == 2 and 'not the list of the library functions' in r.stderr and 'total' not in r.stdout
    (tree / 'functions.tsv').write_text(''.join(L)); q = judge(tree); ok = ok and q.returncode == 0
    return ok, f'found       {what}: {r.stderr.strip()[-250:]}' if ok else f'NOT FOUND   {what}: exit status {r.returncode}, and {q.returncode} with the whole list'
def shown():                                           # -d must say that a file does not compile
    tree = copy('shown'); (tree / 'XMV/planted.c').write_text('this is not C\n'); r = judge(tree, '-d', '_wcslen'); ok = r.returncode == 1 and 'BUILD FAILED XMV/planted.c' in r.stdout and 'MATCH  _wcslen' in r.stdout; what = 'a file that does not compile, while -d shows another function'
    return ok, f'found       {what}: exit status 1 and the line BUILD FAILED' if ok else f'NOT FOUND   {what}: exit status {r.returncode}'
def beside():
    """-d marks what is different and nothing else: with a statement more in front, the two right constants of _png_set_gamma stand at other places in the function, and only a changed one is marked. And `| head` is no error"""
    what = '-d shows right constants as right and a wrong one as wrong, and may be cut off by `| head`'; bad = []; more = ('    if (fabs(scrn_gamma', '    png_ptr->transformations |= 1;\n    if (fabs(scrn_gamma')
    for name, changes, marks in (('constants', [more], ' '), ('constant', [more, ('#define PNG_GAMMA_THRESHOLD 0.05', '#define PNG_GAMMA_THRESHOLD 0.06')], '|')):
        tree = copy(name); why = plant(tree, 'D3DX8', changes); r = judge(tree, 'D3DX8', '-d', '_png_set_gamma'); L = [l for l in r.stdout.splitlines() if '__real@' in l]
        if why or not r.stdout.startswith('DIFFERENT') or len(L) != 2 or sorted(l[0] for l in L) != sorted([' ', marks]): bad.append(f'{name}: {why or [l[:60] for l in L]}')
    r = subprocess.run(f'"{sys.executable}" -I "{JUDGE}" --tree "{tree.relative_to(ROOT)}" -d _wcslen | head -1', shell=True, cwd=ROOT, capture_output=True, text=True)
    if r.stderr or not r.stdout.startswith('MATCH'): bad.append(f'| head: {r.stderr.strip()[-100:]}')
    return not bad, f'NOT SO      {what}: {"; ".join(bad)}' if bad else f'right       {what}'
def given_up():
    """A wrong table stops --accept. With --give-up it is written down, the next run ends with 0, and when the table is right again, the next --accept takes the line out"""
    tree = copy('given'); what = 'a wrong value given up on purpose, and mended later'; plant(tree, 'XMV', [WRONG_VALUE]); lst = tree / 'matched.txt'; before = lst.read_text(); bad = []; place = '0x001f6398'
    if judge(tree, '--accept').returncode != 1 or lst.read_text() != before: bad.append('--accept alone takes it')
    if judge(tree, '--accept', '--give-up', place).returncode or f'given-up {place} data XMV _g_TicksPerMillisecond' not in lst.read_text(): bad.append('--give-up does not write it down')
    if judge(tree).returncode or judge(tree, 'XMV').returncode: bad.append('the next run does not end with 0')
    plant(tree, 'XMV', [WRONG_VALUE[::-1]])
    if judge(tree, '--accept').returncode or 'given-up' in lst.read_text(): bad.append('the line stays when all is right again')
    return not bad, f'NOT SO      {what}: {"; ".join(bad)}' if bad else f'right       {what}: written into matched.txt, and gone from it at the end'
def elsewhere():
    """A variable of zeros to which only a function of another library leads: a run for its own library cannot see that and says so, but calls nothing lost. When that function breaks, a run over everything calls the variable lost too"""
    tree = copy('elsewhere'); what = 'a variable of zeros that only another library speaks for, in a run for one library'; plant(tree, '', [HEAP]); lst = tree / 'matched.txt'; bad = []
    new = judge(tree, 'LIBCMT').stdout                   # not accepted yet, so nothing speaks for it
    if not re.search(r'EQUAL BUT .* _XapiProcessHeap .*nothing that matches leads there in this run for some libraries only +\[', new): bad.append('a run for LIBCMT does not call it EQUAL BUT')
    if judge(tree, '--accept').returncode or ' data LIBCMT _XapiProcessHeap 4' not in lst.read_text(): bad.append('--accept does not write it down')
    r = judge(tree, 'LIBCMT')
    if r.returncode or 'LOST' in r.stdout or not re.search(r'EQUAL BUT .* _XapiProcessHeap .*in this run for some libraries only. matched.txt has it', r.stdout): bad.append(f'the run for LIBCMT after it: exit status {r.returncode}')
    plant(tree, 'XAPILIB', [('? NULL : hMem', '? hMem : NULL')]); r = judge(tree)
    if r.returncode != 1 or not re.search(r'LOST .* _XapiProcessHeap ', r.stdout) or not re.search(r'LOST .* _LocalFree@4 ', r.stdout): bad.append('with the function broken, a run over everything does not call it lost')
    return not bad, f'NOT SO      {what}: {"; ".join(bad)}' if bad else f'right       {what}: EQUAL BUT, not lost; lost in a run over everything when that function breaks'
def unproven():
    """The list of places that nothing has proved: as many lines as the judge counts, and what the judge says of them is so: where it says `zeros`, a source of ours has a variable of that very name there and the judge calls it
    MATCH; where it says `nothing`, no line MATCH has that name there. A run for one library writes a list of its own and leaves the other alone"""
    tree = copy('unproven'); plant(tree, '', [HEAP]); what = 'the list of the places that nothing has proved'; r = judge(tree); bad = []
    m = re.search(r'(\d+) places they lead to rest on the lists alone, (?:(\d+) because they are variables of zeros \([^)]*\))?(?: and )?(?:(\d+) because no matching source has that name there)?\. .*?(\d+) more places .*All of them: (\S+)', r.stdout)
    if not m: return False, f'NOT SO      {what}: the line `links` does not say why nothing proves them'
    f = ROOT / m[5]; rows = [l.split('\t') for l in f.read_text().splitlines() if l[:2] == '0x']; state = f.read_bytes(), f.stat().st_mtime_ns; right = {(l.split()[1], l.split()[2]) for l in r.stdout.splitlines() if l.startswith('MATCH ')}
    if len(rows) != int(m[1]) + int(m[4]) or not rows: bad.append(f'{len(rows)} lines, {m[1]} and {m[4]} counted')
    F = [q for q in rows if q[4] == 'function']; zeros = [q for q in F if q[7] == 'zeros']
    if (len(zeros), len(F) - len(zeros)) != (int(m[2] or 0), int(m[3] or 0)) or not zeros: bad.append(f'{len(zeros)} of zeros and {len(F) - len(zeros)} without a source in the list, {m[2]} and {m[3]} in the words')
    if [q for q in rows if ((q[0], q[1]) in right) != (q[7] == 'zeros')]: bad.append('what it says of a place is not so')
    r = judge(tree, 'XMV'); own = re.search(r'All of them: (\S+)', r.stdout)[1]
    if own == m[5] or not (ROOT / own).is_file() or (f.read_bytes(), f.stat().st_mtime_ns) != state: bad.append('a run for one library writes over the list of all')
    return not bad, f'NOT SO      {what}: {"; ".join(bad)}' if bad else f'right       {what}: {len(rows)} lines, as many as the judge counts, {len(zeros)} of them zeros of ours; a run for one library has a list of its own'
LIBRARIES = 'XAPILIB LIBCMT D3D8 D3DX8 XGRAPHC DSOUND XMV XPP'.split()
def side_by_side():
    """Several people work at once, each in one library: eight judges at the same time, three times over, say word for word what each says alone, and nothing in the folder changes. A broken line and a
    broken source in the library of another do not stop me; everything together does stop"""
    tree = copy('side'); what = 'eight judges at once, one for each library'; state = lambda: {str(q): q.read_bytes() for q in sorted(tree.rglob('*')) if q.is_file()}; before = state(); alone = {l: judge(tree, l) for l in LIBRARIES}
    with concurrent.futures.ThreadPoolExecutor(24) as pool: many = list(pool.map(lambda l: (l, judge(tree, l)), LIBRARIES * 3))
    bad = [l for l, r in many if (r.returncode, r.stdout, r.stderr) != (0, alone[l].stdout, '')]
    if state() != before: bad.append('a file of the folder has changed')
    with open(tree / 'LIBCMT/places.tsv', 'a') as f: f.write('half a line\n')
    (tree / 'LIBCMT/half.c').write_text('int half(\n'); r = judge(tree, 'XMV'); q = judge(tree, 'LIBCMT'); w = judge(tree)
    if r.returncode or 'NOTE       not in the libraries looked at: LIBCMT/places.tsv line' not in r.stdout: bad.append('the broken line of another library stops XMV')
    if q.returncode != 1 or w.returncode != 1 or 'FAULT' not in q.stdout: bad.append('the broken line does not stop its own library')
    return not bad, f'NOT SO      {what}: {", ".join(bad)}' if bad else f'right       {what}: the same words as alone, nothing in the folder written, and a broken line in the list of one is only a NOTE for the others'

def main():
    r = judge(copy('clean'))
    if r.returncode: print(r.stdout[-1500:] + r.stderr + '\nThe sample as it is does not end with 0, so planted errors would show nothing. First that must be mended'); return 1
    print('the sample as it is: ' + next(l for l in r.stdout.splitlines() if l.startswith('total')))
    chosen = [p for p in PLANTS if all(w.lower() in p[0].lower() for w in WORDS)]; todo = [wrong_program, shorter_list, shown, beside, given_up, elsewhere, unproven, side_by_side] * (not WORDS)
    with concurrent.futures.ThreadPoolExecutor(4) as pool: results = list(pool.map(one, enumerate(chosen))) + [f() for f in todo]
    for _, text in results: print(text)
    bad = sum(not ok for ok, _ in results); print(f'{len(results)} trials, one at a time: {len(results) - bad} as they must be, {bad} not'); return int(bool(bad or not results))
if __name__ == '__main__':
    WORK.mkdir(parents=True)
    try: status = main()
    finally: [shutil.rmtree(q, ignore_errors=True) for q in [WORK, *WORK.parent.glob(f'tree-*prove-{os.getpid()}-*')]]
    sys.exit(status)
