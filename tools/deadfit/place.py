"""place.py [apply|clean] [NAMES...]: insert the dead-function blocks of bodies/*.txt into clean copies of src/*.cpp.

Block file format (several blocks per file):
  @@ <cpp file> | <Class::Method> | <anchor>
  <definition text>
anchor = 0xADDR (in front of the function annotated with that address) or END (end of the file).
place.json {name: anchor} overrides the anchors (written by the placement search).
The blocks are taken out of the current sources first, so a run never stacks on an earlier one."""
import sys, os, re, json, glob, subprocess, collections
sys.path.insert(0, 'tools')
import lr2paths

S = 'build/deadfit'
BASE = '739a8e440780f9af14d1c77ee84ea45ec6b95927'  # integration commit the blocks are inserted into
TAG = ('// STAND-IN (op304): PS2 %s is dead-stripped there and uncalled here, so /OPT:REF discards it.\n'
       '// Name and parameters are PS2\'s; the body and its place in this file are reconstructions (place fitted to the\n'
       '// ICF fold survivors, see notes/layout_rules.md section 12).\n')

LIVE = {'cMemorySystem::ReadAllMemory': ('// STAND-IN (op304): PS2 has %s as an empty function; nothing calls it here, so /OPT:REF discards it.\n'
        "// Name and parameters are PS2's; the body and its place in this file are reconstructions (place fitted to the\n"
        '// ICF fold survivors, see notes/layout_rules.md section 12).\n')}


NEW = ('// STAND-IN (op304): PS2 %s is dead-stripped there and uncalled here, so /OPT:REF discards it.\n'
       '// Name and parameters are PS2\'s, the body is a reconstruction. ')
WHERE = {'order': 'Its place agrees with the order of PS2\'s list of\n// unreferenced symbols; within that it is fitted to the ICF fold survivors, which is not evidence\n// (notes/layout_rules.md section 12).\n',
         'none': 'Its place in this file is only fitted to the ICF\n// fold survivors, which is not evidence (notes/layout_rules.md section 12).\n'}


def newtag(b, cons):
    n = b['name']
    if n in LIVE:
        return LIVE[n] % n + sizenote(n)
    return NEW % n + WHERE['order' if (n.split('(')[0], b['file'][4:] + '.obj') in cons else 'none'] + sizenote(n)


FORM = set("""cFile::GetToEndOfFile cLegoBrickObject::TagBrick cLegoBrickObject::UntagBrick scChilds::IsEmpty cMenuManager::GetMenuPos
cBrickManager::GetCurrentChassisUniqueID scXSpanList::GetInfoTag scZSpanList::GetInfoTag cWaterSheet::GetObjectSize
cWaterCourse::GetObjectSize""".split())
TEXT = {
 'cCarBuilderManager::GetCarBuilderWorldDir': "one string for each of the five worlds (PS2 has six literals, one can be the jump table)",
 'cFileCat::IsMipFile': "no literal, as on PS2", 'cFileCat::IsNomipFile': "no literal, as on PS2",
 'cFileCat::ConvertNomipToMip': "no literal, as on PS2", 'cFileCat::ConvertMipToNomip': "no literal, as on PS2",
 'vzVertexPack::CheckIfReset': "one string, as on PS2", 'vzTrianglePack::CheckIfReset': "the string of vzVertexPack::CheckIfReset (PS2 lists no other)"}
LACKS = {'cObjectChecker::BackupObject', 'cTerrain2::eCreateOcclusion', 'scListPtr::BuildPointerList'}


def sizenote(n):
    n = n.split('(')[0]
    if n == 'cMemorySystem::ReadAllMemory':
        return '// Size evidence: PS2\'s body is empty.\n'
    if n in FORM:
        return '// Size evidence: one plain access or constant; it cannot leave the smallest (16-byte) section.\n'
    if n in TEXT:
        return '// Size evidence: none for the size itself; the body has %s.\n' % TEXT[n]
    if n in LACKS:
        return '// Size evidence: none. PS2\'s body owns one literal of unknown use that this one lacks.\n'
    return '// Size evidence: none.\n'


def blocks():
    out = []
    for p in sorted(glob.glob(S + '/bodies/*.txt')):
        cur = None
        for l in open(p):
            if l.startswith('@@'):
                f, n, a = [x.strip() for x in l[2:].split('|')]
                # 'file' is only a key: src/<object name without .obj>; lr2paths finds the real path
                cur = dict(file='src/' + lr2paths.unit_name(f).replace(' ', '_').lower(), name=n, anchor=a, text='')
                out.append(cur)
            elif cur is not None:
                cur['text'] += l
    return out


def insert(src, anchor, text):
    lines = src.split('\n')
    if anchor == 'END':
        return src.rstrip('\n') + '\n\n' + text + '\n'
    pat = re.compile(r'^// FUNCTION: LEGORACERS2 0x0*%s\b' % anchor[2:].lower(), re.I)
    i = next(k for k, l in enumerate(lines) if pat.match(l))
    while i > 0 and lines[i - 1].startswith('//'):
        i -= 1
    return '\n'.join(lines[:i]) + '\n' + text + '\n\n' + '\n'.join(lines[i:])


def main():
    mode = sys.argv[1]
    bl = blocks()
    files = sorted({b['file'] for b in bl})
    over = json.load(open(S + '/place.json')) if os.path.exists(S + '/place.json') else {}
    only = set(sys.argv[2:])
    assert mode in ('apply', 'clean'), mode
    import chains
    bound, before, order = chains.constraints(); rank = {k: i for i, k in enumerate(order)}
    cons = {k for k, v in bound.items() if v != (0, chains.INF)} | {x for q in before for x in q}
    key = lambda b: rank.get((b['name'].split('(')[0], b['file'][4:] + '.obj'), len(rank))
    for f in files:
        path = lr2paths.srcfile(f[4:] + '.obj')
        s = open(path, 'rb').read()
        crlf = b'\r\n' in s
        s = s.decode('latin1').replace('\r\n', '\n')
        for b in bl:   # take every block out of the current source first
            if b['file'] == f:
                t = LIVE.get(b['name'], TAG) % b['name'] + b['text'].strip('\n')
                if s.count(t) != 1:
                    t = newtag(b, cons) + b['text'].strip('\n')
                if '\n\n' + t + '\n' in s and s.endswith(t + '\n'):
                    s = s[:-len(t) - 2]
                else:
                    if s.count(t + '\n\n') == 0:
                        continue
                    assert s.count(t + '\n\n') == 1, b['name']
                    s = s.replace(t + '\n\n', '')
        if mode == 'apply':
            for b in sorted(bl, key=key):   # several blocks at one anchor: PS2's order
                if b['file'] == f and (not only or b['name'] in only):
                    s = insert(s, over.get(b['name'], b['anchor']), newtag(b, cons) + b['text'].strip('\n'))
        s = s.encode('latin1')
        if crlf:
            s = s.replace(b'\n', b'\r\n')
        if open(path, 'rb').read() != s:
            open(path, 'wb').write(s)
    print(mode, len(bl), 'blocks in', len(files), 'files')


if __name__ == '__main__':
    main()
