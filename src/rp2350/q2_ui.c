/*
 * frank-quake2 — the menus in the firmware's flow (see q2_ui.h), and the
 * settings they show.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "q2_ui.h"

#include <stdio.h>
#include <string.h>

#include "frank/audio.h"
#include "frank/input.h"
#include "frank/platform.h"
#include "frank/video.h"
#include "q2_cfg.h"
#include "q2_input.h"
#include "q2_engine.h"
#include "q2_platform.h"
#include "q2_sound.h"
#include "hardware/clocks.h"
#include "hardware/structs/qmi.h"
#include "pico/stdlib.h"
#include "ui/ingame.h"
#include "ui/page.h"
#include "ui/settings_ui.h"
#include "ui/ui_core.h"
#include "ui/welcome.h"

#define BOARD FRANK_BOARD_ID
#define COUNT(a) ((int)(sizeof(a) / sizeof((a)[0])))

/* ---- the firmware's own settings ---- */

#define APPLIED(name) \
    static int get_##name(void) { return q2_cfg.name; } \
    static void set_##name(int v) { q2_cfg.name = v; q2_cfg_apply(); }
APPLIED(vsync)
APPLIED(textures)
APPLIED(show_fps)

/* the engine's: there while a game or its demos run */
static bool in_engine(void) { return q2_engine_up; }
#define CVAR(fn, name, scale) \
    static int get_##fn(void) { return q2_cvar_get(name, scale); } \
    static void set_##fn(int v) { q2_cvar_set(name, (float)v / (scale)); }
CVAR(volume, "s_volume", 10.0f)
CVAR(size, "viewsize", 0.1f)
CVAR(crosshair, "crosshair", 1.0f)
CVAR(hand, "hand", 1.0f)
CVAR(run, "cl_run", 1.0f)
CVAR(mouse, "sensitivity", 2.0f)
static int get_bright(void) { return 14 - q2_cvar_get("vid_gamma", 10.0f); }
static void set_bright(int v) { q2_cvar_set("vid_gamma", (float)(14 - v) / 10.0f); }
static int get_invert(void) { return q2_cvar_get("m_pitch", 1000.0f) < 0; }
static void set_invert(int v) { q2_cvar_set("m_pitch", v ? -0.022f : 0.022f); }

static const int cpu_mhz[] = {378, 504};
static int get_cpu(void) { return q2_cfg.cpu_mhz >= 504; }
static void set_cpu(int v) { q2_cfg.cpu_mhz = cpu_mhz[v]; }
static bool cpu_free(void) { return !QUAKE2_CPU_FIXED; }
static const int mem_mhz[] = {66, 84, 100, 126, 168};
static int index_of(const int *a, int n, int v) {
    for (int i = 0; i < n; i++)
        if (a[i] == v) return i;
    return n - 1;
}
static int get_psram(void) { return index_of(mem_mhz, 5, q2_cfg.psram_mhz); }
static void set_psram(int v) { q2_cfg.psram_mhz = mem_mhz[v]; }
static bool psram_ok(int v) { return mem_mhz[v] <= q2_cfg_psram_top(); }
static int get_flash(void) { return index_of(mem_mhz, 5, q2_cfg.flash_mhz); }
static void set_flash(int v) { q2_cfg.flash_mhz = mem_mhz[v]; }
static bool flash_ok(int v) { return mem_mhz[v] <= q2_cfg_flash_top(); }
static void reset_clocks(void) { q2_cfg_default_clocks(); }
static void set_audio(int v) { q2_cfg.audio = v; }
/* the outputs this board has. The HAT by its board file, not by asking the
 * bus: its I2C pins may be the PS/2 port (Z0), probed while it runs. */
static bool audio_ok(int v) {
    switch (v) {
    case Q2_AUDIO_AUTO: return true;
    case Q2_AUDIO_HDMI: return frank_audio_available(FRANK_AUDIO_HDMI);
    case Q2_AUDIO_SPEAKER: return frank_audio_available(FRANK_AUDIO_SPEAKER);
    case Q2_AUDIO_HEADPHONES: return frank_audio_available(FRANK_AUDIO_HEADPHONES);
#ifdef FRANK_HAS_AUDIO_HAT
    case Q2_AUDIO_HAT: return true;
#endif
    default: return false;
    }
}
/* an output this board has not (the card's ini written by another) shows as AUTO, which is what plays; the ini
 * keeps it until another is chosen */
static int get_audio(void) { return audio_ok(q2_cfg.audio) ? q2_cfg.audio : Q2_AUDIO_AUTO; }
static const char *version_text(void) {
    static char buf[48];
    snprintf(buf, sizeof buf, "v%s  \xC2\xB7  %s", FRANK_VERSION, BOARD);
    return buf;
}
static const char *clocks_text(void) {
    static char buf[48];
    const unsigned sys = (unsigned)(clock_get_hz(clk_sys) / 1000000);
    const unsigned m1 = (qmi_hw->m[1].timing & QMI_M1_TIMING_CLKDIV_BITS) >> QMI_M1_TIMING_CLKDIV_LSB;
    const unsigned m0 = (qmi_hw->m[0].timing & QMI_M0_TIMING_CLKDIV_BITS) >> QMI_M0_TIMING_CLKDIV_LSB;
    snprintf(buf, sizeof buf, "%u / %u / %u MHz", sys, m1 ? sys / m1 : 0, m0 ? sys / m0 : 0);
    return buf;
}

/* ---- the items ---- */

static const char *const audio_opts[] = {"Board", "HDMI", "Speaker", "Headphones", "HAT"};
static const char *const mem_opts[] = {"66 MHz", "84 MHz", "100 MHz", "126 MHz", "168 MHz"};
static const char *const cpu_opts[] = {"378 MHz", "504 MHz"};
static const char *const texture_opts[] = {"Fine", "Normal", "Fast"};
static const char *const cross_opts[] = {"Off", "Cross", "Dot", "Angle"};
static const char *const hand_opts[] = {"Right", "Left", "Centre"};

#define CLOCK_HELP " From the next start; one that hangs comes back at the safe clocks."

static const si_item_t picture[] = {
    {"Textures", SI_RADIO, 0, 2, texture_opts, .get = get_textures, .set = set_textures,
     .help = "How sharp the walls and floors near you are. Fast: a tenth more frames a second. Fine: fewer, and more of the memory; all of it from the next level."},
    {"V-Sync", SI_BOOL, .get = get_vsync, .set = set_vsync, .help = "Off: a frame is shown at once, a few percent faster, but the picture tears."},
    {"FPS counter", SI_BOOL, .get = get_show_fps, .set = set_show_fps, .help = "Frames a second, top right."},
    {"Brightness", SI_INT, 1, 9, .visible = in_engine, .get = get_bright, .set = set_bright, .help = "The game's own. 4: as it was drawn."},
    {"View size", SI_INT, 4, 10, .visible = in_engine, .get = get_size, .set = set_size, .help = "A smaller view is faster. The - and = keys change it too."},
    {"Crosshair", SI_RADIO, 0, 3, cross_opts, .visible = in_engine, .get = get_crosshair, .set = set_crosshair, .help = "In the middle of the view."},
    {"Weapon hand", SI_RADIO, 0, 2, hand_opts, .visible = in_engine, .get = get_hand, .set = set_hand, .help = "Where the weapon is held. Centre: it is not drawn."},
};

static const si_item_t sound[] = {
    {"Output", SI_RADIO, 0, 4, audio_opts, NULL, audio_ok, .get = get_audio, .set = set_audio,
     .help = "Board: its DAC, a HAT or PWM (the picture plain DVI). HDMI: in the cable. Speaker, Headphones: the "
             "board's codec. From leaving the menu. DEL held at power-on: Board."},
    {"Volume", SI_INT, 0, 10, .visible = in_engine, .get = get_volume, .set = set_volume, .help = "The game's own effects volume."},
};

static void pad_default(void) { q2_cfg_default_pad(); }
#define PAD(i, label, what) {label, SI_PAD, .var = &q2_cfg.pad[i], .help = what " Enter or A, then the new button. Home, or Select and Start together: this menu."}
static const si_item_t controls[] = {
    {"Mouse speed", SI_INT, 1, 22, .visible = in_engine, .get = get_mouse, .set = set_mouse, .help = "How fast the mouse turns you. The keys are in the game's own menu: Options, customize controls."},
    {"Invert mouse", SI_BOOL, .visible = in_engine, .get = get_invert, .set = set_invert, .help = "On: the mouse forward looks down."},
    {"Always run", SI_BOOL, .visible = in_engine, .get = get_run, .set = set_run, .help = "Shift then walks."},
    {"Stick speed", SI_INT, 1, 10, .var = &q2_cfg.stick_speed, .help = "How fast a gamepad's right stick turns you. The left one moves."},
    {"Invert stick", SI_BOOL, .var = &q2_cfg.stick_invert, .help = "On: the right stick forward looks down."},
    PAD(Q2_ACT_ATTACK, "Pad: attack", "Fire."),
    PAD(Q2_ACT_JUMP, "Pad: jump", "Jump, swim up."),
    PAD(Q2_ACT_CROUCH, "Pad: crouch", "Crouch, swim down."),
    PAD(Q2_ACT_NEXT, "Pad: next weapon", "The next weapon you have."),
    PAD(Q2_ACT_PREV, "Pad: last weapon", "The one before."),
    PAD(Q2_ACT_RUN, "Pad: run", "Run while held (walk, with Always run)."),
    PAD(Q2_ACT_USE, "Pad: use item", "The item chosen, at the foot of the screen."),
    PAD(Q2_ACT_ITEM, "Pad: next item", "Choose the next item."),
    PAD(Q2_ACT_HELP, "Pad: objectives", "The field computer (F1)."),
    {"Default buttons", SI_ACTION, .run = pad_default, .help = "R2 attack, A jump, B crouch, R1 and L1 weapons, L2 run, X use, Y item, Select objectives."},
};

static const si_item_t system_items[] = {
    {"CPU clock", SI_RADIO, 0, 1, cpu_opts, .visible = cpu_free, .get = get_cpu, .set = set_cpu,
     .help = "504 MHz by default. 378: cooler, and slower." CLOCK_HELP},
    {"PSRAM clock", SI_RADIO, 0, 4, mem_opts, NULL, psram_ok, .get = get_psram, .set = set_psram,
     .help = "At most: the game's memory (the board's top by default)." CLOCK_HELP},
    {"Flash clock", SI_RADIO, 0, 4, mem_opts, NULL, flash_ok, .get = get_flash, .set = set_flash,
     .help = "At most: the firmware's memory (the board's top by default)." CLOCK_HELP},
    {"Default clocks", SI_ACTION, .run = reset_clocks, .help = "504 MHz and the board's own memory speeds, from the next start."},
    {"Welcome screen", SI_BOOL, .var = &q2_cfg.welcome, .help = "Shown when the board starts."},
    {"Clocks now", SI_INFO, .text = clocks_text, .help = "CPU, PSRAM and flash, as they run."},
    {"Version", SI_INFO, .text = version_text, .help = "FRANK Quake II: id Software's Quake II on the RP2350. rh1.tech"},
};

static const si_cat_t cats[] = {
    {"Picture", picture, COUNT(picture), NULL},
    {"Sound", sound, COUNT(sound), NULL},
    {"Controls", controls, COUNT(controls), NULL},
    {"System", system_items, COUNT(system_items), NULL},
};

static void bind_pad(const si_item_t *it, int button) {
    if (button == __builtin_ctz(FRANK_PAD_HOME) || button < 4 || button == __builtin_ctz(FRANK_PAD_START)) return;   /* this menu; the arrow keys; Esc */
    for (int i = 0; i < Q2_ACTS; i++)
        if (q2_cfg.pad[i] == button) q2_cfg.pad[i] = *it->var;
    *it->var = button;
}

/* ---- the settings screen ---- */

static void run_settings(int first) {
    const int cpu = q2_cfg.cpu_mhz, psram = q2_cfg.psram_mhz, flash = q2_cfg.flash_mhz;
    static const settings_ui_ctx_t ctx = {
        .board = BOARD, .version = FRANK_VERSION, .cats = cats, .ncats = COUNT(cats),
        .pad_name = q2_pad_name, .bind_pad = bind_pad,
    };
    settings_ui_run(&ctx, first);
    printf("settings: %s\n", q2_cfg_save() ? "saved" : "NOT saved");
    q2_cfg_apply();
    if (q2_cfg.cpu_mhz != cpu || q2_cfg.psram_mhz != psram || q2_cfg.flash_mhz != flash) {
        printf("settings: new clocks, restarting\n");
        q2_quit(NULL);
    }
}

/* ---- before the game ---- */

void q2_ui_init(void) {
    ui_init();
    q2_inject_init();
}

/* the menus' 640x480 screen takes the frames' and the z-buffer's memory */
static bool screen_on(void) {
    if (!q2_menu_memory(true)) return false;
    q2_video_set_ui(true);
    return true;
}
static void screen_off(void) {
    static const uint32_t black[256];
    ui_hal_palette(black);
    q2_video_wait_vsync();
    q2_video_set_ui(false);
}

static void page(const char *title, const char *foot) {
    theme_load_palette();
    gfx_target(ui_back);
    page_draw(BOARD, FRANK_VERSION);
    text_draw_center(&font_title, GFX_W / 2, 230, title, RAMP_ACCENT);
    text_level_max(9);
    text_draw_center(&font_small, GFX_W / 2, UI_FOOTER_Y + 30, foot, RAMP_CHROME);
    text_level_max(15);
    gfx_target(NULL);
    ui_mouse_show(false);
}
static void page_show(void) {
    ui_show(0);
    ui_present();
    ui_fade_in(8);
}

void q2_ui_start(const char *notice) {
    if (!screen_on()) q2_quit("No memory for the menus.");
    q2_cfg_boot_ok();   /* the menus are up: the clocks work */
    if ((q2_cfg.welcome || notice) && welcome_run(BOARD, FRANK_VERSION, clocks_text(), notice)) run_settings(0);
}

/* Until the engine's first picture (QG_BeginFrame): the page stays on the
 * screen, its memory's other pictures go back before the engine takes the PSRAM */
void q2_ui_loading(void) {
    q2_menu_memory(true);        /* a failed build gave it away */
    page("Loading", "F12 in the game: menu and settings");
    page_show();
    q2_menu_memory(false);
}
void QG_BeginFrame(void) {
    static bool done;
    if (done) return;
    done = true;
    screen_off();
}

/* ---- the models and skins going into flash ---- */

#define BAR_X 120
#define BAR_Y 270
#define BAR_W (GFX_W - 2 * BAR_X)
#define BAR_H 18
void q2_ui_build(int percent, unsigned seconds) {
    static bool up;
    if (!up) {
        page("Preparing the models", "Once for these game files: about four minutes. Do not switch off.");
        gfx_target(ui_back);
        gfx_fill(BAR_X - 3, BAR_Y - 3, BAR_W + 6, BAR_H + 6, C_GREY_MID);
        gfx_fill(BAR_X - 2, BAR_Y - 2, BAR_W + 4, BAR_H + 4, C_BLACK);
        gfx_target(NULL);
        page_show();
        up = true;
    }
    /* onto the screen itself: the off-screen pictures' memory is the builder's */
    char text[48];
    snprintf(text, sizeof text, "%d %%   %u s", percent, seconds);
    gfx_target(NULL);
    gfx_fill(BAR_X, BAR_Y, BAR_W * percent / 100, BAR_H, C_ACCENT);
    gfx_fill(BAR_X, BAR_Y + BAR_H + 8, BAR_W, 30, C_BG);
    text_draw_center(&font_body, GFX_W / 2, BAR_Y + BAR_H + 30, text, RAMP_TEXT);
}

void q2_ui_error(const char *title, const char *line1, const char *line2, const char *hint, bool (*ready)(void)) {
    printf("%s: %s %s\n", title, line1, line2 ? line2 : "");
    screen_on();
    q2_cfg_boot_ok();
    page(title, hint);
    gfx_target(ui_back);
    int y = 280;
    for (int i = 0; i < 2; i++) {
        const char *s = i ? line2 : line1;
        while (s && *s) {   /* the engine's own words can be long: broken at spaces */
            char row[96];
            int n = 0, cut = 0;
            for (; s[n] && n < (int)sizeof row - 1; n++) {
                row[n] = s[n], row[n + 1] = 0;
                if (text_width(&font_body, row, -1) > GFX_W - 48) break;
                if (s[n] == ' ') cut = n;
            }
            if (!s[n]) cut = n;
            else if (!cut) cut = n ? n : 1;
            row[cut] = 0;
            text_draw_center(&font_body, GFX_W / 2, y, row, RAMP_TEXT);
            y += 26;
            for (s += cut; *s == ' '; s++) {}
        }
    }
    gfx_target(NULL);
    page_show();
    ui_input_flush();
    for (uint32_t n = 1;; n++) {
        ui_hal_wait_vblank();
        const uint32_t in = ui_input(NULL);
        if (in & ~UI_BTN_MOUSE || ui_clicked) q2_quit(NULL);
        if (ready && n % 60 == 0 && ready()) q2_quit(NULL);
    }
}

/* ---- over the game ---- */

void QG_WaitAsync(void);

static void ingame(void) {
    static uint8_t rgb[256][3] UI_PSRAM_BSS;
    QG_WaitAsync();              /* core 1's work is in the memory that goes */
    q2_sound_pause(true);
    if (q2_menu_memory(true)) {
        memcpy(q2_menu_shot, q2_video_front(), SHOT_W * SHOT_H);
        memcpy(rgb, q2_video_rgb(), sizeof rgb);
        screen_on();
        const ingame_ctx_t ic = {.shot = q2_menu_shot, .rgb = (const uint8_t (*)[3])rgb};
        for (;;) {
            const ig_result_t r = ingame_menu(&ic);
            if (r == IG_QUIT) q2_quit(NULL);
            if (r == IG_RESUME) break;
            run_settings(0);
        }
        screen_off();
        q2_menu_memory(false);
        q2_sound_reopen();
    } else printf("menu: no memory\n");
    q2_sound_pause(false);
    q2_input_swallow();
}

bool q2_ui_frame(void) {
    frank_watchdog_feed();
    frank_crumb_tick();
    frank_prof_dump_if_done();
    q2_cfg_dvi_check();
    if (!q2_input_menu_requested()) return false;
    ingame();
    return true;
}
