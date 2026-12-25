#include "Parameters.h"

namespace BgParams
{
namespace
{
    using Layout = juce::AudioProcessorValueTreeState::ParameterLayout;
    using TextFn = std::function<juce::String (float)>;

    void addFloat (Layout& l, const char* id, const juce::String& name, float lo, float hi, float def, TextFn text)
    {
        l.add (std::make_unique<juce::AudioParameterFloat> (
            juce::ParameterID { id, 1 }, name, juce::NormalisableRange<float> (lo, hi, 0.0f), def,
            juce::AudioParameterFloatAttributes().withStringFromValueFunction ([text] (float v, int) { return text (v); })));
    }
    void addChoice (Layout& l, const char* id, const juce::String& name, const juce::StringArray& items, int def)
    {
        l.add (std::make_unique<juce::AudioParameterChoice> (juce::ParameterID { id, 1 }, name, items, def));
    }
    void addBool (Layout& l, const char* id, const juce::String& name, bool def)
    {
        l.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { id, 1 }, name, def));
    }
    bool isOn (const std::atomic<float>* a) { return a != nullptr && a->load (std::memory_order_relaxed) > 0.5f; }
}

juce::String inputText (float v)
{
    if (v < 0.005f) return "off";
    const int db = juce::roundToInt (20.0f * std::log10 (std::max (1.0e-6f, bg::inputGain (v))));
    return (db > 0 ? "+" : "") + juce::String (db) + " dB";
}
juce::String percentText (float v) { return juce::String (juce::roundToInt (v * 100.0f)) + "%"; }
juce::String signedText (float v)
{
    const int p = juce::roundToInt (v * 100.0f);
    return (p > 0 ? "+" : "") + juce::String (p) + "%";
}
juce::String qText (float v)
{
    const float q = bg::filterQ (v);
    // (juce::String takes "0 decimals" to mean "as many as there are", so whole numbers go through roundToInt)
    return q < 9.95f ? juce::String (q, 1) : juce::String (juce::roundToInt (q));
}
juce::String filterText (float v)
{
    char buf[32];
    bg::formatHz (bg::filterHz (v), buf, (int) sizeof (buf));
    return buf;
}
juce::String levelText (float v)
{
    const float db = bg::levelDb (v);
    if (db <= -99.5f) return "-inf dB";
    if (std::fabs (db) < 0.05f) return "0.0 dB";
    return (db > 0.0f ? "+" : "") + (std::fabs (db) < 9.95f ? juce::String (db, 1) : juce::String (juce::roundToInt (db))) + " dB";
}
juce::String msText (float ms)
{
    if (ms >= 999.5f) return juce::String (ms / 1000.0f, 2) + " s";
    return juce::String (juce::roundToInt (ms)) + " ms";
}
juce::String rateText (float v, bool sync)
{
    if (sync) return bg::kDivisionNames[bg::divisionIndex (v)];
    const float hz = bg::lfoHz (v);
    return juce::String (hz, hz < 0.995f ? 2 : 1) + " Hz";
}
juce::String spreadText (float v) { return juce::String (juce::roundToInt (bg::spreadDegrees (v))) + juce::String (juce::CharPointer_UTF8 ("\xc2\xb0")); }
juce::String loudnessText (float db) { return db < -59.5f ? juce::String ("-") : juce::String (juce::roundToInt (db)) + " dB"; }

juce::AudioProcessorValueTreeState::ParameterLayout createLayout (std::shared_ptr<ReadoutContext> ctx)
{
    Layout l;
    const bg::Params d;
    const juce::StringArray shapes { "Sine", "Triangle", "Saw up", "Saw down", "Square", "Random steps", "Random smooth" };
    const juce::StringArray tos { "Off", "Filter", "Feedback", "Acoustics", "Starve", "Static", "Input" };

    for (int k = 0; k < bg::kNumSides; ++k)
    {
        const auto& s = d.side[k];
        const auto& id = side[k];
        const juce::String n = k == 0 ? "Left " : "Right ";
        addFloat (l, id[Input], n + "Input", 0.0f, 1.0f, s.input, inputText);
        addFloat (l, id[Feedback], n + "Feedback", 0.0f, 1.0f, s.feedback, percentText);
        addFloat (l, id[FeedbackPush], n + "Feedback push", -1.0f, 1.0f, s.feedbackPush, signedText);
        addFloat (l, id[Q], n + "Q", 0.0f, 1.0f, s.q, qText);
        addFloat (l, id[FilterPush], n + "Filter push", -1.0f, 1.0f, s.filterPush, signedText);
        addFloat (l, id[Static], n + "Static", 0.0f, 1.0f, s.stat, percentText);
        addFloat (l, id[Level], n + "Level", 0.0f, 1.0f, s.level, levelText);
    }
    addFloat (l, acoustics, "Acoustics", 0.0f, 1.0f, d.acoustics, percentText);
    addFloat (l, starve, "Starve", 0.0f, 1.0f, d.starve, percentText);
    addBool (l, drone, "Drone", d.drone);
    addFloat (l, filter, "Filter", 0.0f, 1.0f, d.filter, filterText);
    addChoice (l, filterType, "Filter type", { "Low", "Band", "High" }, d.filterType);
    addFloat (l, step, "Step", 0.0f, 1.0f, d.step, percentText);
    addChoice (l, divisions, "Divisions", { "/ 16 (fast)", "/ 32 (mid)", "/ 64 (slow)" }, d.divisions);
    addChoice (l, chops, "Static chops", { "Room", "Dry" }, d.chops);
    addBool (l, tempo, "Static tempo", d.tempo);
    addChoice (l, listensTo, "Push listens to", { "Room", "Out" }, d.listens);
    addFloat (l, speed, "Push speed", 0.0f, 1.0f, d.speed, [] (float v) { return msText (bg::speedMs (v)); });
    addBool (l, linkSides, "Link", d.link);
    for (int k = 0; k < 2; ++k)
    {
        const juce::String n = "LFO " + juce::String (k + 1) + " ";
        addFloat (l, lfoRate[k], n + "Rate", 0.0f, 1.0f, d.lfoRate[k], [ctx, k] (float v) { return rateText (v, isOn (ctx->lfoSync[k])); });
        addChoice (l, lfoShape[k], n + "Shape", shapes, d.lfoShape[k]);
        addBool (l, lfoSync[k], n + "Sync", d.lfoSync[k]);
        addChoice (l, lfoTo[k], n + "To", tos, d.lfoTo[k]);
        addFloat (l, lfoAmount[k], n + "Amount", -1.0f, 1.0f, d.lfoAmount[k], signedText);
        addFloat (l, lfoSpread[k], n + "Spread", 0.0f, 1.0f, d.lfoSpread[k], spreadText);
    }
    addFloat (l, mix, "Mix", 0.0f, 1.0f, d.mix, percentText);
    addFloat (l, out, "Out", 0.0f, 1.0f, d.out, levelText);
    addChoice (l, quality, "Quality", { "2x", "4x", "8x" }, d.quality);
    return l;
}
}
