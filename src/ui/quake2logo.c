/*
 * frank-quake2 — the logo (see quake2logo.h)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "quake2logo.h"

#include <stdint.h>

#include "fonts/logo_pixels.h"
#include "gfx.h"
#include "palette.h"
#include "theme.h"

#define RAMPS 2
#define FINE 28     /* tones of each, in the picture's entries (the other 32: the leather) */
#define COARSE 12   /* and in the logo's */

static const uint32_t stops[RAMPS][5] = {
    {0x040404, 0x24231F, 0x57554E, 0x98958A, 0xE8E4D4},   /* the tags' steel */
    {0x050100, 0x300C08, 0x581C14, 0x884030, 0xC88C78},
};

static void ramps(int base, int tones) {
    for (int r = 0; r < RAMPS; r++)
        for (int i = 0; i < tones; i++) {
            const int pos = i * 4 * 256 / (tones - 1), k = pos >> 8;
            pal_set(base + r * tones + i, k >= 4 ? stops[r][4] : pal_mix(stops[r][k], stops[r][k + 1], pos & 255));
        }
}
void quake2logo_palette(void) { ramps(LOGO_BASE, COARSE); }
void quake2logo_palette_big(void) { ramps(ART_BASE, FINE); }

static const struct {
    const uint8_t *px;
    int w, h;
} logos[] = {
    [LOGO_EMBLEM_BIG] = {emblem_big_px, EMBLEM_BIG_W, EMBLEM_BIG_H},
    [LOGO_QUAKE2_BIG] = {quake2_big_px, QUAKE2_BIG_W, QUAKE2_BIG_H},
    [LOGO_FRANK_BIG] = {frank_big_px, FRANK_BIG_W, FRANK_BIG_H},
    [LOGO_EMBLEM_SMALL] = {emblem_small_px, EMBLEM_SMALL_W, EMBLEM_SMALL_H},
    [LOGO_FRANK_SMALL] = {frank_small_px, FRANK_SMALL_W, FRANK_SMALL_H},
    [LOGO_QUAKE2_SMALL] = {quake2_small_px, QUAKE2_SMALL_W, QUAKE2_SMALL_H},
};

int quake2logo_width(quake2logo_t l) { return logos[l].w; }
int quake2logo_height(quake2logo_t l) { return logos[l].h; }

void quake2logo_draw(int x0, int y0, quake2logo_t l) {
    uint8_t *fb = gfx_target_buf();
    const int w = logos[l].w;
    const int base = l <= LOGO_FRANK_BIG ? ART_BASE : LOGO_BASE, tones = l <= LOGO_FRANK_BIG ? FINE : COARSE;
    for (int y = 0; y < logos[l].h; y++) {
        if ((unsigned)(y0 + y) >= GFX_H) continue;
        for (int x = 0; x < w; x++) {
            const int v = logos[l].px[y * w + x] - 1;
            if (v < 0 || (unsigned)(x0 + x) >= GFX_W) continue;
            fb[(y0 + y) * GFX_W + x0 + x] = (uint8_t)(base + (v >> 5) * tones + ((v & 31) * (tones - 1) + 15) / 31);
        }
    }
}
bool quake2logo_solid(quake2logo_t l, int x, int y) { return logos[l].px[y * logos[l].w + x] != 0; }
