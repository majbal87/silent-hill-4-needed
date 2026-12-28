"""The judge of the PC program's library part: compiles libs/pc/<LIBRARY>/ and compares every function and every piece of data with Microsoft's own library file, byte for byte and link for link, and with the owner's program.
  python3 -I libs/tools/judge_pc.py                 everything
  python3 -I libs/tools/judge_pc.py D3DX8           these libraries only
  ... -q             only the lines that are no MATCH, and no list of what nobody has written        ... -v    also what the linker left out, and a line for every member
  ... -d <name or address>    our instructions beside Microsoft's (Xcode's llvm-objdump). Without a source: Microsoft's alone
  ... --accept       writes libs/pc/matched.txt from a clean run over everything. --give-up <member:name> takes one line out of it on purpose, or lets a piece of data wait that is not equal yet;
                     <member:whole> lets go that the member is equal as a whole
  ... --write-kit    writes libs/pc/kit-files.tsv anew: the checksums of the runtime's source and of the kit's headers, taken from the archive in which the kit came, not from the unpacked files
  ... --tree <folder>         a copy of libs/pc in its place (libs/tools/prove_judge_pc.py does that)
How it differs from the Xbox judge (judge.py): the library files are here (tools/link/libs.py knows them by size and checksum). A library file is a row of MEMBERS, the object files that Microsoft's compiler
made, with names, borders and links. So the truth is a member. Its pieces that are in the program stand in libs/pc/pieces.tsv, and each run first holds every line of that list against the program: bytes, and
where each link leads. Then a source of ours is compared with its member, and its bytes once more with the program.
What it reads
  libs/pc/<LIBRARY>/**/*.c *.cpp *.asm    our sources. The file's name says which member it stands for: d3dx8tex.cpp for d3dx8tex.obj
  libs/pc/<LIBRARY>/flags.txt             the settings for the library. A first line `// flags: ...` in a file (`; flags: ...` in assembly) takes their place for that file.
                                          /Yc without a name: the headers at the head of a file are compiled beforehand, as Microsoft did it for D3DX (the name of the last one is put behind it). It changes the order of the
                                          pieces in the object and nothing else
                                          A comment line `; editbin: /SECTION:.text,as` in assembly: EDITBIN.EXE sets the line on which a section stands (s: 64 bytes), where ml.exe has no word for it
  libs/pc/LIBCMT/from-kit.tsv             members whose source ships with the compiler: it is compiled from where it lies in the owner's kit (crt/src and nowhere else), and is not copied into libs/
  libs/pc/kit-files.tsv                   what the archive of the kit has in crt/src, file by file, and in the two folders of headers. Each run sees that what is counted as Microsoft's source is Microsoft's
  libs/pc/D3DX8/from-xbox.tsv             members whose source is one of libs/xbox/, unchanged
  libs/pc/<LIBRARY>/as-numbers.tsv        address, bytes, reason: code that a source of ours writes as numbers (_emit, db ...) because the assembler has no other way
  libs/pc/pieces.tsv, names.tsv           where the members' pieces, and the names that no member holds, stand in the program. The linker lays the pieces of a group member by member, in the order in which it took the members
                                          (the order of pieces.tsv), each on the first line behind the one in front of it. So every place can be worked out, also where equal bytes stand elsewhere too and where nothing leads
  libs/pc/taken.tsv                       members that the linker took although it kept nothing of them: something that it removed later asked for them, a member of these lists or, where the third column says so, the game's code.
                                          A link from sources needs those names too
  libs/pc/frames.tsv                      what else a linker sees of each member: names, links, lines, order, no byte of it. For a build without Microsoft's files (tools/link/complete.py --without). Held against the files line for line (frames.py)
  libs/pc/matched.txt                     what matched in the last accepted run
Verdicts
  MATCH      all bytes equal the member's and the program's, every link stands at the same place, is of the same kind and leads to the same name (or, where the compiler made the name, to equal contents)
  EQUAL BUT  all that, but something else is not the member's: another line (alignment), public in place of static, `inline` in place of a plain function ... Does not count
  DIFFERENT  something is not equal
  NOT THERE  the member has it in the program, our source for that member does not. One line for a file; with -v one for each
  LEFT OUT   the linker left it out of the program (-v). Compared too, counted apart
A member is `equal as a whole` if nothing that a linker reads of an object tells ours from the member (view): every piece matches, those that the linker left out too, in the member's order, and nothing more is there, no
variable without a value and no empty section either; it defines the same public names, those for plain numbers too, asks other files for the same names in the same order, and gives the linker the same orders (.drectve).
What only the records for the debugger say, and the names of static things, is not looked at. matched.txt keeps these members too. `But for the order`: the same, only that pieces which the linker left out, or which it puts into
different parts of the program, stand in another order in the object, or that an empty section is missing: no byte of a program can show that. Counted apart
Exit status: 0 the lists are true, every file compiled and has its member, nothing that matched before and no member that was equal as a whole is lost, and no piece of data is DIFFERENT (functions may be: they are work to do; but wrong data shows in no
function). 1 one of these is not so: a line BUILD FAILED, FAULT, LOST or WRONG says which. 2 nothing could be judged: wrong use, wrong program, a library file or the compiler missing."""
import sys; sys.dont_write_bytecode = True               # no __pycache__ among the sources
import os, re, signal, struct, hashlib, pathlib, argparse, shutil, subprocess, tarfile, threading, difflib, collections, concurrent.futures
ROOT = pathlib.Path(__file__).resolve().parents[2]
sys.path[:0] = [str(ROOT / 'libs/tools'), str(ROOT / 'tools/link'), str(ROOT / 'tools')]
import judge as xbox                                    # the Xbox judge: its reader of object files, its list of bytes that a source writes as numbers, its disassembler
import frames                                           # reads and checks frames.tsv
import libs as kit, coff                                # the PC proof's tools: where Microsoft's files lie and their checksums; the program, and its import table
from judge import table, stop, REL32, DIR32

TREE = ROOT / 'libs/pc'; OUT = ROOT / 'work/pc-libs/build'
PROGRAM, SHA = ROOT / 'work/sh4.exe', '1f846769ebc68f953bbe29936f9475b6f9facdef19abdeb404cf71c358f26833'          # a copy of `SILENT HILL 4.exe` that tools/setup.py makes
WIBO, CL, ML = ROOT / 'toolchain/wibo/wibo', ROOT / 'toolchain/msvc7.0/Bin/CL.EXE', ROOT / 'toolchain/msvc7.0/Bin/ML.EXE'; EDITBIN = ML.with_name('EDITBIN.EXE')
LIBRARIES = {'LIBCMT': 'libcmt.lib', 'D3DX8': 'd3dx8.lib', 'DINPUT8': 'dinput8.lib', 'DXGUID': 'dxguid.lib', 'STRMIIDS': 'strmiids.lib', 'UUID': 'uuid.lib'}
SOURCES, BESIDE = xbox.SOURCES, xbox.BESIDE
LISTS = 'from-kit.tsv', 'from-xbox.tsv'
KIT_FOLDERS = 'crt/src', 'include', 'PlatformSDK/Include'                                # the folders of the kit, seen from Vc7, from which from-kit.tsv compiles. Of the first kit-files.tsv has every file, of the others one sum
COMPILED = '.lib', '.obj', '.exp', '.res', '.tlb'                                        # what Microsoft made out of sources and left among them: nothing here reads it, and a build without Microsoft's library files must not even open it
# Where the pieces of these libraries stand in the program, group by group: from the begin of the first piece to the end of the last. Two groups are cut in two, because the linker had other libraries in between (strmbase.lib, which is made
# from the SDK's source, and the jumps to imported functions). Read off the program once; inside a stretch the linker's rule gives every place
STRETCHES = {'.text': ((0x575de0, 0x5aefb0), (0x5b54fc, 0x5b5a0b)), '.text$x': ((0x5b5ab2, 0x5b5de0),), '.rdata': ((0x5c9a08, 0x5d2594), (0x5d29cc, 0x5d2a8c)), '.rdata$r': ((0x5d2ad0, 0x5d2b58),), '.xdata$x': ((0x5d2d50, 0x5d3168),),
    '.data': ((0x6a2fa4, 0x6a7d74),), '.bss': ((0x13d5128, 0x13d61c8),), '.data1': ((0x13de000, 0x13de8e0),), '.CRT$XIC': ((0x5d502c, 0x5d503c),),
    **{g: ((a, a + 4),) for g, a in (('.rtc$IAA', 0x5d2b58), ('.rtc$IZZ', 0x5d2b5c), ('.rtc$TAA', 0x5d2b60), ('.rtc$TZZ', 0x5d2b64), ('.CRT$XCA', 0x5d5000), ('.CRT$XCAA', 0x5d5004), ('.CRT$XCZ', 0x5d5024), ('.CRT$XIA', 0x5d5028),
        ('.CRT$XIY', 0x5d503c), ('.CRT$XIZ', 0x5d5040), ('.CRT$XPA', 0x5d5044), ('.CRT$XPX', 0x5d5048), ('.CRT$XPZ', 0x5d504c), ('.CRT$XTA', 0x5d5050), ('.CRT$XTB', 0x5d5054), ('.CRT$XTZ', 0x5d5058))}}
KEEPS = {0: 'not shared', 1: 'a plain one (no second copy may be)', 2: 'an `inline` one or a constant (any copy will do)', 3: 'shared (any copy of the same size will do)', 4: 'shared (any equal copy will do)', 5: 'one that goes with another piece',
    6: 'shared (the largest copy stays)'}          # what the object says of a piece that several files may have
rel = lambda q: str(q.relative_to(ROOT) if ROOT in q.parents else q)
private = lambda name: name.startswith(('$', '.', '??_C@', '__real@', '__xmm@'))          # made by the compiler, or the name of a section: it says nothing, so the contents are compared


Item = collections.namedtuple('Item', 'section start end names')                         # one function, one variable, one table: a stretch of a section. names: the symbols at its start
class Object(xbox.Object):
    """An object file as the linker sees it"""
    def __init__(s, b):
        super().__init__(b); s.typed = {}; s.pieces = []; s.of = {}; s.code = set()          # code: the numbers of the sections that hold instructions
        s.orders = b' '.join(x.data for x in s.sections[1:] if x.name == '.drectve').decode('latin1').split()          # what the object tells the linker: `take uuid.lib too`
        for x in s.sections[1:]:
            if not x.size or x.flags & 0xa00 or x.name.startswith('.debug'): continue        # notes for the linker and the debugger are no program
            at = collections.defaultdict(list); names = [y for y in s.symbols if y and y.section == x.number and not y.is_section and y.storage in (2, 3)]; code = bool(x.flags & 0x20) and (any(y.type == 0x20 for y in names) or all(private(y.name) for y in names))          # dinput8.lib keeps tables among the code
            if code: s.code.add(x.number)
            for y in names:
                if (y.type == 0x20 or not code) and y.value < x.size: at[y.value].append(y)
            starts = sorted({0, *at}) + [x.size]; s.of[x.number] = [Item(x.number, a, e, tuple(at[a])) for a, e in zip(starts, starts[1:])]; s.pieces.append(x)
        s.common = {y.name: y.value for y in s.symbols if y and y.section == 0 and y.storage == 2 and y.value}          # `int x;` without a value: the linker gives it its room
        public = [y for y in s.symbols if y and y.storage == 2 and not y.is_section and y.section and not (y.section > 0 and s.sections[y.section].flags & 0xa00)]; s.inner = collections.defaultdict(list)
        for y in public:                                 # inner: the public names that stand inside a piece and begin nothing, a label in assembly. loose: those outside of all pieces, above all plain numbers with a name (`__except_list equ 0`)
            f = s.item(y.section, y.value)
            if f and y not in f.names: s.inner[f].append((y.name, y.value - f.start))
        s.loose = {y.name: f'the number {y.value:#x}' if y.section == -1 else f'{s.sections[y.section].name}+{y.value:#x}' for y in public if not s.item(y.section, y.value)}
        s.asks = [y.name + (f' (or {s.symbols[y.weak].name})' if y.weak is not None and s.symbols[y.weak] else '') for y in s.symbols if y and y.section == 0 and y.storage in (2, 105) and not y.value]
        s.empty = [(x.name, x.flags) for x in s.sections[1:] if not x.size and not x.flags & 0xa00 and not x.name.startswith('.debug')]          # sections without a byte: the linker lays what follows on their line all the same
    def item(s, number, at): return next((f for f in s.of.get(number, ()) if f.start <= at < f.end), None)
    def group(s, x):                                     # how a section finds its counterpart in another object: a shared one by its name, a file's own block by its group
        n = [y.name for f in s.of[x.number][:1] for y in f.names]; return (x.name, n[0] if n and not n[0].startswith(('$', '.')) else '$') if x.flags & 0x1000 else (x.name, '')
def view(o, pieces):
    """Everything that a linker reads of an object, so that two can be compared. pieces: the object's pieces in the order in which they are to be looked at; a link from one piece to another is told by the other's place in that
    order. Left out is what says nothing to a linker: the names of static things, the records for the debugger, how the sections are numbered"""
    place = {x.number: i for i, x in enumerate(pieces)}; out = []
    def to(x, at, k): y = o.symbols[k]; add = struct.unpack_from('<i', x.data, at)[0]; return (place.get(y.section), y.value + add) if y.section > 0 else (y.name, y.section, y.value, add)
    for x in pieces:
        n = next((y.name for f in o.of[x.number] for y in f.names if not private(y.name)), x.name); b = bytearray(b'' if x.flags & 0x80 else x.data)
        for at, _, _ in x.links: b[at:at + 4] = bytes(4)
        out += [(f'the size, the flags or the rule for copies of {n}', x.name, x.size, x.flags, x.rule[0], place.get(x.rule[1])), (f'the public names in {n}', sorted((y.value, y.name, y.type) for y in o.symbols if y and y.section == x.number and y.storage == 2 and not y.is_section)),
            (f'the bytes of {n}', bytes(b)), (f'the links of {n}', [(at, kind, to(x, at, k)) for at, k, kind in x.links])]
    return out + [('what it asks other files for', [(y.name, y.section, y.value, y.storage, o.symbols[y.weak].name if y.weak is not None else '') for y in o.symbols if y and y.section <= 0 and y.storage in (2, 105)]), ('its orders to the linker', o.orders)]
def says(item, x):                                      # the name of an item for the reader
    n = [y.name for y in item.names if not private(y.name)] or [y.name for y in item.names]; return n[0] if n else f'{x.name}+{item.start:#x}'


def typed(o, listing):
    """Which bytes of the code a C or C++ source writes as numbers (_emit), by the listing that the compiler writes with the object -> {number of a section: [(start, end)]}, or None where the two do not go
    together. As Judge.typed in judge.py, which does not know the parts that the compiler puts into .text$x for exceptions: they are passed over here, and a number in one gives None"""
    begin = {y.name: y for y in o.symbols if y and y.section > 0 and y.type == 0x20 and not y.is_section}; tables = {*re.findall(r'BYTE PTR (\$L\d+)\[', listing)}; found = collections.defaultdict(list); here = False; table = apart = False; shift = None
    for l in listing.split('\n'):
        proc = re.match(r'(\S+)\s+(PROC|ENDP)\b', l); part = re.match(r'(\S+)\s+(SEGMENT|ENDS)\b', l); label = re.match(r'(\$\S+):', l); row = re.match(r'  ([0-9a-f]{5,})\t([0-9a-f]{2})[0-9a-f ]*(?:\t+ ?(\w+))?', l)
        if proc: here = proc[2] == 'PROC' and begin.get(proc[1]); table = False; shift = None
        elif part: apart = part[2] == 'SEGMENT' and part[1].lower() == 'text$x'
        elif label: table = label[1] in tables
        elif row:
            number = row[3] == 'DB' and not table
            if apart or not here:
                if number or here is False and not apart: return None
                continue
            if shift is None: shift = here.value - int(row[1], 16)
            at = shift + int(row[1], 16)
            if row[3] != 'DD' and o.sections[here.section].data[at:at + 1] != bytes([int(row[2], 16)]): return None
            if number: found[here.section].append((at, at + 1))
    out = {}
    for number, L in found.items():
        for a, e in sorted(L): Q = out.setdefault(number, []); Q[-1:] = [(Q[-1][0], max(e, Q[-1][1]))] if Q and a <= Q[-1][1] else Q[-1:] + [(a, e)]
    return out


class Truth:
    """The members of one library that are in the program, and where their pieces stand there"""
    def __init__(s, library, path): s.library = library; s.at = {}; s.how = {}; s.objects = {}; s.path = path; s.b = path.read_bytes(); s.where = collections.defaultdict(list); s.of_member = collections.defaultdict(list)
    def load(s, names):
        for n, d, off in kit.members(s.b): s.where[n.replace('\\', '/').split('/')[-1].lower()].append((n, d))
        for m in names:
            for n, d in s.where.get(m.lower(), ()):
                try: o = Object(d)
                except (ValueError, struct.error): continue
                if all(k <= len(o.sections) - 1 and (o.sections[k].name, o.sections[k].size) == (g, z) for k, g, z in names[m]): s.objects[m] = o; break


class Judge:
    def __init__(s, tree):
        s.tree = tree; s.out = OUT / ('' if tree == TREE else 'tree-' + re.sub(r'\W+', '-', str(tree.relative_to(ROOT)))); s.faults = []; s.notes = []; s.rows = []; s.truth = {}; s.mine = {}; s.broken = []; s.held = 0; s.led = 0; s.own = 0; s.lock = threading.Lock()
        b = PROGRAM.read_bytes()
        if hashlib.sha256(b).hexdigest() != SHA: stop(f'{PROGRAM}: not the program this work is made from (SHA-256 {hashlib.sha256(b).hexdigest()})')
        s.p = coff.Exe(); s.imports = {a: (d, n if n else h) for d, F in coff.imports(s.p, coff.IMPDIR) for n, h, a, _ in F}
        roots = kit.roots(); s.kit = roots.get(kit.VS); s.sdk = roots.get(kit.DX); s.crt = s.kit and s.kit / 'Vc7/crt/src'
        for l, f in LIBRARIES.items():
            prod, sub, size, digest, _ = kit.FILES[f]; q = kit.member(roots[prod] / sub, f) if prod in roots else None
            if q is None: stop(f'{f} is not there. python3 -I tools/link/libs.py says where it belongs')
            if q.stat().st_size != size or kit.sha(q) != digest: stop(f'{rel(q)}: another file than the one the game was linked with')
            s.truth[l] = Truth(l, q)
        s.lists()
        lst = tree / 'matched.txt'; s.lines = [l.split('\t') for l in (lst.read_text().splitlines() if lst.exists() else []) if l and l[0] != '#']
        s.accepted = {tuple(q[:4]): int(q[4]) for q in s.lines if len(q) > 4 and q[0] in LIBRARIES}; s.waived = {tuple(q[1:4]) for q in s.lines if q[0] == 'given-up'}; s.sound = {tuple(q[1:3]) for q in s.lines if q[0] == 'whole'}          # sound: the members that were equal as a whole
    def fault(s, text, library=None): s.faults.append((text, library))

    # ---- the lists against the library files and the program
    def lists(s):
        L = collections.defaultdict(lambda: collections.defaultdict(list)); rows = []
        for i, q in table(s.tree / 'pieces.tsv'):
            try: l, m, k, g, z, a, how, name = q; k, z, a = int(k), int(z), int(a, 16); assert l in LIBRARIES and how in ('own', 'shared')
            except (ValueError, AssertionError): s.fault(f'pieces.tsv line {i}: must be library, member, number, group, bytes, address, own or shared, name, with tabs between them'); continue
            L[l][m].append((k, g, z)); rows.append((i, l, m, k, g, z, a, how, name))
        s.names = {}
        listed = {}; led = collections.Counter(); taken = {}
        for i, q in table(s.tree / 'names.tsv'):
            try: a, n = int(q[1], 16), int(q[2])
            except (IndexError, ValueError): s.fault(f'names.tsv line {i}: must be a name, its address, and how many links lead there'); continue
            if q[0] in s.names: s.fault(f'names.tsv line {i}: {q[0]} stands there twice')
            s.names[q[0]] = a; listed[q[0]] = i, n
        for i, q in table(s.tree / 'taken.tsv'):
            if len(q) < 2 or q[0] not in LIBRARIES or q[1] in L[q[0]]: s.fault(f'taken.tsv line {i}: must be a library and a member that has no line in pieces.tsv, and stands here once'); continue
            L[q[0]][q[1]] = []; taken[q[0], q[1]] = i, q[2:3] != []
        for l, t in s.truth.items():
            t.load(L[l])
            for m in L[l]:
                if m not in t.objects: s.fault(f'{"pieces" if L[l][m] else "taken"}.tsv: {LIBRARIES[l]} has no member {m}' + ' with these sections' * bool(L[l][m]), l)
        s.public = {}; own = []
        for i, l, m, k, g, z, a, how, name in rows:
            t = s.truth[l]; o = t.objects.get(m)
            if o is None: continue
            if (m, k) in t.at: s.fault(f'pieces.tsv line {i}: section {k} of {m} stands there twice', l)
            t.at[m, k] = a; t.how[m, k] = how; t.of_member[m].append(k)
            if how == 'own': own.append((a, a + z, f'{m} {name}'))
            for y in o.symbols:
                if y and y.section == k and y.storage == 2 and not y.is_section:
                    if s.public.setdefault(y.name, a + y.value) != a + y.value: s.fault(f'pieces.tsv line {i}: {y.name} is at {a + y.value:#x} here, but another line has it at {s.public[y.name]:#x}', l)
        s.own = sum(b - a for a, b, _ in own); s.places(rows)
        # a member that the linker took and of which it kept nothing: some other member that it took must ask for a name of it. (Whether the game's code does, only a link can say: tools/link/complete.py looks)
        asked = set(); todo = [(l, m) for l, t in s.truth.items() for m in t.objects if (l, m) not in taken or taken[l, m][1]]; wait = {k for k in taken if not taken[k][1] and k[1] in s.truth[k[0]].objects}
        while todo:
            for l, m in todo: asked.update(y.name for y in s.truth[l].objects[m].symbols if y and y.section == 0 and y.storage in (2, 105))
            todo = [(l, m) for l, m in wait if any(y and y.section > 0 and y.storage == 2 and y.name in asked for y in s.truth[l].objects[m].symbols)]; wait -= {*todo}
        for l, m in sorted(wait): s.fault(f'taken.tsv line {taken[l, m][0]}: no member of the lists asks for anything of {m}, so why did the linker take it? If the game\'s own code asks for it, a third column must say so', l)
        for (a, b, n), (c, d, w) in zip(sorted(own), sorted(own)[1:]):
            if c < b: s.fault(f'pieces.tsv: {n} ({a:#x} to {b:#x}) and {w} ({c:#x}) stand on the same bytes')
        # nothing may be left out of the list: in the two stretches of the libraries' code every byte belongs to a line, is filler, or is a jump that the linker made for an imported function (6 bytes)
        stubs = {a + i for a in (0x5ad4b2, 0x5ad4b8) for i in range(6)}
        for a, e in ((0x575de0, 0x5aefb0), (0x5b54fc, 0x5b5a10)):
            at = a
            for c, d, n in sorted(own) + [(e, e, 'the end')]:
                if not a <= c <= e: continue
                gap = [i for i in range(at, c) if i not in stubs and s.p.rd(i, 1) not in (b'\xcc', b'\x90', b'\0')]
                if gap: s.fault(f'pieces.tsv: {len(gap)} bytes of library code from {gap[0]:#x} on, in front of {n}, stand in no line')
                at = max(at, d)
        for i, l, m, k, g, z, a, how, name in rows:
            o = s.truth[l].objects.get(m)
            if o is None: continue
            x = o.sections[k]; s.held += 1; there = s.p.rdz(a, z); links = {at + i for at, _, _ in x.links for i in range(4)}; where = f'pieces.tsv line {i}, {m} {name} at {a:#x}'
            if x.flags & 0x80:
                if not any(va <= a and a + z <= va + vs for _, va, rs, ro, fl, vs in s.p.sec) or there.strip(b'\0'): s.fault(f'{where}: the program has no room without a value there', l)
                continue
            d = next((j for j in range(z) if j not in links and (j >= len(there) or there[j] != x.data[j])), None)
            if d is not None: s.fault(f'{where}: the program has other bytes there, first at +{d:#x}', l); continue
            for at, n, kind in x.links:
                y = o.symbols[n]; to = s.leads(a + at, there, at, x.data, kind); s.led += 1; want = s.place(l, m, o, y); led[y.name] += 1
                if want is None: s.fault(f'{where}: +{at:#x} leads to {y.name}, which has no place in the lists. The program goes to {to:#x}', l)
                elif want != to: s.fault(f'{where}: +{at:#x} leads to {y.name}, by the lists at {want:#x}, but the program goes to {to:#x}', l)
        for n, (i, k) in listed.items():
            if led[n] != k: s.fault(f'names.tsv line {i}: ' + (f'no link of a member leads to {n}, so the line must go' if not led[n] else f'{led[n]} links lead to {n}, not {k}'))
        for text, l in frames.check(s.tree / 'frames.tsv', s.truth): s.fault(text, l)
    def places(s, rows):
        """Does each piece stand where the linker must have put it? In each group it lays the members' sections one behind the other, in the order in which it took the members, each on the first line of its own kind (4, 8, 16 bytes ...)
        behind the one in front; a section without a byte moves the next one to its line too. So a wrong place shows even where the same bytes stand elsewhere, or only zeros, and a piece that is missing or called `shared` leaves a hole"""
        have = {(l, m, k): (i, z, a, name) for i, l, m, k, g, z, a, how, name in rows if how == 'own'}; order = list(dict.fromkeys((l, m) for _, l, m, *_ in rows)); groups = {g: [] for g in STRETCHES}; spots = {(a, z) for _, z, a, _ in have.values()}
        for i, l, m, k, g, z, a, how, name in rows:
            o = s.truth[l].objects.get(m); inside = any(b < a + z and a < e for S in STRETCHES.values() for b, e in S)
            if o and g not in STRETCHES: s.fault(f'pieces.tsv line {i}: the program has no pieces of these libraries in a group {g}', l)
            elif o and how == 'shared' and (a, z) not in spots and (inside or o.sections[k].rule[0] != 2): s.fault(f'pieces.tsv line {i}: {name} of {m} is `shared`, but no other member has a piece of its own with {z} bytes at {a:#x}' + (', and only one that many files may have can be the game\'s copy' if not inside else ', and the place is not in the game\'s part of the program') + '. So it is `own`, or the place is wrong', l)
        for l, m in order:
            for x in s.truth[l].objects[m].sections[1:] if m in s.truth[l].objects else ():
                if x.name in groups and not x.flags & 0xa00 and ((l, m, x.number) in have or not x.size): groups[x.name].append((l, m, x))
        for g, L in groups.items():
            S = [*STRETCHES[g]]; b, end = S.pop(0); at = last = b; front = 'the begin of the libraries\' part'
            for l, m, x in L:
                want = -(-at // x.align) * x.align if at != b else at
                if (l, m, x.number) not in have: at = want if at != b else at; continue
                i, z, a, name = have[l, m, x.number]
                if last == end and S: b, end = S.pop(0); want = b
                if a != want: s.fault(f'pieces.tsv line {i}: {name} of {m} cannot stand at {a:#x}. The linker lays it on the first line of {x.align} bytes behind {front}, and that is {want:#x} (or a piece in front of it is wrong or missing)', l); break          # what follows would only follow from it
                at = last = a + z; front = f'{name} of {m}'
            else:
                if last != end or S: s.fault(f'pieces.tsv: the pieces of {g} end at {last:#x}, and must end at {(S[-1][1] if S else end):#x}: some are missing')
    @staticmethod
    def leads(place, there, at, own, kind): v = struct.unpack_from('<I', there, at)[0]; return (v + (place + 4 if kind == REL32 else 0) - struct.unpack_from('<I', own, at)[0]) & 0xffffffff
    def place(s, l, m, o, y):
        """where the program has what a symbol of a member names, or None"""
        if y.section > 0: a = s.truth[l].at.get((m, y.section)); return s.public.get(y.name, s.names.get(y.name)) if a is None else a + y.value          # without a place of its own: the linker kept the copy of another file
        if y.section == -1: return y.value
        if y.name.startswith('__imp_'):
            f = xbox.plain(y.name[6:]); return next((a for a, (d, n) in s.imports.items() if n == f), None)
        if y.name in s.public: return s.public[y.name]
        if y.name in s.names: return s.names[y.name]
        return s.place(l, m, o, o.symbols[y.weak]) if y.weak is not None and o.symbols[y.weak] else None

    # ---- compiling
    def settings(s, file, library):
        first = (file.read_text('utf-8-sig', errors='replace').splitlines() or [''])[0]; m = re.match(r'\s*(?://|/\*|;)\s*flags:\s*(.*?)\s*(?:\*/)?\s*$', first)
        if m: return m[1].split()
        if file.suffix == '.asm': return ['/Cp']
        q = s.tree / library / 'flags.txt'
        if not q.is_file(): stop(f'{library}/flags.txt is missing')
        return ' '.join(l for l in q.read_text().splitlines() if not l.startswith('#')).split()
    def search(s, library, how):                         # where headers are looked for
        head = [s.kit / 'Vc7/include', s.kit / 'Vc7/PlatformSDK/Include']; own = [s.tree / library, s.tree / 'include']; box = ROOT / 'libs/xbox/D3DX8'
        return [q for q in ([s.crt, *head] if how == 'from-kit.tsv' else [s.tree / library, ROOT / 'libs/xbox' / library, *head] if how == 'from-xbox.tsv' else own + [s.crt, *head] if library == 'LIBCMT'
            else own + [box / d for d in ('', 'zlib', 'png', 'jpeg') if library == 'D3DX8'] + [s.sdk / 'include', *head]) if q.is_dir()]          # the headers of zlib, libpng and the JPEG library: those of the Xbox part, where ours has none of its own (segments.h)
    def compile(s, job):
        library, member, file, how, flags, shown = job; asm = file.suffix.lower() == '.asm'; out = s.out / library / (file.name if how == 'own' else f'{how[:-4]}-{file.name}'); out.parent.mkdir(parents=True, exist_ok=True)
        new = out.with_name(f'{out.name}.{os.getpid()}.obj'); lst, pch = new.with_suffix('.lst'), new.with_suffix('.pch'); folders = s.search(library, how); cwd = ROOT; words = ''; text = file.read_text('latin1')
        clean = {k: v for k, v in os.environ.items() if k.upper() not in ('CL', '_CL_', 'ML', 'INCLUDE', 'LIB')}          # settings that would come in unseen
        path = lambda q: os.path.relpath(q, cwd)
        def run(*command):                               # -> does the compiler, the assembler or EDITBIN say that all went well? What it says goes into words
            nonlocal words; r = subprocess.run([WIBO, *command], cwd=cwd, env=clean, capture_output=True, text=True, errors='replace', timeout=300); words = (r.stdout + r.stderr).strip() or f'no object, exit status {r.returncode}'; return not r.returncode and new.exists()
        try:
            if '/Yc' in flags:                           # /Yc alone: the headers with which the file begins, in front of its first own line, are compiled beforehand. cl.exe wants the name of the last one
                head = re.match(r'(?:[ \t]*(?:#(?:[^\n]*\\\n)*[^\n]*)?(?:\n|$))*', re.sub(r'/\*.*?\*/|//[^\n]*', '', text, flags=re.S))[0]; last = re.findall(r'(?m)^[ \t]*#[ \t]*include[ \t]*["<]([^">\n]+)', head); flags = [f'/Yc{last[-1]}' if q == '/Yc' else q for q in flags if q != '/Yc' or last]
            if any(q.startswith('/Yc') for q in flags): cwd = s.beside_pch(); flags = [*flags, f'/Fp{path(pch)}']
            if asm:
                words, b, listing, why = xbox.assemble(ML, flags, file, folders, [s.tree, ROOT / 'libs/xbox'], s.out, new)
                if b is None: return words
                new.write_bytes(b)
            elif not run(CL, '/nologo', '/c', *flags, '/FAcs', f'/Fa{path(lst)}', *[f'/I{path(q)}' for q in folders], f'/Fo{path(new)}', path(file)): return words
            o = Object(new.read_bytes()); o.typed = {}; o.why = ''
            if asm:
                o.typed = xbox.Judge.typed(None, o, listing, True) if listing else None; o.why = why; bare = o.bare
                orders = [w for l in re.findall(r'(?m)^; editbin: *(.*)$', text) for w in l.split()]; wrong = next((w for w in orders if not re.fullmatch(r'/SECTION:[.\w]+,a[1248pstx]', w)), None)
                if wrong: return f'error: `; editbin:` may only set the line of a section (/SECTION:.text,as), not {wrong}'
                if orders:
                    if not run(EDITBIN, '/nologo', *orders, path(new)) or 'error' in words.lower() or 'warning' in words.lower(): return f'error: EDITBIN {" ".join(orders)}: {words}'
                    listed, o = o.typed, Object(new.read_bytes()); o.typed = listed; o.why = why; o.bare = bare
            else: o.typed = typed(o, xbox.own_lines(lst))
            os.replace(new, out.with_name(out.name + '.obj')); return o
        except (subprocess.TimeoutExpired, ValueError, struct.error, OSError) as e: return str(e)
        finally: [q.unlink(missing_ok=True) for q in (new, lst, pch)]
    def kit_files(s):
        """Is what from-kit.tsv compiles Microsoft's? Each file of crt/src and the two folders of headers must be as kit-files.tsv has them, which was written from the archive -> {place seen from crt/src: small letters too}"""
        q = s.tree / 'kit-files.tsv'; files = {}; sums = {}
        if not q.exists(): s.fault('kit-files.tsv is not there. It belongs into every copy of libs/pc too; --write-kit writes it from the archive in which the kit came', 'LIBCMT'); return files
        for i, c in table(q):
            try: (files.__setitem__(c[1], (int(c[2]), c[3])) if c[0] == 'file' else sums.__setitem__(c[1], (int(c[2]), c[3]))); assert c[0] in ('file', 'folder')
            except (IndexError, ValueError, AssertionError): s.fault(f'kit-files.tsv line {i}: must be `file` or `folder`, its name, how many bytes or files, the checksum', 'LIBCMT')
        top = s.kit / 'Vc7'; here = dict(folder_files(top / KIT_FOLDERS[0]))
        for n in sorted({*files, *here}):
            if files.get(n) != here.get(n): s.fault(f'the kit\'s {KIT_FOLDERS[0]}/{n} ' + ('is not there' if n not in here else 'is no file of the archive in which the kit came' if n not in files else 'is not as it was in the archive in which the kit came') + ' (kit-files.tsv)', 'LIBCMT')
        for f in KIT_FOLDERS[1:]:
            now = folder_sum(folder_files(top / f))
            if sums.get(f) != now: s.fault(f'the kit\'s folder {f} is not as it was in the archive in which the kit came: it has {now[0]} files, by kit-files.tsv {sums.get(f, ("none",))[0]}, or one has other bytes', 'LIBCMT')
        return files
    def beside_pch(s):
        """The folder in which CL.EXE is started when it writes a precompiled header. It asks ADVAPI32.dll for a random number then, which wibo does not have; the project's stand-in (tools/link/advapi32.c) must lie
        where the compiler is started. Built once, in the folder of the objects"""
        with s.lock:
            d = OUT / f'pch-{hashlib.sha1(kit.ADVAPI.read_bytes()).hexdigest()[:8]}'; dll = d / 'ADVAPI32.dll'
            if not dll.exists():
                own = d / str(os.getpid()); own.mkdir(parents=True, exist_ok=True); names = 'CryptAcquireContextA=_CryptAcquireContextA@20', 'CryptGenRandom=_CryptGenRandom@12', 'CryptReleaseContext=_CryptReleaseContext@8'
                for command in ([CL, '/nologo', '/c', '/O1', '/Foadvapi32.obj', os.path.relpath(kit.ADVAPI, own)], [CL.with_name('LINK.EXE'), '/NOLOGO', '/DLL', '/NOENTRY', '/NODEFAULTLIB', *[f'/EXPORT:{n}' for n in names], '/OUT:ADVAPI32.dll', 'advapi32.obj']):
                    r = subprocess.run([WIBO, *command], cwd=own, capture_output=True, text=True, errors='replace')
                    if r.returncode: stop('the stand-in ADVAPI32.dll (tools/link/advapi32.c) could not be built: ' + (r.stdout + r.stderr).strip()[-300:])
                os.replace(own / 'ADVAPI32.dll', dll); shutil.rmtree(own, ignore_errors=True)
            return d
    def jobs(s, libraries):
        """-> [(library, member, file, how, settings, the name to show)], one for each source"""
        out = []; have = {}
        def add(l, member, file, how, flags, shown):
            t = s.truth[l]; m = next((m for m in t.objects if m.lower() == member.lower()), None)
            if m is None: s.fault(f'{shown}: no member {member} of {LIBRARIES[l]} is in the program' + ('. The library has one, but the linker did not take it' if member.lower() in t.where else ''), l); return
            if (l, m) in have: s.fault(f'{shown}: {m} has a source already, {have[l, m]}', l); return
            have[l, m] = shown; out.append((l, m, file, how, flags, shown))
        for q in sorted(s.tree.iterdir()):
            if not q.name.startswith('.') and (q.name not in [*LIBRARIES, 'include'] if q.is_dir() else q.suffix not in BESIDE): s.fault(f'{q.name}: is no library, so nothing looked at it')
        for f in sorted((s.tree / 'include').rglob('*')) if (s.tree / 'include').is_dir() else []:
            if f.is_file() and not f.name.startswith('.') and f.suffix not in BESIDE: s.fault(f'{f.relative_to(s.tree)}: nothing looked at it. Sources lie in the folder of a library')
        for f in sorted(s.tree.rglob('*')):              # a source that a dot hides
            hidden = next((q for q in f.relative_to(s.tree).parts if q.startswith('.')), None)
            if hidden and hidden != '.git' and f.suffix in SOURCES and f.is_file(): s.fault(f'{f.relative_to(s.tree)}: nothing looked at it, because {hidden} begins with a dot')
        for l in libraries:
            for f in sorted((s.tree / l).rglob('*')) if (s.tree / l).is_dir() else []:
                if not f.is_file() or any(q.startswith('.') for q in f.relative_to(s.tree).parts): continue
                shown = str(f.relative_to(s.tree))
                if f.suffix in SOURCES:
                    for i, text in enumerate(f.read_text(errors='replace').splitlines()[1:], 2):
                        if re.match(r'\s*(?://|/\*|;)\s*flags:', text): s.fault(f'{shown} line {i}: settings count only in the first line, so these were not used', l)
                    add(l, f.stem + '.obj', f, 'own', s.settings(f, l), shown)
                elif f.suffix not in BESIDE: s.fault(f'{shown}: nothing looked at it. Sources end with {", ".join(SOURCES)}, what goes with them ends with {", ".join(BESIDE)}', l)
            for how in LISTS:
                q = s.tree / l / how; words = {}; top = (s.crt if how == LISTS[0] else ROOT / 'libs/xbox' / l); known = s.kit_files() if q.exists() and how == LISTS[0] and top is not None and top.is_dir() else None
                if q.exists() and (top is None or not top.is_dir()): stop(f'{l}/{how} needs {top or "the runtime source of Visual Studio .NET 2002 (Vc7/crt/src)"}, which is not there')
                for i, c in table(q):
                    if c[0] == 'settings' and len(c) == 3:
                        words[c[1]] = c[2].split(); bad = [w for w in words[c[1]] if not re.match(r'[-/](?!FI|I|Yc|Yu|Fp|Tc|Tp|link)', w)]
                        if bad: s.fault(f'{l}/{how} line {i}: {bad[0]} takes in something else than the source that the line of the member names', l)
                        continue
                    if c[0] == 'none' and len(c) >= 3: continue          # a member without a source: written down for the reader
                    if c[0] != 'member' or len(c) != 5 or c[3] not in words: s.fault(f'{l}/{how} line {i}: must be `settings`, a word, the settings; or `member`, its name, the source, the word for its settings, equal or not equal; or `none`, a member, why', l); continue
                    f = top / c[2]; way = c[2].split('/')
                    if '' in way or '.' in way or '..' in way or '\\' in c[2]: s.fault(f'{l}/{how} line {i}: {c[2]} is no place seen from {rel(top)}, and this list takes files from there only', l); continue
                    if not f.is_file(): s.fault(f'{l}/{how} line {i}: there is no {rel(f)}', l); continue
                    if known is not None and c[2] not in known: s.fault(f'{l}/{how} line {i}: {c[2]} is none of the files that the archive of the kit has in crt/src (kit-files.tsv, small and big letters as there), so it is not Microsoft\'s', l); continue
                    add(l, c[1], f, how, words[c[3]], f'{how[:-4]}: {c[2]}'); s.said[l, c[1].lower()] = c[4], f'{l}/{how} line {i}'
        return out

    # ---- comparing
    def goal(s, o, number, at, kind, k):
        """what a link leads to -> ('name', name, distance) | ('number', value) | ('in', section, offset)"""
        y = o.symbols[k]; add = struct.unpack_from('<i', o.sections[number].data, at)[0]
        if y.section > 0: return 'in', y.section, y.value + add
        return ('number', y.value + add) if y.section == -1 else ('name', y.name, add, y.value, o.symbols[y.weak].name if y.weak is not None and o.symbols[y.weak] else '')
    def same(s, o, f, w, g, seen, start=False):
        """Compares f, an item of our object o, with g, an item of the member w -> '' or what is not equal. seen: pairs that are equal or being looked at"""
        if (f, g) in seen: return seen[f, g]
        seen[f, g] = ''; x, z = o.sections[f.section], w.sections[g.section]; n = g.end - g.start
        def no(text): seen[f, g] = text; return text
        if f.end - f.start != n: return no(f'ours has {f.end - f.start} bytes, Microsoft\'s {n}')
        if bool(x.flags & 0x80) != bool(z.flags & 0x80): return no('has a value in one of the two only')
        if x.flags & 0x80: return ''
        A = {at - f.start: (k, kind) for at, k, kind in x.links if f.start <= at < f.end}; B = {at - g.start: (k, kind) for at, k, kind in z.links if g.start <= at < g.end}
        skip = {i for at in [*A, *B] for i in range(at, at + 4)}; d = next((i for i in range(n) if i not in skip and x.data[f.start + i] != z.data[g.start + i]), None)
        if d is not None: return no(f'first at +{d:#x}')
        for at in sorted({*A, *B}):
            here = f'+{at:#x}: '
            if at not in A or at not in B: return no(here + ('Microsoft\'s has a link there, ours a plain number' if at in B else 'ours has a link there, Microsoft\'s a plain number'))
            (k, kind), (q, kind2) = A[at], B[at]
            if kind != kind2: return no(here + 'the links are of two kinds')
            u, v = s.goal(o, f.section, f.start + at, kind, k), s.goal(w, g.section, g.start + at, kind, q); tell = lambda t, o_: f'{t[1]}{f"+{t[2]:#x}" * bool(t[2])}' if t[0] == 'name' else f'{t[1]:#x}' if t[0] == 'number' else (lambda i: f'{says(i, o_.sections[t[1]])}{f"+{t[2] - i.start:#x}" * (t[2] != i.start)}' if i else f'{o_.sections[t[1]].name}{t[2]:+#x}')(o_.item(t[1], t[2]))
            if 'in' not in (u[0], v[0]):
                if u != v: return no(here + (f'ours leads to {tell(u, o)}, Microsoft\'s to {tell(v, w)}' if u[:3] != v[:3] else f'{u[1]} has another room or another stand-in'))
                continue
            if u[0] != v[0]: return no(here + f'ours leads to {tell(u, o)}, Microsoft\'s to {tell(v, w)}' + ', which this file must define itself' * (v[0] == 'in' and tell(u, o) == tell(v, w)) + ', which another file defines' * (u[0] == 'in' and tell(u, o) == tell(v, w)))
            if u[1] == f.section and v[1] == g.section and f.start <= u[2] < f.end and g.start <= v[2] < g.end:          # inside the item itself: a jump, a table
                if u[2] - f.start != v[2] - g.start: return no(here + 'leads to another place inside it')
                continue
            i, j = o.item(u[1], u[2]), w.item(v[1], v[2])
            if not i or not j:
                if i or j or (o.sections[u[1]].name, u[2]) != (w.sections[v[1]].name, v[2]): return no(here + f'ours leads to {tell(u, o)}, Microsoft\'s to {tell(v, w)}')
                continue
            a, b = {y.name for y in i.names if not private(y.name)}, {y.name for y in j.names if not private(y.name)}
            if u[2] - i.start != v[2] - j.start or (a or b) and not a & b: return no(here + f'ours leads to {tell(u, o)}, Microsoft\'s to {tell(v, w)}')
            if not b:                                    # the compiler's own name: the contents speak
                t = s.same(o, i, w, j, seen)
                if t: return no(here + f'{tell(u, o)} is not Microsoft\'s {tell(v, w)}: {t}')
        return ''
    def percent(s, o, f, w, g, seen):
        def filled(o_, h):                               # links count by what they lead to
            b = bytearray(o_.sections[h.section].data[h.start:h.end])
            for at, k, kind in o_.sections[h.section].links:
                if h.start <= at < h.end:
                    t = s.goal(o_, h.section, at, kind, k); i = o_.item(t[1], t[2]) if t[0] == 'in' else None
                    word = t[:3] if t[0] == 'name' else t if t[0] == 'number' else ('inside', t[2] - h.start) if t[1] == h.section and h.start <= t[2] < h.end else ('name', says(i, o_.sections[t[1]]), t[2] - i.start) if i and any(not private(y.name) for y in i.names) else ('own', bytes(o_.sections[t[1]].data[i.start:i.end][:64]) if i else 0)
                    b[at - h.start:at - h.start + 4] = hashlib.md5(repr(word).encode()).digest()[:4]
            return bytes(b)
        return min(int(100 * difflib.SequenceMatcher(None, filled(o, f), filled(w, g), autojunk=False).ratio()), 99)
    def member(s, l, m, o, shown):
        """One source against its member -> a row for each item: (word, kind, name, address, bytes, text, is it in the program, whose copy)"""
        t = s.truth[l]; w = t.objects[m]; seen = {}; rows = []; mine = collections.defaultdict(list); used = set(); order = []; twin = {}; beside = []          # twin: {a section of the member: ours}. beside: what ours has inside a section that the member's does not have
        for x in o.pieces: mine[o.group(x)].append(x)
        for z in w.pieces:
            key = w.group(z); L = [x for x in mine[key] if x.number not in used]; a = t.at.get((m, z.number)); how = t.how.get((m, z.number), 'left out'); code = z.number in w.code
            if key[1] == '$':                            # a table or a part of a function that only the compiler names: the one that a link led to, else one with equal contents
                hit = next((f.section for (f, g), text in seen.items() if g.section == z.number and not text), None)
                x = o.sections[hit] if hit else next((x for x in L if len(o.of[x.number]) == len(w.of[z.number]) and not any(s.same(o, f, w, g, dict(seen)) for f, g in zip(o.of[x.number], w.of[z.number]))), None)
            else: x = L[0] if L else None
            if x: used.add(x.number); order.append((z.number, x.number, how)); twin[z.number] = x
            taken = set()
            for g in w.of[z.number]:
                name = says(g, z); n = g.end - g.start; at = None if a is None else a + g.start; kind = 'function' if code else 'data'
                if private(name) and kind == 'function' and g.names: name = f'{z.name} {name}'
                add = lambda word, text='': rows.append((word, kind, name, at, n, text, how))
                f = None
                if x:
                    names = {y.name for y in g.names if not private(y.name)}; F = o.of[x.number]
                    f = next((f for f in F if names & {y.name for y in f.names}), None) if names else next((f for f in F if f.start == g.start and f not in taken and not any(not private(y.name) for y in f.names)), None)
                if f is None: add('NOT THERE', 'our source does not have it'); continue
                taken.add(f); text = s.same(o, f, w, g, seen)
                if not text and f.start != g.start: text = f'it stands at +{f.start:#x} of its block, Microsoft\'s at +{g.start:#x}'
                if text: add('DIFFERENT', f'{s.percent(o, f, w, g, seen)}% equal; {text}' if not z.flags & 0x80 else text); continue
                but = []; kinds = lambda h, S: sorted((y.name, y.storage) for y in h.names if y and not private(y.name)); A, B = kinds(f, x), kinds(g, z)
                if A != B: but.append('; '.join(f'{p} is {"public" if q == 2 else "static"} here, {"static" if q == 2 else "public"} in the member' for p, q in A if (p, 5 - q) in B) or f'the names here are {", ".join(p for p, _ in A)}, in the member {", ".join(p for p, _ in B)}')
                A, B = {*o.inner.get(f, ())}, {*w.inner.get(g, ())}
                if A != B: but.append('; '.join(f'the public name {p} at +{q:#x} is {who} only' for L, who in ((A - B, 'here'), (B - A, 'in the member')) for p, q in sorted(L)))
                if x.rule[0] != z.rule[0]: but.append(f'to the linker it is {KEEPS.get(x.rule[0], x.rule[0])} here, {KEEPS.get(z.rule[0], z.rule[0])} in the member')
                if x.flags != z.flags: but.append(f'the compiler wants it on a line of {x.align} bytes, Microsoft\'s on one of {z.align}: the settings are others' if x.align != z.align else f'the section is of another kind ({x.flags:#x}, Microsoft\'s {z.flags:#x})')
                if at is not None and not z.flags & 0x80:       # once more with the program itself
                    there = s.p.rdz(at, n); links = {q + i for q, _, _ in x.links for i in range(4)}
                    if any(there[i] != x.data[f.start + i] for i in range(n) if f.start + i not in links): but.append('the program has other bytes there')
                if code:
                    linked = {q + i for q, _, _ in x.links for i in range(4)}
                    if o.typed is None: but.append(f'nobody can see whether it has bytes written as numbers: {o.why}' if o.why else 'has bytes written as numbers, and the listing does not show which ones' + xbox.BARE * o.bare)
                    for p, q in (o.typed or {}).get(x.number, ()):
                        p, q = max(p, f.start), min(q, f.end)
                        if p >= q or all(i in linked for i in range(p, q)): continue
                        spot = at and at + p - f.start; line = s.typed.get(spot)
                        if line and line[0] == q - p < 16: s.numbers[spot] = q - p; continue
                        but.append(f'{q - p} bytes at +{p - f.start:#x}' + f' ({spot:#x})' * bool(spot) + ' are written as numbers, so equal bytes prove nothing: the instruction must stand there by its name' + xbox.BARE * o.bare)
                add('EQUAL BUT' if but else 'MATCH', '; '.join(but))
            if x: beside += [(says(f, x), f.end - f.start) for f in o.of[x.number] if f not in taken]
        beside += [(n, z) for n, z in o.common.items() if n not in w.common]
        for name, size in w.common.items():
            at = s.names.get(name, s.public.get(name)); word = 'MATCH' if o.common.get(name) == size else 'NOT THERE' if name not in {*o.common, *(y.name for y in o.symbols if y and y.section > 0)} else 'DIFFERENT'
            rows.append((word, 'data', name, at, size, '' if word == 'MATCH' else f'a variable without a value, {size} bytes' + (f', ours {o.common.get(name)}' if name in o.common else ', which has a value here' if word == 'DIFFERENT' else ''), 'own' if name in s.names else 'shared' if at else 'left out'))          # shared: another member gives it its value
        # is the whole member right, as the linker needs it: every piece, in the same order, nothing more
        more = [x for x in o.pieces if x.number not in used and o.group(x) not in {w.group(z) for z in w.pieces}]; more += [x for x in o.pieces if x.number not in used and x not in more and x.flags & 0x1000 and o.group(x)[1] != '$']; more = [(o.group(x)[1] or x.name, x.size) for x in more] + beside; why = []; less = []; line = []          # why: what the program would show; less: only what the linker left out; line: the order alone, which no program shows
        if any(r[0] != 'MATCH' for r in rows if r[6] != 'left out'): why.append('not all pieces match')
        if any(r[0] != 'MATCH' for r in rows if r[6] == 'left out'): less.append('some pieces that the linker left out are missing or not equal')
        for group in dict.fromkeys(w.sections[z].name for z, _, h in order if h != 'left out'):          # the linker lays each group out by itself, so only the order inside a group counts
            L = [x for z, x, h in order if h != 'left out' and w.sections[z].name == group]
            if L != sorted(L): why.append(f'the pieces of {group} stand in another order')
        if more: why.append('ours has more: ' + ', '.join(f'{n} ({z})' for n, z in more[:4]) + f' and {len(more) - 4} others' * (len(more) > 4))
        if o.loose != w.loose: why.append('; '.join(f'the public name {n} is {o.loose.get(n, "not there")}, in the member {w.loose.get(n, "not there")}' for n in sorted({*o.loose, *w.loose}) if o.loose.get(n) != w.loose.get(n)))
        if o.orders != w.orders: less.append(f'its orders to the linker are {" ".join(o.orders) or "none"}, the member\'s {" ".join(w.orders) or "none"}')
        new, old = sorted({*o.asks} - {*w.asks}), sorted({*w.asks} - {*o.asks}); names = lambda L: ', '.join(L[:3]) + f' and {len(L) - 3} others' * (len(L) > 3)
        if new: why.append(f'it asks other files for {names(new)}, which Microsoft\'s does not')
        if old: less.append(f'it does not ask other files for {names(old)}')
        if not new and not old and o.asks != w.asks: less.append('it asks other files for names in another order')
        for z, x in ((z, twin[z.number]) for z in w.pieces if z.rule[0] == 5 and z.number in twin):
            if x.rule[0] == 5 and z.rule[1] in twin and twin[z.rule[1]].number != x.rule[1]: why.append(f'{says(w.of[z.number][0], z)} goes with another piece here than in the member')
        if not why and not less:                         # the last word: is there anything at all by which a linker could tell the two apart? The order of all pieces, those that it left out too, and the empty sections are told apart
            T = [twin.get(z.number) for z in w.pieces]
            if None in T or len(T) != len(o.pieces): less.append('the two do not have the same pieces')
            else:
                bad = next((a[0] for a, b in zip(view(w, w.pieces), view(o, T)) if a[1:] != b[1:]), None); L = [x.number for x in T]; i = next((i for i, (a, b) in enumerate(zip(L, sorted(L))) if a != b), None)
                if bad: less.append(f'{bad} {"are" if "names" in bad or "links" in bad or "bytes" in bad or "orders" in bad else "is"} not the same')
                if i is not None: z = w.pieces[i]; line.append(f'the pieces stand in another order in the object, those that the linker left out and those of different groups counted: {says(w.of[z.number][0], z)} is number {i + 1} of {len(T)} in the member, {sorted(L).index(L[i]) + 1} here')
                if o.empty != w.empty: line.append('the sections without a byte are not the same: ' + (', '.join(f'{n} ({f:#x})' for n, f in o.empty) or 'none') + ' here, ' + (', '.join(f'{n} ({f:#x})' for n, f in w.empty) or 'none') + ' in the member')
        return rows, why, less, line

    def run(s, libraries, only=None):                    # only: the sources of these members alone
        s.said = {}; s.typed = {}; s.numbers = {}; s.whole = {}; s.enough = {}; s.line = {}; s.libraries = libraries
        for l in libraries:
            for i, q in table(s.tree / l / 'as-numbers.tsv'):
                try: s.typed[int(q[0], 16)] = int(q[1], 0), l, f'{l}/as-numbers.tsv line {i}'; assert q[2]
                except (IndexError, ValueError, AssertionError): s.fault(f'{l}/as-numbers.tsv line {i}: must be address, bytes and the reason, with tabs between them', l)
        s.sources = [q for q in s.jobs(libraries) if only is None or q[:2] in only]
        with concurrent.futures.ThreadPoolExecutor(min(8, os.cpu_count() or 4)) as pool: built = list(pool.map(s.compile, s.sources))
        for (l, m, file, how, flags, shown), o in zip(s.sources, built):
            if isinstance(o, str): s.broken.append((l, m, shown, o)); continue
            s.mine[l, m] = o, shown; rows, why, less, line = s.member(l, m, o, shown); s.enough[l, m] = not why; why = why + less + line; s.whole[l, m] = why; s.line[l, m] = why == line != []; s.rows += [(l, m, shown, *r) for r in rows]
            if (l, m.lower()) in s.said:
                word, where = s.said[l, m.lower()]; true = 'not equal' if why else 'equal'
                if word != true: s.fault(f'{where}: says `{word}`, but {m} is {true}' + f' ({"; ".join(why)})' * bool(why), l)
        for at, (n, l, where) in s.typed.items():
            if s.numbers.get(at) != n and not any(r[3] == 'DIFFERENT' and r[6] and r[6] <= at < r[6] + r[7] for r in s.rows): s.fault(f'{where}: no source writes {n} bytes at {at:#x} as numbers, so the line must go', l)


def folder_files(top):
    """[(name seen from the folder, (bytes, SHA-256))] of every file in it, but for what is compiled (COMPILED) and what the system puts there (names with a dot in front)"""
    return [(str(q.relative_to(top)), (q.stat().st_size, hashlib.sha256(q.read_bytes()).hexdigest())) for q in sorted(top.rglob('*')) if q.suffix.lower() not in COMPILED and q.is_file() and not any(p.startswith('.') for p in q.relative_to(top).parts)]
def folder_sum(files): return len(files), hashlib.sha256(''.join(f'{n}\t{z}\t{h}\n' for n, (z, h) in sorted(files)).encode()).hexdigest()
def write_kit(tree):
    """--write-kit: kit-files.tsv from the archive in which the kit came. It is the right one if it has the very library file of the runtime that the game was linked with"""
    prod, sub, size, digest, _ = kit.FILES['libcmt.lib']; tried = []
    for q in sorted((kit.DOWN / 'msvc700').glob('*.tar.gz')):
        got = {f: [] for f in KIT_FOLDERS}; right = False
        with tarfile.open(q) as z:
            for m in z:
                n = m.name.split('/', 1)[1] if '/' in m.name else ''
                if not m.isfile() or not n.startswith('Vc7/'): continue
                if n.lower() == f'{sub}/libcmt.lib'.lower(): right = hashlib.sha256(z.extractfile(m).read()).hexdigest() == digest; continue
                f = next((f for f in KIT_FOLDERS if n.startswith(f'Vc7/{f}/')), None)
                if f and not n.lower().endswith(COMPILED) and not any(p.startswith('.') for p in n.split('/')): b = z.extractfile(m).read(); got[f].append((n[len(f'Vc7/{f}/'):], (len(b), hashlib.sha256(b).hexdigest())))
        if not right or not all(got.values()): tried.append(q.name); continue
        (tree / 'kit-files.tsv').write_text(f'# The files of the kit (Visual Studio .NET 2002) from which from-kit.tsv compiles, as they are in the archive in which the kit came: {q.name}, which has the very libcmt.lib that the game was linked with.\n# Written from the archive by '
            'libs/tools/judge_pc.py --write-kit. Every run holds the unpacked files against it. No source of Microsoft\'s stands here, only names, sizes and checksums (SHA-256). Compiled files that lie among the sources (.lib, .obj ...) are left out: nothing reads them\n# folder   seen from Vc7, how many files, a sum over their names, sizes and checksums\n# file     seen from Vc7/crt/src, bytes, checksum\n'
            + ''.join(f'folder\t{f}\t{folder_sum(got[f])[0]}\t{folder_sum(got[f])[1]}\n' for f in KIT_FOLDERS[1:]) + ''.join(f'file\t{n}\t{z}\t{h}\n' for n, (z, h) in sorted(got[KIT_FOLDERS[0]]))); print(f'kit-files.tsv: {len(got[KIT_FOLDERS[0]])} files of crt/src and the sums of {len(KIT_FOLDERS) - 1} folders, from {q.name}'); return 0
    stop('--write-kit: ' + (f'{", ".join(tried)} is not the archive that has the runtime of the game' if tried else f'there is no archive *.tar.gz in {rel(kit.DOWN / "msvc700")}'))


def show(j, what, libraries):
    """Ours beside Microsoft's. Every link gets a made-up address, the same for the same name, so that right links read alike"""
    low = what.lower(); ids = {}; hits = []
    def fits(names, at): return any(low in (n.lower(), xbox.plain(n).lower()) or n.lower().startswith(f'?{low}@') for n in names) or at is not None and low in (f'{at:#x}', f'{at:x}', f'{at:#010x}')
    for l in libraries:
        t = j.truth[l]
        for m, w in t.objects.items():
            for z in w.pieces:
                a = t.at.get((m, z.number))
                for g in w.of[z.number]:
                    if fits([y.name for y in g.names], None if a is None else a + g.start): hits.append((l, m, w, z, g, None if a is None else a + g.start))
    if not hits: stop(f'{what}: no member that is in the program has this name or stands at this address')
    j.run(libraries, {h[:2] for h in hits})
    def lines(o, f):
        x = o.sections[f.section]
        if x.flags & 0x80: return [(0, f'{f.end - f.start} bytes without a value')], {}
        b = bytearray(x.data[f.start:f.end]); tag = {}
        for at, k, kind in x.links:
            if not f.start <= at < f.end: continue
            g = j.goal(o, f.section, at, kind, k); i = o.item(g[1], g[2]) if g[0] == 'in' else None
            if g[0] == 'in' and g[1] == f.section and f.start <= g[2] < f.end: to = g[2] - f.start; name = ''
            else:
                key = (g[1], g[4]) if g[0] == 'name' else ('number',) if g[0] == 'number' else (says(i, o.sections[g[1]]), '') if i and any(not private(y.name) for y in i.names) else ('contents', bytes(o.sections[g[1]].data[i.start:i.end])) if i else (o.sections[g[1]].name, '')
                to = (0x40000000 + 0x100000 * ids.setdefault(key, len(ids)) if g[0] != 'number' else 0) + (g[2] if g[0] == 'name' else g[1] if g[0] == 'number' else g[2] - (i.start if i else 0)); name = key[0] if key[0] != 'contents' else says(i, o.sections[g[1]])
            struct.pack_into('<I', b, at - f.start, (to - (at - f.start + 4 if kind == REL32 else 0)) & 0xffffffff); tag[at - f.start] = name
        if f.section in o.code:
            L = xbox.instructions(bytes(b), 0); T = {}
            for at, name in tag.items():
                if name: T[max((p for p, _ in L if p <= at), default=0)] = name
            return L, T
        return [(i, bytes(b[i:i + 16]).hex(' ', 4)) for i in range(0, len(b), 16)], {at // 16 * 16: n for at, n in tag.items() if n}
    clean = lambda t: re.sub(r'\b0x4[0-9a-f]{7}\b', '...', t)
    for l, m, w, z, g, a in hits:
        o, shown = j.mine.get((l, m), (None, None)); row = next((r for r in j.rows if r[:2] == (l, m) and r[5] in (says(g, z), f'{z.name} {says(g, z)}') and r[7] == g.end - g.start and (r[6] == a)), None)
        print(f'{says(g, z)} of {m} ({l})' + (f' at {a:#010x}' if a else ', which the linker left out') + ': ' + (f'{row[3]} {row[8]} [{shown}]' if row else 'no source of ours yet'))
        B, U = lines(w, g); names = {y.name for y in g.names}
        f = next((f for x in o.pieces for f in o.of[x.number] if x.name == z.name and ({y.name for y in f.names if not private(y.name)} & names)), None) if o else None
        if f is None: [print(f'  {p:4x}  {clean(t)}' + (f'  <{U[p]}>' if p in U else '')) for p, t in B]; continue
        A, T = lines(o, f); bare = lambda t: re.sub(r'^(j\w+|loop\w*) 0x[0-3]?\w{0,6}$', r'\1', t); sm = difflib.SequenceMatcher(None, [bare(t) for _, t in A], [bare(t) for _, t in B], autojunk=False); print(f'  {"ours":70}  Microsoft\'s')
        for op, i, k, p, q in sm.get_opcodes():
            for n in range(max(k - i, q - p)):
                x = A[i + n] if i + n < k else None; y = B[p + n] if p + n < q else None; left = f'{x[0]:4x}  {clean(x[1])}' + (f'  <{T[x[0]]}>' if x[0] in T else '') if x else ''
                print(f'{" " if op == "equal" else "|"} {left:70}  ' + (f'{y[0]:4x}  {clean(y[1])}' + (f'  <{U[y[0]]}>' if y[0] in U else '') if y else ''))


def main():
    p = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter); p.add_argument('libraries', nargs='*', metavar='LIBRARY'); p.add_argument('-q', action='store_true'); p.add_argument('-v', action='store_true')
    p.add_argument('-d', metavar='NAME'); p.add_argument('--accept', action='store_true'); p.add_argument('--write-kit', action='store_true'); p.add_argument('--give-up', nargs='+', default=[], metavar='MEMBER:NAME'); p.add_argument('--tree', default=rel(TREE)); A = p.parse_args()
    tree = (ROOT / A.tree).resolve(); os.nice(10); signal.signal(signal.SIGPIPE, signal.SIG_DFL)
    for q in (PROGRAM, WIBO, CL, ML, tree):
        if not q.exists(): stop(f'missing: {q}')
    if ROOT not in tree.parents: stop('--tree: the folder must lie in the project')
    for l in A.libraries:
        if l not in LIBRARIES: stop(f'{l}: no such library. They are {", ".join(LIBRARIES)}')
    if (A.accept or A.give_up) and (A.libraries or not A.accept): stop('--accept looks at everything, so it goes without a library; --give-up goes with --accept')
    if A.write_kit: return write_kit(tree)
    libraries = [l for l in LIBRARIES if l in A.libraries or not A.libraries]; j = Judge(tree)
    def broken():
        for l, m, shown, words in j.broken: print(f'BUILD FAILED {shown}: ' + (next((t.strip() for t in words.splitlines() if 'error' in t.lower()), '') or ' '.join(words.split())[-300:]))
    if A.d: show(j, A.d, libraries); broken(); return int(bool(j.broken))
    j.run(libraries)
    print(f'the lists: {j.held:,} pieces of Microsoft\'s members stand in the program, with {j.led:,} links' + (', all where pieces.tsv and names.tsv have them' if not j.faults else '') + '. Each stands where the linker must have put it, directly behind the one in front of it' * (not j.faults))
    missing = collections.defaultdict(list)               # what a begun source does not have yet: one line for the file; -v has a line for each
    for l, m, shown, word, kind, name, at, n, text, how in j.rows:
        if word == 'NOT THERE' and not A.v and how != 'left out': missing[m, shown].append((kind, name, n))
        if how == 'left out' and not A.v or A.q and word == 'MATCH' or word == 'NOT THERE' and not A.v: continue
        print(f'{word:9}  {f"{at:#010x}" if at is not None else "-":10}  {name}  {n} bytes' + f', {text}' * bool(text) + ', the linker kept an equal one' * (how == 'shared') + ', which the linker left out' * (how == 'left out') + f'  [{shown}]')
    for (m, shown), L in missing.items():
        F = [q for q in L if q[0] == 'function']; D = [q for q in L if q[0] == 'data']; short = lambda n: xbox.plain(n) if n[0] != '?' else '::'.join(n.lstrip('?').split('@@')[0].split('@')[::-1])
        print(f'NOT THERE  {m} has {len(F)} functions ({sum(q[2] for q in F):,} bytes) and {len(D)} pieces of data ({sum(q[2] for q in D):,} bytes) more than our source' + (': ' + ', '.join(f'{short(n)} {z}' for _, n, z in F)) * bool(F) + f'  [{shown}]')
    if A.v:
        for (l, m), why in j.whole.items(): print(f'MEMBER     {m}  {"equal as a whole" if not why else "equal as a whole but for the order: " * j.line[l, m] + "; ".join(why)}  [{j.mine[l, m][1]}]')
    print(); total = collections.Counter()
    for l in libraries:
        t = j.truth[l]; c = collections.Counter(); rows = [r for r in j.rows if r[0] == l]
        for m, w in t.objects.items():
            for k in t.of_member[m]:
                z = w.sections[k]
                if t.how[m, k] == 'own':
                    kind = 'f' if k in w.code else 'd'
                    for g in w.of[k]: c[kind] += 1; c[kind + 'b'] += g.end - g.start
            inside = any(t.how[m, k] == 'own' for k in t.of_member[m]); why = j.whole.get((l, m)); c['m'] += inside; c['written'] += inside and (l, m) in j.mine          # a member of which nothing is left in the program is counted apart
            near = j.line.get((l, m), False)
            c['whole'] += inside and why == []; c['line'] += inside and near; c['enough'] += inside and bool(why) and j.enough[l, m] and not near; c['besides'] += not inside and (why == [] or near)
        for r in rows:
            if r[9] == 'own' and r[3] == 'MATCH' and not (r[4] == 'data' and r[5] in t.objects[r[1]].common): k = 'gf' if r[4] == 'function' else 'gd'; c[k] += 1; c[k + 'b'] += r[7]
            if r[9] != 'left out': c[r[3]] += 1
            else: c['out'] += 1; c['outgood'] += r[3] == 'MATCH'
        total.update(c)
        print(f'{l:8} {c["gf"]} of {c["f"]} functions match, {c["gfb"]:,} of {c["fb"]:,} bytes; {c["gd"]} of {c["d"]} pieces of data, {c["gdb"]:,} of {c["db"]:,} bytes; {c["EQUAL BUT"]} equal but, {c["DIFFERENT"]} different, {c["NOT THERE"]} not there; {c["written"]} of {c["m"]} members have a source, {c["whole"]} are equal as a whole' + f', {c["line"]} more but for the order' * bool(c['line']) + f', {c["enough"]} more in all that the program has of them' + f' (and {c["besides"]} of which the linker kept nothing)' * bool(c['besides']) + f'; of what the linker left out {c["outgood"]} of {c["out"]} equal too' * bool(c['out']))
    c = total; print(f'{"total":8} {c["gf"]} of {c["f"]} functions match, {c["gfb"]:,} of {c["fb"]:,} bytes ({100 * c["gfb"] / max(c["fb"], 1):.2f}%); {c["gd"]} of {c["d"]} pieces of data, {c["gdb"]:,} of {c["db"]:,} bytes ({100 * c["gdb"] / max(c["db"], 1):.2f}%); {c["whole"]} of {c["m"]} members are equal as a whole' + f', {c["line"]} more but for the order' * bool(c['line']) + f', {c["enough"]} more in all that the program has of them')
    if j.numbers: print(f'numbers  {sum(j.numbers.values())} bytes at {len(j.numbers)} places stand in our sources as numbers and pass only because as-numbers.tsv says why: ' + ', '.join(f'{a:#x} ({n})' for a, n in sorted(j.numbers.items())))
    if not A.q:
        for l in libraries:
            left = sorted(((sum(j.truth[l].objects[m].sections[k].size for k in j.truth[l].of_member[m] if j.truth[l].how[m, k] == 'own'), m) for m in j.truth[l].objects if (l, m) not in j.mine), reverse=True); left = [(n, m) for n, m in left if n]
            if left: print(f'to do    {l}: {len(left)} members without a source, {sum(n for n, _ in left):,} bytes: ' + ', '.join(f'{m[:-4]} {n}' for n, m in left))
    # what must not be
    broken()
    for text, l in j.faults: print(f'{"FAULT     " if l is None or l in libraries else "NOTE       not in the libraries looked at:"} {text}')
    lst = tree / 'matched.txt'; now = {}; counted, own = next(([*map(int, q[1:3]), None][:2] for q in j.lines if q[0] == 'lists'), (0, None))          # how many lines pieces.tsv had in the last accepted run, and how many bytes were the members' own: what the count is held against must not shrink unseen. Without the second number the list is of a judge that did not look at the order of what the linker left out
    key = lambda r: (r[0], r[1], r[4], r[5])
    for r in j.rows:
        if r[3] == 'MATCH' and r[9] != 'left out': now[key(r)] = now.get(key(r), 0) + r[7]
    give = {tuple(q.split(':', 1)) for q in A.give_up}; lost = [k for k, n in sorted(j.accepted.items()) if k[0] in libraries and now.get(k, 0) < n and (k[1], k[3]) not in give]
    for k in lost: print(f'LOST       {k[3]} ({k[2]}, {k[0]} {k[1]}): it matched before (matched.txt)')
    broke = [(l, m) for l, m in sorted(j.sound) if l in libraries and j.whole.get((l, m)) != [] and (m, 'whole') not in give]; whole = {k for k, why in j.whole.items() if not why}; mild = [k for k in broke if own is None and j.line.get(k)]; broke = [k for k in broke if k not in mild]
    if mild: print(f'NOTE       {len(mild)} members count as equal as a whole in matched.txt, which was written when the judge did not look at the order of what the linker left out: ' + ', '.join(m for _, m in mild) + '. They are equal but for that order (-v says where). The next --accept takes them out of the list')
    for l, m in broke: print(f'LOST       {m} ({l}): it was equal as a whole before (matched.txt). ' + ('Now ' + '; '.join(j.whole[l, m]) if (l, m) in j.whole else 'Now it has no source that compiles'))
    if j.held < counted: print(f'LOST       pieces.tsv has {j.held} good lines, in the last accepted run it had {counted}')
    if j.own < (own or 0): print(f'LOST       by pieces.tsv {j.own:,} bytes of the program are the members\' own, in the last accepted run they were {own:,}: what the count is held against has shrunk')
    waits = lambda r: (r[0], r[1], r[5]) in j.waived or (r[1], r[5]) in give; wrong = [r for r in j.rows if r[4] == 'data' and r[3] == 'DIFFERENT' and r[9] != 'left out']
    for r in wrong:
        if not waits(r): print(f'WRONG      {r[5]} of {r[1]}: a piece of data that is DIFFERENT. Mend it or take it out of the source; if it must wait: --accept --give-up {r[1]}:{r[5]}')
    held = [r for r in wrong if waits(r)]
    if held: print(f'given up {len(held)} pieces of data are DIFFERENT and wait by matched.txt\'s list: ' + ', '.join(f'{r[1]} {r[5]}' for r in held))
    if not lst.exists(): print('LOST       matched.txt is not there, so nobody can say what is lost. Bring it back; for a new beginning put an empty file there')
    bad = bool(j.broken or [1 for _, l in j.faults if l is None or l in libraries] or lost or broke or j.held < counted or j.own < (own or 0) or len(held) != len(wrong) or not lst.exists())
    if A.accept and bad: print('--accept: NOTHING WAS WRITTEN, because of the lines BUILD FAILED, FAULT, LOST or WRONG above')
    elif A.accept:
        lst.write_text('# What matched in the last accepted run: library, member, kind, name, bytes. Written by judge_pc.py --accept only; a later run in which one of these is gone ends with LOST\n' + f'lists\t{j.held}\t{j.own}\n' + ''.join('\t'.join((*k, str(n))) + '\n' for k, n in sorted(now.items())) + ''.join(f'whole\t{l}\t{m}\n' for l, m in sorted(whole))
            + ''.join(f'given-up\t{r[0]}\t{r[1]}\t{r[5]}\n' for r in held)); print(f'matched.txt: {len(j.accepted)} before, {len(now)} now')
    elif own is None: print('new      matched.txt does not say yet how many bytes are the members\' own (--accept puts it in)')
    if not A.accept and ({*now} - {*j.accepted} or whole - j.sound): print(f'new      {len({*now} - {*j.accepted})} match and {len(whole - j.sound)} members are equal as a whole that matched.txt does not have yet (--accept puts them in)')
    return int(bad)

if __name__ == '__main__': sys.exit(main())
