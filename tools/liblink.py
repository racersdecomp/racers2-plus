#!/usr/bin/env python
"""Link wrapper: link the engine side from static libraries, as the original was built (op203, LIB-LINK).

  python tools/liblink.py --nodebug BUILD_DIR     relink the last link of BUILD_DIR without /debug (see below)
  python tools/liblink.py [--libs NAME=FIRST_OBJ ...] [--last LAST_CMD_OBJ] [--after LIB] -- LINK.EXE <link arguments>

CMakeLists.txt puts this in front of the exe's link command (RULE_LAUNCH_LINK) for full builds. The objects of the
link (the @objects*.rsp response files CMake writes, in tools/link_order.txt order) are split:
  - command line: every object up to and including LAST_CMD_OBJ (default Load_World.cpp.obj), as before;
  - one static library per --libs entry (default strmbase=renbase.cpp.obj engine=Misc.cpp.obj): the objects from
    FIRST_OBJ up to the next library's first object, in their current order. LIB.EXE (next to LINK.EXE) builds
    them in the build directory. They go on the link line right after the library LIB (--after, e.g. strmiids.lib);
    without --after they follow the command-line objects, ahead of every other library.
LINK then loads the command-line objects, adds the entry symbol, and each library pulls the members the undefined
list names, front to back (model + measurement: tools/libpull.py). Members nothing
references are NOT linked, exactly as for any library.

The link runs on a private copy of LINK.EXE that uses a 2001-era MSVCRT (tools/oldlink.py, made in <build>/oldlink):
LINK orders folded functions and import slots with that DLL's qsort, and today's Windows sorts differently.
LR2_OLDLINK=0 uses the normal linker (experiments only). A toolchain without the old DLL fails the link: run tools/fetch_toolchain.py.

After a successful link the map's "<lib>:" prefixes of these libraries are removed (LIBCMT:x.obj etc. stay), so the
tools that read LEGORacers2.map keep seeing game objects by their object names; the unedited map is kept as
LEGORacers2.map.lib. When LAST_CMD_OBJ or a library's first object is missing (LR2_ONLY subset builds) the command
runs unchanged.

--nodebug: the original was linked without /debug. Every link leaves its final arguments in BUILD_DIR/liblink_cmd.json;
this mode repeats it minus /debug and /pdb into BUILD_DIR/nodebug/LEGORacers2.exe (+ .map) when that file is missing or
older than the normal exe, then sets its PE link timestamp to the original's (stamp_link_time): this is the whole-exe
output, byte for byte comparable with the original. reccmp, the dashboard and every gate use the /debug exe, which keeps
the timestamp LINK wrote.
"""
import json
import os
import re
import shlex
import struct
import subprocess
import sys


# PE header TimeDateStamp of the original exe: it was linked 2001-08-13 10:20:09 UTC. LINK 6 has no option to set it.
ORIGINAL_LINK_TIME = 0x3B77A9D9


def rsp_tokens(path):
    txt = open(path, errors='replace').read()
    return shlex.split(txt, posix=False)


def unq(t):
    return t[1:-1] if len(t) >= 2 and t[0] == '"' and t[-1] == '"' else t


def main():
    argv = sys.argv[1:]
    if argv[:1] == ['--nodebug'] and len(argv) == 2:
        out = link_nodebug(os.path.abspath(argv[1]))
        print(out or 'liblink.py: no saved link command (build first)')
        if out and not has_resources(os.path.abspath(argv[1])):
            print('liblink.py: ERROR: this exe was linked WITHOUT resources (icons, /options dialog), so it is NOT identical '
                  'to the original.\nPut your copy at iso/install/LEGO Racers 2.exe and run tools/cmp.sh again.', file=sys.stderr)
            return 1
        return 0 if out else 1
    if '--' not in argv:
        sys.exit('liblink.py: missing -- before the link command')
    k = argv.index('--')
    opts, cmd = argv[:k], argv[k + 1:]
    libs = [('strmbase', 'renbase.cpp.obj'), ('engine', 'Misc.cpp.obj')]
    last = 'Load_World.cpp.obj'
    after = None
    i = 0
    given = []
    while i < len(opts):
        if opts[i] == '--libs':
            i += 1
            while i < len(opts) and not opts[i].startswith('--'):
                n, f = opts[i].split('=', 1)
                given.append((n, f))
                i += 1
        elif opts[i] == '--last':
            last = opts[i + 1]
            i += 2
        elif opts[i] == '--after':
            after = opts[i + 1].lower()
            i += 2
        else:
            sys.exit('liblink.py: unknown option ' + opts[i])
    libs = given or libs
    link = cmd[0]
    # Collect objects in order from the command and from response files that hold only objects.
    objs, rest = [], []   # rest: (position marker or token)
    for t in cmd[1:]:
        if t.startswith('@') and os.path.basename(t[1:]).startswith('objects'):
            toks = [unq(x) for x in rsp_tokens(t[1:])]
            if all(x.lower().endswith('.obj') for x in toks):
                if not any(r is None for r in rest):
                    rest.append(None)
                objs.extend(toks)
                continue
        if unq(t).lower().endswith('.obj'):
            if not any(r is None for r in rest):
                rest.append(None)
            objs.append(unq(t))
            continue
        rest.append(t)
    base = [os.path.basename(o).lower() for o in objs]
    firsts = [f.lower() for _, f in libs]
    if last.lower() not in base or any(f not in base for f in firsts):
        return subprocess.call(cmd)
    ncmd = base.index(last.lower()) + 1
    starts = [base.index(f) for f in firsts]
    if starts[0] != ncmd or starts != sorted(starts):
        sys.exit('liblink.py: library first objects must follow %s in order' % last)
    bounds = starts[1:] + [len(objs)]
    libexe = os.path.join(os.path.dirname(link), 'LIB.EXE')
    libfiles = []
    for (name, _), s, e in zip(libs, starts, bounds):
        out = name + '.lib'
        rsp = name + '.lib.rsp'
        with open(rsp, 'w') as f:
            f.write('\n'.join('"%s"' % o for o in objs[s:e]) + '\n')
        if os.path.exists(out):
            os.remove(out)
        r = subprocess.call([libexe, '/nologo', '/out:' + out, '@' + rsp])
        if r:
            sys.exit('liblink.py: LIB.EXE failed for ' + out)
        libfiles.append(out)
    rsp = 'liblink_objects.rsp'
    with open(rsp, 'w') as f:
        f.write('\n'.join('"%s"' % o for o in objs[:ncmd] + ([] if after else libfiles)) + '\n')
    env, stock = None, link
    if os.environ.get('LR2_OLDLINK', '1') != '0':
        import oldlink
        bindir = oldlink.prepare(os.path.dirname(link), os.path.abspath('oldlink'))
        link = os.path.join(bindir, os.path.basename(link))
        env = dict(os.environ, PATH=bindir + os.pathsep + os.environ.get('PATH', ''))   # CVTRES.EXE
    new = [link] + ['@' + rsp if r is None else r for r in rest]
    if after:
        new = insert_after(new, after, libfiles)
    rc = subprocess.call(new, env=env)
    if rc == 0:
        save_cmd(new, stock)
        strip_map(new, [n for n, _ in libs])
    return rc


def insert_after(cmd, after, libfiles):
    """cmd with nmake's response files expanded into liblink_args.rsp and libfiles placed after the library `after`"""
    toks = []
    for t in cmd[1:]:
        if t.startswith('@') and t != '@liblink_objects.rsp':
            toks.extend(rsp_tokens(t[1:]))
        else:
            toks.append(t)
    at = [i for i, t in enumerate(toks) if os.path.basename(unq(t)).lower() == after]
    if len(at) != 1:
        sys.exit('liblink.py: %s is on the link line %d times (--after needs it once)' % (after, len(at)))
    toks[at[0] + 1:at[0] + 1] = libfiles
    objs = [t for t in toks if t == '@liblink_objects.rsp']
    with open('liblink_args.rsp', 'w') as f:
        f.write('\n'.join(t for t in toks if t not in objs) + '\n')
    return [cmd[0]] + objs + ['@liblink_args.rsp']


def save_cmd(cmd, stock):
    """cmd with nmake's temporary response file written out (it is deleted after the link), for --nodebug; `link` is
    the toolchain's own LINK.EXE (stock), `bin` the directory of the one that ran"""
    args = []
    for t in cmd[1:]:
        if t.startswith('@') and t != '@liblink_objects.rsp':
            args.extend(unq(x) for x in rsp_tokens(t[1:]))
        else:
            args.append(unq(t))
    with open('liblink_cmd.json', 'w') as f:
        json.dump({'link': stock, 'bin': os.path.dirname(cmd[0]), 'args': args, 'LIB': os.environ.get('LIB', ''), 'PATH': os.environ.get('PATH', '')}, f,
                  indent=1)


def stamp_link_time(exe):
    """set the PE header TimeDateStamp of exe to ORIGINAL_LINK_TIME"""
    with open(exe, 'r+b') as f:
        f.seek(0x3C)                                # e_lfanew: where the "PE\\0\\0" signature is
        pe = struct.unpack('<I', f.read(4))[0]
        f.seek(pe)
        if f.read(4) != b'PE\0\0':
            raise RuntimeError('liblink.py: no PE header in ' + exe)
        f.seek(pe + 8)                              # signature, Machine, NumberOfSections, then TimeDateStamp
        f.write(struct.pack('<I', ORIGINAL_LINK_TIME))


def has_resources(bdir):
    """True when the saved link of bdir includes the .res that tools/mkres.py makes from the original exe"""
    with open(os.path.join(bdir, 'liblink_cmd.json')) as f:
        return any(a.lower().endswith('lr2rsrc.res') for a in json.load(f)['args'])


def link_nodebug(bdir):
    """-> path of the exe linked without /debug (relinked when stale); None when bdir has no saved link command"""
    saved, exe = os.path.join(bdir, 'liblink_cmd.json'), os.path.join(bdir, 'LEGORacers2.exe')
    out = os.path.join(bdir, 'nodebug', 'LEGORacers2.exe')
    if not os.path.exists(saved) or not os.path.exists(exe):
        return None
    if os.path.exists(out) and os.path.getmtime(out) >= os.path.getmtime(exe):
        stamp_link_time(out)
        return out
    c = json.load(open(saved))
    drop = re.compile(r'(?i)[/-](debug|pdb|out|implib|map)(:|$)')
    args = [t for t in c['args'] if not drop.match(t)]
    os.makedirs(os.path.dirname(out), exist_ok=True)
    args += ['/out:nodebug/LEGORacers2.exe', '/implib:nodebug/LEGORacers2.lib', '/map:nodebug/LEGORacers2.map']
    r = subprocess.run([os.path.join(c['bin'], 'LINK.EXE')] + args, cwd=bdir,
                       env=dict(os.environ, LIB=c['LIB'], PATH=c['bin'] + os.pathsep + c['PATH']),
                       capture_output=True, text=True, errors='replace')
    if r.returncode:
        raise RuntimeError('liblink.py: link without /debug failed\n' + r.stdout[-1500:] + r.stderr[-500:])
    stamp_link_time(out)
    return out


def strip_map(cmd, names):
    mp = None
    out = None
    toks = []
    for t in cmd[1:]:
        if t.startswith('@') and os.path.exists(t[1:]):
            toks.extend(rsp_tokens(t[1:]))
        else:
            toks.append(t)
    for t in toks:
        t = unq(t)
        m = re.match(r'(?i)[/-]map(?::(.*))?$', t)
        if m:
            mp = m.group(1) or ''
        m = re.match(r'(?i)[/-]out:(.*)$', t)
        if m:
            out = m.group(1)
    if mp is None:
        return
    if not mp:
        mp = os.path.splitext(out)[0] + '.map'
    if not os.path.exists(mp):
        return
    txt = open(mp, errors='replace').read()
    open(mp + '.lib', 'w').write(txt)
    rx = re.compile(r'(?<=\s)(?:%s):(?=\S+\.obj\b)' % '|'.join(re.escape(n) for n in names), re.I)
    open(mp, 'w').write(rx.sub('', txt))


if __name__ == '__main__':
    sys.exit(main())
