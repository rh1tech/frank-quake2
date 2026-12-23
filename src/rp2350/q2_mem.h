/*
 * frank-quake2 — the big SRAM block: the two frames and the z-buffer, whose
 * 307200 bytes are the menus' 640x480 screen while the game stands still;
 * and the menus' own memory, out of the engine's arena.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define Q2_W 320
#define Q2_H 240

typedef struct {
    uint8_t frame[2][Q2_W * Q2_H];
    uint16_t z[Q2_W * Q2_H];
} q2_block_t;
extern q2_block_t q2_block;
#define Q2_MENU_SCREEN ((uint8_t *)&q2_block)

void q2_mem_init(void);         /* the engine's arena: before the menus */
void q2_mem_lend(bool on);      /* to the C heap for a while (the flash image's builder), and back */
extern bool q2_engine_up;       /* the engine's settings exist */

/* the menus' two off-screen pictures and the paused game's, out of the
 * engine's arena (over a game the sounds and textures not in use go, or a
 * part of the arena goes to the card for the time) */
bool q2_menu_memory(bool take);
extern uint8_t *q2_menu_shot;   /* 320x240; only over a paused game */
