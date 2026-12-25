// Betongeist engine: every setting the engine reads, and the curves that turn knob positions into sound settings.
// Plain C++17, no plugin code. The panel's and Logic's read-outs use the same functions, so the number shown is the
// number heard.
//
// The list matches the plugin's control list, which is fixed from the first build (0.1.0): 41 controls.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdio>

namespace bg
{
    inline constexpr int kNumSides = 2;                             // 0 = left bunker, 1 = right bunker

    // ------------------------------------------------------------------------------------------ menus (order fixed forever)

    enum FilterType { TypeLow = 0, TypeBand, TypeHigh, kNumTypes };
    enum Divisions { Div16 = 0, Div32, Div64, kNumDivs };           // the module's three speeds
    enum Chops { ChopRoom = 0, ChopDry = 1 };                       // what the static cuts (and listens to)
    enum ListensTo { ListenRoom = 0, ListenOut = 1 };               // the loudness that pushes: before or after the static
    enum LfoShape { ShapeSine = 0, ShapeTriangle, ShapeSawUp, ShapeSawDown, ShapeSquare, ShapeRandomSteps, ShapeRandomSmooth, kNumShapes };
    enum LfoTo { ToOff = 0, ToFilter, ToFeedback, ToAcoustics, ToStarve, ToStatic, ToInput, kNumTos };

    // ------------------------------------------------------------------------------------------ curves

    inline float unit (float v) { return std::clamp (v, 0.0f, 1.0f); }
    inline float bi (float v) { return std::clamp (v, -1.0f, 1.0f); }

    // Input (0..1): how hard the sound is pushed into the room, -6 .. +32 dB; off at 0.
    inline constexpr float kInputMinDb = -6.0f, kInputRangeDb = 38.0f;
    inline float inputDb (float v) { return kInputMinDb + kInputRangeDb * unit (v); }
    inline float inputGain (float v) { return std::pow (10.0f, inputDb (v) / 20.0f) * std::min (1.0f, unit (v) / 0.04f); }

    // Filter (0..1): 45 Hz .. 13 kHz, exponential. Q (0..1): 0.55 .. 19.8.
    inline constexpr float kFilterMinHz = 45.0f, kFilterMaxHz = 13000.0f;
    inline float filterHz (float v) { return kFilterMinHz * std::pow (kFilterMaxHz / kFilterMinHz, unit (v)); }
    inline float filterKnobFor (float hz) { return std::log (std::clamp (hz, kFilterMinHz, kFilterMaxHz) / kFilterMinHz) / std::log (kFilterMaxHz / kFilterMinHz); }
    inline float filterQ (float v) { return 0.55f * std::pow (36.0f, unit (v)); }
    inline constexpr float kPushOct = 5.0f;                         // Push at full: the filter moves up to 5 octaves
    inline constexpr float kLfoOct = 4.0f, kStepOct = 3.0f;

    inline constexpr int kDivideBy[kNumDivs] = { 16, 32, 64 };

    // Speed (0..1): how fast the loudness that pushes falls, 30 ms .. 2 s.
    inline float speedMs (float v) { return 30.0f * std::pow (66.6667f, unit (v)); }
    inline float speedKnobFor (float ms) { return std::log (std::clamp (ms, 30.0f, 2000.0f) / 30.0f) / std::log (66.6667f); }

    // The notes Tempo can choose from (in beats, a bar is 4), slowest first.
    inline constexpr int kNumNotes = 15;
    inline constexpr double kNoteBeats[kNumNotes] = { 4.0, 2.0, 1.5, 4.0 / 3.0, 1.0, 0.75, 2.0 / 3.0, 0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125, 1.0 / 12.0, 0.0625 };

    // Level and Out (0..1): silent at 0, 0 dB at 0.72, +12 dB at full.
    inline constexpr float kLevelUnity = 0.72f;
    inline float levelGain (float v)
    {
        v = unit (v);
        if (v <= kLevelUnity) { const float r = v / kLevelUnity; return r * r * r; }
        return std::pow (10.0f, 12.0f * (v - kLevelUnity) / (1.0f - kLevelUnity) / 20.0f);
    }
    inline float levelDb (float v) { const float g = levelGain (v); return g <= 1.0e-6f ? -120.0f : 20.0f * std::log10 (g); }
    inline float levelKnobFor (float dB)
    {
        if (dB <= 0.0f) return kLevelUnity * std::pow (10.0f, dB / 60.0f);
        return kLevelUnity + (1.0f - kLevelUnity) * std::min (dB, 12.0f) / 12.0f;
    }

    // Mix (0..1): both at full in the middle; only the dry sound at 0, only the bunkers at 1.
    inline float dryGain (float m) { return std::min (1.0f, 2.0f * (1.0f - unit (m))); }
    inline float wetGain (float m) { return std::min (1.0f, 2.0f * unit (m)); }

    inline float lfoHz (float v) { return 0.01f * std::pow (2000.0f, unit (v)); }                 // 0.01 .. 20 Hz
    inline float lfoKnobFor (float hz) { return std::log (std::clamp (hz, 0.01f, 20.0f) / 0.01f) / std::log (2000.0f); }
    inline constexpr int kNumDivisions = 16;                                                     // LFO Sync: one cycle, slowest first
    inline constexpr double kDivisionBeats[kNumDivisions] = { 32.0, 16.0, 8.0, 4.0, 2.0, 1.5, 4.0 / 3.0, 1.0, 0.75, 2.0 / 3.0,
                                                              0.5, 0.375, 1.0 / 3.0, 0.25, 1.0 / 6.0, 0.125 };
    inline constexpr const char* kDivisionNames[kNumDivisions] = { "8 bars", "4 bars", "2 bars", "1 bar", "1/2", "1/4 D", "1/2 T", "1/4",
                                                                   "1/8 D", "1/4 T", "1/8", "1/16 D", "1/8 T", "1/16", "1/16 T", "1/32" };
    inline int divisionIndex (float v) { return std::clamp ((int) (unit (v) * (float) kNumDivisions), 0, kNumDivisions - 1); }
    inline float divisionKnob (int i) { return ((float) i + 0.5f) / (float) kNumDivisions; }
    inline float spreadDegrees (float v) { return 180.0f * unit (v); }                            // between the left and the right bunker

    inline void formatHz (float hz, char* buf, int size)
    {
        if (hz >= 9995.0f) std::snprintf (buf, (size_t) size, "%.1f kHz", hz / 1000.0f);
        else if (hz >= 999.5f) std::snprintf (buf, (size_t) size, "%.2f kHz", hz / 1000.0f);
        else std::snprintf (buf, (size_t) size, "%.0f Hz", hz);
    }

    // ------------------------------------------------------------------------------------------ settings

    struct SideParams
    {
        float input = 0.6f;
        float feedback = 0.62f;
        float feedbackPush = -0.6f;        // -1 .. +1: what the OTHER side's loudness does to this side's feedback
        float q = 0.45f;
        float filterPush = -0.8f;          // .. and to this side's filter
        float stat = 0.9f;                 // how deep the static cuts
        float level = kLevelUnity;
    };

    struct Params
    {
        SideParams side[kNumSides];
        float acoustics = 0.55f;
        float starve = 0.08f;
        bool drone = false;
        float filter = 0.665f;             // 1.9 kHz
        int filterType = TypeLow;
        float step = 0.0f;
        int divisions = Div32;
        int chops = ChopRoom;
        bool tempo = false;
        int listens = ListenOut;
        float speed = 0.5049f;             // 250 ms
        bool link = false;                 // on: the right bunker uses the left one's knobs
        float lfoRate[2] = { 0.35628f, 0.28125f };    // 0.15 Hz; 1/2 with Sync
        int lfoShape[2] = { ShapeSine, ShapeRandomSmooth };
        bool lfoSync[2] = { false, true };
        int lfoTo[2] = { ToAcoustics, ToOff };
        float lfoAmount[2] = { 0.24f, 0.0f };
        float lfoSpread[2] = { 1.0f, 0.5f };
        float mix = 0.62f;
        float out = kLevelUnity;
        int quality = 1;                   // 2x / 4x / 8x

        Params() { side[1].filterPush = -0.9f; }
        const SideParams& used (int s) const { return side[link ? 0 : s]; }
    };
} // namespace bg
