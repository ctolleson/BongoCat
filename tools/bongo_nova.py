#!/usr/bin/env python3
"""
Host-side demo: render/animate the bongo cat on the SSD1306 via a Binho Nova
acting as the I2C host (instead of the STM32). Reuses the firmware's frame data
from Core/Inc/bongo_frames.h.

Requires the binho-host-adapter package:
    python3 -m venv .venv && ./.venv/bin/pip install binho-host-adapter
(see https://github.com/ctolleson/BinhoControllerClaude for a standalone tool.)

Wiring: OLED SCL/SDA/VCC/GND -> Binho Nova (single master; disconnect from the
Nucleo first). Binho Mission Control must have the port released.

Note: the Nova's writeI2C caps at 16 bytes/call. A full 1024-byte frame is 64
USB round-trips (~0.58 s), so `animate` draws the static cat once and then
repaints only the ~180-byte arm region that changes between frames (~13
writes/frame) -> ~8-9 fps. The STM32 does a full frame in ~23 ms at 400 kHz.

Usage:
    bongo_nova.py frame [name]        # draw one frame (default paws_on_air)
    bongo_nova.py animate [seconds]   # drumming loop for N seconds (default 15)
"""
import os
import re
import sys
import time

from binhoHostAdapter import binhoHostAdapter, binhoUtilities

HDR = os.path.join(os.path.dirname(os.path.abspath(__file__)),
                   "..", "Core", "Inc", "bongo_frames.h")
W, H, YOFF = 128, 40, 12
ADDR = 0x3C

hdr = open(HDR).read()

def arr(name):
    m = re.search(name + r"\[\]\s*=\s*\{(.*?)\};", hdr, re.S)
    return [int(x, 16) for x in re.findall(r"0x[0-9a-fA-F]+", m.group(1))]

FRAMES = {n: arr("bongo_" + n) for n in
          ("paws_on_air", "left_paw_on_table", "right_paw_on_table", "paws_on_table")}

def build_fb(frame):
    fb = bytearray(1024)
    bw = (W + 7) // 8
    for fy in range(H):
        for fx in range(W):
            if (frame[fy * bw + fx // 8] >> (7 - (fx % 8))) & 1:
                y = fy + YOFF
                fb[(y // 8) * 128 + fx] |= (1 << (y % 8))
    return fb

INIT = [0xAE,0xD5,0x80,0xA8,0x3F,0xD3,0x00,0x40,0x8D,0x14,0x20,0x00,
        0xA1,0xC8,0xDA,0x12,0x81,0xCF,0xD9,0xF1,0xDB,0x40,0xA4,0xA6,0xAF]

def cmd(b, data):
    for i in range(0, len(data), 16):
        b.writeI2C(0, ADDR, 0x00, data[i:i + 16])

def draw(b, fb):
    cmd(b, [0x21, 0, 127, 0x22, 0, 7])          # full window, horizontal mode
    for i in range(0, len(fb), 16):
        b.writeI2C(0, ADDR, 0x40, list(fb[i:i + 16]))

def _diff_box(fbs):
    """Bounding box (p0,p1,c0,c1) of bytes that differ between any frames."""
    diff = [i for i in range(1024) if len({fb[i] for fb in fbs}) > 1]
    if not diff:
        return (0, 7, 0, 127)
    pages = [i // 128 for i in diff]; cols = [i % 128 for i in diff]
    return (min(pages), max(pages), min(cols), max(cols))

def draw_box(b, fb, box):
    """Repaint only the given page/column rectangle (much fewer writes)."""
    p0, p1, c0, c1 = box
    cmd(b, [0x21, c0, c1, 0x22, p0, p1])
    region = [fb[p * 128 + c] for p in range(p0, p1 + 1) for c in range(c0, c1 + 1)]
    for i in range(0, len(region), 16):
        b.writeI2C(0, ADDR, 0x40, region[i:i + 16])

def connect():
    devs = binhoUtilities.binhoUtilities().listAvailableDevices()
    if not devs:
        sys.exit("No Binho device found (is Mission Control holding the port?).")
    b = binhoHostAdapter.binhoHostAdapter(devs[0])
    b.setOperationMode(0, 'I2C'); b.setClockI2C(0, 400000); b.setPullUpStateI2C(0, 'ENABLED')
    return b

FB = {n: build_fb(f) for n, f in FRAMES.items()}

def main():
    mode = sys.argv[1] if len(sys.argv) > 1 else "frame"
    b = connect()
    cmd(b, INIT)
    if mode == "frame":
        name = sys.argv[2] if len(sys.argv) > 2 else "paws_on_air"
        t0 = time.time(); draw(b, FB[name]); print(f"drew {name} in {time.time()-t0:.2f}s")
    else:
        dur = float(sys.argv[2]) if len(sys.argv) > 2 else 15.0
        box = _diff_box(list(FB.values()))      # only the arms move
        L, R, BOTH, AIR = ("left_paw_on_table", "right_paw_on_table",
                           "paws_on_table", "paws_on_air")
        # drum groove: single taps, quick L/R rolls, and lots of double-paw slams
        pattern = [L, AIR, R, AIR, BOTH, AIR, L, R, BOTH, BOTH, AIR,
                   R, L, R, L, BOTH, BOTH, AIR]
        draw(b, FB["paws_on_air"])              # full static frame once
        t_end = time.time() + dur
        n = 0
        while time.time() < t_end:
            draw_box(b, FB[pattern[n % len(pattern)]], box); n += 1  # arm region only
        draw_box(b, FB["paws_on_air"], box)     # settle on idle
        print(f"animated {n} frames over ~{dur:.0f}s (box={box})")
    b.close()

if __name__ == "__main__":
    main()
