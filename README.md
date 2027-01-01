# PS2 CRT Test Suite

A standalone CRT calibration and video test-pattern suite for PlayStation 2.
It supports 240p, 288p, 480i, and 576i output and produces a single
`PS2Grid.elf` with no external images or data files. The legacy ELF filename is
kept for compatibility with existing OPL and launcher configurations.

[Russian documentation / Документация на русском](README_RU.md)

[Changelog](CHANGELOG.md)

[Roadmap](ROADMAP.md)

## v1.6 release candidate

This development build adds a bilingual English/Russian UI and a fully embedded
Cyrillic bitmap font. Open the pattern menu with **Square**; **L1** switches
between English and Russian, **R1** opens About, and **Circle** returns to the
same menu selection. English remains the startup default; the language choice
is session-only and does not touch the memory card. The four safe SD modes and
the default measurement patterns are unchanged.

The screenshots below are actual 640×480 PCSX2 captures of this release candidate
using a PAL console BIOS and software GS rendering. They are not measurements
or photographs of a physical PS2. The full gallery was captured in NTSC
480i with the unmodified candidate ELF; the separate host previews are from
the same C code using a test rasterizer. Verify the signal on real hardware.

| English menu | Russian menu |
| --- | --- |
| ![English menu](docs/screenshots/pcsx2-menu-en.png) | ![Russian menu](docs/screenshots/pcsx2-menu-ru.png) |
| ![About in Russian](docs/screenshots/pcsx2-about-ru.png) | ![SMPTE bars with Russian help](docs/screenshots/pcsx2-smpte-ru.png) |

[All 19 PCSX2 captures](docs/screenshots/pcsx2-patterns-ru.png) ·
[Frame Timer](docs/screenshots/pcsx2-timer-ru.png) ·
[Audio Test](docs/screenshots/pcsx2-audio-ru.png) ·
[Flicker warning](docs/screenshots/pcsx2-flicker-warning.png) ·
[Video mode rollback dialog](docs/screenshots/pcsx2-mode-preview.png) ·
[Host-rendered gallery](docs/previews/patterns-ru.png)

## Download and run

For the stable build, download `PS2Grid.elf` from the latest GitHub Release, copy it to a USB drive,
and launch it with wLaunchELF/uLaunchELF. It can also be registered as an OPL
application.

The initial region is detected from the console ROM. PAL consoles start in
576i/50 and NTSC consoles start in 480i/60.

Available output modes are PAL 576i, PAL 288p, NTSC 480i, and NTSC 240p. Press
**Triangle** to preview the next mode, then **Cross** to keep it or **Circle**
to go back. If no choice is made, the previous mode is restored automatically
after ten seconds.

## Patterns

- 32-pixel geometry grid, centre axes, and circular references
- 100%, 95%, 90%, 85%, and 80% overscan frames
- grayscale steps and PLUGE black-level fields
- selectable 75% and 100% colour bars
- checkerboard with 1, 2, 4, 8, 16, or 32 output pixels per cell
- convergence crosshatch and cross markers
- one- and two-pixel vertical and horizontal sharpness fields
- colour-bleed and chroma alignment bars
- full-screen white, gray, red, green, and blue fields
- horizontally scrolling grid with six selectable speeds and directions
- alternating drop-shadow test over a moving object
- split-screen flicker comparison with four selectable frame periods
- frame timer with frame/second counters, decade indicators, and a moving marker

## Controls

- **Left / Right**: previous or next pattern
- **Cross**: next pattern
- **Square**: open or close the pattern menu
- In the menu, **Left / Right** changes the category, **Up / Down** selects
  a pattern, and **Cross** opens it
- **L1 / R1** in the pattern menu: switch English/Russian or open About
- **Circle**: return from About or close the pattern menu without changing the pattern
- **Up / Down**: change the primary setting shown in the help
- **L1 / R1**: select nominal IRE fields in PLUGE, the Scroll Grid axis, or
  the Drop Shadow background
- **Circle** in an adjustable pattern: restore its defaults
- **Start** on a dynamic pattern: pause or resume animation
- **Triangle**: preview the next video mode
- **Cross / Circle** during mode preview: keep or restore the mode
- **Select**: show or hide the on-screen help
- **Start + Select**: exit to the PS2 Browser

## Build

The GitHub Actions workflow builds and validates the ELF with the PS2DEV
v2.0.0 release archive and verifies its SHA-256. A local environment with PS2SDK and
gsKit can also build it by running `make`.

The native host tests compile the real application logic and font/translation
code with stubbed PS2 hardware APIs. Run `sh tests/run-host-tests.sh` (C99
compiler and libm), or `python3 tests/make-previews.py` to regenerate the README
previews. See [the QA checklist](tests/QA.md) for what still requires hardware.

## Feedback and compatibility reports

Use the repository issue forms to report a bug or a successful/failed hardware
test. Please include the PS2 model and region, launch method, cable type,
display model, and tested video modes. These details are essential for useful
compatibility results.

## Project status

### v1.5 tests

Color Bars supports EBU-style (L1) and SMPTE EG 1-style (R1) layouts at
nominal 75% or 100% (Up/Down). Circle restores EBU-style 75%.
The SMPTE layout includes approximate RGB -I/+Q patches and clipped
below-black PLUGE. Hide help with Select to see the full pattern.
Thanks to [jrupinski](https://github.com/jrupinski) for the SMPTE implementation.

Open Utility in the pattern menu. Frame Timer uses VBlank interrupts, displays
the nominal refresh rate, and counts skipped updates. L1 selects the normal
view, R1 selects the 16-bit binary camera view. Start pauses and Circle resets.

Audio Test uses L1/R1 to select left, right, in-phase mono or opposite-phase
stereo, and Up/Down to select 100, 440, 1000 or 4000 Hz. Start toggles playback.
Use low listening volume initially.

A/V Sync repeats a short white flash and a 1 kHz pulse about once per second.
Start toggles the test; Circle resets. The sound is requested after the video
flip, and the PS2 audio pipeline introduces an unmeasured source offset.
Treat recordings as relative A/V timing comparisons until that offset is
measured. Interlaced modes count vertical blanks (fields).

Both sound tests stop when opening the menu, changing pattern or video mode,
or exiting. The project owner checked the v1.5 release candidate on a
physical PS2 and CRT, and confirmed audio playback and exit after fixes.
Detailed timing accuracy and component signal levels remain unmeasured.

Version 1.4 was tested by the project owner on a physical PlayStation 2 and
CRT, with no issues reported during the release-candidate check.

Version 1.3 has been successfully tested by the project owner on a physical
PlayStation 2 connected to a JVC AV-2130SE CRT television. All 17 patterns, the
two-column menu, dynamic controls and pause, PAL 576i, PAL 288p, NTSC 480i,
NTSC 240p, safe automatic/manual mode rollback, and the exit command were
verified. Compatibility with every console revision, cable type, and display
is not guaranteed; please include those details when opening an issue.

## Safety

Do not leave a static pattern displayed for a long time on plasma or OLED
panels. Do not leave the full-white field on a CRT for an extended period.
The Flicker pattern alternates brightness rapidly; stop the test immediately if
it causes discomfort, dizziness, or visual symptoms.
Record the original values before changing a television's service-menu settings.

Released under the [MIT License](LICENSE).
