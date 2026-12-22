# Working on the decompilation

The goal is C++ that compiles, with Visual C++ 6.0, to the same machine code as the original
`LEGO Racers 2.exe` (image base 0x400000, file offset == RVA). Progress is measured by
[reccmp](https://github.com/isledecomp/reccmp).

## Local layout (git-ignored, must exist locally)

- `iso/install/LEGO Racers 2.exe` - the original binary (from your own copy of the game)
- `tools/msvc600-sp5` (portable VC6 with SP5 applied), `tools/dx8sdk` (DirectX 8.0 SDK) and `.venv`
  (reccmp, cmake, capstone): installed by `python tools/fetch_toolchain.py` and `tools/env.sh`
- Optional, not needed to build or compare: `extracted/`, the unpacked game data
  (`python tools/attic/gtc.py extract iso/install extracted`)
- Optional, for reading the original: a Ghidra decompilation and string dump of the exe, which you
  generate yourself with `tools/ghidra_scripts/`; they are never committed

## The loop (Git Bash)

```sh
tools/cmp.sh              # rebuild everything in build/, print reccmp summary
tools/cmp.sh 0x4e7bb0     # rebuild, print instruction diff for one function
```

`python tools/x86dis.py "iso/install/LEGO Racers 2.exe" func 0x4a2560` disassembles the original
with string references annotated; `... xref 0x549b7c` finds code referencing an address.

## Conventions

- One `.cpp`/`.h` pair per original compilation unit (best guess); functions in a file must be in
  ascending address order.
- Annotate every function: `// FUNCTION: LEGORACERS2 0x4a2560` directly above the definition
  (`// STUB:` if it is a placeholder that should not be compared). Globals: `// GLOBAL: LEGORACERS2 0x...`.
- Unknown names: `FUN_004a2560`, globals `g_unk0x549b58`, members `m_unk0x14`. Only use a real name
  when the binary gives evidence (strings, behaviour that is unambiguous). Engine classes are
  `c`-prefixed (`cFileCat`), structs `s`-prefixed (`sCompressedChunkInfo`).
- Parameters are `p_name`, members `m_name`, tabs for indentation, no modernisation or bug fixes.
- The original was built without RTTI and without exception handling (no /GX), /O2, static multithreaded CRT.
- The game was built with VC6 SP5 (cl 12.00.8804, back end 12.00.8966, SP5 CRT). `tools/env.sh` uses
  `tools/msvc600-sp5` when present: the portable VC6 with the SP5 `VC98\BIN`, `LIB` and `INCLUDE` files
  copied over it, and SP5's `OS\SYSTEM\MSVCEP.DLL` installed as `VC98\Bin\C2.DLL`. Do not add the
  Processor Pack back end (only libogg was built with it; those two objects are committed prebuilt, see
  `third_party/xiph/ogg/prebuilt/README.md`). Compiler version and optimisation flags have been ruled out as the cause
  of near-misses, so a diff means the source shape is still wrong.
- Never add original game data, the exe, string dumps or raw Ghidra output to the repo.

## Stubs are generated; precheck before you report

- **Do not hand-write trivial stubs.** Declare what you call (in your header or the shared stubs header under `src/`) and
  build: `tools/cmp.sh` runs `tools/autostub.py`, which collects the link's unresolved externals,
  demangles them and writes `stubs_auto.cpp` in `src/` (typed definitions returning 0 / doing nothing),
  then relinks. A stub disappears by itself once a real definition exists; the file is sorted and
  deterministic. Commit it with your work; on a merge conflict take either side and rebuild
  (`.gitattributes` merges it with `union`, and autostub regenerates it from scratch).
- Annotations: a name with an address (`FUN_004c0770`, `cFoo::FUN_004c0770`) gets
  `// STUB: LEGORACERS2 0x...` unless that address is annotated elsewhere, is a shared folded body,
  the method overrides a base-class method of the same name, or two stubs claim it. Anything else
  (constructors, `VTable0xNN`, data) is unannotated unless `tools/stub_addresses.txt` gives it an
  address (`<signature> 0xADDR [dims] # comment`; signatures as printed in
  `build/autostub_report.txt`). Data is only annotated when listed there. A stub nothing in our
  code references is dropped, unless its mangled name is listed with `keep` (useful when the STUB
  only names a call target in the original's code).
- Hand-written stubs (`stubs.cpp` in `src/`) are only for what cannot be generated: constructors whose base
  has no default constructor, bodies that must do something (`return p_out;`), C-linkage symbols,
  data with initialisers or a real layout. autostub prints `NEEDS A HAND-WRITTEN STUB` for these.
- `LR2_AUTOSTUB=0 tools/cmp.sh` disables it.
- Before reporting (workers) and before committing a merge (integrators), run
  `tools/precheck.sh [--quick] [--base <ref>]` from the
  worktree root. It prints PASS/FAIL with file:line for: (a) addresses annotated twice (FOLDED
  allowed) and annotations reccmp drops (a comment between `// FUNCTION:` and the definition), (b) `// GLOBAL:` inside cGameManager (0x5543f8-0x55dfd8) or on shared constants
  (`tools/shared_constants.txt`, regenerate with `tools/shared_constants.py`), (c) collapsed
  backslashes in path literals (checked against the exe's strings), (d) empty placeholder classes
  that are allocated or embedded, (e) every function at 100% on the base (default: merge-base with
  `integration`; built once per commit, JSON cached under `build/`) that is no longer at 100% listed with its cause in `tools/expected_drops/<tag>.tsv` (a drop is never a reason to keep a device), (f)
  your functions below 70% without CLOSE-REVIEWED / REVIEWED-OK in the notes file. `--static` runs
  a-d only (seconds). Fix every FAIL or explain it in your report.

## Source tree

- `src/Game Code/<folder>/` holds the game's own objects, `src/Engine/<folder>/` the engine library. Names are Title Case
  with blanks, taken from the PS2 build where known. `tools/filenames.tsv` maps the names from before 2026-12-21.
- Include a header by its path below `src/`: `#include "Engine/Core/Memory.h"`. Base names are unique in the tree.
- A new unit also needs a line in `tools/link_order.txt` (path below `src/`).
- Tools take a unit by its base name (`"Lego Wheel.cpp"`) and find it with `tools/lr2paths.py`: quote names in the shell, and
  never build a path as `src/<name>` in a tool.

## Matching notes

- The toolchain reproduces the original's exactly, and optimisation flags have been ruled out. Never
  attribute a diff to "compiler version": a diff means the source shape is wrong.
- A function counts as matched only when reccmp reports 100%.
- Exception handling is off; do not add `throw()`. No `#pragma optimize`, and no inline asm unless
  the original is unmistakably hand-written assembly.
- Singletons are function-local statics (`static cFoo s_foo;` inside the accessor). reccmp cannot
  resolve their names, so such accessors sit around 70-78% even when the instructions are identical.
- When the original calls a singleton accessor before evaluating a method's arguments, store the
  accessor result in a local first: `cMemManager* mm = cMemManager::GetInstance(); mm->Free(p);`.
- Thread-shared flags are `volatile`. Destructors that callers `call` are declared out of line.
- 5- and 15-byte functions that are just `jmp` or `push; call; ret` are usually compiler-generated
  static-initialiser / atexit thunks. Do not annotate them; note the address in a comment.
- Call Win32 and CRT functions as the real thing. a table of CRT/D3DX addresses maps
  them to names; the exe's import table (pefile is in `.venv`) maps import slots to APIs.
- Useful reference tables you can generate from the exe: every vtable (address, slot count, slot
  functions) and every string reference (`<code address> fn=<function> <string>`).
- Layout of the exe: 0x401000-0x49a000 is game code, 0x49a000-0x519e90 is the engine, and everything
  from 0x519e90 up is CRT, D3DX and unwind helpers.

## Taking a unit

The compilation units detected in the exe can be listed (start-end, function count, bytes,
largest function, strings referenced). A unit that includes the maths header begins with a 5-byte
`jmp` thunk followed by a 15-byte initialiser (`fld [pi]; fadd st,st; fstp [g_twoPi copy]; ret`);
including `maths.h` in the `.cpp` reproduces it. Units that do not include it are not detected, so a
listed "unit" may really be two or three; check for other evidence of a boundary.

When you are assigned units:

1. Read this whole file, then the stubs files in `src/` and a couple of matched files in
   `src/Game Code/` and `src/Engine/` for style.
2. Work out what the classes are from strings, vtables, callers
   (`tools/x86dis.py ... xref`) and the code itself (`tools/x86dis.py ... func`).
3. Create one `.cpp`/`.h` pair per unit, named after its main class, and put it in the
   matching folder under `src/Game Code/<folder>/` or `src/Engine/<folder>/`. Touch shared headers
   only for classes you own.
4. Decompile functions in ascending address order, smallest first when learning the class. Work each
   until reccmp reports 100% or you have made several distinct, hypothesis-driven attempts. Functions
   over about 800 bytes may be left as documented `// STUB:`s if time is short.
5. Report back concisely:
   - a table of every function in your units with its final percentage (or why it is not annotated);
   - the files you created;
   - unit boundaries you confirmed or corrected, with evidence;
   - class layouts, base classes, vtables (slot -> address -> meaning) and names, with evidence and
     confidence;
   - the exact lines you changed in shared headers;
   - for each function below 100%, the remaining diff (3-6 instruction lines) and what you tried;
   - reusable source idioms you discovered;
   - anything you did not verify.

## Working in a worktree (preferred for new work)

`tools/worktree.sh <tag>` creates branch `w/<tag>` in `../lr2-wt/<tag>`, so you have the whole tree
to yourself:

- Edit any file. Stubs for new callees are generated (see "Stubs are generated" above); never add a
  private copy of trivial stubs.
- Build and compare with plain `tools/cmp.sh [0xADDR]` from the worktree root; it finds the
  toolchain, venv and original exe in the main checkout (`$LR2_SHARED` after `source tools/env.sh`).
- Local-only reference material (the original exe, extracted data, decompilation dumps) is not in
  the worktree; read it from the main checkout. Run `tools/x86dis.py` against its
  `iso/install/LEGO Racers 2.exe`.
- Commit to your branch as often as you like (small commits, plain messages). Before submitting,
  make sure the tree builds, every function that left 100% is listed with its cause in
  `tools/expected_drops/<tag>.tsv`, and everything is committed.
- Branches are merged into `integration` one at a time behind a full build. Keep merges easy: put new
  code in new files, keep edits to shared headers minimal and local, and do not reformat or reorder
  code you are not changing.

## Idioms that reproduce the original (confirmed by reccmp)

- Loop kept with its test at the top (not rotated): the condition is an inline function call,
  `while (FUN_inline_ReadChunkHeader(&file, &tag, &size)) { ... }`. A search loop written
  `for (...) if (!x) goto found; return -1; found:` also keeps its original shape.
- Temporaries stored into the function's own parameter slots: the source assigns to the parameter
  (`p_d = 0; f(&p_d);`).
- "Store float to a stack slot, then push it": a float parameter of an inlined function.
- Object loaded before the arguments: an inline accessor returning a cast global. Arguments first: a
  direct cast expression at the call site.
- `fld`/`fstp` float copy: copied through a local (`float r = a->f; b->f = r;`). `mov` copy: direct
  member-to-member assignment.
- x87 evaluation order: accumulate in a local (`d = a; d += b; d += c;`); a single `a + b + c` is
  reordered. A negated scale passed to an inline helper gives `fchs` + `fadd`; writing
  `+= -s * x` gives `fsubr`.
- Member-wise struct copy (int, then a sub-struct): a user-defined `operator=` on a member type.
  Field-by-field copy through a pointer incremented in the `for` header gives ecx/edx with a
  trailing `add`.
- `memset` of an array member before the other members are built: the array is wrapped in a struct
  whose inline constructor does the memset (members are constructed before the vptr is stored).
- `delete[]` reading a count at ptr-4: the element type has a non-trivial destructor.
- `new T[n]` with an inline constructor gives an inline loop; a member array of a class with an
  empty out-of-line constructor goes through `` `vector constructor iterator' `` (0x401020).
- Two functions sharing one static-guard byte: the static lives in an inline accessor in a header.
  Name it for reccmp with a `// GLOBAL:` line followed by a comment holding the mangled symbol.
- `jecxz` / `rep stosd` / `rep stosb` or `rep movsd` / `rep movsb` fills and copies are the
  original's hand-written inline asm, written as a macro (size immediate, destination spilled to a
  local, which forces an ebp frame).
- `strcpy(buf + strlen(buf), s)` reproduces an append that intrinsic `strcat` does not.
- `(x & m) == m` with `m < 0x100` compiles to `and reg, m; cmp reg8, m`; `min(min(a, b), c)` from
  windef.h gives a double evaluation.
- Statically linked SDK code (DirectShow base classes at 0x49b000-0x4a20d0): compile the SDK's own
  source with its flags (`/GX`) rather than reconstructing it.
- A binary search that jumps to a "found" block placed after `return 0` comes from
  `if (c < 0) ... else if (c != 0) ... else return x;` inside a do-while.
- Loop test kept at the top: make the loop body the *then* branch and the exit the *else*:
  `while (1) { if (cond) { ... } else { break; } }`, or
  `do { if (size < units) { advance; } else { return x; } } while (...)`. VC6 duplicates the test at
  the bottom when the loop's first statement is an exit (`if (found) break; advance;`).
- Identical code written in each branch of an if/else (the compiler merges the copies) is register-
  allocated before the merge; writing the shared tail once after the if/else gives other registers.
- A counted loop that keeps a dead pointer increment: body `if (*p) p++; else p++;`.
- Spilled locals in the function's own parameter slots: assign to the parameters. Declaration and
  statement order never change which slot a local gets.
- Call result stored through a member pointer with swapped eax/ecx: go through a local
  (`int h = f(...); m_p->m_x = h;`).
- A value reloaded from memory each time where a copy would be cached: a reference local
  (`unsigned int& flags = obj->m_flags;`).
- `mov eax, 0` between a `sub` and its `js`: the loop limit is a named local computed first
  (`int diff = count - g_count; for (j = 0; j <= diff; j++)`).
- `if (!A || !B) X else Y` with X as the fall-through: `int ok = A && B; if (!ok) { X } else { Y }`.
- Source pointer hoisted and stepped by the element size: step it in the `for` header
  (`for (i = 0; i < n; i++, entry++)`); indexing reloads the member each iteration.
- VC6 orders the operands of an unparenthesised `a + b + c` / `a * b` chain canonically; explicit
  parentheses are respected, e.g. `(x*m0) + (y*m1) + (z*m2)` evaluates right to left;
  `(-a * b) + (c * d)` keeps `fchs` + `faddp`; a comparison emitted as `fld; fld; fcompp` compares
  against a `(double)` cast operand; `len = 1.0f / len; v *= len;` differs from `v *= 1.0f / len`.
- A function that writes through `this` and starts `mov eax, ecx` returns `*this`.
- `while (x == -1) { if (lo > hi) break; ... }` gives a binary search tested at top and bottom.
- Fields shared with another thread are `volatile` (keeps loads and stores in source order).
- An `{a, b}` pair copied as one struct gives load/load/store/store; scalar copies are CSE'd.
- `if (a | b)` (bitwise) compiles to `or; je`.
- A by-value class argument built in place (`push ecx; mov ecx, esp; call ctor`) is an implicit
  conversion (`cObject(9, ...)`), not an explicit temporary.
- Loops that compute the element pointer at the top of each iteration:
  `for (i ...) { T* v = &m_items[i]; ... }`.
- A class whose members are only 4-byte aligned next to 8-byte types is under `#pragma pack(4)`.
- `fabs(x) < 0.01f` uses a double constant holding the float value; `0.01` uses exactly 0.01.
- reccmp: a comment between `// FUNCTION:` and the definition loses the function; a `// GLOBAL:`
  takes the last identifier followed by `(`, so keep constructor arguments free of calls.

## Template for a factory-registered game class (confirmed to match the original bytes)
```cpp
// header
class cFoo : public cObject {            // or another engine base, e.g. cPosObject (cObject + m_pos at 0x58)
public:
	cFoo(sObjectDesc* p_desc) : cObject(9, p_desc, 0), m_x(-1) {}  // INLINE ctor; members in the init list
	void FUN_004a2f10();                 // slot 4 override: ...; cObject::FUN_004a2f10();
	void FUN_004a2fe0();                 // slot 7 override: cObject::FUN_004a2fe0(); ...
	int m_x;
};
// VTABLE: LEGORACERS2 0x...
class cFooFactory : public cObjectFactory {
public:
	cFooFactory(const char* p_name) : cObjectFactory(p_name) {}   // inline
	cObject* FUN_004a3e60(int p_unused, sObjectDesc* p_desc);   // the create slot keeps this name
};
// .cpp, in address order (maths.h included -> the 2 pi initialiser pair at the unit start)
// GLOBAL: LEGORACERS2 0x<bss address>
cFooFactory g_fooFactory("cFoo");          // -> jmp thunk + 26-byte initialiser, no atexit
// FUNCTION: LEGORACERS2 0x...
cObject* cFooFactory::FUN_004a3e60(int p_unused, sObjectDesc* p_desc) { return new cFoo(p_desc); }
```
- The class constructor is inline and gets inlined into the create function. Base and member
  construction go in the init list (body assignments put the vptr stores in the wrong place).
- cObject's vtable has 20 slots; subclasses add slot 20, a size getter (`return sizeof`-style constant).
- Description fields after the common head are class-specific; read them through a small params
  struct overlaid on the description.
- Cache a global's member pointer in a local before calling through it; a plain `for` loop filling
  -1 compiles to `or eax,-1; rep stosd` (memset does not match); per-unit `const float` values are
  loaded, not folded - annotate them `// GLOBAL:` so reccmp resolves them.
- Bash heredocs in this environment collapse `\` to `\`: check string literals after writing
  source files that way (prefer the Write/Edit tools for source).

Contributions are accepted under the project's license (LGPL-3.0-or-later).
