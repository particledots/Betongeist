// The Betongeist panel. Laid out at 1000 x 724 units like the approved draft 1 (2026-12-24, the gold "sections" look of
// Anamnesis 0.3.1) and scaled to the window by the Zoom menu (75% to 200%, proportions locked, saved with the project).
//
// Drawing is split in two so the panel stays light to draw (as in Anamnesis 0.3.1):
//   - the fixed artwork (frames, titles, labels, knob arcs, flow lines, boxes) is a child component drawn once into a stored
//     picture. It is drawn again only when the window opens, the zoom changes, or a switch changes what is dimmed or which
//     way a flow line runs;
//   - 30 times a second only the live areas are redrawn: the rooms, the filters' curves, the static, each side's loudness,
//     how far each side is being pushed, the output lights and the LFO lamps. A knob's value is redrawn when it changes.
//     Nothing is drawn while the window is closed.
//
// Solid gold lines are sound, dashed ones are one side's loudness on its way to push the other. Only true connections.

#pragma once

#include "PluginProcessor.h"
#include "Controls.h"

class BetongeistPanel : public juce::Component, private juce::Timer
{
public:
    explicit BetongeistPanel (BetongeistAudioProcessor&);
    ~BetongeistPanel() override;

    void paintOverChildren (juce::Graphics&) override;

    std::function<void (int)> onZoomChosen;
    BgMenu& getZoomMenu() { return *zoomMenu; }
    // For the check program: the fixed artwork layer, the areas redrawn 30 times a second (panel units), the menus,
    // the knobs and their value texts' room.
    juce::Component& getBackdrop() { return backdrop; }
    static const std::vector<juce::Rectangle<int>>& liveAreas();
    // .. and the places redrawn only when their text changes.
    std::vector<BgMenu*> getMenus();
    enum class Place { Below, Right, Around };       // where a knob's label and value go: under it, to its right, or left and right of it
    struct KnobInfo { const char* id; float x, y, r; const char* label; bool bipolar; float labelY, room; int side; Place place; };
    static const std::vector<KnobInfo>& knobInfo();
    static juce::Rectangle<int> valueArea (const KnobInfo&);
    static juce::Rectangle<int> presetLineArea() { return { 770, 634, 208, 14 }; }
    // How far side s is being pushed right now, -1 .. 1 (what the cream arc around its Push knob shows).
    float pushedBy (int s, bool filter) const;
    void refresh() { timerCallback(); }

private:
    struct Backdrop : public juce::Component
    {
        explicit Backdrop (BetongeistPanel& p) : owner (p) {}
        void paint (juce::Graphics& g) override { owner.paintBackdrop (g); }
        BetongeistPanel& owner;
    };

    void timerCallback() override;
    void segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r, BgSegments::Kind kind);
    BgMenu& menuFor (const char* id, const juce::String& prefix, juce::StringArray shortNames, juce::Rectangle<int> r, bool compact = false);
    void paintBackdrop (juce::Graphics&);
    void paintBunkerLines (juce::Graphics&, int s);
    void setLive (const char* id, bool live);
    bool isLive (const char* id) const;
    juce::String valueText (const KnobInfo&) const;

    BetongeistAudioProcessor& proc;
    BgLookAndFeel lnf;
    Backdrop backdrop { *this };
    std::vector<std::unique_ptr<BgKnob>> knobs;
    std::vector<std::unique_ptr<BgSegments>> segments;
    std::vector<std::unique_ptr<BgMenu>> menus;
    BgMenu* zoomMenu = nullptr;
    BgMenu* presetMenu = nullptr;

    // the live state shown (updated 30 times a second)
    bg::Params shown;
    unsigned artworkState = ~0u;
    struct Value { juce::String text; bool live = true; };
    std::vector<Value> values;                       // the knobs' values as drawn
    int presetShown = -1;
};

class BetongeistAudioProcessorEditor : public juce::AudioProcessorEditor
{
public:
    explicit BetongeistAudioProcessorEditor (BetongeistAudioProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    BetongeistPanel& getPanel() { return panel; }
    void applyZoom (int zoomIndex);

private:
    BetongeistAudioProcessor& proc;
    BetongeistPanel panel;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BetongeistAudioProcessorEditor)
};
