/*
 * frank-quake2 — the SRAM block, the menus' memory (q2_mem.h), and the
 * ESP-IDF heap calls the engine makes, on frank-sdk's heap.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */
#include "q2_mem.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_heap_caps.h"
#include "ff.h"
#include "frank/platform.h"
#include "other/q_arena.h"
#include "q2_platform.h"
#include "ui/ui_core.h"

q2_block_t q2_block __attribute__((aligned(8)));
_Static_assert(sizeof(q2_block_t) == 640 * 480, "the menus' screen");

bool q2_engine_up;
uint8_t *q2_menu_shot;

/* ---- the engine's heap calls ---- */

/* The renderer's z-buffer and lighting colormap (64x256) ask for internal RAM: static, so that
 * the linker guarantees them */
static uint8_t colormap[64 * 256] __attribute__((aligned(8)));

void *heap_caps_malloc(size_t size, unsigned caps) {
    if (caps & MALLOC_CAP_INTERNAL) {
        if (size == sizeof q2_block.z) return q2_block.z;
        if (size == sizeof colormap) return colormap;
        return frank_sram_malloc(size);
    }
    return caps & MALLOC_CAP_SPIRAM ? frank_psram_malloc(size) : malloc(size);
}
void heap_caps_free(void *p) {
    if (p != q2_block.z && p != colormap) free(p);
}
size_t heap_caps_get_free_size(unsigned caps) { return caps & MALLOC_CAP_SPIRAM ? frank_psram_free() : frank_sram_free(); }
/* probed: once, when the engine reserves its arena, with the heap still nearly empty */
size_t heap_caps_get_largest_free_block(unsigned caps) {
    for (size_t n = heap_caps_get_free_size(caps) & ~(size_t)4095; n >= 4096; n -= 4096) {
        void *p = heap_caps_malloc(n, caps);
        if (p) {
            heap_caps_free(p);
            return n;
        }
    }
    return 0;
}

/* before the menus: a hole of theirs in the heap would be lost to the engine */
void q2_mem_init(void) { printf("arena: %d KB\n", Q_Arena_Init(0, QUAKE_HEAP_RESERVE) / 1024); }

/* to the C heap and back, the menus' pictures with it */
void q2_mem_lend(bool on) {
    q2_menu_memory(false);
    if (on) Q_Arena_Release();
    else q2_mem_init();
}

/* ---- the menus' ---- */

#define SCREEN (640 * 480)
#define SHOT (Q2_W * Q2_H)
#define NEED (2 * SCREEN + SHOT)
#define SWAP_PATH "/quake2/menu.tmp"

static uint8_t *mem;
static bool swapped;

/* the arena's first NEED bytes to the card and back: nothing runs meanwhile */
static bool swap(bool out) {
    static FIL f UI_PSRAM_BSS;
    UINT n = 0;
    if (f_open(&f, SWAP_PATH, out ? FA_WRITE | FA_CREATE_ALWAYS : FA_READ) != FR_OK) return false;
    bool ok = (out ? f_write(&f, mem, NEED, &n) : f_read(&f, mem, NEED, &n)) == FR_OK && n == NEED;
    ok = f_close(&f) == FR_OK && ok;
    if (!out || !ok) f_unlink(SWAP_PATH);
    printf("menu: %d KB of the game's memory %s the card: %s\n", NEED / 1024, out ? "to" : "from", ok ? "ok" : "FAILED");
    return ok;
}

bool q2_menu_memory(bool take) {
    if (take == (mem != NULL)) return true;
    if (take) {
        swapped = false;
        if (!(mem = Q_Arena_AllocTop(NEED))) {
            mem = Q_Arena_Base();
            if (!swap(true)) return mem = NULL, false;
            swapped = true;
        }
        q2_menu_shot = mem + 2 * SCREEN;
        ui_set_buffers(mem, mem + SCREEN);
        return true;
    }
    if (swapped) {
        if (!swap(false)) q2_quit("The card failed while the game's memory was on it.");
    } else Q_Arena_Free(mem);
    mem = q2_menu_shot = NULL;
    ui_set_buffers(NULL, NULL);
    return true;
}
