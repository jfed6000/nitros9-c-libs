/* A buffered stream on an SCF device (a terminal) is written out at the
 * end of each line. OS-9's line end is CR ($0D), which is '\n' for
 * compilers in Microware's tradition; CMOC's '\n' is LF ($0A). putc
 * must flush at either, and an RBF file must stay fully buffered. */
#include <stdio.h>
#include <unistd.h>

static int bad;

static void check(const char *what, int ok)
{
    printf("%s [%s]\n", what, ok ? "PASS" : "FAIL");
    if (!ok)
        ++bad;
}

static int pending(FILE *fp)
{
    return (int) (fp->_ptr - fp->_base);
}

int main(void)
{
    FILE *fp;

    fp = fopen("/term", "w");
    check("/term opens", fp != NULL);
    if (fp == NULL)
        return bad;
    putc('a', fp);
    check("/term is an SCF stream", (fp->_flag & _SCF) != 0);
    check("a character without a line end stays buffered", pending(fp) == 1);
    putc('\r', fp);
    check("CR ($0D) flushes an SCF line", pending(fp) == 0);
    putc('b', fp);
    putc(0x0A, fp);
    check("LF ($0A) flushes an SCF line", pending(fp) == 0);
    putc('c', fp);
    putc('\n', fp);
    check("'\\n' flushes an SCF line", pending(fp) == 0);
    fprintf(fp, "line\n");
    check("fprintf ending in '\\n' flushes an SCF line", pending(fp) == 0);
    fclose(fp);

    fp = fopen("scfline.dat", "w");
    putc('x', fp);
    putc('\r', fp);
    putc(0x0A, fp);
    check("an RBF file keeps its line ends buffered", pending(fp) == 3);
    fclose(fp);
    unlink("scfline.dat");
    return bad;
}
