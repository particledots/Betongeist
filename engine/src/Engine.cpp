#include "betongeist/Engine.h"

#include <cstring>

namespace bg
{
namespace
{
    // The last stage, at the oversampled rate: exactly linear up to 0.7 (-3 dB), then bends towards 0.9.
    // After the way down (whose steep filter can overshoot a little) a last guard: linear up to 0.9, never above 0.98.
    template <int kneePercent, int roomPercent>
    inline float bend (float x)
    {
        constexpr float knee = 0.01f * kneePercent, room = 0.01f * roomPercent;
        const float a = std::fabs (x);
        if (a <= knee) return x;
        const float y = knee + room * std::tanh ((a - knee) / room);
        return x < 0.0f ? -y : y;
    }

    // The random shapes: a value for every cycle, always the same one (so a synced random LFO repeats with the song).
    inline float cycleValue (std::int64_t cycle, int lfo)
    {
        std::uint64_t h = (std::uint64_t) cycle * 0x9E3779B97F4A7C15ull + (std::uint64_t) (lfo + 1) * 0xD1B54A32D192ED03ull;
        h ^= h >> 32; h *= 0xD6E8FEB86659FD93ull; h ^= h >> 32; h *= 0xD6E8FEB86659FD93ull; h ^= h >> 32;
        return (float) ((double) (h >> 11) * (2.0 / 9007199254740992.0) - 1.0);
    }

    constexpr double kWaverHz[2] = { 0.37, 0.29 };
    constexpr float kWet = 1.0f;
    constexpr float kSilent = 0.001f;              // -60 dB: below this the input counts as silent
}

// Step: the sound at the moment the static opens, -1 .. 1 whatever its loudness. The incoming sound; with none, the room's.
float Engine::pickUp (const Side& B, float x)
{
    if (B.inPeak > kSilent) return bi (x / B.inPeak);
    return B.counter.peak > 0.0025f ? bi (1.4f * B.back / B.counter.peak) : 0.0f;
}

float Engine::lfoValue (int shape, double phase, int lfo)
{
    const double whole = std::floor (phase);
    const float p = (float) (phase - whole);
    const auto cycle = (std::int64_t) whole;
    switch (shape)
    {
        case ShapeTriangle:     return p < 0.25f ? 4.0f * p : (p < 0.75f ? 2.0f - 4.0f * p : 4.0f * p - 4.0f);
        case ShapeSawUp:        return 2.0f * p - 1.0f;
        case ShapeSawDown:      return 1.0f - 2.0f * p;
        case ShapeSquare:       return p < 0.5f ? 1.0f : -1.0f;
        case ShapeRandomSteps:  return cycleValue (cycle, lfo);
        case ShapeRandomSmooth:
        {
            const float a = cycleValue (cycle, lfo), b = cycleValue (cycle + 1, lfo);
            return a + (b - a) * (0.5f - 0.5f * (float) std::cos (kPi * (double) p));
        }
        default:                return (float) std::sin (2.0 * kPi * (double) p);
    }
}

Engine::Engine()
{
    for (int s = 0; s < kNumSides; ++s)
    {
        sides[s].tank.setUp (s);
        shownHz[s].store (filterHz (params.filter));
        shownPush[s].store (0.0f);
        shownLoud[s].store (-90.0f);
        shownGate[s].store (1.0f);
        shownSupply[s].store (1.0f);
        shownOut[s].store (0.0f);
        shownLfo[s].store (0.0f);
        roomBars[s].clear();
        gateBars[s].clear();
    }
    shownAsleep.store (false);
}

void Engine::prepare (double sampleRate)
{
    sr = sampleRate > 0.0 ? sampleRate : 48000.0;
    // Every Quality's filters are made now (never on the audio thread), and the latency is made the same for all three.
    latencyAll = 0;
    int own[kNumQualities] = {};
    for (int q = 0; q < kNumQualities; ++q)
    {
        const int f = factorFor (q, sr);
        for (auto& u : up[q]) u.prepare (sr, f);
        for (auto& d : dec[q]) d.prepare (sr, f);
        own[q] = (int) std::lround (up[q][0].latency() + dec[q][0].latency() - (double) (f - 1) / f);
        latencyAll = std::max (latencyAll, own[q]);
    }
    for (int q = 0; q < kNumQualities; ++q) extraDelay[q] = std::min (kLate - 1, latencyAll - own[q]);
    knob = onePole (0.010, sr);
    step20 = (float) (1.0 / (0.020 * sr));
    every = std::max (1, (int) std::lround (sr / 12000.0));
    const double slow = sr / every;
    knobSlow = onePole (0.012, slow);
    sSlow = onePole (0.090, slow); sDown = onePole (0.035, slow); sUp = onePole (0.160, slow); sTired = onePole (1.6, slow); sAwake = onePole (2.5, slow);
    qStep = (float) (1.0 / (0.006 * sr));
    reset();
}

float Engine::lfoFor (int s, int to) const
{
    float v = 0.0f;
    for (int k = 0; k < 2; ++k) if (lfoTo[k] == to && to != ToOff) v += lfoOn[k] * lfoAmount[k] * lfoOut[k][s];
    return v;
}

void Engine::settle()
{
    const Params& S = params;
    acoustics = unit (S.acoustics); starve = unit (S.starve); step = unit (S.step); drone = S.drone ? 1.0f : 0.0f;
    filterLog = std::log2 (filterHz (S.filter));
    mixDry = dryGain (S.mix); mixWet = wetGain (S.mix); outGain = levelGain (S.out);
    for (int t = 0; t < kNumTypes; ++t) type[t].v = S.filterType == t ? 1.0f : 0.0f;
    chopDry.v = S.chops == ChopDry ? 1.0f : 0.0f;
    listenOut.v = S.listens == ListenOut ? 1.0f : 0.0f;
    for (int k = 0; k < 2; ++k) { lfoTo[k] = S.lfoTo[k]; lfoOn[k] = 1.0f; lfoAmount[k] = bi (S.lfoAmount[k]); }
    for (int s = 0; s < kNumSides; ++s)
    {
        auto& B = sides[s];
        const auto& P = S.used (s);
        B.feedback = unit (P.feedback); B.feedbackPush = bi (P.feedbackPush); B.filterPush = bi (P.filterPush); B.stat = unit (P.stat);
        B.qLog = std::log2 (filterQ (P.q)); B.level = levelGain (P.level);
        B.input = B.inputAim = inputGain (P.input);
    }
}

void Engine::clearSide (int s)
{
    auto& B = sides[s];
    B.tank.reset(); B.wasp.reset(); B.counter.reset();
    B.noise.s = 0xBEEFu + (unsigned) s * 991u;
    B.inLow = B.inPre = B.toneLow = B.toneHigh = B.back = B.hiss = B.still = 0.0f;
    B.room = B.roomSlow = B.loud = B.tired = B.push = B.held = B.heldSoft = B.inPeak = 0.0f;
    B.supply = B.gate = B.awake = 1.0f;
    B.down = B.wasShut = false;
    B.waver = 0.31 * s;
    B.note = -1;
}

// The rooms, the LFOs and everything random back to where they began (nothing can be heard at this moment).
void Engine::startAgain()
{
    for (int s = 0; s < kNumSides; ++s) clearSide (s);
    for (int k = 0; k < 2; ++k) if (! (params.lfoSync[k] && playing)) lfoPhase[k] = 0.0;
    untilMove = 0;
    guard = 1.0f; quiet = 0.0;
}

void Engine::reset()
{
    settle();
    lfoPhase[0] = lfoPhase[1] = 0.0;
    beat = 0.0;
    startAgain();
    sleeping = ! params.drone;                    // nothing to do until a sound comes
    for (auto& B : sides) B.opened = 0;
    for (auto& set : up) for (auto& u : set) u.reset();
    for (auto& set : dec) for (auto& d : set) d.reset();
    std::memset (late, 0, sizeof (late));
    latePos = 0;
    setQuality (std::clamp (params.quality, 0, kNumQualities - 1));
    qPhase = 0; qGain = 1.0f;
}

// What is in the rooms stays: their memory does not depend on Quality.
void Engine::setQuality (int q)
{
    qActive = q;
    fac = factorFor (q, sr);
    overRate = sr * fac;
    for (auto& d : dec[q]) d.reset();
    const double R = overRate;
    cStill = poleHz (8.0, R); cInLow = poleHz (150.0, R); cPre = poleHz (1400.0, R); cBack = poleHz (1500.0, R);
    cToneLow = poleHz (408.0, R); cToneHigh = poleHz (1539.0, R);          // Acoustics: from the values in the build guide's parts list
    cHiss = poleHz (4400.0, R); hissScale = (float) std::sqrt (R / 96000.0);
    cRoomUp = onePole (0.010, R); cRoomDown = onePole (0.120, R);
    cLoudUp = onePole (0.006, R); cGate = onePole (0.0007, R); cHeld = onePole (0.002, R); cInPeak = onePole (0.300, R);
    for (auto& B : sides) { B.tank.prepare (R); B.counter.prepare (R); }
    untilMove = 0;
}

void Engine::setTransport (double tempo, bool isPlaying, double ppq)
{
    bpm = (tempo > 1.0 && tempo < 2000.0) ? tempo : 120.0;
    playing = isPlaying;
    ppqNow = ppq;
    transportNew = true;
}

// About 12,000 times a second: the LFOs, how each side pushes the other, the supply, the filters' tuning.
void Engine::move (const double* lfoInc)
{
    const Params& S = params;
    auto ease = [this] (float& v, float target) { v += knobSlow * (target - v); };
    ease (acoustics, unit (S.acoustics)); ease (starve, unit (S.starve)); ease (step, unit (S.step)); ease (drone, S.drone ? 1.0f : 0.0f);
    ease (filterLog, std::log2 (filterHz (S.filter)));
    for (int k = 0; k < 2; ++k)
    {
        lfoPhase[k] += lfoInc[k] * every;
        const double apart = spreadDegrees (S.lfoSpread[k]) / 360.0;
        for (int s = 0; s < kNumSides; ++s) lfoOut[k][s] = lfoValue (S.lfoShape[k], lfoPhase[k] - s * apart, k);
        ease (lfoAmount[k], bi (S.lfoAmount[k]));
        // a new destination: the old one is let go first
        if (S.lfoTo[k] != lfoTo[k]) { lfoOn[k] = std::max (0.0f, lfoOn[k] - 0.02f * 0.2f * (float) every); if (lfoOn[k] <= 0.0f) lfoTo[k] = S.lfoTo[k]; }
        else lfoOn[k] = std::min (1.0f, lfoOn[k] + 0.02f * 0.2f * (float) every);
    }
    const double dt = every / sr;
    const float topLog = (float) std::log2 (std::min (15000.0, 0.45 * sr)), lowLog = std::log2 (40.0f);
    const float pushNow[2] = { sides[0].push, sides[1].push };
    for (int s = 0; s < kNumSides; ++s)
    {
        auto& B = sides[s];
        const auto& P = S.used (s);
        ease (B.feedback, unit (P.feedback)); ease (B.feedbackPush, bi (P.feedbackPush)); ease (B.filterPush, bi (P.filterPush)); ease (B.stat, unit (P.stat));
        ease (B.qLog, std::log2 (filterQ (P.q)));
        B.acoustics = unit (acoustics + lfoFor (s, ToAcoustics));
        B.closed = 1.0f - unit (B.stat + lfoFor (s, ToStatic));
        const float in = lfoFor (s, ToInput);
        B.inputAim = inputGain (P.input) * (in != 0.0f ? std::exp2 (4.0f * in) : 1.0f);
        // A bunker that has nothing coming in and has been held down for some seconds slowly stops giving way, so a drone
        // always comes back to both sides.
        const float other = pushNow[1 - s] * (1.0f - 0.75f * drone * (1.0f - B.awake));

        // Feedback, pushed by the other side. The louder the room gets, the less comes back, so a howl settles instead of
        // taking over. With Drone on there is more of it, so the room keeps itself going.
        const float fb = unit (B.feedback + drone * 0.6f * (1.0f - B.feedback) + lfoFor (s, ToFeedback) + B.feedbackPush * other);
        B.roomSlow += sSlow * (B.room - B.roomSlow);
        B.loopGain = 1.15f * std::pow (fb, 1.8f) * guard / (1.0f + 7.0f * std::max (0.0f, B.roomSlow - 0.10f));

        // Starve: the supply sags with how hard the room works, drops out, and comes back.
        const float st = unit (starve + lfoFor (s, ToStarve));
        const float load = std::min (1.0f, 1.6f * B.room), want = 1.0f - st * (0.30f + 0.75f * load + (B.down ? 0.0f : 0.35f * st));
        B.supply += (want < B.supply ? sDown : sUp) * (want - B.supply);
        if (! B.down && B.supply < 0.30f) B.down = true;
        else if (B.down) { B.supply += 1.6f * sUp * (1.0f - B.supply); if (B.supply > 0.52f + 0.2f * B.noise.unit()) B.down = false; }
        B.supply = std::clamp (B.supply, 0.02f, 1.0f);
        const float sag = 1.0f - B.supply, speed = B.down ? 0.18f + 0.5f * B.supply : 1.0f - 0.55f * sag * sag;
        B.forget = st > 0.0f ? 0.035f * sag * sag * guard : 0.0f;
        const float gated = 0.7f * std::min (1.0f, 6.0f * B.room);
        B.noiseGain = hissScale * guard * (st * sag * (gated + drone * (1.3f - gated)) + 0.02f * drone);
        B.waver += kWaverHz[s] * dt;
        for (int j = 0; j < 3; ++j)
            B.clock[j] = speed * (j == 2 ? 1.0f + 0.014f * (float) std::sin (2.0 * kPi * B.waver)
                                         : 1.0f + 0.0022f * (float) std::sin (2.0 * kPi * (B.waver * (1.7 + 0.6 * j) + 0.4 * j + 0.3 * s)));

        // The filter, pushed by the other side.
        B.logF = std::clamp (filterLog + kPushOct * B.filterPush * other + kLfoOct * lfoFor (s, ToFilter) + kStepOct * step * B.heldSoft, lowLog, topLog);
        B.g = (float) std::tan (kPi * std::exp2 ((double) B.logF) / overRate);
        B.k = 1.0f / std::exp2 (B.qLog);

        // How hard this side pushes: its loudness over a 28 dB range. It tires within a second or two, so neither side can
        // hold the other down for good.
        const float level = unit ((20.0f * std::log10 (B.loud + 1.0e-6f) + 38.0f) / 28.0f);
        B.tired += sTired * (level - B.tired);
        B.awake += sAwake * (std::min (1.0f, 2.0f * level) - B.awake);
        B.push = unit (1.7f * (level - 0.6f * B.tired));
    }
}

void Engine::process (const float* inL, const float* inR, float* outL, float* outR, int numSamples)
{
    const Params& S = params;
    float x[2][kMaxFactor], y[2][kMaxFactor];
    float peakOut[2] = {};

    // ---- once per block: what the knobs ask for
    double lfoInc[2];
    for (int k = 0; k < 2; ++k)
    {
        const double beats = kDivisionBeats[divisionIndex (S.lfoRate[k])];
        lfoInc[k] = (S.lfoSync[k] ? bpm / 60.0 / beats : (double) lfoHz (S.lfoRate[k])) / sr;
        if (transportNew && playing && ppqNow > -1.0e6 && S.lfoSync[k]) lfoPhase[k] = ppqNow / beats;      // follows the song
    }
    if (transportNew && playing && ppqNow > -1.0e6) beat = ppqNow;
    transportNew = false;
    const double beatInc = bpm / 60.0 / sr;
    cLoudDown = onePole (0.001 * speedMs (S.speed), overRate);
    const int wantQ = std::clamp (S.quality, 0, kNumQualities - 1), divideBy = kDivideBy[std::clamp (S.divisions, 0, kNumDivs - 1)];
    const float tDry = dryGain (S.mix), tWet = wetGain (S.mix), tOut = levelGain (S.out);
    const float tLevel[2] = { levelGain (S.used (0).level), levelGain (S.used (1).level) };

    for (int i = 0; i < numSamples; ++i)
    {
        auto safe = [] (float v) { return std::fabs (v) < 16.0f ? v : 0.0f; };       // (also turns a broken number into silence)
        const float l = inL != nullptr ? safe (inL[i]) : 0.0f, r = inR != nullptr ? safe (inR[i]) : l;
        beat += beatInc;

        // ---- Quality: fade out, change, fade in
        if (qPhase == 0 && wantQ != qActive) qPhase = 1;
        if (qPhase == 1) { qGain -= qStep; if (qGain <= 0.0f) { qGain = 0.0f; setQuality (wantQ); cLoudDown = onePole (0.001 * speedMs (S.speed), overRate); qPhase = 2; } }
        else if (qPhase == 2) { qGain += qStep; if (qGain >= 1.0f) { qGain = 1.0f; qPhase = 0; } }

        // ---- Drone off: when the input has been silent for a moment, the loops close and the tail dies away. Once nothing
        // is left the rooms sleep (no work), and wake at their beginning when a sound comes.
        const bool sound = std::max (std::fabs (l), std::fabs (r)) > kSilent;
        quiet = sound ? 0.0 : quiet + 1.0 / sr;
        if (S.drone) guard += (1.0f - guard) * 0.001f;
        else if (quiet > 0.6) guard *= (float) (1.0 - 1.0 / (1.6 * sr));
        else guard += (1.0f - guard) * 0.001f;
        if (sleeping && (sound || S.drone)) { sleeping = false; settle(); startAgain(); }
        else if (! sleeping && ! S.drone && quiet > 8.0 && std::max (sides[0].room, sides[1].room) < 0.0008f) sleeping = true;

        if (! sleeping && --untilMove <= 0) { untilMove = every; move (lfoInc); }

        // ---- smoothed settings
        mixDry += knob * (tDry - mixDry);
        mixWet += knob * (tWet - mixWet);
        outGain += knob * (tOut - outGain);
        for (int t = 0; t < kNumTypes; ++t) type[t].to (S.filterType == t ? 1.0f : 0.0f, step20);
        chopDry.to (S.chops == ChopDry ? 1.0f : 0.0f, step20);
        listenOut.to (S.listens == ListenOut ? 1.0f : 0.0f, step20);
        const float weight[kNumTypes] = { type[0].v, type[1].v, type[2].v };

        for (int q = 0; q < kNumQualities; ++q)
        {
            if (q == qActive) { up[q][0].process (l, x[0]); up[q][1].process (r, x[1]); }
            else              { up[q][0].push (l);          up[q][1].push (r); }
        }

        for (int s = 0; s < kNumSides; ++s)
        {
            auto& B = sides[s];
            if (sleeping) { for (int k = 0; k < fac; ++k) y[s][k] = mixDry * x[s][k]; continue; }
            B.input += knob * (B.inputAim - B.input);
            B.level += knob * (tLevel[s] - B.level);
            const float wet = mixWet * kWet * B.level, closed = B.closed, a = B.acoustics, dryCut = chopDry.v, roomCut = 1.0f - chopDry.v;

            // Tempo: the sound still chooses the speed, but it is rounded to the nearest note of Logic's tempo.
            bool noteShut = false;
            if (S.tempo)
            {
                const double beats = (double) divideBy * (double) B.counter.every * bpm / 60.0;
                int best = 0;
                double near = 1.0e9;
                for (int n = 0; n < kNumNotes; ++n)
                {
                    double d = std::fabs (std::log (beats / kNoteBeats[n]));
                    if (n == B.note) d -= 0.12;                                 // it takes a clear change to leave a note
                    if (d < near) { near = d; best = n; }
                }
                auto at = [&] (int n) { const double p = beat / kNoteBeats[n]; return p - std::floor (p); };
                if (B.note < 0) B.note = best;
                noteShut = at (B.note) >= 0.5;
                if (best != B.note && noteShut != B.wasShut) { B.note = best; noteShut = at (best) >= 0.5; }     // only at an edge
                if (B.wasShut && ! noteShut) { ++B.opened; B.held = pickUp (B, x[s][0]); }
                B.wasShut = noteShut;
            }

            float roomTop = 0.0f;
            for (int k = 0; k < fac; ++k)
            {
                // ---- into the room: hard, and lean in the bass
                B.hiss += cHiss * (B.noise.both() - B.hiss);
                const float raw = B.input * x[s][k] + B.noiseGain * B.hiss + B.loopGain * B.back;
                B.inLow += cInLow * (raw - B.inLow);
                const float lean = raw - 0.92f * B.inLow;
                B.inPre += cPre * (lean - B.inPre);
                const float into = std::tanh (lean + 0.8f * (lean - B.inPre));
                const float t = B.tank.process (into, B.supply, B.clock, B.forget);

                // ---- Acoustics (dark to bright), the filter, a soft ceiling
                B.toneLow += cToneLow * (t - B.toneLow);
                B.toneHigh += cToneHigh * (t - B.toneHigh);
                const float voiced = (1.0f - a) * 1.35f * B.toneLow + a * 2.2f * (t - B.toneHigh) + 0.12f * t;
                const float w = B.wasp.process (0.9f * voiced, B.g, B.k, weight);
                B.still += cStill * (w - B.still);                              // (the filter's lopsided bend leaves an offset: taken out)
                const float f = 0.62f * std::tanh (1.35f * (w - B.still));
                B.back += cBack * (f - B.back);
                const float size = std::fabs (f);
                B.room += (size > B.room ? cRoomUp : cRoomDown) * (size - B.room);
                roomTop = std::max (roomTop, size);

                // ---- the static: it counts what it cuts
                const float heard = dryCut * x[s][k] + roomCut * f;
                const bool opens = B.counter.listen (heard, divideBy);
                if (opens && ! S.tempo) { ++B.opened; B.held = pickUp (B, x[s][k]); }
                const bool shut = (S.tempo ? noteShut : B.counter.shut) && B.counter.counting();
                B.gate += cGate * ((shut ? closed : 1.0f) - B.gate);
                B.heldSoft += cHeld * (B.held - B.heldSoft);
                B.inPeak = std::max (std::fabs (x[s][k]), B.inPeak * (1.0f - cInPeak));

                const float cut = f * (1.0f + roomCut * (B.gate - 1.0f));
                const float loud = std::fabs (f + listenOut.v * (cut - f));
                B.loud += (loud > B.loud ? cLoudUp : cLoudDown) * (loud - B.loud);
                y[s][k] = wet * cut + mixDry * x[s][k] * (dryCut > 0.0f ? 1.0f + dryCut * (B.gate - 1.0f) : 1.0f);
            }
            barRoom[s] = std::max (barRoom[s], roomTop);
        }

        // ---- the pictures for the panel: a bar of the static every 10 ms, a bar of the room every 20
        if (! sleeping)
        {
            for (int s = 0; s < kNumSides; ++s) barGate[s] += sides[s].gate;
            ++barGateCount;
            barPhase += 100.0 / sr;
            if (barPhase >= 1.0)
            {
                barPhase -= 1.0;
                const bool roomToo = (++barTick & 1) == 0;
                for (int s = 0; s < kNumSides; ++s)
                {
                    gateBars[s].push (barGate[s] / (float) barGateCount);
                    barGate[s] = 0.0f;
                    if (roomToo) { roomBars[s].push (barRoom[s]); barRoom[s] = 0.0f; }
                }
                barGateCount = 0;
            }
        }

        // ---- out
        const float g = outGain * qGain;
        for (int c = 0; c < 2; ++c)
        {
            for (int k = 0; k < fac; ++k) y[c][k] = bend<70, 20> (g * y[c][k]);
            late[c][latePos] = bend<90, 8> (dec[qActive][c].process (y[c]));
        }
        const int from = (latePos - extraDelay[qActive]) & (kLate - 1);
        latePos = (latePos + 1) & (kLate - 1);
        outL[i] = late[0][from];
        outR[i] = late[1][from];
        peakOut[0] = std::max (peakOut[0], std::fabs (outL[i]));
        peakOut[1] = std::max (peakOut[1], std::fabs (outR[i]));
    }

    const float fall = (float) std::exp (-(double) numSamples / (0.15 * sr));
    for (int s = 0; s < kNumSides; ++s)
    {
        const auto& B = sides[s];
        const auto relaxed = std::memory_order_relaxed;
        shownOut[s].store (std::max (peakOut[s], shownOut[s].load (relaxed) * fall), relaxed);
        shownHz[s].store (sleeping ? filterHz (S.filter) : std::exp2 (B.logF), relaxed);
        shownPush[s].store (sleeping ? 0.0f : B.push, relaxed);
        shownLoud[s].store (sleeping ? -90.0f : 20.0f * std::log10 (B.loud + 3.2e-5f), relaxed);
        shownGate[s].store (B.gate, relaxed);
        shownSupply[s].store (B.supply, relaxed);
        shownLfo[s].store (lfoOut[s][0], relaxed);
    }
    shownAsleep.store (sleeping, std::memory_order_relaxed);
}
} // namespace bg
