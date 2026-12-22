#!/usr/bin/env python
"""Compile a configured CMake/NMake build directory's objects in parallel, through a machine-wide object cache,
then let `cmake --build` link. (VC6 has no /MP; nmake has no -j.)

usage (from the build directory):
  pbuild.py [-j N] [-l LOGFILE] [--stats FILE] [--no-cache]    restore from cache / compile every out-of-date object
  pbuild.py --restore-only [-j N] ...   only restore objects from the cache (cheap, no compiler); run this BEFORE
                                        taking a build slot, then `--count` tells how many objects still need cl
  pbuild.py --count                     print the number of out-of-date objects and exit (callers size their slot)
  pbuild.py --cache-info | --cache-clear | --cache-evict      maintenance
Exit 0 when every object is up to date / built; otherwise prints the compile errors and exits 1.
Incremental: nmake still decides per object whether it is out of date (depend.make, headers). An object this script did
not write (pbuild-objs.json) is out of date too: nmake compiles with absolute paths and another TEMP, which reorders
thunks (TEMP_LEN below), and an object of a killed cl may be incomplete. Callers must not run `cmake --build` after a
failed pbuild.py: nmake would compile the remaining objects itself.

Object cache (ccache style; design and proof): the cl command from build.make is rewritten so that
every path inside the worktree is RELATIVE to the build directory (`..\\src\\x.cpp`, `-I..\\src`), which makes the
object (its /Z7 debug info names the source and header paths) identical in every worktree. Key = sha1(compiler
identity, normalised command line, `cl /E` preprocessed text). A first-level "direct" manifest keyed by the command
and the headers' names lists the include files of the last compile with their content hashes, so most hits never run
the preprocessor. Env: LR2_NOCACHE=1 compile everything, read/write nothing (objects are still built the same way);
LR2_OBJCACHE=<dir> location (default $LR2_SHARED/notes/objcache); LR2_OBJCACHE_GB size cap (default 20);
LR2_PBUILD_NMAKE=1 the old behaviour (one nmake per object, absolute paths, no cache); LR2_OBJLINK=0 restores by copy
instead of NTFS hard link (default: link; see LINK below).
"""
import concurrent.futures
import glob
import hashlib
import json
import os
import re
import shutil
import stat
import subprocess
import sys
import threading
import time

# cl's front end orders the vtables (and the adjustor thunks) of a unit by heap addresses, and those move with the length
# of three strings: the TEMP path, the source path and the /D options (op319, MEASURED:). The order
# decides which engine-library member is pulled first and which copy of a folded thunk survives, so TEMP must have the same
# length in every worktree. The value is a fit: 135 gives Mouse Device before Keyboard Device (0x4ec420, original
# order) and the original thunk layout. Identifier lengths move the heap too, so a rename can need a re-fit (115 stopped
# matching when the inline helpers were named). Changing it, or a unit's path length, can move both.
TEMP_LEN = 135
VERSION = 'pb2-t%d' % TEMP_LEN
CACHE_GB = float(os.environ.get('LR2_OBJCACHE_GB', '20'))
# Restore by NTFS hard link instead of copy. A linked object
# IS the cache file, so: every cache file is read-only (the attribute is shared by all links: an in-place writer such
# as cl /Fo fails with C1083 instead of corrupting the cache); every writer of a build-dir object unlinks it first
# (unlink_obj); and since links also share one mtime, a linked object nmake calls up to date is checked against the
# direct manifest (fresh_link). Falls back to a copy when the link fails (other volume, 1023-link limit, FAT).
LINK = os.environ.get('LR2_OBJLINK', '1') not in ('', '0')   # default on (lnk1); LR2_OBJLINK=0 copies
HDR_EXT = ('.h', '.hpp', '.hxx', '.inl')
COMPILER_FILES = ('cl.exe', 'c1.dll', 'c1xx.dll', 'c2.dll', 'mspdb60.dll', 'mspdb50.dll', 'c1.exe', 'c1xx.exe', 'c2.exe')


def cache_dir():
    d = os.environ.get('LR2_OBJCACHE')
    if d:
        return d
    sh = os.environ.get('LR2_SHARED')
    return os.path.join(sh, 'notes', 'objcache') if sh else None


def sha(*parts):
    h = hashlib.sha1()
    for p in parts:
        if isinstance(p, str):
            p = p.encode('utf-8', 'replace')
        h.update(p)
        h.update(b'\0')
    return h.hexdigest()


def file_sha(path):
    h = hashlib.sha1()
    with open(path, 'rb') as f:
        for blk in iter(lambda: f.read(1 << 20), b''):
            h.update(blk)
    return h.hexdigest()


def replace(tmp, path):
    for i in range(6):
        try:
            os.replace(tmp, path)
            return True
        except OSError:
            time.sleep(0.05 * (i + 1))
    try:
        os.remove(tmp)
    except OSError:
        pass
    return os.path.exists(path)  # a concurrent writer stored the same content; that is fine


def set_ro(path):
    try:
        os.chmod(path, stat.S_IREAD)
    except OSError:
        pass


def unlink_obj(path):
    """Remove a build-dir object even when it is a read-only hard link of a cache file (the cache keeps its link).
    Clearing the attribute through one link clears it on all of them; restore() sets it again on every hit."""
    try:
        os.remove(path)
        return
    except FileNotFoundError:
        return
    except PermissionError:
        pass
    os.chmod(path, stat.S_IREAD | stat.S_IWRITE)
    os.remove(path)


def rm_ro(func, path, _exc):   # shutil.rmtree onerror: read-only cache files
    try:
        os.chmod(path, stat.S_IREAD | stat.S_IWRITE)
        func(path)
    except OSError:
        pass


def atomic_write(path, data):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    tmp = '%s.tmp%d.%d' % (path, os.getpid(), threading.get_ident())
    with open(tmp, 'wb') as f:
        f.write(data)
    replace(tmp, path)


def valid_coff(path):
    """True if path is a non-empty i386 COFF object (machine field 0x14c). A reaped cl leaves 0-byte outputs."""
    try:
        with open(path, 'rb') as f:
            h = f.read(20)
    except OSError:
        return False
    return len(h) == 20 and h[0] == 0x4c and h[1] == 0x01


def fixed_temp(tag):
    """A TEMP directory of exactly TEMP_LEN characters, private to `tag` (digits), under the user's temp directory."""
    base = os.path.join(os.environ.get('LOCALAPPDATA') or os.path.expanduser('~'), 'Temp', 'lr2t')
    leaf = '%016d' % (int(tag) % 10 ** 16)
    d = os.path.join(base, 'x' * (TEMP_LEN - len(base) - len(leaf) - 2), leaf)
    if len(d) != TEMP_LEN:
        raise SystemExit('pbuild: cannot build a %d-character TEMP under %s' % (TEMP_LEN, base))
    os.makedirs(d, exist_ok=True)
    return d


class Cache:
    def __init__(self, root, enabled):
        self.root = root
        self.enabled = enabled and bool(root)
        self.lock = threading.Lock()
        self.stat = dict(hit_direct=0, hit_pp=0, miss=0, saved=0.0, pp_secs=0.0, compile_secs=0.0, stored=0, linked=0, copied=0,
                         stale_link=0)
        self._hash = {}
        self._dirsig = {}
        self._compid = {}

    # ---- keys
    def compiler_id(self, cl):
        d = os.path.dirname(cl)
        if d in self._compid:
            return self._compid[d]
        idx = os.path.join(self.root, 'compid.json') if self.root else None
        known = {}
        try:
            known = json.load(open(idx))
        except Exception:
            pass
        parts = []
        changed = False
        for n in COMPILER_FILES:
            p = os.path.join(d, n)
            if not os.path.exists(p):
                continue
            st = os.stat(p)
            sig = '%d:%d' % (st.st_size, st.st_mtime_ns)
            ent = known.get(p.lower())
            if not ent or ent[0] != sig:
                ent = [sig, file_sha(p)]
                known[p.lower()] = ent
                changed = True
            parts.append(n + '=' + ent[1])
        if idx and self.enabled and changed:
            try:
                atomic_write(idx, json.dumps(known).encode())
            except OSError:
                pass
        self._compid[d] = sha(VERSION, *parts)
        return self._compid[d]

    def hash_file(self, path):
        h = self._hash.get(path)
        if h is None:
            h = file_sha(path)
            self._hash[path] = h
        return h

    def dir_sig(self, d):
        """Names of the headers in a directory: a new header that could shadow an included one changes the key."""
        s = self._dirsig.get(d)
        if s is None:
            try:
                s = sha(*sorted(n.lower() for n in os.listdir(d) if n.lower().endswith(HDR_EXT)))
            except OSError:
                s = 'none'
            self._dirsig[d] = s
        return s

    # ---- storage
    def obj_path(self, k2):
        return os.path.join(self.root, 'o', k2[:2], k2 + '.obj')

    def man_path(self, k1):
        return os.path.join(self.root, 'm', k1[:2], k1 + '.json')

    def load_manifest(self, k1):
        try:
            return json.load(open(self.man_path(k1)))['entries']
        except Exception:
            return []

    def add_manifest(self, k1, ent):
        old = [e for e in self.load_manifest(k1) if e['k2'] != ent['k2']]
        atomic_write(self.man_path(k1), json.dumps({'v': 1, 'entries': ([ent] + old)[:12]}).encode())

    def restore(self, k2, dst):
        """Link (LR2_OBJLINK) or copy the cached object to dst (touched: newer than its sources). Returns the recorded
        compile seconds, or None."""
        src = self.obj_path(k2)
        if not os.path.exists(src):
            return None
        if not valid_coff(src):   # poisoned entry (empty / non-COFF): drop it so the caller recompiles
            print('objcache: dropped invalid cached object %s (%d bytes)' % (os.path.basename(src), os.path.getsize(src)), file=sys.stderr)
            for q in (src, src[:-4] + '.t'):
                try:
                    unlink_obj(q)
                except OSError:
                    pass
            return None
        os.makedirs(os.path.dirname(dst) or '.', exist_ok=True)
        tmp = dst + '.pbtmp%d' % threading.get_ident()
        linked = False
        try:
            if LINK:
                try:
                    os.link(src, tmp)
                    linked = True
                except OSError:
                    pass
            if not linked:
                shutil.copyfile(src, tmp)
            unlink_obj(dst)   # os.replace cannot overwrite a read-only (linked) object
            os.replace(tmp, dst)
            if linked:
                set_ro(dst)   # = the cache file: re-arm the guard in case an unlink_obj elsewhere cleared it
            os.utime(dst, None)
            if not linked:
                os.utime(src, None)  # LRU stamp
        except OSError:
            try:
                unlink_obj(tmp)
            except OSError:
                pass
            return None
        with self.lock:
            self.stat['linked' if linked else 'copied'] += 1
        try:
            return float(open(src[:-4] + '.t').read())
        except Exception:
            return 0.0

    def store(self, k2, obj, secs):
        dst = self.obj_path(k2)
        if os.path.exists(dst):   # same key = same bytes (a concurrent build stored it); cache files are never rewritten
            return
        if not valid_coff(obj):   # never cache an empty / non-COFF object (reaped cl)
            print('objcache: refused to store invalid object %s' % obj, file=sys.stderr)
            return
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        tmp = '%s.tmp%d.%d' % (dst, os.getpid(), threading.get_ident())
        shutil.copyfile(obj, tmp)   # a copy: the build-dir object stays private (it may be recompiled in place later)
        atomic_write(dst[:-4] + '.t', ('%.3f' % secs).encode())
        if replace(tmp, dst):
            set_ro(dst)
        with self.lock:
            self.stat['stored'] += 1

    # ---- maintenance
    def entries(self):
        out = []
        for sub in ('o', 'm'):
            for dp, _, fns in os.walk(os.path.join(self.root, sub)):
                for n in fns:
                    p = os.path.join(dp, n)
                    try:
                        st = os.stat(p)
                    except OSError:
                        continue
                    out.append((st.st_mtime, st.st_size, p))
        return out

    def evict(self, force=False):
        """LRU eviction (mtime = last use) down to 90% of the cap when over it. At most every 10 minutes per machine."""
        stamp = os.path.join(self.root, 'evict.stamp')
        if not force:
            try:
                if time.time() - os.path.getmtime(stamp) < 600:
                    return None
            except OSError:
                pass
        lock = os.path.join(self.root, 'evict.lock')
        try:
            os.mkdir(lock)
        except FileExistsError:
            try:
                if time.time() - os.path.getmtime(lock) > 1800:
                    os.rmdir(lock)
            except OSError:
                pass
            return None
        except OSError:
            return None
        try:
            open(stamp, 'w').close()
            ents = self.entries()
            now = time.time()
            for e in ents:
                if '.tmp' in e[2] and now - e[0] > 86400:
                    try:
                        unlink_obj(e[2])
                    except OSError:
                        pass
            total = sum(e[1] for e in ents)
            cap = CACHE_GB * (1 << 30)
            freed = 0
            if total > cap:
                for mt, sz, p in sorted(ents):
                    if total - freed <= cap * 0.9:
                        break
                    try:
                        unlink_obj(p)
                        freed += sz
                    except OSError:
                        pass
            return total, freed
        finally:
            try:
                os.rmdir(lock)
            except OSError:
                pass


# ---------------------------------------------------------------------------------------- command handling

def split_args(s):
    # a quoted part can start inside a token: -I"C:\\x\\Game Code"
    return [m.group(0).replace('"', '') for m in re.finditer(r'(?:"[^"]*"|[^\s"])+', s)]


def load_flags(path):
    d = {}
    if not os.path.exists(path):   # a custom-command-only target (e.g. lr2hook_shfolder) has no flags.make (pp2)
        return d
    for line in open(path, errors='replace'):
        m = re.match(r'^(\w+) = (.*)$', line.rstrip('\n'))
        if m:
            d[m.group(1)] = m.group(2)
    return d


class Normaliser:
    """Paths inside the worktree (the build directory's parent) become relative to the build directory."""

    def __init__(self, bdir):
        self.bdir = os.path.normpath(bdir)
        self.base = os.path.normcase(os.path.dirname(self.bdir))
        # CMake names the object of a source outside its own tree after the mangled absolute path
        # (CMakeFiles/lr2hook.dir/C_/Users/.../<worktree>/src/x.cpp.obj): that is the worktree, not the code
        self.mangled = os.path.dirname(self.bdir).replace(':', '_', 1).lower()

    def key_args(self, args):
        out = [t.lower().replace(self.mangled, '<WT>') if t[:3] in ('/Fo', '/Fd') else t for t in args if t[:3] != '/Fp']
        for t in args:   # a precompiled header (/Fp, made by tools/sdkpatch.py --pch) counts by the command that made it
            if t[:3] == '/Fp' and os.path.exists(t[3:] + '.cmd'):
                cmd = open(t[3:] + '.cmd', encoding='utf-8').read().lower().replace('/', '\\')
                out.append('pch full-debug ' + cmd.replace(os.path.dirname(self.bdir).lower(), '<WT>'))
        return out

    def path(self, p):
        q = os.path.normpath(p)
        n = os.path.normcase(q)
        if os.path.isabs(q) and (n == self.base or n.startswith(self.base + os.sep)):
            return os.path.relpath(q, self.bdir)
        return q

    def args(self, toks):
        out = []
        i = 0
        while i < len(toks):
            t = toks[i]
            if t[:2] in ('-I', '/I') and len(t) > 2:
                out.append('-I' + self.path(t[2:]))
            elif t in ('-c', '/c') and i + 1 < len(toks):
                out += ['-c', self.path(toks[i + 1])]
                i += 1
            else:
                out.append(t)
            i += 1
        return out


class Item:
    def __init__(self, mk, obj, src, size, cl, args):
        self.mk, self.obj, self.src, self.size, self.cl, self.args = mk, obj, src, size, cl, args


def parse_items(mk_rel, norm):
    """Items (obj, source, normalised cl command) of one build.make; args None when the command is not understood."""
    text = open(mk_rel, errors='replace').read()
    flags = load_flags(os.path.join(os.path.dirname(mk_rel), 'flags.make'))
    pat = re.compile(r'^(CMakeFiles\\[^\s:]+\.obj): ("[^"\n]+"|\S+\.(?:cpp|c))[ \t]*\n(?:CMakeFiles\\[^\s:]+\.obj: [^\n]*\n)*(?:\t[^\n]*\n)*?\t(\S*CL\.EXE) @<<\n(.*?)\n<<',
                     re.M | re.S | re.I)
    items = []
    for m in pat.finditer(text):
        obj, src, cl, body = m.group(1), m.group(2).strip('"'), m.group(3), m.group(4)
        try:
            size = os.path.getsize(src)
        except OSError:
            size = 0
        ok = [True]

        def sub(mm):
            if mm.group(1) not in flags:
                ok[0] = False
                return ''
            return flags[mm.group(1)]
        body = re.sub(r'\$\((\w+)\)', sub, body.replace('\n', ' '))
        args = norm.args(split_args(body)) if ok[0] and '/Fo' in body and ' -c ' in body else None
        it = Item(mk_rel, obj, src, size, cl, args)
        it.tc = None
        it.prebuilt = None
        if args:
            for t in args:   # prebuilt object: COMPILE_OPTIONS "/LR2_OBJ=<obj>" copies it instead of compiling (pp2)
                if t.startswith('/LR2_OBJ='):
                    it.prebuilt = t[9:]
            for t in args:   # per-source compiler override: COMPILE_OPTIONS "/LR2_CL=<dir under tools/>"
                if t.startswith('/LR2_CL='):
                    it.tc = t[8:]
            if it.tc:
                it.args = [t for t in args if not t.startswith('/LR2_CL=')]
                it.cl = re.sub(r'(?i)([\\/])tools[\\/][^\\/]+([\\/]VC98)', lambda m: m.group(1) + 'tools' + m.group(1) + it.tc + m.group(2), cl, count=1)
            if '/LR2_NOZ7' in it.args:   # per-source: no debug information (cl has no switch that takes /Z7 back)
                it.args = [t for t in it.args if t not in ('/LR2_NOZ7', '/Z7')]
        items.append(it)
    return items


def preprocess_args(args):
    # without the precompiled header, so that the listing names every header
    return [t for t in args if t != '-c' and not t.lower().startswith(('/fo', '/fd', '/fp', '/yu', '/yd'))] + ['/E']


def includes_of(pp):
    seen = {}
    for m in re.finditer(rb'^#line \d+ "([^"\n]+)"', pp, re.M):
        seen.setdefault(m.group(1).decode('utf-8', 'replace').replace('\\\\', '\\'), None)
    return list(seen)


C1083_RE = re.compile(r"C1083: Cannot open compiler generated file: '([^']+\.obj)': Permission denied", re.I)


def unlink_c1083_text(text, bdir):
    """Unlink every existing object named by a C1083 line of a build log; returns how many. cl names them relative to
    the directory it ran in (bdir), not to the caller's cwd."""
    n = 0
    for path in sorted({os.path.join(bdir, p) for p in C1083_RE.findall(text)}):
        if not os.path.exists(path):
            continue
        try:
            unlink_obj(path)
            n += 1
        except OSError as e:
            print('pbuild: could not unlink %s: %s' % (path, e), file=sys.stderr)
    return n


def unlink_c1083(logfile):
    """nmake can decide to rebuild an object pbuild restored as a read-only hard link of a cache file; cl /Fo onto it
    then fails with C1083 'Permission denied' (inp2/inp3, 2026-12-10). Unlink every object such a log names (the cache
    keeps its own link; restore() re-arms the read-only guard on the next hit). Prints the count; exit 0 if any were
    unlinked (the caller reruns cmake --build), 1 if none (a real failure)."""
    try:
        text = open(logfile, encoding='utf-8', errors='replace').read()
    except OSError:
        return 1
    n = unlink_c1083_text(text, os.path.dirname(os.path.abspath(logfile)))   # the log is written in the build dir
    print('pbuild: unlinked %d read-only object(s) named by C1083' % n)
    return 0 if n else 1


# ---------------------------------------------------------------------------------------- main

def main():
    jobs = os.cpu_count() or 4
    log = None
    count_only = restore_only = False
    stats_file = None
    nocache = bool(os.environ.get('LR2_NOCACHE'))
    maint = None
    a = sys.argv[1:]
    while a:
        x = a.pop(0)
        if x == '-j':
            jobs = int(a.pop(0))
        elif x == '-l':
            log = open(a.pop(0), 'a')
        elif x == '--count':  # print the number of out-of-date objects and exit (callers size their slot)
            count_only = True
        elif x == '--restore-only':
            restore_only = True
        elif x == '--stats':
            stats_file = a.pop(0)
        elif x == '--no-cache':
            nocache = True
        elif x in ('--cache-info', '--cache-clear', '--cache-evict'):
            maint = x
        elif x == '--unlink-c1083':   # after a failed `cmake --build`: unlink the read-only linked objects it named
            return unlink_c1083(a.pop(0))
    croot = cache_dir()
    if maint:
        return maintenance(maint, croot)
    bdir = os.getcwd()
    tmp0 = os.path.join(bdir, 'pbuild-tmp', 'depend')
    os.makedirs(tmp0, exist_ok=True)
    denv = dict(os.environ, TEMP=tmp0, TMP=tmp0)
    norm = Normaliser(bdir)
    use_nmake = bool(os.environ.get('LR2_PBUILD_NMAKE'))
    cache = Cache(croot, not nocache and not use_nmake)
    clenv = os.environ.get('CL', '') + '|' + os.environ.get('_CL_', '')

    def key1(w):
        dirs = [os.path.normpath(os.path.join(bdir, t[2:])) for t in w.args if t.startswith('-I') and not os.path.isabs(t[2:])]
        dirs.append(os.path.dirname(os.path.normpath(os.path.join(bdir, w.args[w.args.index('-c') + 1]))))
        return sha('k1', cache.compiler_id(w.cl), w.cl.lower(), ' '.join(norm.key_args(w.args)), clenv, *[cache.dir_sig(d) for d in dirs])

    def fresh_link(w):
        """A hard-linked object shares its mtime with the cache file and every other worktree's link, so a restore
        elsewhere can make it look newer than an edit made here. Up to date only if the direct manifest, checked
        against this worktree's sources and headers, names exactly the cache file it is linked to."""
        if not cache.enabled or w.args is None or w.prebuilt:
            return False
        try:
            for e in cache.load_manifest(key1(w)):
                if all(cache.hash_file(os.path.normpath(os.path.join(bdir, p))) == h for p, h in e['inc']):
                    if os.path.samefile(cache.obj_path(e['k2']), w.obj):
                        return True
        except (OSError, ValueError, KeyError):
            pass
        return False

    # obj -> mtime (ns) of a link this build dir restored or verified: unchanged since = nobody touched the shared file
    links_file = os.path.join(bdir, 'pbuild-links.json')
    try:
        seen = json.load(open(links_file))
    except Exception:
        seen = {}
    good = set()

    # obj -> mtime (ns) of every object this script wrote with the present settings; anything else is compiled again
    objs_file = os.path.join(bdir, 'pbuild-objs.json')
    recipe = sha(VERSION, 'nmake' if use_nmake else '', os.environ.get('INCLUDE', ''), clenv)
    try:
        rec = json.load(open(objs_file))
        made = rec['objs'] if rec['recipe'] == recipe else {}
    except Exception:
        made = {}

    def mtime(o):
        try:
            return os.stat(o).st_mtime_ns
        except OSError:
            return None

    def save_links():
        try:
            atomic_write(objs_file, json.dumps({'recipe': recipe, 'objs': made}).encode())
        except OSError:
            pass
        out = {}
        for o in good:
            try:
                st = os.stat(o)
                if st.st_nlink > 1:
                    out[o] = st.st_mtime_ns
            except OSError:
                pass
        try:
            atomic_write(links_file, json.dumps(out).encode())
        except OSError:
            pass

    work = []
    for mk in glob.glob(os.path.join(bdir, 'CMakeFiles', '*.dir', 'build.make')):
        rel = os.path.relpath(mk, bdir)
        td = os.path.dirname(rel)
        items = parse_items(rel, norm)
        # Objects that do not exist are stale without asking nmake (a fresh worktree skips the dependency scan and
        # the dry run entirely); only when some exist does nmake decide which of those are out of date.
        stale = {i.obj for i in items if not os.path.exists(i.obj)}
        if len(stale) < len(items):
            subprocess.run(['nmake', '/nologo', '/f', rel, td + '\\depend'], capture_output=True, env=denv)
            # One dry run of the whole target (~1 s) names the out-of-date objects.
            dry = subprocess.run(['nmake', '/nologo', '/n', '/f', rel, td + '\\build'], capture_output=True, text=True,
                                 errors='replace', env=denv)
            if dry.returncode == 0:
                stale |= {s.replace('/', '\\') for s in re.findall(r'Building (?:CXX|C) object (\S+\.obj)', dry.stdout)}
            else:
                stale |= {i.obj for i in items}
        for i in items:   # objects nmake calls up to date; a link = any obj with more than one link, LR2_OBJLINK or not
            if i.obj not in stale:
                try:
                    st = os.stat(i.obj)
                    if st.st_nlink > 1:
                        if seen.get(i.obj) == st.st_mtime_ns or fresh_link(i):
                            good.add(i.obj)
                            set_ro(i.obj)   # re-arm: git worktree remove elsewhere clears the shared attribute
                        else:
                            stale.add(i.obj)
                            cache.stat['stale_link'] += 1
                    elif made.get(i.obj) != st.st_mtime_ns:
                        stale.add(i.obj)
                except OSError:
                    pass
        work += [i for i in items if i.obj in stale]
    if count_only:
        save_links()
        print(len([w for w in work if not w.prebuilt]))   # prebuilt copies need no compile slot
        return 0
    work.sort(key=lambda w: -w.size)  # biggest first: best packing at the tail
    lock = threading.Lock()
    failed = []
    tmproot = os.path.join(bdir, 'pbuild-tmp')
    os.makedirs(tmproot, exist_ok=True)
    local = threading.local()
    temps = []
    if not nocache and not croot:
        print('pbuild: LR2_SHARED not set (source tools/env.sh): object cache disabled', file=sys.stderr)

    def env(w=None):
        # nmake names its inline (@<<) files from the PID in %TEMP% and fails with U1054 when many run at
        # once in one directory: give every worker thread its own TEMP
        if not hasattr(local, 'env'):
            d = fixed_temp('%d%06d' % (os.getpid(), threading.get_ident() % 10 ** 6))
            temps.append(d)
            local.env = dict(os.environ, TEMP=d, TMP=d)
        tc = getattr(w, 'tc', None)
        if tc:   # this source uses another toolchain: its own Bin dirs, Include and Lib
            e = dict(local.env)
            top = os.path.dirname(os.path.dirname(w.cl))   # .../tools/<tc>/VC98
            e['PATH'] = os.pathsep.join([os.path.join(top, 'Bin'), os.path.join(os.path.dirname(top), 'VC', 'Common', 'MSDev98', 'Bin'), e.get('PATH', '')])
            e['INCLUDE'] = os.path.join(top, 'Include')
            e['LIB'] = os.path.join(top, 'Lib')
            return e
        return local.env

    def emit(out, bad=False):
        with lock:
            if log:
                log.write(out)
                log.flush()
            if bad:
                sys.stdout.write(out)

    def run_nmake(w):
        unlink_obj(w.obj)   # cl writes /Fo in place: never through a link into the cache
        for attempt in range(3):
            p = subprocess.run(['nmake', '/nologo', '/f', w.mk, w.obj], capture_output=True, text=True, errors='replace', env=env())
            out = p.stdout + p.stderr
            if p.returncode and 'U1054' in out and attempt < 2:
                continue
            break
        emit(out, p.returncode != 0)
        if p.returncode:
            failed.append(w.obj)
        else:
            made[w.obj] = mtime(w.obj)

    def hit(w, kind, ct):
        with lock:
            cache.stat[kind] += 1
            cache.stat['saved'] += ct
            good.add(w.obj)
            made[w.obj] = mtime(w.obj)
        emit('cache hit (%s) %s\n' % (kind, w.obj))

    def build(w):
        if failed and not os.environ.get("LR2_PBUILD_KEEPGOING"):
            return
        if w.prebuilt:   # committed object (e.g. third_party/xiph/ogg/prebuilt): link it as is, no compiler
            try:   # a copy needs no compile slot: done in the --restore-only pass too
                tmp = w.obj + '.pbtmp%d' % threading.get_ident()
                shutil.copyfile(os.path.normpath(os.path.join(bdir, w.prebuilt)), tmp)
                unlink_obj(w.obj)
                os.replace(tmp, w.obj)
                made[w.obj] = mtime(w.obj)
                emit('prebuilt %s -> %s\n' % (w.prebuilt, w.obj))
            except OSError as e:
                emit('prebuilt object %s: %s\n' % (w.prebuilt, e), True)
                failed.append(w.obj)
            return
        if w.args is None or use_nmake:
            if not restore_only:
                run_nmake(w)
            return
        k1 = k2 = ent = None
        if cache.enabled:
            k1 = key1(w)
            for e in cache.load_manifest(k1):
                try:
                    if all(cache.hash_file(os.path.normpath(os.path.join(bdir, p))) == h for p, h in e['inc']):
                        ct = cache.restore(e['k2'], w.obj)
                        if ct is not None:
                            return hit(w, 'hit_direct', ct)
                except OSError:
                    continue
        if restore_only:
            return
        if cache.enabled:
            t0 = time.time()
            p = subprocess.run([w.cl, '/nologo'] + preprocess_args(w.args), capture_output=True, env=env(w), cwd=bdir)
            with lock:
                cache.stat['pp_secs'] += time.time() - t0
            if p.returncode == 0:
                k2 = sha('k2', cache.compiler_id(w.cl), w.cl.lower(), ' '.join(norm.key_args(w.args)), clenv, p.stdout)
                try:
                    ent = {'k2': k2, 'inc': [[i, cache.hash_file(os.path.normpath(os.path.join(bdir, i)))] for i in includes_of(p.stdout)]}
                except OSError:
                    ent = None
                ct = cache.restore(k2, w.obj)
                if ct is not None:
                    if ent:
                        cache.add_manifest(k1, ent)
                    return hit(w, 'hit_pp', ct)
        try:
            unlink_obj(w.obj)   # cl writes /Fo in place: never through a link into the cache
        except OSError as e:
            emit('pbuild: cannot remove %s before compiling: %s\n' % (w.obj, e), True)
            failed.append(w.obj)
            return
        t0 = time.time()
        for attempt in range(3):
            p = subprocess.run([w.cl, '/nologo'] + w.args, capture_output=True, text=True, errors='replace', env=env(w), cwd=bdir)
            out = p.stdout + p.stderr
            if p.returncode and any(c in out for c in ('U1054', 'C1033', 'C1041')) and attempt < 2:
                time.sleep(1 + attempt)
                continue
            break
        secs = time.time() - t0
        emit('Building %s\n%s' % (w.obj, out), p.returncode != 0)
        if p.returncode:
            failed.append(w.obj)
            try:
                unlink_obj(w.obj)
            except OSError:
                pass
            return
        try:   # dated from before the compile: a header edited while cl ran is newer than the object
            os.utime(w.obj, (t0, t0))
        except OSError:
            pass
        with lock:
            made[w.obj] = mtime(w.obj)
            cache.stat['miss'] += 1
            cache.stat['compile_secs'] += secs
        if k2:
            try:
                cache.store(k2, w.obj, secs)
                if ent:
                    cache.add_manifest(k1, ent)
            except OSError as e:
                emit('cache store failed for %s: %s\n' % (w.obj, e))

    t_start = time.time()
    with concurrent.futures.ThreadPoolExecutor(jobs) as ex:
        list(ex.map(build, work))
    for d in temps:
        shutil.rmtree(d, ignore_errors=True)
    save_links()
    if failed:
        print('pbuild: %d object(s) failed: %s' % (len(failed), ' '.join(failed)))
        return 1
    st = dict(cache.stat)
    if restore_only:
        print('remaining %d' % (len([w for w in work if not w.prebuilt]) - st['hit_direct']))
    if stats_file:  # accumulate across the --restore-only and the compile invocation of one build
        try:
            old = json.load(open(stats_file))
        except Exception:
            old = {}
        for k, v in cache.stat.items():
            old[k] = old.get(k, 0) + v
        old['wall'] = old.get('wall', 0) + time.time() - t_start
        json.dump(old, open(stats_file, 'w'))
        st = old
    if not restore_only and (work or st['hit_direct'] + st['hit_pp'] + st['miss']):
        print(stat_line(st, cache.enabled))
    if cache.enabled and not restore_only:
        try:
            cache.evict()
        except Exception:
            pass
    return 0


def stat_line(st, enabled):
    hits = st['hit_direct'] + st['hit_pp']
    if not enabled:
        return 'objcache: OFF: compiled %d object(s), %.0f s of cl time' % (st['miss'], st['compile_secs'])
    extra = ''
    if st.get('linked'):
        extra += '; %d linked, %d copied' % (st['linked'], st.get('copied', 0))
    if st.get('stale_link'):
        extra += '; %d linked object(s) out of date' % st['stale_link']
    return ('objcache: %d/%d hits (%d without preprocessing), %d compiled (%.0f s of cl, %.0f s preprocessing); ~%.0f s of compile avoided%s'
            % (hits, hits + st['miss'], st['hit_direct'], st['miss'], st['compile_secs'], st['pp_secs'], st['saved'], extra))


def maintenance(what, croot):
    if not croot or not os.path.isdir(croot):
        print('no object cache at', croot)
        return 0
    c = Cache(croot, True)
    if what == '--cache-clear':
        for sub in ('o', 'm'):
            shutil.rmtree(os.path.join(croot, sub), onerror=rm_ro)
        print('object cache cleared:', croot)
        return 0
    if what == '--cache-evict':
        print('evict:', c.evict(force=True))
    ents = c.entries()
    objs = [e for e in ents if e[2].endswith('.obj')]
    print('%s: %d objects, %.2f GB (+%d manifests), cap %.0f GB'
          % (croot, len(objs), sum(e[1] for e in objs) / 2 ** 30, len([e for e in ents if e[2].endswith('.json')]), CACHE_GB))
    return 0


if __name__ == '__main__':
    sys.exit(main())
