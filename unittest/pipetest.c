/* CoCo 3 Level 2: anonymous PipeMan, inherited standard paths, and F$Wait. */
#include <os.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BYTES 512
#define PD_STATE 0x0c /* Level 2 P$State (Level 1 uses 0x0d). */
#define SYSTEM_STATE 0x80
#define DEAD_STATE 0x01
static int failed, child_pid = -1;
static unsigned char descriptor[512];

static int check(const char *name, int yes)
{
    if (!yes) { printf("pipetest [FAIL] %s errno=%d\n", name, errno); failed = 1; }
    else printf("pipetest [PASS] %s\n", name);
    fflush(stdout);
    return yes;
}
static int pattern(int n) { return (n * 17 + 3) & 255; }
static int send_byte(int path, char c) { return write(path, &c, 1) == 1; }
static int receive(int path, char expected)
{
    char c = 0;
    return read(path, &c, 1) == 1 && c == expected;
}
static int payload(int path, int writing)
{
    unsigned char buffer[32];
    int pos, i, n;
    unsigned got;
    pos = 0;
    while (pos < BYTES) {
        int wanted = BYTES - pos;
        if (wanted > 32) wanted = 32;
        if (writing) {
            for (i = 0; i < wanted; ++i) buffer[i] = (unsigned char)pattern(pos + i);
            n = write(path, (const char *)buffer, wanted);
        } else n = read(path, (char *)buffer, wanted);
        if (n <= 0 || n > wanted) {
            fflush(stdout);
            fprintf(stderr, "pipetest diagnostic: transfer pos=%d count=%d errno=%d\n", pos, n, errno);
            fflush(stderr);
            return 0;
        }
        if (!writing)
            for (i = 0; i < n; ++i)
                {
                    got = buffer[i];
                    got &= 255;
                    if (got != pattern(pos + i)) {
                        fflush(stdout);
            fprintf(stderr, "pipetest diagnostic: byte pos=%d got=%d expected=%d\n", pos+i, got, pattern(pos+i));
                        fflush(stderr);
                        return 0;
                    }
                }
        pos += n;
    }
    return 1;
}
static int child(const char *mode)
{
    int copy;
    char extra;
    /* F$Fork inherits 0/1/2, not the parent's other open path numbers. */
    copy = dup(0);
    if (copy != 3 || close(copy) != 0) return 91;
    if (strcmp(mode, "reader") == 0) {
        if (!send_byte(1, 'R') || !payload(0, 0) || !send_byte(1, 'H')) return 92;
        if (read(0, &extra, 1) != 0 || !send_byte(1, 'E')) return 93;
        return 0;
    }
    if (strcmp(mode, "writer") == 0) {
        /* Both pipe images are read/write: fd 0 carries control replies. */
        if (!send_byte(0, 'R') || !payload(1, 1) || !send_byte(0, 'D')) return 94;
        return 0;
    }
    if (strcmp(mode, "file") == 0) {
        char bytes[3];
        if (read(0, bytes, 3) != 3 || memcmp(bytes, "abc", 3) != 0 ||
            close(0) != 0 || !send_byte(1, 'F')) return 97;
        return 38;
    }
    if (strcmp(mode, "close") == 0) {
        if (!send_byte(1, 'R') || close(0) != 0 || !send_byte(1, 'C')) return 95;
        return 37;
    }
    return 96;
}
static int spawn(int input, int output, const char *mode)
{
    int saved_in = dup(0), saved_out = dup(1);
    int err = -1, res_in, res_out;
    char params[24];
    if (saved_in < 0 || saved_out < 0) {
        if (saved_in >= 0) close(saved_in);
        if (saved_out >= 0) close(saved_out);
        return check("save standard paths", 0);
    }
    fflush(stdout);
    close(0); close(1);
    if (dup(input) == 0 && dup(output) == 1) {
        sprintf(params, "%s\r", mode);
        err = _os_fork("pipetest", strlen(params), params, Objct, Prgrm, 0, &child_pid);
    }
    close(0); close(1);
    res_in = dup(saved_in); res_out = dup(saved_out);
    close(saved_in); close(saved_out);
    return check("fork and restore parent's standard paths",
                 err == 0 && res_in == 0 && res_out == 1);
}
static int blocked(void)
{
    registers_6809 regs;
    int i, stable = 0, ticks;
    /* Level 2 only: after R/H, the child has only the specified pipe I/O.
       NitrOS-9 does not time-slice a process in system state. If the parent
       can run and observe a live child in system state, that child yielded
       by sleeping in the kernel, rather than merely executing a kernel call.
       Require this observation across two scheduling opportunities. */
    for (i = 0; i < 30; ++i) {
        ticks = 1; _os9_sleep(&ticks);
        memset(&regs, 0, sizeof(regs));
        regs.a = (char)child_pid; regs.x = (int)descriptor;
        if (_os_syscall(F$GPrDsc, &regs) != 0) return 0;
        if ((descriptor[PD_STATE] & (SYSTEM_STATE | DEAD_STATE)) == SYSTEM_STATE)
            ++stable;
        else stable = 0;
        if (stable == 2) return 1;
    }
    return 0;
}
static int reap(int expected)
{
    int pid = -1, status = -1;
    int err = _os_wait(&pid, &status);
    int ok = check("exact child PID and exit status",
                   err == 0 && pid == child_pid && (expected < 0 || status == expected));
    child_pid = -1;
    err = _os_wait(&pid, &status);
    return check("child reaped exactly once", err == E$NoChld) && ok;
}
static int pair(int *data, int *control)
{
    *data = open("/pipe", 3);
    *control = open("/pipe", 3);
    return check("fresh pipe paths reuse slots 3 and 4", *data == 3 && *control == 4);
}
static int reader_round(void)
{
    int data = -1, control = -1, keep = -1, ok = 0;
    if (!pair(&data, &control) || !spawn(data, control, "reader")) goto done;
    if (!check("reader handshake", receive(control, 'R'))) goto done;
    if (!check("empty pipe read blocks", blocked())) goto done;
    keep = dup(data);
    if (!check("duplicate pipe path", keep >= 0)) goto done;
    close(data); data = -1;
    if (!check("parent close preserves child's inherited path", payload(keep, 1))) goto done;
    if (!check("reader consumed complete payload", receive(control, 'H'))) goto done;
    if (!check("another open image prevents EOF", blocked())) goto done;
    close(keep); keep = -1;
    if (!check("last other image close wakes reader with EOF", receive(control, 'E'))) goto done;
    ok = reap(0);
done:
    if (data >= 0) close(data);
    if (keep >= 0) close(keep);
    if (control >= 0) close(control);
    return ok;
}
static int writer_round(void)
{
    int data = -1, control = -1, ok = 0;
    if (!pair(&data, &control) || !spawn(control, data, "writer")) goto done;
    if (!check("writer handshake", receive(control, 'R'))) goto done;
    if (!check("payload larger than pipe buffer blocks writer", blocked())) goto done;
    if (!check("reader drain wakes writer and preserves 512 bytes", payload(data, 0))) goto done;
    if (!check("writer completed after drain", receive(control, 'D'))) goto done;
    ok = reap(0);
done:
    if (data >= 0) close(data);
    if (control >= 0) close(control);
    return ok;
}
static int close_round(void)
{
    int data = -1, control = -1, ok = 0;
    char buffer[3];
    if (!pair(&data, &control) || !spawn(data, control, "close")) goto done;
    if (!check("child closes its inherited copy", receive(control, 'R') && receive(control, 'C'))) goto done;
    if (!check("parent copy survives child close",
               write(data, "abc", 3) == 3 && read(data, buffer, 3) == 3 && memcmp(buffer, "abc", 3) == 0)) goto done;
    ok = reap(37);
done:
    if (data >= 0) close(data);
    if (control >= 0) close(control);
    return ok;
}
static int isolated_pipes(void)
{
    int a = -1, b = -1, ok = 0;
    char ca = 0, cb = 0;
    if (!pair(&a, &b)) goto done;
    ok = check("anonymous pipe buffers are independent",
        send_byte(a, 'A') && send_byte(b, 'B') &&
        read(b, &cb, 1) == 1 && read(a, &ca, 1) == 1 && ca == 'A' && cb == 'B');
done:
    if (a >= 0) close(a);
    if (b >= 0) close(b);
    return ok;
}
static int file_round(void)
{
    int file = -1, control = -1, parent, ok = 0, created = 0;
    char name[24], buffer[3];
    if (!check("get parent identity", _os_getpid(&parent) == 0)) return 0;
    sprintf(name, "ptpipe%d", parent);
    file = create(name, 3, 3);
    if (!check("create inheritance fixture", file == 3)) goto done;
    created = 1;
    if (!check("write fixture and rewind", write(file, "abcdef", 6) == 6 && _os_seek(file, 0L) == 0)) goto done;
    control = open("/pipe", 3);
    if (!check("open file child's control pipe", control == 4) || !spawn(file, control, "file")) goto done;
    if (!check("child read and closed inherited file", receive(control, 'F'))) goto done;
    if (!check("parent retains path and shares inherited file position",
        read(file, buffer, 3) == 3 && memcmp(buffer, "def", 3) == 0)) goto done;
    ok = reap(38);
done:
    if (file >= 0) close(file);
    if (control >= 0) close(control);
    if (created) check("remove inheritance fixture", _os_delete(name, 0) == 0);
    return ok;
}
int main(int argc, char **argv)
{
    int i;
    if (argc > 1) exit(argc == 2 ? child(argv[1]) : 96);
    if (!isolated_pipes()) exit(1);
    for (i = 0; i < 8; ++i) {
        if (!reader_round() || !writer_round()) break;
    }
    if (!failed) close_round();
    if (!failed) file_round();
    if (child_pid >= 0) { _os_send(child_pid, 0); reap(-1); }
    if (!failed) puts("pipetest [PASS] pipe process contracts complete");
    exit(failed);
    return failed;
}
