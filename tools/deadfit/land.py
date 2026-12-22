"""land.py FIT.tsv [--dry]: write a fit (solio.py save) into src/: every function at its fitted place with its fitted section
size (padded to 16) and relocation count.

An existing stand-in keeps its reconstructed body when the fit keeps its key, or when padding in front of the body reaches
the key; otherwise the body becomes filler of the wanted size. Filler (measured, VC6 /Ox): `rand();` = 5 bytes and one
relocation, `fill++;` on a volatile local = no relocation. Sizes are measured by compiling the unit, never computed.
New functions take their signature from our headers; a class that no header declares is defined in the .cpp."""
import collections
import concurrent.futures
import glob
import json
import os
import re
import struct
import subprocess
import sys

sys.path.insert(0, 'build/deadfit')
sys.path.insert(0, 'tools')
import lr2paths   # noqa: E402

W = 'build/deadfit/'
ROOT = os.path.abspath('.')
TAGLINE = re.compile(r'^// STAND-IN(?: \(op304\)|, size fitted)?: PS2 (\S.*?) (?:is dead-stripped there|has )?')
OLD = re.compile(r'(?:^|\n)(// STAND-IN(?: \(op304\))?: PS2 (?:has )?(?P<n>[\w:~]+)[^\n]*\n(?://[^\n]*\n)*)(?P<b>[^/\n][^\n]*\n\{\n(?:.*?\n)??\}\n)', re.S)
MAXROUND = 14
EARLY = set()
PERLINE = {'rand();': 6, 'ForceGameObjectLinking();': 3}
# PS2 classes no header of ours declares (nothing on PC uses them): defined in the .cpp in front of their first function.
# Return types are guesses except GetObjectSize (int in every class).
LOCAL = {
    'cForceSpring': 'void SetWRPos(int p_end, Vector& p_pos);|void PreparePhysics();|int GetObjectSize();',
    'cForceUniJoint': 'void PreparePhysics();|void UpdatePhysics();|int GetObjectSize();|int GetSpecialType();',
    'cBrickCollisionBox': 'void Enclose(const Vector& p_point) const;|int FindSpan(const Vector& p_dir, float& p_min, float& p_max) const;|int Intersect(const Vector* p_axes) const;',
    'cVizGameObject': 'void InitialiseObject();|void ShutDownObject();|void Render();|int GetObjectSize();',
    'cLightEvent': 'void Execute();',
    'cModelTracker': 'void DeleteAllModels();',
    'cProceduralTexture': 'void Initialise();|void LockBitmap();|void UnlockBitmap();',
    'sDirectoryName': 'void GetSmallerName(String24& p_out);|void SetName(const char* p_name);',
}


def rd(p):
    t = open(p, newline='', encoding='latin1').read()
    return t.replace('\r\n', '\n'), '\r\n' in t


def wr(p, t, crlf):
    t = t.replace('\n', '\r\n') if crlf else t
    if open(p, newline='', encoding='latin1').read() != t:
        open(p, 'w', newline='', encoding='latin1').write(t)


def flags():
    un = {}
    for mk in glob.glob('build/CMakeFiles/*/build.make'):
        ff = os.path.join(os.path.dirname(mk), 'flags.make')
        fl = dict(re.findall(r'^CXX_(\w+) = (.*)$', open(ff).read(), re.M)) if os.path.exists(ff) else {}
        for l in open(mk):
            m = re.search(r'/nologo /TP (.*) /Fo(\S+) /Fd\S+ -c "?([^"\n]+)"?', l)
            if m:
                a = re.sub(r'\$\(CXX_(\w+)\)', lambda k: fl.get(k[1], ''), m[1])
                un[os.path.basename(m[2].replace('\\', '/')).lower()] = ([x.replace('"', '') for x in re.findall(r'(?:[^\s"]|"[^"]*")+', a)], m[3])
    return un


def sections(obj):
    """{symbol: (padded size, relocations)} of the .text COMDATs"""
    d = open(obj, 'rb').read()
    _, ns, _, ps, nsy, _, _ = struct.unpack_from('<HHIIIHH', d)
    st = ps + 18 * nsy
    sec = [(d[20 + 40 * i:28 + 40 * i].rstrip(b'\0'), struct.unpack_from('<I', d, 36 + 40 * i)[0], struct.unpack_from('<H', d, 52 + 40 * i)[0]) for i in range(ns)]
    out, i = {}, 0
    while i < nsy:
        r = d[ps + 18 * i:ps + 18 * i + 18]
        nm = d[st + struct.unpack('<I', r[4:8])[0]:].split(b'\0', 1)[0] if r[:4] == b'\0\0\0\0' else r[:8].rstrip(b'\0')
        _, sn, ty, sc, ax = struct.unpack('<IhHBB', r[8:18])
        if sn > 0 and sc in (2, 3) and ty == 0x20 and sec[sn - 1][0] == b'.text':
            out[nm.decode('latin1')] = ((sec[sn - 1][1] + 15) // 16 * 16, sec[sn - 1][2])
        i += 1 + ax
    return out


def compile_units(objs, un):
    tmp = os.path.join(ROOT, 'build', 'deadfit', 'landobj')
    os.makedirs(tmp, exist_ok=True)

    def one(o):
        a, src = un[o]
        t = os.path.join(tmp, 't' + o.replace('.', '_'))
        os.makedirs(t, exist_ok=True)
        p = subprocess.run(['cl', '/nologo', *a, '/Fo' + os.path.join(tmp, o), '/Fd' + t + '\\', '-c', src], capture_output=True, text=True,
                           errors='replace', env=dict(os.environ, TEMP=t, TMP=t), cwd=ROOT)
        return o, (None if p.returncode else sections(os.path.join(tmp, o))), p.stdout + p.stderr
    with concurrent.futures.ThreadPoolExecutor(4) as ex:
        return {o: (s, m) for o, s, m in ex.map(one, objs)}


def class_bodies():
    out = collections.defaultdict(list)
    for f in lr2paths.src_files():
        if not f.endswith(('.h', '.cpp')):
            continue
        t = rd(f)[0]
        for m in re.finditer(r'^[ \t]*(?:class|struct)\s+(\w+)[^;{()]*\{', t, re.M):
            i, d = m.end(), 1
            while d and i < len(t):
                d += {'{': 1, '}': -1}.get(t[i], 0)
                i += 1
            out[m[1]].append(t[m.end():i])
    return out


def signature(cls, fn, bodies, demangled):
    """'ret Class::Fn(params) const' from the header; None when no header declares it"""
    for b in bodies.get(cls, ()):
        c = re.sub(r'\b(public|private|protected)\s*:', ';', re.sub(r'//[^\n]*', '', b))
        hits = re.findall(r'(?:^|[;{}:])\s*((?:virtual |static |inline )*)([\w:<>]+(?:\s+[\w:<>]+)*?[\s*&]+)%s\s*\(([^;{}]*?)\)\s*(const)?\s*(?:= 0)?\s*;' % re.escape(fn), c)
        if hits:
            want = params_n(demangled)
            hits.sort(key=lambda h: abs(count(h[2]) - want))
            q, ret, par, cst = hits[0]
            par = re.sub(r'\s*=\s*[^,]+', '', ' '.join(par.split()))
            return '%s%s::%s(%s)%s' % (' '.join(ret.split()) + ' ', cls, fn, par, ' const' if cst else '')
    return None


def count(p):
    p = p.strip()
    return 0 if p in ('', 'void') else p.count(',') + 1


def params_n(d):
    m = re.search(r'\((.*)\)', d or '()')
    return count(m[1])


def ret_type(sig):
    head = sig.split('(')[0]
    return head[:head.rindex(' ') + 1].strip() if ' ' in head else ''


def early_units():
    """objects in front of the first one that calls rand() by itself: a call there would pull rand.obj out of LIBCMT too early
    (_acos and _pow then move, DF-4), so their filler calls a function of the game's own objects"""
    out = set()
    for l in open('tools/link_order.txt'):
        f = l.strip().split('/')[-1]
        if f.startswith('Weapon CorkScrew'):
            break
        if f and f[0] != '#':
            out.add(f.replace(' ', '_').lower() + '.obj')
    return out


def filler(calls, incs, sig, tail=True, obj=''):
    out = ''
    call = 'ForceGameObjectLinking();' if obj in EARLY else 'rand();'
    t = ret_type(sig).replace('static ', '') if tail else 'void'
    isflt = t == 'float'            # `return 0;` would load a constant: one relocation
    byval = tail and call == 'rand();' and calls > 0 and not re.search(r'[*&]$|^(void|int|float|char|short|unsigned.*)$', t)
    if incs or isflt or byval:
        out += '\tvolatile int fill;\n\n'
    if calls:
        out += ''.join('\t%s\n' % ' '.join([call] * min(PERLINE[call], calls - k)) for k in range(0, calls, PERLINE[call]))
    if incs:
        out += ''.join('\t%s\n' % ' '.join(['fill++;'] * min(6, incs - k)) for k in range(0, incs, 6))
    if byval:                       # returning a class copies it (16 bytes and more): no return at all
        return out + '\n\tfor (;;) {\n\t\tfill++;\n\t}\n'
    if tail and not re.match(r'(static )?void$', ret_type(sig)):
        plain = t.endswith('*') or t in ('int', 'float', 'unsigned int', 'unsigned char', 'char', 'short', 'unsigned short')
        out += '\n\treturn %s;\n' % ('(float) fill' if isflt else '0' if plain else '*(%s*) 0' % t.rstrip('& '))
    return out


def tag(name, dem, z, r, kept, padded):
    t = '// STAND-IN, size fitted: PS2 %s is dead-stripped there and uncalled here, so /OPT:REF discards it.\n' % name
    t += '// Its section (%d bytes, %d relocations) and its place decide which copy of a folded function survives; both are fitted,\n' % (z, r)
    t += '// not evidence (layout rules section 12). '
    t += ('The name and parameters are PS2\'s, the body is a reconstruction%s.\n' % (' behind filler' if padded else '')) if kept else 'Only the name and parameters are PS2\'s.\n'
    return t


def main():
    EARLY.update(early_units())
    fit = {}
    for l in open(sys.argv[1]):
        if l[0] != '#':
            v = l.rstrip('\n').split('\t')
            fit[(v[0], v[1])] = (v[2], int(v[3]), int(v[4]))
    names = json.load(open(W + 'realx.txt.names'))
    order = [(n[0], n[1]) for n in names]
    dem = {(n[0], n[1]): n[5] for n in names}
    bodies = class_bodies()
    un = flags()
    objs = sorted({o for _, o in list(fit)} | {o for n, o in order if dem[(n, o)] is None})
    src, old = {}, {}
    for o in objs:
        p = lr2paths.srcfile(o)
        t, c = rd(p)
        pos = 0
        while True:
            m = OLD.search(t, pos)
            if not m:
                break
            if dem.get((m['n'], o), '') is not None:    # not one the fit moves (a carrier of pool constants): leave it
                pos = m.end() - 1
                continue
            old[(m['n'], o)] = m['b'].rstrip('\n')
            s = m.start() + (1 if t[m.start()] == '\n' else 0)
            t = t[:s] + t[m.end():].lstrip('\n')
        src[o] = (p, t.rstrip('\n') + '\n', c)
    lost = [k for k in order if dem[k] is None and k not in old]
    print('stand-ins taken out', len(old), 'of', sum(d is None for d in dem.values()), 'not found', lost)
    items, nodecl, local = {}, [], {}
    for k in order:
        if k not in fit:
            continue
        cls, fn = k[0].split('::')[-2:]
        if k in old:
            sig = old[k].split('\n{')[0]
        else:
            sig = signature(cls, fn, bodies, dem[k])
            if sig is None and cls in LOCAL:
                d = next(x for x in LOCAL[cls].split('|') if ' %s(' % fn in x)
                sig = re.sub(r' (?=%s\()' % fn, ' %s::' % cls, d.rstrip(';'), count=1)
                local.setdefault(cls, []).append((k, d))
            if sig is None:
                nodecl.append((k, dem[k]))
                continue
        items[k] = dict(sig=sig, keep=k in old, calls=0, incs=0, z=fit[k][1], r=fit[k][2], at=fit[k][0], cls=cls, fn=fn, done=False, n=0)
    print('written', len(items), 'no declaration', len(nodecl))
    for x in nodecl:
        print('  ', *x)
    if '--dry' in sys.argv:
        for k, i in items.items():
            print('  ', i['sig'].replace('\n', ' ')[:120], i['z'], i['r'])
        return

    first = {}
    for cls, l in local.items():
        first[l[0][0]] = '// STAND-IN: PS2 class that no PC code uses; only its discarded functions are declared.\nclass %s {\npublic:\n%s};\n\n' % (
            cls, ''.join('\t%s\n' % d for _, d in l))

    def render(k):
        i = items[k]
        if i['keep']:
            b = old[k]
            if i['calls'] or i['incs']:
                h, rest = b.split('\n{\n', 1)
                b = h + '\n{\n' + filler(i['calls'], i['incs'], 'void f()', False, k[1]) + '\n' + rest
        else:
            b = i['sig'] + '\n{\n' + filler(i['calls'], i['incs'], i['sig'], True, k[1]) + '}'
        return first.get(k, '') + tag(k[0], dem[k], i['z'], i['r'], i['keep'], bool(i['calls'] or i['incs'])) + b

    def write():
        for o in objs:
            p, t, c = src[o]
            for k in order:
                if k[1] == o and k in items:
                    t = insert(t, items[k]['at'], render(k))
            if o in norand:
                i = t.index('// STAND-IN')
                t = t[:i] + ('void ForceGameObjectLinking();' if o in EARLY else 'extern "C" int __cdecl rand(void);') + ' // for the stand-ins\n\n' + t[i:]
            wr(p, t, c)
    live, norand = set(objs), set()
    for rnd in range(MAXROUND):
        write()
        res = compile_units(sorted(live), un)
        open_ = 0
        for o in list(live):
            s, msg = res[o]
            if s is None and re.search(r"'(rand|ForceGameObjectLinking)' : undeclared", msg) and o not in norand:
                norand.add(o)
                open_ += 1
                continue
            if s is None:
                sys.exit('%s does not compile:\n%s' % (o, msg[-1500:]))
            allok = True
            for k, i in items.items():
                if k[1] != o:
                    continue
                pre = '?%s@%s@@' % (i['fn'], i['cls'])
                got = [v for n, v in s.items() if n.startswith(pre)]
                if len(got) != 1 and (i['z'], i['r']) in got:
                    continue
                if not got:
                    sys.exit('no section for %s in %s' % (k[0], o))
                z, r = got[0]
                if (z, r) == (i['z'], i['r']):
                    continue
                allok = False
                open_ += 1
                if i['keep'] and (r > i['r'] or z > i['z']):
                    i.update(keep=False, calls=i['r'], incs=0)          # the reconstruction is too large: filler only
                elif r != i['r']:
                    i['calls'] += i['r'] - r
                elif z < i['z']:
                    i['incs'] += max(1, (i['z'] - z) // 16)
                else:
                    i['incs'] -= 1
                    if i['incs'] < 0:
                        i['incs'] = 0
                        i['bad'] = (z, r)
            if allok:
                live.discard(o)
        print('round', rnd, 'open', open_, flush=True)
        if not live:
            break
    bad = [(k[0], i['z'], i['r'], i.get('bad')) for k, i in items.items() if k[1] in live]
    print('kept reconstructions', sum(i['keep'] for i in items.values()), 'of which padded', sum(i['keep'] and bool(i['calls'] or i['incs']) for i in items.values()),
          'filler only', sum(not i['keep'] for i in items.values()), 'units with an open size', bad[:20])


def insert(t, anchor, text):
    if anchor == 'END':
        return t.rstrip('\n') + '\n\n' + text + '\n'
    L = t.split('\n')
    pat = re.compile(r'^// FUNCTION: LEGORACERS2 0x0*%s\b' % anchor[2:], re.I)
    i = next(k for k, l in enumerate(L) if pat.match(l))
    while i > 0 and L[i - 1].startswith('//'):
        i -= 1
    return '\n'.join(L[:i]) + '\n' + text + '\n\n' + '\n'.join(L[i:])


if __name__ == '__main__':
    main()
