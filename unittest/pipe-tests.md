# Pipe and inherited-path contracts

`pipetest` runs on CoCo 3 NitrOS-9 Level 2 with the classic anonymous
PipeMan. It uses the real kernel services through the C library, forks
controlled children from its own module, and requires no helper executable.

## Coverage

- Two anonymous pipe opens have independent buffers.
- Fork inherits standard paths 0, 1 and 2. The child's next duplicate must
  occupy slot 3, even while the parent has additional paths open.
- An empty pipe read stays in kernel context until the parent supplies data.
- A 512-byte write exceeds the classic PipeMan's 256-byte buffer; draining
  the pipe lets the blocked writer finish.
- Binary payloads cover every byte value, including NUL, CR/LF and high-bit
  bytes. Reads and writes accept positive partial transfers and validate
  all 512 bytes in order.
- Closing a parent path image preserves the child's inherited image.
- Another open image of the pipe path prevents EOF. Closing the final
  other image wakes the reader with a zero-byte legacy read. Both opens use
  mode 3; anonymous PipeMan does not distinguish readers from writers.
- Closing a child's image preserves the parent's image.
- A child reads and closes an inherited regular file. The parent's next
  read sees the next bytes, proving both a surviving image and a shared
  file position.
- Every child is reaped with its exact PID and exit status. A subsequent
  wait must report no children. Repeated cycles must reuse local path slots
  3 and 4, catching per-process path leaks.

There are eight reader/writer cycles plus pipe-close and regular-file
children: 18 child runs, 170 checks, and one completion marker. Many checks repeat to
exercise cleanup; they are not 170 distinct kernel features. The fixture
file is created only on the runner's private disk and removed after use.
This is bounded lifecycle coverage, not global memory exhaustion or a
measurement of scheduler fairness.

## Synchronization and limits

Separate data/control pipes carry phase handshakes. While data or EOF is
withheld, the parent polls F$GPrDsc across scheduling yields and requires two
consecutive live kernel-context observations. It then releases the condition
and verifies the payload or completion token. These observations support the
phase checks: NitrOS-9 does not time-slice processes in system state, so a
live child observed there by the running parent has yielded by sleeping in
the kernel. The observations do not measure precise wakeup latency.

The descriptor buffer is 512 bytes and P$State is offset 0x0c for Level 2.
This test does not apply that layout to Level 1. Named/larger-buffer PipeMan
variants, 6309 configurations, signals interrupting blocked I/O, and physical
hardware are not covered by the local runs.

The children use explicit `exit(status)`, exercising the library/OS exit
service rather than compiler startup's treatment of a return from main.
The local C3 startup currently substitutes exit(0) after main; this test
records that limitation and does not fix or validate implicit main returns.

## Running and failure controls

`make test-ci` includes the test. For a focused run after rebuilding and
installing pipetest in a bootable image:

```sh
TESTS=pipetest DISK_SRC=/absolute/path/test.dsk ROMPATH=/absolute/path/roms \
  bash recipes/coco3/citest.sh
```

The runner requires the final `pipetest [PASS] pipe process contracts complete`
marker. An early silent successful exit is `FAIL[incomplete]`. A private
negative-control child that skips waiting for EOF is rejected by the
remaining-open-image assertion. Neither fault is a production test mode.

A recorded `[FAIL]` now remains an assertion failure even if the program
stops the shell procedure before its completion sentinel. It is not retried
as a slow timeout. Runs with neither assertions nor completion retain the
normal timeout/escalation path. The emulator budget bounds blocked tests.

## Validation

Local validation used MAME 0.289 on a CoCo 3 Level 2 boot disk. The complete
CMOC suite passes 54/54 tests. The same pipetest source passes all 170 checks and emits the completion marker
with CMOC 0.1.101, native C3, and LLVM, using explicit child exit calls.
The EOF-bypass control reports `FAIL[1]`; a silent successful replacement
reports `FAIL[incomplete]`. No tests are quarantined.

CI currently builds and runs pipetest with CMOC only. The C3 and LLVM
results above are local runs, not CI coverage. A separate follow-up should
stage each compiler's module into the same Level 2 disk and run this suite
with the same completion and failure gates; C3's current CI job checks its
library and ABI probes, and LLVM needs reproducible toolchain provisioning
before that runtime matrix can be added.

Parent checks flush stdout immediately. Payload diagnostics flush stdout
before writing to stderr and flush stderr afterward. Children retain stderr
for diagnostics because their stdout carries pipe protocol messages.
Only parent checks emit `[FAIL]`; child payload diagnostics do not add a
second assertion marker for the same transfer failure. Failure counts are
assertion counts, not necessarily independent root causes.
