# PS2 CRT Test Suite Roadmap

This roadmap describes the intended direction of the project. It is not a
fixed release schedule: priorities may change after hardware testing and user
feedback.

The current stable release is **v1.5**. Development remains focused on safe SD
video modes, useful measurements, predictable controls, and a single
self-contained ELF.

## Completed milestones

- [x] **v1.0** — initial geometry grid and standalone ELF.
- [x] **v1.1** — PAL/NTSC SD modes, safe mode preview and rollback, and exit to
  the PS2 Browser.
- [x] **v1.2** — expanded static test suite and pattern menu.
- [x] **v1.2.1–v1.2.2** — project rename, documentation, compatibility-report
  forms, and maintenance work.
- [x] **v1.3** — Scroll Grid, Drop Shadow, Flicker, Frame Timer, dynamic
  controls, pause, and the two-column menu.
- [x] **v1.4** — interactive calibration, categorized menu, pattern help,
  safety confirmation, and reproducible build configuration.
- [x] **v1.5** — VBlank timing, camera counter, audio tests, A/V sync,
  and SMPTE-style color bars.

Version 1.3 was successfully tested on a physical PlayStation 2 connected to a
JVC AV-2130SE CRT television in PAL 576i, PAL 288p, NTSC 480i, and NTSC 240p.

## v1.4 — Interactive calibration

Version 1.4 turns several fixed patterns into adjustable tools.
The goal is to improve practical calibration value without making the program
harder to operate.

### Adjustable patterns

- [x] Checkerboard cell sizes: 1, 2, 4, 8, 16, and 32 output pixels.
- [x] Selectable full-field brightness levels.
- [x] Adjustable convergence-grid spacing.
- [x] 75% and 100% colour bars.
- [x] Additional PLUGE levels and nominal 0–100 IRE reference fields.
- [x] Horizontal and vertical Scroll Grid directions.
- [x] Drop Shadow speed and background controls.
- [x] Per-pattern reset to safe defaults.
- [x] On-screen display of the active parameter values.

Common controls are **Up/Down** for the primary parameter,
**L1/R1** for a secondary parameter, **Start** for pause, and **Circle** for
reset. Controls are context-sensitive and shown on screen.

### Navigation and help

- [x] Organize patterns into Geometry, Color, Sharpness, Motion, and Utility
  categories.
- [x] Add a short purpose and usage description for every pattern.
- [x] Show a first-use safety warning before the Flicker test.
- [x] Keep every existing pattern reachable with a controller only.

### Technical foundation

- [x] Replace the drawing switch with a descriptor table for names,
  descriptions, categories, drawing, and animation capability.
- [x] Remove hard-coded dynamic-pattern indices.
- [x] Store the application version in one central location.
- [x] Enable and resolve useful compiler warnings, including `-Wall` and
  `-Wextra` where supported by the PS2 toolchain.
- [x] Pin the CI toolchain to a release archive and SHA-256 checksum.

### v1.4 acceptance criteria

The owner reported no issues in the release-candidate hardware check.
Individual regression results have yet to be recorded for the detailed items below.

- [ ] Existing v1.3 patterns and controls pass regression testing.
- [ ] PAL 576i, PAL 288p, NTSC 480i, and NTSC 240p all work.
- [ ] Mode confirmation, manual rollback, and ten-second automatic rollback
  remain reliable.
- [ ] Dynamic patterns pause, resume, reset, and change parameters correctly.
- [x] The ELF remains self-contained and requires no external assets.
- [x] The release candidate is tested on a physical PlayStation 2 and CRT.

## v1.5 — Timing, audio/video synchronization, and signal calibration

This milestone focuses on timing measurements, audio output, and component
video signal calibration.

- [x] Tie the Frame Timer to VBlank interrupts and show the nominal 50/60 Hz
  cadence of the selected mode.
- [x] Detect and display missed updates where practical.
- [x] Add a camera-friendly timer mode with large binary frame indicators.
- [x] Add left/right channel, mono, phase, and reference-tone audio tests.
- [x] Add a flash and sound test for estimating A/V latency.
- [x] Add SMPTE-style color bars for component (YPbPr) gain calibration,
  alongside the existing EBU-style bars (requested in
  [issue #4](https://github.com/alekszverr-jpg/ps2-crt-test-suite/issues/4)).
- [ ] Verify SMPTE-style bars and signal levels on compatible hardware.

The project owner tested the release candidate on physical hardware and
confirmed that audio playback and exit worked after fixes. Quantitative
timing accuracy, source-side flash-to-sound offset, and component signal
levels remain to be measured.

## v1.6 — Bilingual interface (release candidate)

- [x] Embedded Cyrillic bitmap font and optional Russian interface, including all
  pattern descriptions, help, timer/audio text and safety/exit dialogs.
- [x] About screen with the version, license, contributor credit and repository
  address.
- [x] Native host regression suite; reproducible host-preview generator.
- [x] PCSX2 smoke test on PAL and NTSC BIOS profiles; all four modes,
  rollback, menu/locale/About, 19 pattern captures, pause, muted audio control
  and exit to Browser. README screenshots are from the actual candidate ELF.
- [ ] Verify the candidate with controller, all four SD modes, visible glyphs,
  audio, frame timing and exit on physical PS2; see tests/QA.md.
- [ ] Publish v1.6 after successful hardware acceptance.

## Future candidates

- [ ] Safe persistence of user preferences, if it does not complicate recovery.
- [ ] Physical PS2 screenshots and short demonstrations of each pattern.
- [ ] Community-maintained compatibility results covering console revisions,
  cables, scalers, and displays.

## Experimental video modes

480p, 576p, and other non-SD modes are deliberately outside the default safe
mode list. They may be explored later in a separate experimental build or
module with:

- a prominent compatibility warning;
- the same timed automatic rollback used by the safe modes;
- testing on hardware that is known to accept the selected signal.

These modes will not be promoted to the main build until they can be tested
properly. The currently documented JVC AV-2130SE test setup is an SD CRT and
cannot validate 480p or 576p output.

## Project principles

- Preserve a safe, usable picture after mode changes.
- Validate release candidates on physical hardware, not only in emulators.
- Prefer measurement value and clarity over a larger pattern count.
- Keep the application usable offline as one ELF with no external assets.
- Do not modify a television's service-menu settings automatically.
- Do not claim instrument-grade color calibration without measurement hardware.

Suggestions and hardware test reports are welcome through GitHub Issues.
