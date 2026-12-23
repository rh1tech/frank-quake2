#!/usr/bin/env python3
#
# frank-quake2 — the timedemo of demo1 over the development build's USB
# console, and where core 0's time goes in it, by function: frank-sdk's
# sampler ("~C prof US~"), the symbols from the ELF.
#
#   tools/prof.py [ELF] [TOP] [LINE...]      each LINE goes to the console first ("cfg vsync 0")
#
# Copyright (c) 2026 Mikhail Matveev <xtreme@rh1.tech>
# SPDX-License-Identifier: GPL-3.0-or-later
import bisect, collections, glob, os, re, subprocess, sys, time
import serial

elf = sys.argv[1] if len(sys.argv) > 1 else glob.glob("build-fw/m2-usb/*.elf")[0]
top = int(sys.argv[2]) if len(sys.argv) > 2 else 40
port = os.environ.get("CONSOLE") or glob.glob("/dev/cu.usbmodem213101")[0]
s, b = None, b""


def rd(sec):
    global s, b
    end = time.time() + sec
    while time.time() < end:
        try:
            s = s or serial.Serial(port, 115200, timeout=.05)
            b += s.read(8192)
        except (OSError, serial.SerialException):   # the board starts again
            s = None
            time.sleep(.2)


def cmd(c):
    rd(.1)
    s.write(("~C " + c + "~").encode())
    rd(.3)


def until(pat, sec):
    n, end = len(b), time.time() + sec
    while time.time() < end and not re.search(pat, b[n:]):
        rd(.2)
    return re.search(pat, b[n:])


rd(.2)
for c in sys.argv[3:]:
    cmd(c)
cmd("timedemo 1")
cmd("map demo1.dm2")
until(rb"Installation", 15)
rd(1)
if top:
    cmd("prof 2400")                                # 4096 samples: 10 s
m = until(rb"\d+ frames, .*fps", 40)
print(m[0].decode() if m else "no result")
rd(1)
cmd("timedemo 0")
cmd("rstats")
rd(.6)
text = b.decode(errors="replace")
print(text[text.rfind("rstats: waitback"):] if "rstats: waitback" in text else text[-1500:])
a = text.rfind("PROF BEGIN")
if a >= 0 and top:
    pcs = [int(x, 16) for x in re.findall(r"\b[012][0-9a-f]{7}\b", text[a:text.find("PROF END", a)])]
    syms = []
    for line in subprocess.run(["arm-none-eabi-nm", "-n", "--defined-only", elf], capture_output=True, text=True).stdout.splitlines():
        p = line.split()
        if len(p) == 3 and p[1] in "tTwW":
            syms.append((int(p[0], 16) & ~1, p[2]))
    at = [k for k, _ in syms]
    n = collections.Counter()
    for pc in pcs:
        n[("sram " if pc >> 28 == 2 else "flash", syms[max(0, bisect.bisect_right(at, pc) - 1)][1])] += 1
    print(len(pcs), "samples")
    for (where, f), k in n.most_common(top):
        print("%6.2f%%  %s %s" % (100 * k / len(pcs), where, f))
