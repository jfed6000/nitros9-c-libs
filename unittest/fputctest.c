/* fputc and fgetc are functions (C89 7.9.7), not only putc and getc:
 * called directly, through pointers, and matching putc/getc's results. */
#include <stdio.h>
#include <unistd.h>

static int bad;

static void check(const char *what, int ok)
{
    printf("%s [%s]\n", what, ok ? "PASS" : "FAIL");
    if (!ok)
        ++bad;
}

int main(void)
{
    int (*put)(int, FILE *) = fputc;
    int (*get)(FILE *) = fgetc;
    FILE *fp;
    int a, b, c, d;

    fp = fopen("fputc.dat", "w");
    check("fputc returns its character", fputc('A', fp) == 'A');
    check("fputc through a pointer", put('B', fp) == 'B');
    putc('C', fp);
    fclose(fp);

    fp = fopen("fputc.dat", "r");
    a = fgetc(fp);
    b = get(fp);
    c = getc(fp);
    d = fgetc(fp);
    fclose(fp);
    check("fgetc reads what fputc wrote", a == 'A');
    check("fgetc through a pointer", b == 'B');
    check("getc and fgetc share a stream", c == 'C');
    check("fgetc returns EOF at the end", d == EOF);
    unlink("fputc.dat");
    return bad;
}
