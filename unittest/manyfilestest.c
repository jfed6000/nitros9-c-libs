/* Several streams open at once: each must get a buffer, whatever its
 * path number. setbase tested the path number instead of the buffer
 * flags, so streams on paths 4-7 and 12-15 got none: _base stayed 0 and
 * every byte went through address 0. */
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define NFILES 3

static int bad;

static void check(const char *what, int ok)
{
    printf("%s [%s]\n", what, ok ? "PASS" : "FAIL");
    if (!ok)
        ++bad;
}

static const char *names[NFILES] = { "mf0.dat", "mf1.dat", "mf2.dat" };

int main(void)
{
    FILE *fp[NFILES];
    char line[40], want[40];
    int i, j, ok;

    for (i = 0; i < NFILES; ++i)
        fp[i] = fopen(names[i], "w");
    for (j = 0; j < 20; ++j)                /* interleaved writes */
        for (i = 0; i < NFILES; ++i)
            fprintf(fp[i], "file %d line %d\r", i, j);
    ok = 1;
    for (i = 0; i < NFILES; ++i) {
        if (fp[i]->_base == NULL || fp[i]->_bufsiz == 0)
            ok = 0;
        fclose(fp[i]);
    }
    check("manyfiles every stream has a buffer", ok);

    for (i = 0; i < NFILES; ++i)
        fp[i] = fopen(names[i], "r");
    ok = 1;
    for (j = 0; j < 20; ++j)                /* interleaved reads */
        for (i = 0; i < NFILES; ++i) {
            sprintf(want, "file %d line %d\r", i, j);
            if (!fgets(line, sizeof line, fp[i]) || strcmp(line, want) != 0)
                ok = 0;
        }
    for (i = 0; i < NFILES; ++i) {
        if (getc(fp[i]) != EOF)
            ok = 0;
        fclose(fp[i]);
        unlink(names[i]);
    }
    check("manyfiles contents read back", ok);
    return bad ? 1 : 0;
}
