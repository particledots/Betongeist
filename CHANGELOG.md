# Changelog

## 0.1.0 — milestone 1 of 1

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
