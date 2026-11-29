# Direct OS-call error contract

All direct `_os_*` calls and `_os9_sleep()` return zero on success or an
OS-9 error code on failure. They leave `errno` unchanged in both cases.
The lower-level `n9_*` entries use the same rule. Kernel-call ABI version 2
marks this error contract; the target argument layouts are unchanged. A successful chain/exit
transfers control instead of returning.

Legacy and Unix functions own error translation. For example, `wait()`
returns a child PID or -1 and sets errno on failure; `_os_wait()` returns
an error code and writes PID/status through pointers. LLVM's picolibc
adapters translate OS-9 codes to POSIX errno values. Never recover a direct
call's error from a stale errno value:

```c
error_code error = _os_open(name, mode, &path);
if (error != 0) {
    /* Handle error directly, or translate it at the legacy boundary. */
}
```

## Platform compatibility

The reference is *Ultra C Library Reference*, version 2.4.1, revision H,
November 2001, supplied for this audit. The shared convention is explicit
error returns without global error storage. This is not a claim that the
6809 has the 68K ABI or all of its services.

The 6809 interfaces retain their native argument widths and kernel packets:

| Area | 6809 behavior retained |
| --- | --- |
| Read/write and status counts | 16-bit kernel counts; no 32-bit transfer emulation or silent narrowing adapter |
| Identity, paths and signals | Native 6809 identifiers and supported fields |
| Fork/chain | Native type/language and data-page arguments; no invented 68K path-count, orphan, or scheduling facilities |
| Time | Native six-byte calendar packet and native sleep tick count |
| Generic syscall | 6809 register block and 6809 service numbers |
| Module calls | Native module headers and link/load interfaces |
| GetStat/SetStat | Native device-specific selectors and parameter blocks, including the existing EOF-state output |
| File creation | Raw create reports an existing-file error; legacy create/creat retain their overwrite policy |
| `_os_wait` | Separate PID/status outputs and direct error return; exit status remains one 6809 byte |

These differences are intentional target adaptations. Existing 6809 source
is not forced through an incompatible 68K parameter layout. Functions named
`_os_getpid`, `_os_getuid`, `_os_modlink`, and related 6809 conveniences are
extensions, not claims of identical Ultra C spelling or prototypes.

## Verification

`oscontracttest` seeds errno with a sentinel, exercises success and failure
paths, and checks that the direct binding did not change it. Invalid-path
cases also require the exact bad-path error. Its current 52 calls cover 42
of the 43 public direct entries declared in `include/os.h`; `_os_chain` is
excluded from the in-process errno probe because it does not return. The
shared kernel probe separately exercises successful chain behavior.

The test also checks that legacy open/close report errors through errno.
A final completion marker is required by the CI runner so an empty output
or an early exit cannot pass. `forktest` independently covers direct and
legacy wait behavior and failed-fork errno preservation.

The same source can be built with CMOC, C3, and LLVM. LLVM validation must
use the updated POSIX adapters: compiler-rt and picolibc must consume the
returned native code instead of assuming the direct call set errno.

The contract tests also exposed shared GetStat frame offsets that addressed
the wrong byte under register-argument ABIs. Shared helpers now derive the
path-byte offset from their public entry's selected frame. The descriptor
getter now dereferences its requested-count pointer before entering OS-9.

Local validation: all 53 CoCo 3 Level 2 unit tests pass with CMOC 0.1.101
and MAME 0.289. The 52-call probe also passes with native C3 and LLVM,
including legacy read/write/close failure translation through updated POSIX
adapters. Linking the probe against the old errno-writing helper produces
33 failed assertions and a rejected run. Physical hardware was not tested.
