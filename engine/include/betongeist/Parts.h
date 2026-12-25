// Betongeist engine: the building blocks of one bunker. Header only, plain C++17.
//
//   DelayChip   one short, grainy digital delay: one-bit cells with an adaptive delta coder in front and behind (from
//               Disperson Delayed's Chip, simplified), and a clock that sags when the supply does.
//   Tank        three of them with feedback between them, one wavering slowly: how the ready-made reverb block of the
//               module's first version is generally described.
//   Wasp        a two-pole filter whose insides bend softly and lopsidedly, as filters built from logic chips do.
//   Counter     the heart of the static: squares the sound and counts its cycles.

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <vector>

namespace bg
{
    inline constexpr double kPi = 3.14159265358979323846;
    inline float onePole (double seconds, double rate) { return (float) (1.0 - std::exp (-1.0 / (std::max (1.0e-6, seconds) * rate))); }
    inline float poleHz (double hz, double rate) { return onePole (1.0 / (2.0 * kPi * hz), rate); }

    struct Random                          // xorshift: the same numbers on every computer
    {
        std::uint32_t s = 0x9E3779B9u;
        std::uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
        float unit() { return (float) (next() >> 8) * (1.0f / 16777216.0f); }           // 0 .. <1
        float both() { return 2.0f * unit() - 1.0f; }
    };

    // From Mimic-Phon (through Anamnesis): exactly linear below 0.8, bends smoothly towards 1.0 and never goes above it.
    inline float softLimit (float x)
    {
        constexpr float knee = 0.8f, room = 1.0f - knee;
        const float a = std::fabs (x);
        if (! (a > knee)) return x;
        const float y = knee + room * std::tanh ((a - knee) / room);
        return x < 0.0f ? -y : y;
    }

    // The adaptive delta coder: each bit says "go up" or "go down"; a run of equal bits makes the steps bigger. It moves by
    // whole steps, once per tick of the clock, so what goes in and what comes out agree exactly and silence stays silent.
    struct DeltaCoder
    {
        float est = 0.0f, steep = 0.0f, step = 0.0f;
        unsigned run = 2;
        void reset() { est = steep = step = 0.0f; run = 2; }
        void take (bool b, float settle)
        {
            run = ((run << 1) | (b ? 1u : 0u)) & 7u;
            steep += settle * ((run == 7u || run == 0u ? 1.0f : 0.0f) - steep);
            const float e = std::max (0.0f, steep - 0.25f), s = 0.0011f + 0.75f * e * e;
            step = b ? s : -s;
        }
        void advance (float leak) { est += step; est -= leak * est; }
    };

    class DelayChip
    {
    public:
        static constexpr double kClock = 150000.0;                         // slow on purpose: the room is grainy
        static constexpr int kRing = 1 << 14;
        void setTime (double ms, std::uint32_t newSeed) { cells = (int) std::lround (kClock * ms * 0.001); seed = newSeed; if (bits.empty()) bits.assign (kRing, 0); }
        // Only the speed at which it is worked out changes with Quality, never what is in the memory.
        void prepare (double rate)
        {
            sub = std::max (1, (int) std::lround (kClock / 0.8 / rate));
            base = kClock / (rate * sub);
            leak = (float) (1.0 / (0.020 * kClock));
            settle = (float) (1.0 / (0.003 * kClock));
            tone = poleHz (8500.0, rate);
            block = poleHz (18.0, rate);
        }
        void reset()
        {
            in.reset(); out.reset();
            tick = 0; phase = 0.0; toneState = blockState = 0.0f; rnd.s = seed; nextFlip = 1000;
        }
        // clockMul: 1 = the clock at its proper speed; forget: how likely a cell is to have forgotten its bit
        float process (float x, float clockMul, float forget)
        {
            const double inc = std::min (0.999, base * (double) clockMul);
            for (int s = 0; s < sub; ++s)
            {
                phase += inc;
                if (phase < 1.0) continue;
                phase -= 1.0;
                in.advance (leak); out.advance (leak);
                const bool b = x > in.est;
                in.take (b, settle);
                bits[(std::size_t) (tick & (kRing - 1))] = b ? 1 : 0;
                ++tick;
                const std::int64_t at = tick - 1 - cells;
                bool o = at < 0 ? (tick & 1) != 0 : bits[(std::size_t) (at & (kRing - 1))] != 0;
                if (forget > 0.0f && --nextFlip <= 0) { o = ! o; nextFlip = 1 + (int) (-std::log (1.0f - rnd.unit()) / forget); }
                out.take (o, settle);
            }
            toneState += tone * (out.est - toneState);
            blockState += block * (toneState - blockState);
            return toneState - blockState;
        }
        std::size_t bytes() const { return bits.size(); }
    private:
        std::vector<std::uint8_t> bits;
        DeltaCoder in, out;
        Random rnd;
        std::uint32_t seed = 1;
        int sub = 1, cells = 6000, nextFlip = 1000;
        double base = 0.5, phase = 0.0;
        std::int64_t tick = 0;
        float leak = 0.0f, settle = 0.0f, tone = 1.0f, block = 0.0f, toneState = 0.0f, blockState = 0.0f;
    };

    class Tank
    {
    public:
        void setUp (int side)
        {
            static constexpr double ms[2][3] = { { 36.7, 49.3, 67.1 }, { 38.9, 46.1, 71.3 } };      // the two rooms are not quite alike
            for (int j = 0; j < 3; ++j) chip[j].setTime (ms[side][j], 0x1234567u + 7919u * (unsigned) (side * 3 + j));
        }
        void prepare (double rate)
        {
            for (auto& c : chip) c.prepare (rate);
            low = poleHz (6500.0, rate); high = poleHz (110.0, rate);
        }
        void reset() { for (auto& c : chip) c.reset(); for (int j = 0; j < 3; ++j) y[j] = lp[j] = lc[j] = 0.0f; }
        // supply: 1 = healthy; clock[j]: each chip's clock
        float process (float x, float supply, const float* clock, float forget)
        {
            const float sum = 0.6667f * (y[0] + y[1] + y[2]), head = std::max (0.25f, supply), unhead = 1.0f / head;
            for (int j = 0; j < 3; ++j)
            {
                const float z = kBack * (y[j] - sum);
                lp[j] += low * (z - lp[j]);
                lc[j] += high * (lp[j] - lc[j]);
                const float into = (j == 1 ? -0.62f : 0.62f) * x + lp[j] - lc[j];
                y[j] = chip[j].process (head * softLimit (into * unhead), clock[j], forget);
            }
            return 0.75f * (y[0] - y[1] + y[2]);
        }
        std::size_t bytes() const { return chip[0].bytes() * 3; }
    private:
        static constexpr float kBack = 0.90157f;                            // 60 dB in about 3.4 s before the tone losses
        DelayChip chip[3];
        float y[3] = {}, lp[3] = {}, lc[3] = {}, low = 1.0f, high = 0.0f;
    };

    struct Wasp
    {
        static constexpr float kLean = 0.07491016f;      // 1.25 tanh 0.06: at rest nothing moves
        float a = 0.0f, b = 0.0f;
        void reset() { a = b = 0.0f; }
        // weight: how much of the low, band and high output (they cross-fade when Type changes)
        float process (float x, float g, float k, const float* weight)
        {
            const float h = (x - (g + k) * a - b) / (1.0f + g * (g + k));
            const float v1 = g * h, bp = v1 + a, v2 = g * bp, lp = v2 + b;
            a = 1.25f * std::tanh (0.8f * (bp + v1) + 0.06f) - kLean;
            b = 1.6f * std::tanh ((lp + v2) * 0.625f);
            return weight[0] * lp + weight[1] * bp * k * 1.6f + weight[2] * h;
        }
    };

    // Squares the sound (with a dead zone that follows its loudness, so quiet hiss under a note is not counted) and counts
    // its cycles, as the module's comparator and counter chip do.
    struct Counter
    {
        bool high = false, shut = false;
        int count = 0;
        float peak = 0.0f, fall = 0.0f, idle = 1.0f, step = 0.0f, since = 0.0f, every = 0.01f;
        void prepare (double rate) { fall = 1.0f - onePole (0.12, rate); step = (float) (1.0 / rate); }
        void reset() { high = shut = false; count = 0; peak = 0.0f; idle = 1.0f; since = 0.0f; every = 0.01f; }
        // Gives true when the static has just opened.
        bool listen (float x, int divideBy)
        {
            peak = std::max (std::fabs (x), peak * fall);
            idle += step; since += step;
            const float zone = std::max (0.0025f, 0.42f * peak);
            if (high) { if (x < -zone) high = false; return false; }
            if (x <= zone) return false;
            high = true;
            idle = 0.0f;
            if (since < 0.1f) every += 0.15f * (since - every);              // how long a cycle takes, for Tempo
            since = 0.0f;
            if (++count < divideBy / 2) return false;
            count = 0;
            shut = ! shut;
            return ! shut;
        }
        // Nothing to count for a quarter of a second: the static stands open, so tails are not cut off.
        bool counting() const { return idle < 0.25f; }
    };
} // namespace bg
