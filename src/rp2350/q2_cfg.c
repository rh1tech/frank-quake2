/*
 * frank-quake2 — the firmware's own settings (see q2_cfg.h): plain
 * key=value lines in frank-quake2.ini at the root of the SD card.
 *
 * The clocks: the image starts at the safe ones, FRANK_CPU_MHZ (378, 504
 * where the picture takes nothing else) / 66 / 66 MHz; the settings' (504 and
 * the board's top memory speeds by default) are put to work here, before the
 * picture and the sound start, and the PSRAM is tested at them. A clock that does not work must not lock
 * the board out: while a start with them is on trial, watchdog scratch 3
 * says so and the watchdog is short; the menus coming up end the trial. A
 * start that hangs or crashes before then comes back with the mark set, and
 * they go to their safe speeds, as after a failed PSRAM test. DEL held
 * at power-on (frank-sdk: DVI) puts the sound back on the board's output and
 * the clocks back to their defaults.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include "q2_cfg.h"

#include "ff.h"
#include "q2_platform.h"
#include "q2_sound.h"
#include "frank/audio.h"
#include "frank/input.h"
#include "frank/platform.h"
#include "pico/stdlib.h"
#include "hardware/clocks.h"
#include "hardware/vreg.h"
#include "hardware/watchdog.h"
#include "hardware/xip_cache.h"
#include "frank/psram.h"
#include "frank/video.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define INI_PATH "/frank-quake2.ini"

q2_cfg_t q2_cfg;
bool q2_clocks_reverted;

static bool guard_armed;

static const char *const audio_names[Q2_AUDIO_COUNT] = {"auto", "hdmi", "speaker", "headphones", "hat"};

static const char *const texture_names[3] = {"full", "half", "quarter"};

/* the settings: their names in the ini, their limits, their defaults; those
 * with names for their values */
static const struct { const char *name; int *var; int lo, hi, def; const char *const *names; } items[] = {
    {"cpu_mhz", &q2_cfg.cpu_mhz, 378, 504, Q2_CPU_DEFAULT},
    {"psram_mhz", &q2_cfg.psram_mhz, 0, 200, 0},
    {"flash_mhz", &q2_cfg.flash_mhz, 0, 200, 0},
    {"vsync", &q2_cfg.vsync, 0, 1, 1},
    {"textures", &q2_cfg.textures, 0, 2, 1, texture_names},
    {"show_fps", &q2_cfg.show_fps, 0, 1, 0},
    {"audio", &q2_cfg.audio, 0, Q2_AUDIO_COUNT - 1, 0, audio_names},
    {"stick_speed", &q2_cfg.stick_speed, 1, 10, 5},
    {"stick_invert", &q2_cfg.stick_invert, 0, 1, 0},
    {"welcome", &q2_cfg.welcome, 0, 1, 1},
};
#define ITEMS (sizeof items / sizeof items[0])

#define BIT_OF(m) ((int8_t)__builtin_ctz(m))
const char *const q2_act_id[Q2_ACTS] = {"attack", "jump", "crouch", "next", "prev", "run", "use", "item", "help"};
static const int8_t def_pad[Q2_ACTS] = {BIT_OF(FRANK_PAD_R2), BIT_OF(FRANK_PAD_SOUTH), BIT_OF(FRANK_PAD_EAST), BIT_OF(FRANK_PAD_R1),
                                        BIT_OF(FRANK_PAD_L1), BIT_OF(FRANK_PAD_L2), BIT_OF(FRANK_PAD_WEST), BIT_OF(FRANK_PAD_NORTH),
                                        BIT_OF(FRANK_PAD_SELECT)};

void q2_cfg_default_pad(void) {
    for (int i = 0; i < Q2_ACTS; i++) q2_cfg.pad[i] = def_pad[i];
}

static void read_binding(const char *name, const char *v) {   /* "pad_fire", "5" */
    for (int i = 0; i < Q2_ACTS; i++)
        if (!strcmp(name + 4, q2_act_id[i])) q2_cfg.pad[i] = atoi(v) >= 0 && atoi(v) < BIT_OF(FRANK_PAD_HOME) ? atoi(v) : -1;
}

static void load(void) {
    for (unsigned k = 0; k < ITEMS; k++) *items[k].var = items[k].def;
    q2_cfg_default_clocks();
    q2_cfg_default_pad();
    FIL f;
    if (f_open(&f, INI_PATH, FA_READ) != FR_OK) return;
    char line[96];
    while (f_gets(line, sizeof line, &f)) {
        char *v = strchr(line, '=');
        if (!v) continue;
        *v++ = 0;
        v[strcspn(v, "\r\n")] = 0;
        if (!strncmp(line, "pad_", 4)) {
            read_binding(line, v);
            continue;
        }
        for (unsigned k = 0; k < ITEMS; k++) {
            if (strcmp(line, items[k].name)) continue;
            int n = atoi(v);
            if (items[k].names) {
                n = items[k].def;
                for (int i = items[k].lo; i <= items[k].hi; i++)
                    if (!strcmp(v, items[k].names[i])) n = i;
            }
            *items[k].var = n < items[k].lo ? items[k].lo : n > items[k].hi ? items[k].hi : n;
        }
    }
    f_close(&f);
}

static bool write(void) {
    FIL f;
    if (f_open(&f, INI_PATH, FA_WRITE | FA_CREATE_ALWAYS) != FR_OK) return false;
    for (unsigned k = 0; k < ITEMS; k++) {
        const int v = *items[k].var;
        if (items[k].names) f_printf(&f, "%s=%s\n", items[k].name, items[k].names[v]);
        else f_printf(&f, "%s=%d\n", items[k].name, v);
    }
    for (int i = 0; i < Q2_ACTS; i++) f_printf(&f, "pad_%s=%d\n", q2_act_id[i], q2_cfg.pad[i]);
    return f_close(&f) == FR_OK;
}

bool q2_cfg_save(void) { return write(); }

// the memories' tops: the board file's (its tuned speeds), 133 / 66 without
int q2_cfg_psram_top(void) {
#ifdef FRANK_BOARD_PSRAM_MHZ
    return FRANK_BOARD_PSRAM_MHZ;
#else
    return 133;
#endif
}
int q2_cfg_flash_top(void) {
#ifdef FRANK_BOARD_FLASH_MHZ
    return FRANK_BOARD_FLASH_MHZ;
#else
    return 66;
#endif
}

/* PIO HDMI takes 504 only; anything else 378 or 504 */
int q2_cfg_fit_cpu(int mhz) {
#if QUAKE2_CPU_FIXED
    (void)mhz;
    return FRANK_CPU_MHZ;
#else
    return mhz < 441 ? 378 : 504;
#endif
}

void q2_cfg_default_clocks(void) {
    q2_cfg.cpu_mhz = q2_cfg_fit_cpu(Q2_CPU_DEFAULT);
    q2_cfg.psram_mhz = q2_cfg_psram_top();   // the game lives there: every MHz counts
    q2_cfg.flash_mhz = q2_cfg_flash_top();
}

static void safe_clocks(void) {
    q2_cfg.cpu_mhz = q2_cfg_fit_cpu(378);
    q2_cfg.psram_mhz = q2_cfg.flash_mhz = Q2_MEM_SAFE;
}

// frank-sdk sets voltage, flash timing and the clock in a safe order; the
// board file's flash read delay at its own clock and flash speed, the rule's
// at any other
static void set_clocks(int cpu, int psram, int flash) {
    const unsigned v = cpu >= 444 ? VREG_VOLTAGE_1_60 : VREG_VOLTAGE_1_50;
    int rx = -1;
#if defined(FRANK_BOARD_FLASH_RXDELAY) && defined(FRANK_BOARD_FLASH_MHZ)
    if (cpu == FRANK_BOARD_CPU_MHZ && flash >= FRANK_BOARD_FLASH_MHZ) rx = FRANK_BOARD_FLASH_RXDELAY;
#endif
    xip_cache_clean_all();   // nothing written back to the PSRAM at the new timing but new data
    if (!frank_clocks_apply((unsigned)cpu, v, (unsigned)flash, rx)) printf("clocks: %d MHz cannot be made\n", cpu);
    frank_psram_retime((unsigned)psram);
    frank_console_reclock();
}

// a pattern and its inverse over a block of the PSRAM, past the cache
#define TEST_BYTES (256u * 1024u)
static bool psram_test(void) {
    uint32_t *buf = frank_psram_malloc(TEST_BYTES);
    if (!buf) return true;   // nothing to test with
    volatile uint32_t *u = (volatile uint32_t *)((uintptr_t)buf - FRANK_PSRAM_BASE + FRANK_PSRAM_NOCACHE);
    bool ok = true;
    for (uint32_t inv = 0; inv < 2 && ok; inv++) {
        for (unsigned i = 0; i < TEST_BYTES / 4; i++) u[i] = (i * 0x9E3779B9u + 0x5A5A0F0Fu) ^ -inv;
        for (unsigned i = 0; i < TEST_BYTES / 4 && ok; i++) ok = u[i] == ((i * 0x9E3779B9u + 0x5A5A0F0Fu) ^ -inv);
    }
    xip_cache_invalidate_range((uintptr_t)buf - XIP_BASE, TEST_BYTES);
    free(buf);
    return ok;
}

// watchdog scratch 3 (frank-sdk keeps 0, 5 and 6): a start on trial
#define SCRATCH 3
#define TRYING 0x51320001u   // "Q2"


// a restart that was asked for (the console's, picotool's by it) is no hang,
// whenever it comes (linked with --wrap)
void __real_frank_reboot_clean(bool bootsel);
void __wrap_frank_reboot_clean(bool bootsel) {
    watchdog_hw->scratch[SCRATCH] = 0;
    __real_frank_reboot_clean(bootsel);
}

// "~C audio auto|hdmi|speaker|headphones|hat~": the sound output from the
// next start, saved (the bench)
static void cmd_audio(const char *args) {
    int k = 0;
    while (k < Q2_AUDIO_COUNT && strcmp(args, audio_names[k])) k++;
    if (!strcmp(args, "analog")) k = Q2_AUDIO_AUTO;
    if (k == Q2_AUDIO_COUNT) {
        printf("audio: %s (audio auto|hdmi|speaker|headphones|hat)\n", audio_names[q2_cfg.audio]);
        return;
    }
    q2_cfg.audio = k;
    printf("audio: %s from the next start, %s\n", audio_names[k], write() ? "saved" : "NOT saved");
}

// the bench, without a keyboard or a board that hangs: "~C dvi~" is DEL at
// power-on (frank-sdk's forced DVI); "~C hang~" restarts as a start that
// hung at the chosen clocks would
static void cmd_dvi(const char *a) {
    (void)a;
    frank_video_force_dvi();
}
static void cmd_hang(const char *a) {
    (void)a;
    printf("hang: restarting with the trial mark set\n");
    watchdog_hw->scratch[SCRATCH] = TRYING;
    __real_frank_reboot_clean(false);
}

/* "cfg NAME VALUE [save]": a setting as in the ini, now; saved with a restart */
static void cmd_cfg(const char *a) {
    char name[20], what[8] = "";
    int v;
    if (sscanf(a, "%19s %d %7s", name, &v, what) < 2) return;
    for (unsigned k = 0; k < ITEMS; k++)
        if (!strcmp(name, items[k].name)) *items[k].var = v < items[k].lo ? items[k].lo : v > items[k].hi ? items[k].hi : v;
    if (!strcmp(what, "save")) {
        write();
        frank_reboot_clean(false);
    }
    q2_cfg_apply();
}

bool q2_cfg_boot(void) {
    const uint32_t mark = watchdog_hw->scratch[SCRATCH];
    watchdog_hw->scratch[SCRATCH] = 0;
    load();
    frank_console_add("cfg", cmd_cfg, "NAME VALUE [save]: a setting of frank-quake2.ini, now; saved, with a restart");
    frank_console_add("audio", cmd_audio, "auto|hdmi|speaker|headphones|hat: the sound output from the next start (saved)");
    frank_console_add("dvi", cmd_dvi, "as DEL held at power-on: DVI, the sound and clocks to their defaults (saved)");
    frank_console_add("hang", cmd_hang, "restart as a start that hung at the chosen clocks (the bench)");
    q2_cfg.cpu_mhz = q2_cfg_fit_cpu(q2_cfg.cpu_mhz);
    if (q2_cfg.psram_mhz > q2_cfg_psram_top()) q2_cfg.psram_mhz = q2_cfg_psram_top();
    if (q2_cfg.flash_mhz > q2_cfg_flash_top()) q2_cfg.flash_mhz = q2_cfg_flash_top();
    if (mark == TRYING) {
        printf("clocks: the last start at %d / %d / %d MHz did not finish: back to %d / %d / %d\n", q2_cfg.cpu_mhz,
               q2_cfg.psram_mhz, q2_cfg.flash_mhz, q2_cfg_fit_cpu(378), Q2_MEM_SAFE, Q2_MEM_SAFE);
        safe_clocks();
        q2_clocks_reverted = true;
        write();
    }
    watchdog_hw->scratch[SCRATCH] = TRYING;   // a hang from here: the safe clocks next time
    frank_watchdog_start(8000);
    guard_armed = true;
    set_clocks(q2_cfg.cpu_mhz, q2_cfg.psram_mhz, q2_cfg.flash_mhz);
    if (!psram_test()) {
        printf("clocks: the PSRAM failed its test at %d MHz: back to %d / %d / %d\n", q2_cfg.psram_mhz,
               q2_cfg_fit_cpu(378), Q2_MEM_SAFE, Q2_MEM_SAFE);
        set_clocks(q2_cfg_fit_cpu(378), Q2_MEM_SAFE, Q2_MEM_SAFE);
        safe_clocks();
        q2_clocks_reverted = true;
        write();
    }
    printf("clocks: %lu / %d / %d MHz (CPU / PSRAM / flash at most)\n", (unsigned long)(clock_get_hz(clk_sys) / 1000000),
           q2_cfg.psram_mhz, q2_cfg.flash_mhz);
    return true;   // the SD card's SPI clock moved: mount it again
}

// DEL held at power-on (frank-sdk forced DVI): the sound on the board's
// output and the clocks at their defaults from the next start, saved, so the
// next boots start in DVI too
void q2_cfg_dvi_check(void) {
    static bool done;
    if (done || !frank_video_dvi_forced()) return;
    done = true;
    q2_cfg.audio = Q2_AUDIO_AUTO;
    q2_cfg_default_clocks();
    printf("DEL at power-on: DVI, the sound on the board's output, the clocks %d / %d / %d MHz: %s\n", q2_cfg.cpu_mhz,
           q2_cfg.psram_mhz, q2_cfg.flash_mhz, write() ? "saved" : "NOT saved");
}

void q2_cfg_boot_ok(void) {
    frank_boot_ok();  // frank-sdk's boot guard: this boot counts as good
    if (!guard_armed) return;
    guard_armed = false;
    watchdog_hw->scratch[SCRATCH] = 0;   // the clocks work
    frank_watchdog_start(16000);  // the platform's period again
}

void q2_cfg_apply(void) {
    q2_vsync = q2_cfg.vsync;
    q2_show_fps = q2_cfg.show_fps;
    if (q2_engine_up) q2_engine_apply();
}
