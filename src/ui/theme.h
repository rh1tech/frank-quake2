/*
 * frank-quake2 — the menus' colours and palette layout, after the
 * game's: brown leather, steel, and the rust-red of the II for what is chosen.
 *
 *   0..15    flat colours
 *   16..127  seven 16-step ramps for anti-aliased text and shapes, each from
 *            the colour it is drawn on to its own
 *   128..143 the header and footer ramp (bar -> white): never faded
 *   144..231 a picture (a game's title screen, the paused game): 88 colours
 *   232..255 the logo (quake2logo.h): on every page
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdint.h>

#define C_BG        0
#define C_BAR       1
#define C_CARD      2
#define C_DIVIDER   3
#define C_ACCENT    4
#define C_ACCENT_DARK 5
#define C_WHITE     6
#define C_BLACK     7
#define C_GREY      8   /* steel, light */
#define C_GREY_MID  9
#define C_GREY_DARK 10  /* steel, dark */
#define C_SEL       11  /* a chosen row */
#define C_GOLD      12
#define C_SEL_DIM   13  /* a chosen row when its list is not the one in use */
#define C_GOLD_DARK 14  /* the folder icon's outline */
#define C_SPARE1    15

#define RAMP_TEXT   16  /* page -> text */
#define RAMP_MUTED  32  /* page -> secondary text */
#define RAMP_ACCENT 48  /* page -> the rust-red */
#define RAMP_SHADOW 64  /* page -> black */
#define RAMP_CARD   80  /* page -> card */
#define RAMP_ONCARD 96  /* card -> text */
#define RAMP_ONSEL  112 /* chosen row -> its text */
#define RAMP_CHROME 128 /* bar -> white */

#define ART_BASE    144
#define ART_COLORS  88
#define LOGO_BASE   232
#define LOGO_COLORS 24

#define RGB_PAGE      0x18100CU
#define RGB_BAR       0x080808U
#define RGB_CARD      0x282018U
#define RGB_DIVIDER   0x443A30U
#define RGB_TEXT      0xE4E0D4U
#define RGB_MUTED     0xA8A090U
#define RGB_ACCENT    0xC84820U
#define RGB_ACCENT_DARK 0x581808U
#define RGB_ONSEL     0xFFF4E8U
#define RGB_GREY      0x98958AU
#define RGB_GREY_MID  0x504C44U
#define RGB_GREY_DARK 0x26231FU
#define RGB_SEL       RGB_ACCENT    /* the accent ramp draws the chosen row */
#define RGB_SEL_DIM   0x403020U
#define RGB_GOLD      0xC8B070U
#define RGB_GOLD_DARK 0x5C4A20U
#define RGB_SHADOW    0x000000U

/* The menus' palette into pal_master (the art entries left alone) */
void theme_load_palette(void);
