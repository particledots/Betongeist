// Every control of Betongeist, as Logic sees it.
//
// IMPORTANT: these ids, their order, ranges and menu lists were fixed in the first build (0.1.0) and must never change.
// Saved projects and automation refer to them. If something must be added one day, add it at the END with ParameterID
// version 2.
//
// Not controls: Zoom (saved with the project), the Preset menu (Logic's own preset list).

#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <betongeist/Params.h>
#include <atomic>
#include <memory>

namespace BgParams
{
    // Each bunker has these seven, in this order.
    enum SideControl { Input = 0, Feedback, FeedbackPush, Q, FilterPush, Static, Level, kPerSide };
    inline constexpr const char* side[bg::kNumSides][kPerSide] = {
        { "leftInput", "leftFeedback", "leftFeedbackPush", "leftQ", "leftFilterPush", "leftStatic", "leftLevel" },
        { "rightInput", "rightFeedback", "rightFeedbackPush", "rightQ", "rightFilterPush", "rightStatic", "rightLevel" },
    };
    inline constexpr const char* acoustics    = "acoustics";
    inline constexpr const char* starve       = "starve";
    inline constexpr const char* drone        = "drone";
    inline constexpr const char* filter       = "filter";
    inline constexpr const char* filterType   = "filterType";     // Low / Band / High
    inline constexpr const char* step         = "step";
    inline constexpr const char* divisions    = "divisions";      // 16 / 32 / 64
    inline constexpr const char* chops        = "chops";          // Room / Dry
    inline constexpr const char* tempo        = "tempo";
    inline constexpr const char* listensTo    = "listensTo";      // Room / Out
    inline constexpr const char* speed        = "speed";
    inline constexpr const char* linkSides       = "link";
    inline constexpr const char* lfoRate[2]   = { "lfo1Rate", "lfo2Rate" };
    inline constexpr const char* lfoShape[2]  = { "lfo1Shape", "lfo2Shape" };
    inline constexpr const char* lfoSync[2]   = { "lfo1Sync", "lfo2Sync" };
    inline constexpr const char* lfoTo[2]     = { "lfo1To", "lfo2To" };
    inline constexpr const char* lfoAmount[2] = { "lfo1Amount", "lfo2Amount" };
    inline constexpr const char* lfoSpread[2] = { "lfo1Spread", "lfo2Spread" };
    inline constexpr const char* mix          = "mix";
    inline constexpr const char* out          = "out";
    inline constexpr const char* quality      = "quality";        // 2x / 4x / 8x

    inline constexpr int kNumControls = 41;

    // What the read-outs need to know besides the value itself: whether an LFO's Sync is on.
    struct ReadoutContext { std::atomic<float>* lfoSync[2] = {}; };

    // The texts Logic shows (and the panel), for the knobs.
    juce::String inputText (float v);
    juce::String percentText (float v);
    juce::String signedText (float v);
    juce::String qText (float v);
    juce::String filterText (float v);
    juce::String levelText (float v);
    juce::String msText (float ms);
    juce::String rateText (float v, bool sync);
    juce::String spreadText (float v);
    juce::String loudnessText (float db);

    juce::AudioProcessorValueTreeState::ParameterLayout createLayout (std::shared_ptr<ReadoutContext>);
}
