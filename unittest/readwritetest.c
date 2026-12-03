/* Writing after reading on an "r+" stream, with no fseek in between:
 * the first write must land at the program's position, not after the
 * buffer's read-ahead (fflush's correction). */
#include <stdio.h>
#include <unistd.h>

static int bad;

static void check(const char *what, int ok)
{
    printf("%s [%s]\n", what, ok ? "PASS" : "FAIL");
    if (!ok)
        ++bad;
}

/* the byte at position pos, or -1 */
static int byte_at(int pos)
{
    FILE *fp = fopen("rwtest.dat", "r");
    int i, c = -1;

    for (i = 0; i <= pos; ++i)
        c = getc(fp);
    fclose(fp);
    return c;
}

int main(void)
{
    FILE *fp;
    int i, n;

    fp = fopen("rwtest.dat", "w");
    for (i = 0; i < 600; ++i)
        putc('a' + i % 26, fp);
    fclose(fp);

    fp = fopen("rwtest.dat", "r+");         /* in the first buffer */
    for (i = 0; i < 3; ++i)
        getc(fp);
    putc('X', fp);
    fclose(fp);
    check("readwrite first buffer", byte_at(3) == 'X' && byte_at(4) == 'e');

    fp = fopen("rwtest.dat", "r+");         /* in a later buffer */
    for (i = 0; i < 304; ++i)
        getc(fp);
    putc('Y', fp);
    fclose(fp);
    check("readwrite later buffer", byte_at(304) == 'Y' && byte_at(305) == 't');

    fp = fopen("rwtest.dat", "r+");         /* after reading to the end */
    while (getc(fp) != EOF)
        ;
    putc('Z', fp);
    fclose(fp);
    fp = fopen("rwtest.dat", "r");
    for (n = 0; getc(fp) != EOF; ++n)
        ;
    fclose(fp);
    check("readwrite at end", n == 601 && byte_at(600) == 'Z');

    check("readwrite untouched bytes", byte_at(0) == 'a' && byte_at(302) == 'q'
          && byte_at(599) == 'b');
    unlink("rwtest.dat");
    return bad ? 1 : 0;
}
