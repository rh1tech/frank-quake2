/*
 * frank-quake2 — the picture, over frank-sdk's frank/video.h, its interrupt on core 1.
 *
 * The software renderer draws 320x240 8-bit frames into two SRAM buffers in
 * turn; a finished one goes up at the next vertical blank with the palette.
 * With two buffers the next frame's is the one still on the screen until
 * then: qg_back_busy tells the renderer to wait for the flip (QG_NEED_BACK)
 * before its first pixel, not here. The menus are 640x480, in the same memory.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdio.h>
#include <string.h>

#include "font6x8.h"
#include "frank/platform.h"
#include "frank/video.h"
#include "hardware/sync.h"
#include "pico/stdlib.h"
#include "q2_platform.h"

static uint8_t *volatile front = q2_block.frame[0];
static uint8_t *volatile pending;      /* from the next blank */
static int back = 1;
static volatile bool ui_on;
static uint8_t rgb_game[256 * 3];
volatile uint32_t q2_vsync_count;
volatile int qg_back_busy;
bool q2_vsync = true;                  /* false: flip at once (tearing, no wait) */
bool q2_show_fps;

static const uint8_t *__not_in_flash_func(row_cb)(uint32_t row) {
    if (ui_on) return row < 480 ? Q2_MENU_SCREEN + row * 640 : NULL;
    return row < Q2_H ? front + row * Q2_W : NULL;
}

static void __not_in_flash_func(vsync_cb)(void) {
    uint8_t *n = pending;
    if (n) {
        front = n;
        __dmb();
        pending = NULL;
    }
    q2_vsync_count++;
}

void q2_video_init(void) {
    frank_video_init();
    frank_video_set_row_callback(row_cb);
    frank_video_set_vsync_callback(vsync_cb);
    q2_core1_launch();
}

void q2_video_wait_vsync(void) {
    const uint32_t n = q2_vsync_count;
    const absolute_time_t until = make_timeout_time_ms(50);
    while (q2_vsync_count == n && !time_reached(until)) tight_loop_contents();
}

uint8_t *q2_video_backbuffer(void) { return q2_block.frame[back]; }
const uint8_t *q2_video_front(void) {
    while (pending) tight_loop_contents();
    return front;
}
const uint8_t *q2_video_rgb(void) { return rgb_game; }

static uint32_t shown, fps10;
static void draw_fps(uint8_t *fb) {
    static uint32_t t0;
    const uint32_t now = time_us_32();
    shown++;
    if (now - t0 >= 1000000) fps10 = (uint32_t)(shown * 10000000ull / (now - t0)), shown = 0, t0 = now;
    if (!q2_show_fps) return;
    char text[12];
    snprintf(text, sizeof text, "%lu.%lu", (unsigned long)(fps10 / 10), (unsigned long)(fps10 % 10));
    for (int pass = 0; pass < 2; pass++) {
        int x = 316 - 6 * (int)strlen(text) + !pass;
        for (const char *s = text; *s; s++, x += 6)
            for (int r = 0; r < 8; r++)
                for (int k = 0; k < 6; k++)
                    if (font6x8[*s - 32][r] & (0x80 >> k)) fb[(r + 4 + !pass) * Q2_W + x + k] = pass ? 15 : 0;
    }
}

uint8_t *q2_video_present(void) {
    uint8_t *done = q2_block.frame[back];
    if (qg_back_busy) q2_video_wait_back();    /* a frame nobody drew into */
    draw_fps(done);
    __dmb();
    if (!q2_vsync) front = done;               /* from its next line on */
    else pending = done, qg_back_busy = 1;
    back ^= 1;
    return q2_block.frame[back];
}

/* the back buffer is off the screen once the pending flip happened */
void q2_video_wait_back(void) {
    while (pending) tight_loop_contents();
    qg_back_busy = 0;
}

void q2_video_set_palette(const uint8_t *rgb) {
    memcpy(rgb_game, rgb, sizeof rgb_game);
    if (!ui_on) frank_video_set_palette(rgb_game, 3);
}

bool q2_video_set_ui(bool on) {
    if (on == ui_on) return true;
    static const uint8_t black[256 * 3];
    q2_video_wait_back();
    frank_video_set_palette(black, 3);
    q2_video_wait_vsync();
    if (!on) memset(&q2_block, 0, sizeof q2_block.frame);
    if (!frank_video_set_mode(on ? 640 : Q2_W, on ? 480 : Q2_H)) return false;
    ui_on = on;
    q2_video_wait_vsync();
    if (!on) frank_video_set_palette(rgb_game, 3);
    return true;
}

#if Q2_VIDEO_PIO
/* the menus' 640x480 on the PIO output: a line's symbols for every colour */
void *R_SurfaceMemory(size_t n);
void *frank_video_hires_memory(size_t n) { return R_SurfaceMemory(n); }
#endif
