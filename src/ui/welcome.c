/*
 * frank-quake2 — the welcome screen (see welcome.h): the horned II on
 * brown leather, FRANK and QUAKE II on dog tags under it.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "welcome.h"

#include <stdio.h>

#include "quake2logo.h"
#include "ui_core.h"

#define EMBLEM_Y 8
#define FRANK_Y 288
#define QUAKE2_Y 328
#define NOTICE_Y 26
#define LEATHER (ART_BASE + 56)     /* 32 browns after the logo's */
#define FOOT1_Y 444
#define FOOT2_Y 464
#define FRAMES 600

/* pits and creases: soft noise of two sizes, lit from the top left */
static void leather(uint8_t *px) {
    static const uint32_t stops[3] = {0x070403, 0x1E150F, 0x4A3A2C};
    for (int i = 0; i < 32; i++) pal_set(LEATHER + i, i < 16 ? pal_mix(stops[0], stops[1], i * 16) : pal_mix(stops[1], stops[2], (i - 16) * 17));
    uint32_t seed = 0x51325151;
    static int8_t grain[128][128] UI_PSRAM_BSS, soft[128][128] UI_PSRAM_BSS;
    for (int y = 0; y < 128; y++)
        for (int x = 0; x < 128; x++) seed = seed * 1664525 + 1013904223, grain[y][x] = (int8_t)(seed >> 24);
    for (int y = 0; y < 128; y++)
        for (int x = 0; x < 128; x++) {
            int s = 0;
            for (int j = -2; j <= 2; j++)
                for (int i = -2; i <= 2; i++) s += grain[(y + j) & 127][(x + i) & 127] * (3 - (i < 0 ? -i : i)) * (3 - (j < 0 ? -j : j));
            soft[y][x] = (int8_t)(s / 30);
        }
    for (int y = 0; y < GFX_H; y++)
        for (int x = 0; x < GFX_W; x++) {
            /* a second copy, turned and shifted: the tile does not show */
            const int u = (x + (y >> 1) + 37) & 127, v = (y - (x >> 1) + 91) & 127;
            int h = (soft[(y + 1) & 127][(x + 1) & 127] - soft[y & 127][x & 127]) + (soft[(v + 1) & 127][(u + 1) & 127] - soft[v][u]) / 2;
            const int dx = (x - GFX_W / 2) * 3 / 4, dy = y - 200;
            int t = 15 + h / 7 - (dx * dx + dy * dy) / 11000;
            px[y * GFX_W + x] = (uint8_t)(LEATHER + (t < 0 ? 0 : t > 31 ? 31 : t));
        }
}
/* the logo's shadow on it */
static void shadow(int x0, int y0, quake2logo_t l) {
    const int w = quake2logo_width(l), h = quake2logo_height(l);
    uint8_t *px = gfx_target_buf();
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            if (quake2logo_solid(l, x, y) && y0 + y + 5 < GFX_H) {
                uint8_t *p = &px[(y0 + y + 5) * GFX_W + x0 + x + 4];
                if (*p >= LEATHER && *p < LEATHER + 32) *p = (uint8_t)(LEATHER + (*p - LEATHER) / 4);
            }
}
static void put(int y, quake2logo_t l) {
    const int x = (GFX_W - quake2logo_width(l)) / 2;
    shadow(x, y, l);
    quake2logo_draw(x, y, l);
}

bool welcome_run(const char *board, const char *version, const char *clocks, const char *notice) {
    theme_load_palette();
    pal_set(C_BG, 0);
    quake2logo_palette_big();
    ui_restore();
    leather(ui_bg);
    gfx_target(ui_bg);
    put(EMBLEM_Y, LOGO_EMBLEM_BIG);
    put(FRANK_Y, LOGO_FRANK_BIG);
    put(QUAKE2_Y, LOGO_QUAKE2_BIG);
    if (notice) text_draw_center(&font_bold, GFX_W / 2, NOTICE_Y, notice, RAMP_ACCENT);
    text_draw_center(&font_bold, GFX_W / 2, FOOT1_Y - 22, "F12, or Home on a gamepad: settings", RAMP_CHROME);
    /* the version, the board and its clocks, and the author, at the foot */
    char foot[96];
    snprintf(foot, sizeof foot, "v%s  \xC2\xB7  %s  \xC2\xB7  %s", version, board, clocks);
    text_level_max(10);
    text_draw_center(&font_small, GFX_W / 2, FOOT1_Y + 4, foot, RAMP_CHROME);
    text_draw_center(&font_small, GFX_W / 2, FOOT2_Y + 2, "\xC2\xA9 2026 Mikhail Matveev, https://rh1.tech", RAMP_CHROME);
    text_level_max(15);
    gfx_target(NULL);
    ui_restore();
    ui_mouse_show(false);
    ui_show(0);
    ui_present();
    ui_input_flush();
    ui_fade_in(16);

    const uint32_t t0 = ui_hal_ms();
    uint32_t in = 0;
    while (ui_hal_ms() - t0 < FRAMES * 1000u / 60) {
        in = ui_input(NULL);
        if (in & UI_BTN_MOUSE && !ui_clicked) in &= ~UI_BTN_MOUSE;
        if (in) break;
        ui_hal_wait_vblank();
    }
    ui_fade_out(16);
    ui_mouse_show(true);
    return in & (UI_BTN_MENU | UI_BTN_START | UI_BTN_SELECT);
}
