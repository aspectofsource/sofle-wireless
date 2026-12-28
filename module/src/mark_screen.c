/*
 * Mark's status screens for ZMK (custom status screen).
 *
 * The pictures are drawn by mark_draw.c on a standing 32 x 128 canvas; here
 * they are turned a quarter turn onto the 128 x 32 OLED, and redrawn whenever
 * something shown changes.
 */
#include <string.h>

#include <zephyr/kernel.h>
#include <lvgl.h>

#include <zmk/display.h>
#include <zmk/event_manager.h>
#include <zmk/battery.h>
#include <zmk/usb.h>
#include <zmk/events/battery_state_changed.h>
#include <zmk/events/usb_conn_state_changed.h>

#if !IS_ENABLED(CONFIG_ZMK_SPLIT) || IS_ENABLED(CONFIG_ZMK_SPLIT_ROLE_CENTRAL)
#define MARK_CENTRAL 1
#include <zmk/keymap.h>
#include <zmk/endpoints.h>
#include <zmk/hid.h>
#include <zmk/wpm.h>
#include <zmk/events/layer_state_changed.h>
#include <zmk/events/endpoint_changed.h>
#include <zmk/events/wpm_state_changed.h>
#include <zmk/events/keycode_state_changed.h>
#include <zmk/hid_indicators.h>
#include <zmk/events/hid_indicators_changed.h>
#if IS_ENABLED(CONFIG_ZMK_BLE)
#include <zmk/ble.h>
#include <zmk/events/ble_active_profile_changed.h>
#endif
#else
#define MARK_CENTRAL 0
#include <zmk/split/bluetooth/peripheral.h>
#include <zmk/events/split_peripheral_status_changed.h>
#include <zmk/events/position_state_changed.h>
#endif

#include "mark_draw.h"

/* The OLED, lying down. */
#define OLED_W 128
#define OLED_H 32

static lv_obj_t *canvas;
static lv_color_t cbuf[OLED_W * OLED_H];
static uint8_t fb[MARK_H][MARK_W];

#if MARK_CENTRAL
static struct mark_central state = {.link = MARK_LINK_OPEN, .profile = 1, .layer = ""};
#else
static struct mark_peripheral state;
#endif

/* Copy the standing picture onto the lying OLED, a quarter turn. */
static void redraw(void) {
    if (canvas == NULL) {
        return;
    }
#if MARK_CENTRAL
    mark_draw_central(fb, &state);
#else
    mark_draw_peripheral(fb, &state);
#endif
    const lv_color_t on = IS_ENABLED(CONFIG_MARK_SCREEN_INVERT) ? lv_color_white() : lv_color_black();
    const lv_color_t off = IS_ENABLED(CONFIG_MARK_SCREEN_INVERT) ? lv_color_black() : lv_color_white();
    for (int y = 0; y < MARK_H; y++) {
        for (int x = 0; x < MARK_W; x++) {
            int ox, oy;
            if (IS_ENABLED(CONFIG_MARK_SCREEN_TURN_OTHER_WAY)) {
                ox = y;
                oy = MARK_W - 1 - x;
            } else {
                ox = MARK_H - 1 - y;
                oy = x;
            }
            cbuf[oy * OLED_W + ox] = fb[y][x] ? on : off;
        }
    }
    lv_obj_invalidate(canvas);
}

/* ---- Battery (both halves) ---- */

struct mark_bat_st {
    uint8_t level;
    bool usb;
};

static void battery_cb(struct mark_bat_st s) {
    state.battery = s.level;
    state.charging = s.usb;
    redraw();
}

static struct mark_bat_st battery_get(const zmk_event_t *eh) {
    const struct zmk_battery_state_changed *ev = as_zmk_battery_state_changed(eh);
    return (struct mark_bat_st){
        .level = (ev != NULL) ? ev->state_of_charge : zmk_battery_state_of_charge(),
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
        .usb = zmk_usb_is_powered(),
#endif
    };
}

ZMK_DISPLAY_WIDGET_LISTENER(mark_battery, struct mark_bat_st, battery_cb, battery_get)
ZMK_SUBSCRIPTION(mark_battery, zmk_battery_state_changed);
#if IS_ENABLED(CONFIG_USB_DEVICE_STACK)
ZMK_SUBSCRIPTION(mark_battery, zmk_usb_conn_state_changed);
#endif

#if MARK_CENTRAL

/* ---- Link: USB or Bluetooth profile ---- */

struct mark_link_st {
    enum mark_link link;
    uint8_t profile;
};

static void link_cb(struct mark_link_st s) {
    state.link = s.link;
    state.profile = s.profile;
    redraw();
}

static struct mark_link_st link_get(const zmk_event_t *eh) {
    struct zmk_endpoint_instance ep = zmk_endpoints_selected();
    struct mark_link_st s = {.link = MARK_LINK_USB, .profile = 1};
#if IS_ENABLED(CONFIG_ZMK_BLE)
    if (ep.transport == ZMK_TRANSPORT_BLE) {
        s.profile = ep.ble.profile_index + 1;
        if (zmk_ble_active_profile_is_open()) {
            s.link = MARK_LINK_OPEN;
        } else if (zmk_ble_active_profile_is_connected()) {
            s.link = MARK_LINK_OK;
        } else {
            s.link = MARK_LINK_LOST;
        }
    }
#endif
    return s;
}

ZMK_DISPLAY_WIDGET_LISTENER(mark_link, struct mark_link_st, link_cb, link_get)
ZMK_SUBSCRIPTION(mark_link, zmk_endpoint_changed);
#if IS_ENABLED(CONFIG_ZMK_BLE)
ZMK_SUBSCRIPTION(mark_link, zmk_ble_active_profile_changed);
#endif

/* ---- Layer name ---- */

struct mark_layer_st {
    const char *name;
};

static void layer_cb(struct mark_layer_st s) {
    state.layer = s.name;
    redraw();
}

static struct mark_layer_st layer_get(const zmk_event_t *eh) {
    zmk_keymap_layer_index_t index = zmk_keymap_highest_layer_active();
    return (struct mark_layer_st){.name = zmk_keymap_layer_name(zmk_keymap_layer_index_to_id(index))};
}

ZMK_DISPLAY_WIDGET_LISTENER(mark_layer, struct mark_layer_st, layer_cb, layer_get)
ZMK_SUBSCRIPTION(mark_layer, zmk_layer_state_changed);

/* ---- Modifiers held ---- */

struct mark_mods_st {
    uint8_t unused;
};

static void mods_cb(struct mark_mods_st s) {
    /* Read here, on the display thread: by now the key press has reached the HID report. */
    uint8_t m = zmk_hid_get_explicit_mods();
    uint8_t both = (m | (m >> 4)) & 0x0F; /* left and right together: Ctrl, Shift, Alt, GUI */
    uint8_t mods = 0;
    if (both & 0x01) mods |= MARK_MOD_CTRL;
    if (both & 0x02) mods |= MARK_MOD_SHIFT;
    if (both & 0x04) mods |= MARK_MOD_ALT;
    if (both & 0x08) mods |= MARK_MOD_GUI;
    if (mods != state.mods) {
        state.mods = mods;
        redraw();
    }
}

static struct mark_mods_st mods_get(const zmk_event_t *eh) { return (struct mark_mods_st){0}; }

ZMK_DISPLAY_WIDGET_LISTENER(mark_mods, struct mark_mods_st, mods_cb, mods_get)
ZMK_SUBSCRIPTION(mark_mods, zmk_keycode_state_changed);

/* ---- Caps Lock (the computer tells the keyboard) ---- */

#define MARK_CAPS_LOCK_BIT 0x02 /* HID LED report: bit 0 Num Lock, bit 1 Caps Lock */

struct mark_caps_st {
    bool on;
};

static void caps_cb(struct mark_caps_st s) {
    state.caps = s.on;
    redraw();
}

static struct mark_caps_st caps_get(const zmk_event_t *eh) {
    const struct zmk_hid_indicators_changed *ev = as_zmk_hid_indicators_changed(eh);
    zmk_hid_indicators_t ind =
        (ev != NULL) ? ev->indicators : zmk_hid_indicators_get_current_profile();
    return (struct mark_caps_st){.on = (ind & MARK_CAPS_LOCK_BIT) != 0};
}

ZMK_DISPLAY_WIDGET_LISTENER(mark_caps, struct mark_caps_st, caps_cb, caps_get)
ZMK_SUBSCRIPTION(mark_caps, zmk_hid_indicators_changed);

/* ---- Words per minute ---- */

struct mark_wpm_st {
    uint8_t wpm;
};

static void wpm_cb(struct mark_wpm_st s) {
    state.wpm = s.wpm;
    redraw();
}

static struct mark_wpm_st wpm_get(const zmk_event_t *eh) {
    return (struct mark_wpm_st){.wpm = zmk_wpm_get_state()};
}

ZMK_DISPLAY_WIDGET_LISTENER(mark_wpm, struct mark_wpm_st, wpm_cb, wpm_get)
ZMK_SUBSCRIPTION(mark_wpm, zmk_wpm_state_changed);

#else /* peripheral */

/* ---- Link with the left half ---- */

struct mark_periph_st {
    bool connected;
};

static void periph_cb(struct mark_periph_st s) {
    state.connected = s.connected;
    redraw();
}

static struct mark_periph_st periph_get(const zmk_event_t *eh) {
    return (struct mark_periph_st){.connected = zmk_split_bt_peripheral_is_connected()};
}

ZMK_DISPLAY_WIDGET_LISTENER(mark_periph, struct mark_periph_st, periph_cb, periph_get)
ZMK_SUBSCRIPTION(mark_periph, zmk_split_peripheral_status_changed);


/* ---- Right thumb keys: cheat sheets and the PrtSc flash ---- */

static atomic_t pressed_lo, pressed_hi; /* key positions held, 0..31 and 32..63 */
static int64_t flash_start;            /* uptime when PrtSc was pressed, 0 = none */

#define FLASH_MS 120
#define CAMERA_MS 1200

static void sheet_update(void);
static void sheet_tick_cb(struct k_work *work) { sheet_update(); }
static K_WORK_DELAYABLE_DEFINE(sheet_tick, sheet_tick_cb);

/* On the display thread: choose what to show below the battery. */
static void sheet_update(void) {
    uint64_t held = ((uint64_t)(uint32_t)atomic_get(&pressed_hi) << 32) |
                    (uint32_t)atomic_get(&pressed_lo);
    enum mark_sheet sheet = MARK_SHEET_NONE;
    int64_t since = flash_start ? k_uptime_get() - flash_start : -1;

    if (since >= 0 && since < FLASH_MS) {
        sheet = MARK_SHEET_FLASH;
        k_work_reschedule_for_queue(zmk_display_work_q(), &sheet_tick, K_MSEC(FLASH_MS - since));
    } else if (since >= 0 && since < FLASH_MS + CAMERA_MS) {
        sheet = MARK_SHEET_CAMERA;
        k_work_reschedule_for_queue(zmk_display_work_q(), &sheet_tick,
                                    K_MSEC(FLASH_MS + CAMERA_MS - since));
    } else {
        flash_start = 0;
        if (held & BIT64(MARK_POS_ALTGR)) {
            sheet = MARK_SHEET_ALTGR;
        } else if (held & BIT64(MARK_POS_MAC)) {
            sheet = MARK_SHEET_MAC;
        }
    }
    if (sheet != state.sheet || held != state.pressed) {
        state.sheet = sheet;
        state.pressed = held;
        redraw();
    }
}

static void sheet_work_cb(struct k_work *work) { sheet_update(); }
static K_WORK_DEFINE(sheet_work, sheet_work_cb);

static int mark_keys_listener(const zmk_event_t *eh) {
    const struct zmk_position_state_changed *ev = as_zmk_position_state_changed(eh);
    if (ev == NULL || ev->position >= 64) {
        return ZMK_EV_EVENT_BUBBLE;
    }
    atomic_t *word = ev->position < 32 ? &pressed_lo : &pressed_hi;
    atomic_val_t bit = BIT(ev->position % 32);
    if (ev->state) {
        atomic_or(word, bit);
        if (ev->position == MARK_POS_PRTSC) {
            flash_start = k_uptime_get();
        }
    } else {
        atomic_and(word, ~bit);
    }
    if (zmk_display_is_initialized()) {
        k_work_submit_to_queue(zmk_display_work_q(), &sheet_work);
    }
    return ZMK_EV_EVENT_BUBBLE;
}

ZMK_LISTENER(mark_keys, mark_keys_listener);
ZMK_SUBSCRIPTION(mark_keys, zmk_position_state_changed);

#endif

/* ---- The screen ---- */

lv_obj_t *zmk_display_status_screen(void) {
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_set_style_pad_all(screen, 0, 0);
    lv_obj_set_style_border_width(screen, 0, 0);

    canvas = lv_canvas_create(screen);
    lv_canvas_set_buffer(canvas, cbuf, OLED_W, OLED_H, LV_IMG_CF_TRUE_COLOR);
    lv_obj_align(canvas, LV_ALIGN_TOP_LEFT, 0, 0);

    mark_battery_init();
#if MARK_CENTRAL
    mark_link_init();
    mark_layer_init();
    mark_mods_init();
    mark_caps_init();
    mark_wpm_init();
#else
    mark_periph_init();
#endif
    redraw();
    return screen;
}
