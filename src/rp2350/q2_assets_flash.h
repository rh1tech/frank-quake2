/*
 * frank-quake2 — the models and skins in flash (q2_assets_flash.c)
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdbool.h>
/* Is the image there and made from these paks? Then it is mapped, *n its
 * files (0: this flash has no room for one). False: it has to be built.
 * Works in the C heap: before q2_mem_init. */
bool q2_assets_check(const char *gamedir, const char *rebuild_flag, int *n);
/* Builds it, on the menus' screen, and restarts the board; back only when it failed */
void q2_assets_build(const char *gamedir, const char *rebuild_flag);
