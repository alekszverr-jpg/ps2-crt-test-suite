# v1.6 release-candidate QA

## Native host test and build

- On Linux with C99 compiler, run `sh tests/run-host-tests.sh`; the harness
  compiles the actual app, translation and font sources with test doubles for
  GSKit, libpad and the audio service. Tests cover all 19 patterns across both
  languages and all four existing modes, menu/category traversal, held-button
  edge detection, state-preserving language change and About, per-pattern
  L1/R1 controls, flicker confirmation, manual/automatic mode rollback,
  UTF-8 Cyrillic glyph coverage, extreme parameter labels and text bounds.
- Static measurement pattern frames match across languages with help hidden.
- The framebuffer preview approximates the logical GS primitives. It cannot
  validate PS2 GS rasterization, interlacing, analog levels, VBlank/audio
  timing, gamepad hardware or exit to OSDSYS.
- Build using the pinned PS2DEV v2.0.0 archive from CI (SHA-256 verified),
  then inspect the MIPS/ELF32 header. No external fonts or images are needed.
- Recreate README previews with `python3 tests/make-previews.py`; test images
  are stored under `docs/previews`. They are labelled host-rendered previews.

## PCSX2 2.6.3 smoke test — passed, 2027-01-01

Used the production ELF (not an instrumented or mock build), independent
disposable PAL SCPH-70004 and NTSC-U SCPH-39001 BIOS profiles, software GS,
and a deliberately muted Null audio output. Both profiles booted their
corresponding initial mode (PAL 576i / NTSC 480i). In each profile:

- Keyboard-mapped pad controls correctly opened the English menu, switched to
  Russian, entered About and returned. The returned menu image matched exactly.
- Selected EBU Color Bars, switched to SMPTE 100% and hid/restored help.
- Confirmed all four SD modes, then returned to the starting mode.
- Manually cancelled preview and allowed the automatic rollback to expire.
  The restored frame matched the original SMPTE 100% frame pixel-for-pixel
  after manual rollback, four-mode cycle, and timed rollback.
- Returned to English.

In the NTSC profile additionally opened and captured all 19 test patterns.
Flicker warning/cancel/confirm worked. Frame Timer camera view and pause were
verified; two paused frames one second apart matched exactly. Audio Test
initialized LIBSD and audsrv and showed playback enabled, channel switching
and stop. A/V Sync showed active and stopped when opening the menu. Audible
output and latency were **not** checked (emulator muted). Start+Select
returned to the BIOS Browser. No save data were included in the release.

See the actual PCSX2 screenshots under `docs/screenshots`. For a repeatable X11
smoke test use `tests/pcsx2-x11-smoke.py` with its documented isolated profile
and keyboard mapping, then `tests/verify-pcsx2-captures.py` (Pillow required).
This is emulator evidence, not physical signal calibration.

## Physical acceptance (not marked as passed by host tests)

1. Boot the candidate ELF through OPL/wLaunchELF on PAL and NTSC consoles if
   possible. Verify initial video mode and English startup.
2. Square opens pattern menu. L1 toggles the language, R1 opens About. Circle
   returns to the same selection; check all letters and the two menu rows.
   Switch category and open patterns; check Russian/English help and hide
   it using Select. Confirm Select remains a help toggle outside the menu.
3. Preview each of the four SD modes using Triangle. Cross confirms; Circle
   restores; no input restores the prior mode after the countdown. During
   the dialog L1/R1 do not change menu language or open About. Confirm text
   is sharp and not cropped in both progressive/interlaced modes.
4. At safe brightness levels, test all static patterns, particularly
   isolated EBU/SMPTE 75% and 100% calibration bars and pixel patterns.
   No analog-level accuracy is implied by host or emulator tests.
5. Scroll Grid / Drop Shadow / Flicker: settings, Start pause,
   Circle reset. Confirm Flicker warning appears before first use, and
   cancel returns without flashing.
6. Frame Timer: both views, count progression, pause and reset. Measure using
   camera or signal capture if needed; interlaced counts vertical fields.
7. At low volume, verify the channel/frequency tests and A/V Sync. Opening
   the menu, changing pattern/mode and exiting must stop audio. Measure
   actual A/V source offset separately.
8. Start+Select returns to the PS2 Browser. Restart: English default and no
   card writes. Report PS2 model, cable, scaler/display and output modes.

480p/576p are deliberately not introduced in this candidate.
