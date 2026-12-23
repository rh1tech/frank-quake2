/*
 * frank-quake2 — the start: the settings, the picture, the card, the menus,
 * the models and skins in flash, then Quake II.
 *
 * Core 0: the game (client, server, game logic, renderer), input, the card,
 * the sound's timer. Core 1: the picture's interrupt and the second half of
 * the renderer's work (q2_port.c). The clocks at power-on, the flash's Quad
 * Enable, the PSRAM and the heap are frank-sdk's (its constructor).
 *
 * SD card: /quake2/baseq2/pak0.pak (pak1, pak2 from the 3.20 patch), optional
 * /quake2/args.txt (more of the command line, e.g. "+map base1").
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "ff.h"
#include "diskio.h"
#include "frank/platform.h"
#include "frank/storage.h"
#include "frank/video.h"
#include "hardware/structs/xip_ctrl.h"
#include "pico/stdlib.h"
#include "q2_assets_flash.h"
#include "q2_cfg.h"
#include "q2_input.h"
#include "q2_platform.h"
#include "q2_ui.h"
#include "quake2.h"
#include "quakegeneric.h"

#define BASEDIR "/quake2"
#define MAX_ARGS 32

void q2_add_commands(void);
extern int64_t parallelWaitUs;

/* ---- over a restart ---- */

static struct {
    uint32_t mark;
    char text[160];
} note __attribute__((section(".uninitialized_data.q2_note")));
#define NOTE_ERROR 0x51325252u

void q2_quit(const char *error) {
    if (error) {
        printf("FATAL: %s\n", error);
        snprintf(note.text, sizeof note.text, "%s", error);
        for (char *s = note.text; *s; s++)
            if (*s < 32) *s = ' ';
        note.mark = NOTE_ERROR;
    }
    stdio_flush();
    frank_reboot_clean(false);
}
void _exit(int code) {
    static char text[48];
    snprintf(text, sizeof text, "The game stopped (exit code %d).", code);
    q2_quit(code ? text : NULL);
}

static bool card_in(void) { return !(disk_initialize(0) & STA_NOINIT); }

/* argv: the defaults, then the words of /quake2/args.txt */
static int build_args(char **argv) {
    static char text[512] __attribute__((section(".psram_bss")));
    int argc = 0;
    argv[argc++] = "quake2";
    argv[argc++] = "+set";
    argv[argc++] = "basedir";
    argv[argc++] = BASEDIR;
    FILE *f = fopen(BASEDIR "/args.txt", "r");
    if (f) {
        size_t n = fread(text, 1, sizeof(text) - 1, f);
        fclose(f);
        text[n] = 0;
        for (char *p = strtok(text, " \t\r\n"); p && argc < MAX_ARGS - 1; p = strtok(NULL, " \t\r\n")) argv[argc++] = p;
        printf("args.txt: %d words\n", argc - 4);
    }
    argv[argc] = NULL;
    return argc;
}

/* how much of core 0's stack has never been written: painted at the start */
extern uint32_t __StackLimit[], __StackTop[];
static void __attribute__((noinline)) paint_stack(void) {
    for (volatile uint32_t *p = __StackLimit; p < (uint32_t *)__builtin_frame_address(0) - 64; ++p) *p = 0x5AFE5AFE;
}
static uint32_t stack_free(void) {
    const uint32_t *p = __StackLimit;
    while (p < __StackTop && *p == 0x5AFE5AFE) ++p;
    return (uint32_t)((uintptr_t)p - (uintptr_t)__StackLimit);
}

/* the console's: what the last seconds took */
static void cmd_perf(const char *a) {
    (void)a;
    static uint32_t t0;
    extern volatile uint32_t core1_busy_us;
    extern int q2_split_share(void);
    const uint32_t now = time_us_32(), took = (now - t0) / 1000;
    const uint32_t acc = xip_ctrl_hw->ctr_acc, hit = xip_ctrl_hw->ctr_hit;
    t0 = now, xip_ctrl_hw->ctr_acc = 0, xip_ctrl_hw->ctr_hit = 0;   /* they stop at their top: a few seconds at most */
    printf("fps %.1f, of %lu ms core 0 waited %lu for core 1, core 1 busy %lu, its share %d/16; XIP %lu k accesses, %lu k misses; "
           "stack never used: core 0 %lu bytes, core 1 %u used\n",
           (double)q2_take_fps(), (unsigned long)took, (unsigned long)(parallelWaitUs / 1000), (unsigned long)(core1_busy_us / 1000),
           q2_split_share(), (unsigned long)(acc / 1000), (unsigned long)((acc - hit) / 1000), (unsigned long)stack_free(),
           frank_core1_stack_used());
    parallelWaitUs = 0, core1_busy_us = 0;
}

int main(void) {
    paint_stack();
    frank_init("FRANK Quake II", FRANK_VERSION);
    const uint32_t mark = note.mark;
    note.mark = 0;
    note.text[sizeof note.text - 1] = 0;

    /* the card first: the settings may change the clocks, which has to
     * happen before the picture and the sound start */
    FRESULT fr = card_in() ? frank_sd_mount() : FR_NOT_READY;
    if (fr == FR_OK && q2_cfg_boot()) {
        f_unmount("");
        fr = frank_sd_mount();
    }
    if (!frank_psram_size()) {
        printf("no PSRAM answered: the game needs it\n");
        for (;;) {
            frank_watchdog_feed();
            frank_console_poll(NULL, NULL);
            sleep_ms(10);
        }
    }
    q2_video_init();
    /* HDMI only when the sound goes to it: the menus are plain DVI too, or a
     * DVI monitor that refuses the data islands shows nothing before the game */
    frank_video_set_dvi(q2_cfg.audio != Q2_AUDIO_HDMI);
    int assets = 0;
    const bool current = fr != FR_OK || q2_assets_check(BASEDIR "/baseq2", BASEDIR "/assets.rebuild", &assets);
    q2_mem_init();
    q2_ui_init();
    q2_input_init();
    frank_console_add("load", cmd_perf, "frames a second and what they took since the last one");
    if (fr != FR_OK)
        q2_ui_error("No SD card", "The SD card did not mount.", "Put in a FAT32 or exFAT card with the game's data in /quake2/baseq2.",
                    "Goes on by itself once the card is in", card_in);
    if (mark == NOTE_ERROR) q2_ui_error("The game stopped", note.text, NULL, "Any key restarts the board", NULL);
    if (f_stat(BASEDIR "/baseq2/pak0.pak", NULL) != FR_OK)
        q2_ui_error("No game data", "Copy pak0.pak, pak1.pak and pak2.pak of Quake II, patched to 3.20,",
                    "into /quake2/baseq2 on the card.", "Any key tries again", NULL);

    q2_ui_start(q2_clocks_reverted ? "Clocks reset: the last start failed" : NULL);
    if (!current) q2_assets_build(BASEDIR "/baseq2", BASEDIR "/assets.rebuild");
    printf("models and skins in flash: %d\n", assets);
    q2_ui_loading();

    static char *argv[MAX_ARGS];
    const int argc = build_args(argv);
    q2_engine_up = true;
    Quake2_Init(argc, argv);
    q2_add_commands();
    q2_input_binds();
    q2_cfg_apply();

    int oldtime = QG_Milliseconds();
    for (;;) {
        q2_input_poll();
        if (q2_ui_frame()) oldtime = QG_Milliseconds() - 1;   /* the menu's time is not the game's */
        int newtime, msec;
        do {
            newtime = QG_Milliseconds();
            msec = newtime - oldtime;
        } while (msec < 1);
        oldtime = newtime;
        Quake2_Frame(msec);
    }
}
