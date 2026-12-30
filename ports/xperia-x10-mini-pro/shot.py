#!/usr/bin/env python3
# The screen of an old Android (no screencap in 2.1): adbd's own "framebuffer:" service. shot.py SERIAL OUT.png
import socket, struct, sys
from PIL import Image
s = socket.create_connection(("127.0.0.1", 5037), 10)
def req(x):
    s.sendall(b"%04x" % len(x) + x)
    r = s.recv(4)
    if r != b"OKAY":
        raise SystemExit("adb: %r" % (r + s.recv(200)))
def rd(n):
    b = b""
    while len(b) < n:
        c = s.recv(n - len(b))
        if not c:
            break
        b += c
    return b
req(b"host:transport:" + sys.argv[1].encode()); req(b"framebuffer:")
v = struct.unpack("<I", rd(4))[0]
if v == 16:                      # version 0: depth, size, w, h, RGB565
    size, w, h = struct.unpack("<3I", rd(12)); fmt = 16
else:                            # version 1: bpp, size, w, h, r / b / g / a offsets and lengths
    fmt, size, w, h = struct.unpack("<4I", rd(16)); rd(32)
s.sendall(b"\0")
d = rd(size)
im = Image.frombytes("RGB", (w, h), d[:w * h * 2], "raw", "BGR;16") if fmt == 16 else Image.frombytes("RGB", (w, h), d[:w * h * 4], "raw", "RGBX")
if len(sys.argv) > 3:
    im = im.rotate(int(sys.argv[3]), expand=True)
im.save(sys.argv[2]); print(w, h, fmt)
