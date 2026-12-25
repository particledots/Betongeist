# Betongeist

An original AU / VST3 audio effect for Logic Pro: two small, broken rooms, left and right, that push each other around,
inspired by the Djupviks Elektronik Bunker Archeology modules, mainly the Stereo version. It is not a copy, contains no
Djupviks Elektronik artwork, and is not affiliated with Djupviks Elektronik. The modules are electronics without firmware;
the published build guides, panel pictures and descriptions were used only to understand how they behave.

In Logic: **Audio Units > particledots > Betongeist** (an audio effect: put it in an Audio FX slot, mono, mono to stereo, or
stereo).

Status: **finished. 0.1.0 (milestone 1 of 1) tested in Logic on both Macs on 2026-12-25: works.**

## Installing

Unzip the `Betongeist-macOS` package and double-click `Install-Unofficial-Plugin.command` (it asks for your Mac password
once and installs the AU). `INSTALL.txt` in the package has the manual steps too. Universal binary (Apple Silicon and Intel),
macOS 11 or newer, ad-hoc signed.

## What it does

```
in ─► Input ─►(+)─► room ─► Acoustics ─► filter ─┬─► static ─► Level ─┐
               ▲                                 │                    ├─► Mix ─► Out ─► limiter ─► out
               └────────── F/back ◄──────────────┘                    │
in ───────────────────────────── dry ─────────────────────────────────┘

        left bunker's loudness ──► right bunker's filter and feedback
        right bunker's loudness ─► left bunker's filter and feedback
```

**The static** is the heart of it: it chops the sound, and it has no speed of its own. It counts the cycles of the sound and
divides them by 16, 32 or 64, so high notes chop fast and low notes slowly. Chords, drums and noise make it stutter.

| Each bunker | What it does |
|---|---|
| Input | How hard the sound is pushed into the room, -6 to +32 dB. Off at 0. |
| F/back | How much of the room goes back into itself. The tail gets longer all the way up. |
| Push (beside F/back) | What the **other** side's loudness does to this side's feedback: plus raises it, minus lowers it. |
| Q | The filter's resonance. |
| Push (under the filter) | What the **other** side's loudness does to this side's filter, up to 5 octaves up (plus) or down (minus). |
| Static | How deep the chops cut. At 0 you hear the reverb alone. |
| Level | This side's level (0 dB at about 2:00, +12 dB at full). |

| Shared | What it does |
|---|---|
| Acoustics | The tone of both rooms, dark to bright. A brighter room also chops faster. |
| Starve | Takes the rooms' power away: the pitch sags, the memory forgets, the room drops out and comes back. |
| Drone | **Off**: when the input stops, the sound dies away, whatever the settings. **On**: the rooms keep themselves going, also with nothing coming in. |
| Filter, Type | The filter of both sides, 45 Hz to 13 kHz; low, band or high pass. The gold mark in each picture is where the knob points, NOW is where it has been pushed to. |
| Step | At every opening of the static the filter jumps to a new place, taken from the sound at that moment. |
| Divisions | The three speeds: ÷16 fast, ÷32, ÷64 slow. |
| Chops | **Room**: the static cuts the reverb. **Dry**: it listens to the dry sound and cuts that; the reverb stays whole. |
| Tempo | The sound still chooses the speed, but it is rounded to the nearest note of Logic's tempo and locked to the beat. |
| Listens to | The loudness that pushes: the **Room** before the static, or the **Out**put behind it (then the chops push too). |
| Speed | How quickly a side's push lets go, 30 ms to 2 s. |
| Link | The right bunker uses the left one's knobs. |
| LFO 1, LFO 2 | Rate 0.01 to 20 Hz, or a length from 8 bars to 1/32 with Sync. Seven shapes. To: Filter, Feedback, Acoustics, Starve, Static or Input. Spread sets the two sides apart, up to opposite. |
| Mix | Dry and bunkers, both at full in the middle. |
| Out | Output level. The last limiter is always on: untouched below -3 dB, never above -0.2 dB. |
| Quality | Oversampling 2x / 4x (default) / 8x, halved at 88.2 and 96 kHz and quartered at 176.4 and 192 kHz. The latency is the same at every setting. |
| Zoom | Window size 75% to 200% (saved with the project). |

**Pushing.** Both sides' Push knobs to minus: they take turns, one hushes the other. Both to plus: they egg each other on. One
of each: one flees, the other follows. A side's loudness tires within a second or two, so neither can hold the other down for
good. With a mono sound the two rooms still drift apart, because they are not quite alike.

**Drone and Logic.** Logic can stop running an effect once its input is silent. The plugin always tells Logic that its tail
never ends, so that this does not cut a drone off. With Drone off, the engine itself goes to sleep once the tail is over; a
silent track then costs next to nothing.

To let it play by itself, put it on a **software instrument track** with any synth loaded: it then plays even while Logic is
stopped, and no notes are needed (tested in Logic). On an audio track with no audio on it there is no sound: the plugin plays
only while Logic runs it, and Logic does not seem to run effects there.

**The same every time.** Everything random starts from fixed numbers. An offline bounce always starts from the same place, and
after a silence long enough for the tail to end the rooms start from the beginning again.

### Factory presets

In Logic's preset menu and on the panel. They never change Quality (or Zoom). All except the first are level matched:
averaged over pink noise, a drum loop and a bass line they come out as loud as the dry sound, within 1 dB (checked on every
build).

Init - Two Rooms, Dirty Little Room, Note Chopper, Taking Turns, Egging On, The Chase, On the Grid, Chopped Dry, Stepping
Stones, Concrete Weather, Low Supply, Broken Lift, Plays by Itself (the only one with Drone on), Total Collapse.

## The panel

The gold "sections" look of the particledots plugins: colours, fonts and drawing helpers copied unchanged from Anamnesis
0.3.1's `Style.h` under this plugin's own namespace; only the panel size and the title's place are its own. 1000 x 724 units
at 100%.

- The two bunkers are mirrored, with the shared controls between them. Each shows what is ringing in its room, its filter as it
  is now, its static opening (tall) and closing (flat), and its loudness.
- Solid gold lines are sound. Dashed ones are a side's loudness on its way to push the other. They change with Chops and
  Listens to, so they always show the true connections.
- The cream arc around a Push knob shows how far that side is being pushed right now.
- A control that does nothing at the moment is dimmed.
- The fixed artwork is drawn once into a stored picture, and again only when something in it changes. 30 times a second only
  the live parts are redrawn. Nothing is drawn while the window is closed.

## From the module to the plugin

| Module | Plugin |
|---|---|
| Input, per side | Input |
| Acoustics, Filter, Divisions | the same, shared |
| Q, per side | Q |
| Filter CV, Feedback CV | the two Push knobs, driven by the other side |
| Amp CV | Static |
| Modulation (first version, MkII) | Starve and Drone |
| Source | Listens to (this version's reading of it) |
| Static In (first version, MkII) | Chops: Dry |
| Output, Reverb | Level; Static at 0 |
| Envelope outputs | the loudness lights and the push |
| Clock output | Step, and the picture of the static |
| CV inputs | LFO 1 and LFO 2 |

**Confirmed** from the build guides, panel pictures and published descriptions: the reverb block pushed to its limits, the
static driven by the sound's own frequency and closing when its control goes high, the divisions 16, 32 and 64 (from the
build thread), Modulation starving the reverb and droning without input, the MkII's Wasp-style filter, each side's loudness
going to the other side's filter and feedback, Acoustics, Filter and Divisions being shared on the Stereo panel.

**Worked out, not confirmed**: Acoustics as a tone control between a dark and a bright branch in front of the static (from the
parts around that knob in the first version's build guide; there is no published schematic).

**This version's choices, not the module's**: where the filter sits (behind the room, inside the feedback loop) and its three
types, what Listens to does, pushes that also work in reverse, the tiring, a static for each side, the static standing open
when there is nothing to count, Tempo, Step (an idea of the same maker's Gats module), Link, the LFOs, Drone as a switch, tails
that always end with it off, the feedback that eases off as the room gets loud, Mix, the limiters, and every time and range.

Pitch Snap and the scales are not included: nothing in this effect plays a note.

## Controls and codes

All 41 controls were fixed in 0.1.0 (ids, order, ranges, menus), so automation and saved projects never break. They are
listed in `check/golden/layout-0.1.0.txt`, which every build checks. Anything new is added at the end.

AU type `aufx`, plugin code `Btgs` (used by no other particledots plugin), manufacturer `Pdot`, bundle id
`com.particledots.betongeist`, internal name `Betongeist`.

## Later (ideas, not built unless asked)

- A Size knob for the rooms.
- A side chain for the push or the static.
- Separate outputs to Logic for the reverb and the static.

## How it is built and checked

GitHub Actions builds everything; nothing is compiled on a Mac by hand. Every push runs:

1. **Engine self-test** (`engine/tests`, plain C++; on Linux and on the Mac runner): the chop speed against the pitch at 44.1 to
   192 kHz, on single notes, a chord, drums and noise; Tempo on the beat; Input, F/back and Acoustics over their travel; 40
   settings whose tails must end in complete silence with Drone off; ten minutes of droning; five minutes of full-scale noise
   with everything at full; every preset and 24 random settings watched for a side falling silent or standing still; the
   same bounce twice, bit for bit; Mix 0 as the exact dry sound; Level, Link, filter types, Step, the LFOs; every knob and
   switch thrown without clicks; random automation of everything at seven sample rates; the first-load sound; the presets'
   levels. **CPU, with a hard limit for the heaviest setting at 48 kHz: 2x under 9%, 4x under 14%, 8x under 26% of one core.**
2. **Plugin-layer check** (`check/`, `BetongeistCheck`): the control list, saved projects, hosting like Logic, the real
   latency, Logic's tempo and bar, offline bounces, Drone, the panel at five zoom sizes (the title in the drawn pixels, every
   text, every value and menu entry, no overlaps, dimming, the flow lines, the stored artwork, the live areas, the drawing
   cost), the presets, heavy automation, and every read-out. It also draws the `panel-pictures` download.
3. **macOS build**: AU and VST3, universal, ad-hoc signed; Apple's **auval** (Apple Silicon and Intel) and **pluginval**
   (strictness 5, AU and VST3). Any failure makes the build red. Then the package with the shared installer and INSTALL.txt.

Layout: `engine/` (the sound: plain C++17, no JUCE, reusable), `plugin/` (the AU / VST3 wrapper, controls, panel), `check/`,
`tools/install/` (the shared installer, unchanged).

## Reused code (all from particledots repos)

- **Disperson Delayed**: the repo layout, workflow, check program, README and CHANGELOG style, preset system, installer, the
  one-bit delay chip (simplified, and stepped once per clock tick so that silence stays silent), the output limiter, the LFOs,
  the oversampling and the panel's controls.
- **Anamnesis**: `Style.h`, the fonts, the loop limiter (there from Mimic-Phon).
- **New**: the three-chip room, Starve, the Wasp-style filter, the static with Tempo and Step, the push, the presets and the
  panel layout.

Fonts: Space Grotesk and Marcellus (SIL Open Font License, licences in `plugin/Fonts/`), both built into the plugin.

## Test results

**Milestone 1 (0.1.0), 2026-12-25: works.** Tested by Bryn in one round, commit f1f2b6d, Actions run 51741035012 (all jobs
green; auval passed as Apple Silicon and as Intel code; pluginval strictness 5 passed for AU and VST3).

- **M4 Mac mini** (macOS Tahoe, Logic Pro 11.2.2), no issues: installing, the panel as in the approved draft; first load on a
  drum loop; Note Chopper chopping faster on high notes; On the Grid on the beat; no preset much louder or quieter than the
  others; no clicks from Filter, Acoustics, F/Back and Input; settings coming back after saving and reopening the project.
- **Drone** (M4 Mac mini, preset Plays by Itself): on a software instrument track with a synth loaded it plays by itself, also
  while Logic is stopped. On an audio track with no audio on it there is no sound (see "Drone and Logic").
- **Intel Mac** (macOS 12.7.8, Logic Pro 10.7.8), no issues: installing, the panel and first load, Total Collapse at Quality
  8x without dropouts, saving and reopening.
