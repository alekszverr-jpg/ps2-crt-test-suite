#!/usr/bin/env python3
"""Optional PCSX2 smoke test using only its dedicated X11 render window.

Start the exact candidate ELF in a disposable PCSX2 profile, with audio muted,
software GS and these keyboard-to-pad mappings:
Z=Square, X=Cross, C=Circle, V=Triangle, Q=L1, E=R1, arrows=D-pad,
Return=Start, BackSpace=Select.
Usage: DISPLAY=<isolated display> python3 tests/pcsx2-x11-smoke.py OUT [--full]
Do not run against an unrelated emulator session. Requires Xlib/XTest and
ImageMagick import. Inspect the captured frames and PCSX2 logs.
"""
import ctypes as C,time,subprocess,re,sys,pathlib
from ctypes.util import find_library
X=C.CDLL(find_library("X11")); T=C.CDLL(find_library("Xtst"))
D=C.c_void_p
X.XOpenDisplay.argtypes=[C.c_char_p]; X.XOpenDisplay.restype=D
X.XStringToKeysym.argtypes=[C.c_char_p]; X.XStringToKeysym.restype=C.c_ulong
X.XKeysymToKeycode.argtypes=[D,C.c_ulong]; X.XKeysymToKeycode.restype=C.c_ubyte
X.XSetInputFocus.argtypes=[D,C.c_ulong,C.c_int,C.c_ulong]
X.XFlush.argtypes=[D]
T.XTestFakeKeyEvent.argtypes=[D,C.c_uint,C.c_int,C.c_ulong]
d=X.XOpenDisplay(None); assert d
p=pathlib.Path(sys.argv[1]); p.mkdir(exist_ok=True)
def getwin():
    tree=subprocess.check_output(["xwininfo","-root","-tree"],text=True)
    found=re.search(r'(0x[0-9a-f]+) "PS2Grid[^"]*"[^\n]*\d+x\d+',tree)
    if not found: raise RuntimeError(tree[-3000:])
    return found[1]
def focus():
    win=getwin()
    X.XSetInputFocus(d,int(win,16),2,0);X.XFlush(d)
    return win
def press(key,hold=.22,wait=.20):
    focus()
    k=X.XKeysymToKeycode(d,X.XStringToKeysym(key.encode()));assert k,key
    T.XTestFakeKeyEvent(d,k,1,0);X.XFlush(d);time.sleep(hold)
    T.XTestFakeKeyEvent(d,k,0,0);X.XFlush(d);time.sleep(wait)
def shot(name):
    win=getwin()
    subprocess.run(["import","-window",win,str(p/(name+".png"))],check=True)
    print(name,flush=True)
def run():
    time.sleep(3)
    shot("00-boot")
    press("z");shot("01-menu-en")
    press("q");shot("02-menu-ru")
    press("e");shot("03-about-ru")
    press("c");shot("04-menu-return")
    press("Right");press("Down");press("x");shot("05-color-bars")
    press("e");press("Up");shot("06-smpte-100")
    press("BackSpace");shot("07-help-hidden")
    press("BackSpace")
    press("v");shot("08-mode-preview")
    press("c");shot("09-manual-rollback")
    for mode in range(1,5):
        press("v",wait=.30);press("x",wait=.5);shot(f"10-confirm-{mode}")
    press("v",wait=.3);shot("11-auto-preview")
    time.sleep(12);shot("12-auto-rollback")
    press("z");press("q");shot("13-menu-en")
    if "--full" in sys.argv[2:]:
        press("q");press("c")
        for _ in range(3): press("Left")
        names=["geometry","overscan","pluge","color-bars","checker","convergence",
          "sharpness","color-bleed","white","gray","red","green","blue",
          "scroll-grid","drop-shadow","flicker","frame-timer","audio","av-sync"]
        for i,name in enumerate(names):
            if i>0: press("Right")
            if name=="flicker":
                shot("flicker-warning")
                press("c");shot("flicker-cancel")
                press("Right");press("x")
            if name=="frame-timer":
                shot("timer-normal")
                press("e");shot("timer-camera")
                press("Return");shot("timer-paused-a")
                time.sleep(1);shot("timer-paused-b")
                press("Return")
            if name=="audio":
                press("Return",wait=1.5);shot("audio-enabled")
                press("e");shot("audio-channel")
                press("Return",wait=.5);shot("audio-stopped")
            if name=="av-sync":
                press("Return",wait=.8);shot("av-sync-enabled")
                press("z");shot("av-sync-menu-stops")
                press("c");shot("av-sync-stopped")
            shot(f"pattern-{i:02}-{name}")
        # start+select was left unchanged in production; test emulator exit.
        focus()
        keys=[X.XKeysymToKeycode(d,X.XStringToKeysym(k)) for k in (b"Return",b"BackSpace")]
        for k in keys:T.XTestFakeKeyEvent(d,k,1,0)
        X.XFlush(d);time.sleep(.35)
        for k in keys:T.XTestFakeKeyEvent(d,k,0,0)
        X.XFlush(d);time.sleep(2)
        try:shot("exit")
        except Exception as e: print("Program window closed on exit",flush=True)
    print("SCRIPT_COMPLETE",flush=True)
run()
