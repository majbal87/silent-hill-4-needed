"""The frames of Microsoft's library members: all that a linker sees of a member but its bytes. libs/pc/frames.tsv is the list of them; this file reads it, writes it, checks it and builds objects from it.
What it is for. A link from sources needs more from a library than the bytes of its functions: which names each member defines, which it asks other files for and in which order (the order of the import tables follows
from that), on which line a piece must stand, where a link leads. With the list a build knows this without opening a library file of Microsoft's (tools/link/complete.py --without in the game's repository).
  read(file)                    the list -> ({(library, member): Frame}, [what is wrong with its lines])
  build(frame, places, program) a frame and the owner's program -> an object file: each piece has the bytes that stand at its place in the program, with the links open. places: {number of a piece: (group, bytes, address)},
                                from pieces.tsv. So whatever is compared with this object is compared with the program
  lines(name, bytes, pieces, besides)   a member of Microsoft's -> the rows of its frame. complete.py --write-frames writes the list so, from the library files
  check(file, truths)           each line of the list against the library files -> [(what is wrong, library)]. The judge (judge_pc.py) and complete.py do that in every run in which they have the files
Nothing to run here. The form of an object file is Microsoft's public "PE and COFF Specification"."""
import struct, re, collections, pathlib
from coff import Obj, crc

HEAD = '''# The frames of Microsoft's library members: all that a linker sees of each member that it takes for the PC program, without the bytes of its code and data. With this list and the sources the program is built
# without Microsoft's library files (tools/link/complete.py --without). Written from the library files by tools/link/complete.py --write-frames; libs/tools/judge_pc.py holds each line against the files in every run
# where they are. Which pieces of a member are in the program, and at which address, stands in pieces.tsv. All numbers but those of the pieces are hexadecimal
# member   library, member, the name that the library file has for it
# orders   what the member tells the linker besides (its section .drectve)
# asks     the names that other files must define, in the member's order: u=<name>; r<bytes>=<name> a variable without a value, for which the linker makes room; n<number>=<name> a name for a plain number;
#          w<kind>=<name>><other name> if nobody defines the first, the second stands for it
# piece    a piece that is in the program: number, the section's flags (they hold the line on which it must stand), if it is shared: 0 no, 1 no second one may be, 2 any of them will do, 6 the largest, 5:<number> it goes with that piece; its names;
#          its links. A name: F, f function, V, v data, l a place in a function; large: other files see it; how far from the start; =<name>. A link: how far from the start, R counted from there or A the address itself,
#          what is added to it, = the name or [number of a piece]
# empty    a section without a byte: number, group, flags. What the linker lays behind it stands on its line all the same
# besides  a piece that the linker left out and that something asks for all the same: number, group, flags, shared, name. What stands in it nobody needs to know
'''
NOTES = 0x800 | 0x200                                    # flags of a section that is for the linker and not for the program
STAND_IN = b'\xcc'                                       # in a piece that never comes into the program

class Wrong(Exception): pass
class Frame:
    """One member. asks: [(kind, number, name, other name)]. pieces: {number: (flags, shared, [(kind, offset, name)], [(offset, kind, added, target)])}. empty: {number: (group, flags)}. besides: {number: (group, flags, shared, name)}"""
    def __init__(s, library, member, name): s.library, s.member, s.name = library, member, name; s.orders = ''; s.asks = []; s.pieces = {}; s.empty = {}; s.besides = {}

# ---- the text of a line
hexa = lambda n: f'{n:x}'
signed = lambda n: ('+' if n >= 0 else '-') + f'{abs(n):x}'

def lines(name, b, pieces, besides, library, member):
    """b: the bytes of Microsoft's member, pieces: the numbers of its sections that are in the program, besides: names of left-out pieces that something asks for -> [row], each a list of columns"""
    o = Obj('', b); inside = {x.num for x in o.sections if x.num in pieces}; out = [['member', library, member, name]]; also = {}; own = lambda y: y.cls == 3 and y.naux and y.sec > 0 and y.value == 0 and y.name == o.sections[y.sec - 1].name          # the record of a section itself
    share = lambda x: f'{x.sel}:{x.assoc}' if x.sel == 5 else str(x.sel)
    for x in o.sections:
        if x.name == '.drectve': out.append(['orders', bytes(x.data).decode('latin1').strip()])
    for y in o.symbols:                                  # left out by the linker, but asked for: by other files, or by a piece of this one
        if y and y.cls == 2 and y.sec > 0 and y.sec not in inside and y.name in besides: also.setdefault(y.sec, y.name)
    used = {k for x in o.sections if x.num in inside for _, k, _ in x.relocs}
    for k in sorted(used):
        y = o.symbols[k]
        if y.sec > 0 and y.sec not in inside:
            if y.cls != 2 or y.value: raise Wrong(f'{member}: a piece of the program leads to {y.name}, which is not in the program and is no public name')
            also[y.sec] = y.name
    A = []
    for y in o.symbols:
        if not y or y.sec > 0: continue
        if y.cls == 2: A.append(f'n{y.value:x}={y.name}' if y.sec == -1 else f'r{y.value:x}={y.name}' if y.value else f'u={y.name}')
        elif y.cls == 105:
            k, kind = struct.unpack_from('<II', y.aux, 0); d = o.symbols[k]
            if d.sec > 0 and d.sec not in inside: also.setdefault(d.sec, d.name)
            A.append(f'w{kind:x}={y.name}>{d.name}')
    if A: out.append(['asks', ' '.join(A)])
    seen = collections.Counter(y.name for y in o.symbols if y and y.cls in (2, 3, 6, 105) and not own(y) and (y.sec in inside or y.sec in also or y.sec == 0))
    def target(y):
        if own(y): return f'[{y.sec}]'
        if seen[y.name] != 1: raise Wrong(f'{member}: a link leads to {y.name}, and the member has {seen[y.name]} of that name')
        return y.name
    for x in o.sections:
        if x.num in inside:
            letter = lambda y: 'l' if y.cls == 6 else ('fF' if y.type == 0x20 else 'vV')[y.cls == 2]; links = []
            names = [f'{letter(y)}{y.value:x}={y.name}' for y in o.symbols if y and y.sec == x.num and y.cls in (2, 3, 6) and not own(y) and (y.cls != 6 or y.idx in used)]          # places in a function only where a link leads to one
            for off, k, t in sorted(x.relocs):
                if t not in (6, 0x14): raise Wrong(f'{member}: a link of a kind that this list does not know ({t})')
                add = struct.unpack_from('<i', x.data, off)[0]; links.append(f'{off:x}{"R" if t == 0x14 else "A"}{signed(add) if add else ""}={target(o.symbols[k])}')
            out.append(['piece', str(x.num), hexa(x.flags), share(x), ' '.join(names), ' '.join(links)])
        elif x.num in also: out.append(['besides', str(x.num), x.name, hexa(x.flags), share(x), also[x.num]])
        elif x.size == 0 and not x.flags & NOTES and not x.name.startswith('.debug'): out.append(['empty', str(x.num), x.name, hexa(x.flags)])
    return out

def text(rows): return ''.join('\t'.join(q).rstrip('\t') + '\n' for q in rows)

def rows_of(path):
    """[(line number, [columns])] of the list"""
    return [(i, l.split('\t')) for i, l in enumerate(pathlib.Path(path).read_text('latin1').split('\n'), 1) if l and l[0] != '#']

def read(path):
    out = {}; bad = []; f = None
    for i, q in rows_of(path):
        try:
            if q[0] == 'member':
                _, l, m, name = q; f = Frame(l, m, name)
                if (l, m) in out: bad.append(f'line {i}: {m} of {l} stands there twice')
                out[l, m] = f
            elif f is None: raise ValueError
            elif q[0] == 'orders': _, f.orders = q
            elif q[0] == 'asks':
                for a in q[1].split(' '):
                    what, _, name = a.partition('='); other = ''
                    if what[0] == 'w': name, _, other = name.partition('>'); assert other
                    assert what[0] in 'urnw' and name; f.asks.append((what[0], int(what[1:] or '0', 16), name, other))
            elif q[0] == 'piece':
                _, n, flags, shared, names, links = q + [''] * (6 - len(q)); n = int(n); assert n not in f.pieces and n > 0; N = []; L = []
                for a in names.split():
                    what, _, name = a.partition('='); assert what[0] in 'FfVvl' and name; N.append((what[0], int(what[1:], 16), name))
                for a in links.split():
                    x = re.match(r'([0-9a-f]+)([RA])([+-][0-9a-f]+)?=(.+)$', a); L.append((int(x[1], 16), 0x14 if x[2] == 'R' else 6, int(x[3] or '0', 16), x[4]))
                f.pieces[n] = int(flags, 16), tuple(int(x) for x in shared.split(':')), N, L
            elif q[0] == 'empty': _, n, group, flags = q; f.empty[int(n)] = group, int(flags, 16)
            elif q[0] == 'besides': _, n, group, flags, shared, name = q; f.besides[int(n)] = group, int(flags, 16), tuple(int(x) for x in shared.split(':')), name
            else: raise ValueError
        except (ValueError, IndexError, AssertionError, TypeError): bad.append(f'line {i}: not a line that this list knows (its first lines say what there is)')
    return out, bad

def build(f, places, program):
    """f: a Frame. places: {number of a piece: (group, bytes, address)}. program: coff.Exe(). -> the bytes of an object file with the member's names, links and order, and the program's bytes. The numbers of the sections are
    the member's own; where it has a section that no link needs (records for the debugger, pieces that the linker left out) stands an empty one"""
    if {*f.pieces} != {*places}: raise Wrong(f'{f.member}: pieces.tsv has the pieces {sorted({*places} - {*f.pieces})[:5]} that frames.tsv does not have, frames.tsv {sorted({*f.pieces} - {*places})[:5]} that are not in pieces.tsv')
    last = max([0, *f.pieces, *f.empty, *f.besides]); texts = bytearray(4); heads = bytearray(); body = bytearray(); records = bytearray(); index = {}; count = 0
    if f.orders: last += 1
    def eight(name):
        e = name.encode('latin1')
        if len(e) <= 8: return e.ljust(8, b'\0')
        at = len(texts); texts.extend(e + b'\0'); return struct.pack('<II', 0, at)
    def record(name, value, section, type_, storage, aux=b''):
        nonlocal count; at = count; records.extend(eight(name) + struct.pack('<IhHBB', value & 0xffffffff, section, type_, storage, len(aux) // 18) + aux); count += 1 + len(aux) // 18; return at
    first = 20 + 40 * last; todo = []                    # todo: the links are written when all names have a number
    for n in range(1, last + 1):
        shared = (0,); data = None; size = 0; links = []
        if n in f.pieces:
            flags, shared, _, links = f.pieces[n]; name, size, a = places[n]
            if not flags & 0x80:
                data = bytearray(program.rdz(a, size))
                if len(data) != size: raise Wrong(f'{f.member}: the program has no {size} bytes at {a:#x}')
                for off, _, add, _ in links:
                    if off + 4 > size: raise Wrong(f'{f.member}: a link at +{off:#x} of a piece of {size} bytes (number {n})')
                    struct.pack_into('<i', data, off, add)
        elif n in f.besides: name, flags, shared, _ = f.besides[n]; data = None if flags & 0x80 else STAND_IN; size = 1
        elif n in f.empty: name, flags = f.empty[n]
        elif f.orders and n == last: name, flags, data = '.drectve', 0x100a00, f.orders.encode('latin1') + b' '; size = len(data)
        else: name, flags = '.none', 0x100a00            # nothing of the program
        raw = first + len(body) if data else 0
        if data: body += data
        rel = first + len(body) if links else 0; todo.append((n, len(body), links)); body += bytes(10 * len(links))
        heads += eight(name) if len(name) <= 8 else (('/%d' % len(texts)).encode().ljust(8, b'\0'), texts.extend(name.encode() + b'\0'))[0]
        heads += struct.pack('<IIIIIIHHI', 0, 0, size, raw, rel, 0, len(links), 0, flags)
        if n in f.pieces or n in f.besides or n in f.empty: index[f'[{n}]'] = record(name, 0, n, 0, 3, struct.pack('<IHHIHB3x', size, len(links), 0, crc(bytes(data)) if data else 0, shared[1] if len(shared) > 1 else 0, shared[0]))
    kind = {'F': (0x20, 2), 'f': (0x20, 3), 'V': (0, 2), 'v': (0, 3), 'l': (0, 6)}
    for n in range(1, last + 1):
        for what, off, name in f.pieces[n][2] if n in f.pieces else [('F' if f.besides[n][1] & 0x20 else 'V', 0, f.besides[n][3])] if n in f.besides else (): index[name] = record(name, off, n, *kind[what])
    late = []
    for what, value, name, other in f.asks:
        if what == 'w': late.append((count + 1, other)); index[name] = record(name, 0, 0, 0, 105, struct.pack('<II10x', 0, value))
        else: index[name] = record(name, value, -1 if what == 'n' else 0, 0, 2)
    try:
        for at, other in late: struct.pack_into('<I', records, 18 * at, index[other])
        for n, at, links in todo:
            for i, (off, t, add, name) in enumerate(links): struct.pack_into('<IIH', body, at + 10 * i, off, index[name], t)
    except KeyError as e: raise Wrong(f'{f.member}: a link leads to {e.args[0]}, and the member has no such name')
    struct.pack_into('<I', texts, 0, len(texts))
    return struct.pack('<HHIIIHH', 0x14c, last, 0, first + len(body), count, 0, 0) + bytes(heads + body + records + texts)

def check(path, truths):
    """truths: {library: the judge's Truth (.objects {member: ...}, .where {small letters: [(name, bytes)]}, .at {(member, number): address})} -> [(what is wrong, library)]"""
    path = pathlib.Path(path)
    if not path.exists(): return [(f'{path.name} is not there. It belongs into every copy of libs/pc too; tools/link/complete.py --write-frames writes it from the library files', None)]
    have = collections.OrderedDict(); out = []; key = None
    for i, q in rows_of(path):
        if q[0] == 'member' and len(q) == 4:
            key = q[1], q[2]
            if key in have: out.append((f'{path.name} line {i}: {q[2]} of {q[1]} stands there twice', q[1]))
            have[key] = []
        if key is None: out.append((f'{path.name} line {i}: in front of the first member', None)); continue
        have[key].append((i, q))
    for l, t in truths.items():
        for m, w in t.objects.items():
            if (l, m) not in have: out.append((f'{path.name}: {m} of {l} is missing', l)); continue
            L = have.pop((l, m)); also = {q[5] for _, q in L if q[0] == 'besides' and len(q) == 6}; alike = [(n, d) for n, d in t.where[m.lower()] if d[:4] != b'\0\0\xff\xff']
            if len(alike) > 1: alike = [(n, d) for n, d in alike if [(x.name, x.size, x.data or bytes(x.size)) for x in Obj('', d).sections] == [(x.name, x.size, x.data) for x in w.sections[1:]]]
            try: must = [text([q]).rstrip('\n').split('\t') for q in lines(*alike[0], {k for mm, k in t.at if mm == m}, also, l, m)]
            except (Wrong, IndexError) as e: out.append((f'{path.name}: {m} of {l}: {e}', l)); continue
            for (i, q), right in zip(L, must):
                if q != right:
                    c = next((c for c, (a, b) in enumerate(zip(q, right)) if a != b), min(len(q), len(right))); a, b = ((x[c].split(' ') if c < len(x) else []) for x in (q, right)); k = next((k for k, (u, v) in enumerate(zip(a, b)) if u != v), min(len(a), len(b)))
                    out.append((f'{path.name} line {i}, {m}: has `{" ".join(a[k:k + 1])[:80]}` where the library\'s member has `{" ".join(b[k:k + 1])[:80]}` ({right[0]}{" " + right[1] if right[0] in ("piece", "empty", "besides") else ""})', l)); break          # the first line that is wrong: what follows may only be moved
            else:
                if len(L) != len(must): out.append((f'{path.name}: {m} has {len(L)} lines, by the library file they must be {len(must)}', l))
    for (l, m), L in have.items(): out.append((f'{path.name} line {L[0][0]}: {m} of {l} is no member that the linker takes', l if l in truths else None))
    return out
