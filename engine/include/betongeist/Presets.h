// Betongeist engine: the factory presets (Logic's preset menu and the panel's). Header only, plain C++17.
//
// A preset starts from the first-load settings and changes what it needs. It never changes Quality (nor Zoom).
//
// Level matching: each preset's Out is set so that it comes out as loud as the test material goes in, within 1 dB,
// averaged over pink noise, a drum loop and a bass line (each at -18 dB RMS). The engine test measures this on every
// build ("--match" prints the Out that would match). The first one keeps the first-load Out (0 dB).

#pragma once
#include "Params.h"

namespace bg
{
namespace presets
{
    struct Info
    {
        const char* name;          // Logic's preset menu, and the panel's list
        const char* shortName;     // the panel's menu pill
        const char* line;          // the panel's line about it
    };

    inline constexpr int kNumPresets = 14;
    inline constexpr Info kInfo[kNumPresets] = {
        { "Init - Two Rooms",    "INIT - TWO ROOMS",  "first load: they take turns" },
        { "Dirty Little Room",   "DIRTY LITTLE ROOM", "just a small rough reverb" },
        { "Note Chopper",        "NOTE CHOPPER",      "high notes chop faster" },
        { "Taking Turns",        "TAKING TURNS",      "each side hushes the other" },
        { "Egging On",           "EGGING ON",         "each side excites the other" },
        { "The Chase",           "THE CHASE",         "one flees, one follows" },
        { "On the Grid",         "ON THE GRID",       "the static locks to the tempo" },
        { "Chopped Dry",         "CHOPPED DRY",       "cuts the dry sound, not the room" },
        { "Stepping Stones",     "STEPPING STONES",   "each chop steps the filter" },
        { "Concrete Weather",    "CONCRETE WEATHER",  "slow, wide and dark" },
        { "Low Supply",          "LOW SUPPLY",        "the room runs out of power" },
        { "Broken Lift",         "BROKEN LIFT",       "sags, stalls, starts again" },
        { "Plays by Itself",     "PLAYS BY ITSELF",   "Drone is on: it never stops" },
        { "Total Collapse",      "TOTAL COLLAPSE",    "everything gives way" },
    };

    // Each preset's Out (dB), from level matching.
    inline constexpr float kOutDb[kNumPresets] = { 0.0f, -3.9f, -1.2f, 2.8f, -2.0f, -0.1f, -0.4f, -0.2f, 7.0f, -1.1f, -0.3f, -0.3f, 2.8f, 2.4f };

    inline Params presetParams (int index, const Params& keep)
    {
        Params p;
        auto both = [&p] (auto fn) { for (auto& x : p.side) fn (x); };
        auto input = [&] (float v) { both ([v] (SideParams& x) { x.input = v; }); };
        auto back = [&] (float v) { both ([v] (SideParams& x) { x.feedback = v; }); };
        auto q = [&] (float v) { both ([v] (SideParams& x) { x.q = v; }); };
        auto cut = [&] (float v) { both ([v] (SideParams& x) { x.stat = v; }); };
        auto push = [&] (float filterL, float filterR, float backL, float backR)
        {
            p.side[0].filterPush = filterL; p.side[1].filterPush = filterR; p.side[0].feedbackPush = backL; p.side[1].feedbackPush = backR;
        };
        auto lfo = [&p] (int k, float hz, int shape, int to, float amount, float spread)
        {
            p.lfoRate[k] = lfoKnobFor (hz); p.lfoSync[k] = false; p.lfoShape[k] = shape; p.lfoTo[k] = to; p.lfoAmount[k] = amount; p.lfoSpread[k] = spread;
        };
        auto lfoNote = [&p] (int k, int division, int shape, int to, float amount, float spread)
        {
            p.lfoRate[k] = divisionKnob (division); p.lfoSync[k] = true; p.lfoShape[k] = shape; p.lfoTo[k] = to; p.lfoAmount[k] = amount; p.lfoSpread[k] = spread;
        };
        auto still = [&p] (int k) { p.lfoTo[k] = ToOff; p.lfoAmount[k] = 0.0f; };

        switch (index)
        {
            case 1:     // Dirty Little Room: usable on anything
                input (0.50f); back (0.35f); q (0.10f); cut (0.0f); push (0.0f, 0.0f, 0.0f, 0.0f);
                p.starve = 0.0f; p.acoustics = 0.60f; p.filter = 0.95f; p.mix = 0.42f; p.lfoAmount[0] = 0.10f;
                break;
            case 2:     // Note Chopper
                input (0.60f); back (0.30f); q (0.15f); cut (0.97f); push (0.0f, 0.0f, 0.0f, 0.0f);
                p.starve = 0.0f; p.acoustics = 0.45f; p.filter = 0.85f; p.mix = 0.80f; still (0);
                break;
            case 3:     // Taking Turns
                input (0.62f); back (0.90f); q (0.50f); cut (0.80f); push (-0.90f, -1.0f, -0.70f, -0.70f);
                p.starve = 0.12f; p.acoustics = 0.60f; p.filter = 0.73f; p.mix = 0.90f; still (0);
                break;
            case 4:     // Egging On
                input (0.55f); back (0.50f); q (0.55f); cut (0.75f); push (0.55f, 0.70f, 0.50f, 0.45f);
                p.starve = 0.05f; p.acoustics = 0.40f; p.filter = 0.38f; p.mix = 0.75f; p.speed = speedKnobFor (140.0f);
                break;
            case 5:     // The Chase
                input (0.60f); back (0.75f); q (0.60f); cut (0.85f); push (0.80f, -0.80f, -0.50f, 0.60f);
                p.starve = 0.10f; p.acoustics = 0.50f; p.filter = 0.52f; p.mix = 0.75f; p.speed = speedKnobFor (400.0f);
                break;
            case 6:     // On the Grid
                input (0.58f); back (0.50f); q (0.35f); cut (1.0f); push (-0.50f, -0.60f, 0.0f, 0.0f);
                p.starve = 0.0f; p.tempo = true; p.divisions = Div32; p.filter = 0.78f; p.mix = 0.70f;
                break;
            case 7:     // Chopped Dry
                input (0.45f); back (0.60f); q (0.20f); cut (0.95f); push (-0.40f, -0.50f, -0.20f, -0.20f);
                p.starve = 0.0f; p.chops = ChopDry; p.filter = 0.80f; p.mix = 0.35f; p.listens = ListenRoom;
                break;
            case 8:     // Stepping Stones
                input (0.60f); back (0.45f); q (0.68f); cut (0.55f); push (-0.25f, -0.30f, 0.0f, 0.0f);
                p.starve = 0.0f; p.filterType = TypeBand; p.step = 0.80f; p.filter = 0.55f; p.mix = 0.80f; p.divisions = Div64;
                break;
            case 9:     // Concrete Weather
                input (0.55f); back (0.92f); q (0.30f); cut (0.35f); push (-0.50f, -0.60f, -0.45f, -0.40f);
                p.starve = 0.15f; p.acoustics = 0.25f; p.filter = 0.55f; p.divisions = Div64; p.speed = speedKnobFor (900.0f); p.mix = 0.70f;
                lfo (0, 0.05f, ShapeRandomSmooth, ToFilter, 0.35f, 1.0f); lfo (1, 0.08f, ShapeSine, ToAcoustics, 0.20f, 0.6f);
                break;
            case 10:    // Low Supply
                input (0.60f); back (0.50f); q (0.30f); cut (0.60f); push (-0.40f, -0.40f, 0.20f, 0.20f);
                p.starve = 0.55f; p.acoustics = 0.55f; p.filter = 0.80f; p.mix = 0.75f;
                lfo (0, 0.12f, ShapeTriangle, ToStarve, 0.20f, 1.0f);
                break;
            case 11:    // Broken Lift
                input (0.70f); back (0.60f); q (0.45f); cut (0.70f); push (0.45f, -0.60f, 0.20f, -0.20f);
                p.starve = 0.50f; p.acoustics = 0.45f; p.filter = 0.62f; p.mix = 0.80f;
                lfoNote (0, 4, ShapeSquare, ToStarve, 0.45f, 1.0f); lfoNote (1, 10, ShapeRandomSteps, ToFilter, 0.30f, 0.5f);
                break;
            case 12:    // Plays by Itself
                input (0.50f); back (1.0f); q (0.35f); cut (0.85f); push (-0.95f, -0.90f, -0.80f, -0.70f);
                p.drone = true; p.starve = 0.50f; p.acoustics = 0.40f; p.filter = 0.72f; p.speed = speedKnobFor (450.0f); p.mix = 0.85f; still (0);
                break;
            case 13:    // Total Collapse
                input (0.85f); back (0.90f); q (0.60f); cut (1.0f); push (0.90f, -1.0f, 0.60f, -0.80f);
                p.starve = 0.95f; p.acoustics = 0.65f; p.filter = 0.70f; p.step = 0.40f; p.mix = 1.0f; p.divisions = Div16;
                lfo (0, 0.30f, ShapeRandomSmooth, ToStarve, -0.35f, 1.0f); lfo (1, 0.70f, ShapeRandomSteps, ToAcoustics, 0.40f, 1.0f);
                break;
            default: break;
        }
        p.out = levelKnobFor (kOutDb[std::clamp (index, 0, kNumPresets - 1)]);
        p.quality = keep.quality;
        return p;
    }
} // namespace presets
} // namespace bg
