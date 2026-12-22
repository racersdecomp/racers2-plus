#!/usr/bin/env python3
"""Install the build toolchain under tools/ from its original public sources.

Every file that gets installed is checked against tools/toolchain.sha256 first; a file whose hash
does not match is never written, and if ANY listed file cannot be produced with the right hash the
script installs nothing and exits 1.  Nothing that is downloaded is ever executed: archives are only
unpacked (zip with Python, exe/cab with 7-Zip) and hashed.

  python tools/fetch_toolchain.py                  download + install what a build needs
  python tools/fetch_toolchain.py --all            ... plus the Processor Pack parts (vs6sp5/PP, extlibs/pp8943):
                                                   only needed to rebuild third_party/xiph/ogg/prebuilt
  python tools/fetch_toolchain.py --check          verify what is installed, no network (add --all for the PP parts)
  python tools/fetch_toolchain.py --from-private P  copy from a clone P of the private toolchain repo
  python tools/fetch_toolchain.py --parts msvc600,msvc600-sp5   only some top-level parts
  python tools/fetch_toolchain.py --dest DIR       install somewhere else (testing)

Sources (see README "Building"):
  msvc600/            github isledecomp/MSVC600-8168 @ 93d5bbe2582aa5b78a3a8dddd9498530fdd74061 (zip)
  dx8sdk/             github edgeforce/directx8 @ e6fa10f5f92bf523c15fdb068206ce25c8d2121d (zip)
  vs6sp6/cabs/os/system/msvcrt.dll  only that file, from archive.org item visual.-studio.v-6.0.-sp-6.-enterprise
                      (Service.Pack.6.for.Visual.Studio.6.rar -> VS6sp61.cab): the 2001 msvcrt that oldlink.py runs LINK on
  msvc600-sp5/        msvc600 + the VS6 SP5 files from archive.org item vs6sp5 (vs6sp5.exe: VC98 files in
                      VS6sp5*.cab; the SP5 back end C2.DLL ships there as msvcep.dll)
  vs6sp5/PP/x/        archive.org item vcpp5 (vcpp5.exe, Processor Pack Dec 2000)
  extlibs/pp8943/     Wayback raw capture 20010416025530 of the MSDN ppack vcpp.exe (c2.dll)
  extlibs/psdk_jul2000_x/  psdk-common.15.cab from the MSDN Feb 2001 disc (archive.org ISO browse URL)
  extlibs/psdk_jul2000_cab15/psdk-common.15.cab  the same cab itself (sha256-checked): cmake/lr2_libs.cmake extracts
                      the Win32 headers (shfolder.h, ...) from it at configure time
Needs 7-Zip (7z / 7za / 7zz, or C:\\Program Files\\7-Zip\\7z.exe) and about 1.5 GB of scratch space.
"""
import argparse
import hashlib
import os
import re
import shutil
import subprocess
import sys
import tempfile
import urllib.error
import urllib.request
import zipfile

LF, CR, NUL, CRLF = b'\n', b'\r', b'\0', b'\r\n'
HERE = os.path.dirname(os.path.abspath(__file__))
LIST = os.path.join(HERE, 'toolchain.sha256')

ISLE = '93d5bbe2582aa5b78a3a8dddd9498530fdd74061'
DX8 = 'e6fa10f5f92bf523c15fdb068206ce25c8d2121d'
ISO_ITEM = 'msdn-english-disc0727-february-2001-X08-00734'
DOWNLOADS = {
    'msvc600': dict(
        url='https://codeload.github.com/isledecomp/MSVC600-8168/zip/' + ISLE, kind='zip'),
    'dx8sdk': dict(
        url='https://codeload.github.com/edgeforce/directx8/zip/' + DX8, kind='zip'),
    'vs6sp5.exe': dict(
        url='https://archive.org/download/vs6sp5/vs6sp5.exe', kind='7z',
        md5='971e5b1791ee90e6f397ec7fae520ba9'),
    'vs6sp6.rar': dict(
        url='https://archive.org/download/visual.-studio.v-6.0.-sp-6.-enterprise/Service.Pack.6.for.Visual.Studio.6.rar',
        kind='7z', md5='b252e6f2b21f043080ecc574e0cbc9e1'),
    'vcpp5.exe': dict(
        url='https://archive.org/download/vcpp5/vcpp5.exe', kind='7z',
        md5='574e04a0bc863e8e1e8e28606da9d12f'),
    'vcpp.exe': dict(
        url='http://web.archive.org/web/20010416025530id_/http://msdn.microsoft.com:80/vstudio/downloads/ppack/vcpp.exe',
        kind='7z', sha256='a9c019a8c7e2d1d320b6bfdf570c156caffe198b27a1d6a86ce07cbb838d2598'),
    'psdk-common.15.cab': dict(
        url='https://archive.org/download/%s/1_PLATSDK_DDKS.iso/English%%2FPlatformSDK_July2000%%2FSetup%%2Fpsdk-common.15.cab' % ISO_ITEM,
        kind='7z', sha256='7d23c23ff9dea1a4e419fd0b51dd3abf4bffbd8bd14e2d4296722c6e9caa609c'),
}
# which downloads each top-level part of toolchain.sha256 needs
PART_NEEDS = {
    'msvc600': ['msvc600'],
    'dx8sdk': ['dx8sdk'],
    'msvc600-sp5': ['msvc600', 'vs6sp5.exe'],
    'vs6sp6': ['vs6sp6.rar'],
    'vs6sp5': ['vcpp5.exe'],
    'extlibs/pp8943': ['vcpp.exe'],
    'extlibs/psdk_jul2000_x': ['psdk-common.15.cab'],
}

# Not needed for a normal build (pp2): only libogg used the Processor Pack back ends, and its two objects are committed
# (third_party/xiph/ogg/prebuilt). Installed with --all, or --parts, to rebuild them (-DLR2_LIBOGG_FROM_SOURCE=ON).
OPTIONAL = {'vs6sp5', 'extlibs/pp8943'}

# The Platform SDK cab itself (not its members): cmake reads it from here. Installed with the psdk_jul2000_x part.
PSDK_CAB = 'psdk-common.15.cab'
PSDK_CAB_DIR = 'extlibs/psdk_jul2000_cab15'


def part_of(path):
    for p in sorted(PART_NEEDS, key=len, reverse=True):
        if path == p or path.startswith(p + '/'):
            return p
    return None


def read_list():
    ent = {}
    with open(LIST, encoding='utf-8') as f:
        for line in f:
            line = line.rstrip('\n')
            if not line:
                continue
            h, p = line.split(' *', 1)
            ent[p] = h
    return ent


def sha256_file(path):
    h = hashlib.sha256()
    with open(path, 'rb') as f:
        for chunk in iter(lambda: f.read(1 << 20), b''):
            h.update(chunk)
    return h.hexdigest()


def find_7z():
    for n in ('7z', '7za', '7zz', '7zr'):
        p = shutil.which(n)
        if p:
            return p
    for p in (r'C:\Program Files\7-Zip\7z.exe', r'C:\Program Files (x86)\7-Zip\7z.exe'):
        if os.path.exists(p):
            return p
    sys.exit('7-Zip not found (install it or put 7z on PATH)')


def download(name, spec, dest):
    print('  downloading', name, '...', flush=True)
    req = urllib.request.Request(spec['url'], headers={'User-Agent': 'racers2-fetch-toolchain'})
    try:
        r = urllib.request.urlopen(req, timeout=120)
    except urllib.error.HTTPError as e:
        sys.exit('STOP: HTTP %s from %s (not retrying; if this looks like a block, do not circumvent it)'
                 % (e.code, spec['url']))
    ctype = r.headers.get('Content-Type', '')
    if ctype.startswith('text/html'):
        sys.exit('STOP: %s returned an HTML page (%s), not a file; refusing to continue' % (spec['url'], ctype))
    md5, sha = hashlib.md5(), hashlib.sha256()
    part, size = dest + '.part', 0  # dest (kept by --cache) appears only when complete and verified
    with open(part, 'wb') as out:
        while True:
            b = r.read(1 << 20)
            if not b:
                break
            out.write(b)
            size += len(b)
            md5.update(b)
            sha.update(b)
    want = r.headers.get('Content-Length')
    if want and size != int(want):
        sys.exit('STOP: %s is cut short (%d of %s bytes); run again' % (name, size, want))
    if 'md5' in spec and md5.hexdigest() != spec['md5']:
        sys.exit('STOP: %s md5 %s != expected %s' % (name, md5.hexdigest(), spec['md5']))
    if 'sha256' in spec and sha.hexdigest() != spec['sha256']:
        sys.exit('STOP: %s sha256 %s != expected %s' % (name, sha.hexdigest(), spec['sha256']))
    os.replace(part, dest)


def link_volume(args, output):
    """A cabinet names its next volume in another case than the file has (Vs6sp52.cab for VS6sp52.cab): harmless on
    Windows, "Can't open volume" elsewhere. Link the asked-for name to the file; True when 7z should be run again."""
    m = re.search(r"Can't open volume: (\S+)", output)
    if os.name == 'nt' or not m:
        return False
    for a in args:
        if a.lower().endswith('.cab') and os.path.isfile(a):
            d = os.path.dirname(a)
            want = os.path.join(d, m.group(1))
            for f in os.listdir(d):
                if f.lower() == m.group(1).lower() and not os.path.exists(want):
                    os.symlink(f, want)
                    return True
    return False


def run7z(args):
    # never executes anything from the archive; 7z only unpacks
    while True:
        r = subprocess.run([find_7z()] + args, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        if r.returncode == 0 or not link_volume(args, r.stdout.decode('utf-8', 'replace')):
            break
    if r.returncode != 0:
        sys.exit('7z failed: %s\n%s' % (' '.join(args), r.stdout.decode('utf-8', 'replace')[-800:]))


class DirSource:
    def __init__(self, root):
        self.root = root

    def members(self):
        for dp, _, fn in os.walk(self.root):
            for f in fn:
                yield os.path.join(dp, f)

    def open(self, m):
        return open(m, 'rb')


class ZipSource:
    def __init__(self, path):
        self.z = zipfile.ZipFile(path)

    def members(self):
        for i in self.z.infolist():
            if not i.is_dir():
                yield i.filename

    def open(self, m):
        return self.z.open(m)


def prepare_sources(needs, tmp, cache):
    """Download and unpack what is needed; returns {download-name: [sources]}"""
    src = {}
    for name in needs:
        spec = DOWNLOADS[name]
        local = os.path.join(cache, name + ('.zip' if spec['kind'] == 'zip' else ''))
        if not os.path.exists(local):
            download(name, spec, local)
        if spec['kind'] == 'zip':
            src[name] = [ZipSource(local)]
        else:
            out = os.path.join(tmp, name + '.x')
            os.makedirs(out)
            run7z(['x', '-y', '-o' + out, local])
            if name == 'vs6sp5.exe':
                # the VC98 service-pack files live in the multi-volume cabinet VS6sp5*.cab
                cabs = os.path.join(out, 'VS6sp51.cab')
                out2 = os.path.join(tmp, name + '.cab.x')
                os.makedirs(out2)
                run7z(['x', '-y', '-ssc-', '-o' + out2, cabs, os.path.join('VC98', '*')])
                # C2.DLL ships as msvcep.dll at the top of the self-extractor
                src[name] = [DirSource(out2), DirSource(out)]
            elif name == 'vs6sp6.rar':
                # only msvcrt.dll (os\system) is wanted: the 2001-era MSVCRT for tools/oldlink.py (op286, LINK-QSORT-MSVCRT);
                # it is inside the multi-volume cabinet VS6sp61.cab (VS6sp62..4.cab continue it)
                cab = os.path.join(out, 'Service.Pack.6.for.Visual.Studio.6', 'VS6sp61.cab')
                out2 = os.path.join(tmp, name + '.cab.x')
                os.makedirs(out2)
                run7z(['x', '-y', '-ssc-', '-o' + out2, cab, os.path.join('os', 'system', 'msvcrt.dll')])
                src[name] = [DirSource(out2)]
            else:
                src[name] = [DirSource(out)]
    return src


def build_index(sources, want):
    """sha256 -> (source, member, crlf) for every member whose hash is in `want`.

    The GitHub zips carry text files with LF endings while the original install trees (made on
    Windows with autocrlf) have CRLF, so a text member also counts under its CRLF-converted hash.
    """
    idx = {}
    for s in sources:
        for m in s.members():
            with s.open(m) as f:
                data = f.read()
            d = hashlib.sha256(data).hexdigest()
            if d in want and d not in idx:
                idx[d] = (s, m, False)
            if LF in data and CR not in data and NUL not in data[:8192]:
                d2 = hashlib.sha256(data.replace(LF, CRLF)).hexdigest()
                if d2 in want and d2 not in idx:
                    idx[d2] = (s, m, True)
    return idx


def install_one(s, m, crlf, target, want_hash):
    os.makedirs(os.path.dirname(target), exist_ok=True)
    tmpf = target + '.part'
    with s.open(m) as f:
        data = f.read()
    if crlf:
        data = data.replace(LF, CRLF)
    if hashlib.sha256(data).hexdigest() != want_hash:  # never write a file that does not verify
        sys.exit('STOP: hash mismatch while installing ' + target)
    with open(tmpf, 'wb') as out:
        out.write(data)
    os.replace(tmpf, target)


def cmd_check(ent, dest, parts):
    bad = 0
    n = 0
    for p, h in ent.items():
        if parts and part_of(p) not in parts:
            continue
        n += 1
        t = os.path.join(dest, p)
        if not os.path.isfile(t):
            print('MISSING', p)
            bad += 1
        elif sha256_file(t) != h:
            print('MISMATCH', p)
            bad += 1
    if not parts or 'extlibs/psdk_jul2000_x' in parts:
        n += 1
        t = os.path.join(dest, PSDK_CAB_DIR, PSDK_CAB)
        if not os.path.isfile(t):
            print('MISSING', PSDK_CAB_DIR + '/' + PSDK_CAB)
            bad += 1
        elif sha256_file(t) != DOWNLOADS[PSDK_CAB]['sha256']:
            print('MISMATCH', PSDK_CAB_DIR + '/' + PSDK_CAB)
            bad += 1
    print('%d files checked, %d bad' % (n, bad))
    return 1 if bad else 0


def cmd_install(ent, dest, parts, private, keep, cache_dir=None):
    todo = {p: h for p, h in ent.items() if not parts or part_of(p) in parts}
    want = set(todo.values())
    tmp = tempfile.mkdtemp(prefix='fetch_toolchain_', dir=os.environ.get('LR2_FETCH_TMP'))
    cache = cache_dir or os.path.join(tmp, 'dl')
    os.makedirs(cache, exist_ok=True)
    try:
        if private:
            # same relative layout as the install tree: one DirSource per part, path-independent hashing
            sources = [DirSource(private)]
        else:
            needs = []
            for p in sorted({part_of(x) for x in todo}):
                if p is None:
                    sys.exit('toolchain.sha256 has a path with no known part')
                for n in PART_NEEDS[p]:
                    if n not in needs:
                        needs.append(n)
            print('sources needed:', ', '.join(needs))
            by = prepare_sources(needs, tmp, cache)
            sources = [s for n in needs for s in by[n]]
        print('hashing sources ...', flush=True)
        idx = build_index(sources, want)
        missing = [p for p, h in todo.items() if h not in idx]
        if missing:
            print('REFUSING to install: %d listed files have no source with the right hash, e.g.:' % len(missing))
            for p in missing[:15]:
                print('   ', p)
            if os.environ.get('LR2_FETCH_DEBUG'):
                with open('fetch_missing.txt', 'w') as f:
                    f.write('\n'.join(missing))
            return 1
        print('all %d files verified, installing into %s' % (len(todo), dest))
        for p, h in todo.items():
            s, m, crlf = idx[h]
            install_one(s, m, crlf, os.path.join(dest, p), h)
        if not parts or 'extlibs/psdk_jul2000_x' in parts:
            # the cab itself, where cmake/lr2_libs.cmake reads it (sha256 checked here)
            cands = [os.path.join(cache, PSDK_CAB)]
            if private:
                cands = [os.path.join(dp, PSDK_CAB) for dp, _, fn in os.walk(private) if PSDK_CAB in fn]
            for c in cands:
                if os.path.isfile(c) and sha256_file(c) == DOWNLOADS[PSDK_CAB]['sha256']:
                    os.makedirs(os.path.join(dest, PSDK_CAB_DIR), exist_ok=True)
                    shutil.copyfile(c, os.path.join(dest, PSDK_CAB_DIR, PSDK_CAB))
                    break
        return cmd_check(ent, dest, parts)
    finally:
        if keep:
            print('kept scratch dir', tmp)
        else:
            shutil.rmtree(tmp, ignore_errors=True)


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('--check', action='store_true', help='verify installed files only (no network)')
    ap.add_argument('--from-private', metavar='PATH', help='copy from a clone of the private toolchain repo')
    ap.add_argument('--dest', default=HERE, help='install root (default: this tools/ directory)')
    ap.add_argument('--parts', help='comma list of: ' + ', '.join(PART_NEEDS))
    ap.add_argument('--all', action='store_true', help='also the optional parts: ' + ', '.join(sorted(OPTIONAL)))
    ap.add_argument('--keep-tmp', action='store_true')
    ap.add_argument('--cache', help='keep and reuse downloaded archives in this directory')
    a = ap.parse_args()
    parts = set(a.parts.split(',')) if a.parts else None if a.all else set(PART_NEEDS) - OPTIONAL
    if parts and not parts <= set(PART_NEEDS):
        sys.exit('unknown part(s): %s' % ', '.join(sorted(parts - set(PART_NEEDS))))
    ent = read_list()
    if a.check:
        return cmd_check(ent, a.dest, parts)
    return cmd_install(ent, a.dest, parts, a.from_private, a.keep_tmp, a.cache)


if __name__ == '__main__':
    sys.exit(main())
