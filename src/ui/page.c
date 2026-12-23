/*
 * frank-quake2 — a menu page's frame (see page.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "page.h"

#include <stdio.h>

#include "ui_core.h"
#include "quake2logo.h"

void page_frame(int x, int y, int w, int h) {
    static const uint8_t rings[6] = {C_BLACK, C_GREY_MID, C_GREY, C_GREY, C_GREY_MID, C_BLACK};
    for (int k = 0; k < 6; k++) {
        const uint8_t c = rings[k];
        gfx_fill(x + k, y + k, w - 2 * k, 1, c);
        gfx_fill(x + k, y + h - 1 - k, w - 2 * k, 1, c);
        gfx_fill(x + k, y + k, 1, h - 2 * k, c);
        gfx_fill(x + w - 1 - k, y + k, 1, h - 2 * k, c);
    }
}

void page_draw(const char *board, const char *version) {
    gfx_fill(0, 0, GFX_W, PAGE_HEADER_H, C_BAR);
    gfx_fill(0, PAGE_HEADER_H - 3, GFX_W, 1, C_GREY_MID);
    gfx_fill(0, PAGE_HEADER_H - 2, GFX_W, 1, C_GREY);
    gfx_fill(0, PAGE_HEADER_H - 1, GFX_W, 1, C_GREY_DARK);
    gfx_fill(0, PAGE_HEADER_H, GFX_W, PAGE_FOOTER_Y - PAGE_HEADER_H, C_BG);
    gfx_fill(0, PAGE_FOOTER_Y, GFX_W, GFX_H - PAGE_FOOTER_Y, C_BAR);
    gfx_hline(0, PAGE_FOOTER_Y, GFX_W, C_DIVIDER);

    int x = PAGE_LOGO_X;
    quake2logo_draw(x, (PAGE_HEADER_H - 3 - quake2logo_height(LOGO_EMBLEM_SMALL)) / 2, LOGO_EMBLEM_SMALL);
    x += quake2logo_width(LOGO_EMBLEM_SMALL) + 14;
    const int y = (PAGE_HEADER_H - 3 - quake2logo_height(LOGO_FRANK_SMALL)) / 2;
    static const quake2logo_t words[] = {LOGO_FRANK_SMALL, LOGO_QUAKE2_SMALL};
    for (int i = 0; i < 2; i++) {
        quake2logo_draw(x, y, words[i]);
        x += quake2logo_width(words[i]) + 8;
    }

    char right[48];
    snprintf(right, sizeof right, "%s  \xC2\xB7  v%s", board, version);
    text_level_max(9);
    text_draw(&font_small, GFX_W - 24 - text_width(&font_small, right, -1), 31, right, RAMP_CHROME);
    text_level_max(15);
}
