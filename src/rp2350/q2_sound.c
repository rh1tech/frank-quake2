/*
 * frank-quake2 — sound output (SNDDMA_*): the engine mixes 11025 Hz 16-bit
 * stereo into a ring in PSRAM, ahead of the play position, which the output
 * moves like the DMA of a PC's sound card. A timer on core 0 takes the
 * frames about to play, four samples drawn between each two (44.1 kHz), to
 * frank-sdk's output (frank/audio.h): the board's DAC, codec, HAT or PWM, or
 * HDMI. No interrupt of the picture's ever waits on the PSRAM.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdio.h>
#include <string.h>

#include "client/client.h"
#include "client/snd_loc.h"
#include "frank/audio.h"
#include "frank/video.h"
#include "pico/time.h"
#include "q2_cfg.h"
#include "q2_sound.h"

#define RATE 11025
#define RING_FRAMES 4096     /* power of 2: 0.37 s */
#define FEED_US 4000
#define GAIN_SHIFT 1         /* +6 dB: the mix peaks near -12 dBFS */

static uint32_t ring[RING_FRAMES] __attribute__((aligned(4), section(".psram_bss.sound")));   /* L | R << 16 */
static volatile uint32_t play_frame;
static volatile bool is_open, paused;
static int opened_for = -1;
static repeating_timer_t timer;

static inline int gain(int v) {
    v = v * (1 << GAIN_SHIFT);
    return v > 32767 ? 32767 : v < -32768 ? -32768 : v;
}

static bool __not_in_flash_func(feed)(repeating_timer_t *t) {
    (void)t;
    static int l0, r0;
    if (!is_open) return true;
    unsigned room = frank_audio_free() / 4;
    while (room) {
        uint32_t buf[64];
        const unsigned n = room < 16 ? room : 16;
        uint32_t f = play_frame, *d = buf;
        for (unsigned i = 0; i < n; i++) {
            const uint32_t lr = paused ? 0 : ring[f & (RING_FRAMES - 1)];
            const int l = gain((int16_t)lr), r = gain((int16_t)(lr >> 16));
            for (int k = 1; k <= 4; k++)
                *d++ = (uint16_t)(l0 + (l - l0) * k / 4) | (uint32_t)(uint16_t)(r0 + (r - r0) * k / 4) << 16;
            l0 = l, r0 = r;
            if (!paused) f++;
        }
        play_frame = f;
        frank_audio_write(buf, n * 4);
        room -= n;
    }
    return true;
}

static int open_output(bool again) {
    int (*const open)(frank_audio_out_t, uint32_t) = again ? frank_audio_switch : frank_audio_init;
    static const frank_audio_out_t pick[Q2_AUDIO_COUNT] = {FRANK_AUDIO_AUTO, FRANK_AUDIO_HDMI, FRANK_AUDIO_SPEAKER,
                                                           FRANK_AUDIO_HEADPHONES, FRANK_AUDIO_HAT};
    const frank_audio_out_t to = pick[q2_cfg.audio];
    int out = -1;
    if (to == FRANK_AUDIO_HDMI) frank_video_set_dvi(false);
    if (to != FRANK_AUDIO_AUTO && frank_audio_available(to)) out = open(to, RATE * 4);
    if (out < 0) out = open(FRANK_AUDIO_AUTO, RATE * 4);
    if (to != FRANK_AUDIO_HDMI) frank_video_set_dvi(true);
    opened_for = q2_cfg.audio;
    printf("sound: %s\n", out >= 0 ? frank_audio_name() : "no output");
    return out;
}

void q2_sound_reopen(void) {
    if (opened_for < 0 || opened_for == q2_cfg.audio) return;
    is_open = false;             /* the timer is this core's: it is not in the middle */
    is_open = open_output(true) >= 0;
}
void q2_sound_pause(bool on) { paused = on; }

qboolean SNDDMA_Init(void) {
    memset(ring, 0, sizeof ring);
    dma.samplebits = 16;
    dma.speed = RATE;
    dma.channels = 2;
    dma.samples = RING_FRAMES * 2;
    dma.samplepos = 0;
    dma.submission_chunk = 1;
    dma.buffer = (byte *)ring;
    if (opened_for < 0) {
        is_open = open_output(false) >= 0;
        add_repeating_timer_us(-FEED_US, feed, NULL, &timer);
    }
    return is_open;
}
int SNDDMA_GetDMAPos(void) { return dma.samplepos = (int)((play_frame & (RING_FRAMES - 1)) * 2); }
/* the output keeps running (snd_restart calls SNDDMA_Init again) */
void SNDDMA_Shutdown(void) { memset(ring, 0, sizeof ring); }
void SNDDMA_BeginPainting(void) {}
void SNDDMA_Submit(void) {}
