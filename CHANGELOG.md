# Changelog

## 0.1.0 — milestone 1 of 1, finished 2026-12-25

- Tested in Logic by Bryn on 2026-12-25, commit f1f2b6d, in one round: works. M4 Mac mini: all steps without issues, except
  that a drone needs a software instrument track (an audio track with no audio on it stays silent). Intel Mac: installing,
  first load, Total Collapse at Quality 8x, saving and reopening, all without issues.
- Build: Actions run 51741035012, all jobs green. Engine self-test 239 checks (Linux, Apple Silicon, Intel code), plugin-layer
  check 230 checks, none failed; auval passed (Apple Silicon and Intel code); pluginval strictness 5 passed (AU and VST3).
- First build. AU (`aufx` / `Btgs` / `Pdot`) and VST3, universal binary (Apple Silicon and Intel), macOS 11 or newer, ad-hoc
  signed. In Logic: Audio Units > particledots > Betongeist.
- Two bunkers, each with Input, a three-chip grainy room, F/back, a Wasp-style filter with Q, the static, and Level.
- The static follows the pitch of the sound (÷16, ÷32, ÷64), cuts the room or the dry sound, and can lock to Logic's tempo.
- Each side's loudness pushes the other side's filter and feedback, in either direction, with Listens to and Speed.
- Shared Acoustics, Starve, Drone (off on first load), Filter with three types, Step, Link.
- Two LFOs with tempo sync, a menu of destinations and Spread; Mix, Out, an always-on output limiter, Quality 2x / 4x / 8x.
- 14 presets, level matched. They never change Quality.
- The complete control list (41 controls), stored in `check/golden/layout-0.1.0.txt`.
- The panel as approved (draft 1, 2026-12-24), 1000 x 724 units, Zoom 75% to 200%.
