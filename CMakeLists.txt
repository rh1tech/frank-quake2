# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (WIN32 AND EXISTS ${picoVscode})   # (elsewhere it would replace the SDK given in PICO_SDK_PATH)
    include(${picoVscode})
endif()
# ====================================================================================
#
# frank-quake2 — Quake II for the RP2350, on frank-sdk
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
#
# Licensed under the GNU General Public License v3.0 or later.
# The engine (src/quake2) is id Software's Quake II, GPL-2.0-or-later.
#
cmake_minimum_required(VERSION 3.19)

# The board: the frank-sdk boards with HDMI and 8 MB of PSRAM (frank-sdk/boards/*.yaml)
set(QUAKE2_BOARDS M1 M2 NA NB FZ FN Z0 OP TW AF OL PB C2)
set(FRANK_BOARD "M2" CACHE STRING "Board: ${QUAKE2_BOARDS}")
string(TOUPPER "${FRANK_BOARD}" FRANK_BOARD)
if(NOT FRANK_BOARD IN_LIST QUAKE2_BOARDS)
    message(FATAL_ERROR "frank-quake2: FRANK_BOARD must be one of ${QUAKE2_BOARDS}")
endif()

# frank-sdk: the submodule, or a checkout next to it while both change
set(FRANK_SDK_PATH "${CMAKE_CURRENT_LIST_DIR}/frank-sdk" CACHE PATH "frank-sdk checkout")

# The USB ports. Where the native port is the only USB host it is the
# keyboard's, mouse's and pads': no console on M1/M2/OP/PB (their UART0 pins
# are a PS/2 port), the UART on NA/NB/TW/OL. A bench build takes
# -DFRANK_CONSOLE=usb (the native port is then the console, PS/2 the
# keyboard). FN, FZ, AF, Z0 have the host on PIO-USB: no console there.
if(NOT DEFINED FRANK_CONSOLE)
    if(FRANK_BOARD MATCHES "^(M1|M2|OP|PB|FN|FZ|AF|Z0)$")
        set(FRANK_CONSOLE none CACHE STRING "Console: usb, uart or none")
    elseif(FRANK_BOARD MATCHES "^(NA|NB|TW|OL)$")
        set(FRANK_CONSOLE uart CACHE STRING "Console: usb, uart or none")
    endif()
endif()
if(NOT DEFINED FRANK_USB_HOST AND FRANK_BOARD MATCHES "^(M1|M2|OP|PB|NA|NB|TW|OL)$")
    if(FRANK_CONSOLE STREQUAL "usb")
        set(FRANK_USB_HOST none CACHE STRING "USB host: native, pio or none")
    else()
        set(FRANK_USB_HOST native CACHE STRING "USB host: native, pio or none")
    endif()
endif()

include(${FRANK_SDK_PATH}/cmake/board.cmake)

set(FRANK_VIDEO_OUT "hdmi" CACHE STRING "Video output: hdmi")
if(NOT FRANK_VIDEO_OUT STREQUAL "hdmi" OR FRANK_HDMI_BACKEND STREQUAL "murm")
    message(FATAL_ERROR "frank-quake2: the picture is HDMI, on the HSTX or the PIO")
endif()

# The clocks: 378 MHz at least, 504 by default. The image starts at the safe
# ones, 504 / 66 / 66 MHz (CPU / PSRAM / flash; not 378: many TVs take no HDMI from it); the settings' (504 and the
# board's own memory speeds) are put to work at the start (q2_cfg.c).
# PIO HDMI wants a multiple of 252: 504 only.
set(QUAKE2_CPU_FIXED 0)
set(CPU_SPEED 504)
set(QUAKE2_PIO 0)
if(FRANK_HDMI_BACKEND MATCHES "^(pio|lut)$" OR FRANK_BOARD MATCHES "^(M1|Z0)$")
    set(CPU_SPEED 504)
    set(QUAKE2_CPU_FIXED 1)
    set(QUAKE2_PIO 1)
endif()
if(CPU_SPEED GREATER_EQUAL 500)
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_60")
else()
    set(CPU_VOLTAGE "VREG_VOLTAGE_1_50")
endif()

# The models and skins (q2_assets_flash.c, or tools/mkassets.py on a PC) go to
# the flash from here: the firmware must end below it.
set(Q2_ASSETS_OFFSET "0x1C0000" CACHE STRING "Flash offset of the asset image")
# The image ends here at most (or at the chip's end, if smaller): frank-kickstart keeps
# the installed firmware's sector 0 at 0xFBF000 and itself at 0xFC0000-0xFFFFFF.
set(Q2_ASSETS_END "0xFBF000" CACHE STRING "Flash offset where the asset image must end (4 KB aligned)")

# version.txt: "2 0" is 2.00
file(READ "${CMAKE_CURRENT_LIST_DIR}/version.txt" _v)
string(REGEX MATCHALL "[0-9]+" _v "${_v}")
list(GET _v 0 _major)
list(GET _v 1 _minor)
math(EXPR _minor "${_minor}")
if(_minor LESS 10)
    set(_minor "0${_minor}")
endif()
set(FRANK_VERSION "${_major}.${_minor}")

include(${FRANK_SDK_DIR}/pico_sdk_import.cmake)
project(frank-quake2 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()
add_subdirectory(${FRANK_SDK_PATH} frank-sdk)

# ---------------------------------------------------------------------
# The engine: Quake II from the ESP32-S3 port (quake2generic lineage),
# with the game (baseq2) and the software renderer linked in.
# ---------------------------------------------------------------------
set(Q2_DIR ${CMAKE_CURRENT_LIST_DIR}/src/quake2)

set(Q2_REF_SOFT_SOURCES
    r_aclip.c r_alias.c r_bsp.c r_draw.c r_edge.c r_image.c r_light.c r_main.c
    r_misc.c r_model.c r_part.c r_poly.c r_polyse.c r_rast.c r_scan.c r_sprite.c r_surf.c
)
list(TRANSFORM Q2_REF_SOFT_SOURCES PREPEND ${Q2_DIR}/ref_soft/)

set(Q2_GAME_SOURCES
    g_ai.c g_chase.c g_cmds.c g_combat.c g_func.c g_items.c g_main.c g_misc.c
    g_monster.c g_phys.c g_save.c g_spawn.c g_svcmds.c g_target.c g_trigger.c
    g_turret.c g_utils.c g_weapon.c m_actor.c m_berserk.c m_boss2.c m_boss3.c
    m_boss31.c m_boss32.c m_brain.c m_chick.c m_flash.c m_flipper.c m_float.c
    m_flyer.c m_gladiator.c m_gunner.c m_hover.c m_infantry.c m_insane.c
    m_medic.c m_move.c m_mutant.c m_parasite.c m_soldier.c m_supertank.c
    m_tank.c p_client.c p_hud.c p_trail.c p_view.c p_weapon.c q_shared.c
)
list(TRANSFORM Q2_GAME_SOURCES PREPEND ${Q2_DIR}/game/)

set(Q2_CORE_SOURCES
    client/cl_cin.c client/cl_ents.c client/cl_fx.c client/cl_input.c
    client/cl_inv.c client/cl_main.c client/cl_newfx.c client/cl_parse.c
    client/cl_pred.c client/cl_scrn.c client/cl_tent.c client/cl_view.c
    client/console.c client/keys.c client/menu.c client/qmenu.c
    client/snd_dma.c client/snd_mem.c client/snd_mix.c
    server/sv_ccmds.c server/sv_ents.c server/sv_game.c server/sv_init.c
    server/sv_main.c server/sv_send.c server/sv_user.c server/sv_world.c
    qcommon/cmd.c qcommon/cmodel.c qcommon/common.c qcommon/crc.c
    qcommon/cvar.c qcommon/files.c qcommon/md4.c qcommon/net_chan.c
    qcommon/pmove.c qcommon/q_perf.c
    other/glob.c other/q_arena.c other/q_assets.c other/q_hunk.c
    other/q_system.c other/vid_lib.c other/vid_menu.c
    net/net_loop.c
    null/cd_null.c
    port_esp32.c
)
list(TRANSFORM Q2_CORE_SOURCES PREPEND ${Q2_DIR}/)


# Where a USB host or the SDIO shares the SRAM, fewer model vertices are worked on in it
set(Q2_SRAM_VERTS 384)
if(NOT FRANK_USB_HOST STREQUAL "none" AND NOT FRANK_BOARD MATCHES "^(M1|M2)$")
    set(Q2_SRAM_VERTS 280)
    if(FRANK_BOARD STREQUAL "AF")   # its SDIO, codec and PIO USB together
        set(Q2_SRAM_VERTS 128)
    endif()
endif()
set(Q2_DEFINES
    Q2_SRAM_VERTS=${Q2_SRAM_VERTS}
    ESP_PLATFORM=1 PLATFORM_RP2350=1
    FRANK_VERSION="${FRANK_VERSION}"
    Q2_ASSETS_OFFSET=${Q2_ASSETS_OFFSET}
    Q2_ASSETS_END=${Q2_ASSETS_END}
    Q2_VIDEO_PIO=${QUAKE2_PIO}
    QUAKE_HEAP_RESERVE=196608)

add_library(quake2_core OBJECT ${Q2_CORE_SOURCES} ${Q2_REF_SOFT_SOURCES} ${Q2_GAME_SOURCES})
target_include_directories(quake2_core PRIVATE ${Q2_DIR} src/rp2350/compat src/rp2350)
# ESP_PLATFORM: the ESP32 code paths of the engine (pak handle pool, big
# stdio buffers, EXT_RAM_BSS tables in PSRAM) apply here as they are.
# QUAKE_HEAP_RESERVE: PSRAM left to the C heap next to the engine arena
# (stdio buffers of the open paks, FatFs cluster maps, the profiler)
target_compile_definitions(quake2_core PRIVATE ${Q2_DEFINES})
# 1997 C: no warnings. The engine expects signed chars (ARM's are unsigned).
# -fsingle-precision-constant: the FPU is single precision only.
target_compile_options(quake2_core PRIVATE -w -fsigned-char -fno-strict-aliasing
    -fsingle-precision-constant -O2)
set_source_files_properties(${Q2_REF_SOFT_SOURCES} TARGET_DIRECTORY quake2_core PROPERTIES
    COMPILE_OPTIONS "-O3;-funroll-loops;-fno-math-errno")
# (no libraries: INTERFACE libraries would compile their sources into it again)

add_executable(frank-quake2
    src/rp2350/q2_assets_flash.c src/rp2350/q2_cfg.c src/rp2350/q2_cmds.c src/rp2350/q2_fs.c src/rp2350/q2_input.c
    src/rp2350/q2_main.c src/rp2350/q2_mem.c src/rp2350/q2_port.c src/rp2350/q2_sound.c
    src/rp2350/q2_ui.c src/rp2350/q2_video.c src/rp2350/font6x8.c src/rp2350/ui_hal_pico.c
    src/ui/quake2logo.c src/ui/fonts.c src/ui/gfx.c src/ui/ingame.c src/ui/page.c src/ui/palette.c
    src/ui/settings_ui.c src/ui/theme.c src/ui/ui_core.c src/ui/welcome.c
    $<TARGET_OBJECTS:quake2_core>)
# IRQ code must stay in SRAM: stop GCC from turning copy loops into calls
set_source_files_properties(src/rp2350/q2_video.c src/rp2350/q2_sound.c src/rp2350/q2_port.c
    PROPERTIES COMPILE_OPTIONS "-fno-tree-loop-distribute-patterns")
target_include_directories(frank-quake2 PRIVATE ${Q2_DIR} src/rp2350 src/rp2350/compat src src/ui src/ui/fonts)
target_compile_options(frank-quake2 PRIVATE -fsigned-char)
target_compile_definitions(frank-quake2 PRIVATE ${Q2_DEFINES}
    PICO_MALLOC_PANIC=0
    PICO_HEAP_SIZE=0
    PICO_CORE1_STACK_SIZE=0
    FRANK_CPU_MHZ=${CPU_SPEED}
    FRANK_VREG=${CPU_VOLTAGE}
    FRANK_PSRAM_MHZ=66
    FRANK_FLASH_MHZ=66
    QUAKE2_CPU_FIXED=${QUAKE2_CPU_FIXED}
    # malloc is the PSRAM's: the SRAM is the renderer's
    FRANK_SRAM_SMALL=0
    FRANK_AUDIO_RING=512
    FRANK_HDMI_AUDIO_RING=512
    FRANK_CORE1_STACK=3072      # the world's walk recurses on core 1: 1.8 KB at most (rstats)
    FRANK_VIDEO_CRT=0
    FRANK_VIDEO_MAX_W=640
    FRANK_CONSOLE_LINE=128)
target_link_libraries(frank-quake2
    pico_stdlib pico_multicore pico_sync hardware_clocks hardware_dma hardware_pio hardware_irq hardware_vreg
    hardware_watchdog hardware_xip_cache hardware_flash frank_video frank_audio frank_storage frank_input)

# frank-sdk's linker script with the engine's data outside the renderer in
# PSRAM (its big tables, .ext_ram.bss, too), and the renderer's world (bsp, edges,
# spans) and model (alias, polyse) code in SRAM, out of the XIP cache.
# Q2_COLD (compat/esp_attr.h) keeps functions of those files in flash.
function(quake2_linker_script target)
    file(READ ${FRANK_SDK_DIR}/ld/memmap_frank.ld _ld)
    function(_patch from to)
        string(FIND "${_ld}" "${from}" _at)
        if(_at LESS 0)
            message(FATAL_ERROR "frank-quake2: frank-sdk's ld/memmap_frank.ld no longer has: ${from}")
        endif()
        string(REPLACE "${from}" "${to}" _ld "${_ld}")
        set(_ld "${_ld}" PARENT_SCOPE)
    endfunction()
    # the USB host on the PIO takes 7 KB of SRAM: the models' setup makes room
    set(_alias "*r_alias.c.o")
    if(FRANK_USB_HOST MATCHES "pio|both")
        set(_alias "")
    endif()
    _patch("*libm.a:) .text*)" "*libm.a: *r_polyse.c.o ${_alias} *r_edge.c.o *r_rast.c.o *r_bsp.c.o) .text*)
        *(.flashtext*)")
    # the game's stack: 14 KB of the SDK's 32 (11 used at most), the rest is the renderer's
    _patch("LENGTH = 512k - 32k" "LENGTH = 512k - 14k")
    _patch("ORIGIN = 0x20078000, LENGTH = 32k - 256" "ORIGIN = 0x2007C800, LENGTH = 14k - 256")
    set(_data "")
    set(_bss "")
    foreach(_d client game server qcommon other net)
        string(APPEND _data "        *quake2_core.dir/src/quake2/${_d}/*.o*(.data .data.*)\n")
        string(APPEND _bss "        *quake2_core.dir/src/quake2/${_d}/*.o*(.bss .bss.* COMMON)\n")
    endforeach()
    string(APPEND _bss "        *(SORT_BY_ALIGNMENT(SORT_BY_NAME(.ext_ram.bss*)))\n")
    _patch("        __psram_data_start__ = .;\n" "        __psram_data_start__ = .;\n${_data}")
    _patch("        __psram_bss_start__ = .;\n" "        __psram_bss_start__ = .;\n${_bss}")
    _patch("    PROVIDE(__frank_flash_reserve = LENGTH(FLASH));" "    PROVIDE(__frank_flash_reserve = LENGTH(FLASH));
    ASSERT(__flash_binary_end <= ORIGIN(FLASH) + ${Q2_ASSETS_OFFSET}, \"the firmware runs into the models and skins (Q2_ASSETS_OFFSET)\")")
    set(_out ${CMAKE_CURRENT_BINARY_DIR}/${target}_memmap.ld)
    file(WRITE ${_out} "${_ld}")
    pico_set_linker_script(${target} ${_out})
    set_property(TARGET ${target} APPEND PROPERTY LINK_DEPENDS ${FRANK_SDK_DIR}/ld/memmap_frank.ld)
endfunction()

frank_firmware(frank-quake2 NAME frank-quake2_hdmi)
quake2_linker_script(frank-quake2)
target_link_options(frank-quake2 PRIVATE -Wl,-Map=frank-quake2.map -Wl,--no-enum-size-warning
    -Wl,--wrap=fclose
    -Wl,--defsym=__frank_flash_reserve=${Q2_ASSETS_END}   # frank-sdk writes the image below it
    -Wl,--wrap=frank_reboot_clean)   # q2_cfg.c: a restart asked for is no failed start

message(STATUS "frank-quake2: ${FRANK_VERSION} for ${FRANK_BOARD}: console ${FRANK_CONSOLE}, USB host ${FRANK_USB_HOST}")
