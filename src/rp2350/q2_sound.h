/*
 * frank-quake2 — the sound's output
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdbool.h>
void q2_sound_reopen(void);         /* the output setting has changed */
void q2_sound_pause(bool on);
