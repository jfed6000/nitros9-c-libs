# File and directory contracts

`filetest` exercises the library against RBF on a disposable CoCo 3 NitrOS-9
Level 2 disk. It creates a PID-named private directory and file, restores the
data directory after changing it, and removes its fixtures. It must not run
against valuable data. The runner gives each test a separate disk copy.

## Coverage

The successful run has 97 assertions plus a completion marker. Repeated
position/size assertions are counted separately, not as distinct OS features.

- Missing-path open and existing-file create return exact native errors and
  preserve the descriptor output. Failed create leaves the existing size,
  contents, and open path position intact.
- Raw create refuses replacement; legacy `creat` deliberately truncates.
- Writes report their counts. Short reads preserve the untouched buffer tail.
  EOF and beyond-EOF reads return success with a zero count; EOF status is
  reported through the existing native output convention (minus one/zero).
- Seeking backward and overwriting preserves surrounding bytes and size.
  Seeking to `0x10002` tests the high word of the native 32-bit position;
  seeking and reading there do not grow the six-byte file. It does not test
  allocation of a large file or zero-filling a hole.
- Read-only paths reject writes and write-only paths reject reads, preserving
  counts on failure. Bad-path reads preserve counts and failed position queries
  preserve their output. These expectations apply to these tested bindings,
  not every OS service or every output buffer.
- Created owner permission bits are checked. Removing write permission makes
  a fresh write-open fail, and restoring the descriptor attributes through an
  already-open update path makes it succeed again.
- Native directory creation rejects duplicates. Relative open after a failed
  directory change proves that the current data directory stayed unchanged.
  Returning through `..` and reopening the fixture by its original name tests
  successful directory changes. Empty-directory removal follows the OS-9
  sequence of clearing its directory attribute and deleting it.
- Deleted files/directories cannot be reopened; repeated delete fails.

Every tested direct call starts with an errno sentinel and must preserve it
on success or error. Legacy open/read/write/chdir/unlink errors must set errno.
The legacy CMOC/C3 API uses native OS-9 error values. LLVM's CMOC-compatible
open retains native values while its POSIX read/write/chdir/unlink wrappers
translate to `EBADF`/`ENOENT`. The same source respects those API boundaries.
Counts remain native 16-bit integers; seek/status positions remain 32-bit longs.

## Binding regression

The new test exposed an attribute helper frame bug under the C3 ABI:
`_os_ss_attr` used a hard-coded pathname offset inside its private `openfile`
subroutine. Register-argument lowering saved the pathname at a different
location, but that helper still read the CMOC offset and returned E$PNNF for
an existing file. Its offset now derives from the selected public pathname
field, preserving the CMOC layout and selecting the correct C3 layout.
This is a library ABI binding fix, not a compiler-code-generation fix.

## Running and validation

`make test-ci` includes filetest. For a focused run, rebuild and install the
module (including execute attributes) into a bootable Level 2 image, then run:

```sh
TESTS=filetest DISK_SRC=/absolute/path/test.dsk ROMPATH=/absolute/path/roms \
  bash recipes/coco3/citest.sh
```

`make test-ci` builds a separate unit-test disk without the bundled utilities,
application package, and graphics demos. Adding this test left the combined
720 KiB demo disk almost full: pipetest's output hit 8192 bytes with only
512 bytes free. The unit image retains all test/helper modules and gives
output and fixtures working space; the regular demo/graphics image is separate.
Failed runs include directory sizes and free space in their diagnostics.

The runner requires `filetest [PASS] <count> file contracts complete` and rejects
any `[FAIL]` assertion. A silent successful replacement is rejected as
`FAIL[incomplete]`. A private negative control substitutes legacy truncating
`creat` for the duplicate raw-create call: return/output, preserved-size, and
preserved-content assertions fail. These variants are not production modes.

CI runs this test with CMOC in the full suite and with C3 and LLVM in the
[C runtime contract matrix](../os9/README.md#compiler-runtime-contracts-in-ci). Physical hardware, other OS levels,
public permissions across different user IDs, nonempty-directory removal,
execution-directory changes, sharing/locking, disk-full behavior, and rename
are outside this suite. The library currently exposes no rename API, so this
change does not invent one or run an external rename command.

Local results: MAME 0.289 passes all 55 CMOC unit tests. The same filetest
source passes all 97 assertions and the completion gate with CMOC, native
C3 (after the binding fix), and LLVM. Re-linking C3 against the old helper
fails at the attribute-change assertion. The C3/shared-OS selector tests and
LLVM host regression suite also pass. No tests are quarantined.
