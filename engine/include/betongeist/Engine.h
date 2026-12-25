// Betongeist engine: two bunkers, left and right, that push each other. Plain C++17, no plugin code.
// Inspired by the Djupviks Elektronik Bunker Archeology modules (not a copy, not affiliated).
//
//   in ─► Input ─►(+)─► room ─► Acoustics ─► filter ─┬─► static ─► Level ─┐
//                  ▲                                 │                    ├─► Mix ─► Out ─► limiter ─► out
//                  └────────── F/back ◄──────────────┘                    │
//   in ───────────────────────────── dry ─────────────────────────────────┘
//
//   The loudness of each bunker moves the OTHER one's filter and feedback (the two Push knobs of each side).
//
// The room is three short one-bit delays with feedback between them (Parts.h). The static has no speed of its own: it
// counts the cycles of the sound and divides them by 16, 32 or 64. Everything random starts from fixed numbers, and a
// bunker that has fallen silent starts from the beginning again, so the same song gives the same result.
//
// Everything runs at 2x, 4x (default) or 8x the project's sample rate (Quality; halved at 88.2 / 96 kHz, quartered at
// 176.4 / 192 kHz) and comes back down through a steep filter.

#pragma once

#include "Params.h"
#include "Parts.h"
#include "Resampling.h"

#include <atomic>

namespace bg
{
    class Engine
    {
    public:
        static constexpr int kMaxFactor = 8, kNumQualities = 3, kRoomBars = 68, kStaticBars = 132;
        static int factorFor (int quality, double sampleRate)
        {
            const int base = quality <= 0 ? 2 : (quality >= 2 ? 8 : 4);
            const int div = sampleRate >= 176000.0 ? 4 : (sampleRate >= 88000.0 ? 2 : 1);
            return base / div < 1 ? 1 : base / div;
        }

        Engine();
        void prepare (double sampleRate);
        void reset();                                                     // back to the very beginning

        // Audio thread only.
        void setParams (const Params& p) { params = p; }
        void setTransport (double bpm, bool playing, double ppq);         // ppq < -1e6: not known
        // inR may be nullptr (a mono track: both bunkers get the same). Never writes to the inputs.
        void process (const float* inL, const float* inR, float* outL, float* outR, int numSamples);

        int latencySamples() const { return latencyAll; }                 // the same at every Quality
        std::size_t memoryBytes() const { return sides[0].tank.bytes() * 2; }

        // For the panel (any thread).
        float filterNow (int s) const   { return shownHz[s].load (std::memory_order_relaxed); }
        float pushFrom (int s) const    { return shownPush[s].load (std::memory_order_relaxed); }     // 0 .. 1: how hard side s pushes the other
        float loudness (int s) const    { return shownLoud[s].load (std::memory_order_relaxed); }     // dB
        float gateNow (int s) const     { return shownGate[s].load (std::memory_order_relaxed); }     // 1 = open
        float supplyNow (int s) const   { return shownSupply[s].load (std::memory_order_relaxed); }
        float outPeak (int c) const     { return shownOut[c].load (std::memory_order_relaxed); }
        float lfoNow (int k) const      { return shownLfo[k].load (std::memory_order_relaxed); }      // the left bunker's, -1 .. 1
        bool asleep() const             { return shownAsleep.load (std::memory_order_relaxed); }
        // Bar 0 is the newest.
        float roomBar (int s, int bar) const { return roomBars[s].at (bar, kRoomBars); }
        float staticBar (int s, int bar) const { return gateBars[s].at (bar, kStaticBars); }
        // For tests: how often the static has opened, and the length of a cycle it hears (Hz).
        std::int64_t openings (int s) const { return sides[s].opened; }
        double heardHz (int s) const { return 1.0 / (double) sides[s].counter.every; }

        static float lfoValue (int shape, double phase, int lfo);          // -1 .. 1; phase counts whole cycles

    private:
        struct Ramp                                                       // a straight move to a target: no switch clicks
        {
            float v = 0.0f;
            void to (float target, float step) { v = v < target ? std::min (target, v + step) : std::max (target, v - step); }
        };
        struct Bars                                                       // a scrolling picture, written by the audio thread
        {
            static constexpr int kRing = 256;
            std::atomic<float> v[kRing];
            std::atomic<std::int64_t> head { 0 };
            void clear() { for (auto& x : v) x.store (0.0f, std::memory_order_relaxed); }
            void push (float x)
            {
                const auto h = head.load (std::memory_order_relaxed);
                v[(std::size_t) (h & (kRing - 1))].store (x, std::memory_order_relaxed);
                head.store (h + 1, std::memory_order_relaxed);
            }
            float at (int bar, int most) const
            {
                const auto i = head.load (std::memory_order_relaxed) - 1 - (std::int64_t) std::clamp (bar, 0, most - 1);
                return i < 0 ? 0.0f : v[(std::size_t) (i & (kRing - 1))].load (std::memory_order_relaxed);
            }
        };
        struct Side
        {
            Tank tank;
            Wasp wasp;
            Counter counter;
            Random noise;
            // smoothed settings
            float feedback = 0.0f, feedbackPush = 0.0f, qLog = 0.0f, filterPush = 0.0f, stat = 0.0f, input = 0.0f, inputAim = 0.0f, level = 1.0f;
            // the state of the room
            float inLow = 0.0f, inPre = 0.0f, toneLow = 0.0f, toneHigh = 0.0f, back = 0.0f, hiss = 0.0f, still = 0.0f;
            float room = 0.0f, roomSlow = 0.0f, supply = 1.0f, loud = 0.0f, tired = 0.0f, awake = 1.0f, push = 0.0f, gate = 1.0f, held = 0.0f, heldSoft = 0.0f, inPeak = 0.0f;
            bool down = false, wasShut = false;
            double waver = 0.0;
            std::int64_t opened = 0;
            int note = -1;                                                // Tempo: the note the static is on
            // worked out about 12,000 times a second
            float loopGain = 0.0f, forget = 0.0f, noiseGain = 0.0f, clock[3] = { 1.0f, 1.0f, 1.0f }, acoustics = 0.5f, closed = 0.0f, g = 0.1f, k = 1.0f, logF = 10.0f;
        };

        static float pickUp (const Side&, float x);
        void setQuality (int q);
        void clearSide (int s);
        void startAgain();
        void settle();                                                    // every smoothed setting straight to its place
        float lfoFor (int s, int to) const;
        void move (const double* lfoInc);

        Params params;
        double sr = 48000.0, overRate = 192000.0;
        int fac = 4, latencyAll = 0;
        Side sides[kNumSides];

        double lfoPhase[2] = {};                                          // whole cycles since the start (or the song's start)
        float lfoOut[2][kNumSides] = {};
        float lfoAmount[2] = {}, lfoOn[2] = {};
        int lfoTo[2] = {};
        double bpm = 120.0, ppqNow = -1.0e9, beat = 0.0;
        bool playing = false, transportNew = false;

        float acoustics = 0.5f, starve = 0.0f, filterLog = 10.0f, step = 0.0f, drone = 0.0f, mixDry = 1.0f, mixWet = 1.0f, outGain = 1.0f;
        Ramp type[kNumTypes], chopDry, listenOut;
        float guard = 1.0f;                                               // Drone off: closes the loops once the input is silent
        double quiet = 0.0;
        bool sleeping = false;

        // how fast things move (worked out in prepare and setQuality)
        float knob = 0.01f, step20 = 0.001f, knobSlow = 0.04f;
        int every = 4, untilMove = 0;
        float cStill = 0.0f, cInLow = 0.0f, cPre = 0.0f, cBack = 0.0f, cToneLow = 0.0f, cToneHigh = 0.0f, cHiss = 0.0f, hissScale = 1.0f, cRoomUp = 0.0f, cRoomDown = 0.0f,
              cLoudUp = 0.0f, cLoudDown = 0.0f, cGate = 0.0f, cHeld = 0.0f, cInPeak = 0.0f;
        float sSlow = 0.0f, sDown = 0.0f, sUp = 0.0f, sTired = 0.0f, sAwake = 0.0f;

        Upsampler up[kNumQualities][2];
        Decimator dec[kNumQualities][2];
        int qActive = 1, qPhase = 0;
        float qGain = 1.0f, qStep = 0.01f;
        int extraDelay[kNumQualities] = {};
        static constexpr int kLate = 64;
        float late[2][kLate] = {};
        int latePos = 0;

        std::atomic<float> shownHz[2], shownPush[2], shownLoud[2], shownGate[2], shownSupply[2], shownOut[2], shownLfo[2];
        std::atomic<bool> shownAsleep;
        Bars roomBars[2], gateBars[2];
        double barPhase = 0.0;
        float barRoom[2] = {}, barGate[2] = {};
        int barGateCount = 0, barTick = 0;
    };
} // namespace bg
