# Shared native OS-9 calls

`lib/*.as` is the source of OS-9 call implementations for CMOC, C3 and LLVM.
CMOC assembles the stack-argument bodies directly. C3's existing selector
places the first word/pointer in D. `os9/build.py` selects LLVM entries with
that argument and integer results in X, and U as the program data base.
Selection happens at build time: no foreign-ABI call, runtime adapter or
register-block staging is inserted around an ordinary OS call.

The generic `_os_syscall` remains available when a caller explicitly needs a
register block. Unix interfaces (`open`, `creat`, `read`, etc.) retain their
policy layer above the native calls. In particular `_os_create` and
`n9_create` issue raw I$Create and report E$CEF for an existing file; Unix
`creat` retains overwrite/truncate behavior.

`include/os9raw.h` declares services needed by compiler runtimes, including
32-bit X:U status/seek operations and module link/load results. Their original
LLVM assembly now lives in `lib/os9raw.as`, with its license attribution.
`os9/include/os9.h` owns LLVM's compatible public API, constants and aliases.
It must be installed alongside `os9raw.h`; do not put the entire CMOC include
directory before picolibc's standard headers in an LLVM application's search
path. LLVM compatibility names alias the same native symbols without code.

## Build

Python 3, lwasm and an LLVM MC6809 compiler/archiver are required:

```sh
python3 os9/build.py --clang /path/to/clang --ar /path/to/llvm-ar \
  --lwasm /path/to/lwasm --out os9/out/native
```

The output contains one archive member per independently reachable assembly
body and `sources.json` with source hashes. LLVM's compiler-rt invokes this
selector and adds startup/POSIX objects to `libclang_rt.os9.a`. The LLVM
compatibility library invokes the same selector. Neither consumer vendors
its own OS-call implementations.

## Validation

```sh
python3 -m unittest discover -s os9/tests -p 'test_*.py'
make -C llvm test
python3 os9/tests/check.py --help
```

`check.py` builds the same probe with all three compilers and runs it on a
NitrOS-9 kernel under USIM. It requires ToolShed `os9`, lwasm, CMOC, built C3,
an installed OS-9 LLVM/picolibc sysroot, and a Pico-Thing boot disk/firmware.
It checks success and error results, errno preservation, raw create semantics, zero/EOF
I/O, 32-bit positions, module operations, process identity/memory, fork,
wait and chain. A positive output marker is required for each compiler.

Direct entries never set errno. Legacy and POSIX adapters translate the returned
code. See [error contract and target adaptations](ERROR-CONTRACT.md).

## Compiler runtime contracts in CI

The `C runtime contracts` workflow builds and boots the same canonical
`unittest/oscontracttest.c`, `forktest.c`, `pipetest.c`, and `filetest.c` with
C3 and LLVM. CMOC runs them as part of the normal 55-test job. These are
library integration tests: argument/result ABI, direct errno preservation,
legacy error translation, and wrappers over real kernel services. They do
not replace kernel-owned tests in NitrOS-9.

Each compiler installs its modules into a private copy of the same small
CoCo 3 Level 2 image and uses `recipes/coco3/citest.sh`. Each suite must reach
its completion marker without a `[FAIL]`; missing modules, empty output,
assertions, and timeouts fail the job. There is no quarantine in this matrix.
Artifacts retain compile logs, source hashes, module sizes, statuses, output,
and the test disk, including when execution fails.

C3 builds from the pinned nitros9-languages commit already used by native-C3
CI. Its source/header syntax selection is the existing `c_view` step, not a
separate copy of the tests. Process tests call `exit(status)` explicitly;
this does not certify C3 startup's handling of a return value from main.

LLVM uses the checksum-pinned 1.1.0-rc3 Linux x86_64 bundle. Its compiler,
compiler builtins, libc, and headers stay at that release. Before compiling
contracts, `os9/ci/llvm_runtime.py` rebuilds startup and the POSIX adapters
from the commits pinned in the workflow (upstream llvm-mc6809 PR #8 and
picolibc PR #3), and rebuilds native OS calls from **this checkout**. All 25
OS-9 adapter members are replaced; the release's fallback archive members
are retained. Only the default 6809 integer configuration is used. This tests
our current direct-call contract against the compatible upstream adapters,
not against the older error convention in the unmodified release bundle.
The bundle is private to the job; no shared compiler installation is changed.

To run locally with an already compatible LLVM toolchain/sysroot:

```sh
python3 os9/tests/contracts.py --compiler llvm --llvm-bin /path/to/bin \
  --sysroot /path/to/os9/sysroot --disk /path/to/level2.dsk \
  --rompath /path/to/roms --out /tmp/contracts-llvm
python3 os9/tests/contracts.py --compiler c3 --c3 /path/to/nitros9-languages/c3 \
  --disk /path/to/level2.dsk --rompath /path/to/roms --out /tmp/contracts-c3
```

A base disk must include shell, utilpak1 (including mdir), PipeMan, and RBF.
The workflow builds it with the normal recipe and no demo programs.

Native Windows Python and LLVM are supported by the selector. Paths passed to
LWASM use forward slashes (`D:/source tree/lib/io.as`), because LWASM 4.24's
include-directory scanner does not split backslashes. No MSYS path conversion
or shell command construction is used. Generated files use UTF-8 and LF;
manifest keys use POSIX separators on every host. `.gitattributes` pins the
hashed source inputs to LF even with Windows `core.autocrlf` enabled.

ABI 2 native entries leave errno
unchanged; standalone compiler-rt adapters store raw OS-9 codes, whereas
picolibc's POSIX adapters map to its errno values.

`OS9_SYSCALL` and
`OS9_SYSCALL_BERR` remain public escape hatches; avoid overlapping B/D
operands and preserve U in an assembly entry for services that use it.

`os9/NOTICE` records the known Apache-2.0 WITH LLVM-exception notices and
the eleven inherited assembly units whose license grants remain unresolved.
It is provenance information, not a replacement license grant.
