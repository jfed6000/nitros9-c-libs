/* Direct OS bindings return error codes; only legacy interfaces set errno. */
#include <os.h>
#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#ifndef EBADF
#define EBADF E$BPNum
#endif

static int failed;
static int checks;
static void result(const char *name, int rc, int expect_error)
{
    ++checks;
    if ((expect_error == -1 ? rc == 0 : rc != expect_error) || errno != 0x1234) {
        printf("oscontracttest [FAIL] %s rc=%d errno=%d\n", name, rc, errno);
        failed = 1;
    }
}
#define GOOD(name, call) do { errno = 0x1234; result(name, (call), 0); } while (0)
#define BADPATH(name, call) do { errno = 0x1234; result(name, (call), E$BPNum); } while (0)
#define BAD(name, call) do { errno = 0x1234; result(name, (call), -1); } while (0)
int main(void)
{
    int count, value, width, height, pid, uid;
    long pos;
    char buffer[256];
    path_id path = -1;
    void *module = (void *)0x5678;
    registers_6809 regs;
    _os_time now;
    char params[1];
    params[0] = '\r';

    BAD("_os_open", _os_open("zznoexist", 1, &path));
    BAD("_os_create", _os_create("/zznodevice/file", 2, &path, 3));
    BADPATH("_os_close", _os_close(255));
    count = 1; BADPATH("_os_read", _os_read(255, buffer, &count));
    count = 1; BADPATH("_os_readln", _os_readln(255, buffer, &count));
    count = 1; BADPATH("_os_write", _os_write(255, buffer, &count));
    count = 1; BADPATH("_os_writeln", _os_writeln(255, buffer, &count));
    BAD("_os_delete", _os_delete("zznoexist", 0));
    BAD("_os_makdir", _os_makdir("/zznodevice/dir", 3));
    BADPATH("_os_seek", _os_seek(255, 0));
    BAD("_os_ss_attr", _os_ss_attr("zznoexist", 3));
    BADPATH("_os_getstat", _os_getstat(SS_Size, 255, &pos, 0));
    BADPATH("_os_setstat", _os_setstat(SS_Size, 255, 0, 0, 0));
    BADPATH("_os_gs_size", _os_gs_size(255, &pos));
    BADPATH("_os_gs_pos", _os_gs_pos(255, &pos));
    BADPATH("_os_gs_ready", _os_gs_ready(255, &value));
    BADPATH("_os_gs_eof", _os_gs_eof(255, &value));
    BADPATH("_os_gs_popt", _os_gs_popt(255, buffer));
    BADPATH("_os_gs_devnm", _os_gs_devnm(255, buffer));
    count = sizeof(buffer); BADPATH("_os_gs_fd", _os_gs_fd(255, buffer, &count));
    BADPATH("_os_gs_scsiz", _os_gs_scsiz(255, &width, &height));
    BADPATH("_os_ss_popt", _os_ss_popt(255, buffer));
    BADPATH("_os_ss_pfd", _os_ss_pfd(255, buffer));
    BADPATH("_os_ss_sendsig", _os_ss_sendsig(255, 1));
    BADPATH("_os_ss_ticks", _os_ss_ticks(255, buffer));
    BADPATH("_os_ss_reset", _os_ss_reset(255));
    BADPATH("_os_ss_relea", _os_ss_relea(255));
    BAD("_os_send", _os_send(255, 1));
    BAD("_os_setpr", _os_setpr(255, 128));
    BAD("_os_fork", _os_fork("zznoexist", 1, params, Objct, Prgrm, 0, &pid));
    BAD("_os_modlink", _os_modlink("zznoexist", Objct, Prgrm, &module));
    BAD("_os_modload", _os_modload("zznoexist", Objct, Prgrm, &module));
    BAD("_os_wait", _os_wait(&pid, &value));
    memset(&regs, 0, sizeof(regs)); regs.a = 255;
    BADPATH("_os_syscall", _os_syscall(I$Close, &regs));

    GOOD("_os_getpid", _os_getpid(&pid));
    GOOD("_os_getuid", _os_getuid(&uid));
    GOOD("_os_asetuid", _os_asetuid(uid));
    GOOD("_os_setuid", _os_setuid(uid));
    GOOD("_os_getime", _os_getime(&now));
    GOOD("_os_setime", _os_setime(&now));
    value = 1; GOOD("_os9_sleep", _os9_sleep(&value));
    GOOD("_os_modlink", _os_modlink("shell", Objct, Prgrm, &module));
    GOOD("_os_modunlink", _os_modunlink(module));
    GOOD("_os_open", _os_open("startup", 1, &path));
    GOOD("_os_gs_size", _os_gs_size(path, &pos));
    GOOD("_os_gs_pos", _os_gs_pos(path, &pos));
    GOOD("_os_gs_popt", _os_gs_popt(path, buffer));
    GOOD("_os_ss_popt", _os_ss_popt(path, buffer));
    count = sizeof(buffer); GOOD("_os_gs_fd", _os_gs_fd(path, buffer, &count));
    GOOD("_os_gs_scsiz", _os_gs_scsiz(0, &width, &height));
    count = 1; GOOD("_os_read", _os_read(path, buffer, &count));
    GOOD("_os_close", _os_close(path));

    errno = 0;
    if (open("zznoexist", 1) != -1 || errno != E$PNNF) {
        puts("oscontracttest [FAIL] legacy open errno"); failed = 1;
    }
    errno = 0;
    if (close(255) != -1 || errno != EBADF) {
        puts("oscontracttest [FAIL] legacy close errno"); failed = 1;
    }
    errno = 0;
    if (read(255, buffer, 1) != -1 || errno != EBADF) {
        puts("oscontracttest [FAIL] legacy read errno"); failed = 1;
    }
    errno = 0;
    if (write(255, buffer, 1) != -1 || errno != EBADF) {
        puts("oscontracttest [FAIL] legacy write errno"); failed = 1;
    }
    if (!failed) printf("oscontracttest [PASS] %d direct errno checks complete\n", checks);
    return failed;
}
