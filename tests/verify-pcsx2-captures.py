#!/usr/bin/env python3
"""Check stable state restoration in PCSX2 captures (optional Pillow)."""
from pathlib import Path
from PIL import Image, ImageChops
import sys
p=Path(sys.argv[1])
def rgb(name):
    return Image.open(p/(name+".png")).convert("RGB")
def same(a,b):
    x,y=rgb(a),rgb(b)
    assert x.size==y.size and ImageChops.difference(x,y).getbbox() is None, (a,b)
    print("MATCH",a,b)
def distinct(a,b):
    x,y=rgb(a),rgb(b)
    assert x.size==y.size and ImageChops.difference(x,y).getbbox() is not None, (a,b)
    print("DIFFERENT",a,b)
distinct("01-menu-en","02-menu-ru")
distinct("02-menu-ru","03-about-ru")
same("02-menu-ru","04-menu-return")
distinct("05-color-bars","06-smpte-100")
distinct("06-smpte-100","07-help-hidden")
same("06-smpte-100","09-manual-rollback")
same("06-smpte-100","10-confirm-4")
same("06-smpte-100","12-auto-rollback")
if (p/"timer-paused-a.png").exists():
    same("timer-paused-a","timer-paused-b")
if (p/"flicker-cancel.png").exists():
    print("Flicker cancel: visual inspection (animated background)")
print("PASS stable capture comparisons")
