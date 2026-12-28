"""Shows that our versions of the eight members of d3dx8.lib that Intel's compilers made do what Microsoft's do: calls both with the same inputs and compares every bit (tools/test.cpp).
  python3 -I libs/pc-by-behaviour/tools/run.py                  all functions, 200,000 inputs each
  ... -n 1000000     so many inputs     ... -s 7   other inputs (the seed; the same seed gives the same inputs)     ... -v 3   shows up to 3 differences of each function
  ... <name> ...     these functions or members only
Needs what the project's build needs (docs/setting-up.md): the compiler, wibo, Visual Studio's and the DirectX kit's headers and libraries. Exit status 0: all equal; 1: not; 2: something is missing or does not build.
What it builds lies in build/pc-by-behaviour. One program after the other, never two at once."""
import pathlib, struct, subprocess, sys
R = pathlib.Path(__file__).resolve().parents[3]; HERE = pathlib.Path(__file__).resolve().parents[1]; B = R / 'build/pc-by-behaviour'
sys.path[:0] = [str(R / 'tools/link'), str(R / 'tools')]
import libs
MEMBERS = 'ssefasttable ssefasttable2 d3dxmathsse d3dxmathsse2 d3dxquatsse d3dxquatsse2 d3dxtrigsse d3dxtrigsse2'.split()
FLAGS = ['/nologo', '/c', '/W3', '/O2', '/GX-', '/Zl']
rel = lambda p: str(p.relative_to(R))

def run(*command, **more): return subprocess.run([str(libs.W), *map(str, command)], cwd=R, env={}, capture_output=True, text=True, errors='replace', **more)

def stop(words): print(words, file=sys.stderr); sys.exit(2)

def microsofts(path):
    """Writes Microsoft's members as objects of their own, with sse_ and sse2_ in capitals in all names -> their paths"""
    out = {}
    for name, data, _ in libs.members(path.read_bytes()):
        member = name.replace('\\', '/').split('/')[-1].lower().removesuffix('.obj')
        if member not in MEMBERS: continue
        symbols, count = struct.unpack_from('<II', data, 8); names = symbols + 18 * count          # behind the symbols lie the names that are longer than 8 letters: all that matter here
        f = B / f'microsoft-{member}.obj'; f.write_bytes(data[:names] + data[names:].replace(b'?sse_', b'?SSE_').replace(b'?sse2_', b'?SSE2_')); out[member] = f
    if len(out) != len(MEMBERS): stop(f'{path}: not all eight members are in it')
    return [out[m] for m in MEMBERS]

def build():
    have = libs.find()
    if not have: stop('the libraries are not all there: ' + str(libs.why()))
    roots = libs.roots(); kit = roots[libs.VS] / 'Vc7'; B.mkdir(parents=True, exist_ok=True)
    folders = [R / 'libs/pc/D3DX8/math', roots[libs.DX] / 'include', R / 'toolchain/msvc7.0/Include', kit / 'include', kit / 'PlatformSDK/Include']
    objects = microsofts(pathlib.Path(have['d3dx8.lib']))
    for f in [*(HERE / 'D3DX8' / f'{m}.cpp' for m in MEMBERS), HERE / 'tools/test.cpp']:
        o = B / (f.stem + '.obj'); o.unlink(missing_ok=True)
        p = run(libs.BIN / 'CL.EXE', *FLAGS, *[f'/I{rel(d)}' for d in folders], f'/Fo{rel(o)}', rel(f))
        if not o.exists() or 'warning' in p.stdout: print(p.stdout + p.stderr)
        if not o.exists(): stop(f'{rel(f)} does not compile')
        objects.append(o)
    exe = B / 'test.exe'; exe.unlink(missing_ok=True)
    p = run(libs.BIN / 'LINK.EXE', '/NOLOGO', '/INCREMENTAL:NO', '/OPT:NOICF', '/SUBSYSTEM:CONSOLE', '/NODEFAULTLIB', f'/OUT:{rel(exe)}', *map(rel, objects), rel(pathlib.Path(have['libcmt.lib'])), rel(pathlib.Path(have['kernel32.lib'])))
    if not exe.exists(): stop('does not link:\n' + p.stdout[:3000])
    return exe

if __name__ == '__main__':
    a = sys.argv[1:]; n, seed, show, names = 200000, 1, 0, []
    while a:
        x = a.pop(0)
        if x in ('-n', '-s', '-v'):
            v = int(a.pop(0))
            if x == '-n': n = v
            elif x == '-s': seed = v
            else: show = v
        elif x.startswith('-'): sys.exit(__doc__)
        else: names.append(x)
    p = run(rel(build()), n, seed, show, *names, timeout=3600)
    print('member\tfunction\tinputs\tof them all numbers finite\tfloats written\tdifferent\tdifferent only in the bits of a NaN'); print(p.stdout, end=''); print(p.stderr, end='', file=sys.stderr)
    rows = [l.split('\t') for l in p.stdout.splitlines() if l.count('\t') == 6]; good = sum(r[5] == r[6] == '0' for r in rows)
    print(f'{good} of {len(rows)} functions: every bit equal' + ('' if p.returncode in (0, 1) else f'; the program ended with {p.returncode}')); sys.exit(0 if p.returncode == 0 and rows and good == len(rows) else 1)
