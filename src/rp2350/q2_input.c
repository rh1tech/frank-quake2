/*
 * frank-quake2 — the game's input (q2_input.h), polled once a frame on the
 * game's core.
 *
 * A gamepad: its buttons are the engine's keys AUX1.. (bound to the actions
 * of the settings), the D-pad the arrow keys, the left stick moves, the
 * right one looks. In the engine's menus A is Enter, B is Esc.
 *
 * The console, for tests: lines go to the game's console, "~C key HID
 * [MS]~" holds a key, "~C mouse DX DY~" moves the mouse.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "q2_input.h"

#include <stdio.h>
#include <string.h>

#include "client/client.h"
#include "client/keys.h"
#include "frank/input.h"
#include "frank/platform.h"
#include "pico/stdlib.h"
#include "q2_cfg.h"
#include "q2_platform.h"
#include "q2_ui.h"
#include "quake2.h"

/* HID usage (keyboard page) -> Quake key, 0: none */
static const unsigned char hid_to_key[256] = {
    [0x04] = 'a', [0x05] = 'b', [0x06] = 'c', [0x07] = 'd', [0x08] = 'e', [0x09] = 'f',
    [0x0A] = 'g', [0x0B] = 'h', [0x0C] = 'i', [0x0D] = 'j', [0x0E] = 'k', [0x0F] = 'l',
    [0x10] = 'm', [0x11] = 'n', [0x12] = 'o', [0x13] = 'p', [0x14] = 'q', [0x15] = 'r',
    [0x16] = 's', [0x17] = 't', [0x18] = 'u', [0x19] = 'v', [0x1A] = 'w', [0x1B] = 'x',
    [0x1C] = 'y', [0x1D] = 'z',
    [0x1E] = '1', [0x1F] = '2', [0x20] = '3', [0x21] = '4', [0x22] = '5', [0x23] = '6',
    [0x24] = '7', [0x25] = '8', [0x26] = '9', [0x27] = '0',
    [0x28] = K_ENTER, [0x29] = K_ESCAPE, [0x2A] = K_BACKSPACE, [0x2B] = K_TAB, [0x2C] = K_SPACE,
    [0x2D] = '-', [0x2E] = '=', [0x2F] = '[', [0x30] = ']', [0x31] = '\\', [0x32] = '\\',
    [0x33] = ';', [0x34] = '\'', [0x35] = '`', [0x36] = ',', [0x37] = '.', [0x38] = '/',
    [0x3A] = K_F1, [0x3B] = K_F2, [0x3C] = K_F3, [0x3D] = K_F4, [0x3E] = K_F5, [0x3F] = K_F6,
    [0x40] = K_F7, [0x41] = K_F8, [0x42] = K_F9, [0x43] = K_F10, [0x44] = K_F11,
    [0x48] = K_PAUSE, [0x49] = K_INS, [0x4A] = K_HOME, [0x4B] = K_PGUP, [0x4C] = K_DEL,
    [0x4D] = K_END, [0x4E] = K_PGDN, [0x4F] = K_RIGHTARROW, [0x50] = K_LEFTARROW,
    [0x51] = K_DOWNARROW, [0x52] = K_UPARROW,
    [0x54] = K_KP_SLASH, [0x55] = '*', [0x56] = K_KP_MINUS, [0x57] = K_KP_PLUS, [0x58] = K_KP_ENTER,
    [0x59] = K_KP_END, [0x5A] = K_KP_DOWNARROW, [0x5B] = K_KP_PGDN, [0x5C] = K_KP_LEFTARROW,
    [0x5D] = K_KP_5, [0x5E] = K_KP_RIGHTARROW, [0x5F] = K_KP_HOME, [0x60] = K_KP_UPARROW,
    [0x61] = K_KP_PGUP, [0x62] = K_KP_INS, [0x63] = K_KP_DEL, [0x64] = '\\',
    [0xE0] = K_CTRL, [0xE1] = K_SHIFT, [0xE2] = K_ALT, [0xE4] = K_CTRL, [0xE5] = K_SHIFT, [0xE6] = K_ALT,
};

static int mouse_dx, mouse_dy;
static uint8_t mouse_buttons;
static bool menu_request, swallow;
static uint32_t pads;
static uint32_t ms(void) { return to_ms_since_boot(get_absolute_time()); }

/* ---- the console ---- */

#define NLINES 4
static char typed[128];
static int typed_len;
static char lines[NLINES][128] __attribute__((section(".psram_bss")));
static unsigned lines_wr, lines_rd;

static void line_in(const char *s) {
    if (lines_wr - lines_rd >= NLINES) return;
    snprintf(lines[lines_wr++ % NLINES], sizeof lines[0], "%s", s);
}
static void on_char(int ch) {
    if (ch == '\r' || ch == '\n') {
        typed[typed_len] = 0;
        if (typed_len) line_in(typed);
        typed_len = 0;
    } else if (ch == 8 || ch == 127) {
        if (typed_len) typed_len--;
    } else if (typed_len < (int)sizeof typed - 1 && ch >= 32) {
        typed[typed_len++] = (char)ch;
    }
}
void q2_console_poll(void) { frank_console_poll(on_char, line_in); }

/* Engine interface (Sys_ConsoleInput): the next console line, NULL if none */
char *QG_ConsoleInput(void) {
    return lines_rd == lines_wr ? NULL : lines[lines_rd++ % NLINES];
}

static uint8_t held_key;
static uint32_t held_until;
static void cmd_key(const char *a) {
    unsigned key, t = 80;
    if (sscanf(a, "%x %u", &key, &t) < 1 || key > 255) return;
    if (key == 0x45) {
        menu_request = true;
        return;
    }
    if (held_key) Quake2_SendKey(hid_to_key[held_key], false);
    held_key = (uint8_t)key;
    held_until = ms() + t;
    Quake2_SendKey(hid_to_key[key], true);
}
static void cmd_mouse(const char *a) {
    int x, y;
    if (sscanf(a, "%d %d", &x, &y) == 2) mouse_dx += x, mouse_dy += y;
}

void q2_input_init(void) {
    frank_input_init();
    frank_console_add("key", cmd_key, "HID [MS]: hold this key (hex usage; 45: the menu)");
    frank_console_add("mouse", cmd_mouse, "DX DY: move the mouse");
}

/* ---- the gamepad ---- */

static const char *const act_cmd[Q2_ACTS] = {"+attack", "+moveup", "+movedown", "weapnext", "weapprev", "+speed",
                                             "invuse",  "invnext", "cmd help"};
#define KEY_OF(act) (K_AUX1 + (act))

void q2_input_binds(void) {
    for (int i = 0; i < Q2_ACTS; i++) Key_SetBinding(KEY_OF(i), (char *)act_cmd[i]);
}

static int pad_down[17];      /* the key each button holds down, 0: none */

static int key_of_button(int b) {
    const bool menu = cls.key_dest != key_game;
    static const int dpad[4] = {K_UPARROW, K_DOWNARROW, K_LEFTARROW, K_RIGHTARROW};
    if (b < 4) return dpad[b];
    if (b == __builtin_ctz(FRANK_PAD_START)) return K_ESCAPE;
    if (menu) return b == __builtin_ctz(FRANK_PAD_SOUTH) ? K_ENTER : b == __builtin_ctz(FRANK_PAD_EAST) ? K_ESCAPE : 0;
    for (int i = 0; i < Q2_ACTS; i++)
        if (q2_cfg.pad[i] == b) return KEY_OF(i);
    return 0;
}

static void pad_poll(void) {
    const uint32_t was = pads, chord = FRANK_PAD_START | FRANK_PAD_SELECT;
    pads = q2_pads_plain();
    if ((pads & FRANK_PAD_HOME & ~was) || ((pads & chord) == chord && (was & chord) != chord)) menu_request = true;
    if (swallow && pads) return;
    swallow = false;
    for (int b = 0; b < 16; b++) {
        const bool now = pads >> b & 1;
        if (now && !pad_down[b]) {
            if (menu_request) continue;
            pad_down[b] = key_of_button(b);
            if (pad_down[b]) Quake2_SendKey(pad_down[b], true);
        } else if (!now && pad_down[b]) {
            Quake2_SendKey(pad_down[b], false);
            pad_down[b] = 0;
        }
    }
}

/* Engine interface: the sticks, straight into the move */
void QG_InputMove(usercmd_t *cmd, float *viewangles) {
    int8_t ax[4] = {0};
    frank_input_pad_axes(0, ax);
    if (swallow || cls.key_dest != key_game) return;
    float v[4];
    for (int i = 0; i < 4; i++) {
        const float a = ax[i] / 127.0f, m = a < 0 ? -a : a;
        v[i] = m < 0.16f ? 0 : (a < 0 ? -1.0f : 1.0f) * (m - 0.16f) / 0.84f;
    }
    extern cvar_t *cl_forwardspeed, *cl_sidespeed, *cl_run;
    const float fast = cl_run->value ? 2 : 1;
    cmd->forwardmove -= (short)(v[1] * cl_forwardspeed->value * fast);
    cmd->sidemove += (short)(v[0] * cl_sidespeed->value * fast);
    /* the turn grows with the square of the push: aiming near the middle, turning round at the rim */
    const float rate = 40.0f * (float)q2_cfg.stick_speed * cls.frametime;
    viewangles[YAW] -= v[2] * (v[2] < 0 ? -v[2] : v[2]) * rate;
    viewangles[PITCH] += v[3] * (v[3] < 0 ? -v[3] : v[3]) * rate * 0.7f * (q2_cfg.stick_invert ? -1 : 1);
}

/* ---- once a frame ---- */

void q2_input_poll(void) {
    frank_input_poll();
    q2_console_poll();
    if (held_key && (int32_t)(ms() - held_until) >= 0) Quake2_SendKey(hid_to_key[held_key], false), held_key = 0;

    frank_key_t ev;
    while (frank_input_key(&ev)) {
        if (ev.key == 0x45) {   /* F12 */
            if (ev.down) menu_request = true;
        } else if (hid_to_key[ev.key]) Quake2_SendKey(hid_to_key[ev.key], ev.down);
    }
    int x = 0, y = 0, wheel = 0;
    uint8_t b = mouse_buttons;
    frank_input_mouse(&x, &y, &wheel, &b);
    mouse_dx += x, mouse_dy -= y;   /* frank-sdk: up is +, the engine: down */
    for (int i = 0; i < 3; i++)
        if ((b ^ mouse_buttons) >> i & 1) Quake2_SendKey(K_MOUSE1 + i, b >> i & 1);
    mouse_buttons = b;
    for (; wheel; wheel += wheel > 0 ? -1 : 1) {
        Quake2_SendKey(wheel > 0 ? K_MWHEELUP : K_MWHEELDOWN, true);
        Quake2_SendKey(wheel > 0 ? K_MWHEELUP : K_MWHEELDOWN, false);
    }
    pad_poll();
}

/* Mouse movement since the last call (the engine applies sensitivity) */
void QG_GetMouseMove(int *x, int *y) {
    *x = mouse_dx, *y = mouse_dy;
    mouse_dx = mouse_dy = 0;
}

bool q2_input_menu_requested(void) {
    const bool r = menu_request;
    menu_request = false;
    return r;
}

/* the keys down when the menu came are up for the engine */
void q2_input_swallow(void) {
    frank_key_t ev;
    int x, y, w;
    while (frank_input_key(&ev)) {}
    frank_input_mouse(&x, &y, &w, &mouse_buttons);
    mouse_dx = mouse_dy = 0;
    memset(pad_down, 0, sizeof pad_down);
    Key_ClearStates();
    swallow = true, menu_request = false;
}

const char *q2_pad_name(int b) {
    static const char *const names[] = {"D-pad up", "D-pad down", "D-pad left", "D-pad right", "A", "B", "X", "Y",
                                        "L1", "R1", "L2", "R2", "Start", "Select", "L3", "R3", "Home"};
    return b >= 0 && b < (int)(sizeof names / sizeof names[0]) ? names[b] : "\xE2\x80\x93";
}
