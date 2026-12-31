/* Host test of nbt_picture_colours.h: the file decoder.picture, the library's functions and what the window gets.
 * SPDX-License-Identifier: GPL-3.0-only
 *
 *   gcc -std=gnu99 -Wall -Wextra -Isrc/android_auto/decoder src/android_auto/decoder/test_picture_colours_host.c \
 *       -o test_picture_colours && ./test_picture_colours
 */
#include "nbt_picture_colours.h"

static int g_bad, g_n;
static void check(const char* what, int ok)
{
    ++g_n;
    if (!ok) {
        ++g_bad;
        printf("FAIL %s\n", what);
    }
}

static int g_calls;
static long g_got[COLOURS];
static unsigned long g_window;
static void* g_wal;
static void got(int i, void* wal, unsigned long window, long v)
{
    ++g_calls;
    g_got[i] = v;
    g_wal = wal;
    g_window = window;
}
static void set_contrast(void* w, unsigned long id, long v) { got(0, w, id, v); }
static void set_saturation(void* w, unsigned long id, long v) { got(1, w, id, v); }
static void set_value(void* w, unsigned long id, long v) { got(2, w, id, v); }

static const char* g_value = "_ZN3wal15WalHmiInterface8setValueEm";
static const char* g_types;   /* the types this "library" has, one per function, '-' none */
static void* find(void* lib, const char* name)
{
    const char* const base[COLOURS] = {"_ZN3wal15WalHmiInterface11setContrastEm",
                                              "_ZN3wal15WalHmiInterface13setSaturationEm",
                                              g_value};
    static const wal_colour_fn fn[COLOURS] = {set_contrast, set_saturation, set_value};
    (void)lib;
    for (int i = 0; i < COLOURS; ++i) {
        const size_t n = strlen(base[i]);
        if (!strncmp(name, base[i], n) && name[n] == g_types[i] && !name[n + 1]) {
            void* p;
            memcpy(&p, &fn[i], sizeof(p));
            return p;
        }
    }
    return 0;
}

static const char* const FILE_NAME = "test_picture_colours.tmp";
static void put(const char* text)
{
    remove(FILE_NAME);
    if (!text)
        return;
    FILE* const f = fopen(FILE_NAME, "w");
    fputs(text, f);
    fclose(f);
}
static int run(const char* text)   /* one window_set with this file: 1 when it changed something */
{
    long want[COLOURS];
    put(text);
    g_calls = 0;
    colours_read(FILE_NAME, want);
    return colours_apply(&g_calls, 1024, want);
}
static int is(long a, long b, long c) { return g_got[0] == a && g_got[1] == b && g_got[2] == c; }

/* the names one car has (NBT_O16255A, discussion 389), and no others */
static void* find_o16255a(void* lib, const char* name)
{
    static const char* const has[COLOURS] = {"_ZN3wal15WalHmiInterface11setContrastEma",
                                             "_ZN3wal15WalHmiInterface18setColorSaturationEma",
                                             "_ZN3wal15WalHmiInterface13setColorValueEma"};
    static const wal_colour_fn fn[COLOURS] = {set_contrast, set_saturation, set_value};
    (void)lib;
    for (int i = 0; i < COLOURS; ++i)
        if (!strcmp(name, has[i])) {
            void* p;
            memcpy(&p, &fn[i], sizeof(p));
            return p;
        }
    return 0;
}

int main(void)
{
    colours_find(0, find_o16255a);
    check("NBT_O16255A: all three", g_colours.set[0] == set_contrast && g_colours.set[1] == set_saturation &&
                                        g_colours.set[2] == set_value);
    check("NBT_O16255A: signed bytes", !strncmp(g_colours.type, "aaa", COLOURS));
    check("NBT_O16255A: saturation reaches the window", run("15 40 -20\n") && g_calls == 3 && is(15, 40, -20));
    run(0);

    g_types = "lll";
    colours_find(0, find);
    check("all three found", g_colours.set[0] == set_contrast && g_colours.set[1] == set_saturation &&
                                 g_colours.set[2] == set_value);

    check("no file: nothing changed", !run(0));
    check("no file: nothing called", g_calls == 0);
    check("an empty file: nothing called", !run("") && g_calls == 0);
    check("no number: nothing called", !run("strong\n") && g_calls == 0);
    check("zeros: nothing called", !run("0 0 0\n") && g_calls == 0);

    check("three numbers", run("20 15 -5\n") && g_calls == 3 && is(20, 15, -5));
    check("our window", g_window == 1024 && g_wal == &g_calls);
    check("the same again: sent, not a change", !run("20 15 -5\n") && g_calls == 3);
    check("one number: the others back to neutral", run("30") && is(30, 0, 0) && g_calls == 3);
    check("the others are neutral once only", !run("30") && g_calls == 1);
    check("the file gone: neutral", run(0) && g_got[0] == 0 && g_calls == 1);
    check("and quiet after it", !run(0) && g_calls == 0);

    check("too much", run("5000 -5000 101") && is(100, -100, 100));
    run(0);
    check("Windows line end, tabs", run("10\t20\t30\r\n") && is(10, 20, 30));
    run(0);

    g_types = "mst";   /* a library whose contrast and brightness take no negative numbers */
    colours_find(0, find);
    check("other types found", g_colours.type[0] == 'm' && g_colours.type[1] == 's' && g_colours.type[2] == 't');
    g_got[0] = g_got[1] = g_got[2] = 0;
    check("no negative number to an unsigned one", run("-20 -20 -20") && is(0, -20, 0) && g_calls == 1);
    run(0);

    g_types = "-l-";
    colours_find(0, find);
    g_got[0] = g_got[1] = g_got[2] = 0;
    check("a missing function is left out", run("20 20 20") && is(0, 20, 0) && g_calls == 1);
    run(0);

    g_types = "lll";
    g_value = "_ZN3wal15WalHmiInterface13setColorValueEm";
    colours_find(0, find);
    check("brightness by its other name", g_colours.set[2] == set_value && run("1 2 3") && is(1, 2, 3));
    run(0);

    g_types = "---";
    colours_find(0, find);
    check("none there: nothing", !run("20 20 20") && g_calls == 0);

    put(0);
    printf("%s: %d checks, %d failed\n", g_bad ? "FAILED" : "OK", g_n, g_bad);
    return g_bad != 0;
}
