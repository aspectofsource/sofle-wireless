/*
 * Mark's screens: drawing only, no ZMK or LVGL here, so it also builds on a
 * computer to make a preview picture of the screens.
 *
 * The screen is drawn standing up: 32 pixels wide, 128 pixels high
 * (the 128 x 32 OLED turned a quarter turn).
 */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define MARK_W 32
#define MARK_H 128

enum mark_link {
    MARK_LINK_USB,       /* left half sends over USB */
    MARK_LINK_OK,        /* connected */
    MARK_LINK_LOST,      /* paired, but not connected */
    MARK_LINK_OPEN,      /* profile not paired yet */
};

/* Modifier bits, shown as Apple signs: Shift, Control, Option, Command. */
#define MARK_MOD_SHIFT 0x01
#define MARK_MOD_CTRL 0x02
#define MARK_MOD_ALT 0x04
#define MARK_MOD_GUI 0x08

struct mark_central {
    enum mark_link link;
    uint8_t profile;     /* 1, 2, 3 ... as shown */
    uint8_t battery;     /* 0 to 100 */
    bool charging;
    const char *layer;   /* layer name, e.g. "Ergo-L" */
    bool caps;           /* Caps Lock on */
    uint8_t mods;        /* MARK_MOD_ bits */
    uint8_t wpm;
};

enum mark_sheet {
    MARK_SHEET_NONE,     /* nothing below the battery */
    MARK_SHEET_ALTGR,    /* AltGr held: the AltGr signs of both hands */
    MARK_SHEET_MAC,      /* Mac held: the Mac layer as little icons */
    MARK_SHEET_FLASH,    /* PrtSc pressed: the screen flashes white */
    MARK_SHEET_CAMERA,   /* ... then a little camera */
};

/* Key positions on the Sofle (keymap order), as the right half sees them. */
#define MARK_POS_ALTGR 57
#define MARK_POS_MAC 58
#define MARK_POS_PRTSC 59

struct mark_peripheral {
    bool connected;      /* link with the left half */
    uint8_t battery;
    bool charging;
    enum mark_sheet sheet;
    uint64_t pressed;    /* bit n = key position n held (right half only) */
};

/* fb[y][x] = 1 means a lit pixel. */
void mark_draw_central(uint8_t fb[MARK_H][MARK_W], const struct mark_central *s);
void mark_draw_peripheral(uint8_t fb[MARK_H][MARK_W], const struct mark_peripheral *s);
