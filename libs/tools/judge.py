"""The judge of the library part: compiles libs/xbox/<LIBRARY>/ with the original compiler and compares every function, byte for byte and link for link, with the owner's program.
  python3 -I libs/tools/judge.py                 everything
  python3 -I libs/tools/judge.py XMV LIBCMT      these libraries only (the lists of the others are read all the same)
  ... -q             only the lines that are no MATCH        ... -v    also names the places that nothing has proved yet
  ... -d <name or address>    our instructions beside the program's (Xcode's llvm-objdump)
  ... --accept       writes libs/xbox/matched.txt from a clean run over everything. --give-up <address> takes one function out of it on purpose, or lets a table wait that is not equal yet
  ... --tree <folder>         a copy of libs/xbox in its place (libs/tools/prove_judge.py does that)
What it reads
  libs/xbox/<LIBRARY>/**/*.c *.cpp *.asm    the sources
  libs/xbox/<LIBRARY>/flags.txt             the compiler's settings for the library. A first line `// flags: ...` in a file (`; flags: ...` in assembly) takes their place for that file
  libs/xbox/<LIBRARY>/places.tsv            name (as in the object file), address, kind; a static name also needs its file, seen from the library's folder. Kinds:
      function   its bytes begin there                    data    a variable, a table, a text
      merged     a second name for a function or a constant table: two had the same bytes and the linker kept one. The first name stands there as `function` or `data`
      label      a point inside a function (a second entrance)       number   no place but a number that the linker puts in, as __except_list = 0
    Two more kinds are for what the program does not have; a 0 stands in place of the address:
      stand-in   a function that is in our source only so that the compiler does what the original did. At it must stand the comment STAND-IN: not in the program; why it is needed, what was tried without it
      left-out   a function (or variable) of a public source that the linker left out. The public source must have it in a file of the same name
    Names with __imp_ do not belong there: kernel.tsv and the program's own table give their places
  libs/xbox/<LIBRARY>/borders.tsv           address, bytes, `function` or `data`, reason.   function: where functions.tsv is wrong. The line gives the length of a function, or adds one; 0 bytes: no
                                            function begins there, which holds only while a matching function of ours covers the place. What it takes from one function must belong to another or be filler;
                                            else it is a FAULT, and the bytes stay in the count. The __finally and __except parts of a function need no line, the judge sees them.   data: the length of a table or a text of ours,
                                            where the judge cannot see that the program's ends there too
  libs/xbox/<LIBRARY>/as-numbers.tsv        address, bytes, reason: code that the source writes as numbers (_emit, db, dd ...) because the assembler has no other way, or a mark between two functions.
                                            Without a line a function with such numbers does not count
  libs/xbox/matched.txt                     what matched in the last accepted run
  libs/xbox/kernel.tsv                      number and name of the kernel's functions; the program's own table says where each number stands
  tools/xbox/places.tsv                     the game's names, proved by the game's judge
  libs/xbox/functions.tsv                   every library function: address, bytes, library. What everything is counted against, so another file than the one with the SHA-1 below is refused, like another
                                            program. A copy of libs/xbox may bring its own; the same sum is asked of it
  libs/tools/addresses.tsv                  where the program's instructions hold an address, and the places in its data that something leads to
Verdicts
  MATCH      all bytes equal, every link leads where the name stands (in assembly also every call and jump into another function of the file, which the assembler fills in without a link), and the function
             (or table) ends where the program's ends
  EQUAL BUT  all bytes equal, but something could not be checked. Does not count
  DIFFERENT  something is not equal
  NO PLACE   our function has no address in places.tsv, so nothing was compared
  STAND-IN, LEFT OUT   what places.tsv calls `stand-in` and `left-out`: not in the program, counted apart and never as matching
  INLINE     a copy of an inline function that the compiler wrote out though nothing calls it; the linker drops it
  FROM GAME  a copy of an inline function that stands in the game's part of the program and is equal to what stands there: the linker keeps one. Counted nowhere. If it is not equal: DIFFERENT and FAULT.
             (But for the helpers ??_H to ??_N that the compiler makes by itself for arrays of objects: those depend on the settings alone, and the line says that ours is another)
WARNING is what the compiler says to a source that it takes all the same, a function that nobody declared among it; it does not change the exit status.
Exit status: 0 every file compiled, nothing that matched before is lost, the lists do not contradict each other or the sources, no two functions claim the same bytes, no function has a wrong copy beside
a right one (under the same name, or under one that the lists call `merged`), and no variable or table is DIFFERENT (functions may still be: they are work to do; but a wrong table shows in no function). 1 one of these is not so: a line BUILD FAILED, LOST, FAULT or WRONG says which. A table that must wait
stands as `given-up` in matched.txt (--accept --give-up <address>). A run for some libraries only shows faults that lie in the lists of others as NOTE. 2 nothing could be judged: wrong use, wrong program,
something missing.
Each run also writes work/xbox/libs-build/unproven-places.tsv (a run for some libraries: unproven-places.<LIBRARY>.tsv), the places that rest on the lists alone."""
import sys, os, re, signal, struct, hashlib, pathlib, argparse, shutil, subprocess, difflib, bisect, collections, threading, atexit, concurrent.futures

ROOT = pathlib.Path(__file__).resolve().parents[2]
PROGRAM = ROOT / 'original/xbox-us/default.xbe'
SHA1 = 'b1de953b8a85c99a60442ab9c3e0a5e60c8823f9'      # the American disc's program
WIBO, CL, ML = ROOT / 'toolchain/wibo/wibo', ROOT / 'toolchain/msvc7.1/Bin/cl.exe', ROOT / 'toolchain/msvc7.1/Bin/ml.exe'
SCOPE, GAME, ADDRESSES = ROOT / 'libs/xbox/functions.tsv', ROOT / 'tools/xbox/places.tsv', ROOT / 'libs/tools/addresses.tsv'
SCOPE_SHA1 = 'a2037fb772ba4f1fe05abfb24df0711382b446ec'      # the list of the library functions
LIBRARIES = 'XAPILIB LIBCMT D3D8 D3DX8 XGRAPHC DSOUND XMV XPP'.split()
KINDS, ABSENT = 'function data merged label number'.split(), {'stand-in': 'STAND-IN', 'left-out': 'LEFT OUT'}       # ABSENT: kinds without an address, for what the program does not have
PUBLIC = 'toolchain/reference/open-libs/*', 'toolchain/downloads/msvc700/Vc7/crt/src', 'toolchain/downloads/msvc700/*/Vc7/crt/src'        # the public sources: a `left-out` function must stand in one of them. The set-up puts Vc7 straight into msvc700; unpacked by hand it may lie in a folder of its own there
OUT = ROOT / 'work/xbox/libs-build'                     # the object files, and the list of the places that nothing has proved
PARTS = {'_TEXT': '.text', '_DATA': '.data', '_BSS': '.bss', 'CONST': '.rdata'}      # what ml.exe makes of the usual names of segments
TOLD = ['/w14013']                                       # the compiler calls a function that nobody declared C4013; it says so only from its third level on, here always
SOURCES, BESIDE = ('.c', '.cpp', '.asm'), ('.h', '.hpp', '.inl', '.inc', '.tsv', '.txt', '.md')        # what is compiled, and what may lie beside it
DIR32, SECREL, REL32 = 0x06, 0x0b, 0x14                 # the kinds of link: an absolute address, a distance from the start of the thread variables, a distance from the next instruction
FILLER = b'\xcc'                                        # what the linker put between the functions of this program
# what the compiler puts in front of a __finally part, to fill the registers again that the function kept its values in: mov r, [ebp + n]; xor r, r; mov r, n; or r, -1
RELOAD = re.compile(rb'(?:\x8b[\x45\x4d\x55\x5d\x75\x7d].|\x8b[\x85\x8d\x95\x9d\xb5\xbd].{4}|\x8a[\x45\x4d\x55\x5d\x65\x6d\x75\x7d].|\x33[\xc0\xc9\xd2\xdb\xf6\xff]|[\xb8-\xbb\xbe\xbf].{4}|\x83[\xc8-\xcb\xce\xcf]\xff)+', re.S)
PREFIXES = b'\x26\x2e\x36\x3e\x64\x65\x66\x67\xf0\xf2\xf3'      # what may stand in front of an instruction
LISTED = r'\s*((?:(?:[0-9A-F]{2,}[|&:/]?|----|[RE*[])(?:  ?(?=R)| |$))*)(?: *(?:C ?)?(\d*|\*))\s*'         # what may stand in ml.exe's listing between the offset and the source: the bytes, one blank between them (two in front of some R), and behind them who made the line: the depth of the macro, * for ml.exe itself; C for an included file
DOUBTED = re.compile(r'(?:[0-9A-F]{2}[|&:/] *)*0F\b')         # the lines of ml.exe's listing whose bytes cannot be believed: MMX, SSE, SSE2, 3DNow! and all else that begins with 0F, behind any prefixes (Judge.typed says why)
FILLING = re.compile(rb'(?:\x8d\xa4\x24\0{4}|\x8d\x9b\0{4}|\x05\0{4}|\x8d\x64\x24\0|\x8d\x49\0|\x8b\xff|\x90)*')         # what ml.exe, 7.0 and 7.1, puts into the room of an `align` in code: 7, 6, 5, 4, 3, 2 bytes or 1 (tried for each room up to 31)
PLACE = re.compile(r' ([0-9A-F]{8}|[0-9A-F]{4})(?: |$)')         # how a line of ml.exe's listing begins that has a place
HEADS = re.compile(r'(?m)^\x0c?Microsoft \(R\) Macro Assembler .*\n(?:\S.*\s+Page \d+ - \d+\r?\n)?')          # the heads of its pages. They have the time in them
TABLES = re.compile(r'(?m)^\S.* Symbols \d+ - 1\r?$')        # the line behind which ml.exe's listing has its tables: macros, structures, segments, names
MIRROR = threading.Lock(), set()                        # what lies in the mirrors of this run already (mirror)
UNSEEN = 'it has bytes written as numbers, and the listing does not show which ones'
BARE = ' (or a macro made it under .686: there ml.exe does not say which lines of a macro are instructions, under .686p it does)'
NUMBERS = r'd[bwdfqt]|s?byte|s?word|s?dword|[fqot]word|tbyte|x?mmword|real(?:4|8|10)'        # the assembler's words for bytes that are written as numbers. Only for the words of a message (Judge.numbers): which bytes are numbers, ml.exe says itself (clocked)

def stop(why): print(why, file=sys.stderr); sys.exit(2)
def unpack(form, b, at): return struct.unpack_from('<' + form, b, at)
def table(path):                                       # the lines of a .tsv file: (line number, columns)
    for i, l in enumerate(path.read_text().splitlines() if path.exists() else [], 1):
        if l.strip() and not l.startswith('#'): yield i, [c.strip() for c in l.split('\t')]


class Program:
    """The owner's program: what stands at an address."""
    def __init__(s, path):
        b = s.b = path.read_bytes()
        if hashlib.sha1(b).hexdigest() != SHA1: stop(f'{path}: not the program this work is made from (SHA-1 {hashlib.sha1(b).hexdigest()}, it must be {SHA1})')
        base, count, first = unpack('I', b, 0x104)[0], *unpack('II', b, 0x11c); s.sections = []
        for i in range(count):
            flags, at, size, raw, rawsize, name = unpack('6I', b, first - base + 0x38 * i); name = b[name - base:b.index(b'\0', name - base)].decode('latin1')
            s.sections.append((at, size, raw, rawsize, name))
        s.kernel = {}; at = unpack('I', b, 0x158)[0] ^ 0x5b6d40b6                      # the table of kernel functions: one number for each slot
        while s.read(at, 4) != bytes(4): s.kernel[unpack('I', s.read(at, 4), 0)[0] & 0x7fffffff] = at; at += 4
    def section(s, a): return next((x for x in s.sections if x[0] <= a < x[0] + x[1]), None)
    def read(s, a, n):
        """n bytes at a, fewer if the section ends. Memory that has no bytes in the file reads as zeros: that is what the program finds there at its start"""
        x = s.section(a)
        if not x: return b''
        at, size, raw, rawsize, _ = x; n = min(n, at + size - a); return (s.b[raw + a - at:raw + max(a - at, min(a - at + n, rawsize))] + bytes(n))[:n]
    def in_file(s, a, n): x = s.section(a); return bool(x) and a + n <= x[0] + x[3]          # do these bytes stand in the file? What lies behind the file's part of a section is zeros in memory


class Section: __slots__ = 'number name data size flags links any align rule noted'.split()        # noted: {place: line}, the line numbers for a debugger (/Zd). any: the linker keeps any one of several copies (inline functions, constants). rule: (what it does with several copies: 0 not shared, 1 no second one may be, 2 any, 3 any of the same size, 4 any with the same bytes, 5 goes with another section, 6 the largest; the number of that other section)
class Symbol: __slots__ = 'name value section type storage weak is_section'.split()
class Object:
    """One object file of the compiler: its sections, names and links."""
    def __init__(s, b):
        if len(b) < 20 or unpack('H', b, 0)[0] != 0x14c: raise ValueError('the compiler gave no ordinary object file (/GL?)')
        count, first, symbols = unpack('H', b, 2)[0], *unpack('II', b, 8); texts = first + 18 * symbols; s.sections = [None]; s.symbols = []
        long = lambda raw: b[texts + unpack('I', raw, 4)[0]:].split(b'\0', 1)[0].decode('latin1') if raw[:4] == bytes(4) else raw.rstrip(b'\0').decode('latin1')
        for i in range(count):
            name, _, _, size, raw, links, lines, n, noted, flags = unpack('8s6I2HI', b, 20 + unpack('H', b, 16)[0] + 40 * i); x = Section(); name = name.rstrip(b'\0').decode('latin1')
            if name.startswith('/'): name = b[texts + int(name[1:]):].split(b'\0', 1)[0].decode('latin1')
            if flags & 0x01000000: raise ValueError('a section with more than 65,535 links')
            x.number, x.name, x.size, x.flags, x.any, x.align, x.rule = i + 1, name, size, flags, False, 1 << max((flags >> 20 & 15) - 1, 0), (0, 0)
            x.data = bytes(size) if flags & 0x80 or not raw else b[raw:raw + size]
            x.links = sorted(unpack('IIH', b, links + 10 * j) for j in range(n)); x.noted = {at: line for j in range(noted) for at, line in [unpack('IH', b, lines + 6 * j)] if line}; s.sections.append(x)
        i = 0
        while i < symbols:
            e = b[first + 18 * i:first + 18 * i + 18]; x = Symbol(); x.name = long(e[:8]); x.value, x.section, x.type, x.storage, extra = unpack('IhHBB', e, 8); aux = b[first + 18 * i + 18:first + 18 * i + 36]
            x.weak = unpack('I', aux, 0)[0] if x.storage == 105 and extra else None
            x.is_section = x.storage == 3 and x.section > 0 and x.value == 0 and extra > 0 and x.type == 0
            if x.is_section and s.sections[x.section].flags & 0x1000: s.sections[x.section].any = aux[14] != 1; s.sections[x.section].rule = aux[14], unpack('H', aux, 12)[0] if aux[14] == 5 else 0
            s.symbols += [x] + [None] * extra; i += 1 + extra
        s.bare = False; s.functions = {}; s.items = {}                  # bare: there are instructions without clocks in it, as under .686 (Judge.typed). section number -> [(start, end, names)], functions and data
        for x in s.sections[1:]:
            if x.flags & 0xa00 or x.name.startswith('.debug') or not x.size: continue        # notes for the linker, not program
            code = bool(x.flags & 0x20); at = collections.defaultdict(list)
            for y in s.symbols:
                if y and y.section == x.number and not y.is_section and y.storage in (2, 3) and (y.type == 0x20 if code else True): at[y.value].append(y)
            starts = sorted(at) + [x.size]; (s.functions if code else s.items)[x.number] = [(a, e, at[a]) for a, e in zip(starts, starts[1:])]
    def around(s, number, at):                           # the function or data item that holds this place of a section
        return next((f for f in s.functions.get(number, s.items.get(number, [])) if f[0] <= at < f[1]), None)
    def filled(s, number, a, e):                         # how many of the bytes a..e reach up to the last one that is not zero or belongs to a link. The zeros behind it can stand in memory only
        return max([len(s.sections[number].data[a:e].rstrip(b'\0'))] + [at + 4 - a for at, _, _ in s.sections[number].links if a <= at < e])
    def links(s, number, a, e): return [(at - a, s.symbols[k], kind) for at, k, kind in s.sections[number].links if a <= at < e]


def plain(name):                                       # the name in a C source: _f, _f@8 and @f@8 are f. C++ names stay as they are
    if name[:1] == '?': return name
    return name[1:].split('@')[0] if name[:1] in '_@' else name.split('@')[0]
def private(name):                                      # made by the compiler: a text, a number, a table for exceptions. Such names say nothing, so the contents are compared
    return name.startswith(('$', '??_C@', '__real@', '__xmm@')) or re.match(r'__(ehfuncinfo|unwindtable|tryblocktable|catchsym)\$', name) is not None


def signs(text): return collections.Counter(re.sub(r'(?<=\s)\d*C(?=\s)|[\s.]', '', text))          # every sign of a listing, counted, but for the C beside the lines of an included file. (The lines are cut and filled with dots in another way if there are clocks)
def clocked(plain, clocks):
    """Which lines of ml.exe's listing are instructions? ml.exe says it itself: with /Sc it puts the clocks that an instruction takes between the place and the bytes, five columns wide, beside every instruction that it knows, and beside nothing
    else, whatever word the source uses for its numbers. (Tried with 4,121 instructions and 47 ways to write data, 7.0 and 7.1.) So the listing is made twice, without and with /Sc, and compared line by line.
    Under .686 the listing has no column for the clocks, so the two lines are the same, and nobody can say. The two must also have the same text beside the bytes. But under .686p ml.exe reads its clocks out of memory that is none of its table, and now and then such a clock
    throws the lines into disorder; so other text counts only against a source that names the date or the time, the one thing that is not the same for both. -> for each line that begins with a place True (an instruction), False (none) or None (no clocks here);
    None for all of it where the two do not go together"""
    A, B = ([l for l in t.split('\n') if PLACE.match(l)] for t in (plain, clocks))
    if len(A) != len(B): return None
    out = []; bare = False; same = True
    for a, b in zip(A, B):
        n = PLACE.match(a).end(1); x = a[n + 2:].split('  ')[0].rstrip()          # x: the bytes, or the first of them. (Now and then ml.exe leaves out the tabs, and the source stands close behind)
        if a[32:].strip() and b[32:].strip(): bare = a == b
        out.append(None if bare else b[:n] == a[:n] and a[n:n + 2] == b[n + 5:n + 7] == '  ' and re.match(r'[0-9A-F]{2}', x) is not None and b[n] == ' ' and b[n + 1:n + 5].strip() != '' and (b[n + 7:] + '  ').startswith(x + ' ') and not (b[n + 2:] + '  ').startswith(x + ' '))
        same &= ' '.join(b.split()).endswith(' '.join(a[32:].split()))
    same &= signs(clocks) - signs(''.join(b[PLACE.match(b).end(1):][:5] for b, i in zip(B, out) if i)) == signs(plain)          # but for the clocks both have the same signs
    return out if same or not re.search(r'(?i)@(?:date|time)\b', plain) else None
def said(text):
    """What a listing says, whatever source text stands beside what: the places in their order; every sign of it, counted; the lines of the tables at the end (their headings stand there again on each page). (With /Sa nothing can be hidden from the listing: ml.exe does not obey .nolist and the
    like then, it shows what `if` leaves out, the value of each `=` and textequ and what each macro gives)"""
    end = TABLES.search(text); head = text[:end.start() if end else None]
    return [m[1] for l in head.split('\n') for m in [PLACE.match(l.rstrip('\r').expandtabs())] if m], signs(head), {' '.join(l.split()) for l in (text[end.end():] if end else '').split('\n') if not TABLES.match(l)}
def size(text):
    """How many bytes do these signs of ml.exe's listing stand for? `00000005 [ 00 ]` is what it shows of `5 dup (0)`. None: a bracket stays open"""
    stack = [(1, 0)]
    for times, end, byte in re.findall(r'\b([0-9A-F]{8}) \[|(\])|(\b[0-9A-F]{2,}\b|----)', text):
        if times: stack.append((int(times, 16), 0))
        elif not end: stack[-1] = stack[-1][0], stack[-1][1] + len(byte) // 2
        elif len(stack) == 1: return None
        else: k, n = stack.pop(); stack[-1] = stack[-1][0], stack[-1][1] + k * n
    return stack[0][1] if len(stack) == 1 else None
def asm_rows(listing):
    """The listing of ml.exe (/Fl /Sa), as assemble gives it, as far as it has bytes -> [[segment, offset, bytes (None: cannot be counted), are they written as numbers (None: ml.exe has no clocks here), their text, who made the line: '' it stands in a file, a number: a macro, *: ml.exe]]"""
    text, instruction, _ = listing; instruction = iter(instruction); inside = []; depth = 0; rows = []; later = None          # later: a line whose bytes did not fit beside it (`name dq 1.0`). They stand on the next one
    for l in text.split('\n'):
        first, later = later, None; head, source = l[:32], l[32:]; at = re.match(r' ([0-9A-F]{8}|[0-9A-F]{4})(?: (.*)|$)', head); number = PLACE.match(l) and {True: False, False: True}.get(next(instruction)); part = re.match(r'\s*\.(code|data\?|data|const|fardata\??)(?:\s+([\w$@?]+))?', source, re.I); begin = re.match(r'\s*([\w$@?]+)\s+segment\b', source, re.I)
        if part: inside = [part[2] or {'code': '_TEXT', 'const': 'CONST', 'data?': '_BSS'}.get(part[1].lower(), '_DATA')]; continue
        if begin: inside.append(begin[1]); continue
        if re.match(r'\s*(?:[\w$@?]+\s+)?(?:struct?|struc|union)\s*(?:[\w,; ].*)?$', source, re.I) and not (at and at[2] and at[2].strip()): depth += 1; continue
        if re.match(r'\s*(?:[\w$@?]+\s+)?ends\b', source, re.I):
            if depth: depth -= 1
            elif inside: inside.pop()
            continue
        if depth or not inside: continue
        if re.match(r'\s*(?:align|even|org)\b', source, re.I): continue
        if at and (at[2] or '')[:2].strip():             # the bytes begin in one of the first two columns. Further right stands only from which macro or included file a line comes (`1C`)
            told = re.fullmatch(LISTED, at[2])
            if not told: told = re.fullmatch(LISTED + r'(?=\s\s)\s+(\S.*)', at[2] + source); source = told[3] if told else ''         # now and then ml.exe leaves out the tabs, and the source stands close behind the bytes
            shown = told and told[1] or ''; rows.append([inside[-1], int(at[1], 16), shown, number, shown, told[2] if told else '?'])
        elif not source.strip() and re.match(r'\s{8,}[0-9A-F\]]', head):
            if first: rows.append([*first[:2], head, *first[2:]])
            elif rows: rows[-1][2] += ' ' + head
        elif at: later = [inside[-1], int(at[1], 16), number, '', head[at.end(1):].strip(' C')]
    for r in rows: r[2] = size(r[2])
    return rows
def mirror(out, trees):
    """Two copies of the folders `trees` for ml.exe to read, in the folder `out` as long as this run lasts: `crlf`, where each line ends with CR LF, and `lies`, with the lines as they are and blank lines behind the last one. (The lines of our
    sources end with LF alone. Then ml.exe prints two lines of a macro's definition as one, so that the bytes further down stand beside the text of later lines: `db 0fh, 31h` stood there as `mov ebx, ecx`. For the last lines it has no text left,
    and joins their line numbers; the blank lines are there for that.) In both everything lies as in the project, seen from the folder in which ml.exe starts: so no name, no folder and no word of the command tells a source which copy it is in"""
    room = out / f'mirror.{os.getpid()}'; busy, done = MIRROR
    with busy:
        if room not in done:
            for q in out.glob('mirror.*'):               # left behind by a run that was stopped
                try: os.kill(int(q.suffix[1:]), 0)
                except ProcessLookupError: shutil.rmtree(q, ignore_errors=True)
                except (ValueError, PermissionError): pass
            atexit.register(shutil.rmtree, room, ignore_errors=True); done.add(room)
            for d in ('crlf', 'lies'): (room / d).mkdir(parents=True); (room / d / 'toolchain').symlink_to(ROOT / 'toolchain')
        for q in (q for tree in trees if (room, tree) not in done for q in tree.rglob('*') if q.is_file() and out not in q.parents):
            b = q.read_bytes()
            for d, text in (('crlf', re.sub(rb'\r*\n', b'\r\n', b)), ('lies', b + b'\n' * (1 + b.count(b'\n')))): to = room / d / q.relative_to(ROOT); to.parent.mkdir(parents=True, exist_ok=True); to.write_bytes(text)
        done.update((room, tree) for tree in trees)
    return room
def assemble(ml, options, file, folders, trees, out, new):
    """Assembles a source -> (what ml.exe says, the object's bytes or None, the listing, '' or why there is none). The listing: (its text, which of its lines are instructions (clocked), {number of a section: the places where ml.exe notes a line number}).
    ml.exe runs four times, and each time it gets the same text under the same names, with the same settings and no environment, and starts in the same place (mirror). What differs is only what it writes beside the object:
      1. the listing. This object is the one that is judged and that the link takes
      2. /Sc: the clocks, which stand beside instructions only
      3. /Zd: the line numbers for a debugger. ml.exe notes one for each instruction, section by section, and none for a number; of the instructions that one macro call makes, only for the first. They say in which section an instruction really
         stands, and they are all there is under .686: ml.exe has no clocks for it (but for .686p)
      4. like 3, with the lines as they end in the file. A source can see how its lines end (an argument of a macro that ends with a comma does), so this run must say the same as the third
    If one of them does not say the same as the others, the source gives something else each time, and nobody knows what is instruction and what is number"""
    room = mirror(out, trees); rel = lambda q: os.path.relpath(q, ROOT); made = {}; words = ''
    for d in {file.parent, *folders}:                     # a folder that lies in none of the trees (the kit's source, where a trial has put it elsewhere than toolchain/): ml.exe must find it in the same place, so a link to it
        for place in ('crlf', 'lies'):
            to = room / place / rel(d)
            if rel(d).startswith('..') or not d.is_dir() or to.exists(): continue
            with MIRROR[0]:
                to.parent.mkdir(parents=True, exist_ok=True)
                if not to.exists(): to.symlink_to(d.resolve())
    for run, place, more in (('judged', 'crlf', ()), ('clocks', 'crlf', ('/Sc',)), ('lines', 'crlf', ('/Zd',)), ('lies', 'lies', ('/Zd',))):
        if run == 'lies' and ROOT / 'toolchain' in file.parents: made[run] = made['lines']; continue          # the kit's own source lies in the same place in both, and its lines end with CR LF
        lst, obj = (room / place / rel(new.with_suffix(e)) for e in ('.lst', '.obj')); lst.parent.mkdir(parents=True, exist_ok=True)
        r = subprocess.run([WIBO, ml, '/nologo', '/c', '/coff', *options, '/Sa', *more, f'/Fl{rel(new.with_suffix(".lst"))}', *[f'/I{rel(d)}' for d in folders], f'/Fo{rel(new)}', rel(file)], cwd=room / place, env={}, capture_output=True, text=True, errors='replace', timeout=300)
        words = words or (r.stdout + r.stderr).strip() or f'no object, exit status {r.returncode}'
        if r.returncode or not obj.exists() or not lst.exists():
            if run == 'judged': return words, None, None, ''
            return words, made['judged'][0], None, 'ml.exe does not take the source each time'
        made[run] = obj.read_bytes(), HEADS.sub('', lst.read_bytes().decode('latin1')); obj.unlink(); lst.unlink()
    objects = {k: Object(b) for k, (b, _) in made.items()}; b = made['judged'][0]; plain, clocks = (re.sub(r'\r(?!\n)', ' ', made[k][1]).replace('\r', '').expandtabs() for k in ('judged', 'clocks')); cut = lambda t: t[:end.start()] if (end := TABLES.search(t)) else t
    if any(re.search(r'(?m)^(?!\s*C?\s*$).*[^\r\n]$', cut(made[k][1])) for k in ('judged', 'clocks')): return words, b, None, 'the listing has lines that end with LF alone, and their text may be that of other lines'
    noted = {k: {x.number: x.noted for x in objects[k].sections[1:]} for k in ('lines', 'lies')}; which = clocked(cut(plain), cut(clocks))
    bare = lambda l: ' '.join(re.sub(r'^ ([0-9A-F]{8}|[0-9A-F]{4})(?: \1)?(?=   |$)', '', l).split()); L = iter([bare(l) for l in cut(made['lines'][1]).replace('\r', '').expandtabs().split('\n')])          # all lines of the first listing must stand in the third. (/Zd makes labels of its own beside `proc near`, so more lines may have a place there)
    if not all(bare(l) in L for l in cut(plain).split('\n')): which = None
    if not all(alike(objects['judged'], o) for o in objects.values()) or which is None: return words, b, None, 'the source gives something else each time that it is assembled'
    if said(made['lines'][1]) != said(made['lies'][1]) or noted['lines'] != noted['lies']: return words, b, None, 'the source gives something else when its lines end with CR LF than when they end as they do'
    return words, b, (cut(plain), which, noted['lines']), ''
def own_lines(lst):                                      # the listing that cl.exe writes, without the lines in which it shows the source: nothing that stands in a source may pass for a line of the compiler
    return '\n'.join(l for l in lst.read_bytes().decode('latin1').replace('\r\n', '\n').split('\n') if l[:1] != ';')
def alike(o, w):                                        # the same sections with the same bytes, links and names? The records for the debugger are left out, they hold the file's name
    form = lambda o: [(x.name, x.size, x.flags, bytes(x.data), [(at, o.symbols[k].name, kind) for at, k, kind in x.links]) for x in o.sections[1:] if not x.name.startswith('.debug')]; return form(o) == form(w)
def lengths(b, places):                                 # how many bytes has the instruction that begins at each of these places? By llvm-objdump, each in a room of its own, so that nothing in front of it can mislead -> {place: bytes}
    rooms = b''.join(bytes(b[p:p + 15]).ljust(32, b'\x90') for p in places); begin = [a for a, _ in instructions(rooms, 0)] + [len(rooms)]; return {p: begin[bisect.bisect_right(begin, 32 * i)] - 32 * i for i, p in enumerate(places)}
def jump(b, i):
    """Is the instruction at i a call or a jump whose distance stands in it? -> (where the distance stands, how long it is, where it leads) or None"""
    while i < len(b) and b[i] in PREFIXES: i += 1
    c = b[i:i + 2].ljust(2, b'\0'); at, n = (i + 1, 1) if c[0] in (0xeb, 0xe0, 0xe1, 0xe2, 0xe3) or 0x70 <= c[0] < 0x80 else (i + 1, 4) if c[0] in (0xe8, 0xe9) else (i + 2, 4) if c[0] == 0x0f and 0x80 <= c[1] < 0x90 else (0, 0)
    return (at, n, at + n + int.from_bytes(b[at:at + n], 'little', signed=True)) if n and at + n <= len(b) else None
def goes_on(b, i):                                      # does the program go on behind the instruction at i? Not behind a return, a jump, int 3 and hlt
    while i < len(b) and b[i] in PREFIXES: i += 1
    c = b[i:i + 2].ljust(2, b'\0'); return c[0] not in (0xc2, 0xc3, 0xca, 0xcb, 0xcf, 0xe9, 0xea, 0xeb, 0xcc, 0xf4) and not (c[0] == 0xff and c[1] >> 3 & 7 in (4, 5))


class Places:
    """What stands where, by name."""
    def __init__(s, tree, program, functions, fault):
        s.program = program; slots = program.kernel.values(); s.names = {}; s.game = {}; s.game_size = {}; s.rows = collections.defaultdict(list); s.borders = {}; s.kernel = {}; s.typed = {}; s.marks = set(); s.absent = {}
        for _, q in table(tree / 'kernel.tsv'): s.kernel[q[1]] = int(q[0])
        for _, q in table(GAME):
            if len(q) == 6 and (q[0] in ('function', 'inline') or q[0] == 'name' and q[3] == '-') and '::' not in q[4]: s.game.setdefault(q[4], (int(q[1], 16), 'function' if q[0] != 'name' or int(q[1], 16) in functions else 'data')); q[2].isdigit() and s.game_size.setdefault(int(q[1], 16), int(q[2]))
        for folder in sorted(p for p in tree.iterdir() if p.is_dir()):
            for i, q in table(folder / 'places.tsv'):
                where = f'{folder.name}/places.tsv line {i}'
                try: name, kind = q[0], q[2]; a = None if kind in ABSENT else int(q[1], 16); scope = f'{folder.name}/{q[3]}' if len(q) > 3 and q[3] else ''; assert (kind in KINDS or kind in ABSENT and int(q[1], 16) == 0) and name
                except (IndexError, ValueError, AssertionError): fault(f'{where}: must be name, address, kind ({", ".join(KINDS)}) and perhaps a file, with tabs between them. For {" and ".join(ABSENT)} a 0 stands in place of the address', folder.name); continue
                if name.startswith('__imp_'): fault(f'{where}: {name} does not belong into a list. Its number stands in kernel.tsv, its place in the program\'s own table', folder.name); continue
                if scope and not (folder / q[3]).is_file(): fault(f'{where}: there is no file {scope}', folder.name)
                old = s.names.get((name, scope)); spot = lambda x: 'in no place' if x is None else f'at {x:#010x}'
                if old and old[:2] != (a, kind): fault(f'{where}: {name} is {kind} {spot(a)} here, but {old[1]} {spot(old[0])} in {old[2]}', folder.name, old[2].split('/')[0])
                if a is None:                             # not in the program
                    if plain(name) in s.game: fault(f'{where}: {name} is `{kind}` here, but the game\'s proved list has {plain(name)} at {s.game[plain(name)][0]:#010x}', folder.name)
                    s.names.setdefault((name, scope), (None, kind, where)); s.absent[(name, scope)] = kind, where; continue
                if (kind == 'number') == bool(program.section(a)): fault(f'{where}: ' + (f'{a:#x} is a place in the program and no number' if kind == 'number' else f'the program has nothing at {a:#x}'), folder.name)
                if a in slots: fault(f'{where}: at {a:#x} stands the program\'s table of kernel functions, whose names begin with __imp_', folder.name)
                if not scope and s.game.get(plain(name), (a,))[0] != a: fault(f'{where}: {name} is at {a:#010x} here, but the game\'s proved list has {plain(name)} at {s.game[plain(name)][0]:#010x}', folder.name)
                s.names.setdefault((name, scope), (a, kind, where)); s.rows[a].append((name, scope, kind, where))
            for i, q in table(folder / 'borders.tsv'):
                try: at, n, kind = int(q[0], 16), int(q[1], 0), q[2]; assert kind in ('function', 'data') and q[3]; s.borders[at] = n, kind, folder.name
                except (IndexError, ValueError, AssertionError): fault(f'{folder.name}/borders.tsv line {i}: must be address, bytes, `function` or `data`, and the reason, with tabs between them', folder.name)
            for i, q in table(folder / 'as-numbers.tsv'):
                where = f'{folder.name}/as-numbers.tsv line {i}'
                try: at, n = int(q[0], 16), int(q[1], 0); assert n > 0 and q[2]
                except (IndexError, ValueError, AssertionError): fault(f'{where}: must be address, bytes and the reason, with tabs between them', folder.name); continue
                if at in s.typed: fault(f'{where}: {at:#x} stands in {s.typed[at][2]} already', folder.name)
                if not program.in_file(at, n): fault(f'{where}: the program has no {n} bytes at {at:#x}', folder.name)
                s.typed[at] = n, folder.name, where; s.marks |= {*range(at, at + n)}
        for a, rows in sorted(s.rows.items()):
            name = lambda *kinds: sorted({(n, f) for n, f, k, _ in rows if k in kinds}); texts = lambda L: ', '.join(n for n, _ in L); who = {w.split('/')[0] for _, _, _, w in rows}; f, d, m, l = name('function'), name('data'), name('merged'), name('label')
            if len(f) > 1: fault(f'{a:#010x}: more than one function stands here in the lists: {texts(f)}. (If the linker made one of them out of two equal ones, the second is `merged`)', *who)
            if len(d) > 1: fault(f'{a:#010x}: more than one variable stands here in the lists: {texts(d)}. One place has one name. (If the linker made one constant table out of two equal ones, the second is `merged`)', *who)
            if m and not f + d: fault(f'{a:#010x}: {texts(m)} is `merged`, but no `function` and no `data` stands there', *who)
            if m and d and program.section(a) and program.section(a)[4] == '.data': fault(f'{a:#010x}: {texts(m)} is `merged`, but the program can write to this place, and the linker joins only constants', *who)
            if l and f: fault(f'{a:#010x}: {texts(l)} is `label`, but the function {texts(f)} begins there', *who)
    def find(s, name, file=None):
        """-> (address, kind, how it is known) or None. file: the name belongs to this file alone (static)"""
        r = s.names.get((name, file or ''))
        if file or r: return (r[0], r[1], 'list') if r and r[0] is not None else None
        if name.startswith('__imp_'):
            number = s.kernel.get(plain(name[6:])); return (s.program.kernel[number], 'data', 'kernel') if number in s.program.kernel else None
        return (*s.game[plain(name)], 'game') if plain(name) in s.game else None


Verdict = collections.namedtuple('Verdict', 'word address name file text size', defaults=(0,))        # word: MATCH, EQUAL BUT, DIFFERENT, NO PLACE, INLINE, FROM GAME
class Judge:
    def __init__(s, tree):
        s.tree = tree; s.out = OUT / ('' if tree == ROOT / 'libs/xbox' else 'tree-' + re.sub(r'\W+', '-', str(tree.relative_to(ROOT)))); s.p = Program(PROGRAM); s.faults = []                          # [(text, the libraries whose files or lists it lies in)]
        scope = tree / 'functions.tsv' if (tree / 'functions.tsv').exists() else SCOPE; found = hashlib.sha1(scope.read_bytes()).hexdigest()
        if found != SCOPE_SHA1: stop(f'{scope.relative_to(ROOT)}: not the list of the library functions that everything is counted against (SHA-1 {found}, it must be {SCOPE_SHA1}). What it divides wrongly, borders.tsv corrects')
        known = {int(q[0], 16): (int(q[1]), q[2]) for _, q in table(scope)}; s.library = {a: l for a, (_, l) in known.items()}
        s.places = Places(tree, s.p, known, s.fault); s.size = {a: n for a, (n, _) in known.items()}; s.length = {}; s.listed = dict(s.size)       # listed: as functions.tsv has it
        for a, (n, kind, l) in s.places.borders.items(): (s.size if kind == 'function' else s.length)[a] = n; kind == 'function' and s.library.setdefault(a, l)
        s.starts = sorted(a for a, n in s.size.items() if n); s.at_listed = sorted(s.listed); s.gone = []; s.cut = set(); s.check_lists()
        rows = [q for _, q in table(ADDRESSES)]; s.fields = {int(q[0], 16): int(q[1], 16) for q in rows if q[0] != '-'}; s.at_fields = sorted(s.fields)
        s.begin = sorted([int(q[1], 16) for q in rows if q[0] == '-'] + s.starts); s.targets = {*s.fields.values(), *s.starts}; s.begun = {*s.begin} - s.targets
        s.claims = {}; s.verdicts = []; s.data = []; s.order = []; s.objects = {}; s.notes = []; s.uses = {}; s.done = {}; s.proved = set(); s.led = set(); s.empty = []; s.open = {}; s.tally = collections.Counter()
        s.used = {}; s.wrote = {}; s.seen = set(); s.needless = set(); s.rested = set(); s.by_tables = {}; s.lacking = []; s.entries = {}; s.numbered = set(); s.elsewhere = set()       # wrote: the bytes that a source writes as numbers, {address: how many}, used: those that pass by as-numbers.tsv; rested: tables and texts whose end is right by borders.tsv alone; seen: lengths of borders.tsv that the judge would have found right without the line; needless: lines of borders.tsv that change nothing; by_tables: {place: tables that lead there}; numbered: tables that have numbers of their own beside the addresses; elsewhere: variables of zeros to which only another library leads, which this run did not look at; lacking: functions that the program does not have; entries: list_entries()
        s.lines = [l.split() for l in ((tree / 'matched.txt').read_text().splitlines() if (tree / 'matched.txt').exists() else [])]; s.accepted = {(int(q[0], 16), q[1]): (q[2], q[3], int(q[4]) if len(q) > 4 else 0) for q in s.lines if q and q[0][:2] == '0x'}        # what matched in the last accepted run: {(address, kind): (library, name, bytes)}
    def fault(s, text, *libraries): s.faults.append((text, {*libraries}))
    def check_lists(s):
        """The lists against the division of the code into functions, and that division with borders.tsv against functions.tsv"""
        S = s.starts; within = lambda a: next((b for b in [S[max(bisect.bisect_right(S, a) - 1, 0)]] if b <= a < b + s.size[b]), None)
        for a, rows in sorted(s.places.rows.items()):
            for name, _, kind, where in rows:
                if kind == 'data' and within(a): s.fault(f'{where}: {name} is `data`, but {a:#x} lies in the function at {within(a):#x}', where.split('/')[0])
        for a, (n, l, where) in s.places.typed.items():
            if n > 15 and (within(a) or within(a + n - 1)): s.fault(f'{where}: {n} bytes in the function at {within(a) or within(a + n - 1):#x}. An instruction has 15 at most, and this list is for a single instruction or for a mark between functions', l)
        lines = {a: l for a, (_, kind, l) in s.places.borders.items() if kind == 'function'}
        for a, l in lines.items():
            if not s.size[a] and a not in s.listed: s.fault(f'borders.tsv: 0 bytes at {a:#x} say that no function begins there, but functions.tsv has none there either', l)
        if not lines: return
        for a, b in zip(S, S[1:]):
            if a + s.size[a] > b: s.fault(f'borders.tsv: with its lines the function at {a:#x} ({s.size[a]} bytes) runs into the one at {b:#x}', *(lines[x] for x in (a, b) if x in lines))
        cover = lambda sizes: {x for a, n in sizes.items() for x in range(a, a + n)}; gone = cover(s.listed) - cover(s.size)
        for a in sorted(x for x in gone if x - 1 not in gone):
            n = next(i for i in range(1, len(gone) + 1) if a + i not in gone); left = s.p.read(a, n); i = len(left) - len(left.lstrip(FILLER + b'\x90')); n = len(left.rstrip(FILLER + b'\x90'))
            if i < n: s.gone += range(a + i, a + n); s.fault(f'borders.tsv: with its lines {n - i} bytes at {a + i:#x} belong to no function any more. They stay in the count, and the function that had them counts as one that does not match. They must belong to another function; that they are `data` does not help, because functions.tsv has them as code', lines[max((x for x in lines if x <= a), default=min(lines))])
        s.cut = {s.at_listed[bisect.bisect_right(s.at_listed, x) - 1] for x in s.gone}                    # the functions that lost them

    # ---- compiling
    def settings(s, file):                             # -> the settings and whether they are the file's own
        first = (file.read_text('utf-8-sig', errors='replace').splitlines() or [''])[0]; m = re.match(r'\s*(?://|/\*|;)\s*flags:\s*(.*?)\s*(?:\*/)?\s*$', first)
        if m: return m[1].split(), True
        if file.suffix == '.asm': return ['/Cp'], False
        return ' '.join(l for l in (s.tree / file.relative_to(s.tree).parts[0] / 'flags.txt').read_text().splitlines() if not l.startswith('#')).split(), False
    def reached(s, file):
        """The file and the headers that it takes in -> (file, text without comments)"""
        todo = [file]; seen = {file}; asm = file.suffix == '.asm'
        while todo:
            q = todo.pop(); text = q.read_text(errors='replace'); text = re.sub(r';[^\n]*', '', text) if asm else re.sub(r'/\*.*?\*/|//[^\n]*', lambda m: '\n' * m[0].count('\n'), text, flags=re.S); yield q, text
            for n in re.findall(r'(?im)^\s*#?\s*include\s+["<]?([^">\s]+)', text):
                f = next((f for d in (q.parent, s.tree / file.relative_to(s.tree).parts[0], s.tree / 'include') for f in [d / n.replace('\\', '/')] if f.is_file()), None)
                if f and f not in seen: seen.add(f); todo.append(f)
    def numbers(s, file):
        """Where a source, or a header that it takes in, writes code as numbers (_emit; in assembly db, dd, byte ... in a part for code) -> 'file line n' or ''. Only for the words of the message:
        which bytes these are, the listing says (typed)"""
        for q, text in s.reached(file):
            code = True
            for i, l in enumerate(text.splitlines(), 1):
                if file.suffix == '.asm':
                    part = re.match(r'\s*\.(code|data\??|const|fardata\??)(?:\s|$)', l, re.I); segment = re.match(r'\s*(\S+)\s+(segment|struct?|struc|union)\b(.*)', l, re.I)
                    if part: code = part[1].lower() == 'code'
                    elif segment: code = segment[2].lower() == 'segment' and re.search('text|code', segment[1] + segment[3], re.I) is not None
                    elif re.match(r'\s*\S+\s+ends\b', l, re.I): code = True
                    if code and re.match(rf'\s*(?:[\w$@?]+:?\s+)?(?:{NUMBERS})\s+(?!ptr\b)[^\n]*(?:(?<![\w$@?])\d|[\'"])', l, re.I): return f'{q.relative_to(s.tree)} line {i}'
                elif re.search(r'\b_?_emit\b', l): return f'{q.relative_to(s.tree)} line {i}'
        return ''
    def typed(s, o, listing, asm):
        """Which bytes of the code stand in the source as numbers. The listing, which the assembler or the compiler writes together with the object, says from which line each byte comes; in assembly ml.exe also says itself which lines are instructions, by the clocks (clocked) and by its line numbers (assemble). No word of the source is asked.
        -> {number of a section: [(start, end)]}, side by side ones joined; None where the listing and the object do not go together.
        ml.exe, 7.0 and 7.1 alike, lists up to three bytes that are not there behind many instructions that begin with 0F, and sometimes puts them among the right ones (`0F 0F C2 3AB4` for 0F 0F C2 B4). The
        object is right. So of such a line only the place is believed. Where the instruction ends, the object itself says, read by the disassembler; there the next line must begin"""
        found = collections.defaultdict(list); first = lambda x, at, byte: x.data[at:at + 1] == bytes([int(byte, 16)]); parts = PARTS
        if asm:
            rows = asm_rows(listing); part = lambda segment: [x for x in o.sections[1:] if x.name == parts.get(segment, segment)]; real = {}; noted = {(k, at) for k, L in listing[2].items() for at in L}; loose = set()
            for i, r in enumerate(rows):                                                         # the clocks and the line numbers must say the same. asm_rows takes the name of the segment from the source text; ml.exe notes the line in the section where the instruction really stands
                x = part(r[0]); here = (x[0].number, r[1]) if len(x) == 1 else None
                if r[3] is not False and next((b for g, b, *_ in rows[i + 1:] if g == r[0]), None) == r[1]: continue          # a line without a byte (below)
                if r[3] is None: r[3] = here not in noted and r[5] != '*'; o.bare |= r[3] and r[5] != ''          # *: an instruction that ml.exe itself makes for `proc`, `ret`, `invoke`, `.if`
                if not r[3] and here not in noted:                                               # an instruction out of a macro need not have a number of its own
                    if not r[5]: return None
                    loose.add(i)
                noted.discard(here)
            if noted: return None
            for segment in {r[0] for r in rows}:
                x = part(segment)
                if len(x) == 1 and x[0].flags & 0x20 and (doubt := sorted({r[1] for r in rows if r[0] == segment and not r[3] and DOUBTED.match(r[4]) and r[1] < x[0].size})): real[segment] = lengths(x[0].data, doubt)
            upto = collections.defaultdict(int); seen = {x.number: bytearray(x.size) for x in o.sections[1:]}; spots = []                # each byte of the code must have its line: a macro and `dup` in front of an `align` can hide some, and a line may only look like the begin of a `struct`. Without one may stand only what ml.exe itself fills the room of an `align` with
            for i, (segment, at, n, is_number, text, _) in enumerate(rows):
                x = part(segment)
                if is_number and next((b for g, b, *_ in rows[i + 1:] if g == segment), None) == at: continue          # the next line has the same place, so this one has no byte: beside some `proc` ml.exe shows the place once more
                if len(x) != 1:
                    if is_number: return None
                    continue
                x = x[0]; end = at + real[segment][at] if not is_number and at in real.get(segment, ()) and DOUBTED.match(text) else at + n if n is not None else min([b for g, b, *_ in rows[i + 1:] if g == segment and b is not None and b > at] + [x.size]); byte = re.match(r'([0-9A-F]{2})\b', text)
                if end > x.size or byte and not first(x, at, byte[1]): return None
                seen[x.number][at:end] = b'\1' * (end - at)
                if x.flags & 0x20:
                    if at < upto[segment] or not FILLING.fullmatch(x.data[upto[segment]:at]): return None
                    upto[segment] = end
                if i in loose: spots.append((at, end, x.data[at:end]))
                if is_number and x.flags & 0x20: found[x.number].append((at, end))
            for x in o.sections[1:]:
                got = next((n for g, n in upto.items() if parts.get(g, g) == x.name), 0)
                if x.flags & 0x20 and (got > x.size or not FILLING.fullmatch(x.data[got:])): return None
                # data may be without a line (behind the definition of a macro ml.exe does not list `dup`). But if the bytes of an instruction for which ml.exe has no line number stand there too, at the same place, then the instruction may be there and numbers here
                if not x.flags & 0xa20 and any(x.data[a:e] == b and not all(seen[x.number][a:e]) for a, e, b in spots): return None
        else:
            begin = {y.name: y for y in o.symbols if y and y.section > 0 and y.type == 0x20 and not y.is_section}; tables = {*re.findall(r'BYTE PTR (\$L\d+)\[', listing)}; here = False; table = False          # here: the function the listing is in; None: one that the object does not have by that name; False: none
            for l in listing.split('\n'):
                proc = re.match(r'(\S+)\s+(PROC|ENDP)\b', l); label = re.match(r'(\$\S+):', l); row = re.match(r'  ([0-9a-f]{5,})\t([0-9a-f]{2})[0-9a-f ]*(?:\t+ ?(\w+))?', l)
                if proc: here = proc[2] == 'PROC' and begin.get(proc[1]); table = False; shift = None
                elif label: table = label[1] in tables                                          # the bytes behind it are a table that the compiler made for a switch
                elif row:
                    is_number = row[3] == 'DB' and not table
                    if here is False: return None
                    if here is None:
                        if is_number: return None
                        continue
                    if shift is None: shift = here.value - int(row[1], 16)                       # the listing counts from the function's begin or from that of the section
                    at = shift + int(row[1], 16)
                    if row[3] != 'DD' and not first(o.sections[here.section], at, row[2]): return None       # DD: a table of links, whose bytes the listing does not show
                    if is_number: found[here.section].append((at, at + 1))
        out = {}
        for number, L in found.items():
            for a, e in sorted(L): Q = out.setdefault(number, []); Q[-1:] = [(Q[-1][0], max(e, Q[-1][1]))] if Q and a <= Q[-1][1] else Q[-1:] + [(a, e)]
        return out
    def steps(s, o, listing):                            # where each instruction of the assembler's object begins -> {number of a section: [place in it]}
        out = collections.defaultdict(list)
        for segment, at, n, is_number, text, _ in asm_rows(listing):
            x = [x for x in o.sections[1:] if x.name == PARTS.get(segment, segment) and x.flags & 0x20]
            if at is not None and len(x) == 1: out[x[0].number].append(at)
        return {k: sorted(L) for k, L in out.items()}
    def neighbours(s, o, file, number, a, a_, e):
        """Assembly. ml.exe fills in a call or a jump from one function of a section into another one by itself: no link stands there, and equal bytes say only how far it leads. So the function that the
        source names must stand where the program goes: the two must lie to each other as in the program. The same for a function whose last instruction goes on: what stands behind it in our section must
        stand behind it in the program. (cl.exe leaves a link for every call into another function.) -> (wrong, unchecked, uses, how many) as link()"""
        if o.steps is None: return [], [], [], 0
        x = o.sections[number]; alone = len(o.functions[number]) == 1; mine = [i for i in o.steps.get(number, []) if a_ <= i < e]; linked = {i for at, _, _ in x.links for i in range(at, at + 4)}; W, U, uses = [], [], []; ways = []
        for i in mine:
            j = jump(x.data, i) if i not in linked else None
            if j and j[0] not in linked and not a_ <= j[2] < e: ways.append((i, 'the call' if x.data[j[0] - 1] == 0xe8 else 'the jump', j[2]))
        if mine and mine[-1] not in linked and not alone and goes_on(x.data, mine[-1]): ways.append((mine[-1], 'the last instruction is no jump and no return, so it runs on and', e))
        for i, what, to in ways:
            f = o.around(number, to); r = f and next((r for n in f[2] for r in [s.name_of(n, file)] if r), None); here = f'at +{i - a_:#x} {what} '; goes = a + to - a_
            if not f: U.append(f'{here}leads out of the functions of its section, to {goes:#x} in the program, and no link says what is meant'); continue
            name = f[2][0].name + (f'+{to - f[0]:#x}' if to != f[0] else '')
            if not r: U.append(f'{here}leads to {name}, which has no place (the program goes to {goes:#x})'); continue
            if r[0] + to - f[0] != goes: W.append(f'{here}leads to {name}, which is at {r[0] + to - f[0]:#x}; the program goes to {goes:#x}. The assembler filled this in, so no link shows it'); continue
            uses += [(r[0], f[2][0].name)] * (r[2] == 'list')
        return W, U, uses, len(ways)
    def as_numbers(s, o, number, a_, e):
        """The bytes a_..e of a section that stand in the source as numbers, but for those that are nothing but links (a table of jumps in assembly) -> [(start, end)]"""
        linked = {i for at, _, _ in o.sections[number].links for i in range(at, at + 4)}; return [(max(p, a_), min(q, e)) for p, q in (o.typed or {}).get(number, []) if any(i not in linked for i in range(max(p, a_), min(q, e)))]
    def compile(s, file):                              # -> Object, or the compiler's words
        inside = file.relative_to(s.tree); library = s.tree / inside.parts[0]; rel = lambda q: str(q.relative_to(ROOT))
        out = s.out / inside; out.parent.mkdir(parents=True, exist_ok=True)
        new = out.with_name(f'{out.name}.{os.getpid()}.obj'); own, _ = s.settings(file)
        folders = [q for q in (library, s.tree / 'include', CL.parent.parent / 'Include', ROOT / 'toolchain/msvc7.0/Include') if q.is_dir()]; search = ['/I' + rel(q) for q in folders]
        asm = file.suffix == '.asm'; lst = new.with_suffix('.lst')
        clean = {k: v for k, v in os.environ.items() if k.upper() not in ('CL', '_CL_', 'ML', 'INCLUDE', 'LIB')}        # settings that would come in unseen
        try:
            if asm:
                words, b, listing, why = assemble(ML, own, file, folders, [s.tree], s.out, new)
                if b is None: return words
                new.write_bytes(b)
            else:
                r = subprocess.run([WIBO, CL, '/nologo', '/c', *own, *TOLD, '/FAcs', f'/Fa{rel(lst)}', *search, f'/Fo{rel(new)}', rel(file)], cwd=ROOT, env=clean, capture_output=True, text=True, errors='replace', timeout=300); words = (r.stdout + r.stderr).strip()
                if r.returncode or not new.exists(): return words or f'no object, exit status {r.returncode}'
                listing = own_lines(lst); why = ''
            b = new.read_bytes(); os.replace(new, out.with_name(out.name + '.obj')); o = Object(b); o.typed = s.typed(o, listing, asm) if listing is not None else None; o.why = why or UNSEEN; o.steps = s.steps(o, listing) if asm and o.typed is not None else None
            o.said = [re.sub(r'^.*[\\/]', '', l.strip()) for l in words.splitlines() if re.search(r'\bwarning [CA]\d{4}\b', l)]; return o
        except (subprocess.TimeoutExpired, ValueError, struct.error) as e: return str(e)
        finally: new.unlink(missing_ok=True); lst.unlink(missing_ok=True)

    # ---- comparing
    def name_of(s, y, file): return s.places.find(y.name, file if y.storage == 3 else None)
    def absent(s, y, file): return s.places.absent.get((y.name, file if y.storage == 3 else ''), ('',))[0]          # `stand-in`, `left-out` or ''
    def link(s, o, file, a, at, y, kind, own, depth=0):
        """Looks where one link of the program leads. a: where the bytes stand in the program, own: ours, at: the link's place in them.
        -> (wrong, unchecked, uses): texts, or '' if there is nothing to say; uses: [(address, name)] of places that rest on the list alone"""
        there = s.p.read(a + at, 4); add = unpack('i', own, at)[0]
        if len(there) < 4: return f'link at +{at:#x}: the program has nothing there', '', []
        leads = unpack('I', there, 0)[0]; full = (a + at + 4 + leads if kind == REL32 else leads) & 0xffffffff; to = full - add & 0xffffffff; here = f'link at +{at:#x}: '
        if y.weak is not None and not s.name_of(y, file) and o.symbols[y.weak]: y = o.symbols[y.weak]        # the compiler names a stand-in
        if kind not in (DIR32, REL32, SECREL): return '', f'{here}of a kind the judge does not know ({kind:#x})', []
        if kind == SECREL:
            r = s.name_of(y, file)
            if not r or r[1] != 'number': return '', f'{here}{y.name} is a variable of the thread: places.tsv must have its distance as `number` (the program has {to:#x})', []
            return ('' if r[0] == to else f'{here}{y.name} is {r[0]:#x} in places.tsv, the program has {to:#x}'), '', [(to, y.name)]
        if y.section == -1: return ('' if to == y.value else f'{here}{y.name} is the number {y.value:#x}, the program has {to:#x}'), '', []
        if y.section > 0 and o.sections[y.section].flags & 0x20:                                    # into code of this very file
            spot = add if y.is_section else y.value; f = o.around(y.section, spot)
            if not f: return '', f'{here}leads to {y.name}, code that belongs to no function', []
            r = next((r for r in (s.name_of(n, file) for n in f[2]) if r), None)
            if not r: return '', f'{here}{f[2][0].name} has no place (the program goes to {to:#x})', []
            want = r[0] + spot - f[0]; got = full if y.is_section else to
            return ('' if want == got else f'{here}{y.name} ({f[2][0].name}+{spot - f[0]:#x}) is at {want:#x}, the program goes to {got:#x}'), '', []
        if y.section > 0 and (private(y.name) or y.is_section):                                     # a text, a number, a table that the compiler made
            spot = add if y.is_section else y.value; f = o.around(y.section, spot)
            if not f or not all(private(n.name) for n in f[2]): return '', f'{here}leads into {y.name}, where the judge cannot see which variable is meant', []
            if depth > 8: return '', f'{here}tables that lead to each other without end', []
            place = (full if y.is_section else to) - (spot - f[0]); w, u, uses = s.contents(o, file, y.section, f[0], f[1], place, depth + 1)
            if not w and not s.p.in_file(place, o.filled(y.section, *f[:2]) or f[1] - f[0]): w = f'{y.name} leads to {place:#x}, which is a variable without a starting value and no constant'      # a constant 0 would fit any of them
            w = w or s.other_memory(o.sections[y.section], place); u = u or not w and s.behind(place, f[1] - f[0]) or next((f'{y.name}: the lists have {n} at {place:#x}, is it that and no constant?' for n, _, k, _ in s.places.rows.get(place, []) if k == 'data'), '')
            return (here + w if w else ''), (here + u if u else ''), uses
        r = s.name_of(y, file)
        if not r:
            how = f' (it is static: places.tsv must name its file {file.split("/", 1)[1]} too)' if y.storage == 3 and s.places.find(y.name) else f' (places.tsv calls it `{s.absent(y, file)}`)' if s.absent(y, file) else ''
            return '', f'{here}not checked, {y.name} has no place{how}. The program goes to {to:#x}', []
        if kind == REL32 and r[1] not in ('function', 'merged', 'label'): return f'{here}{y.name} is `{r[1]}` in the lists and cannot be called', '', []
        if r[0] != to: return f'{here}{y.name} is at {r[0]:#x}, the program goes to {to:#x}', '', []
        return '', '', [(to, y.name)] if r[2] == 'list' else []
    def contents(s, o, file, number, a, e, place, depth=0):
        """Compares the bytes a..e of a data section with the program at place, and the links in them. -> (wrong, unchecked, uses) as link()"""
        own = o.sections[number].data[a:e]; there = s.p.read(place, e - a); links = o.links(number, a, e); names = o.around(number, a)[2]; what = names[0].name; mask = {i for at, _, _ in links for i in range(at, at + 4)}
        if len(there) < len(own) or not s.p.in_file(place, o.filled(number, a, e)) and o.filled(number, a, e): return f'{what} leads to {place:#x}, where the program has no such contents', '', []
        d = [i for i in range(len(own)) if i not in mask and own[i] != there[i]]
        if d: return f'{what}: the contents differ from those at {place:#x}, first at +{d[0]:#x} (ours {own[d[0]:d[0] + 8].hex()}, the program {there[d[0]:d[0] + 8].hex()})', '', []
        W = U = ''; uses = []; number = next((i for i in range(-place % 4, len(own) - 3, 4) if i not in mask and unpack('I', own, i)[0] in s.targets), None)
        if number is not None: U = f'{what}: at +{number:#x} the program has {unpack("I", own, number)[0]:#x}, which is the address of something, ours a plain number'
        for at, y, kind in links: w, u, x = s.link(o, file, place, at, y, kind, own, depth); W = W or w and f'{what} {w}'; U = U or u and f'{what} {u}'; uses += x
        return W, U, uses
    def other_memory(s, x, place):
        """A constant does not stand in .data, a variable not in .rdata. (In the libraries' own parts of the program, D3D and the like, the two are mixed)"""
        there = (s.p.section(place) or [''])[-1]; writes = bool(x.flags & 0x80000000)
        if not x.name.startswith(('.rdata', '.data', '.bss')) or there not in ('.rdata', '.data') or writes == (there == '.data'): return ''
        return f'ours is a {"variable" if writes else "constant"}, but {place:#x} lies in {there}, where the program has {"constants" if writes else "variables"}'
    def behind(s, place, n):
        """Does a table or text of ours end where the program's ends? Nothing says how long that one is. But from its end to the next place that something in the program leads to, only the zeros of a
        filled-up line may stand; and an entry of a linker's list ends with itself -> '' or what could not be checked"""
        rest, end = s.rest(place, n); seen = not rest.strip(b'\0') and len(rest) < 16 or s.entry(place, n)
        if place in s.length:
            if n == s.length[place]: (s.needless if seen else s.rested).add(place)
            return '' if n == s.length[place] else f'ours has {n} bytes, borders.tsv says {s.length[place]}'
        if seen: return ''
        return f'ours ends after {n} bytes, but the program goes on: {len(rest)} more bytes ({rest[:8].hex()}) up to {end:#x}, the next place that something leads to. If ours is whole all the same, borders.tsv must say so: {place:#x}, {n}, data'
    def rest(s, place, n): x = s.p.section(place); k = bisect.bisect_left(s.begin, place + n); end = min(s.begin[k:k + 1] + [x[0] + x[1]]); return s.p.read(place + n, max(end - place - n, 0)), end        # from the end of ours to the next place that something leads to
    def list_entries(s, o, file):
        """The linker's lists: each file puts one address, or a 0 as a mark, into a part with a name like .CRT$XIC, and the linker lays the parts of all files side by side, sorted by what stands behind the $.
        Notes those of a file whose contents are right, before anything is judged: {address: (name in front of the $, name behind it, is it an address)}"""
        for number, items in o.items.items():
            x = o.sections[number]; head, _, tail = x.name.partition('$')
            if not tail or x.any or x.flags & 0x80 or head in ('.rdata', '.data', '.bss', '.tls', '.xdata'): continue
            for a, e, names in items:
                r = next((r for n in names for r in [s.name_of(n, file)] if r and r[1] == 'data'), None); links = [(at, kind) for at, _, kind in o.links(number, a, e)]
                if r and e - a == 4 and links in ([], [(0, DIR32)]) and (links or not x.data[a:e].strip(b'\0')) and s.contents(o, file, number, a, e, r[0])[:2] == ('', ''): s.entries[r[0]] = head, tail, bool(links)
    def entry(s, place, n):
        """Is this one entry of a linker's list, and does the next entry of ours stand directly behind it, in the linker's order? Then it cannot be cut short: one address is the smallest piece, and what follows is there too"""
        p, q = s.entries.get(place), s.entries.get(place + 4); return n == 4 and bool(p and q and p[0] == q[0] and p[1] <= q[1] and (p[2] or q[2]))
    def inside(s, a, e, starts=None): S = starts or s.starts; return S[bisect.bisect_right(S, a):bisect.bisect_left(S, e)]      # the functions of functions.tsv that begin between a and e: the __finally part of a function has a line of its own there
    def entrances(s, o, file, number, a_, e):
        """Where a function of ours may hold a beginning of functions.tsv: at a __finally, __except or catch part, at a `label` of the lists. The compiler shows such a part by a label of its own that a table
        for exceptions leads to. A __finally part has two doors: the table leads to the first one, where the function's registers are filled again; the function itself calls the second one, right behind that"""
        labels = {y.value for y in o.symbols if y and y.section == number and not y.is_section and a_ < y.value < e and (s.name_of(y, file) or ('', ''))[1] == 'label'}; led = set(); own = o.sections[number].data
        for z in o.sections[1:]:
            if z.flags & 0x20 or z.name.startswith('.debug') or file.endswith('.asm'): continue
            for at, k, _ in z.links:
                y = o.symbols[k]; t = o.around(z.number, at) if y.section == number and y.name.startswith('$') and a_ < y.value < e else None
                if t and all(private(n.name) for n in t[2]) and (s.scopes(z, t) or not t[2][0].name.startswith('$')): led.add(y.value)
        linked = {at for at, _, _ in o.links(number, 0, len(own))}; called = {i + 5 + unpack('i', own, i + 1)[0] for i in range(a_, e - 4) if own[i] == 0xe8 and i + 1 not in linked}        # a call inside one function has no link
        return {p - a_ for p in labels | led | {t for t in called for p in led if p < t < e and RELOAD.fullmatch(own, p, t)}}
    def scopes(s, z, t):                                 # is this the compiler's table for the __try blocks of a function? 12 bytes each: the __try around it (-1: none), the filter (0: it is a __finally), the __except or __finally part
        links = {at - t[0] for at, _, _ in z.links if t[0] <= at < t[1]}; n = (t[1] - t[0]) // 12
        return n > 0 and t[1] - t[0] == 12 * n and all(12 * i not in links and -1 <= unpack('i', z.data, t[0] + 12 * i)[0] < i and 12 * i + 8 in links and (12 * i + 4 in links or not unpack('I', z.data, t[0] + 12 * i + 4)[0]) for i in range(n))
    def ends(s, a, own, labels, followed, plain=False):
        """Does the function end where the program's function ends? -> (wrong, unchecked). plain: as if there were no borders.tsv"""
        sizes, starts = (s.listed, s.at_listed) if plain else (s.size, s.starts); n = len(own); inner = s.inside(a, a + n, starts); extra = [b for b in inner if b - a not in labels]
        if not sizes.get(a): return '', 'functions.tsv has no function that begins here (if it is wrong: borders.tsv)'
        if a in s.cut and not plain: return '', f'borders.tsv cuts it down to {sizes[a]} bytes, and what it takes away belongs to no function'
        if extra: return f'ours runs {a + n - extra[0]} bytes into the function that begins at {extra[0]:#x} (if that is a second entrance: `label` in places.tsv)', ''
        if a in s.places.borders and not plain: return (f'ours has {n} bytes, borders.tsv says {s.size[a]}' if n != s.size[a] else ''), ''
        x = s.p.section(a); k = bisect.bisect_left(starts, a + n); after = starts[k] if k < len(starts) and starts[k] < x[0] + x[1] else x[0] + x[3]
        known = sizes[a] + sum(sizes[b] for b in inner); rest = s.p.read(a + n, after - a - n); bare = len(own.rstrip(FILLER + b'\x90'))
        rest = bytes(c for i, c in enumerate(rest, a + n) if i not in s.places.marks)                 # a mark between functions that as-numbers.tsv names is no part of either
        if n < known: return f'ours has {n} bytes, the program\'s function {known}', ''
        if rest.strip(FILLER): return '', f'the program goes on after it with bytes that are no filler ({rest[:8].hex()}). If they are no part of the function, borders.tsv must say so: {a:#x}, {n}, function (a mark that a source of ours writes: as-numbers.tsv)'
        if n != known and bare < n and not followed: return '', f'ours ends with filler, and functions.tsv counts {known} bytes, not {n} (if it is wrong: borders.tsv)'
        return '', ''
    def function(s, o, file, number, f):
        a_, e, names = f; own = o.sections[number].data[a_:e]; y = names[0]; places = [(n, r) for n in names for r in [s.name_of(n, file)] if r]; x = o.sections[number]
        say = lambda word, text='', a=None, n=y.name, size=0: s.verdicts.append(Verdict(word, a, n, file, text, size)) or word
        if not places:
            absent = next((k for n in names for k in [s.absent(n, file)] if k), '')
            if absent: s.lacking.append((file, absent, y.name, own, {i for at, _, _ in o.links(number, a_, e) for i in range(at, at + 4)})); return say(ABSENT[absent], f'{len(own)} bytes, not in the program' + (': the linker left it out' if absent == 'left-out' else ', and here only for the compiler\'s sake'), size=len(own))
            needed = any(o.symbols[k] in names for z in o.sections[1:] for _, k, _ in z.links if not z.name.startswith('.debug'))
            if x.any and not needed: return say('INLINE', f'{len(own)} bytes, compared with nothing: a copy of an inline function that nothing here calls, so the linker drops it')
            return say('NO PLACE', f'{len(own)} bytes, compared with nothing')
        for n in names[1:]:
            r = s.name_of(n, file)
            if r and r[0] != places[0][1][0]: s.fault(f'{file}: {n.name} and {places[0][0].name} are one function here, but the lists have them at {r[0]:#x} and {places[0][1][0]:#x}', file.split('/')[0])
        y, (a, kind, how) = places[0]
        guest = how == 'game' and x.any and a not in s.listed            # an inline function that stands in the game's part of the program: compared like any other, but it is none of the library's functions
        if kind not in ('function', 'merged') and how == 'list': return say('DIFFERENT', f'places.tsv calls it {kind}', a, y.name)
        if s.library.get(a, file.split('/')[0]) != file.split('/')[0]: s.notes.append(f'{file}: {y.name} stands among the functions of {s.library[a]}')
        links = o.links(number, a_, e); mask = {i for at, _, _ in links for i in range(at, at + 4)}; there = s.p.read(a, len(own)); bad = {i for i in range(len(own)) if i not in mask and (i >= len(there) or own[i] != there[i])}
        W, U, uses = [], [], []; labels = s.entrances(o, file, number, a_, e); typed = {}
        if not bad:
            for at, z, k in links: w, u, v = s.link(o, file, a, at, z, k, own); W += [w] * bool(w); U += [u] * bool(u); uses += v; bad |= {*range(at, at + 4)} if w else set()
            i = bisect.bisect_left(s.at_fields, a)
            while i < len(s.at_fields) and s.at_fields[i] < a + len(own):                              # an address written as a number: equal bytes, but no link
                at = s.at_fields[i] - a; i += 1
                if at not in {l[0] for l in links}: W.append(f'at +{at:#x} the program has the address {s.fields[a + at]:#x}, ours a plain number'); bad |= {*range(at, at + 4)}
            if (a - a_) % x.align: U.append(f'the compiler wants it on a line of {x.align} bytes, but {a:#x} is not on one: the settings are others')
            unsure = BARE if o.bare else ''
            for p, q in s.as_numbers(o, number, a_, e):
                listed = s.places.typed.get(a + p - a_, (0,))[0] == q - p < 16; typed[a + p - a_] = q - p
                if not listed: U.append(f'{s.coded[file] or file} has bytes written as numbers ({q - p} at {a + p - a_:#x}), so equal bytes prove nothing here: the instruction must stand there by its name{unsure}')
            if o.typed is None: U.append(f'{s.coded[file] or file} has bytes written as numbers, and the listing does not show which ones{unsure}' if o.why == UNSEEN else f'nobody can see whether {file} has bytes written as numbers: {o.why}')
            w, u, v, inner = s.neighbours(o, file, number, a, a_, e); W += w; U += u; uses += v
            if guest: known = s.places.game_size.get(a); w, u = (f'ours has {len(own)} bytes, the game\'s list says {known}' if known and known != len(own) else ''), '' if known else 'the game\'s list does not say how long it is'
            else: w, u = s.ends(a, own, labels, e < x.size)
            W += [w] * bool(w); U += [u] * bool(u)
        if bad or W:
            if guest and re.match(r'\?\?_[H-JL-N]@', y.name):
                return say('FROM GAME', f'{len(own)} bytes, not equal to those of the program there ({s.places.game_size.get(a, "?")} by the game\'s list). No source writes this function: the compiler makes it by itself where an array of objects is made or given up, and with the library\'s settings it comes out otherwise than with the game\'s. The linker keeps one copy, and the program has the game\'s', a, y.name, size=len(own))
            if guest: s.fault(f'{file}: its {y.name} is not the one that the program has at {a:#010x}. The name is on the game\'s list only and the address is none of the library\'s functions, so no count would tell', file.split('/')[0])
            whole = guest and s.places.game_size.get(a) or s.size.get(a) and s.size[a] + sum(s.size[b] for b in s.inside(a, a + len(own)) if b - a in labels) or len(own); q = bytearray(own); r = bytearray(s.p.read(a, max(whole, 1)))
            for i in mask - bad: q[i:i + 1] = r[i:i + 1]                                                   # links that are right, or were not looked at, count as equal
            share = 100 * difflib.SequenceMatcher(None, bytes(q), bytes(r), autojunk=False).ratio(); share = min(int(share), 99)
            return say('DIFFERENT', (f'first at +{min(bad):#x}, ' if bad else '') + f'{share}% equal, ours {len(own)} bytes, the program\'s {whole}' + ''.join('; ' + w for w in W[:3]), a, y.name)
        if guest and not U: return say('FROM GAME', f'{len(own)} bytes, {len(links)} link{"s" * (len(links) != 1)}: equal to the game\'s {y.name}, which stands there. The linker keeps one copy; it is none of the library\'s functions, so it counts nowhere', a, y.name, size=len(own))
        s.claims.setdefault((a, a + len(own)), {})[(y.name, file if y.storage == 3 or not x.any else '')] = kind, file.split('/')[0]; s.wrote.update(typed)
        if U: return say('EQUAL BUT', '; '.join(dict.fromkeys(U)), a, y.name)
        for at, n in set(uses): s.open.setdefault((at, n), set()).add(a); s.led.add((at, n))
        s.used.update(typed); typed = sum(typed.values()); parts = s.inside(a, a + len(own), s.at_listed); shared = sum(len({n for n, _, k, _ in s.places.rows.get(to, []) if k != 'label'}) > 1 for to, _ in uses); s.tally['shared'] += shared; s.tally['inside'] += inner
        if a in s.places.borders and not any(s.ends(a, own, labels, e < x.size, True)): s.seen.add(a)
        if a in s.seen and s.size[a] == s.listed[a] + sum(s.listed[b] for b in parts) or a not in s.places.borders: s.needless |= {b for b in (a, *parts) if s.places.borders.get(b, (1,))[0] == 0 or b == a in s.places.borders}
        s.proved |= {(r[0], z.name) for z in o.symbols if z and z.section == number and not z.is_section and a_ <= z.value < e for r in [s.name_of(z, file)] if r and r[0] == a + z.value - a_}; s.done[a] = a + len(own)
        s.tally['links'] += len(links); s.uses[a] = uses; held = ''.join(f', with what functions.tsv has at {b:#x} as one more' for b in s.inside(a + 1, a + len(own))) + ', its end by borders.tsv alone' * (a in s.places.borders and a not in s.seen) + f', {typed} of them written as numbers (as-numbers.tsv)' * bool(typed); return say('MATCH', f'{len(own)} bytes, {len(links)} link{"s" * (len(links) != 1)}' + f' and {inner} that the assembler filled in' * bool(inner) + f', {shared} to a place with several names' * bool(shared) + held + (', the linker kept one for two equal functions' if kind == 'merged' else ''), a, y.name, size=len(own))
    def variables(s, o, file):
        """The file's own variables and tables: contents against the program, whether they end there, and whether they lie to each other as there"""
        library = file.split('/')[0]
        def say(y, r, size, wrong, unchecked, right, zeros=False, one_of_many=False, uses=(), own_numbers=False):
            absent = s.absent(y, file)
            if absent: s.data.append(Verdict(ABSENT[absent], None, y.name, file, f'{size} bytes of data, not in the program', size)); return
            if not r: s.data.append(Verdict('NO PLACE', None, y.name, file, f'{size} bytes of data, compared with nothing')); return
            if not wrong and not unchecked:
                for k in uses: s.by_tables.setdefault(k, set()).add(r[0])
                if own_numbers: s.numbered.add(r[0])
            s.data.append(Verdict('DIFFERENT' if wrong else 'EQUAL BUT' if unchecked else 'MATCH', r[0], y.name, file, wrong or unchecked or right, size))
            if zeros: s.empty.append(len(s.data) - 1)                                                    # zeros are right in any empty memory: zeros() asks whether something leads there
            if not wrong and r[1] != 'number': s.claims.setdefault((r[0], r[0] + size), {})[(y.name, file if y.storage == 3 or not one_of_many else '')] = r[1], library
        def not_ours(y, r, size):                         # a name of the lists in the middle of ours
            i = [n for a in range(r[0] + 1, r[0] + size) for n, _, k, _ in s.places.rows.get(a, []) if k == 'data'] if r else []; return f'the lists have {i[0]} inside it' if i else ''
        for number, items in o.items.items():
            x = o.sections[number]; known = [(f, n, r) for f in items for n in f[2] if not private(n.name) for r in [s.name_of(n, file)] if r]; begin = collections.Counter(r[0] - f[0] for f, _, r in known).most_common(2); begin = begin[0][0] if begin and (len(begin) == 1 or begin[0][1] > begin[1][1]) else None
            for f in items:
                n = next((n for n in f[2] if not private(n.name)), None); r = n and s.name_of(n, file); size = f[1] - f[0]; zeros = not x.data[f[0]:f[1]].strip(b'\0') and not o.links(number, *f[:2]); w = u = ''; uses = ()
                if not n: continue
                if x.name.startswith('.tls'):             # a variable of each thread: this program gives them all zeros at the start (its thread directory at 0x20ee50 has no contents)
                    say(n, r, size, 'a variable of the thread must be a `number` in the list and start with zero' if r and r[1] != 'number' or not zeros else '', '', f'{size} bytes for each thread, without a starting value', True); continue
                if r:
                    w, u, uses = s.contents(o, file, number, f[0], f[1], r[0]); w = w.removeprefix(n.name).lstrip(': ')
                    if r[1] not in ('data', 'merged'): w = f'places.tsv calls it `{r[1]}`'
                    w = w or s.other_memory(x, r[0])
                    if not w and not x.any and r[0] - f[0] != begin: w = 'the variables of this file do not lie to each other as in the program' + (f': {r[0] - f[0] - begin:+#x} bytes from where most of them want it' if begin is not None else '')
                    if not w: u = u or not_ours(n, r, size) or (f'the compiler wants its block on a line of {x.align} bytes' if (r[0] - f[0]) % x.align else '') or ('' if x.flags & 0x80 else s.behind(r[0], size))
                linked = {f[0] + at for at, _, _ in o.links(number, *f[:2])}; may = sum(i not in linked and unpack('I', x.data, i)[0] in s.begun for i in range(f[0], f[1] - 3, 4))
                say(n, r, size, w, u, f'{size} bytes of data' + (' without a starting value, and the program has none' if zeros else '') + f', {may} of its numbers may be addresses' * bool(may) + ', its end by borders.tsv alone' * (r is not None and r[0] in s.length and r[0] not in s.needless), zeros, x.any, uses, any(x.data[i] for i in range(*f[:2]) if not any(at <= i < at + 4 for at in linked)))
        for y in o.symbols:
            if y and y.section == 0 and y.storage == 2 and y.value and y.type != 0x20:                   # `int x;` without a value: the linker gives it its room, one for all files
                r = s.name_of(y, file); w = r and (f'places.tsv calls it `{r[1]}`' if r[1] != 'data' else 'has a value in the program, ours has none' if s.p.read(r[0], y.value) != bytes(y.value) else '')
                say(y, r, y.value, w, not_ours(y, r, y.value), f'{y.value} bytes of data without a starting value, and the program has none', True, True)
    def file(s, file, o):
        name = str(file.relative_to(s.tree)); s.objects[name] = o; row = []
        for number, functions in sorted(o.functions.items()):
            x = o.sections[number]
            if not functions or functions[0][0]:
                n = functions[0][0] if functions else x.size; r = functions and next((r for y in functions[0][2] for r in [s.name_of(y, name)] if r), None); marks = [(p + r[0] - n, q - p) for p, q in s.as_numbers(o, number, 0, n)] if r else []
                if marks and all(s.places.typed.get(at, (0,))[0] == k for at, k in marks) and sum(k for _, k in marks) == n:       # a mark in front of a function, which as-numbers.tsv names
                    s.used.update(marks); s.wrote.update(marks); s.claims.setdefault((r[0] - n, r[0]), {})[(f'the mark in front of {functions[0][2][0].name}', name)] = 'data', name.split('/')[0]
                    if s.p.read(r[0] - n, n) != x.data[:n]: s.fault(f'{name}: the {n} bytes in front of {functions[0][2][0].name} are not those that the program has at {r[0] - n:#x} (as-numbers.tsv)', name.split('/')[0])
                else: s.notes.append(f'{name}: {n} bytes of code in {x.name} belong to no function (PROC), so nothing compared them' + (f'. If they are a mark that the program has between its functions, as-numbers.tsv must say so: {marks[0][0]:#x}, {marks[0][1]}' if marks else ''))
            for f in functions:
                if s.function(o, name, number, f) in ('MATCH', 'EQUAL BUT'): row.append((s.verdicts[-1].address, f[1] - f[0], s.verdicts[-1].name))
            for y in o.symbols:                          # second entrances
                r = y and y.section == number and y.type != 0x20 and y.storage == 2 and not y.is_section and s.name_of(y, name); f = r and o.around(number, y.value); g = f and s.name_of(f[2][0], name)
                if g and r[0] != g[0] + y.value - f[0]: s.fault(f'{name}: {y.name} lies {y.value - f[0]:#x} bytes into {f[2][0].name}, so at {g[0] + y.value - f[0]:#x}, but the lists have it at {r[0]:#x}', name.split('/')[0])
        for y in o.symbols:                              # a public name for a number (`name equ 4` in assembly). The links that use the name are compared with the list, so the source must say the same
            if not y or y.section != -1 or y.storage != 2 or y.name.startswith('@'): continue
            r = s.name_of(y, name)
            if r and (r[0], r[1]) == (y.value, 'number'): s.proved.add((y.value, y.name))
            elif r: s.fault(f'{name}: {y.name} is the number {y.value:#x} here, but {r[0]:#x} ({r[1]}) in the lists', name.split('/')[0])
            else: s.notes.append(f'{name}: {y.name} is the number {y.value:#x} here, and no list has the name, so nothing compared it')
        s.variables(o, name)
        if len(row) > 1:
            T = []
            for (a, n, p), (b, _, q) in zip(row, row[1:]):
                between = [c for c in s.starts if a + n <= c < b]
                T.append(f'{q} stands in front of {p}' if b < a else f'{len(between)} other function{"s" * (len(between) != 1)} between {p} and {q}' if between else '')
            s.order.append(f'{name}: {len(row)} functions, ' + ('one after the other as in our object' if not any(T) else 'the same order, not all side by side: ' if not any('front' in t for t in T) else 'ANOTHER ORDER: ') + '; '.join(t for t in T if t))

    # ---- the whole
    def run(s, libraries):
        s.partly = libraries != LIBRARIES; rel = lambda f: f.relative_to(s.tree); inside = {l: [f for f in sorted((s.tree / l).rglob('*')) if f.is_file() and not f.name.startswith('.')] if (s.tree / l).is_dir() else [] for l in libraries + ['include']}
        files = [f for l in libraries for f in inside[l] if f.suffix in SOURCES]
        for l in libraries:
            if not (s.tree / l / 'flags.txt').is_file() and any(f.suffix != '.asm' for f in files if rel(f).parts[0] == l): stop(f'{l}/flags.txt is missing')
        # what lies there and is not looked at
        for q in sorted(s.tree.iterdir()):
            if not q.name.startswith('.') and (q.name not in LIBRARIES + ['include'] if q.is_dir() else q.suffix not in BESIDE): s.fault(f'{q.name}: is no library, so nothing looked at it', q.name)
        for l, L in inside.items():
            for f in L:
                if f.suffix not in BESIDE + (SOURCES if l != 'include' else ()): s.fault(f'{rel(f)}: nothing looked at it. Sources end with {", ".join(SOURCES)} and lie in the folder of a library, what goes with them ends with {", ".join(BESIDE)}', l)
        for f in sorted(s.tree.rglob('*')):              # a source that a dot hides
            hidden = next((q for q in rel(f).parts if q.startswith('.')), None)
            if hidden and hidden != '.git' and f.suffix in SOURCES and f not in files and f.is_file(): s.fault(f'{rel(f)}: nothing looked at it, because {hidden} begins with a dot', rel(f).parts[0])
        for f in files:
            for i, text in enumerate(f.read_text(errors='replace').splitlines()[1:], 2):
                if re.match(r'\s*(?://|/\*|;)\s*flags:', text): s.fault(f'{rel(f)} line {i}: settings count only in the first line, so these were not used', rel(f).parts[0])
        s.coded = {str(rel(f)): s.numbers(f) for f in files}
        with concurrent.futures.ThreadPoolExecutor(min(8, os.cpu_count() or 4)) as pool: built = list(pool.map(s.compile, files))
        s.broken = [(f, o) for f, o in zip(files, built) if isinstance(o, str)]
        for f, o in zip(files, built):
            if not isinstance(o, str): s.list_entries(o, str(rel(f)))
        for f, o in zip(files, built):
            if not isinstance(o, str): s.file(f, o)
        s.zeros()
        s.proved |= {(v.address, v.name) for i, v in enumerate(s.data) if v.word == 'MATCH' and i not in s.empty}
        # as-numbers.tsv: each line must have a source that needs it (one that is not equal yet cannot show where its numbers stand)
        for at, (n, l, where) in s.places.typed.items():
            if l in libraries and s.wrote.get(at) != n and not any(v.word == 'DIFFERENT' and v.address and v.address <= at < v.address + s.size.get(v.address, 1) for v in s.verdicts):
                s.fault(f'{where}: ' + (f'the source writes {s.wrote[at]} bytes at {at:#x} as numbers, not {n}' if at in s.wrote else f'no source writes the bytes at {at:#x} as numbers, so the line must go'), l)
        s.not_there()
        # several functions of ours may stand for one of the program: copies of an inline function, and functions that the lists call `merged`. The linker keeps one of them, so one right copy does not make up for a wrong one
        right = collections.defaultdict(dict); [right[v.address].setdefault(v.name, v.file) for v in s.verdicts if v.word == 'MATCH']
        for v in s.verdicts:
            if v.word not in ('DIFFERENT', 'EQUAL BUT') or v.address not in right: continue
            R = right[v.address]; n = v.name if v.name in R else next(iter(R)); s.done.pop(v.address, None)          # so the program's function is out of the count, too
            s.fault(f'{v.file}: its {v.name} is {v.word}, while {R[n]} has the one that the program has at {v.address:#010x}' + (f', {n}. The lists say that the linker kept one for the two (`merged`), which it does only if they are equal, so both must be right' if n != v.name else '. The linker keeps one of the two, so both must be right') + '. The function counts as one that does not match', v.file.split('/')[0])
        S = sorted((a, e, n, f, *k) for (a, e), names in s.claims.items() for (n, f), k in names.items())
        top = None
        for x in S:                                     # no two may claim the same bytes, but for a `merged` one that has the very same. (One inline function in several files is one function: its file is left out above)
            if top and x[0] < top[1] and x[2:4] != top[2:4] and not (x[:2] == top[:2] and 'merged' in (x[4], top[4])): s.fault(f'CLASH {top[2]}{f" ({top[3]})" * bool(top[3])} has the bytes {top[0]:#x} to {top[1]:#x}, and {x[2]}{f" ({x[3]})" * bool(x[3])} claims some of them ({x[0]:#x} to {x[1]:#x})', top[5], x[5])
            if not top or x[1] > top[1]: top = x
        return files
    def against_accepted(s, libraries, given=()):
        """What matches now, what matched.txt has and does not match any more (or is shorter), and the tables that may be wrong because they were given up. given: addresses that are given up in this run"""
        waived = {int(q[1], 16) for q in s.lines if q[:1] == ['given-up'] and len(q) > 1} | {*given}; now = {(v.address, kind): (v.file.split('/')[0], v.name, v.size) for kind, V in (('function', s.verdicts), ('data', s.data)) for v in V if v.word == 'MATCH'}
        return now, [k for k, (l, _, n) in sorted(s.accepted.items()) if (k not in now or now[k][2] < n) and l in libraries and k[0] not in given and k not in s.elsewhere], waived
    def zeros(s):
        """Variables of zeros are right in any empty memory, so each needs something that leads to it: a matching function of any library in this run; the game's proved list; or a table of ours that is right itself.
        Addresses of ours alone prove nothing (they and the variable would only speak for each other), so the table must have a number of its own that is not zero, or a matching function must lead to it"""
        reached = {a for a, _ in s.led}
        for i in s.empty:
            v = s.data[i]; k = v.address, v.name; tables = sorted(a for a in s.by_tables.get(k, ()) if a in s.numbered or a in reached)
            if v.word != 'MATCH' or k in s.led: continue
            if s.places.game.get(plain(v.name), (None,))[0] == v.address: s.data[i] = v._replace(text=v.text + ', and the game\'s proved list has it there')
            elif tables: s.data[i] = v._replace(text=v.text + f', and our table at {tables[0]:#x} leads there')
            else: s.data[i] = v._replace(word='EQUAL BUT', text=f'{v.size} bytes of zeros, which are right in any empty memory, and nothing that matches leads there' + ' in this run for some libraries only' * s.partly + '. matched.txt has it, so in a run over everything something of another library did' * (held := s.partly and s.accepted.get((v.address, 'data'), ('', '', 0))[1:] == (v.name, v.size))); held and s.elsewhere.add((v.address, 'data'))
    def not_there(s):
        """What the lists call `stand-in` or `left-out`: does the source say so, does the public source have it, and is it really not in the program?"""
        absent = [(f, k, n) for f, k, n, _, _ in s.lacking] + [(v.file, next(k for k, w in ABSENT.items() if w == v.word), v.name) for v in s.data if v.word in ABSENT.values()]; public = {}; texts = {}
        text = lambda q: texts.get(q) or texts.setdefault(q, q.read_text('latin1'))
        for q in (q for form in PUBLIC for d in sorted(ROOT.glob(form)) for q in sorted(d.rglob('*.[ch]'))) if absent else (): public.setdefault(q.stem.lower(), []).append(q)
        for file, kind, name in absent:
            bare = re.match(r'\?+(\w+)@', name); bare = bare[1] if bare else plain(name); own = s.tree / file
            if kind == 'left-out' and not any(re.search(rf'\b{re.escape(bare)}\b', text(q)) for q in public.get(own.stem.lower(), [])): s.fault(f'{file}: {name} is `left-out` in the lists, but no public source has {bare} in a file {own.stem}.c or {own.stem}.h. What only our compiler needs is a `stand-in`', file.split('/')[0])
        for file, kind, name, own, mask in s.lacking:
            if len(own) - len(mask) < 16: continue       # too short to say anything
            for a in s.at_listed:
                if s.listed[a] <= len(own) and all(i in mask or c == own[i] for i, c in enumerate(s.p.read(a, len(own)))) and not any(b <= a < e for b, e in s.done.items()): s.fault(f'{file}: {name} is `{kind}` in the lists, but the program has these very bytes at {a:#x}, and no source of ours matches there', file.split('/')[0])
        s.dropped = []; here = {f.split('/')[0] for f in s.objects}; count = collections.Counter(f for f, k, _ in absent if k == 'stand-in')
        for (name, scope), (kind, where) in s.places.absent.items():
            if where.split('/')[0] not in here or any(n == name and scope in ('', f) for f, _, n in absent): continue
            if kind == 'stand-in' and scope in s.objects and re.search(rf'\b{re.escape(plain(name))}\b', text(s.tree / scope)): s.dropped.append((name, scope)); count[scope] += 1      # it stands in the source, and our compiler left it out itself
            else: s.notes.append(f'{where}: no source has {name}, so the line can go' + ' (what our compiler leaves out needs its file in the fourth column and its name as in the source)' * (kind == 'stand-in'))
        for file in s.objects:
            n = len(re.findall('STAND-IN:', text(s.tree / file)))
            if n < count[file]: s.fault(f'{file}: the lists have {count[file]} `stand-in` here, but the source has {n} comments STAND-IN. At each one must stand: STAND-IN: not in the program; why it is needed, what was tried without it', file.split('/')[0])
            if n > count[file]: s.notes.append(f'{file}: {n} comments STAND-IN, but places.tsv has {count[file]} lines `stand-in` for this file. Each one needs its line, else it is not counted')


def instructions(b, base):                             # -> [(address, text)], by llvm-objdump: the bytes are put into a small object file first
    import tempfile
    head = struct.pack('<HHIIIHH', 0x14c, 1, 0, 60 + len(b), 0, 0, 0) + struct.pack('<8sIIIIIIHHI', b'.text', 0, 0, len(b), 60, 0, 0, 0, 0, 0x60500020)
    with tempfile.NamedTemporaryFile(suffix='.obj') as f:
        f.write(head + b + struct.pack('<I', 4)); f.flush(); r = subprocess.run(['xcrun', 'llvm-objdump', '-d', '--no-show-raw-insn', '--x86-asm-syntax=intel', f.name], capture_output=True, text=True)
    if r.returncode: stop('llvm-objdump does not run: ' + r.stderr.strip())
    out = []
    for m in re.finditer(r'(?m)^\s*([0-9a-f]+):\s+(.*)$', r.stdout): out.append((int(m[1], 16) + base, ' '.join(re.sub(r'0x([0-9a-f]+) <[^>]*>', lambda q: f'{int(q[1], 16) + base & 0xffffffff:#x}', m[2]).split())))
    return out
def show(j, what):
    hit = [(v, o) for v in j.verdicts for o in [j.objects[v.file]] if v.name.lower().startswith('?' + what.lower() + '@') or what.lower() in (v.name.lower(), plain(v.name).lower(), f'{v.address or 0:#x}', f'{v.address or 0:x}', f'{v.address or 0:#010x}')]
    if not hit:
        try: a = int(what, 16)
        except ValueError: stop(f'{what}: no function of the sources that were read has this name, and it is no address')
        n = j.size.get(a, 0x40); print(f'no source for {a:#x} yet; the program ({n} bytes):'); [print(f'  {at:08x}  {t}') for at, t in instructions(j.p.read(a, n), a)]; return
    for v, o in hit:
        number, f = next((k, f) for k, F in o.functions.items() for f in F if v.name in [y.name for y in f[2]]); own = bytearray(o.sections[number].data[f[0]:f[1]]); links = o.links(number, f[0], f[1]); a = v.address or 0
        print(f'{v.word}  {v.name} in {v.file}: {v.text}')
        first = next((i for i, (p, q) in enumerate(zip(own, j.p.read(a, len(own)))) if p != q and not any(at <= i < at + 4 for at, _, _ in links)), len(own))
        fields = [(x, j.fields[x]) for x in j.at_fields if a <= x < a + max(len(own), j.size.get(a, 0))]
        for at, y, kind in links:                        # ours gets the addresses of the lists put in, so that right links read alike
            r = j.name_of(y, v.file); there = j.p.read(a + at, 4); add = unpack('i', own, at)[0]
            if r: to = r[0] + add
            elif y.section == number and f[0] <= (add if y.is_section else y.value) < f[1]: to = a - f[0] + add + (0 if y.is_section else y.value)      # inside this function: a table of jumps
            elif y.section > 0 and not o.sections[y.section].flags & 0x20 and (private(y.name) or y.is_section):             # a constant of the compiler: our name for it says nothing, so the place is the one that the program's function names, if the same contents stand there
                spot = add if y.is_section else y.value; t = o.around(y.section, spot); inner = t and spot - t[0] + (0 if y.is_section else add); x = o.sections[y.section]
                to = t and next((q for _, q in sorted((abs(p - a - at), q) for p, q in fields) if j.p.in_file(q - inner, 1) and not j.contents(o, v.file, y.section, t[0], t[1], q - inner, 1)[0] and not j.other_memory(x, q - inner)), None)
            else: to = None
            if to is not None: own[at:at + 4] = struct.pack('<I', (to - (a + at + 4 if kind == REL32 else 0)) & 0xffffffff)
            elif at < first and len(there) == 4 and not (y.section > 0 and (private(y.name) or y.is_section)): own[at:at + 4] = there      # a name without a place: not checked
        A = instructions(bytes(own), a); B = instructions(j.p.read(a, max(len(own), j.size.get(a, 0))), a) if a else []; tag = {}
        for at, y, _ in links: tag[max((x for x, _ in A if x <= a + at), default=a)] = y.name
        sm = difflib.SequenceMatcher(None, [re.sub(r'^(j\w+|loop\w*) 0x\w+$', r'\1', t) for _, t in A], [re.sub(r'^(j\w+|loop\w*) 0x\w+$', r'\1', t) for _, t in B], autojunk=False)
        print(f'  {"ours":62}  the program')
        for op, i, k, l, m in sm.get_opcodes():
            for q in range(max(k - i, m - l)):
                x = A[i + q] if i + q < k else None; y = B[l + q] if l + q < m else None; left = f'{x[0] - a:4x}  {x[1]}' + (f'  <{tag[x[0]]}>' if x[0] in tag else '') if x else ''
                print(f'{" " if op == "equal" else "|"} {left:62}  ' + (f'{y[0]:08x}  {y[1]}' if y else ''))


def write_unproven(j, some, weak, by_tables, hollow):
    """The places that rest on the lists alone, for whoever goes through them. A run over everything writes unproven-places.tsv, a run for some libraries a file of their own beside it: with fewer sources
    fewer places are proved. The file is put in place in one step, so several judges can run at once -> its path"""
    path = j.out / f'unproven-places{"." * bool(some)}{"+".join(some or [])}.tsv'; new = path.with_name(f'{path.name}.{os.getpid()}'); path.parent.mkdir(parents=True, exist_ok=True); names = {v.address: v.name for v in j.data + j.verdicts if v.word == 'MATCH'}; rows = []
    for (a, n), u in sorted({**weak, **by_tables}.items()):
        here = [(k, w) for m, _, k, w in j.places.rows.get(a, []) if m == n] or [('number' if a < 0x1000 else '-', '-')]; game = j.places.game.get(plain(n), (None,))[0] == a
        rows.append([f'{a:#010x}', n, here[0][0], ', '.join(w for _, w in here), 'function' if (a, n) in weak else 'table', str(len(u)), 'yes' if game else 'no', 'zeros' if (a, n) in hollow else 'nothing', ' '.join(f'{x:#x}:{names.get(x, "?")}' for x in sorted(u))])
    new.write_text('# Places that no byte of ours proves: only the lists say what stands there. Written by libs/tools/judge.py' + f' for {" ".join(some)} only' * bool(some) + '\n# game: the game\'s proved list (tools/xbox/places.tsv) has the same name at the same address: the game\'s own functions lead there too\n'
        + '# ours: zeros: a source of ours has a variable of zeros there under this name, and zeros are right in any empty memory; nothing: no matching source has this name there\n'
        + '\t'.join('address name kind listed led_by users game ours who_leads_there'.split()) + '\n' + ''.join('\t'.join(q) + '\n' for q in rows)); os.replace(new, path); return path.relative_to(ROOT)


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); p.add_argument('libraries', nargs='*', metavar='LIBRARY'); p.add_argument('-q', action='store_true'); p.add_argument('-v', action='store_true')
    p.add_argument('-d', metavar='NAME'); p.add_argument('--accept', action='store_true'); p.add_argument('--give-up', nargs='+', default=[], metavar='ADDRESS'); p.add_argument('--tree', default='libs/xbox'); A = p.parse_args()
    tree = (ROOT / A.tree).resolve(); os.nice(10); signal.signal(signal.SIGPIPE, signal.SIG_DFL)        # `| head` ends the run and is no error
    for q in (PROGRAM, WIBO, CL, ML, SCOPE, GAME, ADDRESSES, tree):
        if not q.exists(): stop(f'missing: {q}')
    if ROOT not in tree.parents: stop('--tree: the folder must lie in the project')
    for l in A.libraries:
        if l not in LIBRARIES: stop(f'{l}: no such library. They are {", ".join(LIBRARIES)}')
    if (A.accept or A.give_up) and (A.libraries or not A.accept): stop('--accept looks at everything, so it goes without a library; --give-up goes with --accept')
    libraries = [l for l in LIBRARIES if l in A.libraries or not A.libraries]; j = Judge(tree); files = j.run(libraries)
    if not files: stop('no source to judge')
    def broken():
        for f, words in j.broken: print(f'BUILD FAILED {f.relative_to(tree)}: ' + (next((l.strip() for l in words.splitlines() if 'error' in l.lower()), '') or ' '.join(words.split())[-300:]))
    if A.d: show(j, A.d); broken(); return int(bool(j.broken))
    weak = {k: u for k, u in j.open.items() if k not in j.proved}; by_tables = {k: u for k, u in j.by_tables.items() if k not in j.proved and k not in weak and k[0] is not None}; hollow = {(j.data[i].address, j.data[i].name) for i in j.empty if j.data[i].word == 'MATCH'}; unproven = write_unproven(j, A.libraries and libraries, weak, by_tables, hollow)
    # one line for each function and each variable
    line = lambda v: f'{v.word:9}  {f"{v.address:#010x}" if v.address is not None else "-":10}  {v.name}  {v.text}  [{v.file}]'; wrong = {(v.address, v.name) for v in j.data if v.word == 'DIFFERENT'}
    for v in j.verdicts + j.data:                       # a place is proved when a matching source of that very name stands there
        uses = j.uses.get(v.address, ()) if v.word == 'MATCH' and v in j.verdicts else (); alone = sum(u not in j.proved for u in uses); v = v._replace(text=v.text + f', {alone} by the list alone' * bool(alone) + ''.join(f', but {n} at {a:#x}, where it leads, is DIFFERENT' for a, n in sorted({*uses} & wrong)))
        if not (A.q and v.word in ('MATCH', 'INLINE', 'FROM GAME', *ABSENT.values())): print(line(v))
    if j.order and not A.q: print(*['ORDER      ' + t for t in j.order], sep='\n')
    if j.notes: print(*['NOTE       ' + t for t in j.notes], sep='\n')
    said = [(f, l) for f, o in j.objects.items() for l in dict.fromkeys(o.said)]; usual = lambda l: re.search(r'C4731|C4799', l) and not A.v        # what the compiler says to a source that it takes all the same
    for f, l in said:
        if not usual(l): print(f'WARNING    {f}: {l}')
    if any(usual(l) for _, l in said): print('WARNING    ' + ', '.join(f'{n} times {what}' for w, what in (('C4731', 'C4731 (a block of assembly changes ebp)'), ('C4799', 'C4799 (a function with MMX ends without emms)')) for n in [sum(w in l for _, l in said)] if n) + ': usual with hand-written assembly; -v names the places')
    # the sums
    covered = {b for a, e in j.done.items() for b in j.inside(a, e)} | {*j.done}; joined = []
    for a, e in sorted(j.done.items()): joined[-1:] = [(joined[-1][0], max(e, joined[-1][1]))] if joined and a <= joined[-1][1] else joined[-1:] + [(a, e)]
    def under(a, n): i = bisect.bisect_right(joined, (a, 1 << 32)) - 1; return i >= 0 and a + n <= joined[i][1]                # do these bytes of the program lie under matching functions of ours?
    # a line with 0 bytes takes a function out of the count only where a matching function of ours covers it. Everywhere else it counts, as one that does not match
    aside = {a for a, (n, kind, l) in j.places.borders.items() if kind == 'function' and not n and a in j.listed and l in libraries}; hidden = {a for a in aside if not under(a, 1)}
    lies = lambda x: any(b <= x < b + j.size[b] for b in j.starts[max(bisect.bisect_right(j.starts, x) - 1, 0):][:1])
    for a in sorted(hidden): print(f'NOTE       {a:#010x}: borders.tsv has 0 bytes for this function of functions.tsv, but no matching function of ours covers it. So it counts, as one that does not match')
    written = {v.address for v in j.verdicts}; print()
    total = collections.Counter(); raw = {}
    for l in libraries:
        mine = [a for a in j.starts if j.library[a] == l]; more = [a for a in hidden if j.library[a] == l]; old = [a for a in j.at_listed if j.library[a] == l]; right = [a for a in old if under(a, j.listed[a])]; raw[l] = len(right), len(old), sum(j.listed[a] for a in right), sum(j.listed[a] for a in old); got = [a for a in mine if a in covered]; words = collections.Counter(v.word for v in j.verdicts if v.file.split('/')[0] == l); d = {v.address for v in j.data if v.word == 'MATCH' and v.file.split('/')[0] == l}
        missing = sum(k == 'function' and a not in written for a, rows in j.places.rows.items() for _, _, k, w in rows if w.startswith(l + '/')); c = dict(functions=len(mine) + len(more), got=len(got), bytes=sum(j.size[a] for a in mine) + len({x for a in more for x in range(a, a + j.listed[a]) if not lies(x)} | {x for x in j.gone if j.library[j.at_listed[bisect.bisect_right(j.at_listed, x) - 1]] == l}), right=sum(j.size[a] for a in got)); total.update(c)
        print(f'{l:8} {c["got"]} of {c["functions"]} functions match, {c["right"]:,} of {c["bytes"]:,} bytes; {words["EQUAL BUT"]} equal but, {words["DIFFERENT"]} different, {words["NO PLACE"]} without a place, {missing} in the list but not written; {len(d)} variables or tables right' + ''.join(f', {n} {what}' for k, what in (('STAND-IN', 'for the compiler only'), ('LEFT OUT', 'left out by the linker')) for n in [words[k]] if n))
    print(f'{"total":8} {total["got"]} of {total["functions"]} functions match, {total["right"]:,} of {total["bytes"]:,} bytes ({100 * total["right"] / total["bytes"]:.2f}%); {len(files)} files')
    R = [sum(q[i] for q in raw.values()) for i in range(4)]; print(f'listed   {R[0]} of {R[1]} functions, {R[2]:,} of {R[3]:,} bytes: the same matches counted by functions.tsv as it is, without borders.tsv' + (' (' + ', '.join(f'{l} {q[0]} of {q[1]}' for l, q in raw.items()) + ')') * (len(raw) > 1))
    once = [k for k, u in weak.items() if len(u) == 1]
    empty = lambda K: sum(k in hollow for k in K); why = lambda K: ' and '.join(q for n, q in ((empty(K), f'{empty(K)} because they are variables of zeros (our sources have them there under that very name, but zeros are right in any empty memory)'), (len(K) - empty(K), f'{len(K) - empty(K)} because no matching source has that name there')) if n)
    print(f'links    {j.tally["links"]} in the matching functions, all right by the lists' + f'. In assembly files functions lead into each other at {j.tally["inside"]} more place{"s" * (j.tally["inside"] != 1)}, which the assembler filled in without a link: right too' * bool(j.tally['inside'])
        + f'. {len(weak)} places they lead to rest on the lists alone' + f', {why(weak)}' * bool(weak) + (f'. {len(once)} of the {len(weak)} are used by one function only, so nothing else speaks for them' if weak else '')
        + f'. {len(by_tables)} more places rest on the lists alone to which only our tables lead' + f' ({empty(by_tables)} of them such variables of zeros)' * bool(by_tables) + f'. All of them: {unproven}')
    if j.tally['shared']: print(f'names    {j.tally["shared"]} of these links lead to a place with several names, where the linker kept one of several equal things. The bytes cannot tell which of them a source should name there')
    if A.v: print(*[f'         {a:#010x} {n}: {len(u)} user{"s" * (len(u) != 1)}' for (a, n), u in sorted(weak.items())], sep='\n')
    listed = [(at, j.used[at]) for at in sorted(j.used) if at in j.places.typed]
    if listed: print(f'numbers  {sum(n for _, n in listed)} bytes at {len(listed)} place{"s" * (len(listed) != 1)} stand in the sources as numbers and pass only because as-numbers.tsv says why: ' + ', '.join(f'{at:#x} ({n}, {j.places.typed[at][1]})' for at, n in listed))
    for word, what in (('STAND-IN', 'in the sources that the program does not have, for the compiler\'s sake only'), ('LEFT OUT', 'of the public sources that the linker left out')):
        F = [v for v in j.verdicts if v.word == word]; D = [v for v in j.data if v.word == word]; where = collections.Counter(v.file for v in F + D)
        if F or D: print(f'{word.lower():8} {len(F)} function{"s" * (len(F) != 1)} ({sum(v.size for v in F):,} bytes)' + f' and {len(D)} variable{"s" * (len(D) != 1)}' * bool(D) + f' {what}, counted nowhere above: ' + (', '.join(f'{v.name} [{v.file}]' for v in F + D) if word == 'STAND-IN' else ', '.join(f'{f} {n}' for f, n in sorted(where.items()))))
        if word == 'STAND-IN' and j.dropped: print(f'stand-in {len(j.dropped)} stand{"s" * (len(j.dropped) == 1)} in the source only, our compiler leaves it out itself: ' + ', '.join(f'{n} [{f}]' for n, f in j.dropped))
    own = [f.relative_to(tree) for f in files if j.settings(f)[1]]; way = {f.relative_to(tree): W for f in files if f.suffix != '.asm' for W in [list(dict.fromkeys(' '.join(w.split()) for _, text in j.reached(f) for w in re.findall(r'(?m)^\s*#\s*pragma\s+optimize\s*\((.*?)\)', text)))] if W}
    if own or way: print('settings ' + '. '.join([f'{len(own)} file{"s have their" if len(own) != 1 else " has its"} own: ' + ', '.join(f'{f} ({" ".join(j.settings(tree / f)[0])})' for f in own)] * bool(own) + [f'{len(way)} change them on the way, by #pragma optimize: ' + ', '.join(f'{f} ({"; ".join(W)})' for f, W in way.items())] * bool(way)))
    lines = {a: q for a, q in j.places.borders.items() if q[2] in libraries}
    if lines:
        rest = {a for a in j.done if a in lines and a not in j.seen}; useless = {a for a in lines if a in j.needless}; gone = sum(j.library.get(a) in libraries for x in j.gone for a in [j.at_listed[bisect.bisect_right(j.at_listed, x) - 1]])
        added = [a for a, (n, kind, _) in lines.items() if kind == 'function' and n and a not in j.listed]
        print(f'borders  {len(rest) + len(j.rested)} lengths are right by borders.tsv alone: {len(rest)} functions, {len(j.rested)} tables or texts. {len(added)} lines add a function that functions.tsv does not have. {len(aside)} lines with 0 bytes say that functions.tsv has a function too many; {len(aside - hidden)} of them lie under a matching function of ours and are out of the count, {len(hidden)} do not and stay in it'
            + f'. {gone} bytes that functions.tsv counts belong to no function with these lines; they are in the count, as bytes that do not match' * bool(gone) + f'. {len(useless)} lines change nothing and can go (-v names them)' * bool(useless))
        if A.v: print(*[f'         {a:#010x} {n} bytes, {kind} ({l})' + ', changes nothing' * (a in useless) + ', counts all the same' * (a in hidden) for a, (n, kind, l) in sorted(lines.items())], sep='\n')
    # what must not be
    others = [t for t, who in j.faults if not who & {*libraries, 'include'} and A.libraries]; faults = [t for t, _ in j.faults if t not in others]
    for t in others: print(f'NOTE       not in the libraries looked at: {t}')
    broken()
    for t in faults: print(f'FAULT      {t}')
    lst = tree / 'matched.txt'; before = j.accepted; now, lost, waived = j.against_accepted(libraries, {int(a, 16) for a in A.give_up}); new = [k for k in now if k not in before]
    for k in lost: print(f'LOST       {k[0]:#010x}  {before[k][1]} ({k[1]}, {before[k][0]}): it matched before (matched.txt)' + (f' with {before[k][2]} bytes, now with {now[k][2]}' if k in now else ''))
    for v in j.data:                                    # a table that is not equal makes no function DIFFERENT, so it must be heard here
        if v.word == 'DIFFERENT' and v.address not in waived: print(f'WRONG      {v.address:#010x}  {v.name}: a variable or table that is DIFFERENT. Mend it or take it out of the source' + '; if it must wait: --accept --give-up ' + f'{v.address:#x}')
    held = sorted({(v.address, v.file.split('/')[0], v.name) for v in j.data if v.word == 'DIFFERENT' and v.address in waived}); wrong = any(v.word == 'DIFFERENT' and v.address not in waived for v in j.data)
    if held: print(f'given up {len(held)} variable{"s" * (len(held) != 1)} or tables are DIFFERENT and wait by matched.txt\'s list: ' + ', '.join(f'{a:#x} {n}' for a, _, n in held))
    if not lst.exists(): print('LOST       matched.txt is not there, so nobody can say what is lost. Bring it back; for a new beginning put an empty file there')
    bad = bool(j.broken or faults or lost or wrong or not lst.exists())
    if A.accept and bad: print('--accept: NOTHING WAS WRITTEN, because of the lines BUILD FAILED, FAULT, LOST or WRONG above')
    elif A.accept:
        lst.write_text('# What matched in the last accepted run: address, kind, library, name, bytes. Written by judge.py --accept only; a later run in which one of these is gone or shorter ends with LOST\n' + ''.join(f'{a:#010x} {k} {l} {n} {size}\n' for (a, k), (l, n, size) in sorted(now.items()))
            + ''.join(f'given-up {a:#010x} data {l} {n}\n' for a, l, n in held))
        print(f'matched.txt: {len(before)} before, {len(new)} new, {len(set(before) - set(now))} given up, {len(now)} now')
    elif new: print(f'new      {len(new)} match that matched.txt does not have yet (judge.py --accept puts them in)')
    return int(bad)

if __name__ == '__main__': sys.exit(main())
