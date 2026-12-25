// Betongeist engine self-test. Plain C++, no Logic, no JUCE. Exits with an error if any check fails.
// "--match" prints the Out level that would level-match each preset.

#include <betongeist/Engine.h>
#include <betongeist/Presets.h>

#include <chrono>
#include <cstdio>
#include <functional>
#include <random>
#include <string>
#include <vector>

using namespace bg;

static int checks = 0, failures = 0;
#define CHECK(cond, ...)                                          \
    do {                                                          \
        ++checks;                                                 \
        if (! (cond)) {                                           \
            std::printf ("FAIL line %d: %s   ", __LINE__, #cond); \
            std::printf (__VA_ARGS__);                            \
            std::printf ("\n");                                   \
            ++failures;                                           \
        }                                                         \
    } while (0)

using V = std::vector<float>;
struct Out { V l, r; };

// ------------------------------------------------------------------------------------------ helpers

// Only the bunkers heard, nothing pushing, nothing moving, the static off.
static Params plain()
{
    Params p;
    for (auto& x : p.side) { x.input = 0.5f; x.feedback = 0.0f; x.feedbackPush = x.filterPush = 0.0f; x.q = 0.1f; x.stat = 0.0f; x.level = kLevelUnity; }
    p.acoustics = 0.5f; p.starve = 0.0f; p.filter = 1.0f; p.lfoTo[0] = p.lfoTo[1] = ToOff; p.mix = 1.0f;
    return p;
}

static Out run (Engine& e, const V& l, const V& r, int block = 512, const std::function<void (long)>& before = {})
{
    Out o; o.l.assign (l.size(), 0.0f); o.r.assign (l.size(), 0.0f);
    for (std::size_t i = 0; i < l.size(); i += (std::size_t) block)
    {
        if (before) before ((long) i);
        const int n = (int) std::min<std::size_t> ((std::size_t) block, l.size() - i);
        e.process (l.data() + i, r.data() + i, o.l.data() + i, o.r.data() + i, n);
    }
    return o;
}
static Out once (const Params& p, double sr, const V& in, int block = 512)
{
    Engine e; e.setParams (p); e.prepare (sr);
    return run (e, in, in, block);
}
static V sine (double sr, double seconds, double hz, float amp)
{
    V v ((std::size_t) (sr * seconds));
    for (std::size_t i = 0; i < v.size(); ++i) v[i] = amp * (float) std::sin (2.0 * kPi * hz * (double) i / sr);
    return v;
}
static V noise (double sr, double seconds, float amp, unsigned seed)
{
    V v ((std::size_t) (sr * seconds));
    std::mt19937 g (seed); std::uniform_real_distribution<float> u (-amp, amp);
    for (auto& x : v) x = u (g);
    return v;
}
static double rms (const V& v, std::size_t a = 0, std::size_t b = (std::size_t) -1)
{
    b = std::min (b, v.size());
    double s = 0.0;
    for (std::size_t i = a; i < b; ++i) s += (double) v[i] * v[i];
    return b > a ? std::sqrt (s / (double) (b - a)) : 0.0;
}
static double dB (double x) { return 20.0 * std::log10 (std::max (1.0e-12, x)); }
static double amplitudeAt (const V& v, std::size_t a, std::size_t b, double hz, double sr)
{
    b = std::min (b, v.size());
    double re = 0.0, im = 0.0, ws = 0.0;
    for (std::size_t i = a; i < b; ++i)
    {
        const double w = 0.5 - 0.5 * std::cos (2.0 * kPi * (double) (i - a) / (double) (b - a - 1));
        re += w * v[i] * std::cos (2.0 * kPi * hz * (double) i / sr);
        im += w * v[i] * std::sin (2.0 * kPi * hz * (double) i / sr);
        ws += w;
    }
    return 2.0 * std::sqrt (re * re + im * im) / ws;
}
static double peakOf (const Out& o)
{
    double m = 0.0;
    for (std::size_t i = 0; i < o.l.size(); ++i)
    {
        if (! std::isfinite (o.l[i]) || ! std::isfinite (o.r[i])) return 1.0e9;
        m = std::max (m, (double) std::max (std::fabs (o.l[i]), std::fabs (o.r[i])));
    }
    return m;
}
// Energy above "hz" (a click on a low tone shows up here).
static double highest (const V& v, double sr, double hz, std::size_t from)
{
    double worst = 0.0, x1[4] = {}, y1[4] = {};
    const double c = std::exp (-2.0 * kPi * hz / sr);
    for (std::size_t i = 0; i < v.size(); ++i)
    {
        double x = v[i];
        for (int k = 0; k < 4; ++k) { const double y = c * (y1[k] + x - x1[k]); x1[k] = x; y1[k] = y; x = y; }
        if (i >= from) worst = std::max (worst, std::fabs (x));
    }
    return worst;
}

// Test material for level matching, each at -18 dB RMS: pink noise, a drum loop and a bass line (120 bpm).
static V material (int which, double sr, double seconds)
{
    const long n = (long) (seconds * sr);
    V v ((std::size_t) n);
    std::mt19937 g (1234u + (unsigned) which);
    std::uniform_real_distribution<float> u (-1.0f, 1.0f);
    double b[7] = {}, hx = 0.0, hy = 0.0, kick = 0.0, phase = 0.0;
    for (long i = 0; i < n; ++i)
    {
        const double t = (double) i / sr;
        double x = 0.0;
        if (which == 0)
        {
            const double w = u (g);
            b[0] = 0.99886 * b[0] + w * 0.0555179; b[1] = 0.99332 * b[1] + w * 0.0750759; b[2] = 0.96900 * b[2] + w * 0.1538520;
            b[3] = 0.86650 * b[3] + w * 0.3104856; b[4] = 0.55000 * b[4] + w * 0.5329522; b[5] = -0.7616 * b[5] - w * 0.0168980;
            const double p = b[0] + b[1] + b[2] + b[3] + b[4] + b[5] + b[6] + w * 0.5362;
            b[6] = w * 0.115926;
            hy = 0.9974 * (hy + p - hx); hx = p; x = hy;
        }
        else if (which == 1)
        {
            const double beat = std::fmod (t, 0.5), eighth = std::fmod (t, 0.25);
            const int no = (int) (t / 0.5) % 4;
            if (no == 0 || no == 2) { kick += (45.0 + 80.0 * std::exp (-beat / 0.03)) / sr; x += 0.9 * std::sin (2.0 * kPi * kick) * std::exp (-beat / 0.18); }
            else x += (0.45 * u (g) + 0.3 * std::sin (2.0 * kPi * 185.0 * beat)) * std::exp (-beat / 0.09);
            const double hat = u (g);
            hy = 0.95 * (hy + hat - hx); hx = hat;
            x += 0.25 * hy * std::exp (-eighth / 0.025);
        }
        else
        {
            static const int notes[8] = { 33, 33, 45, 40, 36, 36, 48, 43 };
            const double in = std::fmod (t, 0.25);
            phase += 440.0 * std::exp2 ((notes[(int) (t / 0.25) % 8] - 69) / 12.0) / sr; phase -= std::floor (phase);
            x = (2.0 * phase - 1.0) * std::exp (-in / 0.12) * std::min (1.0, in / 0.003);
        }
        v[(std::size_t) i] = (float) x;
    }
    const float k = (float) (std::pow (10.0, -18.0 / 20.0) / rms (v));
    for (auto& x : v) x *= k;
    return v;
}

static V joined (std::initializer_list<V> parts) { V v; for (const auto& p : parts) v.insert (v.end(), p.begin(), p.end()); return v; }
static double correlation (const std::vector<double>& a, const std::vector<double>& b)
{
    const double n = (double) a.size(); double ma = 0, mb = 0, ab = 0, aa = 0, bb = 0;
    for (std::size_t i = 0; i < a.size(); ++i) { ma += a[i] / n; mb += b[i] / n; }
    for (std::size_t i = 0; i < a.size(); ++i) { ab += (a[i] - ma) * (b[i] - mb); aa += (a[i] - ma) * (a[i] - ma); bb += (b[i] - mb) * (b[i] - mb); }
    return ab / std::sqrt (aa * bb + 1.0e-20);
}

// ------------------------------------------------------------------------------------------ 1. curves

static void testCurves()
{
    const Params d;
    CHECK (std::fabs (inputDb (d.side[0].input) - 17.0f) < 0.5f && std::fabs (filterHz (d.filter) - 1950.0f) < 40.0f && std::fabs (filterQ (d.side[0].q) - 2.8f) < 0.1f
           && std::fabs (speedMs (d.speed) - 250.0f) < 1.0f && std::fabs (lfoHz (d.lfoRate[0]) - 0.15f) < 0.002f && std::string (kDivisionNames[divisionIndex (d.lfoRate[1])]) == "1/2",
           "first-load settings are the approved draft's (%.1f dB, %.0f Hz, Q %.2f, %.0f ms, %.3f Hz)", inputDb (d.side[0].input), filterHz (d.filter), filterQ (d.side[0].q), speedMs (d.speed), lfoHz (d.lfoRate[0]));
    CHECK (inputGain (0.0f) == 0.0f && inputGain (1.0f) > 39.0f, "Input: off at 0, +32 dB at full");
    CHECK (dryGain (0.0f) == 1.0f && wetGain (0.0f) == 0.0f && dryGain (1.0f) == 0.0f && wetGain (1.0f) == 1.0f && dryGain (0.5f) == 1.0f && wetGain (0.5f) == 1.0f, "Mix");
    CHECK (std::fabs (levelDb (kLevelUnity)) < 1.0e-4f && std::fabs (levelDb (1.0f) - 12.0f) < 1.0e-3f && levelGain (0.0f) == 0.0f, "Level");
    for (float hz : { 60.0f, 700.0f, 9000.0f }) CHECK (std::fabs (filterHz (filterKnobFor (hz)) / hz - 1.0f) < 1.0e-4f, "Filter knob and frequency agree at %.0f", hz);
    CHECK (! d.drone && ! d.link && ! d.tempo, "Drone, Link and Tempo are off on first load");
}

// ------------------------------------------------------------------------------------------ 2. the static follows the pitch

static V saw (double sr, double seconds, double hz, float amp)
{
    V v ((std::size_t) (sr * seconds), 0.0f);
    for (int h = 1; h * hz < 6000.0; ++h) for (std::size_t i = 0; i < v.size(); ++i) v[i] += amp * (float) (std::sin (2.0 * kPi * hz * h * (double) i / sr) / h);
    return v;
}

static void testStatic()
{
    // Cutting the dry sound: exactly the pitch divided by 16, 32 or 64, at every rate and Quality.
    double worst = 0.0;
    for (double sr : { 44100.0, 48000.0, 96000.0, 192000.0 })
        for (int div = 0; div < kNumDivs; ++div)
            for (double hz : { 82.4, 220.0, 440.0, 1318.5 })
            {
                auto p = plain(); p.chops = ChopDry; p.divisions = div; p.quality = div; p.side[0].stat = p.side[1].stat = 1.0f; p.mix = 0.0f;
                Engine e; e.setParams (p); e.prepare (sr);
                const double seconds = sr > 90000.0 ? 4.0 : 8.0;
                const V in = sine (sr, seconds, hz, 0.3f);
                run (e, in, in);
                worst = std::max (worst, std::fabs ((double) e.openings (0) - seconds * hz / kDivideBy[div]));
            }
    CHECK (worst < 1.6, "the static opens pitch / 16, / 32 or / 64 times a second (never more than %.2f openings off in 4 to 8 s)", worst);

    // In the room: higher notes chop faster, and a lower Divisions setting too, for notes played one after another.
    double rate[5] = {}; int n = 0;
    const double notes[5] = { 65.4, 130.8, 261.6, 523.3, 1046.5 };
    for (double hz : notes)
    {
        auto p = plain(); p.side[0].stat = p.side[1].stat = 0.97f; p.side[0].input = p.side[1].input = 0.6f; p.side[0].feedback = p.side[1].feedback = 0.3f; p.acoustics = 0.45f; p.filter = 0.85f;
        Engine e; e.setParams (p); e.prepare (48000.0);
        const V in = saw (48000.0, 4.0, hz, 0.2f); run (e, in, in);
        rate[n++] = 0.125 * (double) (e.openings (0) + e.openings (1));
    }
    CHECK (rate[1] > rate[0] && rate[2] > 1.3 * rate[1] && rate[3] > 1.3 * rate[2] && rate[4] > 1.3 * rate[3], "in the room, five octaves of C chop %.1f, %.1f, %.1f, %.1f, %.1f times a second", rate[0], rate[1], rate[2], rate[3], rate[4]);
    CHECK (rate[0] < 9.0 && rate[4] > 18.0, "low notes slowly, high notes fast");
    std::printf ("static: C2 to C6 chop %.1f, %.1f, %.1f, %.1f, %.1f times a second at / 32; exact for pure tones within %.2f openings\n", rate[0], rate[1], rate[2], rate[3], rate[4], worst);

    // Chords, drums, noise: it keeps going, never at a silly speed, and never stands shut for long.
    const double sr = 48000.0;
    V chord = saw (sr, 6.0, 220.0, 0.1f); { const V b = saw (sr, 6.0, 261.6, 0.1f), c = saw (sr, 6.0, 329.6, 0.1f); for (std::size_t i = 0; i < chord.size(); ++i) chord[i] += b[i] + c[i]; }
    const V kinds[3] = { chord, material (1, sr, 6.0), material (0, sr, 6.0) };
    const char* names[3] = { "a chord", "drums", "noise" };
    for (int m = 0; m < 3; ++m)
        for (int chops : { ChopRoom, ChopDry })
        {
            Params p; p.chops = chops; for (auto& x : p.side) x.stat = 1.0f; p.quality = 0;
            Engine e; e.setParams (p); e.prepare (sr);
            double shut = 0.0, longest = 0.0;
            run (e, kinds[m], kinds[m], 48, [&] (long) { if (e.gateNow (0) < 0.1f) { shut += 0.001; longest = std::max (longest, shut); } else shut = 0.0; });
            const double perSecond = (double) e.openings (0) / 6.0;
            CHECK (perSecond > 0.7 && perSecond < 70.0, "%s (%s): the static opens %.1f times a second", names[m], chops ? "dry" : "room", perSecond);
            CHECK (longest < 0.85, "%s (%s): never shut for longer than %.2f s", names[m], chops ? "dry" : "room", longest);
        }
    // When the sound has gone, the static stands open: tails are not cut off.
    {
        Params p; for (auto& x : p.side) x.stat = 1.0f;
        Engine e; e.setParams (p); e.prepare (sr);
        const V in = joined ({ material (1, sr, 2.0), V (48000 * 12, 0.0f) }); run (e, in, in);
        CHECK (e.gateNow (0) > 0.99f && e.gateNow (1) > 0.99f, "the static stands open once the sound has gone");
    }
    // Static at 0 cuts nothing.
    {
        auto p = plain(); const V in = saw (sr, 3.0, 220.0, 0.2f);
        const auto a = once (p, sr, in); p.divisions = Div16; const auto b = once (p, sr, in);
        double diff = 0.0; for (std::size_t i = 0; i < a.l.size(); ++i) diff = std::max (diff, (double) std::fabs (a.l[i] - b.l[i]));
        CHECK (diff < 1.0e-6, "Static at 0: the module's Reverb output, uncut");
    }
}

// ------------------------------------------------------------------------------------------ 3. Tempo

static void testTempo()
{
    const double sr = 48000.0;
    double worst = 0.0; int edges = 0; std::string got;
    for (double bpm : { 90.0, 120.0, 143.0 })
        for (double hz : { 110.0, 440.0 })
        {
            auto p = plain(); p.chops = ChopDry; p.tempo = true; p.side[0].stat = p.side[1].stat = 1.0f; p.mix = 0.0f; p.quality = 0;
            Engine e; e.setParams (p); e.prepare (sr);
            const V in = sine (sr, 8.0, hz, 0.3f);
            double beat = 0.0; std::int64_t last = 0; std::vector<double> at;
            run (e, in, in, 32, [&] (long i) { beat = i / sr * bpm / 60.0; e.setTransport (bpm, true, beat); if (e.openings (0) != last) { last = e.openings (0); if (i > 48000) at.push_back (beat); } });
            // every opening falls on a multiple of one note
            const double wanted = 32.0 / hz * bpm / 60.0;                       // the free speed, in beats
            double gap = 1.0e9; for (std::size_t i = 1; i < at.size(); ++i) gap = std::min (gap, at[i] - at[i - 1]);
            double note = 0.0, near = 1.0e9; for (double b : kNoteBeats) if (std::fabs (b - gap) < near) { near = std::fabs (b - gap); note = b; }
            for (double b : at) { const double off = b / note - std::floor (b / note); worst = std::max (worst, std::min (off, 1.0 - off) * note * 60.0 / bpm); ++edges; }
            CHECK (std::fabs (std::log2 (note / wanted)) < 0.45, "%.0f Hz at %.0f bpm: free it would open every %.2f beats, locked it opens every %.2f", hz, bpm, wanted, note);
        }
    CHECK (edges > 60 && worst < 0.0025, "Tempo: all %d openings lie on the beat's notes (worst %.1f ms off)", edges, worst * 1000.0);
    std::printf ("tempo: %d openings, worst %.1f ms off the note\n", edges, worst * 1000.0);
}

// ------------------------------------------------------------------------------------------ 4. the room: tails, drone, safety

static void testRoom()
{
    const double sr = 48000.0;
    // Pushed harder, it gets louder and rougher, not wilder
    double last = -99.0;
    for (float in : { 0.2f, 0.4f, 0.6f, 0.8f, 1.0f })
    {
        auto p = plain(); p.side[0].input = p.side[1].input = in;
        const V v = material (1, sr, 4.0); const auto o = once (p, sr, v);
        const double l = dB (rms (o.l)); CHECK (l > last && l < -6.0, "Input %.0f%%: %.1f dB", in * 100.0f, l); last = l;
    }
    // The tail gets longer with F/back over its whole travel
    double before = 0.0;
    for (float fb : { 0.0f, 0.4f, 0.6f, 0.8f, 1.0f })
    {
        auto p = plain(); p.side[0].feedback = p.side[1].feedback = fb; p.side[0].input = p.side[1].input = 0.6f;
        const V v = joined ({ noise (sr, 1.0, 0.3f, 3), V (48000 * 8, 0.0f) }); const auto o = once (p, sr, v);
        const double ref = rms (o.l, 24000, 48000); double t = 0.0;
        for (std::size_t i = 48000; i + 2400 < o.l.size(); i += 2400) if (dB (rms (o.l, i, i + 2400) / ref) > -40.0) t = (double) (i - 45600) / sr;
        CHECK (t > before, "F/back %.0f%%: 40 dB down after %.2f s", fb * 100.0f, t); before = t;
    }
    CHECK (before < 5.0, "with Drone off even the longest tail is 40 dB down within 5 s (%.2f)", before);
    // Acoustics goes from dark to bright, and takes the static with it
    {
        double bright[3], chops[3]; int n = 0;
        for (float a : { 0.0f, 0.5f, 1.0f })
        {
            auto p = plain(); p.acoustics = a; p.side[0].stat = p.side[1].stat = 0.0f; p.side[0].input = p.side[1].input = 0.6f;
            Engine e; e.setParams (p); e.prepare (sr); const V v = saw (sr, 4.0, 110.0, 0.2f); const auto o = run (e, v, v);
            double hi = 0.0; for (std::size_t i = 48001; i < o.l.size(); ++i) hi += (double) (o.l[i] - o.l[i - 1]) * (o.l[i] - o.l[i - 1]);
            bright[n] = dB (std::sqrt (hi / (double) (o.l.size() - 48001)) / rms (o.l, 48000)); chops[n++] = (double) e.openings (0) / 4.0;
        }
        CHECK (bright[0] + 3.0 < bright[1] && bright[1] + 3.0 < bright[2], "Acoustics: dark to bright (%.1f, %.1f, %.1f dB)", bright[0], bright[1], bright[2]);
        CHECK (chops[2] > 1.5 * chops[0], "and a brighter room chops faster (%.1f, %.1f, %.1f a second)", chops[0], chops[1], chops[2]);
    }
    // Drone off: whatever the settings, silence in ends in complete silence.
    {
        std::mt19937 g (21); std::uniform_real_distribution<float> u (0.0f, 1.0f);
        double longest = 0.0; int left = 0;
        for (int i = 0; i < 40; ++i)
        {
            Params p; p.quality = 0;
            for (auto& x : p.side) { x.input = 0.4f + 0.6f * u (g); x.feedback = i < 10 ? 1.0f : u (g); x.feedbackPush = i < 10 ? 1.0f : 2.0f * u (g) - 1.0f; x.q = i < 10 ? 1.0f : u (g); x.filterPush = 2.0f * u (g) - 1.0f; x.stat = u (g); }
            p.acoustics = u (g); p.filter = u (g); p.starve = i % 3 ? u (g) : 1.0f; p.filterType = i % 3; p.step = u (g); p.lfoTo[0] = i % kNumTos; p.lfoAmount[0] = 1.0f; p.lfoTo[1] = ToFeedback; p.lfoAmount[1] = 1.0f;
            Engine e; e.setParams (p); e.prepare (sr);
            const V v = joined ({ material (1, sr, 2.0), V (48000 * 23, 0.0f) }); const auto o = run (e, v, v);
            double t = 0.0; for (std::size_t k = 96000; k + 4800 < o.l.size(); k += 4800) if (dB (std::max (rms (o.l, k, k + 4800), rms (o.r, k, k + 4800))) > -60.0) t = (double) (k + 4800 - 96000) / sr;
            longest = std::max (longest, t);
            if (rms (o.l, 48000 * 24) > 0.0 || rms (o.r, 48000 * 24) > 0.0 || ! e.asleep()) { ++left; std::printf ("  still awake: patch %d (%.1f dB)\n", i, dB (rms (o.l, 48000 * 24))); }
        }
        CHECK (left == 0, "Drone off, 40 settings: every tail dies away completely (%d did not)", left);
        CHECK (longest < 14.0, "the longest one is below -60 dB after %.1f s", longest);
        std::printf ("tails: 40 settings, the longest below -60 dB after %.1f s, all ended in complete silence\n", longest);
        // and a silent track costs nothing and stays silent
        const auto o = once (Params(), sr, V (96000, 0.0f)); CHECK (peakOf (o) == 0.0, "first load on a silent track: complete silence");
    }
    // Drone on: it starts by itself from the first-load settings and is still playing ten minutes later.
    for (int which : { 0, 12 })
    {
        Params p = which == 0 ? Params() : presets::presetParams (12, Params()); p.drone = true; p.quality = 0;
        Engine e; e.setParams (p); e.prepare (sr);
        double lo = 1.0e9, hi = -1.0e9, start = 0.0; const V z (48000 * 5, 0.0f);
        for (int s = 0; s < 120; ++s)
        {
            const auto o = run (e, z, z); const double l = dB (std::sqrt (0.5 * (std::pow (rms (o.l), 2) + std::pow (rms (o.r), 2))));
            if (s == 0) start = l; else { lo = std::min (lo, l); hi = std::max (hi, l); }
            if (s % 40 == 0) CHECK (peakOf (o) < 1.0, "drone peak");
        }
        CHECK (start > -40.0 && lo > -34.0 && hi < -9.0, "%s with Drone on, nothing in: heard within 5 s (%.1f dB) and for 10 minutes (%.1f to %.1f dB)", which ? "Plays by Itself" : "first load", start, lo, hi);
        std::printf ("drone: %s, 10 minutes of nothing in: %.1f to %.1f dB\n", which ? "Plays by Itself" : "first load", lo, hi);
        // switched off again it dies away
        p.drone = false; e.setParams (p); const V zz (48000 * 25, 0.0f); const auto o = run (e, zz, zz);
        CHECK (rms (o.l, 48000 * 24) == 0.0 && rms (o.r, 48000 * 24) == 0.0, "Drone switched off: it dies away completely");
    }
    // .. at the default Quality, and it always comes back to both sides within a few seconds
    for (int which : { 0, 3, 12 })
    {
        auto p = presets::presetParams (which, Params()); p.drone = true;
        Engine e; e.setParams (p); e.prepare (sr); const V z (4800, 0.0f); double quiet[2] = {}, longest = 0.0;
        for (int i = 0; i < 900; ++i)
        {
            const auto o = run (e, z, z);
            for (int s = 0; s < 2; ++s) { quiet[s] = dB (rms (s == 0 ? o.l : o.r)) < -45.0 ? quiet[s] + 0.1 : 0.0; longest = std::max (longest, quiet[s]); }
        }
        CHECK (longest < 6.0, "%s droning at 4x for 90 s: neither side is quiet for longer than %.1f s", presets::kInfo[which].name, longest);
    }
    // Five minutes of full-scale noise with everything at full: always below full scale.
    for (int kind = 0; kind < 3; ++kind)
    {
        Params p; p.mix = 0.7f; p.out = 1.0f; p.quality = 0; p.drone = kind != 0; p.starve = kind == 2 ? 1.0f : 0.0f; p.filterType = kind; p.step = 1.0f; p.acoustics = kind == 0 ? 0.0f : 1.0f; p.filter = 0.8f;
        for (auto& x : p.side) { x.input = x.feedback = x.feedbackPush = x.q = x.filterPush = x.level = 1.0f; }
        p.lfoTo[0] = ToFilter; p.lfoAmount[0] = 1.0f; p.lfoTo[1] = ToInput; p.lfoAmount[1] = 1.0f;
        Engine e; e.setParams (p); e.prepare (sr);
        double mx = 0.0; std::mt19937 g (5); std::uniform_real_distribution<float> u (-1.0f, 1.0f);
        for (int s = 0; s < 300; ++s) { V in (48000); for (auto& x : in) x = u (g); mx = std::max (mx, peakOf (run (e, in, in))); }
        CHECK (mx < 1.0, "five minutes of full-scale noise, everything at full (%d): peak %.3f of full scale", kind, mx);
        std::printf ("safety: 5 min of full-scale noise, all at full, setting %d: peak %.3f\n", kind, mx);
    }
}

// ------------------------------------------------------------------------------------------ 5. the push

struct Pushed { double gap, cor, quietest; int frozen; };
static Pushed watch (const Params& p, const V& in, double skip = 3.0)
{
    const double sr = 48000.0;
    Engine e; e.setParams (p); e.prepare (sr);
    std::vector<double> a, b;
    const auto o = run (e, in, in, 480, [&] (long i) { if (i > skip * sr) { a.push_back (e.pushFrom (0)); b.push_back (e.pushFrom (1)); } });
    Pushed r { 0.0, correlation (a, b), 0.0, 0 };
    for (std::size_t i = 0; i < a.size(); ++i) r.gap += std::fabs (a[i] - b[i]) / (double) a.size();
    for (std::size_t i = (std::size_t) (skip * sr); i + 96000 <= o.l.size(); i += 96000) r.quietest = std::min (r.quietest, dB (std::min (rms (o.l, i, i + 96000), rms (o.r, i, i + 96000))));
    for (std::size_t i = 0; i + 300 <= a.size(); i += 300)
    {
        const auto x = std::minmax_element (a.begin() + (long) i, a.begin() + (long) i + 300), y = std::minmax_element (b.begin() + (long) i, b.begin() + (long) i + 300);
        if (*x.second - *x.first < 0.02 && *y.second - *y.first < 0.02) ++r.frozen;
    }
    return r;
}

static void testPush()
{
    const double sr = 48000.0;
    const V song = joined ({ material (1, sr, 15.0), material (2, sr, 15.0) });
    // A mono sound: with nothing pushing the sides move together; pushing down they take turns.
    auto p = presets::presetParams (3, Params()); p.quality = 0;
    auto free = p; for (auto& x : free.side) x.filterPush = x.feedbackPush = 0.0f;
    const auto a = watch (free, song), b = watch (p, song);
    CHECK (a.cor > 0.4 && b.cor < a.cor - 0.4 && b.gap > 1.6 * a.gap, "a mono sound: without Push the sides agree (%.2f, %.2f apart), with it they take turns (%.2f, %.2f apart)", a.cor, a.gap, b.cor, b.gap);
    // Each push really comes from the other side: with one side's Input off, only the other one is pushed.
    {
        Params q = plain(); q.side[1].input = 0.0f; for (auto& x : q.side) { x.filterPush = -1.0f; x.input = x.input * 1.2f; } q.side[1].input = 0.0f; q.filter = 0.7f;
        Engine e; e.setParams (q); e.prepare (sr); const V v = material (0, sr, 1.0); run (e, v, v);
        CHECK (e.filterNow (0) > 0.95f * filterHz (0.7f) && e.filterNow (1) < 0.3f * filterHz (0.7f), "the left's loudness moves only the right's filter (%.0f and %.0f Hz)", e.filterNow (0), e.filterNow (1));
    }
    // Every preset: no side falls silent, and they do not lock up. Then droning for a minute.
    for (int i = 0; i < presets::kNumPresets; ++i)
    {
        auto q = presets::presetParams (i, Params()); q.mix = 1.0f; q.out = kLevelUnity;
        const auto r = watch (q, song);
        CHECK (r.quietest > -50.0, "%s: neither side falls silent (quietest 2 s: %.1f dB)", presets::kInfo[i].name, r.quietest);
        CHECK (r.frozen < 3, "%s: the sides keep moving (%d of 9 stretches of 3 s stood still)", presets::kInfo[i].name, r.frozen);
        if (i == 0) std::printf ("push: first load on a mono sound: the sides are %.2f apart, correlation %.2f; Taking Turns %.2f apart, %.2f\n", r.gap, r.cor, b.gap, b.cor);
    }
    {
        auto q = presets::presetParams (12, Params()); q.quality = 0;
        const auto r = watch (q, V (48000 * 120, 0.0f), 10.0);
        CHECK (r.cor < -0.3 && r.gap > 0.2 && r.quietest > -60.0 && r.frozen < 6, "droning for two minutes the sides take turns (correlation %.2f, %.2f apart, quietest %.1f dB, %d still)", r.cor, r.gap, r.quietest, r.frozen);
    }
    // Random settings, one minute each
    {
        std::mt19937 g (8); std::uniform_real_distribution<float> u (0.0f, 1.0f);
        int silent = 0, still = 0; const V minute = joined ({ song, song });
        for (int i = 0; i < 24; ++i)
        {
            Params q; q.quality = (i / 2) % 2; q.mix = 1.0f; q.drone = i % 2 != 0; q.acoustics = u (g); q.filter = 0.35f + 0.65f * u (g); q.starve = u (g); q.divisions = i % 3; q.listens = (i / 2) % 2; q.speed = u (g);
            for (auto& x : q.side) { x.input = 0.3f + 0.7f * u (g); x.feedback = 0.3f + 0.7f * u (g); x.feedbackPush = 2.0f * u (g) - 1.0f; x.filterPush = 2.0f * u (g) - 1.0f; x.q = u (g); x.stat = u (g); }
            const auto r = watch (q, q.drone ? V (48000 * 60, 0.0f) : minute, 5.0);
            if (r.quietest < -60.0) { ++silent; std::printf ("  random %d: %.1f dB\n", i, r.quietest); }
            if (r.frozen > 12) ++still;
        }
        CHECK (silent == 0, "24 random settings, a minute each: no side falls silent (%d did)", silent);
        CHECK (still < 8, "and most keep moving (%d stood still)", still);
    }
}

// ------------------------------------------------------------------------------------------ 6. the same every time

static void testRepeatable()
{
    const double sr = 48000.0;
    const V in = material (1, sr, 6.0);
    auto same = [] (const Out& a, const Out& b) { double w = 0.0; for (std::size_t i = 0; i < a.l.size(); ++i) w = std::max (w, (double) std::max (std::fabs (a.l[i] - b.l[i]), std::fabs (a.r[i] - b.r[i]))); return w; };
    for (int i : { 0, 11, 12, 13 })
    {
        auto p = presets::presetParams (i, Params());
        Engine e; e.setParams (p); e.prepare (sr);
        const auto a = run (e, in, in); e.reset(); const auto b = run (e, in, in);
        CHECK (same (a, b) == 0.0, "%s: the same bounce twice is identical", presets::kInfo[i].name);
        CHECK (same (a, once (p, sr, in, 37)) < 1.0e-6 && same (a, once (p, sr, in, 1)) < 1.0e-6, "%s: and at block sizes 512, 37 and 1", presets::kInfo[i].name);
        if (! p.drone)
        {
            // played, stopped, silent for a while, played again without any reset
            Engine f; f.setParams (p); f.prepare (sr); const V rest (48000 * 25, 0.0f);
            const auto c = run (f, in, in); run (f, rest, rest); const auto d = run (f, in, in);
            CHECK (same (c, d) < 1.0e-5, "%s: and again after a silence (off by %.7f)", presets::kInfo[i].name, same (c, d));
        }
    }
}

// ------------------------------------------------------------------------------------------ 7. routing, movement

static void testRouting()
{
    const double sr = 48000.0;
    // Mix 0: the dry sound, untouched and lined up, at every Quality and rate
    int latency = -1; bool sameLatency = true;
    for (double rate : { 44100.0, 48000.0, 96000.0, 192000.0 })
    {
        latency = -1;
        for (int q = 0; q < 3; ++q)
        {
            Params p; p.mix = 0.0f; p.quality = q;
            Engine e; e.setParams (p); e.prepare (rate);
            const V l = sine (rate, 0.3, 440.0, 0.5f), r = sine (rate, 0.3, 300.0, 0.4f);
            const auto o = run (e, l, r);
            const auto late = (std::size_t) e.latencySamples();
            if (latency >= 0 && latency != (int) late) sameLatency = false;
            latency = (int) late;
            double worst = 0.0;
            for (std::size_t i = 4000; i < l.size(); ++i) worst = std::max (worst, (double) std::max (std::fabs (o.l[i] - l[i - late]), std::fabs (o.r[i] - r[i - late])));
            CHECK (worst < 0.0005, "Mix 0 is the dry sound at %.0f Hz, Quality %d, %d samples late (off by %.6f)", rate, q, (int) late, worst);
        }
    }
    CHECK (sameLatency, "the same latency at every Quality");
    // the same loudness and character at every Quality
    {
        double l[3]; for (int q = 0; q < 3; ++q) { auto p = presets::presetParams (2, Params()); p.quality = q; l[q] = dB (rms (once (p, sr, material (2, sr, 8.0)).l, 48000)); }
        CHECK (std::fabs (l[0] - l[1]) < 1.5 && std::fabs (l[2] - l[1]) < 1.5, "Quality does not change the loudness (%.1f, %.1f, %.1f dB)", l[0], l[1], l[2]);
    }
    // Left goes to the left bunker, right to the right one; Level
    {
        auto p = plain(); const V t = material (0, sr, 2.0), z (t.size(), 0.0f);
        Engine e; e.setParams (p); e.prepare (sr); const auto o = run (e, t, z);
        CHECK (dB (rms (o.r, 24000)) < -55.0 && dB (rms (o.l, 24000)) > -35.0, "a sound on the left stays in the left bunker (%.1f, %.1f dB)", dB (rms (o.l, 24000)), dB (rms (o.r, 24000)));
        p.side[0].level = levelKnobFor (-6.0f); Engine f; f.setParams (p); f.prepare (sr);
        CHECK (std::fabs (dB (rms (run (f, t, z).l, 24000) / rms (o.l, 24000)) + 6.0) < 0.2, "Level -6 dB");
    }
    // Link: the right bunker uses the left one's knobs
    {
        Params p; p.link = true; p.side[1].input = 0.0f; p.side[1].level = 0.0f; p.side[1].stat = 0.0f; Params q; q.side[1] = q.side[0];
        const V in = material (1, sr, 3.0); const auto a = once (p, sr, in), b = once (q, sr, in);
        double w = 0.0; for (std::size_t i = 0; i < a.l.size(); ++i) w = std::max (w, (double) std::fabs (a.r[i] - b.r[i]));
        CHECK (w == 0.0, "Link: the right bunker follows the left one's knobs");
    }
    // The filter's three types
    {
        double low[3], high[3];
        for (int t = 0; t < 3; ++t) { auto p = plain(); p.filterType = t; p.filter = filterKnobFor (900.0f); const auto o = once (p, sr, material (0, sr, 4.0));
            low[t] = dB (rms (once (p, sr, sine (sr, 3.0, 200.0, 0.02f)).l, 48000)); high[t] = dB (rms (once (p, sr, sine (sr, 3.0, 4000.0, 0.02f)).l, 48000)); CHECK (dB (rms (o.l, 48000)) > -45.0, "type %d is heard", t); }
        CHECK (low[TypeLow] > low[TypeHigh] + 12.0 && high[TypeHigh] > high[TypeLow] + 12.0 && low[TypeBand] < low[TypeLow] && high[TypeBand] < high[TypeHigh],
               "low, band and high: a low tone comes out at %.0f, %.0f, %.0f dB, a high one at %.0f, %.0f, %.0f dB", low[0], low[1], low[2], high[0], high[1], high[2]);
    }
    // Step: at every opening the filter jumps to a new place, taken from the sound
    {
        auto p = plain(); p.step = 1.0f; p.filter = 0.5f; p.quality = 0; const V in = material (0, sr, 6.0);
        Engine e; e.setParams (p); e.prepare (sr); std::vector<double> f; std::int64_t seen = -1; int jumps = 0, still = 0; double was = 0.0, most = 0.0;
        run (e, in, in, 240, [&] (long i)
        {
            // (the glide to a new place takes about 10 ms, so only blocks of 5 ms well clear of an opening are compared)
            const double now = std::log2 (e.filterNow (0));
            still = e.openings (0) == seen ? still + 1 : 0;
            seen = e.openings (0);
            if (i > 48000)
            {
                f.push_back (now);
                if (still >= 3) { most = std::max (most, std::fabs (now - was)); if (std::fabs (now - was) > 0.2) ++jumps; }
            }
            was = now;
        });
        const auto mm = std::minmax_element (f.begin(), f.end());
        CHECK (*mm.second - *mm.first > 2.0, "Step at full moves the filter over %.1f octaves", *mm.second - *mm.first);
        CHECK (jumps == 0, "and holds it still between openings (%d stray jumps, largest move %.3f octaves)", jumps, most);
    }
    // LFO shapes, song sync, every destination, Spread
    for (int s = 0; s < kNumShapes; ++s)
    {
        double lo = 9.0, hi = -9.0;
        for (int i = 0; i < 40000; ++i) { const double v = Engine::lfoValue (s, i * 0.005, 0); lo = std::min (lo, v); hi = std::max (hi, v); }
        CHECK (lo >= -1.0 && hi <= 1.0 && lo < -0.9 && hi > 0.9, "LFO shape %d covers -1 to 1 (%.2f to %.2f)", s, lo, hi);
    }
    {
        auto valueAt = [&] (double startPpq, double wantPpq)
        {
            Params p = plain(); p.lfoShape[0] = ShapeRandomSmooth; p.lfoSync[0] = true; p.lfoRate[0] = divisionKnob (3);
            Engine e; e.setParams (p); e.prepare (sr); const V n = noise (sr, 0.01, 0.1f, 1); V z (256, 0.1f), a (256), b (256); double ppq = startPpq;
            while (ppq < wantPpq) { e.setTransport (120.0, true, ppq); e.process (z.data(), z.data(), a.data(), b.data(), 256); ppq += 256.0 / sr * 2.0; }
            return (double) e.lfoNow (0);
        };
        const double a = valueAt (0.0, 33.0), b = valueAt (28.0, 33.0);
        CHECK (std::fabs (a - b) < 0.03, "a synced random LFO gives the same at the same place in the song (%.3f, %.3f)", a, b);
    }
    {
        Params p = plain(); p.quality = 0; p.filter = 0.5f; p.lfoTo[0] = ToFilter; p.lfoAmount[0] = 0.5f; p.lfoSync[0] = false; p.lfoRate[0] = lfoKnobFor (1.0f); p.lfoSpread[0] = 1.0f;
        Engine e; e.setParams (p); e.prepare (sr); std::vector<double> a, b; const V in = noise (sr, 4.0, 0.1f, 2);
        run (e, in, in, 240, [&] (long i) { if (i > 4800) { a.push_back (std::log2 (e.filterNow (0))); b.push_back (std::log2 (e.filterNow (1))); } });
        const auto m = std::minmax_element (a.begin(), a.end());
        CHECK (std::fabs (*m.second - *m.first - 4.0) < 0.2 && correlation (a, b) < -0.98, "LFO to Filter at 50%% swings 2 octaves each way (%.2f), Spread 180 degrees: the sides are opposite (%.2f)", *m.second - *m.first, correlation (a, b));
        for (int to = 1; to < kNumTos; ++to)
        {
            Params q; q.lfoTo[0] = ToOff; const V v = material (2, sr, 3.0); const auto off = once (q, sr, v); q.lfoTo[0] = to; q.lfoAmount[0] = 0.8f; q.lfoRate[0] = lfoKnobFor (3.0f); const auto on = once (q, sr, v);
            double d = 0.0; for (std::size_t i = 48000; i < v.size(); ++i) d += std::fabs (on.l[i] - off.l[i]); CHECK (d / 96000.0 > 0.003, "LFO destination %d does something (%.4f)", to, d / 96000.0);
        }
    }
}

// ------------------------------------------------------------------------------------------ 8. smoothness, automation, rates

static void testSmooth()
{
    const double sr = 48000.0;
    // Every knob and switch thrown back and forth under a low tone. The room itself is grainy and the static is meant to
    // chop, so a throw may not make anything sharper than the sharper of its two ends does when left alone.
    struct Move { const char* name; std::function<void (Params&, bool)> fn; };
    auto each = [] (float SideParams::*m, float a, float b) { return [=] (Params& p, bool x) { for (auto& s : p.side) s.*m = x ? a : b; }; };
    const std::vector<Move> moves = {
        { "Input", each (&SideParams::input, 0.2f, 0.6f) }, { "F/back", each (&SideParams::feedback, 0.0f, 0.8f) }, { "F/back Push", each (&SideParams::feedbackPush, -1.0f, 1.0f) },
        { "Q", each (&SideParams::q, 0.0f, 0.6f) }, { "Filter Push", each (&SideParams::filterPush, -0.5f, 0.5f) }, { "Static", each (&SideParams::stat, 0.0f, 0.6f) }, { "Level", each (&SideParams::level, 0.0f, 0.72f) },
        { "Acoustics", [] (Params& p, bool b) { p.acoustics = b ? 0.1f : 0.6f; } }, { "Starve", [] (Params& p, bool b) { p.starve = b ? 0.0f : 0.4f; } }, { "Drone", [] (Params& p, bool b) { p.drone = b; } },
        { "Filter", [] (Params& p, bool b) { p.filter = b ? 0.3f : 0.6f; } }, { "Type", [] (Params& p, bool b) { p.filterType = b ? TypeBand : TypeLow; } }, { "Divisions", [] (Params& p, bool b) { p.divisions = b ? Div16 : Div64; } },
        { "Listens to", [] (Params& p, bool b) { p.listens = b ? ListenRoom : ListenOut; } }, { "Speed", [] (Params& p, bool b) { p.speed = b ? 0.0f : 1.0f; } }, { "Link", [] (Params& p, bool b) { p.link = b; p.side[1].input = 0.3f; } },
        { "LFO to", [] (Params& p, bool b) { p.lfoAmount[0] = 0.3f; p.lfoTo[0] = b ? ToFilter : ToOff; } }, { "Mix", [] (Params& p, bool b) { p.mix = b ? 0.0f : 1.0f; } }, { "Out", [] (Params& p, bool b) { p.out = b ? 0.2f : kLevelUnity; } },
        { "Quality", [] (Params& p, bool b) { p.quality = b ? 0 : 2; } },
    };
    const V in = sine (sr, 6.0, 110.0, 0.15f);
    for (const auto& m : moves)
    {
        auto base = plain(); base.filter = 0.5f; base.mix = 0.6f;
        double alone = 0.0;
        for (bool b : { false, true }) { auto p = base; m.fn (p, b); const auto o = once (p, sr, in); alone = std::max (alone, std::max (highest (o.l, sr, 6000.0, 12000), highest (o.r, sr, 6000.0, 12000))); }
        auto p = base; Engine e; e.setParams (p); e.prepare (sr);
        const auto o = run (e, in, in, 256, [&] (long i) { m.fn (p, (i / 12032) % 2 != 0); e.setParams (p); });
        const double c = std::max (highest (o.l, sr, 6000.0, 12000), highest (o.r, sr, 6000.0, 12000));
        CHECK (c < 1.5 * alone + 0.0025, "%s thrown back and forth: no clicks (%.5f, left alone %.5f)", m.name, c, alone);
    }
    // The dry sound: Mix, Out, and Chops switched while the static cuts
    {
        auto p = plain(); p.mix = 0.0f; Engine e; e.setParams (p); e.prepare (sr);
        const auto o = run (e, in, in, 256, [&] (long i) { const bool b = (i / 12032) % 2 != 0; p.mix = b ? 0.0f : 0.5f; p.out = b ? 0.72f : 0.4f; p.side[0].level = 0.0f; p.side[1].level = 0.0f; e.setParams (p); });
        CHECK (highest (o.l, sr, 6000.0, 12000) < 0.0015, "Mix and Out move the dry sound without clicks (%.5f)", highest (o.l, sr, 6000.0, 12000));
    }
    // Everything automated at random, every rate
    for (double rate : { 22050.0, 44100.0, 48000.0, 88200.0, 96000.0, 176400.0, 192000.0 })
    {
        std::mt19937 g ((unsigned) rate); std::uniform_real_distribution<float> u (0.0f, 1.0f);
        Params p; Engine e; e.setParams (p); e.prepare (rate);
        const auto o = run (e, noise (rate, 12.0, 0.9f, 4), noise (rate, 12.0, 0.9f, 5), 200, [&] (long)
        {
            auto pick = [&] (int n) { return std::min (n - 1, (int) (u (g) * (float) n)); };
            auto& x = p.side[pick (2)];
            switch (pick (28))
            {
                case 0: x.input = u (g); break;          case 1: x.feedback = u (g); break;      case 2: x.feedbackPush = 2.0f * u (g) - 1.0f; break;
                case 3: x.q = u (g); break;              case 4: x.filterPush = 2.0f * u (g) - 1.0f; break; case 5: x.stat = u (g); break;
                case 6: x.level = 0.3f + 0.7f * u (g); break; case 7: p.acoustics = u (g); break; case 8: p.starve = u (g); break;
                case 9: p.drone = u (g) > 0.5f; break;   case 10: p.filter = u (g); break;       case 11: p.filterType = pick (3); break;
                case 12: p.step = u (g); break;          case 13: p.divisions = pick (3); break; case 14: p.chops = pick (2); break;
                case 15: p.tempo = u (g) > 0.5f; break;  case 16: p.listens = pick (2); break;   case 17: p.speed = u (g); break;
                case 18: p.link = u (g) > 0.6f; break;   case 19: p.lfoRate[pick (2)] = u (g); break; case 20: p.lfoShape[pick (2)] = pick (kNumShapes); break;
                case 21: p.lfoTo[pick (2)] = pick (kNumTos); break; case 22: p.lfoAmount[pick (2)] = 2.0f * u (g) - 1.0f; break; case 23: p.lfoSpread[pick (2)] = u (g); break;
                case 24: p.lfoSync[pick (2)] = u (g) > 0.5f; break; case 25: p.mix = u (g); break;
                case 26: if (u (g) < 0.1f) p.quality = pick (3); break;
                default: e.setTransport (40.0 + 200.0 * u (g), u (g) > 0.3f, 500.0 * u (g)); break;
            }
            e.setParams (p);
        });
        const double m = peakOf (o);
        CHECK (m < 1.0 && rms (o.l) > 0.001, "random automation of everything at %.0f Hz: alive and below full scale (%.3f)", rate, m);
    }
    // Bad numbers from the host, an empty block, a mono track
    {
        Params p; p.tempo = true; Engine e; e.setParams (p); e.prepare (sr);
        V a (512, 0.1f), l (512), r (512);
        e.setTransport (0.0, true, -4.0); e.process (a.data(), nullptr, l.data(), r.data(), 512);
        e.setTransport (120.0, true, -1.0e9); e.process (nullptr, nullptr, l.data(), r.data(), 512); e.process (a.data(), a.data(), l.data(), r.data(), 0);
        CHECK (std::isfinite (l[511]) && std::isfinite (r[511]), "odd input from the host is harmless");
        V bad (512, std::nanf ("")); e.process (bad.data(), bad.data(), l.data(), r.data(), 512); const V in2 = material (1, sr, 2.0); const auto o = run (e, in2, in2);
        CHECK (peakOf (o) < 1.0 && rms (o.l) > 0.005, "a broken number from the host does no lasting harm");
    }
}

// ------------------------------------------------------------------------------------------ 9. first load, presets

static void testFirstLoad()
{
    const double sr = 48000.0;
    for (int m : { 1, 2 })
    {
        const V in = material (m, sr, 8.0);
        Engine e; e.setParams (Params()); e.prepare (sr); const auto o = run (e, in, in);
        const double dry = rms (in, 48000);
        double side = 0.0, diff = 0.0; const auto lat = (std::size_t) e.latencySamples();
        for (std::size_t i = 48000; i < in.size(); ++i) { side += std::pow (o.l[i] - o.r[i], 2); diff += std::pow (o.l[i] - in[i - lat], 2); }
        const double n = (double) (in.size() - 48000);
        CHECK (dB (std::sqrt (diff / n) / dry) > -8.0 && dB (std::sqrt (side / n) / dry) > -10.0, "first load on %s: obviously different (%.1f dB) and wide (%.1f dB)", m == 1 ? "drums" : "a bass line", dB (std::sqrt (diff / n) / dry), dB (std::sqrt (side / n) / dry));
        const double perSecond = (double) (e.openings (0) + e.openings (1)) / 16.0;
        CHECK (perSecond > 2.0 && perSecond < 20.0, "first load: the static chops %.1f times a second", perSecond);
        std::printf ("first load on %s: the effect is %.1f dB against the dry sound, %.1f chops a second\n", m == 1 ? "drums" : "a bass line", dB (std::sqrt (diff / n) / dry), perSecond);
    }
}

static double presetLevel (const Params& p)
{
    double sum = 0.0;
    for (int m = 0; m < 3; ++m)
    {
        const V in = material (m, 48000.0, 16.0);
        const auto o = once (p, 48000.0, in);
        const double a = rms (o.l, 48000 * 4), b = rms (o.r, 48000 * 4);
        sum += dB (std::sqrt (0.5 * (a * a + b * b)) / rms (in, 48000 * 4));
    }
    return sum / 3.0;
}

static void testPresets (bool match)
{
    Params keep; keep.quality = 2;
    for (int i = 0; i < presets::kNumPresets; ++i)
    {
        auto p = presets::presetParams (i, keep);
        CHECK (p.quality == 2, "%s keeps Quality", presets::kInfo[i].name);
        p.quality = 1;
        if (match)
        {
            float out = 0.0f;
            for (int k = 0; k < 4; ++k) { p.out = levelKnobFor (out); out -= (float) presetLevel (p); }
            std::printf ("%-20s %.1f\n", presets::kInfo[i].name, out);
            continue;
        }
        const double l = presetLevel (p);
        if (i > 0) CHECK (std::fabs (l) < 1.0, "%s: level matched (%.2f dB)", presets::kInfo[i].name, l);
        else       CHECK (l > -2.0 && l < 4.0, "%s: %.2f dB", presets::kInfo[i].name, l);
        const auto o = once (p, 48000.0, noise (48000.0, 6.0, 0.9f, 8));
        CHECK (peakOf (o) < 1.0, "%s with loud noise: %.3f", presets::kInfo[i].name, peakOf (o));
        CHECK (p.drone == (i == 12), "only Plays by Itself switches Drone on");
    }
}

// ------------------------------------------------------------------------------------------ 10. CPU, memory

static void testCpu()
{
    Params p = presets::presetParams (13, Params());
    for (auto& x : p.side) x.feedback = 1.0f;
    p.drone = true; p.tempo = true; p.step = 1.0f; p.starve = 1.0f;
    double pct[3], high = 0.0;
    auto measure = [&] (double sr, int q)
    {
        p.quality = q;
        Engine e; e.setParams (p); e.prepare (sr);
        const V in = noise (sr, 1.0, 0.5f, 2); V l (512), r (512);
        for (int s = 0; s < 2; ++s) for (std::size_t i = 0; i + 512 <= in.size(); i += 512) e.process (in.data() + i, in.data() + i, l.data(), r.data(), 512);
        double best = 1.0e9;
        for (int t = 0; t < 5; ++t)
        {
            const auto t0 = std::chrono::steady_clock::now();
            for (std::size_t i = 0; i + 512 <= in.size(); i += 512) e.process (in.data() + i, in.data() + i, l.data(), r.data(), 512);
            best = std::min (best, std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count());
        }
        return 100.0 * best;
    };
    for (int q = 0; q < 3; ++q) pct[q] = measure (48000.0, q);
    high = measure (192000.0, 1);
    std::printf ("CPU: worst case (starved, droning, everything moving), %% of one core at 48 kHz: 2x %.2f, 4x %.2f, 8x %.2f (limits 9, 14, 26); 192 kHz at 4x %.2f\n", pct[0], pct[1], pct[2], high);
    CHECK (pct[0] < 9.0 && pct[1] < 14.0 && pct[2] < 26.0, "CPU limits (2x under 9%%, 4x under 14%%, 8x under 26%%): %.2f, %.2f, %.2f", pct[0], pct[1], pct[2]);
    // asleep: next to nothing
    {
        Engine e; e.setParams (Params()); e.prepare (48000.0); V z (48000, 0.0f), l (48000), r (48000);
        const auto t0 = std::chrono::steady_clock::now(); e.process (z.data(), z.data(), l.data(), r.data(), 48000);
        const double s = 100.0 * std::chrono::duration<double> (std::chrono::steady_clock::now() - t0).count();
        std::printf ("CPU on a silent track (Drone off): %.2f%%\n", s);
        CHECK (s < 0.5 * pct[1], "asleep it costs less (%.2f%%)", s);
    }
    Engine e; e.prepare (48000.0);
    CHECK (e.memoryBytes() < 4u << 20, "memory");
}

int main (int argc, char** argv)
{
    if (argc > 1 && std::string (argv[1]) == "--match") { testPresets (true); return 0; }
    testCurves();
    testStatic();
    testTempo();
    testRoom();
    testPush();
    testRepeatable();
    testRouting();
    testSmooth();
    testFirstLoad();
    testPresets (false);
    testCpu();
    std::printf ("engine tests: %d checks, %d failed\n", checks, failures);
    return failures == 0 ? 0 : 1;
}
