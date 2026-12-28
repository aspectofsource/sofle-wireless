/*
 * Mark's screens, drawn pixel by pixel (see mark_draw.h).
 *
 * Left (central), top to bottom: Bluetooth profile and link, battery,
 * layer name, CAPS (when Caps Lock is on), modifiers as Apple signs
 * (inverted while held), words per minute.
 * Right (peripheral): link with the left half and battery, at the same place
 * as on the left. Below, while a right thumb key is held: AltGr = cheat sheet
 * of the AltGr signs (both hands), Mac = the Mac layer as icons; the keys the
 * right hand presses light up. PrtSc = a white flash, then a little camera.
 */
#include <string.h>

#include "mark_draw.h"
#include "mark_font.h"

typedef uint8_t fb_t[MARK_H][MARK_W];

static void px(fb_t fb, int x, int y, uint8_t on) {
    if (x >= 0 && x < MARK_W && y >= 0 && y < MARK_H) {
        fb[y][x] = on;
    }
}

static void rect(fb_t fb, int x, int y, int w, int h, uint8_t on) {
    for (int j = 0; j < h; j++) {
        for (int i = 0; i < w; i++) {
            px(fb, x + i, y + j, on);
        }
    }
}

static void frame(fb_t fb, int x, int y, int w, int h) {
    rect(fb, x, y, w, 1, 1);
    rect(fb, x, y + h - 1, w, 1, 1);
    rect(fb, x, y, 1, h, 1);
    rect(fb, x + w - 1, y, 1, h, 1);
}

/* A small picture given as rows of '#' and '.', drawn at scale s. */
static void art(fb_t fb, int x, int y, const char *const *rows, int n, int s, uint8_t on) {
    for (int j = 0; j < n; j++) {
        for (int i = 0; rows[j][i]; i++) {
            if (rows[j][i] == '#') {
                rect(fb, x + i * s, y + j * s, s, s, on);
            }
        }
    }
}

static const struct mark_glyph *glyph(char c) {
    for (unsigned i = 0; i < sizeof(mark_font) / sizeof(mark_font[0]); i++) {
        if (mark_font[i].ch == c) {
            return &mark_font[i];
        }
    }
    return NULL;
}

/* Width of a text at scale s, with one (scaled) pixel between letters. */
static int text_width(const char *t, int s) {
    int w = 0;
    for (; *t; t++) {
        const struct mark_glyph *g = glyph(*t);
        if (g) {
            w += (g->w + 1) * s;
        }
    }
    return w > 0 ? w - s : 0;
}

static void text(fb_t fb, int x, int y, const char *t, int s, uint8_t on) {
    for (; *t; t++) {
        const struct mark_glyph *g = glyph(*t);
        if (!g) {
            continue;
        }
        for (int j = 0; j < 9; j++) {
            for (int i = 0; i < g->w; i++) {
                if (g->rows[j] & (1u << i)) {
                    rect(fb, x + i * s, y + j * s, s, s, on);
                }
            }
        }
        x += (g->w + 1) * s;
    }
}

static void text_centered(fb_t fb, int y, const char *t, int s) {
    text(fb, (MARK_W - text_width(t, s)) / 2, y, t, s, 1);
}

static const char *const BT[] = {
    "..#..", "..##.", "#.#.#", ".###.", "..#..", ".###.", "#.#.#", "..##.", "..#..",
};
static const char *const CHECK[] = {
    "......#", ".....#.", "#...#..", ".#.#...", "..#....",
};
static const char *const CROSS[] = {
    "#...#", ".#.#.", "..#..", ".#.#.", "#...#",
};
static const char *const BOLT[] = {
    "..#", ".#.", "###", ".#.", "#..",
};

/* Apple modifier signs, 7 x 7. */
static const char *const SHIFT_SIGN[] = {
    "...#...", "..#.#..", ".#...#.", "##...##", "..#.#..", "..#.#..", "..###..",
};
static const char *const CTRL_SIGN[] = {
    ".......", ".......", "...#...", "..#.#..", ".#...#.", "#.....#", ".......",
};
static const char *const OPT_SIGN[] = {
    ".......", "##..###", "..#....", "...#...", "....#..", ".....##", ".......",
};
static const char *const CMD_SIGN[] = {
    "###.###", "#.#.#.#", "#######", "..#.#..", "#######", "#.#.#.#", "###.###",
};


/* Battery: 28 x 12 at scale 1, the knob on the right. */
static void battery(fb_t fb, int y, uint8_t level, bool charging) {
    const int w = 26, h = 12, x = (MARK_W - (w + 2)) / 2;
    if (level > 100) {
        level = 100;
    }
    frame(fb, x, y, w, h);
    rect(fb, x + w, y + 3, 2, h - 6, 1);
    int inner = w - 4;
    int fill = (inner * level + 50) / 100;
    rect(fb, x + 2, y + 2, fill, h - 4, 1);
    if (charging) {
        /* A small bolt in the middle, drawn in the opposite colour of what is under it. */
        int bx = x + w / 2 - 1, by = y + 3;
        for (int j = 0; j < 5; j++) {
            for (int i = 0; BOLT[j][i]; i++) {
                if (BOLT[j][i] == '#') {
                    int on = !(bx + i < x + 2 + fill);
                    px(fb, bx + i, by + j, on);
                }
            }
        }
    }
}

/* One modifier sign in a 9 x 11 cell; inverted while held. */
static void mod_cell(fb_t fb, int x, int y, const char *const *sign, bool held) {
    if (held) {
        rect(fb, x, y, 9, 11, 1);
    }
    art(fb, x + 1, y + 2, sign, 7, 1, held ? 0 : 1);
}

void mark_draw_central(fb_t fb, const struct mark_central *s) {
    memset(fb, 0, MARK_H * MARK_W);

    /* 1. Link: Bluetooth sign, profile number, tick or cross. */
    if (s->link == MARK_LINK_USB) {
        text_centered(fb, 2, "USB", 1);
    } else {
        char n[4] = {0};
        n[0] = (char)('0' + (s->profile % 10));
        int x = 3;
        art(fb, x, 2, BT, 9, 1, 1);
        text(fb, x + 8, 2, n, 1, 1);
        if (s->link == MARK_LINK_OK) {
            art(fb, x + 15, 4, CHECK, 5, 1, 1);
        } else if (s->link == MARK_LINK_LOST) {
            art(fb, x + 16, 4, CROSS, 5, 1, 1);
        } else {
            text(fb, x + 16, 2, "?", 1, 1);
        }
    }

    /* 2. Battery. */
    battery(fb, 20, s->battery, s->charging);

    /* 3. Layer name (cut off if it does not fit). */
    char name[12] = {0};
    if (s->layer && s->layer[0]) {
        strncpy(name, s->layer, sizeof(name) - 1);
    } else {
        strcpy(name, "?");
    }
    while (text_width(name, 1) > MARK_W && strlen(name) > 1) {
        name[strlen(name) - 1] = 0;
    }
    text_centered(fb, 42, name, 1);

    /* 4. CAPS while Caps Lock is on. */
    if (s->caps) {
        text_centered(fb, 54, "CAPS", 1);
    }

    /* 5. Modifiers: Command Shift / Control Option (as the left thumbs). */
    mod_cell(fb, 5, 68, CMD_SIGN, s->mods & MARK_MOD_GUI);
    mod_cell(fb, 18, 68, SHIFT_SIGN, s->mods & MARK_MOD_SHIFT);
    mod_cell(fb, 5, 82, CTRL_SIGN, s->mods & MARK_MOD_CTRL);
    mod_cell(fb, 18, 82, OPT_SIGN, s->mods & MARK_MOD_ALT);

    /* 6. Words per minute, big. */
    char w[4];
    int v = s->wpm > 199 ? 199 : s->wpm;
    if (v >= 100) {
        w[0] = (char)('0' + v / 100);
        w[1] = (char)('0' + (v / 10) % 10);
        w[2] = (char)('0' + v % 10);
        w[3] = 0;
    } else if (v >= 10) {
        w[0] = (char)('0' + v / 10);
        w[1] = (char)('0' + v % 10);
        w[2] = 0;
    } else {
        w[0] = (char)('0' + v);
        w[1] = 0;
    }
    text_centered(fb, 104, w, 2);
}

/* ---- Cheat sheets on the right screen ---- */

/* Little icons for the Mac layer, 5 x 7. */
static const char *const I_NOTE[] = {"####.", "#..##", "#...#", "#.#.#", "#...#", "#.#.#", "#####"};
static const char *const I_CONTROL[] = {".....", "##.##", "#####", ".....", "##.##", "#####", "....."};
static const char *const I_DOCK[] = {".....", ".....", ".....", ".....", "#####", "#.#.#", "#####"};
static const char *const I_EMOJI[] = {".###.", "#...#", "#.#.#", "#...#", "#.#.#", "#...#", ".###."};
static const char *const I_BELL[] = {"..#..", ".###.", ".###.", ".###.", "#####", ".....", "..#.."};
static const char *const I_FULL[] = {"##.##", "#...#", ".....", ".....", ".....", "#...#", "##.##"};
static const char *const I_LOCK[] = {".###.", "#...#", "#...#", "#####", "##.##", "##.##", "#####"};
static const char *const I_BT[] = {"..#..", "..##.", "#.#.#", ".###.", "#.#.#", "..##.", "..#.."};
static const char *const I_MISSION[] = {"##.##", "##.##", ".....", "##.##", "##.##", ".....", "....."};
static const char *const I_UP[] = {"..#..", ".###.", "#.#.#", "..#..", "..#..", "..#..", "..#.."};
static const char *const I_LEFT[] = {".....", "..#..", ".#...", "#####", ".#...", "..#..", "....."};
static const char *const I_DOWN[] = {"..#..", "..#..", "..#..", "..#..", "#.#.#", ".###.", "..#.."};
static const char *const I_RIGHT[] = {".....", "..#..", "...#.", "#####", "...#.", "..#..", "....."};
static const char *const I_DESKTOP[] = {"#####", "#...#", "#...#", "#...#", "#####", "..#..", ".###."};
static const char *const I_GEAR[] = {"..#..", ".###.", "##.##", "#...#", "##.##", ".###.", "..#.."};

static const char *const CAMERA[] = {
    "....######......",
    "...#......#.....",
    "################",
    "#..............#",
    "#.....####.....#",
    "#....#....#....#",
    "#...#..##..#...#",
    "#...#.#..#.#...#",
    "#...#.#..#.#...#",
    "#...#..##..#...#",
    "#....#....#....#",
    "#.....####.....#",
    "#..............#",
    "################",
};

/* One hand: 3 rows of 5 keys. Key positions (keymap order) and what to show. */
struct cell {
    uint8_t pos;
    const char *sign;           /* AltGr sign */
    const char *const *icon;    /* Mac icon, or NULL */
};

#define CELLS 15
static const struct cell LEFT_HAND[CELLS] = {
    {13, "^", I_NOTE}, {14, "<", I_CONTROL}, {15, ">", NULL}, {16, "$", NULL}, {17, "%", NULL},
    {25, "{", I_DOCK}, {26, "(", NULL}, {27, ")", I_EMOJI}, {28, "}", I_BELL}, {29, "=", I_FULL},
    {37, "~", NULL}, {38, "[", NULL}, {39, "]", NULL}, {40, "_", I_LOCK}, {41, "#", I_BT},
};
static const struct cell RIGHT_HAND[CELLS] = {
    {18, "@", NULL}, {19, "&", I_MISSION}, {20, "*", I_UP}, {21, "'", NULL}, {22, "`", NULL},
    {30, "\\", NULL}, {31, "+", I_LEFT}, {32, "-", I_DOWN}, {33, "/", I_RIGHT}, {34, "\"", NULL},
    {44, "|", NULL}, {45, "!", I_DESKTOP}, {46, ";", NULL}, {47, ":", I_GEAR}, {48, "?", NULL},
};

/* A block of 5 x 3 cells (6 x 10 px each) starting at y. */
static void sheet_block(fb_t fb, int y, const struct cell *cells, bool mac, uint64_t pressed,
                        bool live) {
    for (int i = 0; i < CELLS; i++) {
        int cx = 1 + (i % 5) * 6, cy = y + (i / 5) * 10;
        bool lit = live && (pressed >> cells[i].pos) & 1;
        if (lit) {
            rect(fb, cx, cy, 6, 10, 1);
        }
        if (mac) {
            if (cells[i].icon) {
                art(fb, cx, cy + 1, cells[i].icon, 7, 1, lit ? 0 : 1);
            } else if (!lit) {
                px(fb, cx + 2, cy + 5, 1); /* a dot: nothing here */
            }
        } else {
            const struct mark_glyph *g = glyph(cells[i].sign[0]);
            int w = g ? g->w : 1;
            text(fb, cx + (6 - w) / 2, cy + 1, cells[i].sign, 1, lit ? 0 : 1);
        }
    }
}

static void sheet(fb_t fb, const struct mark_peripheral *s) {
    bool mac = s->sheet == MARK_SHEET_MAC;
    text_centered(fb, 40, mac ? "Mac" : "AltGr", 1);
    sheet_block(fb, 56, LEFT_HAND, mac, s->pressed, false);
    rect(fb, 2, 88, 28, 1, 1); /* line between the hands */
    sheet_block(fb, 92, RIGHT_HAND, mac, s->pressed, true);
}

void mark_draw_peripheral(fb_t fb, const struct mark_peripheral *s) {
    memset(fb, 0, MARK_H * MARK_W);

    if (s->sheet == MARK_SHEET_FLASH) {
        rect(fb, 0, 0, MARK_W, MARK_H, 1);
        return;
    }

    /* Link with the left half, where the left screen shows its Bluetooth line. */
    art(fb, 7, 2, BT, 9, 1, 1);
    if (s->connected) {
        art(fb, 15, 4, CHECK, 5, 1, 1);
    } else {
        art(fb, 16, 4, CROSS, 5, 1, 1);
    }

    /* Battery, at the same height as on the left. */
    battery(fb, 20, s->battery, s->charging);

    switch (s->sheet) {
    case MARK_SHEET_ALTGR:
    case MARK_SHEET_MAC:
        sheet(fb, s);
        break;
    case MARK_SHEET_CAMERA:
        art(fb, 8, 60, CAMERA, sizeof(CAMERA) / sizeof(CAMERA[0]), 1, 1);
        break;
    default:
        break;
    }
}
