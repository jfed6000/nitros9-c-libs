#include <stdio.h>
#include <stdlib.h>
#include <sys/types.h>
#include <string.h>
#include <os.h>
#include <errno.h>
#include <unistd.h>

static int failed;

void test_modlink_modunlink()
{
    const char *module = "mdir";
    void *modaddr;
    int type = Prgrm;
    int lang = Objct;

    error_code result = _os_modlink(module, lang, type, &modaddr);
	if (result == 0)
	{
	    printf("%s [PASS] _os_modlink(\"%s\", %d, %d, [%X]) = %d\n", "forktest", module, lang, type, modaddr, result);
        result = _os_modunlink(modaddr);
        if (result == 0)
        {
            printf("%s [PASS] _os_modunlink($%X) = %d\n", "forktest", modaddr, result);
        }
        else
        {
            printf("%s [FAIL] _os_modunlink($%X) = %d\n", "forktest", modaddr, result);
            failed = 1;
        }
    }
    else
    {
	    printf("%s [FAIL] _os_modlink(\"%s\", %d, %d, [%X]) = %d\n", "forktest", module, lang, type, modaddr, result);
        failed = 1;
    }

    modaddr = (void *) 0x1234;
    result = _os_modlink("no_such_module", lang, type, &modaddr);
    if (result != 0 && modaddr == (void *) 0x1234)
        printf("%s [PASS] _os_modlink(nonexistent) = %d\n", "forktest", result);
    else {
        printf("%s [FAIL] _os_modlink(nonexistent) = %d addr=$%X\n", "forktest", result, modaddr);
        failed = 1;
    }
}

static void check(const char *name, int actual, int expected)
{
    if (actual != expected) {
        printf("forktest [FAIL] %s actual=%d expected=%d\n", name, actual, expected);
        failed = 1;
    } else
        printf("forktest [PASS] %s\n", name);
}

static void no_children(void)
{
    int status = 0x5a5a;
    int result;
    process_id child_id = 0x6b6b;
    errno = 0x1234;
    result = _os_wait(&child_id, &status);
    check("wait without children", result, E$NoChld);
    check("direct wait preserves errno", errno, 0x1234);
    check("wait error preserves PID", child_id, 0x6b6b);
    check("wait error preserves status", status, 0x5a5a);
}

static int spawn(int code, int parent)
{
    char params[80];
    int pid = -1;
    int err;
    /* CR ends the OS-9 parameter area; the length is bytes, not pages. */
    sprintf(params, "child Token-09_aZ %d %d\r", code, parent);
    err = _os_fork("forktest", strlen(params), params, Objct, Prgrm, 0, &pid);
    check("fork controlled child", err, 0);
    if (err != 0)
        return -1;
    if (pid <= 0 || pid > 255 || pid == parent) {
        printf("forktest [FAIL] invalid child pid=%d parent=%d\n", pid, parent);
        failed = 1;
    }
    /* F$Fork must have copied the parameter area before returning. */
    memset(params, 'X', sizeof(params));
    return pid;
}

static void reap(int pid, int expected)
{
    int status = 0x5a5a;
    int waited = -1;
    errno = 0x1234;
    check("direct wait success", _os_wait(&waited, &status), 0);
    check("successful direct wait preserves errno", errno, 0x1234);
    check("wait returns forked PID", waited, pid);
    check("child parameters and exit byte", status, expected);
}

static int child(int argc, char **argv)
{
    int pid = -1;
    if (argc != 5 || strcmp(argv[2], "Token-09_aZ") != 0) {
        printf("forktest [FAIL] child parameter copy/argument count\n");
        return 99;
    }
    if (_os_getpid(&pid) != 0 || pid <= 0 || pid == atoi(argv[4])) {
        printf("forktest [FAIL] child process identity\n");
        return 99;
    }
    return atoi(argv[3]);
}

int main(int argc, char **argv)
{
    int parent = -1;
    int i, pid, first, second, waited, status, count;
    static int codes[] = {0, 37, 128, 200, 255};
    static char params[] = "\r";
    int err;

    if (argc > 1)
        exit(child(argc, argv));
    test_modlink_modunlink();
    check("parent identity", _os_getpid(&parent), 0);
    no_children();

    pid = 0x5a5a;
    errno = 0;
    err = _os_fork("zzmissingchild", 1, params, Objct, Prgrm, 0, &pid);
    check("missing executable", err, E$PNNF);
    check("fork preserves errno", errno, 0);
    check("fork error preserves PID", pid, 0x5a5a);
    no_children();

    for (i = 0; i < 15; ++i) {
        pid = spawn(codes[i % 5], parent);
        if (pid < 0) break;
        reap(pid, codes[i % 5]);
        no_children();
    }

    pid = spawn(37, parent);
    if (pid >= 0) {
        waited = -1;
        check("wait with NULL status", _os_wait(&waited, NULL), 0);
        check("NULL-status wait PID", waited, pid);
    }
    no_children();
    pid = spawn(200, parent);
    if (pid >= 0) {
        status = -1;
        check("wait with NULL PID", _os_wait(NULL, &status), 0);
        check("NULL-PID wait status", status, 200);
    }
    pid = spawn(0, parent);
    if (pid >= 0)
        check("wait with both outputs NULL", _os_wait(NULL, NULL), 0);
    no_children();
    pid = spawn(37, parent);
    if (pid >= 0) {
        status = -1;
        errno = 0x1234;
        check("legacy wait PID", wait(&status), pid);
        check("legacy wait status", status, 37);
        check("legacy success preserves errno", errno, 0x1234);
    }
    status = 0x5a5a;
    errno = 0;
    check("legacy wait error", wait(&status), -1);
    check("legacy wait sets errno", errno, E$NoChld);
    check("legacy wait preserves failed status", status, 0x5a5a);

    /* Completion order is deliberately unspecified. Match each status to
       its returned PID, and require each child to be reaped exactly once. */
    first = spawn(37, parent);
    second = spawn(200, parent);
    if (first >= 0 && second >= 0)
        check("simultaneous children have distinct PIDs", first != second, 1);
    count = (first >= 0) + (second >= 0);
    for (i = 0; i < count; ++i) {
        status = 0x5a5a;
        waited = -1;
        check("concurrent direct wait", _os_wait(&waited, &status), 0);
        if (waited == first) { check("first child status", status, 37); first = -1; }
        else if (waited == second) { check("second child status", status, 200); second = -1; }
        else { printf("forktest [FAIL] unexpected/repeated PID=%d\n", waited); failed = 1; }
    }
    no_children();
    if (!failed) printf("forktest [PASS] process contracts complete\n");
    exit(failed);
    return failed;
}
