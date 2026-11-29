/*
 * wintest.c -- deterministic CGFX drawing, palette and window-selection test.
 *
 * UP toggles the active window's palette; DOWN restores its base palette.
 * LEFT/RIGHT select window A/B. SPACE disables key sensing and closes both.
 * The standalone maze demo lives in nitros9-apps/maze.
 */
#include <cgfx.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>

static path_id windows[2];
static int opened;
static int sensing[2];
static int theme[2];

static int cleanup(void)
{
    int error = 0;
    int i, result;
    result = Flush();
    if (result) error = result;
    for (i = opened - 1; i >= 0; --i) {
        if (sensing[i]) {
            result = _os_ss_keysense(windows[i], 0);
            if (!error && result) error = result;
        }
        result = _os_close(windows[i]);
        if (!error && result) error = result;
    }
    opened = 0;
    return error;
}

static void check(int error)
{
    if (error) {
        cleanup();
        exit(error);
    }
}

static void text(path_id path, int row, const char *message)
{
    int length = strlen(message);
    check(_cgfx_curxy(path, 1, row));
    if (cwrite(path, message, length) != length) check(errno ? errno : 1);
}

static void colors(int index, int alternate)
{
    path_id path = windows[index];
    check(_cgfx_palette(path, 0, 0));
    check(_cgfx_palette(path, 1, alternate ? 9 : 36));
    check(_cgfx_palette(path, 2, alternate ? 54 : 18));
    check(_cgfx_palette(path, 3, 63));
    theme[index] = alternate;
    check(Flush());
}

static void draw(int index)
{
    path_id path = windows[index];
    check(_cgfx_dwset(path, 7, 0, 0, 80, 25, 3, 0, 0));
    check(_cgfx_select(path));
    colors(index, index);
    check(_cgfx_curoff(path));
    check(_cgfx_clear(path));
    check(_cgfx_scalesw(path, 1));
    check(_cgfx_font(path, GRP_FONT, FNT_S8X8));
    text(path, 0, index ? "WINTEST B: independent window" : "WINTEST A: drawing primitives");
    text(path, 1, "UP palette / DOWN reset / LEFT A / RIGHT B / SPACE quit");

    check(_cgfx_setdptr(path, 16, 24));
    check(_cgfx_box(path, 624, 152));
    check(_cgfx_fcolor(path, 1));
    check(_cgfx_setdptr(path, 32, 40));
    if (index) {
        check(_cgfx_box(path, 160, 128));
    } else {
        check(_cgfx_line(path, 160, 128));
        check(_cgfx_setdptr(path, 32, 128));
        check(_cgfx_line(path, 160, 40));
    }
    check(_cgfx_fcolor(path, 2));
    check(_cgfx_setdptr(path, 200, 48));
    if (index) check(_cgfx_bar(path, 288, 80));
    else check(_cgfx_bar(path, 288, 128));
    check(_cgfx_fcolor(path, 3));
    check(_cgfx_setdptr(path, 384, 88));
    check(_cgfx_circle(path, 40));
    check(_cgfx_fcolor(path, 1));
    check(_cgfx_ffill(path));
    check(_cgfx_fcolor(path, 3));
    check(_cgfx_setdptr(path, 520, 48));
    check(_cgfx_point(path, 520, 48));
    check(_cgfx_line(path, 592, 128));
    text(path, 21, "Line/box                 Bar             Circle/fill          Point/line");
    check(Flush());
}

int main(void)
{
    int active = 0;
    int previous = 0;
    int keys, pressed, i, ticks;
    for (i = 0; i < 2; ++i) {
        check(_os_open("/w", FAM_READ | FAM_WRITE, &windows[i]));
        ++opened;
        draw(i);
        check(_os_ss_keysense(windows[i], 1));
        sensing[i] = 1;
    }
    check(_cgfx_select(windows[active]));
    check(Flush());
    for (;;) {
        check(_os_gs_keysense(windows[active], &keys));
        pressed = keys & ~previous;
        previous = keys;
        if (pressed & _SS_KEYSENSE_SPACE) break;
        if (pressed & _SS_KEYSENSE_UP) colors(active, !theme[active]);
        if (pressed & _SS_KEYSENSE_DOWN) colors(active, active);
        if (pressed & (_SS_KEYSENSE_LEFT | _SS_KEYSENSE_RIGHT)) {
            active = (pressed & _SS_KEYSENSE_RIGHT) ? 1 : 0;
            check(_cgfx_select(windows[active]));
            check(Flush());
        }
        ticks = 1;
        check(_os9_sleep(&ticks));
    }
    return cleanup();
}
