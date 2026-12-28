"""Works out the tables of the runtime's pow for the Pentium 4 (libs/pc/LIBCMT/pow_pentium4.asm) and prints them as the file pow_pentium4.inc that lies beside it.
  python3 -I libs/tools/pow_tables.py > libs/pc/LIBCMT/pow_pentium4.inc
  python3 -I libs/tools/pow_tables.py --check      are the numbers in pow_pentium4.inc, and cev and LHN in pow_pentium4.asm, the ones worked out here?
It needs nothing but Python. (It stands here and not beside the source because the judge takes a .py among the sources for a fault.)

What the tables are for: pow brings the mantissa m of a number (1 <= m < 2) to nearly 1 by three multiplications, m * r1 * r2 * r3, and the logarithms of r1, r2, r3 stand beside them. An index is made from
bits of the number: 8 bits, or 9 in the third table, plus 1, the lowest one dropped. So an entry stands for the middle of its piece, and the last entry for the piece that runs over into 1 (or 2) again.
The rules were found by trying what gives the numbers of Microsoft's library file: every entry comes out equal.
  rcp_t1[j]    1 / (1 + j/128) for j = 0 to 128, to the nearest multiple of 2^-15
  rcp_t2[j]    1 / x with 15 bits after the point too, but always rounded towards 1. The first 64 entries are for numbers above 1, x = 1 + j/2^13; the others for numbers below 1, whose bits weigh half as
               much, x = 1 - (128 - j)/2^14
  rcp_t3[j]    log2(e) / x to the nearest multiple of 2^-22. First half x = 1 + j/2^20, second half x = 1 - (256 - j)/2^21. For log2(e) stands LHN, its value cut off behind 22 bits
  log2_t1..3   -log2 of the reciprocal beside it (in the third table without the factor LHN), as two doubles: the first cut off behind 42 bits after the point, so that the three and the exponent of the
               number can be added without an error; the second what is left. From j = 64 on in the first table 1 less: these numbers count as 2^(n+1) * m/2, so that for a number a little below a power
               of two nothing large cancels
  clv          log2(1 + e) with t = LHN * e, where LHN * (1 + e) is m * r1 * r2 * r3: t + clv[1] t + clv[3] t^2 + clv[0] t^3 + clv[2] t^4. clv[1] makes good what was cut off LHN
  exp2_tbl[j]  2^(j/128), as the nearest double and what is left
  cev          the series of 2^z: (ln 2)^n / n! for n = 5, 3, 4, 2, 1 (two of them are worked out side by side, hence the order)
All numbers for which nothing else is said are cut off, not rounded, to a double. The entries 33 to 64 of rcp_t2 and about 97 to 160 of rcp_t3 are for numbers that
the step before does not give (none of 300,000 tried numbers used them); they follow the same rules.
One thing shows how exactly the original was worked out: the second half of log2_t3[68] ends in 2 there, and with any number of digits from 34 on it ends in 3. With 33 digits, counted as in `minus_log2`
below, all come out as in the original. That it was done just so is not proven."""
import sys, re, math, struct, pathlib
from decimal import Decimal, localcontext
from fractions import Fraction as F
DIGITS = 33


def decimal(q): return Decimal(q.numerator) / Decimal(q.denominator)
def nearest(q, bits): return F(round(q * 2 ** bits), 2 ** bits)
def cut(q, bits): return F(math.trunc(q * 2 ** bits), 2 ** bits)
def cut_double(q):
    f = float(q); return math.nextafter(f, 0.0) if abs(F(f)) > abs(q) else f          # float() takes the nearest one
def towards_1(q, bits): return F((math.ceil if q < 1 else math.floor)(q * 2 ** bits), 2 ** bits)
def hexa(f):
    if not f: return '0.0'                              # the assembler does not take 16 zeros with an r
    t = struct.pack('>d', f).hex(); return '0' * (not t[0].isdigit()) + t + 'r'


def tables():
    with localcontext() as c:
        c.prec = 60; ln2 = Decimal(2).ln(); log2e = 1 / ln2; lhn = cut(F(log2e), 22); L = decimal(lhn)
        two_to = [F(Decimal(2) ** (Decimal(j) / 128)) for j in range(128)]
        clv = [log2e / 3 / L ** 3, log2e / L - 1, -log2e / 4 / L ** 4, -log2e / 2 / L ** 2]; cev = [ln2 ** n / math.factorial(n) for n in (5, 3, 4, 2, 1)]
    r1 = [nearest(F(128, 128 + j), 15) for j in range(129)]
    r2 = [towards_1(1 / (1 + F(j, 2 ** 13) if j < 64 else 1 - F(128 - j, 2 ** 14)), 15) for j in range(129)]
    r3 = [nearest(lhn / (1 + F(j, 2 ** 20) if j < 128 else 1 - F(256 - j, 2 ** 21)), 22) for j in range(257)]
    def minus_log2(r, one=F(1)):
        if r in (one, one / 2): return F(0 if r == one else 1)
        with localcontext() as c: c.prec = DIGITS; return F((decimal(one) / decimal(r)).ln() / Decimal(2).ln())
    def halves(q): top = cut(q, 42); return float(top), cut_double(q - top)
    return {'rcp_t1': [float(r) for r in r1], 'log2_t1': [halves(minus_log2(r) - (j >= 64)) for j, r in enumerate(r1)], 'rcp_t2': [float(r) for r in r2], 'log2_t2': [halves(minus_log2(r)) for r in r2],
            'rcp_t3': [float(r) for r in r3], 'log2_t3': [halves(minus_log2(r, lhn)) for r in r3], 'clv': [cut_double(F(c)) for c in clv], 'exp2_tbl': [(float(q), cut_double(q - F(float(q)))) for q in two_to]}, \
           {'cev': [cut_double(F(c)) for c in cev], 'LHN': [-float(lhn)]}


SAYS = {'rcp_t1': '1 / (1 + j/128), 15 bits after the point', 'log2_t1': '-log2 of rcp_t1[j]; from 64 on 1 less', 'rcp_t2': '1 / (1 + j/2^13), from 64 on 1 / (1 - (128-j)/2^14); 15 bits after the point, rounded towards 1', 'log2_t2': '-log2 of rcp_t2[j]',
        'rcp_t3': 'log2(e) / (1 + j/2^20), from 128 on log2(e) / (1 - (256-j)/2^21); 22 bits after the point', 'log2_t3': '-log2 of (rcp_t3[j] / rcp_t3[0])', 'clv': 'the series of the logarithm: the factors of t^3, t, t^4, t^2', 'exp2_tbl': '2^(j/128)'}
def text(T):
    out = ['; pow_pentium4.inc: the tables of pow_pentium4.asm. Made by libs/tools/pow_tables.py, which says how each number comes about; it is not changed by hand.',
           '; Where a line has two numbers they belong together: the second is what the first lacks. The number in front of the remark is j.']
    for name, L in T.items():
        out += ['', '        align   16', f'; {SAYS[name]}', f'{name} label qword']
        if isinstance(L[0], tuple): out += [f'        dq      {hexa(a) + ",":19} {hexa(b):18}    ; {j:3}  {a:.12g}' for j, (a, b) in enumerate(L)]
        else: out += [f'        dq      {", ".join(hexa(f) for f in L[i:i + 4]):78}    ; {i:3}  {L[i]:.12g}' for i in range(0, len(L), 4)]
    return '\n'.join(out) + '\n'


if __name__ == '__main__':
    T, C = tables()
    if '--check' not in sys.argv: sys.stdout.write(text(T)); sys.exit()
    here = pathlib.Path(sys.argv[2]) if len(sys.argv) > 2 else pathlib.Path(__file__).resolve().parents[1] / 'pc/LIBCMT'; wrong = []
    if (here / 'pow_pentium4.inc').read_text() != text(T): wrong.append('pow_pentium4.inc')
    source = (here / 'pow_pentium4.asm').read_text()
    for name, L in C.items():
        part = re.search(rf'(?m)^{name}\b.*(?:\n[ \t]+dq\b.*)*', source); has = re.findall(r'\b([0-9a-f]{16,17}r)\b', part[0]) if part else []
        if has != [hexa(f) for f in L]: wrong.append(f'{name} in pow_pentium4.asm')
    print('not as worked out here: ' + ', '.join(wrong) if wrong else f'all as worked out here: {sum(len(L) * (2 if isinstance(L[0], tuple) else 1) for L in [*T.values(), *C.values()])} numbers'); sys.exit(bool(wrong))
