# Changelog

All notable changes to PS2 CRT Test Suite are documented here.

## 1.6-rc.1 (unreleased)

- Add English/Russian language switching in the pattern menu and an embedded
  Cyrillic 5×7 bitmap font, including Ё/ё. Translate all menu entries, help,
  timer/audio labels and safety/exit dialogs.
- Add an About screen with version, license, attribution and repository URL.
- Render text with pixel-aligned rows and consistent CRT-readable sizing;
  avoid help showing through modal menus. Keep the four SD modes and pattern
  geometry/signal values unchanged.
- Add native input, mode-rollback, localization and rendering regression
  tests; generate labelled host previews plus PCSX2 screenshots of the exact
  candidate ELF. PAL and NTSC emulator smoke tests (four modes, rollback,
  all 19 patterns, menu/locale/About, paused timer and muted audio controls).
- Do not persist language/preferences yet. Physical PS2 verification of
  this candidate remains pending.

## [1.5] - 2026-12-30

- Add SMPTE EG 1-style color bars with 75% and 100% levels, based on
  [jrupinski's contribution](https://github.com/jrupinski/ps2-crt-test-suite-smpte/commit/46b38e38fd01bba3aa1792b0fba4849cd8a601c0).

- Count vertical blank interrupts in Frame Timer and report missed updates.
- Add a 16-bit binary camera view and nominal video refresh rate.
- Add stereo channel, mono, opposite-phase, and sine-wave reference tests.
- Add a repeating flash and sound pulse test for relative A/V timing.
- Embed PS2SDK audio modules to retain a standalone ELF.
- Fix audio startup, pulse buffering, and shutdown issues found during
  physical console testing.

## [1.4] - 2026-12-21

- Added adjustable checkerboard, PLUGE and nominal IRE fields, colour bars,
  convergence, and full-screen colours.
- Added vertical scrolling, Drop Shadow controls, and per-pattern reset.
- Grouped all 17 patterns into categories with in-menu descriptions.
- Added confirmation before the first Flicker test of each session.
- Centralized the version and pinned the PS2DEV release archive in CI.

## [1.3] - 2026-07-15

- Added Scroll Grid with six selectable speeds and both directions.
- Added moving Drop Shadow, adjustable Flicker, and camera-friendly Frame Timer
  patterns.
- Added pause/resume control for all dynamic patterns.
- Expanded the pattern menu to two columns for 17 total patterns.
- Kept all four safe SD modes and their rollback behaviour unchanged.

## [1.2.2] - 2026-07-14

- Updated the cloud build to `actions/checkout@v7` and
  `actions/upload-artifact@v7`, both using Node.js 24.
- Renamed the workflow and build artifact for the current project branding.
- Added this changelog and structured GitHub issue forms for bug and hardware
  compatibility reports.
- Kept the calibration patterns and video-mode implementation unchanged.

## [1.2.1] - 2026-07-14

- Renamed the project to PS2 CRT Test Suite.
- Updated the repository description, search topics, documentation, and
  in-application title.
- Retained the `PS2Grid.elf` filename for OPL and launcher compatibility.

## [1.2] - 2026-07-14

- Added a quick pattern-selection menu.
- Expanded the suite to 13 patterns with convergence, pixel-accurate sharpness,
  colour-bleed, checkerboard, and full-field tests.
- Verified the new menu and patterns on a physical PlayStation 2 connected to a
  JVC AV-2130SE CRT television.

## [1.1] - 2026-07-14

- Added PAL 576i/288p and NTSC 480i/240p modes with automatic region detection.
- Added safe ten-second video-mode preview with manual and automatic rollback.
- Added `Start + Select` exit support.

## [1.0] - 2026-07-14

- Initial public release with five calibration patterns.

[1.5]: https://github.com/alekszverr-jpg/ps2-crt-test-suite/compare/v1.4...v1.5
[1.4]: https://github.com/alekszverr-jpg/ps2-crt-test-suite/compare/v1.3...v1.4
[1.3]: https://github.com/alekszverr-jpg/ps2-crt-test-suite/compare/v1.2.2...v1.3
[1.2.2]: https://github.com/alekszverr-jpg/ps2-crt-test-suite/compare/v1.2.1...v1.2.2
[1.2.1]: https://github.com/alekszverr-jpg/ps2-crt-test-suite/compare/v1.2...v1.2.1
[1.2]: https://github.com/alekszverr-jpg/ps2-crt-test-suite/compare/v1.1...v1.2
[1.1]: https://github.com/alekszverr-jpg/ps2-crt-test-suite/compare/v1.0...v1.1
[1.0]: https://github.com/alekszverr-jpg/ps2-crt-test-suite/releases/tag/v1.0
