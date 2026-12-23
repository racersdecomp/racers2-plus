# tools/ - what is here and which tool to use

This is the index of `tools/`, tiered by how much you can rely on a tool being
maintained:

- **CORE** - the tools every worker runs. Short how-to each.
- **RESEARCH KIT** - tools kept because a current tool, the build, the merge
  queue or a recent worker reaches them. Grouped by the question they answer.
- **ATTIC** - everything else, moved to `tools/attic/` on 2026-12-11 (tcon2).
  They are not deleted: an old note that names one still leads to it. One line
  each: what it did and the notes that discuss it.

The port's own tools (`port*.py`, `linux.py`, `web*`) are in [PORTING.md](../PORTING.md) "The checks", [LINUX.md](../LINUX.md) and
[WEB.md](../WEB.md). The rest of this file comes from the preservation repository.

Conventions:

- Run from a worktree root, after `source tools/env.sh` (Git Bash). Many tools
  also take `--src`/`--build`; they default through `tools/builddir.py`
  (`$LR2_BUILD` or `build/`).
- Every tool reads the ORIGINAL only through the read-only shared material
  (`tools/lr2paths.py`); nothing here writes into the main checkout.
- New tools: extend an existing tool (a flag, a mode, a subcommand) unless no
  existing one can take the job. New probes live in `build/scratch-<tag>/`;
  promote one to `tools/` only when a second worker needs it.
- If a script's job moves into another tool, keep the old name as a thin
  wrapper so briefs and notes keep working (`rcdiff.py` / `scorediff.py` call
  `cmpjson.py`).
- `tools/attic/` mirrors the old relative paths (`attic/ps2/dossier.py`). To use
  an archived tool, run it from `tools/attic/` (its relative imports still
  work); fix nothing inside it.
- Data and config files next to the tools are listed at the end.

## CORE

The nine tools workers actually use, with the usual invocation.

### `worktree.sh` - start a unit
`tools/worktree.sh <tag> [base]` creates branch `w/<tag>` from `integration`
(or `main`) in `../lr2-wt/<tag>` and pre-warms its build directory from the
object cache. Run the two setup lines it prints in the new worktree. Remove a
finished one with `git worktree remove ../lr2-wt/<tag> && git branch -D w/<tag>`
(or `tools/wtclean.py`).

### `env.sh` - set up the shell
`source tools/env.sh` in Git Bash. Puts the VC6 toolchain and the project venv
on PATH, exports `LR2_SHARED` (the main checkout: original exe, notes,
Ghidra exports) and puts `tools/pysite` on PYTHONPATH (reccmp hooks).

### `cmp.sh` - build and compare
`tools/cmp.sh` rebuilds and compares against the original; writes
`build/reccmp.json` (the main loop, ~40 s warm). `tools/cmp.sh 0xADDR` prints
the instruction diff of one function. Extra arguments go to reccmp; see the
header of the script for `LR2_ONLY`, `LR2_NOSLOT` and friends.

### `diff.sh` - one function's diff, no rebuild
`tools/diff.sh 0xADDR` prints the instruction diff of one function from the
LAST build (~3 s). Use it while iterating; `cmp.sh` when the tree changed.

### `fscore.py` - score one function exactly
`python tools/fscore.py <unit>.cpp 0xADDR` compiles just that unit (scratch,
exact flags) and scores the function as the full build would. Faster than a
whole `cmp.sh` when you are shaping one function; `--help` lists the variants.

### `precheck.sh` - the pre-land gate
`tools/precheck.sh --quick` before reporting or submitting (fast: static
checks, no full rebuild). `--notes <file>` also checks your notes file.
Without `--quick` it runs the full set (needed after a header change). Exit
status 1 if anything FAILs; a WARN is advisory.

### `queue.sh` - submit to the merge queue
`tools/queue.sh submit w/<tag> --note "one line: units, scores, caveats"`
records your committed tip; the runner lands it on `integration` with
precheck + build + the 100%-regression gate. Also `status`, `run`, `retry`,
`cancel`. Resubmitting a newer tip replaces a still-pending entry. `stranded --gains` lists worker commits with a measured gain that never landed.

### `equiv.py` - differential equivalence
`python tools/equiv.py 0xADDR [0xADDR ...]` runs the ORIGINAL bytes and OUR
compiled bytes of a function on identical random inputs (unicorn) and compares
everything observable. `--all-below 100` does every annotated function under
100%, `--verbose 0xADDR` dumps the first differing trial. Needs a build.

### `rtgate.sh` - runtime regression gate
`tools/rtgate.sh` runs the original game with ALL our hooks and our standalone
exe through the scripted scenarios (menu, race, ...) headless and compares
against `tools/rtgate_baseline.json`. Exit 0 pass, 1 fail, 2 no verdict; see
`tools/rtgate.py` and `notes/tooling.md` "Runtime gate". `rt.sh unit
<unit>.cpp` is the smaller per-unit check.

## RESEARCH KIT

Kept because a core tool, the build, the merge queue or a recent worker
reaches them (KEEP set of 2026-12-11). Grouped by the question they answer.


### analysis / census / meta  (52)
- `absreads.py` - absolute-operand (global / static) read counts, original vs ours.
- `bitmerge.py` - multi-bit `test` immediates that differ between the original and our build.
- `census.py` - one-command census of every non-exact game function.
- `cfgcmp.py` - control-flow shape of a function, original vs ours.
- `constreg.py` - shared helper for the scanners above: functions whose ORIGINAL keeps a constant in a callee-saved register.
- `dataaudit.py` - audit initial data: original bytes vs our image for every paired global; finds tables silently zero in our build.
- `datacheck.py` - compare the DATA that paired functions reference, in the original and in our image.
- `datalayout.py` - side-by-side data layout around one address: original vs our build.
- `equiv_class.py` - difference CLASS of an `equiv.py` DIFFERENT description (shared with `precheck`).
- `exe_score.py` - whole-exe scoreboard: the numbers the function headline does not cover. `--guards` = the .bss guard / order gate used by precheck (tools/bss_baseline.json, `--update-baseline` raises it).
- `expected_drops.py` - expected drops of a correct-over-percent change.
- `firstdiff.py` - first divergence of one function and its class.
- `fixledger.py` - structured dataset of matching fixes (by-product of landing) + lookup of similar past fixes.
- `fnindex.py` - per-function history index (`notes/fnindex.md`, `notes/progress/fnindex.json`).
- `handback.py` - the coordinator's per-worker bookkeeping in one command.
- `headless.py` - run pool workers as full headless sessions instead of Agent-tool subagents.
- `headless_selftest.py` - dependency-aware launches (`headless.py launch --after`, `mergequeue.py --after`).
- `make_reccmp_user.py` - writes the git-ignored `reccmp-user.yml` (path of the original exe for reccmp); `cmp.sh` runs it when the file is missing.
- `headline_audit.py` - recount "game functions byte-identical" without reccmp's scoring.
- `icffold.py` - attribution of linker-folded functions (identical COMDAT folding, `/OPT:ICF`) for reccmp.
- `immrelocs.py` - reccmp hook: do not read a plain constant as an address.
- `leaadd.py` - `lea rA, [rB + K]` in the original where ours has `mov` + `add`.
- `localwhatif.py` - which LOCAL-pass events give the original's registers?
- `lr2ann.py` - shared helpers: reccmp annotation scanning and C++ header indexing.
- `lr2common.py` - the shared helpers every tool used to copy: `git` / `git_rc`, `shared_root`, `build_dir`, `vc_env`, `pe_sections`.
- `objlink_selftest.py` - hard-linked object-cache restores (`pbuild.py LR2_OBJLINK`).
- `orphans.py` - unreferenced constants of the original `.rdata`, per compilation unit (source archaeology).
- `poolsweep.py` - is a function's operand-order residue an ABSOLUTE-ID tie?
- `progmap.py` - the program map (classes, hierarchy, header homes, ownership, statics, modules) plus a structural lint.
- `progress_common.py` - shared definitions for the dashboard data generators.
- `progress_data.py` - build the JSON files behind the progress dashboard. `--closure`: per-file checklist. `--register [--md]`: every line not known to be author code (tags and ledger debts), with counts; `--md` writes notes/register.md.
- `progress_extra.py` - extra dashboard datasets: exe_score, causes, checks, names, endgame, layout.
- `progress_forecast.py` - projected finish dates (`notes/progress/forecast.json`).
- `progress_history.py` - the dashboard's time-series and verification datasets.
- `progress_plan.py` - dashboard datasets for the plan view (`roadmap.json`, `similarity.json`).
- `progress_treemap.py` - dashboard dataset for the code treemap (one row per game function).
- `pysite/sitecustomize.py` - Loaded by every python started with tools/pysite on PYTHONPATH (tools/env.sh does that).
- `rcdiff.py` - thin shim (one week): `cmpjson.py --summary` (the implementation is in the attic).
- `recompute.py` - pointer-based memory READS the original performs more often than ours (re-compute vs reuse).
- `residue_tally.py` - rank the KINDS of difference left between our build and the original.
- `rootcause.py` - the root-cause map of a function's residue: the first diverging decision in COMPILE order.
- `rule.py` - look up a matching rule by ID or keyword (`rule.py <ID> | -k <kw> | --list | --selftest`).
- `scorediff.py` - thin shim (one week): `cmpjson.py --by-address` (the implementation is in the attic).
- `shapeclass.py` - split a function's residue into actionable sub-classes.
- `similar.py` - find matched functions that look like a given original function.
- `sitehunt.py` - where the missing real inline call sites of an inline-budget row come from.
- `sizecheck.py` - independent full-extent test for every function reccmp reports at 100%.
- `slotorder.py` - stack-slot assignment: measure and replay the frame model; `--solve` asks for a reference change, `--all` checks every function.
- `sx.py` - micro-benchmark harness on top of the permuter's scratch compile + exact scorer.
- `tagdb.py` - worker tag allocation: give a prefix, get the next free number.
- `typeaudit.py` - member types / sizes the original implies vs our PDB, per function or per field.
- `worklist.py` - which unmatched functions have a CONCRETE reason to be opened.
- `x86dis.py` - quick disassembly helpers for the exe (`func 0xADDR`, `xref 0xADDR`).
- `zeroweb.py` - the two fx11 signatures tree-wide (zero piece / escape barrier).


### merge / ship / queue / gate  (17)
- `artifactcheck.py` - refuse branches whose HISTORY carries build artifacts or binary blobs.
- `land.py` - land a worker branch on `integration` when it merges cleanly and does not regress.
- `land.sh` - shell entry point to `land.py`.
- `lastmile.py` - turn near-misses (>= 95%) into exact matches by a targeted, class-driven variant search.
- `lastmile_auto.sh` - unattended last-mile pass on a shipped commit (started by `shipwatch.py` when configured).
- `lintgate.py` - gate `reccmp-decomplint` on the ERROR COUNT, not its exit status.
- `mergequeue.py` - the merge queue itself: submit finished branches, land them with gates.
- `postship.py` - post-ship hook: everything done by hand after a verified ship, except the upload.
- `precheck.py` - pre-report gate for workers and integrators (run through `precheck.sh`).
- `queue_selftest.py` - merge-queue tooling (land gating, runner controls, auto-retry, ship dedupe).
- `ship.py` - the coordinator's verify step as one command (serialised through the `verify` slot pool).
- `ship.sh` - shell entry point to `ship.py`.
- `shipwatch.py` - ship sidecar + auto-retry for the merge queue, unattended.
- `shipwatch.sh` - shell entry point to `shipwatch.py`.
- `speclint.py` - lint for the clean-room spec set (maintained outside this repository; `precheck` skips its check when `docs/spec/` is absent).
- `triage.py` - deterministic diff triage for the matching work; `triage.sh` is its shell entry (`0xADDR | --json | --similar-fixes | --all`).
- `triage.sh` - shell entry point to `triage.py`.


### build / measure / score  (19)
- `autostub.py` - generate `src/stubs_auto.cpp`: placeholder definitions for every symbol the build references but nothing defines.
- `builddir.py` - the build directory every tool should read (`$LR2_BUILD` or `build/`).
- `cmpjson.py` - compare two reccmp JSONs: default entry-by-entry; `--strict` every field (proof a cached build equals an uncached one); `--summary [--top N]` counts and biggest drops/gains; `--by-address` scores by address only (renames allowed).
- `coffsym.py` - minimal COFF (`.obj`) reader: external symbols defined / referenced by an object.
- `counts.py` - one-command match counts of a build, every basis workers quote, headline first.
- `diffsites.py` - split every non-exact function's diff into SITES and classify each site.
- `exefresh.py` - is `build/LEGORacers2.exe` built from the sources now in this tree?
- `localstatics.py` - static-symbol references of our functions, read from the object files.
- `lr2paths.py` - machine-independent locations of the shared (non-git) material; source files and objects by base name (`srcfile`, `src_files`, `objfile`, `unit_of_obj`; `lr2paths.py rel NAME` in the shell).
- `mkres.py` - copy the resources of the installed original exe into a Win32 `.res` for our link.
- `objscore.py` - thin shim (one week): `fscore.py --obj` scores functions of an EXISTING object file.
- `pbuild.py` - compile a configured NMake build dir's objects in parallel through the machine-wide object cache, then let `cmake --build` link.
- `reccmp_fresh.py` - exit 0 when `<build>/reccmp.json` is fresh for the current sources (used by `cmp.sh`).
- `reccmp_noise.py` - known reccmp false drops: identical bytes, score below 100% only because an integer immediate equals an address.
- `slots.py` - machine-wide slot pool: limit heavy jobs (build / verify / runtime) across all worktrees (`run | status | clean | selftest`).
- `slots.sh` - shell entry point to `slots.py`.
- `slots_selftest.py` - slot scheduler.
- `selftest.py` - one runner for the selftests here (`--list`; `python tools/selftest.py [name ...]`).
- `stalecheck.py` - staleness check for the pair `build/reccmp.json` + `build/LEGORacers2.exe` (+ `.map`).
- `wtclean.py` - remove finished worktrees under `../lr2-wt` (dry run by default).


### back end (c2) replay  (11)
- `aliaswhy.py` - c2 may-alias queries per local / pointer index (`--summary UNIT 0xADDR`; `--diff UNIT 0xADDR SPEC VAR` shows a SCOPE edit moving a pointer's accesses to an index whose list holds the escaped local). Revived op49 (hit caps hid later functions).
- `escwhy.py` - which c2 fixpoint entry escapes an address-taken local (02 -> 06); locals passed by address to a call are 06 without it.
- `c2forcepop.py` - global-colouring what-ifs on a c2replay set.
- `c2hits.py` - which c2.dll functions run a different number of times for two source variants.
- `c2replay.py` - run the VC6 back end (c2.dll) on its own on saved front-end output (`notes/c2replay.md`).
- `c2replay_blk.py` - instruction / block order of one function at the tail-duplication pass.
- `c2replay_force.py` - override single decisions of c2's register allocator while it compiles a saved set.
  - op113: `force --search pick|cursor|assign|global --decisions BASE` = STACKED search: every single decision on top of BASE (greedy next level; baseline = BASE's forced score).
  - op113: decision `refs k4#f BLK N [COST] [@R0-R1]` = PER-RANGE REFERENCE force: variable k4#f gets N more counted references in block BLK in every priority round (pri += N_b x 2^d x 2N; live-through penalty becomes the referenced term; c2force action F); `--search refs --sym k4#f [--nref 1,2,3] [--blocks ..]` sweeps blocks; `nb BLK D` = op71's N_b force as a decision.
  - op113: decision `global K R` = LOCAL TEMP -> GLOBAL VALUE: the K-th local-pass definition gets a pre-coloured hint R (c2 takes R if free, no round-robin cursor step); `--search global`; the global colouring pass is not re-run with the extra range.
  - op113: `--explain [K] --decisions FILE` explains the FORCED run (picks with symbol names k4#f); `force --selftest` checks the op113 forces offline.
- `c2replay_il.py` - static decoder / editor of the front end's intermediate files (library used by `c2replay.py`).
- `c2replay_jo.py` - one function's instruction list at EVERY jump-optimiser pass and every cross-jump attempt.
- `c2replay_mut.py` - single deterministic edits of a saved set of intermediate files, then c2 alone.
- `c2replay_trace.py` - ground truth for the intermediate-file format: which bytes c2 reads as what.


### x87 / floating point  (15)
- `deadfst.py` - rule X61 scanner: x87 stores to a stack slot nothing reads afterwards.
- `decdist.py` - score source variants by LOCAL-pass DECISION DISTANCE instead of bytes.
- `fepredict.py` - the VC6 front end model as a predictor: which SOURCE change gives which IL change.
- `feprobe.py` - compile a small C++ probe through the front end only and print each function's IL compactly.
- `fxorder.py` - x87 operand order as a prediction.
- `imulorder.py` - which hash-decided operand compare is behind an INT (or any) commutative operand-order diff, and which id shift flips it.
- `ivanchor.py` - which induction pointer c2 keeps in each loop of a function.
- `keptdead.py` - what the ORIGINAL keeps and our build deletes: dead frame slots and dead counters.
- `tieedits.py` - which SOURCE EDITS flip an x87 / int operand-order tie, predicted without a build.
- `tieflip.py` - flip one operand-order tie and score.
- `tiekey.py` - on a register-only row: is the wrong register a TIE (statement order can fix it) or not?
- `tiepredict.py` - how c2 orders the operands of commutative operations in a unit, and which orders are decided by a NUMBERING TIE.
- `tieshift.py` - which id SHIFT flips an x87 operand-order hash tie.
- `x87census.py` - sort the x87 residue of functions into concrete mechanisms.
- `x87why.py` - one verdict per x87 residue site: which settled rule explains it and what the lever is.


### layout / frame / statics  (9)
- `deadfit/deadfit.py` - the discarded functions as a constraint problem on top of `icfsurv.py`: model, solver (`solve.c`), evidence checks of the live population. `deadfit/land.py` writes a fit into src/, `deadfit/reland.py` moves a landed fit to another one, `popcmp.py` compares its population with the built objects, `remodel.py` corrects the model from a link. - notes: workers/op317.md, op318.md, op320.md; layout_rules.md [DF-13 ff.]
- `foldpins.py` - pin identical-code fold groups to a stable alias name (`--write`); `--check` (precheck "foldpins") fails on a pin whose symbol is gone or moved.
- `foldsyms.py` - annotate ICF-folded library bodies from the link's PDB.
- `framescan.py` - list non-exact functions whose stack FRAME differs from the original's.
- `initpairs.py` - pair compiler-generated functions with no source line (same hook, after `staticpairs`).
- `layoutscore.py` - how far is the LAYOUT of our exe from the original's?
- `ordercheck.py` - did a statement move carry a memory load/store across a call in a different direction than the original?
- `staticorder.py` - predict / verify the order of static objects from their decorated names (bucket shown); `obj` and `all` check it against real object offsets. `globals BUILD --rename a=b` predicts whether global renames change a unit's .bss order (D10; replaces attic/globalorder.py, op187). `types BUILD PAIRS UNIT.obj --type Old=New --block A,B`: wrapper-type test on function-local statics (pair orders under another type name / scope numbers; I184).
- `libpull.py` - LINK library pull-order simulation: command-line objects, then each library walks the undefined list (BFS); `--diff` vs current order, `--why` pull triggers (op203: the original linked the engine side from libraries).
- `liblink.py` - link wrapper (RULE_LAUNCH_LINK, full builds): objects up to app.obj on the command line, then strmbase.lib (renbase..mtype) and engine.lib (the rest) built by LIB.EXE, as the original (op203); strips the libs' `lib:` prefixes from the map (raw map: LEGORacers2.map.lib). `--after LIB` places them behind that library (strmiids.lib); `--nodebug BUILD` relinks without /debug into BUILD/nodebug/ and sets the original link timestamp: the byte-identical exe (also what exe_score.py measures). Links with the private old-MSVCRT linker (`oldlink.py`; `LR2_OLDLINK=0` = normal one). `-DLR2_LIBLINK=OFF` = old all-objects link.
- `oldlink.py` - builds the private copy of LINK / LIB / CVTRES / MSPDB60 (`--compiler`: also CL, C1, C1XX, C2) that runs on the Visual Studio service pack's MSVCRT: LINK orders folded functions and import slots with that DLL's qsort, and today's Windows sorts differently (op286). `fetch_toolchain.py` installs that DLL (vs6sp6/cabs/os/system/msvcrt.dll); if it is missing the build FAILS (no silent fallback); `LR2_OLDLINK=0` is the explicit opt-out for experiments.
- `staticpairs.py` - pair the anonymous "function-local static" operands of matched functions (installed into reccmp by `pysite/sitecustomize.py`).


### symbols / headers / G10  (8)
- `g10.py` - the family entry point: `solve | plan SPEC | scan UNIT | hdr | s | budget` (the g10 tools below stay as one-week aliases).
- `g10budget.py` - BEFORE a header edit: which symbol-count changes are free and which functions a given change puts at risk.
- `g10hdr.py` - before landing a HEADER change: which functions in other units it disturbs.
- `g10predict.py` - file-context ties (rule G10) measured, predicted and solved for one unit.
- `hdrfaith.py` - header faithfulness against the PS2 symbols (class member sets); `--sigs` diffs compiled signatures (our PDB) with PS2 params / const. `--files` lists placement and header-vs-.cpp differences.
- `g10solve.py` - G10 edit search with per-gap symbol numbers; `--system` hands the header system to `g10system.py`.
- `g10system.py` - the G10 headers as a SYSTEM: classes, observed table, and what a planned header change does (`--plan`, `--diff`).
- `g10watch.py` - state of the G10 / S watch list between two reccmp JSONs.
- `s10system.py` - the SECOND header-count system: the unit-wide `$S<n>` counter (rule D35). Scores live in `s10_obs.tsv` (unit, layout, addr, score, tag, form - no name column: derive it from the address with `unit_names`).
- `symsweep.py` - symbol-count sweep: does adding k dead locals at the top of a function change its score? `--inline-sites` / `--census --rows F` = inline-site k-sweep per row (k window, position, restored callees).


### runtime / hook  (12)
- `hook_build.sh` - build the runtime harness (`lr2hook.dll` + `lr2launch.exe`).
- `hook_gen.py` - generate the `lr2hook.dll` patch table and run the static self-check.
- `msvcdemangle.py` - demangler for the Visual C++ 6.0 (32-bit) name decoration scheme, enough for this project.
- `pdbholder.py` - who holds this file open? (a build blocked by a locked PDB).
- `rt.py` - implementation of the runtime harness (`run | unit | scenario | visual | play | ...`).
- `rt.sh` - runtime check of our functions inside the original game (lr2hook harness); see `rt.py`.
- `rtgate.py` - Runtime regression gate (vis1; restructured by perfA): the original game with ALL our hooks, and our standalone exe,
- `rtstate.py` - game-state traces for the harness, and their diff.
- `rtvisual.py` - screenshots, visual diff and visual bisect for the harness.
- `sb.py` - standalone build runtime: run OUR exe with the original nowhere in the process.
- `sbinv.py` - static inventory of the standalone exe: what a run of it needs that the hook harness hid.
- `sdkpatch.py` - write a locally edited / trimmed copy of a DirectX 8.0 SDK base-class source into the build dir.


### inlining / IL / front end  (20)
- `ilcorpus.py` - which IL edits can the front end produce, and from which SOURCE edits?
- `ildec.py` - DECISION DISTANCE of a c2 replay without a source compile.
- `ildiff.py` - canonical form, distance and explanation of the difference between two front-end outputs of one function.
- `ilgens.py` - every available small SOURCE edit of one function, in one representation.
- `ilinv.py` - stage 2: find a SOURCE variant whose front-end output equals a target IL.
- `ilmap.py` - reverse search: given a function and its target IL, generate SOURCE spellings aimed at each winning IL edit.
- `ilmeasure.py` - compile one unit text through the c2replay capture and read the IL + code bytes of chosen functions.
- `ilmerge_live.py` - liveness-checked local merge for `ilsolve.py`.
- `ilrekey.py` - give the symbols an IL edit created the keys the front end would have given them.
- `ilsched.py` - IL edit -> SCHEDULER INPUT -> issue order, measured pair by pair.
- `ilsolve.py` - stage 1 of the compiler-based solver: BACKEND SEARCH over IL edits.
- `ilsweep.py` - sweep of the IL statement-move search over many functions, with a legality filter.
- `iltools_selftest.py` - the compiler-research IL tool family.
- `inlclone.py` - hand-written copies of existing inline helpers (for the inliner budget).
- `inlinecheck.py` - thin shim (one week): the inline-site explanation now lives in `attic/inlinecheck.py`.
- `inlinescan.py` - call sites one binary has and the other has not, per callee (also `inlsites.py --scan`).
- `inlprobe.py` - measure an inline decision's budget / share, per call and header. `--sim sites.json` (no compile)
  simulates the charged-site rule on a site tree: `--budget R` prints which calls stay calls, `--want "A B"` the R
  windows that give the original's call list (op70's FastOverlap simulator).
- `inlsites.py` - where did the ORIGINAL expand / call small inline helpers? (orig vs ours, per helper).
- `nbsweep.py` - N_b lever sweep: name / un-name the values of a call, per-call-site singleton accessors, pointer walks.
- `scopesweep.py` - declaration-SCOPE variants of one function, scored with `fscore.py`.


### scheduling / instruction order  (5)
- `sched.py` - the family entry point: `log | why | il` (schedsim / schedinv are libraries used by them).
- `knot.py` - large "knot" functions: region map, JOINT forced-decision set, decomposition on the saved c2replay set (`map | solve | prune`).
- `schedinv.py` - INVERSE replay of c2's list scheduler: from the original's order back to the decisions.
- `schedlog.py` - MEASURE c2's instruction scheduler for one function: events, edges, priorities.
- `schedsim.py` - replay of c2's list scheduler on the nodes/edges `schedlog.py` logged; drop/force edges as a what-if.
- `schedwhy.py` - explain a scheduler order difference: which dependence edge or priority tie put an instruction where the original has it (`0xADDR | --list | --batch | --selftest`).


### allocator / registers  (16)
- `regtrace.py` - the family entry point: `prio | log | split | whatif`.
- `localwhy.py` - explain a LOCAL-pass (scratch round-robin) register difference; `localwhy_sim.py` is its simulation / verdict part.
- `localwhy_sim.py` - localwhy_sim.py - simulation / verdict part of localwhy.py (imported by it; `--selftest` checks the replay).
- `prefcat.py` - which source constructs create register PREFERENCES in the global allocator.
- `pushmodel.py` - c2's callee-saved push / pop placement pass as an exact machine, measured.
- `reglog.py` - dump c2's register allocation for one function: the LOCAL (scratch) pass and the split / spill events.
- `regnorm.py` - is the rest of a function's diff ONLY register / stack-slot choice or order?
- `regpredict.py` - which SOURCE-LEVEL event moves a scratch-register choice?
- `regprio.py` - measure the GLOBAL allocator's decisions for one function.  op97: constant symbols print as `const V` (kind 7) or `addr@SYM` (kind 3/4 address constants); `REGPRIO_SYM=1` adds the symbol pointer and value-node kind/type. fab32: `--nb` / `--blk` label a record where the priority pass first references it (a once-used constant no longer shows the label of a later reuse of its record).
- `regression_gate_selftest.py` - precheck check `e`.
- `regscreen.py` - sensitivity screen: which source freedoms reach register choice with instructions unchanged (`run | table | hits`).
- `regscreen_edits.py` - deterministic source edits for register residue: naming, distance, width; singles and PAIRS.
- `regscreen_il.py` - inverse search on the back end's INPUT: any IL edit of a kind a source change could produce that makes c2 emit the original's bytes.
- `regsplit.py` - where and why c2 splits live ranges in one function, by source line; `--nb` / `--nbsweep`: force a block's N_b in the real c2 (op71 NB-SWEEP, notes/research/nb_sweep_recipe.md). `--cost LINE:D[:VALUE][@R0-R1]`: a constant use on LINE costs D more in the priority pass (op72 CONST-COST force, c2force action C). `--kret LINE:RET[:V][@R][/pcg]`: FUN_10725751 returns RET at the priority / copy-benefit / G16 sites; `--klog` / `--kunmark`: log its calls and 0x80 node marks; `--commits`: regprio COMMIT timeline (with esi score) of the forced compile (op73, c2force K/KR/KL/KM).
- `regtriage.py` - is a function's diff against the original register-only?
- `regwhatif.py` - what change in the GLOBAL allocator's inputs gives the original's registers?
- `regwhy.py` - explain a callee-saved register difference with the VC6 colour model (static estimator).


### source permuter  (22)
- `perm.sh` - permuter for the match-% tail; see `notes/permuter.md`.
- `permuter/__init__.py` - LR2 permuter package (see tools/permuter/main.py and notes/permuter.md).
- `permuter/classify.py` - Classify every near-miss (lo <= match < 1) of a reccmp JSON by the kind of diff.
- `permuter/coff.py` - COFF (.obj) reader for the permuter: sections, symbols, relocations, COMDAT selection.
- `permuter/guide.py` - Diff-driven search guidance.
- `permuter/helpers.py` - Inline helpers and macros of the headers a unit includes, as expression templates.
- `permuter/main.py` - LR2 permuter: search meaning-preserving source rewrites of one function until its compiled bytes
- `permuter/passes.py` - Mutation passes over one function body.
- `permuter/passes2.py` - Passes added by perm2: idioms taken from notes/match_cookbook.md.
- `permuter/passes3.py` - Passes added by perm3: the codegen rules R1-R15 of notes/vc6_codegen_levers.md as search moves.
- `permuter/passes4.py` - passes4.py - symbol-numbering passes (perm5). VC6 breaks operand-order ties by symbol id; ids are handed out in order of
- `permuter/passes6.py` - passes6.py - compiler tie-break passes (tools24): float assignment count (X45), branch-arm duplication of a shared
- `permuter/passes_lm.py` - passes_lm.py - targeted passes for tools/lastmile.py (worker lm1).
- `permuter/project.py` - Project facts for the permuter: exact compile command per source file (from CMake's NMake
- `permuter/routing.py` - Diff-class routing: which passes a function gets, by the class of its reccmp diff (classify.py, sched1).
- `permuter/score.py` - Scoring a candidate .obj against the original exe with reccmp's OWN comparator.
- `permuter/search.py` - Search driver: compile pool + scoring + population hill-climb / annealing for one function.
- `permuter/selftest5.py` - selftest5.py - unit cases for the perm5 symbol-numbering passes (passes4.py): each pass must produce an expected rewrite
- `permuter/selftest6.py` - selftest6.py - unit cases for the tools24 tie-break passes (passes6.py): each pass must produce the expected rewrite
- `permuter/source.py` - C++ (VC6 dialect) source model for the permuter: tokenizer, function locator, statement and
- `permuter/typeinfo.py` - Name-based type knowledge harvested from the sources (no real semantic analysis):
- `permuter/valuecheck.py` - Independent value-equivalence guard for permuter / lastmile variants (worker lm3).


### PS2 evidence  (11)
- `ps2/dossier.py` - PS2 dossier for one PC function: what the PS2 build says about it (worker pt1).
- `ps2/dwarf1.py` - DWARF v1 (.debug) reader for the PS2 ELF, and its type report / diff against our PDB (worker pt1).
- `ps2/elf32.py` - Minimal ELF32 little-endian reader (sections + symbol table) for the PS2 executable.
- `ps2/mwdemangle.py` - Demangler for the Metrowerks CodeWarrior (cfront / gcc-2 style) names of the PS2 build.
- `ps2/pcdb.py` - Reference database of the ORIGINAL PC exe, in the same shape as ps2db.py's.
- `ps2/ps2db.py` - Build a JSON database of the PS2 build (Metrowerks link map + unstripped ELF).
- `ps2/ps2dis.py` - ps2dis.py - PS2 (Metrowerks MIPS) disassembly + SOURCE-STRUCTURE summary of one function (ps2x2, from resid1).
- `ps2/ps2inlines.py` - ps2inlines.py - which header inline functions one original source file instantiated (hl9).
- `ps2/ps2match.py` - Match PS2 functions (ps2db.json) to original PC functions (pcdb.json).
- `ps2/tuinlines.py` - tuinlines.py - what one original source file compiled but did not keep (arc1, source archaeology).
- `ps2/unref.py` - unref.py - the PS2 link map's "Unreferenced symbols" (dead-stripped by the MW linker), against PC functions with


### Data and config files

- `brief_header.txt` - the standard brief header text used by `handback.py`.
- `dataaudit_waivers.txt` - waivers for `dataaudit.py`.
- `datacheck_waivers.txt` - waivers for `datacheck.py`.
- `equiv_known.txt` - known equivalence verdicts for `equiv.py` / `precheck`; a `class=no-result` line exempts a row equiv cannot finish (any other missing result fails the land).
- `helperfit.tsv` - registry of the fitted file-local helpers (`HELPER-FIT` tags), checked by precheck `helperfit`.
- `g10_classes.tsv`
- `g10_observed.tsv`
- `g10_pads.tsv`
- `g10_regress.tsv`
- `g10_scan.tsv`
- `g10_tables.tsv`
- `g10watch.txt` - G10 watch list.
- `ilcorpus_map.json` - data for `ilcorpus.py`.
- `filenames.tsv` - source names before 2026-12-21 -> path now (read by `lr2paths.py`).
- `link_order.txt` - unit link order, paths below `src/` (see `linkorder.py`).
- `lint_baseline.txt` - lint gate baseline.
- `orig_sizes.csv` - original function sizes for reccmp.
- `initpairs_sizes.csv` - address and size of the original compiler-generated functions `initpairs.py` pairs.
- `reccmp_const_imm.txt` - reccmp false-drop waivers.
- `rename_applied.tsv`
- `repair_ledger.tsv`
- `rtgate_baseline.json` - runtime gate baseline.
- `s10_obs.tsv` - full-build scores per (unit, layout hash, function), written by `s10system.py --observe`. Six columns (unit, layout, addr, score, tag, form): the name is derived from the address, and one row per (unit, layout, addr) is kept. This file must stay under ship.py's 500 KB tracked-file limit (currently ~340 KB): `--observe` replaces a unit's rows and collapses duplicates, so do not append rows by hand; a new observation set comes from a full build.
- `s10_regress.tsv`
- `s10_scan.tsv`
- `s10_spad.tsv`
- `schedprobe.cpp` - probe source for the scheduler tools.
- `schedwhy_flipmem.json` - cached flip experiment for `schedwhy.py`.
- `shared_constants.txt` - `shared_constants.py` output.
- `sizecheck_known.txt` - `sizecheck.py` exceptions.
- `stub_addresses.txt` - addresses for generated stubs (`autostub.py`).
- `tiepredict_dbg.c` - small C debug helper for `tiepredict.py`.
- `toolchain.sha256` - toolchain checksums.

## ATTIC

Moved to `tools/attic/` on 2026-12-11. Each line: what the tool did and
where it is discussed, so an old note still leads to it. Paths are relative
to `tools/attic/`. Data files that went with them are at the end.

- `addrremat.py` - the same member address `lea r, [base + K]` evaluated more often on one side. - notes: state_of_the_art.md; qhints/mo3.md; research/REGISTRY.md [mo3]
- `aliasfield.py` - dump c2's per-base alias FIELD triples for one function and flag field-31 collisions. - notes: workers/xr34.md; workers/xr35.md
- `audit/history_scan.py` - Scan every blob reachable from origin for copyright-risk content. Usage: python scan.py blobs.txt repo out.tsv - notes: history_audit.md
- `audit/sdk_overlap.py` - Count lines in pushed blobs that appear verbatim in Microsoft SDK / CRT / MFC sources. - notes: history_audit.md; workers/sdk1.md
- `benpredict.py` - which source sites can bring a split piece's BENEFIT to a wanted value. - notes: census_cen4.md; research_cycle.md; vc6_register_allocation.md
- `biasscan.py` - the "constant offset bias" signature: paired instructions whose displacements differ by one constant. - notes: queue.md; workers/lay1.md
- `bitfieldscan.py` - find members that were C bit fields in the original (rule K20). - notes: queue.md; tooling.md; research/TRACKS.md
- `c2freewalk.py` - model of c2's constant free walk. - notes: il_targets.md [XR22]; leads.md; state_of_the_art.md
- `c2idlifo.py` - verify on a `c2forcepop ids` log that every REUSE takes the most recently FREEd record. - notes: state_of_the_art.md; vc6_register_allocation.md; research/REGISTRY.md
- `c2log/backend_model.py` - MSVC6 (c2.dll 12.00.8966) back-end constants, verified on OUR scratch copy. - notes: queue.md; tooling.md; workers/inl1.md
- `c2log/c2dis.py` - Disassemble a range of the toolchain's C2.DLL (READ-ONLY) by virtual address, or list xrefs. - notes: queue.md; tooling.md; vc6_codegen_levers.md
- `c2replay_pairs.py` - forced PAIRS of allocator decisions, from the single-decision table of `c2replay_rows.py`. - notes: matching_rules.md [cx22]; queue.md; register_census.md
- `c2replay_rows.py` - for a list of functions: is there ONE forced allocator decision that gives the original bytes? - notes: c2replay.md; matching_rules.md [cx22]; queue.md
- `c2replay_table.py` - the mutation table: every mutation kind of `c2replay_mut.py` on a list of functions. - notes: c2replay.md; tooling.md; workers/c2replay1.md
- `c2tiescan.py` - find register-allocation pops decided by a RANGE-ID TIE, and score flipping them. - notes: state_of_the_art.md; vc6_register_allocation.md; research/REGISTRY.md
- `c2trace.py` - find WHERE the back end makes a code-generation decision. - notes: queue.md; tooling.md; vc6_il_order.md
- `c2trace/build.sh` - root="$(cd "$(dirname "${BASH_SOURCE[0]}")/../.." && pwd)" - notes: hook_harness.md; queue.md; tooling.md
- `callcmp.py` - a call result compared against a REGISTER. - notes: naming_pass.md; queue.md; state_of_the_art.md
- `ctxsweep.py` - context sweep: shift a unit's symbol count by k at one POSITION and score EVERY function. - notes: ctxsweep.md; tooling.md; research/REGISTRY.md
- `datasection.py` - annotated globals living in a different KIND of storage than in the original. - notes: matching_rules.md; queue.md; vc6_data_order.md
- `deadhome.py` - find DEAD HOME STORES: a register stored to a stack slot nothing else references. - notes: research_cycle.md; state_of_the_art.md [KP3]; qhints/dsv1.md
- `decsweep.py` - decision-distance pass over the rows of an `unnamesweep` run. - notes: state_of_the_art.md [fx2]; tooling.md; scratch_keep/al1/scratch-al1/sota_head.md [fx2]
- `defuse.py` - find x87 store+reload vs kept-on-stack differences. - notes: research_cycle.md; research/dossier_x87.md [shp15, xda1]; research/TRACKS.md
- `devscan.py` - find match-only devices in `src/` and classify their REACH (what else moves if one is removed). - notes: device_origins.md; device_reach.md; endgame_plan.md
- `duparm.py` - DUP-ARM variants: write the else arm of `if (A && B) {T} else {E}` twice. - notes: state_of_the_art.md; vc6_register_allocation.md [fr4]; qhints/fr8.md
- `dupscan.py` - duplicated-block scan: non-exact functions where tail duplication may be the lever. - notes: queue.md; state_of_the_art.md; scratch_keep/al1/scratch-al1/sota_head.md
- `equiv_harness/0x50d890.py` - ARENA = 0x3F000000 - notes: equiv_differences.md; workers/fp2.md
- `fanout.py` - find x87 fan-out copies the original has and ours lacks. - notes: workers/shp16.md
- `fetch_toolchain.py` - install the build toolchain under `tools/` from its original public sources (incl. the SP6 msvcrt.dll for oldlink.py, sha256-listed in toolchain.sha256). - notes: queue.md; state_of_the_art.md; scratch_keep/al1/scratch-al1/sota_head.md
- `fixhistory.py` - mine git history for small source edits that produced a byte-matching function. - notes: INDEX.md; match_cookbook.md; queue.md
- `fpfold.py` - list functions whose float CONSTANT arithmetic differs from the original's. - notes: research_cycle.md; state_of_the_art.md; x87_census.md
- `fpforce.py` - x87 residency what-if: force the residency test to reject/accept the K-th candidate, then score. - notes: state_of_the_art.md; x87_census.md; classes/cWaterFall.md
- `fporder.py` - x87 expression audit: does our function compute the same FP expressions, in the same association, as the original? - notes: big_brief.md; core_brief.md; leads.md
- `fpres.py` - log c2's x87 RESIDENCY decisions (which float variables live on the x87 stack) for one function. - notes: leads.md; matching_rules.md; match_only_inventory.md
- `fpunit.py` - compile one unit (scratch, exact flags) and report score + FP events per function. - notes: big_brief.md; queue.md; tooling.md
- `fpzero.py` - sign-of-zero audit (`0.0f - x`, `x + 0.0f`, `0.0f * x` vs `fchs` / dropped term). - notes: queue.md; workers/fpw3.md
- `framecensus.py` - functions whose FRAME KIND (ebp frame vs FPO / esp frame) differs, grouped by file and likely cause. - notes: matching_rules.md; research_cycle.md; vc6_layout.md
- `framereal.py` - which "frame" rows have REAL stack-slot differences (rule FRS-1). - notes: matching_rules.md; qhints/f16a.md; workers/fsp1.md
- `fsearch.py` - per-function source-lever search: one lever at a time, scored exactly as the build. - notes: fsearch.md; INDEX.md; queue.md
- `funcorder.py` - why is a game function not where the original has it? - notes: INDEX.md; layout_plan.md; layout_rules.md
- `g10regress.py` - regression set for the G10 header-system predictor. - notes: header_system.md; tooling.md; research/TRACKS.md
- `ghidra_fn.sh` - print the Ghidra pseudo-C of one original function. - notes: big_brief.md; match_brief.md; queue.md
- `ghidra_sync.sh` - import our names / types / signatures into Ghidra. - notes: match_brief.md; queue.md; tooling.md
- `globalorder.py` (attic) - superseded by `staticorder.py globals` (op187). - notes: naming_pass.md; queue.md; workers/names1.md
- `gtc.py` - GAMEDATA.GTC extractor.
- `gyscan.py` - decide per unit whether the ORIGINAL object was compiled with `/Gy` (function-level COMDATs). - notes: layout_rules.md; queue.md; state_of_the_art.md
- `gytry.sh` - build one `/Gy` variant in a private build dir and print what moves against the main build. - notes: layout_rules.md; state_of_the_art.md; scratch_keep/al1/scratch-al1/sota_head.md
- `gytry_diff.py` - diff the 100% lists of two saved `cmp.sh` outputs. - notes: workers/fx8.md; workers/tcon1.md
- `hdrsyms.py` - which SDK / CRT headers each game unit sees, and what each adds to the front-end symbol count. - notes: library_versions.md; queue.md; workers/lv1.md
- `hiddenret.py` - hidden return slots written as out-pointer parameters (`hiddenret_retn.py` is its PS2/PDB helper). - notes: research/TRACKS.md; workers/fr1.md; workers/fr2.md [fr1]
- `hiddenret_retn.py` - return-count evidence for `hiddenret.py` (needs the PS2 PCDB). - notes: queue.md; state_of_the_art.md; research/REGISTRY.md
- `hiddenthis.py` - hidden `this` parameters. - notes: queue.md; state_of_the_art.md [res10, res8]; research/TRACKS.md [LP1]
- `hierscan.py` - class hierarchy evidence from the ORIGINAL's constructors / destructors vs our class model. - notes: hierscan.md; queue.md; scratch_keep/hv2/scratch-hv2/h3.md
- `hook_check_unredirected.py` - independent cross-check of `hook_gen.py`: absolute references the table does not redirect. - notes: hook_harness.md
- `icfsurv.py` - which member of an ICF fold group survives in LINK 6.00 (predictor). - notes: endgame_plan.md; layout_rules.md; queue.md
- `icfwhatif.py` - what-if for the ICF survivor: which fold groups change their kept copy when objects are added. - notes: layout_rules.md; research_backlog.md [lay23, lay24]; state_of_the_art.md [lay10]
- `idiomscan.py` - signature detector for repeatable source idioms. - notes: workers/pat1.md
- `idxfold_scan.py` - sub-100 functions whose diff shows the IDX-FOLD signature. - notes: matching_rules.md; state_of_the_art.md; scratch_keep/al1/scratch-al1/sota_head.md
- `ilab/asmsum.py` - asm summary per function: instruction count, calls. usage: python asmsum.py FILE.asm [PREFIX] [--full NAME] - notes: research/dossier_x87.md; workers/inv1.md; workers/rsv6.md
- `ilab/fldpairs.py` - fldpairs.py ASM [prefix]: per function in a cl listing, the `fld A; fmul|fadd B` pairs with registers mapped to param names (x16r1, lab t61). - notes: workers/x16r1.md
- `ilab/ilab.py` - ilab (worker inv1): compile a standalone test file with the project's cl.exe arguments (front end + back end), - notes: il_targets.md; research/dossier_sched.md; research/dossier_x87.md
- `ilab/rrtab.py` - rrtab.py REGLOG_DEFS.txt - round-robin steps per construct for rr probe benches (rr1 format, kpr1 2026-12-02). - notes: matching_rules.md; workers/kpr1.md
- `ilcost.py` - exact front-end IL size (the inliner's `F.size`) and code digest per function. - notes: matching_rules.md; state_of_the_art.md; tooling.md
- `ilk_window.py` - ILK-1 packet lister for statement-move IL wins. - notes: il_targets.md; matching_rules.md; workers/ilk1.md
- `ilreorder.py` - move one of c2's post-inline IL records before/after another, re-run c2, score. - notes: ilreorder.md; il_targets.md; INDEX.md
- `ivorder.py` - flag loops whose PREHEADER setup order differs between the original and ours. - notes: matching_rules.md; research_cycle.md; state_of_the_art.md
- `joinreload.py` - find functions whose ORIGINAL stores a stack slot and reloads it straight away. - notes: state_of_the_art.md; vc6_register_allocation.md; research/REGISTRY.md
- `kp9scan.py` - non-exact functions whose ORIGINAL shows the KP9 sign. - notes: workers/kp9s.md
- `lensqstore.py` - rule X65 scanner: the LENGTH-SQUARED PIECE STORE (DEAD-FST-STOREBACK). - notes: matching_rules.md; research_cycle.md; classes/cAISupervisor.md
- `libmatch.py` - identify statically-linked library code in the exe. - notes: library_versions.md; queue.md; workers/b222.md
- `linkcheck.py` - does `link_order.txt` agree with the ORIGINAL image's data? - notes: matching_rules.md; queue.md; vc6_data_order.md
- `linkorder.py` - original link order of `src/` units -> `tools/link_order.txt` (read by `CMakeLists.txt`). - notes: matching_rules.md; nosource_inventory.md; queue.md
- `lit2_probe.py` - compile a template with substituted literals / flags and show the result per function. - notes: vc6_prior_art.md; workers/lit2.md
- `namecheck.py` - check candidate ORIGINAL names of `.bss` variables against the original's `.bss` order. - notes: name_recovery.md; queue.md; workers/bss5.md
- `namehash.py` - see "Data, layout, symbols". - notes: state_of_the_art.md; scratch_keep/al1/scratch-al1/sota_head.md; scratch_keep/cs3/scratch-cs3/sota_head.md
- `narrowscan.py` - candidates for the NARROW-USES and STORE-FWD-KILL rules. - notes: matching_rules.md; state_of_the_art.md; qhints/sf1.md
- `netpair.sh` - two instances of the original + our hooks: one hosts a DirectPlay8 network game, the other joins. - notes: workers/net1.md [net1]
- `paritysolve.py` - joint temp-parity solver for the X16 operand-order compares of one function (`dag | sites | measure`). - notes: parked.md; research_cycle.md; classes/scOBox.md
- `pesections.py` - name / size / sha1 of each PE section (proves two builds have identical code+data). - notes: tooling.md; scratch_keep/tool7/scratch-tool7/tooling_add.md
- `pickwhy.py` - explain one pop's pick decision, or find which pick gives a wanted register. - notes: workers/c2replay1.md; workers/deep1-pick.md; workers/deep2-tool.md
- `prebuild_libogg.py` - rebuild the prebuilt libogg objects in `third_party/xiph/ogg/prebuilt/`. - notes: workers/pp2.md
- `preevscan.py` - rule INLINE-ARG-PREEVAL: calls reached through an inline function pre-assign arguments before the push sequence; counts pre-evaluated argument values in the original and in ours. - notes: research_cycle.md; classes/cBrickManager.md; research/REGISTRY.md
- `prilever.py` - given a register-priority GAP, the cheapest source lever that closes it. - notes: queue.md; state_of_the_art.md [res4]; research/REGISTRY.md
- `prisweep.py` - systematic DUP-ARM / DUP-TAIL lead finder: force round-1 priorities in the REAL c2. - notes: state_of_the_art.md; vc6_register_allocation.md; research/REGISTRY.md
- `ps2/classstatics.py` - classstatics.py - every PS2 CLASS STATIC data member (LR2.MAP) mapped to a PC address and to our name (g10r4). - notes: header_system.md; research_cycle.md; workers/g10r4.md
- `ps2/filestatics.py` - filestatics.py - real names of FILE-STATIC data (and functions) from the PS2 link map, mapped to PC addresses (ps2x1). - notes: ps2_filestatics.md; queue.md; state_of_the_art.md
- `ps2/g10cands.py` - g10cands.py (gten1 lister, resolution by gten2 2026-12-07) - PS2-named member functions our headers do not - notes: header_system.md; research_cycle.md; research/TRACKS.md
- `ps2/leadcheck.py` - leadcheck.py - is a PS2 class / function ALREADY MODELLED in our tree? (wl2) - notes: core_brief.md; ps2_structure_leads.md; queue.md
- `ps2/lines.py` - DWARF v1 `.line` reader for the PS2 ELF: per function, the source line order of its code (worker ps2dw1). - notes: big_brief.md; header_reconstruction.md; header_system.md
- `ps2/locals.py` - Per-function locals / parameters / lexical blocks from the PS2 DWARF v1 .debug (worker ps2x1). - notes: header_reconstruction.md; workers/fnt2.md; workers/fx34.md
- `ps2/nametable.py` - nametable.py - the PC <-> PS2 NAME PAIRING TABLE for the naming pass (worker names1, notes/naming_pass.md). - notes: naming_pass.md; queue.md; workers/names1.md
- `ps2/ps2members.py` - ps2members.py (hdr28) - the COMPLETE PS2 member-function set per class (linked ps2db.json + the link map's - notes: research_cycle.md; research/TRACKS.md; workers/acs2.md
- `ps2/ps2report.py` - Write the reviewed-name tables from build/ps1/matches.json. - notes: ps2_names.md; workers/arc2.md; workers/ps1.md
- `ps2/ps2struct.py` - ps2struct.py - rank sub-100 functions by how far OUR SOURCE's control structure is from the PS2 build's (ps2x2). - notes: research_cycle.md; research/TRACKS.md; scratch_keep/ps2x2/scratch-ps2x2/notes_add.md
- `ps2/shape.py` - shape.py - control-flow SHAPE of a function: PS2 (Metrowerks MIPS) vs the PC original vs our build (ps2x1). - notes: leads.md; queue.md; state_of_the_art.md
- `ps2/staticnames.py` - staticnames.py - candidate REAL names for a unit's function-local statics, for `tools/staticorder.py solve`. - notes: queue.md; static_layout.md; workers/cx23.md
- `ps2/tostatic.py` - tostatic.py (g10r4) - move a file-scope global into its class as a static data member, at EVERY site. - notes: research_cycle.md; workers/g10r4.md
- `ps2/tuincludes.py` - tuincludes.py - which headers each original translation unit evidently included, against our #include sets (tuinc1). - notes: research_cycle.md; tu_includes.md; research/TRACKS.md
- `ps2/vtrename.py` - vtrename.py - class-aware renamer for virtual-slot placeholders (worker nm1, notes/naming_pass.md section 9c). - notes: leads.md; ps2_names.md; workers/nm1.md
- `ps2rename.py` - class-aware, overload-aware renamer: placeholder methods -> PS2 names. - notes: rename_batches.md; workers/rn1.md
- `ps2rename_batch.sh` - one-command rename batch: apply + build (fixing call sites) + score gate. - notes: workers/rn1.md
- `ps2rename_try.sh` - try a selector batch; PASS commits, FAIL reverts `src`. - notes: rename_batches.md; workers/rn1.md
- `refprobe.py` - which SOURCE construct adds / removes a COUNTED reference in the global colouring. - notes: queue.md; vc6_refcount_catalogue.md; research/REGISTRY.md
- `regpicks.py` - print the PICK-SCORE TERMS of the global colouring, pop by pop. - notes: state_of_the_art.md; vc6_register_allocation.md; research/REGISTRY.md
- `reloadcensus.py` - candidate list for rule CSE-BASE (library used by `reloadscan.py`). - notes: research_cycle.md; workers/cseb1.md
- `reloadscan.py` - which functions below 100% differ by a RE-READ. - notes: matching_rules.md [cx15]; queue.md; vc6_reload.md
- `remaining.py` - list game functions no branch has implemented yet, grouped by compilation unit. - notes: HANDOFF.md; nosource_inventory.md; queue.md
- `rename_apply.py` - apply the naming pass's renames mechanically across `src`. - notes: HANDOFF.md; naming_pass.md; queue.md
- `rename_callcmp.py` - compare two builds of the same source before and after a rename pass. - notes: naming_pass.md; workers/names2.md
- `rename_scope.py` - name-lookup check for `rename_apply.py`. - notes: naming_pass.md; workers/names2.md
- `reorder_unit.py` - put the function definitions of one `.cpp` into the original's address order, and prove nothing else changed. - notes: INDEX.md; layout_plan.md; layout_rules.md
- `richid.py` - which tool builds produced a PE file / the members of a library. - notes: library_versions.md; queue.md; research_backlog.md
- `rrsweep.py` - run the local-pass cursor-shift trial over non-exact rows and rank the hits. - notes: state_of_the_art.md [rr1]; research/REGISTRY.md; scratch_keep/al1/scratch-al1/sota_head.md [rr1]
- `rt_constaudit.py` - audit the hook table's data redirects. - notes: tooling.md; workers/rt4.md; workers/rt7.md
- `rt_dis.py` - disassemble `lr2hook.dll` at a VA, or a game function by name. - notes: core_brief.md; tooling.md; worktree_brief.md
- `rulescan.py` - flag sub-100 rows whose reccmp diff matches a SETTLED rule signature. - notes: research_cycle.md; state_of_the_art.md; classes/scTriangle.md
- `schedalias.py` - ALIAS-RELATION what-if on the scheduler log and replay (may-alias answers, edge kinds). - notes: tooling.md; workers/deep5-a.md; workers/deep5.md
- `scratchswap.py` - list functions whose FIRST real residue is a scratch-register name swap. - notes: vc6_register_allocation.md; workers/xr45.md
- `shapescan.py` - source-shape features of the EXTRA / many-site functions, clustered. - notes: queue.md; shape_triage.md; workers/shape1.md
- `shared_constants.py` - read-only data addresses the ORIGINAL references from 3+ compilation units. - notes: tooling.md
- `sibidiom.py` - sibling-idiom finder: exact functions whose ORIGINAL listing contains the same idiom. - notes: queue.md; state_of_the_art.md [sib1]; research/REGISTRY.md
- `slotcensus.py` - which non-matching functions differ in STACK SLOTS, and does a frame lever solve them. - notes: frame_census.md; research_cycle.md; vc6_layout.md
- `slotlib.py` - shared helpers on top of `slotorder.py` (library of `slotwhy` / `slotcensus` / `slotmember`; `--selftest` checks the frame reader). - notes: workers/deep1-slot.md; workers/deep2-tool.md; workers/deep2.md
- `slotmember.py` - the ORIGINAL's slot membership in terms of OUR objects. - notes: workers/deep2-tool.md; workers/deep2.md
- `slotpredict.py` - reverse map for the frame solver: which ORDINARY source edit gives the reference change `slotorder --solve` asks for. - notes: leads.md; research_cycle.md; research/REGISTRY.md
- `slotsweep.py` - join `slotorder --solve` over the slot rows of `notes/residue_tally.tsv`. - notes: qhints/sl2.md; workers/sl2.md
- `slotwhy.py` - explain one function's stack-slot difference. - notes: workers/deep1-slot.md; workers/deep2-tool.md; workers/deep2.md
- `srorder.py` - store / reload order of a function. - notes: research_cycle.md; state_of_the_art.md; classes/scShape.md
- `strmcmp.py` - compare the strmbase rows of `notes/library_functions.csv` against a prebuilt `STRMBASE.LIB`. - notes: library_versions.md; queue.md; workers/strm2.md
- `strorder.py` - string-pool order: original vs ours. - notes: queue.md; vc6_data_order.md; research/REGISTRY.md
- `stylecensus.py` - measured source-style census of the matched corpus, per unit, with deviations. - notes: big_brief.md; queue.md; style_census.md
- `switchcensus.py` - switch jump-table census: original vs ours. - notes: match_only_inventory.md; research_cycle.md [ibud1]; workers/rev1.md
- `symsens.py` - symbol-count sensitivity (rule G10) of functions, by measurement. - notes: HANDOFF.md; matching_rules.md [cx18]; queue.md
- `tailreach.py` - every game function not at 100%, with equiv verdict, runtime-hit status and a reachability class. - notes: queue.md; tail_reachability.md; tooling.md
- `test_duparm.py` - `duparm.py` (no compiler). - notes: state_of_the_art.md; vc6_register_allocation.md [fr4]; scratch_keep/al1/scratch-al1/sota_head.md
- `tiescan.py` - every exact priority tie in c2's global colouring of every function of a unit. - notes: state_of_the_art.md; vc6_register_allocation.md; research/REGISTRY.md
- `titrate.py` - inline-threshold titration: at which k does an inline decision flip? - notes: workers/deep1-inl.md; workers/deep1.md; workers/deep2-tool.md
- `tokenstats.py` - token / waste review for this project's Claude Code transcripts. - notes: HANDOFF.md; queue.md
- `triage_validate.py` - measure `triage.py` against functions that workers actually fixed. - notes: tooling.md; workers/tri1.md
- `unit_deps.py` - unit-level dependency graph of the original exe, for sequencing decompilation work. - notes: HANDOFF.md; queue.md; tooling.md
- `unitstatics.py` - can each per-unit pi static be paired BY UNIT without its own name? - notes: queue.md; tooling.md; workers/tools11.md
- `unnamegen.py` - variant generator for rule LP4: un-name (or name) block-local values. - notes: state_of_the_art.md [fx2]; tooling.md; research/REGISTRY.md
- `unnamesweep.py` - run `unnamegen.py`'s variants over every non-exact function. - notes: state_of_the_art.md [fx2]; tooling.md; scratch_keep/al1/scratch-al1/sota_head.md [fx2]
- `unwrapscan.py` - call the forwarded function directly instead of through a one-line forwarding inline. - notes: matching_rules.md [cx22]; queue.md; tooling.md
- `x16ids.py` - X16-PUSH-FORM census: resident-first vs memory-first order of a commutative x87 op. - notes: research_cycle.md; state_of_the_art.md; qhints/hdv1.md
- `x16scan.py` - list X16-PUSH-FORM sites in every non-exact function. - notes: research_cycle.md; state_of_the_art.md; qhints/x16b.md
- `inlinecheck.py` - check the inline sites of one function (moved from tools/ 2026-12-14; the old name is a shim for one week).
- `rcdiff.py` - thin wrapper over `cmpjson.py --summary` (moved from tools/ 2026-12-14; the old name is a shim for one week).
- `scorediff.py` - thin wrapper over `cmpjson.py --by-address` (moved from tools/ 2026-12-14; the old name is a shim for one week).

Data files in the attic: `block_network.ps1`, `rename_hold.txt`, `schedalias_probe.cpp`, `stylecensus_tested.tsv`.
