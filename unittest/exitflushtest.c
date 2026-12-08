/* exit() and a return from main must flush every open stream. A child
 * (this program, "child exit" or "child return") writes lines to a file
 * without fclose and ends; the parent reads them back. Before, exit closed
 * nothing: the lines stayed in the child's buffer and the file was empty.
 * And stdout is buffered like any other stream (it was forced unbuffered,
 * one system call per byte, so that exit would lose nothing). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <os.h>

#define NLINES 10

static int bad;

static void check(const char *what, int ok)
{
    printf("exitflushtest %s [%s]\n", what, ok ? "PASS" : "FAIL");
    if (!ok) ++bad;
}

static int child(const char *how)
{
    FILE *fp = fopen("ef.dat", "w");
    int i;

    if (fp == NULL)
        return 2;
    for (i = 0; i < NLINES; ++i)
        fprintf(fp, "line %d\r", i);
    if (strcmp(how, "exit") == 0)
        exit(0);
    return 0;                           /* no fclose either way */
}

static void run(const char *how)
{
    char params[40], line[40], want[40];
    int pid = -1, waited = -1, status = -1, i, ok;
    FILE *fp;

    unlink("ef.dat");
    sprintf(params, "child %s\r", how);
    ok = _os_fork("exitflushtest", strlen(params), params, Objct, Prgrm, 0, &pid) == 0
         && _os_wait(&waited, &status) == 0 && waited == pid && status == 0;
    if (ok && (fp = fopen("ef.dat", "r")) != NULL) {
        for (i = 0; i < NLINES; ++i) {
            sprintf(want, "line %d\r", i);
            if (!fgets(line, sizeof line, fp) || strcmp(line, want) != 0)
                ok = 0;
        }
        if (getc(fp) != EOF)
            ok = 0;
        fclose(fp);
    } else
        ok = 0;
    unlink("ef.dat");
    sprintf(line, "%s keeps the child's lines", how);
    check(line, ok);
}

int main(int argc, char **argv)
{
    if (argc == 3 && strcmp(argv[1], "child") == 0)
        return child(argv[2]);

    printf("exitflushtest start\n");
    check("stdout has a buffer", stdout->_base != NULL && stdout->_bufsiz > 1
                                 && !(stdout->_flag & _UNBUF));
    fflush(stdout);                     /* before the children write theirs */
    run("exit");
    run("return");
    return bad ? 1 : 0;
}
