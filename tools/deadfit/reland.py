"""reland.py FIT.tsv: bring the landed stand-ins in src/ to another fit, touching only the functions that differ (op322).

A function whose place alone changed keeps its text; one whose size or relocation count changed is taken out and written
again by land.py (filler only). Functions the fit no longer has are removed. Run from the worktree root."""
import os
import re
import subprocess
import sys

sys.path.insert(0, 'tools')
sys.path.insert(0, 'build/deadfit')
import land       # noqa: E402  (build/deadfit/land.py, not tools/land.py)
import lr2paths   # noqa: E402

BLOCK = re.compile(r'// STAND-IN, size fitted: PS2 (?:has )?(?P<n>[\w:~]+)[^\n]*\n// Its section \((?P<z>\d+) bytes, (?P<r>\d+) reloc[^\n]*\n'
                   r'(?://[^\n]*\n)*[^/\n][^\n]*\n\{\n(?:.*?\n)??\}\n', re.S)
ADDR = re.compile(r'^// FUNCTION: LEGORACERS2 0x([0-9a-fA-F]+)[ \t]*$', re.M)

want = {}
for l in open(sys.argv[1]):
    if l[0] != '#':
        v = l.rstrip('\n').split('\t')
        want[(v[0], v[1])] = (v[2], int(v[3]), int(v[4]))
# A class no header declares is defined in front of its first stand-in: when one member changes, the whole class is written again.
CLS = re.compile(r'// STAND-IN: PS2 class that no PC code uses[^\n]*\nclass (\w+) \{\n(?:[^\n]*\n)*?\};\n\n?')
src = {}
for f in lr2paths.src_files():
    if f.endswith('.cpp') and 'STAND-IN, size fitted' in open(f, encoding='latin1').read():
        src[os.path.basename(f).replace(' ', '_').lower() + '.obj'] = f
seen, moved, resize, gone = set(), [], set(), 0
for o, f in src.items():
    t, crlf = land.rd(f)
    state = {}
    for m in BLOCK.finditer(t):
        a = ADDR.search(t, m.end())
        state[m['n']] = ('0x%06x' % int(a[1], 16) if a else 'END', int(m['z']), int(m['r']))
    fitted = {n: v for (n, ob), v in want.items() if ob == o}
    anew = {c for c in land.LOCAL if any(state.get(n) != fitted.get(n) for n in {*state, *fitted} if n.startswith(c + '::'))}
    for m in reversed(list(BLOCK.finditer(t))):
        k = (m['n'], o)
        a = ADDR.search(t, m.end())
        have = ('0x%06x' % int(a[1], 16) if a else 'END', int(m['z']), int(m['r']))
        seen.add(k)
        if want.get(k) == have and k[0].split('::')[0] not in anew:
            continue
        if k not in want:
            gone += 1
        elif k[0].split('::')[0] in anew:
            resize.add(k)
        elif want[k][1:] == have[1:]:
            moved.append((k, m[0].rstrip('\n')))
        else:
            resize.add(k)
        t = t[:m.start()] + t[m.end():].lstrip('\n')
    t = CLS.sub(lambda m: '' if m[1] in anew else m[0], t)
    for k, b in reversed(moved):
        if k[1] == o:
            t = land.insert(t, want[k][0], b)
    land.wr(f, t, crlf)
resize |= set(want) - seen
print('unchanged', len(seen) - len(moved) - gone - len(resize & seen), 'moved', len(moved), 'to write', len(resize), 'removed', gone, flush=True)
if resize:
    p = 'build/deadfit/reland.tsv'
    open(p, 'w', newline='\n').write('# part of a fit\n' + ''.join('\t'.join([*k, want[k][0], str(want[k][1]), str(want[k][2])]) + '\n' for k in want if k in resize))
    subprocess.run([sys.executable, 'build/deadfit/land.py', p], check=True)

# Neighbours that share a place keep the fit's order: the linker's sort is not stable, so the order counts.
rank = {k: i for i, k in enumerate(want)}
swapped = 0
for o, f in src.items():
    t, crlf = land.rd(f)
    ms = [m for m in BLOCK.finditer(t) if (m['n'], o) in rank]
    groups = {}
    for m in ms:
        a = ADDR.search(t, m.end())
        groups.setdefault(a.start() if a else -1, []).append(m)
    put = []
    for g in groups.values():
        for m, n in zip(g, sorted(g, key=lambda x: rank[(x['n'], o)])):
            if m is not n:
                put.append((m.start(), m.end(), n[0]))
    for a, b, new in sorted(put, reverse=True):
        t = t[:a] + new + t[b:]
    if put:
        swapped += len(put)
        land.wr(f, t, crlf)
print('reordered in place', swapped)
