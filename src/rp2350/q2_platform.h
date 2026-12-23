/*
 * frank-quake2 — the RP2350 side of the port (src/rp2350/q2_*.c).
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "q2_mem.h"

/* q2_video.c */
void q2_video_init(void);                      /* and core 1 */
uint8_t *q2_video_backbuffer(void);
uint8_t *q2_video_present(void);               /* the frame is done; the next one's buffer */
void q2_video_set_palette(const uint8_t *rgb); /* the game's: 256 RGB triplets */
const uint8_t *q2_video_rgb(void);
const uint8_t *q2_video_front(void);           /* what is on the screen */
void q2_video_wait_vsync(void);
void q2_video_wait_back(void);
bool q2_video_set_ui(bool on);                 /* the menus' 640x480, through black */
extern volatile uint32_t q2_vsync_count;
extern bool q2_vsync, q2_show_fps;

/* q2_ui.c */
void q2_quit(const char *error) __attribute__((noreturn));

/* q2_port.c */
void q2_core1_launch(void);
float q2_take_fps(void);
