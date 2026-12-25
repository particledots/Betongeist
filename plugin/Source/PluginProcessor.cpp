#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace BgParams;

namespace
{
    // The order of the fast-access table: the bunkers' seven controls each, then these (the same as the control list).
    enum Slot
    {
        sAcoustics = bg::kNumSides * kPerSide, sStarve, sDrone, sFilter, sFilterType, sStep, sDivisions, sChops, sTempo, sListens, sSpeed, sLink,
        sLfo1Rate, sLfo1Shape, sLfo1Sync, sLfo1To, sLfo1Amount, sLfo1Spread, sLfo2Rate, sLfo2Shape, sLfo2Sync, sLfo2To, sLfo2Amount, sLfo2Spread,
        sMix, sOut, sQuality, kSlots
    };
    static_assert (kSlots == kNumControls, "every control has a slot");
}

BetongeistAudioProcessor::BetongeistAudioProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "Parameters", createLayout (readout))
{
    int i = 0;
    for (auto* base : getParameters())
        if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (base))
            if (i < kNumControls) { prm[i] = rp; p[i++] = apvts.getRawParameterValue (rp->paramID); }
    jassert (i == kNumControls);
    readout->lfoSync[0] = p[sLfo1Sync];
    readout->lfoSync[1] = p[sLfo2Sync];
    // So the panel shows the right numbers even before Logic starts the audio (Logic prepares it again anyway).
    engine.setParams (readParams());
    engine.prepare (48000.0);
}

bg::Params BetongeistAudioProcessor::readParams() const
{
    auto v = [this] (int s) { return p[s]->load (std::memory_order_relaxed); };
    auto n = [this] (int s) { return juce::roundToInt (p[s]->load (std::memory_order_relaxed)); };
    auto b = [this] (int s) { return p[s]->load (std::memory_order_relaxed) > 0.5f; };
    bg::Params P;
    for (int k = 0; k < bg::kNumSides; ++k)
    {
        const int o = k * kPerSide;
        auto& x = P.side[k];
        x.input = v (o + Input); x.feedback = v (o + Feedback); x.feedbackPush = v (o + FeedbackPush); x.q = v (o + Q);
        x.filterPush = v (o + FilterPush); x.stat = v (o + Static); x.level = v (o + Level);
    }
    P.acoustics = v (sAcoustics); P.starve = v (sStarve); P.drone = b (sDrone);
    P.filter = v (sFilter); P.filterType = n (sFilterType); P.step = v (sStep);
    P.divisions = n (sDivisions); P.chops = n (sChops); P.tempo = b (sTempo);
    P.listens = n (sListens); P.speed = v (sSpeed); P.link = b (sLink);
    for (int k = 0; k < 2; ++k)
    {
        const int o = k * (sLfo2Rate - sLfo1Rate);
        P.lfoRate[k] = v (o + sLfo1Rate); P.lfoShape[k] = n (o + sLfo1Shape); P.lfoSync[k] = b (o + sLfo1Sync);
        P.lfoTo[k] = n (o + sLfo1To); P.lfoAmount[k] = v (o + sLfo1Amount); P.lfoSpread[k] = v (o + sLfo1Spread);
    }
    P.mix = v (sMix); P.out = v (sOut); P.quality = n (sQuality);
    return P;
}

void BetongeistAudioProcessor::writeParams (const bg::Params& P)
{
    auto set = [this] (int s, float real)
    {
        auto* r = prm[s];
        const float v = r->convertTo0to1 (real);
        if (std::fabs (r->getValue() - v) > 1.0e-7f) r->setValueNotifyingHost (v);
    };
    auto setOn = [&set] (int s, bool on) { set (s, on ? 1.0f : 0.0f); };
    for (int k = 0; k < bg::kNumSides; ++k)
    {
        const int o = k * kPerSide;
        const auto& x = P.side[k];
        set (o + Input, x.input); set (o + Feedback, x.feedback); set (o + FeedbackPush, x.feedbackPush); set (o + Q, x.q);
        set (o + FilterPush, x.filterPush); set (o + Static, x.stat); set (o + Level, x.level);
    }
    set (sAcoustics, P.acoustics); set (sStarve, P.starve); setOn (sDrone, P.drone);
    set (sFilter, P.filter); set (sFilterType, (float) P.filterType); set (sStep, P.step);
    set (sDivisions, (float) P.divisions); set (sChops, (float) P.chops); setOn (sTempo, P.tempo);
    set (sListens, (float) P.listens); set (sSpeed, P.speed); setOn (sLink, P.link);
    for (int k = 0; k < 2; ++k)
    {
        const int o = k * (sLfo2Rate - sLfo1Rate);
        set (o + sLfo1Rate, P.lfoRate[k]); set (o + sLfo1Shape, (float) P.lfoShape[k]); setOn (o + sLfo1Sync, P.lfoSync[k]);
        set (o + sLfo1To, (float) P.lfoTo[k]); set (o + sLfo1Amount, P.lfoAmount[k]); set (o + sLfo1Spread, P.lfoSpread[k]);
    }
    set (sMix, P.mix); set (sOut, P.out);
    // (Quality: never set by a preset)
}

void BetongeistAudioProcessor::setCurrentProgram (int index)
{
    index = juce::jlimit (0, bg::presets::kNumPresets - 1, index);
    writeParams (bg::presets::presetParams (index, readParams()));
    currentPreset = index;
}

void BetongeistAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    engine.setParams (readParams());
    engine.prepare (sampleRate);
    setLatencySamples (engine.latencySamples());
    const size_t n = (size_t) juce::jmax (samplesPerBlock, 8192);
    for (auto* v : { &inL, &inR, &outL, &outR }) v->assign (n, 0.0f);
}

void BetongeistAudioProcessor::reset()
{
    engine.setParams (readParams());
    engine.reset();
}

bool BetongeistAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto mono = juce::AudioChannelSet::mono(), stereo = juce::AudioChannelSet::stereo();
    const auto in = layouts.getMainInputChannelSet(), out = layouts.getMainOutputChannelSet();
    return (in == mono && out == mono) || (in == mono && out == stereo) || (in == stereo && out == stereo);
}

void BetongeistAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midi)
{
    juce::ScopedNoDenormals noDenormals;
    midi.clear();
    engine.setParams (readParams());
    // An offline bounce always starts from the same place, whatever was playing before.
    if (isNonRealtime() != wasOffline) { wasOffline = isNonRealtime(); if (wasOffline) engine.reset(); }
    {
        // Logic's tempo and song position (120 bpm, free-running, if Logic does not say)
        double bpm = 120.0, ppq = -1.0e9;
        bool playing = false;
        if (auto* ph = getPlayHead())
            if (const auto pos = ph->getPosition())
            {
                bpm = pos->getBpm().orFallback (120.0);
                playing = pos->getIsPlaying();
                if (const auto q = pos->getPpqPosition()) ppq = *q;
            }
        engine.setTransport (bpm, playing, ppq);
    }

    const int numIn = getMainBusNumInputChannels(), numOut = getMainBusNumOutputChannels();
    if (numIn == 0 || numOut == 0 || buffer.getNumChannels() < juce::jmax (numIn, numOut)) return;

    // The input and the output share memory, so the input is copied out first (in pieces, whatever block size comes).
    for (int done = 0; done < buffer.getNumSamples();)
    {
        const int n = juce::jmin ((int) inL.size(), buffer.getNumSamples() - done);
        if (n <= 0) return;
        juce::FloatVectorOperations::copy (inL.data(), buffer.getReadPointer (0, done), n);
        if (numIn > 1) juce::FloatVectorOperations::copy (inR.data(), buffer.getReadPointer (1, done), n);
        engine.process (inL.data(), numIn > 1 ? inR.data() : nullptr, outL.data(), outR.data(), n);
        if (numOut == 1)
        {
            auto* o = buffer.getWritePointer (0, done);
            for (int i = 0; i < n; ++i) o[i] = 0.5f * (outL[(size_t) i] + outR[(size_t) i]);
        }
        else
        {
            juce::FloatVectorOperations::copy (buffer.getWritePointer (0, done), outL.data(), n);
            juce::FloatVectorOperations::copy (buffer.getWritePointer (1, done), outR.data(), n);
        }
        done += n;
    }
}

juce::AudioProcessorEditor* BetongeistAudioProcessor::createEditor()
{
    return new BetongeistAudioProcessorEditor (*this);
}

void BetongeistAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty ("zoom", zoom.load(), nullptr);
    state.setProperty ("preset", currentPreset.load(), nullptr);   // the Preset menu's entry (0 = Init)
    if (auto xml = state.createXml())
    {
        xml->setAttribute ("pluginVersion", JucePlugin_VersionString);
        copyXmlToBinary (*xml, destData);
    }
}

void BetongeistAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            const auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            if (tree.hasProperty ("zoom")) setZoom ((int) tree["zoom"]);
            currentPreset = tree.hasProperty ("preset") ? juce::jlimit (0, bg::presets::kNumPresets - 1, (int) tree["preset"]) : 0;
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BetongeistAudioProcessor();
}
