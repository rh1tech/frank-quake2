/*
 * frank-quake2 — the settings (F12): key=value lines in frank-quake2.ini at the
 * root of the SD card, and the clocks among them.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#pragma once
#include <stdbool.h>
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

/* what a gamepad's buttons do; Start is the game's menu, the D-pad its arrow keys */
enum { Q2_ACT_ATTACK, Q2_ACT_JUMP, Q2_ACT_CROUCH, Q2_ACT_NEXT, Q2_ACT_PREV, Q2_ACT_RUN, Q2_ACT_USE, Q2_ACT_ITEM, Q2_ACT_HELP, Q2_ACTS };
extern const char *const q2_act_id[Q2_ACTS];

/* The game's own settings (volume, brightness, mouse...) are the engine's
 * variables, kept by it in /quake2/baseq2/config.cfg: the menus change those. */
typedef struct {
    int cpu_mhz;            /* 378, 504 */
    int psram_mhz;          /* the PSRAM's top speed: 66 (safe) .. the board's */
    int flash_mhz;          /* the flash's, the same */
    int vsync;              /* a frame goes up at the blank; 0: at once, torn */
    int textures;           /* the world's sharpest mip level: 0 the full texture, 1 half, 2 a quarter */
    int show_fps;
    int audio;              /* the sound output, Q2_AUDIO_* */
    int stick_speed;        /* the look's, 1..10 */
    int stick_invert;
    int welcome;            /* the welcome screen at boot */
    int pad[Q2_ACTS];       /* a gamepad's button (a FRANK_PAD_* bit's number), -1: none */
} q2_cfg_t;

/* the sound output (frank-sdk): auto (a HAT, the DAC or PWM, as it finds
 * them; plain DVI in the HDMI cable), HDMI, or a codec's */
enum { Q2_AUDIO_AUTO, Q2_AUDIO_HDMI, Q2_AUDIO_SPEAKER, Q2_AUDIO_HEADPHONES, Q2_AUDIO_HAT, Q2_AUDIO_COUNT };

extern q2_cfg_t q2_cfg;
extern bool q2_clocks_reverted;       /* the last start with the chosen clocks failed */

#define Q2_CPU_DEFAULT 504
#define Q2_MEM_SAFE 66

/* read; the clocks put to work (true: mount the SD card again) */
bool q2_cfg_boot(void);
void q2_cfg_default_clocks(void);
int q2_cfg_fit_cpu(int mhz);           /* a clock this picture takes */
int q2_cfg_psram_top(void), q2_cfg_flash_top(void);
void q2_cfg_dvi_check(void);          /* DEL at power-on: the defaults back, saved */
void q2_cfg_boot_ok(void);            /* the menus are up: the clocks are proven */
bool q2_cfg_save(void);
void q2_cfg_apply(void);              /* the settings that take at once */
void q2_cfg_default_pad(void);
void q2_engine_apply(void);            /* q2_cmds.c: those the engine keeps */
#ifdef __cplusplus
}
#endif
