<a href="https://frank2350.com/"><img src="https://raw.githubusercontent.com/rh1tech/frank/master/.github/frank-banner.svg" alt="FRANK: small boards that run old computers and consoles. frank2350.com, rh1.tech, by Mikhail Matveev" width="100%"></a>

<p align="center"><a href="https://frank2350.com/"><b>frank2350.com</b></a> · <a href="https://frank2350.com/firmware">All firmware</a> · <a href="https://rh1.tech/">rh1.tech</a></p>

# FRANK QUAKE II

FRANK Quake II is [Quake II](https://en.wikipedia.org/wiki/Quake_II) for the Raspberry Pi Pico 2 (RP2350), for the FRANK boards. The engine is the ESP32-S3 port ([recrof/Quake2-ESP32S3](https://github.com/recrof/Quake2-ESP32S3), id Software's source through quake2generic) with the software renderer and the game (baseq2) linked in; the board's side is [frank-sdk](https://github.com/rh1tech/frank-sdk).

<p align="center">
  <img src="screenshots/welcome.png" width="45%" alt="FRANK Quake II's welcome screen" />
  <img src="screenshots/settings.png" width="45%" alt="The settings" />
</p>

## Boards

One HDMI image a board. **8 MB of PSRAM is required**, and 16 MB of flash is best (see *Models and skins in flash*).

| Board | Image |
|-------|-------|
| FRANK M2 / Murmulator 2.0 | `m2_frank-quake2` |
| FRANK M1 / Murmulator 1.x | `m1_frank-quake2` |
| NA, NB, FZ, FN, Z0, OP, AF, OL, PB | `<board>_frank-quake2` |

Only the M2 and the Z0 have been run with this version; the other images build, but nobody has tried them yet.

## Features

- 320x240, 8-bit software rendering on both cores: the world's spans, the model triangles and the surface cache are split between them, the edge sorting and the world pipelined across them
- demo1 timedemo on the M2: 36 fps at 504 MHz, 40 with the Fast textures, 29 at 378 MHz
- Sound from the board's DAC, codec, PWM or HAT, or over HDMI
- Keyboard and mouse, PS/2 and USB; gamepads, with both sticks
- F12: settings for the picture, the sound, the controls and the clocks, in 640x480, over the paused game too
- HDMI works on DVI monitors as well: it is plain DVI unless the sound goes over HDMI
- Single player only

## Installing

1. Hold BOOTSEL, plug the board in, and copy its UF2 to the RP2350 drive (or `picotool load -f FILE.uf2`).
2. Copy the retail game's data, patched to 3.20, to the SD card (FAT32 or exFAT):

   ```
   /quake2/baseq2/pak0.pak
   /quake2/baseq2/pak1.pak
   /quake2/baseq2/pak2.pak
   ```

3. Start the board. The first start builds the models and skins into flash from the paks (about four minutes, once) and restarts; then the game starts.

No game data is included here or in the releases. Saves and `config.cfg` are written to `/quake2/baseq2/`, the F12 settings to `/frank-quake2.ini`. `/quake2/args.txt` adds to the command line (e.g. `+map base1`).

## Controls

The keyboard and the mouse are the game's own (Options, customize controls). The gamepad's buttons are set in F12:

| Gamepad | |
|---|---|
| Left stick | move |
| Right stick | look |
| D-pad | the arrow keys |
| R2 | attack |
| A, B | jump, crouch; in the menus choose, back |
| R1, L1 | next, previous weapon |
| L2 | run |
| X, Y | use the item, choose the next |
| Select | objectives |
| Start | the game's menu |
| Home, or Select and Start | F12 |

## Models and skins in flash

8 MB of PSRAM is not enough for the maps unless the models and their skins are used straight from flash. The image (about 14 MB, at 0x101C0000) is built on the board from the paks, again when the paks change, or when `/quake2/assets.rebuild` exists on the card (deleted after the build). It stays across firmware updates.

The image ends at 0xFBF000 at most (`Q2_ASSETS_END`, 13.99 MB from 0x1C0000): the last 260 KB of a 16 MB chip are frank-kickstart's (the installed firmware's sector 0 at 0xFBF000, the launcher from 0xFC0000), so the game can be installed from the launcher. All the models and skins still fit, Jorg aside (loaded to PSRAM on boss2).

The flash size is detected. With 8 MB the image holds about 6 MB (the biggest models and skins are left out and load to PSRAM; big maps may then run out of memory); 2 MB is not enough for it.

It can also be built on a PC and flashed (the board then keeps it as it is):

```
tools/mkassets.py assets.bin pak2.pak pak1.pak pak0.pak
./flash.sh assets assets.bin       # picotool, at 0x101C0000
```

The PC image is for 16 MB of flash (up to 0xFBF000); for a smaller chip pass `--size $(( (8 << 20) - 0x1C0000 ))` (8 MB) to mkassets.py.

## Building

```
git submodule update --init
./build.sh M2              # build-fw/m2/m2_frank-quake2_hdmi.uf2
./build.sh M2 usb          # a development build: the USB port is a console
./flash.sh                 # flashes the development build, through the console
./release.sh 2.00          # every board's image, into release/
```

The CPU starts at 504 MHz (many TVs take no HDMI from 378), and a start that fails comes back to it; 378 MHz can be chosen in the settings; the boards whose HDMI is made by the PIO run at 504 only.

On the development build's console `~C help~` lists the commands and `~BOOT~` goes to BOOTSEL; other lines go to the Quake console.

- `tools/prof.py`: demo1's timedemo, and where the time goes, by function
- `perf start`, `perf sum`; `rstats` (edges, surfaces, XIP misses in each phase, the waits between the cores); `r_dspeeds 1` (`tools/dspeeds.py`); `sdtest`; `~C load~`
- `tools/host_render.sh`: the menus drawn on the desktop; `tools/mklogo.py`: the logo
- `tools/install-hooks.sh`: the git hooks of this repository

## License

GPL-3.0-or-later. The Quake II engine (`src/quake2`) is GPL-2.0-or-later (id Software, see `LICENSE.quake2`). Fonts: Inter, SIL Open Font License (`fonts/OFL.txt`). frank-sdk carries its own licences.

Quake II is a trademark of id Software. This project is not affiliated with or endorsed by its owners.

Mikhail Matveev, [rh1.tech](https://rh1.tech)
