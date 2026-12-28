"""The tables of a parser from its grammar, as Berkeley yacc makes them. Used for the shader assembler in D3DX (libs/pc/D3DX8/asm): Microsoft made its tables with a yacc of this kind, and with the right grammar this
program gives the same numbers.
  python3 -I libs/tools/yacc_tables.py            holds the file with the tables against what the grammar gives. Exit status 0: equal, 1: not
  python3 -I libs/tools/yacc_tables.py --write    writes the file with the tables
What a table says, for a parser that keeps a stack of states: lhs, len: what each rule makes, and out of how many pieces. defred: the rule that a state uses whatever comes next (0: it must look). sindex, rindex: where a
state's row begins in table and check, for "take the next token" and for "use a rule". gindex, dgoto: the same for the state that follows when a rule has made something, and the usual one. A place in table counts only
if check has the token's number (or the state's) there: so the rows can lie on top of each other.
The method: states from the sets of half-read rules (LR(0)), what may follow each rule by LALR(1), the rows packed from the widest to the narrowest, each at the first place where it fits. Written after the known
algorithm of Berkeley yacc; its text was not at hand."""
import sys, re, pathlib, collections
HERE = pathlib.Path(__file__).resolve().parents[1] / 'pc/D3DX8/asm'; GRAMMAR, TABLES, PREFIX = HERE / 'shadergrammar.txt', HERE / 'shadertables.inc', 'd3dxasm_'

def read(text):
    """-> (tokens with their numbers in the order in which yacc met them, names of what rules make, rules [(what, [pieces])])"""
    text = re.sub(r'(?m)(^|\s)#.*$', '', text); head, body = text.split('%%'); order = ['$end', 'error']; value = {'$end': 0, 'error': 256}
    for l in re.findall(r'(?m)^%token\s+(.*)$', head):
        for t in l.split(): value[t] = 257 + len(order) - 2; order.append(t)
    rules = []; made = []
    for part in body.split(';'):
        if not part.strip(): continue
        name, ways = part.split(':', 1); name = name.strip()
        for w in re.split(r"\|(?!')", ways): rules.append((name, w.split()))
    for name, w in rules:
        for y in [name, *w]:
            if re.fullmatch(r"'.'", y):
                if y not in value: value[y] = ord(y[1]); order.append(y)
            elif y not in value and y not in made: made.append(y)
    lost = {y for y in made} - {n for n, _ in rules}
    if lost: raise SystemExit(f'the grammar uses {", ".join(sorted(lost))} and does not say what it is')
    return order, value, made, rules

def tables(text):
    order, value, made, rules = read(text); start = made[0]; rules = [('$accept', [start, '$end'])] + rules; symbols = order + ['$accept'] + made; at = {y: i for i, y in enumerate(symbols)}; token = set(order)
    number = {'$accept': -1, **{y: i for i, y in enumerate(made)}}; of = collections.defaultdict(list)
    for i, (n, _) in enumerate(rules): of[n].append(i)
    # the states: sets of rules with a mark for how far they are read
    def closure(kernel):
        out = set(kernel); todo = list(kernel)
        while todo:
            r, p = todo.pop(); w = rules[r][1]
            for q in of.get(w[p], ()) if p < len(w) else (): 
                if (q, 0) not in out: out.add((q, 0)); todo.append((q, 0))
        return out
    states = [frozenset({(0, 0)})]; found = {states[0]: 0}; go = []; i = 0
    while i < len(states):
        moves = collections.defaultdict(set)
        for r, p in closure(states[i]):
            if p < len(rules[r][1]) and rules[r][1][p] != '$end': moves[rules[r][1][p]].add((r, p + 1))
        go.append({})
        for y in sorted(moves, key=at.get):
            k = frozenset(moves[y])
            if k not in found: found[k] = len(states); states.append(k)
            go[i][y] = found[k]
        i += 1
    # LALR(1): which tokens may follow when a rule is used up. By spreading them through the states until nothing changes (no rule of the grammar is empty)
    first = collections.defaultdict(set); more = True
    while more:
        more = False
        for n, w in rules:
            new = ({w[0]} if w[0] in token else first[w[0]]) - first[n]; first[n] |= new; more |= bool(new)
    after = [collections.defaultdict(set) for _ in states]; after[0][0, 0] = set(); more = True
    while more:
        more = False
        for i, s in enumerate(states):
            seen = {k: set(after[i][k]) for k in s}; todo = list(s)
            while todo:
                r, p = todo.pop(); w = rules[r][1]
                if p == len(w) or w[p] in token: continue
                follow = ({w[p + 1]} if w[p + 1] in token else first[w[p + 1]]) if p + 1 < len(w) else seen[r, p]
                for q in of[w[p]]:
                    if (q, 0) not in seen or not follow <= seen[q, 0]: seen.setdefault((q, 0), set()).update(follow); todo.append((q, 0))
            for (r, p), f in seen.items():
                w = rules[r][1]
                if p < len(w) and w[p] in go[i]:
                    t = after[go[i][w[p]]]; more |= not f <= t[r, p + 1]; t[r, p + 1] |= f
    n = len(states); shifts = [{t: g for t, g in go[i].items() if t in token} for i in range(n)]; uses = [{t: r for r, p in states[i] if p == len(rules[r][1]) for t in after[i][r, p]} for i in range(n)]
    both = [(i, t) for i in range(n) for t in shifts[i] if t in uses[i]]
    if both or any(len([1 for r, p in s if p == len(rules[r][1])]) > 1 for s in states): raise SystemExit(f'the grammar is not clear: {both[:3]}')
    whatever = [next(iter(set(uses[i].values())), 0) if not shifts[i] and len(set(uses[i].values())) == 1 else 0 for i in range(n)]
    # the rows: (what is looked for, what is found)
    rows = {}; usual = []; value_of = lambda t: value[t]
    for i in range(n):
        rows[i] = sorted(((at[t], value[t], g) for t, g in shifts[i].items()))
        rows[n + i] = sorted((at[t], value[t], r) for t, r in uses[i].items()) if not whatever[i] else []
    for k, y in enumerate(made):
        G = [(i, go[i][y]) for i in range(n) if y in go[i]]; c = collections.Counter(g for _, g in G); best = min((g for g in c if c[g] == max(c.values())), default=0); usual.append(best); rows[2 * n + k] = [(i, i, g) for i, g in G if g != best]
    width = {i: (max(v for _, v, _ in L) - min(v for _, v, _ in L) + 1 if i < 2 * n else L[-1][1] - L[0][1] + 1) for i, L in rows.items() if L}; queue = sorted(width, key=lambda i: (-width[i], -len(rows[i]), i))
    table = {}; check = {}; base = collections.defaultdict(int); taken = set(); low = 0; done = []
    for i in queue:
        L = [(v, g) for _, v, g in rows[i]]; twin = next((j for j in reversed(done) if [(v, g) for _, v, g in rows[j]] == L), None) if i < 2 * n else None; done.append(i)
        if twin is not None: base[i] = base[twin]; continue
        j = max(low - v for v, _ in L)
        while j == 0 or j in taken or any(j + v in check for v, _ in L): j += 1
        for v, g in L: table[j + v] = g; check[j + v] = v
        taken.add(j); base[i] = j
        while low in check: low += 1
    top = max(check) + 1
    return {'lhs': [number[r[0]] for r in rules], 'len': [len(r[1]) for r in rules], 'defred': whatever, 'dgoto': usual, 'sindex': [base[i] for i in range(n)], 'rindex': [base[n + i] for i in range(n)],
            'gindex': [base[2 * n + k] for k in range(len(made))], 'table': [table.get(i, 0) for i in range(top)], 'check': [check.get(i, -1) for i in range(top)]}, value

SAYS = {'lhs': 'what each rule makes', 'len': 'out of how many pieces', 'defred': 'for each state the rule to use whatever comes next, 0: look first', 'dgoto': 'the usual state behind each thing that a rule makes', 'sindex': 'each state\'s row for taking a token',
        'rindex': 'each state\'s row for using a rule', 'gindex': 'the rows for the states that are not the usual one', 'table': 'the rows, packed: a state to go to or a rule', 'check': 'whose each place of the table is'}
def listing(text):
    T, value = tables(text); out = ['/* Made by libs/tools/yacc_tables.py from shadergrammar.txt; do not change it by hand. */']
    out += [f'#define {t:12} {v}' for t, v in value.items() if v > 256] + [f'#define {PREFIX.upper()}TABLESIZE {len(T["table"]) - 1}         /* the last place in the two long tables */', '']
    for n, L in T.items():
        out.append(f'short {PREFIX}{n}[] = {{          /* {SAYS[n]} */')
        out += ['    ' + ' '.join(f'{x},' for x in L[i:i + 20]) for i in range(0, len(L), 20)] + ['};', '']
    return '\n'.join(out)

if __name__ == '__main__':
    if set(sys.argv[1:]) - {'--write'}: sys.exit(__doc__)
    new = listing(GRAMMAR.read_text())
    if '--write' in sys.argv: TABLES.write_text(new); print(f'{TABLES.name} written'); sys.exit(0)
    same = TABLES.exists() and TABLES.read_text() == new; print(f'{TABLES.name} is ' + ('what the grammar gives' if same else 'NOT what the grammar gives (--write makes it anew)')); sys.exit(not same)
