# C Library support for OS-9/NitrOS-9

This project provides C libraries for CMOC, C3, and LLVM targeting OS-9/NitrOS-9
on the MC6809. The C library is based on the Kreider C library; the CMOC
CGFX library is based on Mike Sweet's CGFX7 library.

| Toolchain | Libraries | Build |
| --- | --- | --- |
| CMOC | `libc.a`, floating-point `libcf.a`, and `libcgfx.a` | `make libs` |
| C3 (native register ABI) | core, full floating stdio, CGFX, termcap, assembly utilities, debug | `python3 c3/build.py --c3 /path/to/nitros9-languages/c3` |
| LLVM with picolibc | `libcmoc_os9_compat.a` and optional `libcmoc_os9_float.a` | `make -C llvm` |

[CMOC](https://perso.b2b2c.ca/~sarrazip/dev/cmoc.html) is Pierre Sarrazin's
ANSI C cross-compiler. The LLVM port uses the MC6809 LLVM toolchain and an
OS-9 picolibc sysroot, with native implementations of the Kreider and OS-9
extensions. See [Building with LLVM](#building-with-llvm) below.

The shared headers retain inline `putchar`, `feof`, `fileno`, and character-classification
macros alongside their declared functions. This avoids pulling helper functions into
applications for ordinary calls. Use `#undef` for the corresponding macro before
taking a function address with C3, whose preprocessor requires macro arguments.
`toupper` and `tolower` remain functions to preserve non-letter input.

## Shared OS-9 calls

CMOC, C3 and LLVM use the same assembly bodies in `lib/*.as`. Calling
conventions are selected at build time without runtime ABI wrappers. LLVM's
compiler-rt fetches a pinned revision and installs this library's OS-call
headers; picolibc supplies Unix behavior above the native calls. Raw
`_os_create`/`n9_create` report an existing file; `creat`/`create` retain their
Unix overwrite policy.

See [build and kernel-test instructions](os9/README.md) and the controlled
[LLVM application size comparison](os9/SIZE-COMPARISON.md). Building the LLVM
native calls requires Python 3 and lwasm in addition to LLVM's tools.

## Building with C3

C3 compiles the canonical `lib/` sources with its native calling convention;
there are no CMOC objects or runtime ABI bridges in its archive. Existing time,
long conversion, directory seek, and binary search implementations remain assembly
with compile-time C3 ABI selection. Build the host
C3 tools and install LWTOOLS, then run:

```sh
python3 c3/build.py --c3 /path/to/nitros9-languages/c3
python3 -m unittest discover -s c3/tests -p 'test_*.py'
python3 c3/test.py --c3 /path/to/nitros9-languages/c3
```

The generated headers are in `c3/out/include`; the default non-floating stdio
archive is `c3/out/libc3.a`. C3's compiler-specific startup and floating arithmetic
primitives remain owned by the compiler. `c3/test.py` stages those primitives
without building or linking C3's old local C library. See [c3/README.md](c3/README.md)
for kernel tests, ABI details, and the measured [application sizes](c3/SIZE-COMPARISON.md).
The size report includes per-member linker-map accounting; `c3/size_report.py`
checks that loaded sections plus header/name/CRC reconcile to the complete module.
C3 also builds `libc3f.a`, `libcgfx.a`, `libtermcap.a`, `libalib.a`, and `libdbg.a`.
The scanner, atof, transcendental math, and graphics routines preserve their
assembly implementations; floating boundaries use C3 binary64. See
[c3/PORT-PARITY.json](c3/PORT-PARITY.json) for migration provenance and the
incomplete or inactive baseline files. `c3/parity.py` tests the migrated APIs
at both optimization levels, optionally on the OS-9 kernel.

## Building with CMOC

You will need CMOC, LWTOOLS, and ToolShed to build the libraries and programs.
Run the following commands from the repository root.

To make both the default non-floating-point `libc.a` and the floating-point
`libcf.a` C libraries, plus `libcgfx.a`, type:

```
make libs
```

To make just the default non-floating-point `libc.a`, type:

```
make -C lib clean libc.a
```

To make just the floating-point `libcf.a`, type:

```
make -C lib clean libcf.a
```

The default `libc.a` build uses a small dummy `pffloat` implementation so the
library can be built and linked for integer/string-only programs without
pulling in the MC6839 floating-point path. The `libcf.a` build enables
the MC6839 floating-point configuration and includes the real formatting and
parsing support.

From there, you can build the CoCo 3 NitrOS-9 test disk:
```
make dsk
```

This will create a disk image called `l2_coco3_cmoc_os9.dsk` under
`recipes/coco3/`. The recipe uses the local repository sources and a
nearby NitrOS-9 checkout for OS modules, commands, libraries, and disk tools.
Set `NITROS9DIR` if your NitrOS-9 checkout is not a sibling of this repository.

You can also build the smaller standalone unit-test disk:
```
make unittest-dsk
```

This will create a disk image called `test.dsk` which you can mount in an
emulator and run under NitrOS-9. A convenient script named `go` is placed in
the root folder of the disk. You can run this script to execute the
non-graphical runtime and regression tests. The CoCo 3-specific graphics
programs such as `wintest` are built onto the disk as separate graphics regression tests
under `graphictest/`. The standalone maze demo has moved to
[nitros9-apps/maze](https://github.com/nitros9project/nitros9-apps/tree/main/maze).

## Differences from the original Microware C Library

The original Microware C library worked within the limitations of the Microware K&R C compiler (e.g. the first 8 characters of a variable or function name were significant.) CMOC eliminates many of those limitations since it's a cross-compiler that runs on modern platforms.

Because of this, we have more freedom to be verbose with function names that were horribly abbreviated, and use calling conventions that are more uniform across the library.

An example of this are the low level C functions for opening and manipulating files in OS-9. Here's the way you would do this in Microware's K&R C compiler:

```
	int p = open("file", S_IREAD | S_IWRITE); // open file for reading and writing
	if (p != -1) {
		// success - valid path
		char buf[10];
		
		int c = read(p, buf, 10);
		if (c == -1) {
			// failure - print the error
			printf("error reading: %d\n", errno);
		}
	} else {
		// failure - print the error
		printf("error opening: %d\n", errno);
	}
```

While this code works and is certainly readable, it tends to fall in the trap of using the return value for one thing or another, complicating error handling.

In the case of open(), the return value is a path... unless -1 is returned, indicated an error occurred.

In the case of read(), a return value is the number of bytes read... unless -1 is returned, indicating an error occurred.

In both cases, we end up having to fetch the error in the global errno variable.

Microware moved to a more uniform method of function usage in [their Ultra C compiler](http://rab.ict.pwr.wroc.pl/dydaktyka/supwa/os9/MWARE/pdf/ultrac_lib_ref.pdf), which reserved the return value strictly for the error code. Here's the same code above rewritten with this new paradigm:

```
	pathid p;
	error_code result = _os_open("file", FAM_READ | FAM_WRITE, &p); // open file for reading and writing
	if (result == 0) {
		// success - valid path
		char buf[10];
		
		int size = 10;
		result = _os_read(p, buf, &size);
		if (result != 0) {
			// failure - print the error
			printf("error reading: %d\n", result);
		}
	} else {
		// failure - print the error
		printf("error opening: %d\n", result);
	}
```

There are several differences in this code:

1. Types are declared with more formal names (e.g. pathid instead of int)
2. The functions are prepended with '_os_'
3. The return value for the functions are reserved for the error -- no needing to pull the error out of errno.
4. The sane values that were being returned in the result of the function are now passed by reference.

While passing parameters by reference may be a bit more typing, this is arguably a cleaner, more consistent approach to using the low-level I/O and other system calls, and is the path being pursued in the creation of this library.

### Standard output is buffered

`exit()` and a return from `main` flush every stream, so standard output is
buffered like any other stream. On a terminal it is written at each newline
and before a read from the terminal; text without a newline waits in the
buffer. A program that mixes stdio with direct writes to path 1
(`write(1, ...)`, `_os_write`, or CGFX, whose `_cgfx_write` does an `I$Write`
on the path) must call `fflush(stdout)` before the direct write, as with any
C library. Otherwise `printf("Score: %d", n)` followed by a CGFX cursor move
comes out after the move. Until this change stdout was unbuffered, one system
call per byte, so programs written against earlier versions may rely on the
old order.

## Work to be done

- More unit tests are needed, especially around the low-level OS-9 I/O layer,
  stdio compatibility, and floating-point formatting/parsing behavior.

The core library is already usable, but it is not yet a complete port of all
historical Kreider and CGFX components.

## Building with LLVM

The `llvm/` directory provides an LLVM-native compatibility library alongside
picolibc, covering all 280 callable declarations in the active C library
headers. It includes OS-9 extensions, IEEE float/double math, numeric conversion,
and an optional floating stdio profile. CGFX is available for CMOC and C3; the LLVM profile does not include it.

You need a Clang build supporting `mc6809-unknown-os9`, LLVM archive/link tools,
and an installed OS-9 picolibc sysroot. After building picolibc, install it into
its staging directory (run this from the picolibc checkout):

```sh
meson install -C builddir-mc6809-os9-Os --destdir stage --no-rebuild
```

The installed path is `builddir-mc6809-os9-Os/stage/<prefix>`, where `<prefix>`
is Meson's configured installation prefix without the leading `/`: `usr/local`
for the default `/usr/local`, or `opt/homebrew` for `/opt/homebrew`.
Set and export the paths for your checkouts, adjusting the prefix as needed;
the remaining commands run from this repository's root:

```sh
export LLVM_BIN=/path/to/llvm-mc6809/build/bin
export OS9_SYSROOT=/path/to/picolibc/builddir-mc6809-os9-Os/stage/usr/local
make -C llvm -j4
```

Alternatively, set `PROJECTS=/path/to/projects` when `llvm-mc6809` and
`picolibc` are under that directory; its default sysroot assumes the
`/usr/local` prefix, so override `OS9_SYSROOT` for another prefix.
Outputs go in `llvm/out/Os/`; use `OPT=Oz` for a separate size-optimized build.

New code includes `cmoc_os9.h`. Existing Kreider code can force-include
`cmoc_os9_legacy.h` when compiling:

```sh
"$LLVM_BIN/clang" --target=mc6809-unknown-os9 \
  --sysroot="$OS9_SYSROOT" \
  -Os -Illvm/include -include llvm/include/cmoc_os9_legacy.h program.c \
  llvm/out/Os/libcmoc_os9_compat.a -o program
```

For floating `printf` output, place `llvm/out/Os/libcmoc_os9_float.a` before
`libcmoc_os9_compat.a` in the link command. LLVM programs use native picolibc
types and the LLVM calling convention; do not link the CMOC archives or add
the original CMOC `include/` directory to their include path.

Run the seven host test suites and cross-build checks from the repository root.
`test` needs only a host C compiler (`HOST_CC`, default `/usr/bin/clang`); the
cross-build checks use the exported toolchain and sysroot paths:

```sh
make -C llvm test
make -C llvm -j4 audit link-check smoke
```

The cross-build checks audit API coverage, link each callable archive symbol
with its dependencies, and validate two OS-9 smoke modules. They do not execute
the modules. Runtime validation uses picolibc's `scripts/run-mc6809-os9`;
set `OS9_RUNNER` to that script for an independent checkout. It needs ToolShed
`os9` on `PATH` and `usim09pt` on `PATH` (or set `NITROS9_USIM09PT` to the
emulator executable). Supply a Pico-Thing flat IDE boot image with a `/J0`
descriptor and its `rel_picothing.srec` firmware through `NITROS9_BOOT_DSK`
and `NITROS9_FIRMWARE`. Alternatively, set `NITROS9_RECIPES` to the NitrOS-9
`recipes/picothing` directory; the runner discovers both artifacts from the
selected recipe (`NITROS9_LEVEL=2` by default).

`floatsmoke` also requires clang's `FPO9` floating-point module. Set
`MC6809_FP_MODULE` to `lib/clang/<version>/lib/mc6809-unknown-os9/FPO9` in the
LLVM build; `-print-resource-dir` locates the versioned directory:

```sh
export MC6809_FP_MODULE="$("$LLVM_BIN/clang" --target=mc6809-unknown-os9 -print-resource-dir)/lib/mc6809-unknown-os9/FPO9"
NITROS9_BOOT_DSK=/path/to/boot.dsk \
  NITROS9_FIRMWARE=/path/to/rel_picothing.srec \
  make -C llvm run-smoke OS9_RUNNER=/path/to/picolibc/scripts/run-mc6809-os9
```

Cross compilation, host tests, API coverage, linkage, and module structure have
been verified. [Mark Murray reported](https://github.com/nitros9project/nitros9-c-libs/pull/36#issuecomment-6833594213)
that both `os9smoke` (identity and readln) and `floatsmoke` passed on NitrOS-9
Level 2 for Pico-Thing under `usim09pt`, with `FPO9` supplied through
`MC6809_FP_MODULE`. See [llvm/README.md](llvm/README.md) for ABI differences,
runner settings, licensing, and UUCPbb integration.

### Wait API compatibility

`_os_wait(process_id *child_id, status_code *status)` follows the Microware
Ultra C interface: return 0 or an OS-9 error code, with results through
pointers and errno unchanged. This replaces the former one-argument binding;
rebuild and update direct callers. Legacy `wait(int *status)` retains child
PID/-1/errno semantics. See [process contract tests](unittest/process-tests.md).

### Direct OS-call errors

All direct `_os_*`, `_os9_sleep`, and `n9_*` error-code calls leave `errno`
unchanged. Use their returned OS-9 code; legacy/Unix wrappers perform errno
translation. The 6809 keeps its native widths and service parameters.
See [the error contract and platform differences](os9/ERROR-CONTRACT.md).
