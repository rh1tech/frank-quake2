/*
 * frank-quake2 — the logo: the horned II, and FRANK and QUAKE II embossed on
 * dog tags, after the game's title and menus (tools/mklogo.py).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdbool.h>

typedef enum {
    LOGO_EMBLEM_BIG, LOGO_QUAKE2_BIG, LOGO_FRANK_BIG,
    LOGO_EMBLEM_SMALL, LOGO_FRANK_SMALL, LOGO_QUAKE2_SMALL
} quake2logo_t;

/* the logo's entries; the big ones' own, finer ones are in the picture's
 * (ART_BASE): only for the welcome screen */
void quake2logo_palette(void);
void quake2logo_palette_big(void);
int quake2logo_width(quake2logo_t which);
int quake2logo_height(quake2logo_t which);
/* with its top left at x, y, into the current target (gfx.h) */
void quake2logo_draw(int x, int y, quake2logo_t which);
bool quake2logo_solid(quake2logo_t which, int x, int y);
