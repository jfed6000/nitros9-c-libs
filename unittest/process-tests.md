# OS-9 process contract tests

`forktest` executes itself in a controlled child mode. It checks the real
NitrOS-9 F$Fork/F$Wait services through the C wrappers rather than relying on
a utility's incidental behavior. No additional child executable is needed.

The parent checks:

- Fifteen sequential fork/wait cycles, covering exit bytes 0, 37, 128, 200,
  and 255 three times each; each wait must return the PID from its fork.
- Copied parameters, including mixed-case text, punctuation, numeric values,
  argument count, and parent identity. The parent's parameter buffer is
  overwritten after fork returns. The child validates its own distinct PID.
- Two outstanding children with distinct PIDs and different exit codes;
  either completion order is accepted, with each status matched to its PID.
- A successful wait with a NULL status pointer.
- No remaining children after reaping, including repeated waits: return -1,
  `errno == E_NOCHLD`, and no modification of the caller's status sentinel.
- A missing executable: `E_PNNF`, matching errno, preserved PID sentinel,
  and no child left behind by the failed fork.

The existing module link/unlink checks remain. The test reserves 2 KiB for
its stack. This is a bounded lifecycle regression, not a process-table
exhaustion, scheduling fairness, or memory-leak measurement.

The no-child assertions exposed `_os_wait` returning a positive error code
instead of its documented -1. Its failure branch now uses `_os9err`, which
preserves errno and returns -1. Successful PID and status results are unchanged.
This also matches the negative-error checks in `system` and `pclose`.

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
The final test emits 116 passing checks. Negative controls force all child
exit codes to 99 (assertions fail and the runner rejects the run), and replace
the program with a silent successful exit (runner reports `FAIL[incomplete]`).
These controls are private build artifacts, not production test modes.
Physical hardware and other OS-9 levels have not been tested locally.
