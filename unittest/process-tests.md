# OS-9 process contract tests

`forktest` executes itself in a controlled child mode. It checks the real
NitrOS-9 F$Fork/F$Wait services through the C wrappers rather than relying on
a utility's incidental behavior. No additional child executable is needed.

The parent checks:

- Fifteen sequential fork/wait cycles, covering exit bytes 0, 37, 128, 200,
  and 255 three times each; each wait must report the PID from its fork.
- Copied parameters, including mixed-case text, punctuation, numeric values,
  argument count, and parent identity. The parent's parameter buffer is
  overwritten after fork returns. The child validates its own distinct PID.
- Two outstanding children with distinct PIDs and different exit codes;
  either completion order is accepted, with each status matched to its PID.
- Successful direct waits with either or both output pointers NULL.
- Legacy `wait()` PID/status results and -1/errno failure conversion.
- No remaining children after reaping, including repeated waits: return `E_NOCHLD`,
  unchanged errno, and no modification of either output sentinel.
- A missing executable: `E_PNNF`, unchanged errno, preserved PID sentinel,
  and no child left behind by the failed fork.

The existing module link/unlink checks remain. The test reserves 2 KiB for
its stack. This is a bounded lifecycle regression, not a process-table
exhaustion, scheduling fairness, or memory-leak measurement.

The low-level binding follows Microware Ultra C for OS-9/68K:

```c
error_code _os_wait(process_id *child_id, status_code *status);
```

It returns zero on success or an OS-9 error code on failure. It does not change
errno, and failed calls leave both outputs untouched. `wait(int *status)`
remains the legacy interface: it returns the child PID, or -1 with errno set.
Both interfaces use the same kernel service. The target uses native int-sized
process_id and status_code aliases; this is source API compatibility, not a
68K binary ABI or wider kernel exit-status support.

The signature replaces the former one-argument `_os_wait`. Existing source
must use `_os_wait(&pid, &status)` and check its return code, or call `wait()`
for the former PID/-1/errno behavior. Rebuild callers when upgrading.

Reference: Microware Ultra C Library Reference, pp. 854–855:
https://manualzilla.com/doc/5746197/ultra-c-library-reference

## Running

The standard `make test-ci` disk already includes and runs `forktest`. To run
only this test against a freshly built disk containing the current executable:

```sh
TESTS=forktest DISK_SRC=/absolute/path/test.dsk ROMPATH=/absolute/path/roms \
  bash recipes/coco3/citest.sh
```

The CI runner requires `forktest [PASS] process contracts complete` as well as
its normal failure checks. Missing or truncated output cannot pass this test.

Local validation uses CMOC 0.1.101 and MAME 0.289 on a CoCo 3 Level 2 boot disk.
The final test emits 185 passing checks. Negative controls force all child
exit codes to 99 (assertions fail and the runner rejects the run), and replace
the program with a silent successful exit (runner reports `FAIL[incomplete]`).
These controls are private build artifacts, not production test modes.
Physical hardware and other OS-9 levels have not been tested locally.

An identical standalone wait-contract probe also passed under MAME with
CMOC, C3 and LLVM. It checked direct success/error results, PID/status
writeback, unchanged errno, exit byte 200, and legacy wait conversion.

See [pipe and inherited-path contracts](pipe-tests.md) for blocking I/O, EOF,
path-image ownership, and shared file-position coverage.

See [file and directory contracts](file-tests.md) for RBF access modes,
permission changes, seek/EOF, directory changes, and error/output coverage.

`oscontracttest` also checks issue #53's native argument contracts: NULL
sleep/register pointers, invalid transfer pointers/counts, NULL zero-count
I/O (including line I/O), optional EOF output before/at EOF, unchanged process
bytes zero/one, unchanged rejected buffers/counts, and a 32-byte device-name
buffer bracketed by canaries. Every direct result check preserves an errno
sentinel. The same source runs in CMOC unit CI and C3/LLVM contract CI.
