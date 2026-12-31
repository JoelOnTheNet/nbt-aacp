/* nbt_picture_colours.h: contrast, saturation and brightness of the phone's picture (discussion 389).
 * SPDX-License-Identifier: GPL-3.0-only
 *
 * BMW's window server has these for every window. For BMW's own video window (1052) VideoApp sets them; ours stays on
 * the neutral values. From a car's log (2026-12-16):
 *   WalHmiInterfaceImpl::setContrast conn=73753_2, 1052:76  ->  updateColor windowId 1052, ... Contrast 1.598425
 *   WalHmiInterfaceImpl::setValue    conn=73753_2, 1052:61  ->  updateColor windowId 1052, Brigthness 0.239216
 * so contrast is 1 + n / 127, brightness n / 255, and 0 is neutral for all of them.
 *
 * The file decoder.picture: up to three whole numbers, "contrast saturation brightness", each -100 to 100, a missing one
 * is 0. Without the file nothing is called at all. */
#ifndef NBT_PICTURE_COLOURS_H
#define NBT_PICTURE_COLOURS_H
#include <stdio.h>
#include <string.h>

enum { COLOUR_CONTRAST, COLOUR_SATURATION, COLOUR_BRIGHTNESS, COLOURS };
enum { COLOUR_MOST = 100 };

typedef void (*wal_colour_fn)(void*, unsigned long, long);
static struct {
    wal_colour_fn set[COLOURS];
    char type[COLOURS];       /* the number's type in the library's symbol, 0: no such function */
    long now[COLOURS];        /* what the window has from us */
} g_colours;

/* the number's type is not known without the library, and it is part of the symbol's name. Every one of these is passed
 * as one 32 bit word here, so the call is the same */
static void colours_find(void* lib, void* (*sym)(void*, const char*))
{
    /* the names from a car's libwal_nvidia.so (NBT_O16255A, discussion 389, 2026-12-31): setColorSaturationEma,
     * setColorValueEma (brightness), and setContrast, found there too. WalServer's log says setSaturation and setValue */
    static const char* const name[COLOURS][2] = {{"11setContrast", 0}, {"18setColorSaturation", "13setSaturation"}, {"13setColorValue", "8setValue"}};
    static const char types[] = "lisacmjth";
    for (int i = 0; i < COLOURS; ++i) {
        g_colours.set[i] = 0;
        g_colours.type[i] = 0;
        for (int k = 0; k < 2 * (int)(sizeof(types) - 1) && !g_colours.set[i]; ++k) {
            const char* const base = name[i][k / (sizeof(types) - 1)];
            const char type = types[k % (sizeof(types) - 1)];
            if (!base)
                break;
            char s[80];
            snprintf(s, sizeof(s), "_ZN3wal15WalHmiInterface%sEm%c", base, type);
            void* const f = sym(lib, s);
            if (f) {
                memcpy(&g_colours.set[i], &f, sizeof(f));
                g_colours.type[i] = type;
            }
        }
    }
}

/* the file's numbers, within the limits; a function that takes no negative numbers gets 0 for them */
static void colours_read(const char* path, long want[COLOURS])
{
    want[0] = want[1] = want[2] = 0;
    FILE* const f = fopen(path, "r");
    if (!f)
        return;
    const int n = fscanf(f, "%ld %ld %ld", &want[0], &want[1], &want[2]);
    fclose(f);
    for (int i = 0; i < COLOURS; ++i) {
        if (i >= n)
            want[i] = 0;
        if (want[i] > COLOUR_MOST)
            want[i] = COLOUR_MOST;
        if (want[i] < -COLOUR_MOST)
            want[i] = -COLOUR_MOST;
        if (want[i] < 0 && g_colours.type[i] && strchr("mjth", g_colours.type[i]))
            want[i] = 0;
    }
}

/* to the window: a value of ours each time (a window made anew starts neutral), a 0 only once, to take ours back.
 * 1: something changed since the last call */
static int colours_apply(void* wal, unsigned long window, const long want[COLOURS])
{
    int changed = 0;
    for (int i = 0; i < COLOURS; ++i) {
        if (!g_colours.set[i])
            continue;
        if (want[i] || g_colours.now[i])
            g_colours.set[i](wal, window, want[i]);
        changed |= want[i] != g_colours.now[i];
        g_colours.now[i] = want[i];
    }
    return changed;
}
#endif
