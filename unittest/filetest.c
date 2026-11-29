/* Native CoCo/6809 RBF contracts; run only on a disposable test disk. */
#include <os.h>
#include <errno.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef EBADF
#define EBADF E$BPNum
#endif
#ifndef ENOENT
#define ENOENT E$PNNF
#endif
#define MARK 0x1234
static int failed, checks;
static char root[16], name[32], missing[32];
static int fd = -1, other = -1, made, inside, haveattr;
static unsigned char saved[16];

static int check(const char *label, int ok)
{
    ++checks;
    printf("filetest [%s] %s\n", ok ? "PASS" : "FAIL", label);
    fflush(stdout);
    if (!ok) failed = 1;
    return ok;
}
static int result(const char *label, int rc, int expected)
{
    int e = errno;
    if (rc != expected || e != MARK)
        printf("filetest diagnostic: rc=%d expected=%d errno=%d\n", rc, expected, e);
    return check(label, rc == expected && e == MARK);
}
#define CALL(label, call, expected) (errno = MARK, result(label, (call), expected))
#define NEED(label, call) do { if (!CALL(label, call, 0)) goto done; } while (0)

/* There is no public _os_chdir; use the native register-block service. */
static int changed(const char *path)
{
    registers_6809 regs;
    memset(&regs, 0, sizeof(regs));
    regs.a = FAM_READ;
    regs.x = (int)path;
    return _os_syscall(I$ChgDir, &regs);
}
static int position(long want, long size)
{
    long pos = -1, length = -1;
    int ok;
    ok = CALL("GetStat position preserves errno", _os_gs_pos(fd, &pos), 0);
    ok = CALL("GetStat size preserves errno", _os_gs_size(fd, &length), 0) && ok;
    return check("exact file position and size", pos == want && length == size) && ok;
}
static int contracts(void)
{
    int pid, count, rc, state, out;
    char buffer[16];
    long value;
    NEED("get fixture identity", _os_getpid(&pid));
    sprintf(root, "ft%d", pid);
    sprintf(name, "%s/data", root);
    sprintf(missing, "%s/absent", root);
    NEED("create private directory", _os_makdir(root, FAP_READ | FAP_WRITE | FAP_EXEC));
    made = 1;
    CALL("duplicate directory reports existing file", _os_makdir(root, 7), E$CEF);
    out = MARK;
    CALL("missing open reports path not found", _os_open(missing, FAM_READ, &out), E$PNNF);
    check("failed open preserves descriptor output", out == MARK);
    NEED("create update file", _os_create(name, FAM_UPDATE, &fd, FAP_READ | FAP_WRITE));
    if (!check("first file path reuses slot 3", fd == 3)) goto done;
    position(0L, 0L);
    count = 6;
    NEED("write initial contents", _os_write(fd, "abcdef", &count));
    check("write reports exact count", count == 6);
    position(6L, 6L);
    out = MARK;
    CALL("raw create refuses replacement", _os_create(name, FAM_UPDATE, &out, 3), E$CEF);
    check("failed create preserves descriptor output", out == MARK);
    position(6L, 6L);
    NEED("rewind original", _os_seek(fd, 0L));
    memset(buffer, '!', sizeof(buffer)); count = sizeof(buffer);
    NEED("short read at end of file", _os_read(fd, buffer, &count));
    check("short read preserves contents and buffer tail",
        count == 6 && memcmp(buffer, "abcdef", 6) == 0 && buffer[6] == '!');
    count = 4;
    NEED("EOF read is zero-byte success", _os_read(fd, buffer, &count));
    check("EOF returns zero count", count == 0);
    state = MARK;
    NEED("EOF status query", _os_gs_eof(fd, &state));
    check("native EOF state is minus one", state == -1);
    count = 0;
    NEED("zero-byte write succeeds", _os_write(fd, "", &count));
    check("zero-byte write count remains zero", count == 0);
    position(6L, 6L);
    NEED("seek backward for overwrite", _os_seek(fd, 2L));
    count = 2;
    NEED("overwrite middle bytes", _os_write(fd, "XY", &count));
    check("overwrite count", count == 2);
    position(4L, 6L);
    NEED("rewind overwritten file", _os_seek(fd, 0L));
    count = 6;
    NEED("read after overwrite", _os_read(fd, buffer, &count));
    check("overwrite preserves surrounding bytes", count == 6 && memcmp(buffer, "abXYef", 6) == 0);
    NEED("seek beyond 16-bit position", _os_seek(fd, 0x10002L));
    position(0x10002L, 6L);
    count = 1;
    NEED("read beyond EOF succeeds without data", _os_read(fd, buffer, &count));
    check("beyond-EOF read returns zero", count == 0);
    position(0x10002L, 6L);
    NEED("return to existing bytes", _os_seek(fd, 0L));
    state = MARK;
    NEED("non-EOF status query", _os_gs_eof(fd, &state));
    check("non-EOF state is zero", state == 0);
    NEED("open read-only path", _os_open(name, FAM_READ, &other));
    count = 2;
    CALL("read-only path rejects write", _os_write(other, "zz", &count), E$BMode);
    check("failed write preserves count", count == 2);
    NEED("close read-only path", _os_close(other)); other = -1;
    NEED("open write-only path", _os_open(name, FAM_WRITE, &other));
    count = 2; memset(buffer, '!', sizeof(buffer));
    CALL("write-only path rejects read", _os_read(other, buffer, &count), E$BMode);
    check("failed read preserves count and buffer", count == 2 && buffer[0] == '!');
    NEED("close write-only path", _os_close(other)); other = -1;
    count = 16;
    NEED("read original attribute packet", _os_gs_fd(fd, saved, &count));
    haveattr = 1;
    check("created permission bits", (saved[0] & 255) == (FAP_READ | FAP_WRITE));
    NEED("change file to read-only permissions", _os_ss_attr(name, FAP_READ));
    out = MARK;
    CALL("file permissions reject write open", _os_open(name, FAM_WRITE, &out), E$FNA);
    check("permission failure preserves descriptor output", out == MARK);
    /* Keep the already-open update path to restore attributes after denial. */
    NEED("restore permissions through existing path", _os_ss_pfd(fd, saved));
    NEED("write open succeeds after permission restore", _os_open(name, FAM_WRITE, &other));
    NEED("close restored-permission path", _os_close(other)); other = -1;
    NEED("close original file", _os_close(fd)); fd = -1;
    count = 2;
    CALL("invalid path read", _os_read(255, buffer, &count), E$BPNum);
    check("bad-path read preserves count", count == 2);
    value = 0x12345678L;
    CALL("invalid path position", _os_gs_pos(255, &value), E$BPNum);
    check("failed position query preserves output", value == 0x12345678L);
    CALL("invalid path seek", _os_seek(255, 0L), E$BPNum);
    /* Native create did not truncate; legacy creat intentionally does. */
    errno = MARK; other = creat(name, FAM_WRITE);
    if (!check("legacy creat replaces existing contents", other >= 0)) goto done;
    value = -1;
    NEED("query legacy truncation", _os_gs_size(other, &value));
    check("legacy creat truncates to zero", value == 0);
    NEED("close legacy-created file", _os_close(other)); other = -1;
    errno = 0; rc = open(missing, FAM_READ);
    check("legacy missing open sets errno", rc == -1 && errno == E$PNNF);
    if (rc >= 0) _os_close(rc);
    errno = 0; rc = read(255, buffer, 2);
    check("legacy bad-path read sets errno", rc == -1 && errno == EBADF);
    errno = 0; rc = write(255, "xx", 2);
    check("legacy bad-path write sets errno", rc == -1 && errno == EBADF);
    NEED("change into fixture directory", changed(root)); inside = 1;
    errno = 0; rc = chdir("absent");
    check("legacy failed directory change sets errno", rc == -1 && errno == ENOENT);
    NEED("failed directory change leaves current directory", _os_open("data", FAM_READ, &other));
    NEED("close relative path", _os_close(other)); other = -1;
    CALL("native failed directory change preserves errno", changed("absent"), E$PNNF);
    NEED("return to original directory", changed("..")); inside = 0;
    NEED("delete fixture file", _os_delete(name, 0));
    CALL("repeated delete reports missing file", _os_delete(name, 0), E$PNNF);
    out = MARK;
    CALL("deleted file cannot be reopened", _os_open(name, FAM_READ, &out), E$PNNF);
    check("deleted-file open preserves descriptor output", out == MARK);
    errno = 0; rc = unlink(name);
    check("legacy missing unlink sets errno", rc == -1 && errno == ENOENT);
    /* OS-9 removes a directory by clearing DIR on an empty directory first. */
    NEED("clear empty directory attribute", _os_ss_attr(root, FAP_READ | FAP_WRITE | FAP_EXEC));
    NEED("delete empty directory fixture", _os_delete(root, 0)); made = 0;
    out = MARK;
    CALL("deleted directory cannot be reopened", _os_open(root, FAM_DIR | FAM_READ, &out), E$PNNF);
    check("deleted-directory open preserves descriptor output", out == MARK);
    return !failed;
done:
    return 0;
}
int main(void)
{
    int ok = contracts();
    if (other >= 0) _os_close(other);
    if (fd >= 0) { if (haveattr) _os_ss_pfd(fd, saved); _os_close(fd); }
    if (inside) changed("..");
    if (made) {
        _os_delete(name, 0);
        _os_ss_attr(root, FAP_READ | FAP_WRITE | FAP_EXEC);
        _os_delete(root, 0);
    }
    if (ok) printf("filetest [PASS] %d file contracts complete\n", checks);
    exit(ok ? 0 : 1);
    return 1;
}
