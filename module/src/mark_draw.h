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

struct mark_peripheral {
    bool connected;      /* link with the left half */
    uint8_t battery;
    bool charging;
};

/* fb[y][x] = 1 means a lit pixel. */
void mark_draw_central(uint8_t fb[MARK_H][MARK_W], const struct mark_central *s);
void mark_draw_peripheral(uint8_t fb[MARK_H][MARK_W], const struct mark_peripheral *s);
