/*
 * frank-quake2 — the menus in the firmware's flow: the welcome screen and the
 * loading page before the game, the menu over the paused game (F12, a pad's
 * Home), the settings from either.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* the screens' memory, the console's ~C k~ (once, after the video) */
void q2_ui_init(void);
/* The welcome screen (when set, or asked for by a notice) and the settings
 * if they are wanted there; the screen stays the menus' */
void q2_ui_start(const char *notice);
/* the models and skins going into flash: how far */
void q2_ui_build(int percent, unsigned seconds);
/* then this page, until the engine's first picture */
void q2_ui_loading(void);
/* A page that says what is wrong; a key restarts the board, and so does
 * `ready` once it is true (asked once a second) */
void q2_ui_error(const char *title, const char *line1, const char *line2, const char *hint, bool (*ready)(void))
    __attribute__((noreturn));
/* Before each frame of the game: the watchdog, and the menu over the paused
 * game when it was asked for (true: it was, and time has passed) */
bool q2_ui_frame(void);

/* over a restart of the board; error: the menus show it then */
void q2_quit(const char *error) __attribute__((noreturn));

/* ---- ui_hal_pico.c ---- */
void q2_inject_init(void);
uint32_t q2_inject_pad(void);   /* the pad bits ~C k~ holds now */
uint32_t q2_pads_plain(void);   /* every pad's bits, the D-pad only by itself */
uint32_t q2_pads(void);         /* every pad's FRANK_PAD_* bits, the left stick as the D-pad */
#ifdef __cplusplus
}
#endif
