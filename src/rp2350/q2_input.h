/*
 * frank-quake2 — the game's input: frank-sdk's keyboards (USB, PS/2), mice
 * and gamepads, and the console's lines, as the engine's keys and moves.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>

void q2_input_init(void);
void q2_input_poll(void);              /* once a frame, before it */
void q2_input_binds(void);             /* once the engine's settings are in: the pad's keys */
bool q2_input_menu_requested(void);    /* F12, a pad's Home, Select and Start together */
void q2_input_swallow(void);           /* after the menu: what is held counts from its release */
void q2_console_poll(void);
const char *q2_pad_name(int button);
