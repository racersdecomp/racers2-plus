#!/usr/bin/env python
"""The discarded functions as a constraint problem: which sizes and places of the /OPT:REF-dropped functions make every
ICF fold group keep the original's survivor (op317, op318; DF-13 ff.; model of the sort: icfsurv.py).

  deadfit.py model                 build the model of the current build in build/deadfit/ (after every build; about 45 s)
  deadfit.py search TAG WTS ROUNDS SECS START...   14 solver runs a round on islands (START = a solution file or `fresh`);
                                   WTS = `all`, or a file written by `deadfit.py cell KEY` to fit one key's groups first
  deadfit.py cell KEY > FILE       weights: only groups with key <= KEY (key = padded size * 100000 + relocations)
  deadfit.py port OLDNAMES NEWNAMES IN OUT         carry a solution over to a remodelled population (names file: realx.txt.names)
  deadfit.py solio save SOL TSV | load TSV SOL     a solution as text by name; landed.tsv is the landed one
  deadfit.py order SOLUTION KEY [N]                final order of one key's cell with the survivors marked *
  deadfit.py group ADDR...         members of fold groups in link order
  deadfit.py checks                evidence checks of the LIVE population: folded functions PS2 has in another object, and
                                   folded destructors that do not stand behind their constructor
  deadfit.py place apply|clean     put the stand-in bodies (bodies/*.txt, place.json) into src/ or take them out

  land.py FIT.tsv [--dry]          write a fit into src/ (the stand-ins of the last landing must be out first)
  reland.py FIT.tsv                bring the landed stand-ins to another fit, touching only those that differ (keeps slot order)
  fast.c                           the solver to use for a new fit: two stages, see its head (needs clang or gcc)
  popcmp.py POP.pkl SOLUTION       the population a fit predicts against the built objects
  remodel.py POP.pkl SOL OUT.out NEWPOP.pkl         correct the model from the built link

A fit is worth something only when the live population is right: fix what `checks` reports first.
Reads the PS2 map in lr2-ps2-extract and build/ps1/ps2db.json (both local). WTS and solution paths are relative to build/deadfit/."""
import glob
import os
import shutil
import subprocess
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, '..', '..'))
W = os.path.join(ROOT, 'build', 'deadfit')


def sync():
    os.makedirs(os.path.join(W, 'bodies'), exist_ok=True)
    for f in glob.glob(HERE + '/*.py') + glob.glob(HERE + '/bodies/*.txt') + [HERE + '/solve.c', HERE + '/place.json']:
        d = os.path.join(W, os.path.relpath(f, HERE))
        if os.path.exists(d) and os.path.basename(f) == 'place.json':
            continue            # the work folder's places win: they are the state of src/
        shutil.copyfile(f, d)
    exe, src = os.path.join(W, 'solve.exe'), os.path.join(W, 'solve.c')
    if not os.path.exists(exe) or open(src, 'rb').read() != open(src + '.built', 'rb').read():
        subprocess.run(['cl', '/nologo', '/O2', '/G6', 'solve.c', '/link', '/OUT:solve.exe'], cwd=W, check=True, stdout=subprocess.DEVNULL)
        shutil.copyfile(src, src + '.built')


def run(name, *args, cwd=ROOT, out=None):
    subprocess.run([sys.executable, os.path.join(W, name + '.py'), *args], cwd=cwd, check=True, stdout=out)


def main():
    if len(sys.argv) < 2 or sys.argv[1] in ('-h', '--help'):
        print(__doc__)
        return
    cmd, a = sys.argv[1], sys.argv[2:]
    sync()
    if cmd == 'model':
        for s in (('win', '401000', '401001'), ('prep3',), ('dom',), ('start',), ('deadgap',), ('prepx',), ('tight',)):
            run(*s)
    elif cmd in ('search', 'port', 'cell', 'solio'):
        run({'cell': 'cellw'}.get(cmd, cmd), *a, cwd=W)
    elif cmd in ('order', 'group', 'place'):
        run({'order': 'cellord', 'group': 'groupmem'}.get(cmd, cmd), *a)
    elif cmd == 'checks':
        run('objcheck')
        run('ctordtor')
    else:
        sys.exit('unknown command %s' % cmd)


if __name__ == '__main__':
    main()
