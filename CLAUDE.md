# Agent guide

Project-specific notes for AI assistants (Claude Code, Codex, etc.) working
in this repo. The two big "how do I add a test?" workflows are unit tests
and graphics tests -- both run headlessly in MAME via the
`jamieleecho/coco-dev` container image, in two separate parallel CI jobs
(`unit-tests` and `graphics-tests` in `.github/workflows/build.yml`).
Failing graphics tests upload an artifact named `graphics-test-results`
with the per-scenario actual / golden / diff PNGs and MAME log.

## Layout cheat-sheet

```
lib/                Canonical library sources (CMOC, C3 and LLVM OS calls)
c3/                 Native C3 build selection, headers, and ABI/kernel tests
cgfx/               CGFX graphics library (libcgfx.a)
unittest/           Text-mode unit tests (one .c per test)
graphictest/        Graphics tests: .c programs + scenario harness
  README.md         Detailed graphics-harness docs
  scenarios/<n>/    A graphics scenario
  shared/           gxtest.lua, compare.py, runner.sh
recipes/coco3/      Disk-image recipe; citest.sh; the test/ procedure file
docs/               Platform reference (CoCo 3 screen types, palette, etc.)
```

For the screen-type / palette / window-constraint background that informs
how a graphics test gets written, see [`docs/coco3-screens.md`](docs/coco3-screens.md).

## Running the test suites

Both require `MAME_ROMPATH` to point at a directory with `coco3.rom` plus a
disk-controller ROM (e.g. `disk11.rom`). Graphics tests additionally need
`python3` with `Pillow` and `numpy` (pre-installed in coco-dev; on bare
macOS / Linux: `python3 -m pip install --user Pillow numpy`, or
`brew install pillow numpy` if the system python is Homebrew's and
PEP 668 blocks pip). Run inside `coco-dev` or with the deps installed
locally:

```sh
# Unit tests (text-mode, parallel, one MAME boot per test)
make test-ci MAME_ROMPATH=/roms

# Graphics tests (one MAME boot per scenario; GFX_JOBS=16 in parallel)
make graphics-test MAME_ROMPATH=/roms
make graphics-test-wintest MAME_ROMPATH=/roms             # single scenario
make graphics-test MAME_ROMPATH=/roms GFX_JOBS=32      # bump concurrency

# Re-bless graphics goldens after intentional output change
make graphics-update-wintest CONFIRM=1 MAME_ROMPATH=/roms
```

`make dsk` rebuilds the recipe disk and needs the **NitrOS-9 source tree**
mounted as a sibling at `/src/nitros9`. The recipe disk
(`recipes/coco3/l2_coco3_cmoc_os9.dsk`) is **git-ignored, not committed** --
it's built on demand. Graphics tests use a separate graphics-only image,
`recipes/coco3/l2_coco3_graphics_tests.dsk`, leaving room for fonts and output.
`gfx-have-disk` builds that fixture only when missing and reuses it. Running the
graphics tests therefore needs the sibling NitrOS-9 tree at least once (to
build the disk); `coco-dev` provides it. There is no committed fallback disk.

---

## Adding a unit test

Unit tests are plain C programs that print `[PASS]` / `[FAIL]` to stdout.
The runner (`recipes/coco3/citest.sh`) captures stdout to a per-test `.out`
file on disk, then `grep -c '[FAIL]'` decides pass/fail.

1. **Write the test** at `unittest/<name>test.c`. Convention:

   ```c
   #include <stdio.h>
   int main(void) {
       int ok = check_some_thing();
       if (ok) printf("%s [PASS]\n", __func__);
       else    printf("%s [FAIL] reason\n", __func__);
       return ok ? 0 : 1;
   }
   ```

   Multiple `[PASS]`/`[FAIL]` lines per test are fine; any single `[FAIL]`
   marks the whole test as failed.

2. **Register the test in four places** (yes, four -- they're scoped to
   different artifacts):
   - `unittest/Makefile`: nothing needed if the default `%: %.c` rule fits
     (it does for most). Tests that need extra flags (e.g.
     `--add-os9-stack-space=NNNN` for big-stack programs) need an explicit
     rule like `hello:` / `wintest:`.
   - `recipes/coco3/recipe.mak`: add the test name to the `CMOC_OS9_TESTS`
     variable so it gets copied onto the disk.
   - `recipes/coco3/test`: append `echo <name>` and
     `<name> >>>-<name>.out`. This procedure file is what runs inside OS-9
     after boot.
   - (Optionally) `unittest/Makefile`'s `TESTS=` list, used by
     `make unittest-dsk` -- the smaller standalone disk used by humans.

3. **Verify**:
   ```sh
   make dsk
   make test-ci MAME_ROMPATH=/roms
   ```

If a test is known-broken and you want CI green, add its name to
`recipes/coco3/known-failures` (it becomes `XFAIL` instead of `FAIL`).

A test that times out at the fast `BUDGET` (default 120 s emulated) is
**automatically retried once at `BUDGET_SLOW`** (default 600 s) before
being reported as `TIMEOUT`. Don't pad the fast budget for legitimately
slow tests -- the retry handles it and keeps the common-case latency low.

The OS-9 shell's `>>>` operator is a **truncating redirect** (different
from `>` which appends to an existing file). The `test` procedure file uses
`>>>-<name>.out` to capture each test's output into a fresh file on the
disk; citest then reads those files back. If you write a test that uses
`>` accidentally, you'll see output from the previous run leak in.

---

## Adding a graphics test

Graphics tests are C programs that exercise the behavior of full
applications, including keyboard and mouse (joystick) input and video
output. The harness snapshots the running program at chosen moments and
compares each capture against a checked-in golden PNG.

Two facts about how the harness drives the test that shape how you author
one (the rest are in the gotchas section below):

- **Tests are launched by typing the program name at the NitrOS-9 shell
  prompt**, not from a startup procedure file. Startup-driven launches
  appear to run but the GIME never switches from `/term` to the program's
  `/w` graphics window when `_cgfx_select()` fires, so snapshots come back
  as the cowin text terminal instead of your graphics. The shim handles
  the typing -- you just write the scenario.

- **Disk activity has to settle before we can type reliably.** The CoCo
  keyboard scan drops characters that arrive while the FDC is busy, so
  the shim waits ~55 s after `DOS\r` for NitrOS-9 boot + recipe startup
  (which now also merges `SYS/std{fonts,ptrs,pats_2,pats_4,pats_16}` into
  grfdrv) to finish before typing the program name. If you write scenarios
  that type additional commands later, leave similarly generous gaps after
  any disk-touching action (loading a module, opening a file).

See `graphictest/README.md` for the long-form docs. The short version:

1. **Write the program** at `graphictest/<name>.c` -- opens `/w`, calls
   `_cgfx_select(outpath)`, draws.

2. **Build it onto the disk** by adding it to `CMOC_OS9_GRAPHICS_TESTS` in
   `recipes/coco3/recipe.mak`. If it needs more than the default OS-9 data
   memory (a stack-overflow at runtime), give it an explicit Makefile rule
   in `unittest/Makefile` with `--add-os9-stack-space=NNNN` (wintest uses 2048;
   bigger programs may need more).

3. **Write the scenario** at `graphictest/scenarios/<name>/scenario.lua`:

   ```lua
   local g = require "gxtest"
   g.wait(15)                                            -- let the program draw
   g.snapshot("01-first", { compare = "ssim", min_ssim = 0.55 })
   g.wait(10)
   g.snapshot("02-second", { compare = "ssim", min_ssim = 0.55 })
   ```

   The runner types `<name>\r` at the OS-9 shell prompt to launch the
   program. Override with `PROGRAM=...` if the scenario name and program
   name differ.

4. **First run will be NEW** (no golden):
   ```sh
   make graphics-test-<name> MAME_ROMPATH=/roms
   ```

5. **Eyeball the captures** at `<results-dir>/actual/*.png` (path printed
   in the runner output), then bless:
   ```sh
   make graphics-update-<name> CONFIRM=1 MAME_ROMPATH=/roms
   ```

6. **Run again to confirm** the harness now passes against the goldens.

### Comparison modes

- `compare = "pixel"` (default): per-channel delta tolerance. Good for
  deterministic output. `max_delta` (default 5), `max_diff_pct` (default
  0.1%).
- `compare = "ssim"`: structural-similarity score. Use for animated /
  random output. `min_ssim` defaults to 0.97; reduce it only when justified
  by intentional variation in the scenario.

Optional `mask = "name"` looks up `masks/<name>.png` in the scenario dir
and ignores any pixel where the mask is non-zero (white).

### Important gotchas (learned the hard way)

These are baked into `graphictest/shared/runner.sh`; preserve them if you
refactor.

- **MAME's `-autoboot_command` is silently suppressed when
  `-autoboot_script` is also set.** The shim drives the BASIC -> NitrOS-9
  transition itself by typing `DOS\r` via the natural keyboard.

- **The natural keyboard is disabled by default on the coco3 driver.** Set
  `manager.machine.natkeyboard.in_use = true` before posting.

- **Posting long strings drops characters** to the CoCo's keyboard-scan
  timing. Keep `nk:post()` arguments short (~8 chars including the CR).
  Per-char chunking is *worse*, not better -- `nk.empty` goes true before
  the keypress is actually delivered.

- **Typing while the disk drive is active drops characters.** Wait
  generously (~55s) between booting NitrOS-9 and typing the program name.
  The merge step (see next bullet) reads five SYS/ files and pushes the
  boot well past the pre-merge 35s mark; typing too early loses the first
  char of the program name and the shell reports `ERROR #216`.

- **Use the recipe's own `startup` verbatim.** Two lines matter:
  - `merge SYS/stdfonts SYS/stdptrs SYS/stdpats_2 SYS/stdpats_4 SYS/stdpats_16`
    loads NitrOS-9's standard fonts, mouse pointers, and 2/4/16-color
    pattern tables into grfdrv state -- the same canonical preamble
    upstream `startup.mv` runs. Without it `/w` graphics windows fall
    back to a minimal built-in font and have no pattern fills available.
    citest.sh writes its own startup for unit-test boots, so this cost is
    only paid by the graphics-test harness.
  - `display 1b 24 1b 20 1 0 0 28 18 0 1 2 1b 21` configures cowin's
    `/term` window -- without it the GIME stays in an unknown mode and
    graphics programs appear to do nothing.

- **Launch the program interactively, not from a startup procedure.** A
  startup-driven `shell <program>` runs but `_cgfx_select()` does not
  switch the GIME from `/term` to the program's `/w` window. Typing the
  program name at an interactive shell prompt does.

- **Force RGB monitor mode** for reproducible colors. The shim does:
  ```lua
  manager.machine.ioport.ports[":screen_config"]
      .fields["Monitor Type"].user_value = 1  -- 1 = RGB, 0 = Composite
  ```

- **`wintest` uses fixed graphics and exact pixel comparisons.** Its scenario
  drives UP/DOWN palette changes, RIGHT/LEFT window selection and SPACE exit.
  `check.sh` verifies full-frame restoration and a unique shell marker on the
  private disk. It no longer contains maze generation or a time() stub.

- **Goldens are pinned to the MAME version that blessed them.** Different MAME
  releases render the CoCo3 screen at different geometry / palette values.
  `compare.py` treats an actual-vs-golden size difference as a hard error
  ("DIMENSION MISMATCH", exit 2) rather than silently resizing -- so version
  drift surfaces clearly instead of as a mysterious SSIM/pixel failure. The
  runner passes `-noreadconfig` so a contributor's local `mame.ini` can't
  perturb the run, but that can't bridge a version gap: if a fresh checkout
  fails on dimensions or colors, compare `mame -version` against CI's
  `jamieleecho/coco-dev` before treating it as a harness bug.

- **`make graphics-test-*` won't rebuild the disk** if
  `recipes/coco3/l2_coco3_graphics_tests.dsk` already exists (`gfx-have-disk`
  helper). The disk is built once (needs the sibling `nitros9` tree) and
  then reused across scenarios; it is not committed.

- **GFX_BUDGET=100 (emulated seconds) is the floor.** Boot + display init +
  program launch + scenario waits add up.

- **`emu.wait(secs)` is the pause primitive in an autoboot_script Lua
  coroutine.** Don't try `coroutine.yield()` or
  `add_machine_frame_notifier()` -- both look reasonable but neither
  actually advances emulated time inside an autoboot_script context.

- **MAME's `-video none` snapshots reflect the GIME's live state**, not a
  cached framebuffer. `-video soft` produces byte-identical PNGs. So you
  don't need Xvfb, an X display, or any host video pipeline -- the
  snapshot is rendered straight from the emulated chip state. If a
  snapshot looks "stuck", the GIME *is* stuck; don't chase it as a
  rendering problem.

- **`WALL_TIMEOUT` enforcement falls back along three paths**: GNU
  `timeout` (Linux / coco-dev), `gtimeout` (macOS with Homebrew
  coreutils), or a `perl -e 'alarm shift; exec @ARGV'` one-liner
  (always available on macOS). The perl path can't do SIGTERM-then-
  SIGKILL escalation, but for MAME (which doesn't trap SIGALRM) the
  single signal is enough. MAME exit codes 124 / 137 / 142 all map to
  "killed by WALL_TIMEOUT".

### Diagnosing a failing scenario

When a snapshot doesn't match its golden and the diff PNG isn't enough,
**color-quantize the actual capture** -- it tells you immediately what
NitrOS-9 state the screen is in:

```python
from PIL import Image; from collections import Counter
img = Image.open("path/to/actual.png").convert("RGB")
px = list(img.getdata())
q = [(r>>5, g>>5, b>>5) for r,g,b in px]
for (r,g,b), n in Counter(q).most_common(5):
    print(f"({r*32},{g*32},{b*32}): {100*n/len(px):.0f}%")
```

Rough signatures observed in this project:

| Top colors                                  | What it means                         |
| ------------------------------------------- | ------------------------------------- |
| ~62% green (32,128,0) / ~37% black          | Still at the Color BASIC `OK` prompt  |
| ~99% green / ~1% black                      | Color BASIC `OK` with nothing typed   |
| ~80% purple (64,0,128) / ~20% black + white | NitrOS-9 `/term` cowin window         |
| Black background, colored shapes and white labels | Focused wintest graphics          |

If the screen is purple instead of showing the expected graphics, the program was launched but
its `_cgfx_select()` didn't switch the GIME -- check that you used
interactive launch and the recipe startup ran.

---

## Claude-only conventions

(Applies to Claude Code. Codex reads the same file via the `AGENTS.md`
symlink and can ignore the section or honor it.)

**Target verbosity: ~30 % of default** for everything Claude writes in
this repo -- comments, doc strings, README prose, scenario file headers,
PR / commit bodies, chat responses.

Trim:
- Sentences that narrate what code already says.
- "I've done X, now let me Y" connective tissue.
- Marketing intros to docs.
- A paragraph where a bullet would lose nothing.
- Restating what the user just said.

Keep:
- The *why* when it's non-obvious.
- Surprises the reader needs (gotchas, invariants).
- Comments that flag things the code can't express.

If a section feels under-explained, ask before re-padding.

---

## Keeping docs in sync with the code

When changing how anything in this repo is built, tested, configured, or
laid out, **update the docs in the same change**:

- **`CLAUDE.md` / `AGENTS.md`** (this file) -- the agent-facing guide.
  Anything that contradicts what's here is a doc bug. Examples that
  warrant an update: a new `make` target, a new env knob, a new
  scenario / unit-test registration step, a new gotcha, a deprecated
  flow, a relocated file.
- **`README.md`** -- user-facing build & quickstart.
- **`graphictest/README.md`** -- the graphics harness's own long-form
  doc; mirror any runner.sh / scenario API change here.
- **`recipes/coco3/README.md`** -- for recipe-disk or boot-disk changes.

A code change that leaves a doc stale is not done. If the change is too
small for a paragraph but worth a sentence, add the sentence.

## Pull-request flow

- Branch from `master`; we open PRs against `nitros9project/cmoc_os9`.
- `make test-ci` and `make graphics-test` should both be green before
  merge.
- Commit messages: imperative subject ("Fix X" not "Fixed X"), body
  explains the why, end with the standard `Co-Authored-By:` trailer.
- Graphics goldens live in git (small PNGs, ~10 KB each). Re-bless in a
  separate commit so reviewers can see the visual change distinctly.

## LLVM compatibility branch

`llvm/` builds libcmoc_os9_compat.a for mc6809-unknown-os9 with LLVM and
picolibc. It supplies getuid/asetuid/readln without using CMOC objects or
CMOC standard headers. See llvm/README.md. Existing lib/ and cgfx/ targets
remain CMOC-specific.

- `make -C llvm`: target library; OPT=Os by default, isolated out/<OPT>.
- `make -C llvm test`: host mock tests of the adapter semantics.
- `make -C llvm smoke`: build the real OS-9 kernel smoke-test module.
- `make -C llvm run-smoke`: use picolibc's OS-9 boot harness; requires emulator,
  boot disk and firmware. Host tests do not establish kernel execution.
- LLVM_BIN and OS9_SYSROOT override the sibling toolchain/picolibc defaults;
  HOST_CC selects the native compiler. Rebuilds always recompile target objects.

LLVM tests live in llvm/tests/ and use their own targets. They are not included
in the CMOC unittest/ Makefile or recipe disks. Keep the LLVM README and root
README in sync with changes here. LLVM code must use picolibc's uid_t and FILE
layouts; do not reuse CMOC's assembly stack offsets. readln converts CR to LF
and leaves NUL termination to its caller.

## Native C3 profile

`python3 c3/build.py --c3 /path/to/nitros9-languages/c3` compiles canonical
`lib/` C with C3 and selects the C3 ABI in the same assembly bodies. No CMOC
compiler or prebuilt library is used. Outputs and generated headers stay under
`c3/out/` (override with `--out`). Keep `README.md` and `c3/README.md` in sync.

Run `python3 -m unittest discover -s c3/tests -p 'test_*.py'` for the build-selection
regressions. `c3/test.py --c3 PATH` builds the ABI probes with both optimizer
settings; supply `--boot-disk IMAGE --firmware SREC --emulator USIM` to execute
them on the Pico-Thing kernel. The image must support `/dd/startup`. These tests
are separate from CMOC's `unittest/` and recipe registration. Check both compiler
profiles when changing shared bodies. Do not add C3 copies of library sources
or runtime trampolines. C3 header views expose signal handler values as opaque
words because C3 cannot declare a function returning a function-pointer typedef.
Keep canonical assembly implementations in assembly;
`utime`, `ltoa`, `dirseek`, `bsearch`, and `create` select their native ABI explicitly with
`NITROS9_C3` and bypass the automatic entry/call lowering passes. C3 compiler-owned
startup/FP primitives are not libc.

C3 has 8-character external identifiers, a signed byte type, and no unsigned-long
arithmetic. Generated header/name views and shared word-based arithmetic handle
those constraints; do not silently reinterpret unsigned arithmetic. API aliases,
shared assembly exits, callback arguments, and initialized data need native tests.
Application sizes are measured module lengths, not estimates or padded binaries.
`c3/size_report.py` reconciles map sections to complete modules; keep
`c3/SIZE-COMPARISON.md` and `c3/SIZE-ACCOUNTING.json` in sync when updating sizes.
Private stdio helpers keep FILE in U for C3. Data-only C units bypass optx to avoid
initializing BSS; ctype leaves are optimized separately to avoid merged returns.
I/O, status, and status-return bodies split into independent archive members;
existing private calls become normal linker references, without generated code.

The C3 optional archives also select canonical `math/`, `cgfx/`, `asm/`, and
`termcap/` sources. Preserve their assembly algorithms. `c3/rma_sources.py` selects
assembler syntax; `c3/optional.py` builds optional profiles. Keep provenance in
`c3/PORT-PARITY.json`. Run `c3/parity.py` for both optimizer variants; pass the same
kernel arguments as test.py plus `--fpo9 PATH` for execution. The compact default
archive and full floating archive must remain separate, so ordinary apps do not
pull in floating formatting or require FPO9. Shared CMOC builds must still pass.

## Shared native OS calls

`os9/build.py` selects LLVM ABI/syntax directly from `lib/*.as`, using the
C3 selector infrastructure. No runtime ABI wrappers or duplicated LLVM C
syscall bodies. `os9/include/os9.h` and `include/os9raw.h` are the canonical
LLVM runtime API; compiler-rt fetches a pin and installs them. Do not expose
the CMOC standard headers ahead of picolibc in an LLVM application's path.

`python3 -m unittest discover -s os9/tests -p 'test_*.py'` checks selection;
`os9/tests/check.py --help` describes the three-compiler kernel probe.
It is separate from CMOC recipe tests. `os9/tests/compare_sizes.py --help`
compares prepared bakeoff sources against two compiler/runtime/sysroot pairs.
Keep `os9/SIZE-COMPARISON.md` current when reporting those module sizes.
`make -C llvm` now also needs lwasm (`LWASM` override). Its host test target
uses the selector tests instead of the removed C syscall-marshalling mock.
Raw create reports E$CEF; overwrite/truncate belongs in Unix creat/create.

The shared OS-call selector supports native Windows Python: use `PurePath.as_posix()`
when passing path arguments to LWASM (its include scanner splits on `/`).
Canonical `os9.h` documents both the errno-free ABI 2 calls and the public
inline-assembly escape hatches; neither changes errno implicitly.

Generated OS-call sources and manifests use explicit UTF-8/LF. Source-manifest
keys use POSIX separators on every host; `.gitattributes` fixes hashed inputs
to LF. Keep the notice repository-scoped and preserve the distinction between
known license terms and unresolved inherited units.

Native argument guards live in the canonical assembly bodies. Sleep/syscall
require pointers; transfers require a nonnegative signed 16-bit count, permit
NULL data only at zero count, and never issue I/O for zero bytes. Rejected
arguments return E$BPAddr without errno or output writes. EOF output is optional;
device-name conversion fits 31 characters plus NUL in 32 bytes. The shared
`oscontracttest` exercises these contracts with CMOC, C3 and LLVM.
