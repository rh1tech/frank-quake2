/*
 * frank-quake2 — the engine's variables for the menus (q2_cmds.c), whose files do not see its headers
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
int q2_cvar_get(const char *name, float scale);   /* its value * scale, to the nearest */
void q2_cvar_set(const char *name, float v);
