/*
 * frank-quake2 — Quake II for RP2350
 *
 * The flash asset image (models and decoded skins used in place, see
 * other/q_assets.c), built on the board from the paks on the SD card: on
 * the first start, when the paks change, or when /quake2/assets.rebuild
 * exists. An image made by tools/mkassets.py is kept as it is.
 *
 * Writing the flash is frank-sdk's (frank/flash.h): during an erase or a
 * program neither the flash nor the PSRAM can be read; core 1 goes on with
 * the picture's interrupt, whose code and data are all in SRAM, and with
 * nothing else. The data is assembled in 4 KB sectors in SRAM (the
 * renderer's ring buffer, unused at boot).
 * The image takes the flash from Q2_ASSETS_OFFSET to Q2_ASSETS_END, or to
 * the chip's real end if that comes first (8 MB boards exist: writing past
 * the end wrapped around and erased the firmware, the build stopping at
 * 37 %); Q_Assets_Build keeps the smaller files when they do not all fit.
 * Q2_ASSETS_END (0xFBF000) leaves frank-kickstart's last 260 KB alone: the
 * installed firmware's sector 0 at 0xFBF000, the launcher from 0xFC0000.
 * It is not 64 KB aligned: the last part is erased in 4 KB sectors.
 *
 * The board restarts after a build, the engine starting from a clean state.
 *
 * Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
 * SPDX-License-Identifier: GPL-3.0-or-later
 */

#include <stdio.h>
#include <string.h>

#include "frank/flash.h"
#include "frank/platform.h"
#include "hardware/regs/addressmap.h"
#include "hardware/xip_cache.h"
#include "other/q_assets.h"
#include "pico/stdlib.h"
#include "q2_assets_flash.h"
#include "q2_platform.h"
#include "q2_ui.h"

#ifndef Q2_ASSETS_OFFSET
#define Q2_ASSETS_OFFSET 0x1C0000
#endif
#ifndef Q2_ASSETS_END
#define Q2_ASSETS_END 0xFBF000
#endif
_Static_assert(Q2_ASSETS_OFFSET % 65536 == 0, "Q2_ASSETS_OFFSET: 64 KB aligned");
_Static_assert(Q2_ASSETS_END % 4096 == 0, "Q2_ASSETS_END: 4 KB aligned");
_Static_assert(Q2_ASSETS_END > Q2_ASSETS_OFFSET, "Q2_ASSETS_END: above Q2_ASSETS_OFFSET");
/* The chip's own size, asked of it at boot (a smaller one than the board
 * file's wraps round and shows the firmware again past its end) */
static uint32_t flash_size(void) {
#ifdef Q2_FORCE_FLASH_MB	/* testing */
    return Q2_FORCE_FLASH_MB << 20;
#endif
    return frank_flash_size();
}

static uint32_t assets_size; /* min(flash_size(), Q2_ASSETS_END) - Q2_ASSETS_OFFSET */
#define ASSETS_SIZE assets_size
#define BLOCK 65536u
#define SECTOR 4096u

extern uint8_t q2_scratch4k[]; /* q2_fs.c */

typedef struct {
    int sector;          /* in the sector buffer, -1: none */
    int written;         /* sectors below this one are in the flash */
    uint32_t erased;     /* bytes erased from the start */
    uint32_t t0;
    int percent;
} writer_t;

static bool flash_failed;
static void flash_result(frank_flash_result_t r) {
    if (r >= 0) return;
    if (!flash_failed) printf("flash: %s\n", frank_flash_result_text(r));
    flash_failed = true;
}
static void flash_op_erase(uint32_t offs, uint32_t size) {
    frank_watchdog_feed();
    flash_result(frank_flash_erase(offs, size, FRANK_FLASH_CORE1_IDLE));
}
static void flash_op_program(uint32_t offs, const uint8_t *data, uint32_t size) {
    flash_result(frank_flash_program(offs, data, size, FRANK_FLASH_CORE1_IDLE));
}

/* 64 KB blocks, 4 KB sectors for the last part when the end is not 64 KB
 * aligned: no erase reaches past ASSETS_SIZE */
static void erase_to(writer_t *w, uint32_t end) {
    while (w->erased < end) {
        uint32_t size = w->erased % BLOCK == 0 && w->erased + BLOCK <= ASSETS_SIZE ? BLOCK : SECTOR;
        flash_op_erase(Q2_ASSETS_OFFSET + w->erased, size);
        w->erased += size;
    }
}

static void flush(writer_t *w) {
    if (w->sector < 0) return;
    erase_to(w, (uint32_t)(w->sector + 1) * SECTOR);
    flash_op_program(Q2_ASSETS_OFFSET + (uint32_t)w->sector * SECTOR, q2_scratch4k, SECTOR);
    if (w->sector + 1 > w->written) w->written = w->sector + 1;
    w->sector = -1;
}

/* bytes in a sector already in the flash (the magic, written last over the
 * erased 0xFF of the header): program the page again, bits only cleared */
static void patch(uint32_t offset, const uint8_t *data, int size) {
    uint8_t *page = q2_scratch4k; /* the sector buffer is free: flushed */
    while (size > 0) {
        uint32_t base = offset & ~(uint32_t)(FRANK_FLASH_PAGE_SIZE - 1);
        int at = (int)(offset - base), n = (int)FRANK_FLASH_PAGE_SIZE - at;
        if (n > size) n = size;
        memcpy(page, (const uint8_t *)(XIP_BASE + Q2_ASSETS_OFFSET + base), FRANK_FLASH_PAGE_SIZE);
        memcpy(page + at, data, (size_t)n);
        flash_op_program(Q2_ASSETS_OFFSET + base, page, FRANK_FLASH_PAGE_SIZE);
        offset += (uint32_t)n;
        data += n;
        size -= n;
    }
}

static int write_cb(void *ctx, int offset, const void *data, int size) {
    writer_t *w = ctx;
    const uint8_t *p = data;
    if (offset < 0 || (uint32_t)offset + (uint32_t)size > ASSETS_SIZE) return 0;
    if (offset / (int)SECTOR < w->written) {
        flush(w);
        patch((uint32_t)offset, p, size);
        return 1;
    }
    while (size > 0) {
        int sector = offset / (int)SECTOR, at = offset % (int)SECTOR;
        int n = (int)SECTOR - at;
        if (n > size) n = size;
        if (sector != w->sector) {
            flush(w);
            w->sector = sector;
            memset(q2_scratch4k, 0xff, SECTOR);
        }
        memcpy(q2_scratch4k + at, p, (size_t)n);
        offset += n;
        p += n;
        size -= n;
    }
    return 1;
}

static void progress_cb(void *ctx, int done, int total) {
    writer_t *w = ctx;
    int percent = total ? done * 100 / total : 100;
    if (percent == w->percent) return;
    w->percent = percent;
    q2_ui_build(percent, (unsigned)((time_us_32() - w->t0) / 1000000));
}

static bool forced;
static unsigned key;

bool q2_assets_check(const char *gamedir, const char *rebuild_flag, int *n) {
    *n = 0;
    const void *base = (const void *)(XIP_BASE + Q2_ASSETS_OFFSET);
    uint32_t flash = flash_size();
    printf("Flash: %lu MB\n", (unsigned long)(flash >> 20));
    uint32_t end = flash < Q2_ASSETS_END ? flash : Q2_ASSETS_END;
    if (end <= Q2_ASSETS_OFFSET + (1u << 20)) {
        /* 2 MB: no room for the image next to the firmware */
        printf("Flash too small for the models and skins image\n");
        return true;
    }
    assets_size = end - Q2_ASSETS_OFFSET;
    if (flash < (16u << 20))
        printf("%lu MB flash: the biggest models load to PSRAM.\n", (unsigned long)(flash >> 20));
    FILE *flag = fopen(rebuild_flag, "rb");
    forced = flag != NULL;
    if (flag) fclose(flag);

    key = Q_Assets_SourceKey(gamedir);
    if (!forced && Q_Assets_Current(base, ASSETS_SIZE, key)) *n = Q_Assets_Init(base, ASSETS_SIZE);
    else if (key) return false;
    return true;   /* or no paks: the caller says so */
}

void q2_assets_build(const char *gamedir, const char *rebuild_flag) {
    q2_ui_build(0, 0);
    q2_mem_lend(true);   /* the builder works in the C heap */
    printf("Building the models and skins in flash from the paks (once, about four minutes)...\n");
    writer_t w = {.sector = -1, .percent = -1, .t0 = time_us_32()};
    printf("  reading the paks   ");
    assetwriter_t writer = {write_cb, progress_cb, &w};
    int n = Q_Assets_Build(gamedir, ASSETS_SIZE, &writer);
    flush(&w);
    if (n < 0 || flash_failed) {
        printf("\nFailed: the game runs without them (big maps may run out of memory).\n");
        q2_mem_lend(false);
        return;
    }
    if (forced) remove(rebuild_flag);
    printf("\nDone: %d files in %lu s. Restarting...\n", n,
                  (unsigned long)((time_us_32() - w.t0) / 1000000));
    sleep_ms(1500);
    q2_quit(NULL);
}
