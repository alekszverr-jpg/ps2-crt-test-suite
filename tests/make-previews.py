#!/usr/bin/env python3
"""Regenerate README previews from the native test rasterizer, not PCSX2."""
from pathlib import Path
import struct
import subprocess
import tempfile
import zlib

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / "docs" / "previews"
SELECTED = {
    "menu-en-2": "menu-en",
    "menu-ru-2": "menu-ru",
    "about-ru-3": "about-ru",
    "color-bars-ru-2": "smpte-ru",
    "frame-timer-ru-2": "timer-ru",
    "flicker-warning-ru-3": "flicker-warning-ru",
    "mode-warning-ru-3": "mode-warning-ru",
}
def chunk(name, data):
    return struct.pack(">I", len(data)) + name + data + struct.pack(">I", zlib.crc32(name + data) & 0xFFFFFFFF)
def png(path, width, height, rgb):
    stride = width * 3
    data = b"".join(b"\x00" + rgb[i:i + stride] for i in range(0, len(rgb), stride))
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)) +
                     chunk(b"IDAT", zlib.compress(data, 9)) + chunk(b"IEND", b""))
def load_ppm(path):
    magic, dims, maxval, rgb = path.read_bytes().split(b"\n", 3)
    w, h = map(int, dims.split())
    assert magic == b"P6" and maxval == b"255" and len(rgb) == w * h * 3
    return w, h, rgb
def resized(w, h, rgb, dw, dh):
    out = bytearray(dw*dh*3)
    for y in range(dh):
        src_row = (y*h//dh)*w
        for x in range(dw):
            si = (src_row+x*w//dw)*3
            di = (y*dw+x)*3
            out[di:di+3] = rgb[si:si+3]
    return bytes(out)
def main():
    OUT.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        subprocess.run(["sh", str(ROOT/"tests/run-host-tests.sh"), tmp], check=True)
        for src, dst in SELECTED.items():
            w, h, rgb = load_ppm(Path(tmp)/(src+".ppm"))
            png(OUT/(dst+".png"), 640, 480, resized(w,h,rgb,640,480))
        # Small overview of all 19 original test patterns in order; no synthetic art.
        names = ["geometry","overscan","pluge","color-bars","checker","convergence",
                 "sharpness","color-bleed","white","gray","red","green","blue",
                 "scroll-grid","drop-shadow","flicker","frame-timer","audio","av-sync"]
        tw, th, gap = 320, 240, 6
        gw, gh = tw*4+gap*5, th*5+gap*6
        sheet = bytearray([35]*(gw*gh*3))
        for i,name in enumerate(names):
            w,h,rgb=load_ppm(Path(tmp)/(name+"-ru-2.ppm"))
            tile=resized(w,h,rgb,tw,th)
            ox,oy=gap+(i%4)*(tw+gap),gap+(i//4)*(th+gap)
            for y in range(th):
                off=((oy+y)*gw+ox)*3
                sheet[off:off+tw*3]=tile[y*tw*3:(y+1)*tw*3]
        png(OUT/"patterns-ru.png",gw,gh,bytes(sheet))
if __name__ == "__main__":
    main()
