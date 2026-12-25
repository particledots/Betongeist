#include "PluginEditor.h"

using namespace BgStyle;
using namespace BgParams;
using Kind = BgSegments::Kind;

namespace
{
    const juce::Font& capsFont()  { static const juce::Font f = font (11.0f, false, 2.0f); return f; }
    const juce::Font& labelFont() { static const juce::Font f = font (9.5f, false, 1.3f); return f; }
    const juce::Font& rowFont()   { static const juce::Font f = font (9.5f, true, 1.4f); return f; }
    const juce::Font& boxFont()   { static const juce::Font f = font (8.5f, true, 1.4f); return f; }

    // ---- layout (panel units, from the approved draft). The right bunker is the left one mirrored.
    constexpr float kRow1 = 168.0f, kRow2 = 310.0f, kRow3 = 456.0f;                       // the knob rows of the bunkers
    constexpr float kRoomY = 84.0f, kFilterY = 224.0f, kStaticY = 370.0f, kBoxX = 36.0f, kBoxW = 274.0f, kBoxH = 44.0f;
    constexpr float kRail = 345.0f, kCross = 510.0f, kPushR = 16.0f;
    constexpr float kBottomY = 556.5f, kBottomH = 155.0f, kMixX = 568.0f, kOutX = 634.0f, kMixY = kBottomY + 72.0f;
    constexpr float kLfoX[2] = { 30.0f, 254.0f };
    constexpr float kPresetX = 873.0f;

    float mirror (int s, float x) { return s == 0 ? x : 1000.0f - x; }
    float boxX (int s) { return s == 0 ? kBoxX : 1000.0f - kBoxX - kBoxW; }
    juce::Rectangle<int> boxArea (int s, float y) { return { (int) boxX (s), (int) y, (int) kBoxW, (int) kBoxH }; }

    using Points = std::initializer_list<juce::Point<float>>;
    void line (juce::Graphics& g, Points pts, bool dashed = false, float w = 0.9f, float alpha = 1.0f)
    {
        juce::Path p;
        bool first = true;
        for (auto q : pts) { if (first) p.startNewSubPath (q); else p.lineTo (q); first = false; }
        const juce::PathStrokeType stroke (w, juce::PathStrokeType::mitered, juce::PathStrokeType::butt);
        g.setColour (gold().withMultipliedAlpha (alpha));
        if (dashed)
        {
            const float dash[2] = { 3.0f, 2.6f };
            juce::Path d;
            stroke.createDashedStroke (d, p, dash, 2);
            g.fillPath (d);
        }
        else g.strokePath (p, stroke);
    }
    void node (juce::Graphics& g, float x, float y, float r = 2.4f)
    {
        g.setColour (panel());
        g.fillEllipse (x - r, y - r, 2.0f * r, 2.0f * r);
        g.setColour (gold());
        g.drawEllipse (x - r, y - r, 2.0f * r, 2.0f * r, 0.9f);
    }
    // An arrow head at the end of a line; (dx, dy) is the way it points.
    void arrow (juce::Graphics& g, float x, float y, float dx, float dy)
    {
        juce::Path p;
        p.startNewSubPath (x - 4.0f * dx - 2.6f * dy, y - 4.0f * dy - 2.6f * dx);
        p.lineTo (x, y);
        p.lineTo (x - 4.0f * dx + 2.6f * dy, y - 4.0f * dy + 2.6f * dx);
        g.setColour (gold());
        g.strokePath (p, juce::PathStrokeType (0.9f));
    }
    // A level line hops over an upright one it does not touch.
    void hop (juce::Graphics& g, float x, float y)
    {
        g.setColour (panel());
        g.fillRect (x - 4.0f, y - 1.4f, 8.0f, 2.8f);
        juce::Path p;
        p.addCentredArc (x, y, 4.0f, 4.0f, 0.0f, juce::degreesToRadians (-90.0f), juce::degreesToRadians (90.0f), true);
        g.setColour (gold());
        g.strokePath (p, juce::PathStrokeType (0.9f));
    }
    void box (juce::Graphics& g, float x, float y, float w, float h)
    {
        g.setColour (panel());
        g.fillRoundedRectangle (x, y, w, h, 5.0f);
        g.setColour (gold());
        g.drawRoundedRectangle (x, y, w, h, 5.0f, 0.8f);
    }
    float filterX (float x0, float hz) { return x0 + 6.0f + 262.0f * std::log (juce::jlimit (40.0f, 15000.0f, hz) / 40.0f) / std::log (15000.0f / 40.0f); }
    // Level lights: 3 dB each, the top one lights at -3 dB.
    int lit (float level, int n)
    {
        const float db = 20.0f * std::log10 (std::max (1.0e-6f, level));
        return juce::jlimit (0, n, (int) std::floor (db / 3.0f) + n + 1);
    }
    void light (juce::Graphics& g, float x, float y, float w, float h, bool on)
    {
        g.setColour (on ? text().withAlpha (0.75f) : faint().withAlpha (0.5f));
        g.fillRoundedRectangle (x, y, w, h, 1.0f);
    }
    const juce::String divide (const char* n) { return juce::String (juce::CharPointer_UTF8 ("\xc3\xb7")) + n; }
}

// ================================================================================================ the controls

const std::vector<BetongeistPanel::KnobInfo>& BetongeistPanel::knobInfo()
{
    static const std::vector<KnobInfo> k = []
    {
        std::vector<KnobInfo> v;
        for (int s = 0; s < bg::kNumSides; ++s)
        {
            const auto& id = side[s];
            const float a = mirror (s, 70.0f), b = mirror (s, 160.0f), c = mirror (s, 262.0f);
            v.push_back ({ id[Input],        a, kRow1, 23.0f, "INPUT",  false, kRow1 + 29.0f, 60.0f, s, Place::Below });
            v.push_back ({ id[Feedback],     b, kRow1, 23.0f, "F/BACK", false, kRow1 + 29.0f, 60.0f, s, Place::Below });
            v.push_back ({ id[FeedbackPush], c, kRow1, kPushR, "PUSH",  true,  kRow1 + 29.0f, 52.0f, s, Place::Below });
            v.push_back ({ id[Q],            a, kRow2, 23.0f, "Q",      false, kRow2 + 29.0f, 60.0f, s, Place::Below });
            v.push_back ({ id[FilterPush],   c, kRow2, kPushR, "PUSH",  true,  kRow2 + 29.0f, 52.0f, s, Place::Below });
            v.push_back ({ id[Static],       a, kRow3, 23.0f, "STATIC", false, kRow3 + 29.0f, 60.0f, s, Place::Below });
            v.push_back ({ id[Level],        b, kRow3, 23.0f, "LEVEL",  false, kRow3 + 29.0f, 60.0f, s, Place::Below });
        }
        v.push_back ({ acoustics, 413.0f, 112.0f, 30.0f, "ACOUSTICS", false, 152.0f, 60.0f, -1, Place::Below });
        v.push_back ({ starve,    500.0f, 114.0f, 23.0f, "STARVE",    false, 152.0f, 60.0f, -1, Place::Below });
        v.push_back ({ filter,    405.0f, 242.0f, 23.0f, "FILTER",    false, 273.0f, 60.0f, -1, Place::Below });
        v.push_back ({ step,      608.0f, 244.0f, 16.0f, "STEP",      false, 273.0f, 52.0f, -1, Place::Below });
        v.push_back ({ speed,     560.0f, 483.0f, 14.0f, "SPEED",     false, 482.0f, 46.0f, -1, Place::Right });
        for (int i = 0; i < 2; ++i)
        {
            const float x = kLfoX[i];
            v.push_back ({ lfoRate[i],   x + 20.0f,  kBottomY + 72.0f,  18.0f, "RATE",   false, kBottomY + 104.0f, 46.0f, -1, Place::Below });
            v.push_back ({ lfoAmount[i], x + 158.0f, kBottomY + 72.0f,  16.0f, "AMOUNT", true,  kBottomY + 104.0f, 46.0f, -1, Place::Below });
            v.push_back ({ lfoSpread[i], x + 100.0f, kBottomY + 132.0f, 12.0f, "SPREAD", false, kBottomY + 136.0f, 30.0f, -1, Place::Around });
        }
        v.push_back ({ mix, kMixX, kMixY, 23.0f, "MIX", false, kBottomY + 104.0f, 60.0f, -1, Place::Below });
        v.push_back ({ out, kOutX, kMixY, 23.0f, "OUT", false, kBottomY + 104.0f, 60.0f, -1, Place::Below });
        return v;
    }();
    return k;
}

BetongeistPanel::BetongeistPanel (BetongeistAudioProcessor& p) : proc (p)
{
    setLookAndFeel (&lnf);
    shown = proc.readParams();

    backdrop.setBounds (0, 0, panelW, panelH);
    backdrop.setInterceptsMouseClicks (false, false);
    backdrop.setBufferedToImage (true);
    addAndMakeVisible (backdrop);

    // Header: Quality and Zoom
    menuFor (quality, "QUALITY", { "2x", "4x", "8x" }, { 782, 15, 100, 20 });
    {
        juce::StringArray zooms;
        for (float z : BetongeistAudioProcessor::kZooms) zooms.add (juce::String (juce::roundToInt (z * 100.0f)) + "%");
        menus.push_back (std::make_unique<BgMenu> ("ZOOM", zooms));
        zoomMenu = menus.back().get();
        for (int i = 0; i < zooms.size(); ++i) zoomMenu->addItem ("Zoom " + zooms[i], i + 1);
        zoomMenu->setSelectedId (proc.getZoom() + 1, juce::dontSendNotification);
        zoomMenu->setBounds (888, 15, 98, 20);
        zoomMenu->setComponentID ("zoom");
        zoomMenu->onChange = [this]
        {
            const int z = zoomMenu->getSelectedId() - 1;
            if (z >= 0 && onZoomChosen) onZoomChosen (z);
        };
        addAndMakeVisible (*zoomMenu);
    }

    for (const auto& k : knobInfo())
    {
        knobs.push_back (std::make_unique<BgKnob> (proc.getValueTreeState(), k.id));
        auto& s = *knobs.back();
        const int d = juce::roundToInt (k.r * 2.0f);
        s.setBounds (juce::roundToInt (k.x - k.r), juce::roundToInt (k.y - k.r), d, d);
        s.setComponentID (k.id);
        addAndMakeVisible (s);
    }

    segs (drone, { "DRONE" }, { 545, 95, 60, 18 }, Kind::Option);
    segs (filterType, { "LOW", "BAND", "HIGH" }, { 447, 233, 126, 19 }, Kind::Pill);
    segs (divisions, { divide ("16"), divide ("32"), divide ("64") }, { 368, 338, 110, 19 }, Kind::Pill);
    segs (chops, { "ROOM", "DRY" }, { 483, 338, 90, 19 }, Kind::Pill);
    segs (tempo, { "TEMPO" }, { 576, 338, 60, 19 }, Kind::Option);
    segs (listensTo, { "ROOM", "OUT" }, { 371, 481, 92, 18 }, Kind::Pill);
    segs (linkSides, { "LINK" }, { 429, 514, 46, 17 }, Kind::Option);

    const juce::StringArray shapes { "SINE", "TRIANGLE", "SAW UP", "SAW DN", "SQUARE", "RND STEP", "RND SMTH" };
    const juce::StringArray tos { "OFF", "FILTER", "F/BACK", "ACOUSTICS", "STARVE", "STATIC", "INPUT" };
    for (int i = 0; i < 2; ++i)
    {
        const int x = (int) kLfoX[i], y = (int) kBottomY;
        menuFor (lfoShape[i], "", shapes, { x + 48, y + 44, 88, 18 }, true);
        menuFor (lfoTo[i], "", tos, { x + 48, y + 68, 88, 18 }, true);
        segs (lfoSync[i], { "SYNC" }, { x + 130, y + 12, 58, 18 }, Kind::Option);
    }

    // Presets: Logic's preset menu has the same list
    {
        juce::StringArray shortNames;
        for (const auto& info : bg::presets::kInfo) shortNames.add (info.shortName);
        menus.push_back (std::make_unique<BgMenu> ("", shortNames));
        presetMenu = menus.back().get();
        for (int i = 0; i < bg::presets::kNumPresets; ++i) presetMenu->addItem (bg::presets::kInfo[i].name, i + 1);
        presetMenu->setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);
        presetMenu->setBounds (778, 600, 190, 20);
        presetMenu->setComponentID ("preset");
        presetMenu->onChange = [this]
        {
            const int i = presetMenu->getSelectedId() - 1;
            if (i < 0) return;
            proc.setCurrentProgram (i);
            proc.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withProgramChanged (true));
        };
        addAndMakeVisible (*presetMenu);
    }

    timerCallback();
    startTimerHz (30);
}

BetongeistPanel::~BetongeistPanel()
{
    stopTimer();
    setLookAndFeel (nullptr);
}

void BetongeistPanel::segs (const char* id, juce::StringArray labels, juce::Rectangle<int> r, Kind kind)
{
    auto* prm = dynamic_cast<juce::RangedAudioParameter*> (proc.getValueTreeState().getParameter (id));
    jassert (prm != nullptr);
    segments.push_back (std::make_unique<BgSegments> (*prm, std::move (labels), kind, 9.5f));
    auto& s = *segments.back();
    s.setBounds (r);
    s.setComponentID (id);
    addAndMakeVisible (s);
}

BgMenu& BetongeistPanel::menuFor (const char* id, const juce::String& prefix, juce::StringArray shortNames, juce::Rectangle<int> r,
                                        bool compact)
{
    menus.push_back (std::make_unique<BgMenu> (prefix, std::move (shortNames), compact));
    auto& m = *menus.back();
    m.bind (proc.getValueTreeState(), id);
    m.setBounds (r);
    addAndMakeVisible (m);
    return m;
}

std::vector<BgMenu*> BetongeistPanel::getMenus()
{
    std::vector<BgMenu*> v;
    for (auto& m : menus) v.push_back (m.get());
    return v;
}

void BetongeistPanel::setLive (const char* id, bool live)
{
    for (auto* c : getChildren())
        if (c->getComponentID() == id) { if (c->isEnabled() != live) c->setEnabled (live); return; }     // drawn dimmed by itself
}

bool BetongeistPanel::isLive (const char* id) const
{
    for (auto* c : getChildren())
        if (c->getComponentID() == id) return c->isEnabled();
    return true;
}

const std::vector<juce::Rectangle<int>>& BetongeistPanel::liveAreas()
{
    static const std::vector<juce::Rectangle<int>> areas = []
    {
        std::vector<juce::Rectangle<int>> a;
        for (int s = 0; s < bg::kNumSides; ++s)
        {
            for (float y : { kRoomY, kFilterY, kStaticY }) a.push_back (boxArea (s, y));
            for (float y : { kRow1, kRow2 }) a.push_back ({ (int) mirror (s, 262.0f) - 22, (int) y - 22, 44, 34 });    // how far it is pushed
            a.push_back ({ (int) mirror (s, 170.0f) - 34, (int) kRow2 + 2, 68, 15 });                              // the filter's frequency now
            a.push_back ({ (int) mirror (s, 262.0f) - 40, (int) kRow3 - 8, 80, 16 });                              // loudness: the lights
            a.push_back ({ (int) mirror (s, 262.0f) - 26, (int) kRow3 + 32, 52, 14 });                             // .. and in dB
        }
        a.push_back ({ 684, 582, 54, 100 });                                                                        // the output lights
        for (float x : kLfoX) a.push_back ({ (int) x + 34, (int) kBottomY + 13, 16, 16 });
        return a;
    }();
    return areas;
}

juce::Rectangle<int> BetongeistPanel::valueArea (const KnobInfo& k)
{
    if (k.place == Place::Right)  return juce::Rectangle<float> (k.x + 18.0f, k.labelY + 3.5f, k.room, 12.5f).getSmallestIntegerContainer();
    if (k.place == Place::Around) return juce::Rectangle<float> (k.x + 16.0f, k.labelY - 9.5f, k.room, 12.5f).getSmallestIntegerContainer();
    return juce::Rectangle<float> (k.x - 0.5f * k.room, k.labelY + 3.5f, k.room, 12.5f).getSmallestIntegerContainer();
}

float BetongeistPanel::pushedBy (int s, bool filterToo) const
{
    const auto& S = shown.used (s);
    return (filterToo ? S.filterPush : S.feedbackPush) * proc.getEngine().pushFrom (1 - s);
}

void BetongeistPanel::timerCallback()
{
    shown = proc.readParams();

    // Controls that do nothing at the moment are dimmed.
    for (int c = Input; c < kPerSide; ++c) setLive (side[1][c], ! shown.link);
    for (int k = 0; k < 2; ++k)
        for (const char* id : { lfoRate[k], lfoShape[k], lfoSync[k], lfoAmount[k], lfoSpread[k] }) setLive (id, shown.lfoTo[k] != bg::ToOff);
    bool pushing = false;
    for (int s = 0; s < bg::kNumSides; ++s) pushing = pushing || std::fabs (shown.used (s).filterPush) > 0.004f || std::fabs (shown.used (s).feedbackPush) > 0.004f;
    setLive (speed, pushing);
    setLive (listensTo, pushing);

    // The fixed artwork is drawn again only when something in it changes: what is dimmed, or where a line runs.
    unsigned state = (shown.chops == bg::ChopDry ? 1u : 0u) | (shown.listens == bg::ListenRoom ? 2u : 0u);
    unsigned bit = 4u;
    for (const auto& k : knobs) { if (k->isEnabled()) state ^= bit * 2654435761u; bit = bit * 31u + 7u; }
    if (state != artworkState) { artworkState = state; backdrop.repaint(); }

    // the preset chosen (also from Logic's own preset menu)
    if (presetMenu != nullptr && presetMenu->getSelectedId() != proc.getCurrentProgram() + 1)
        presetMenu->setSelectedId (proc.getCurrentProgram() + 1, juce::dontSendNotification);

    for (const auto& r : liveAreas()) repaint (r);
    // The values and the preset's line are drawn again only when they change.
    const auto& info = knobInfo();
    values.resize (info.size());
    for (size_t i = 0; i < info.size(); ++i)
    {
        const auto t = valueText (info[i]);
        const bool liveNow = knobs[i]->isEnabled();
        if (t != values[i].text || liveNow != values[i].live) { values[i] = { t, liveNow }; repaint (valueArea (info[i])); }
    }
    if (presetShown != proc.getCurrentProgram()) { presetShown = proc.getCurrentProgram(); repaint (presetLineArea()); }
}

// ------------------------------------------------------------------------------------------------ fixed artwork

void BetongeistPanel::paintBunkerLines (juce::Graphics& g, int s)
{
    auto X = [s] (float x) { return mirror (s, x); };
    const float in = s == 0 ? 1.0f : -1.0f;                                       // the way towards the middle
    const bool dry = shown.chops == bg::ChopDry, fromRoom = shown.listens == bg::ListenRoom;

    // ---- the sound: in, room, filter, static, Level, and down to Mix
    line (g, { { X (25), 106 }, { X (kBoxX), 106 } });
    line (g, { { X (115), kRoomY + kBoxH }, { X (115), kFilterY } });
    arrow (g, X (115), kFilterY, 0, 1);
    if (! dry)
    {
        line (g, { { X (115), kFilterY + kBoxH }, { X (115), kStaticY } });
        arrow (g, X (115), kStaticY, 0, 1);
        line (g, { { X (160), kStaticY + kBoxH }, { X (160), kRow3 - 23 } });
    }
    else
    {
        // the static cuts the dry sound; the room goes past it
        line (g, { { X (25), 106 }, { X (25), kStaticY + 22 }, { X (kBoxX), kStaticY + 22 } });
        arrow (g, X (kBoxX), kStaticY + 22, in, 0);
        line (g, { { X (115), kStaticY + kBoxH }, { X (115), kStaticY + kBoxH + 12 } });
        arrow (g, X (115), kStaticY + kBoxH + 12, 0, 1);
        line (g, { { X (310), kFilterY + 30 }, { X (316), kFilterY + 30 }, { X (316), 424 }, { X (160), 424 }, { X (160), kRow3 - 23 } });
    }
    line (g, { { X (183), kRow3 }, { X (206), kRow3 }, { X (206), 542 }, { s == 0 ? kMixX - 8 : kMixX + 8, 542 }, { s == 0 ? kMixX - 8 : kMixX + 8, kMixY - 21.5f } });
    arrow (g, s == 0 ? kMixX - 8 : kMixX + 8, kMixY - 21.5f, 0, 1);
    // feedback: from behind the filter, through F/back, to the front of the room
    line (g, { { X (205), kFilterY }, { X (205), kRow1 - 30 }, { X (172), kRow1 - 30 }, { X (172), kRow1 - 19.6f } });
    line (g, { { X (148), kRow1 - 19.6f }, { X (148), kRoomY + kBoxH } });
    arrow (g, X (148), kRoomY + kBoxH, 0, -1);

    // ---- the push that arrives from the other side
    line (g, { { X (kRail), kRow1 }, { X (278), kRow1 } }, true);
    arrow (g, X (278.5f), kRow1, -in, 0);
    line (g, { { X (246), kRow1 }, { X (184), kRow1 } }, true);
    arrow (g, X (184), kRow1, -in, 0);
    hop (g, X (205), kRow1);
    line (g, { { X (kRail), kRow2 }, { X (278), kRow2 } }, true);
    arrow (g, X (278.5f), kRow2, -in, 0);
    line (g, { { X (262), kRow2 - 16 }, { X (262), kFilterY + kBoxH } }, true);
    arrow (g, X (262), kFilterY + kBoxH + 0.5f, 0, -1);
    if (dry) hop (g, X (316), kRow2);

    // ---- its own loudness, taken behind the static (Out) or in front of it (Room)
    if (dry)
    {
        line (g, { { X (262), 424 }, { X (262), kRow3 - 8 } }, true);
        node (g, X (262), 424, 2.0f);
    }
    else if (fromRoom)
    {
        line (g, { { X (310), kFilterY + 30 }, { X (320), kFilterY + 30 }, { X (320), 430 }, { X (262), 430 }, { X (262), kRow3 - 8 } }, true);
        hop (g, X (320), kRow2);
    }
    else line (g, { { X (262), kStaticY + kBoxH }, { X (262), kRow3 - 8 } }, true);
    arrow (g, X (262), kRow3 - 8, 0, 1);

    for (float y : { kRoomY, kFilterY, kStaticY }) box (g, boxX (s), y, kBoxW, kBoxH);
    node (g, X (25), 106, 3.4f);
}

void BetongeistPanel::paintBackdrop (juce::Graphics& g)
{
    using J = juce::Justification;
    g.setColour (panel());
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 12.0f);

    // Header
    textIn (g, "BETONGEIST", titleFont(), 504.0f, titleBaseline, goldText(), J::centred);
    g.setColour (gold());
    g.fillRect (300.0f, 24.6f, ornamentLeftEnd - 300.0f, 0.8f);
    g.fillRect (ornamentRightStart, 24.6f, 700.0f - ornamentRightStart, 0.8f);
    g.fillEllipse (298.2f, 23.2f, 3.6f, 3.6f);
    g.fillEllipse (698.2f, 23.2f, 3.6f, 3.6f);
    textAt (g, "PARTICLEDOTS", 22.0f, 29.0f, muted(), 11.0f, J::centredLeft, false, 2.5f);

    // ---- the sections' frames, each with its title set into the top line
    struct Frame { float x, y, w, h; const char* title; };
    const Frame frames[] = {
        { 14.5f, 60.5f, 318.0f, 471.0f, "LEFT BUNKER" }, { 667.5f, 60.5f, 318.0f, 471.0f, "RIGHT BUNKER" },
        { 358.5f, 60.5f, 283.0f, 122.0f, "SHARED ROOM" }, { 358.5f, 196.5f, 283.0f, 108.0f, "SHARED FILTER" },
        { 358.5f, 318.5f, 283.0f, 92.0f, "SHARED STATIC" }, { 358.5f, 424.5f, 283.0f, 107.0f, "PUSH" },
        { 14.5f, kBottomY, 452.0f, kBottomH, "MOVEMENT" }, { 478.5f, kBottomY, 270.0f, kBottomH, "OUTPUT" }, { 760.5f, kBottomY, 225.0f, kBottomH, "PRESETS" } };
    for (const auto& f : frames)
    {
        g.setColour (gold());
        g.drawRoundedRectangle (f.x, f.y, f.w, f.h, 10.0f, 0.9f);
        g.setColour (panel());
        g.fillRect (f.x + 12.0f, f.y - 5.0f, widthOf (f.title, capsFont()) + 12.0f, 10.0f);
        textIn (g, f.title, capsFont(), f.x + 18.0f, f.y + 4.0f, goldText(), J::centredLeft);
    }

    // ---- the flow lines (true connections only)
    for (int s = 0; s < bg::kNumSides; ++s) paintBunkerLines (g, s);
    // each side's loudness crosses over to the other
    for (int s = 0; s < bg::kNumSides; ++s)
        line (g, { { mirror (s, 302), kRow3 }, { mirror (s, 468), kRow3 }, { mirror (s, 532), kCross }, { mirror (s, 655), kCross }, { mirror (s, 655), kRow1 } }, true);
    {
        const float cy = 0.5f * (kRow3 + kCross), len = std::hypot (64.0f, 54.0f), ux = 64.0f / len, uy = 54.0f / len, tilt = std::atan2 (uy, ux);
        g.setColour (panel());
        g.fillEllipse (495.4f, cy - 4.6f, 9.2f, 9.2f);
        line (g, { { 500.0f - 6.0f * ux, cy + 6.0f * uy }, { 500.0f + 6.0f * ux, cy - 6.0f * uy } });
        juce::Path arc;
        arc.addCentredArc (500.0f, cy, 4.6f, 4.6f, tilt, juce::degreesToRadians (-90.0f), juce::degreesToRadians (90.0f), true);
        g.setColour (gold());
        g.strokePath (arc, juce::PathStrokeType (0.9f));
    }
    for (int s = 0; s < bg::kNumSides; ++s) { hop (g, mirror (s, kRail), kRow3); node (g, mirror (s, kRail), kRow2); }

    // ---- Knob arcs (7:30 round to 4:30) with a dot at each end (and the centre for the two-sided ones), and their labels
    for (const auto& k : knobInfo())
    {
        const float a = isLive (k.id) ? 1.0f : dimAlpha;
        juce::Path arc;
        arc.addCentredArc (k.x, k.y, k.r, k.r, 0.0f, juce::degreesToRadians (-135.0f), juce::degreesToRadians (135.0f), true);
        g.setColour (gold().withMultipliedAlpha (a));
        g.strokePath (arc, juce::PathStrokeType (0.9f));
        const float d = k.r * 0.70710678f;
        g.fillEllipse (k.x - d - 1.5f, k.y + d - 1.5f, 3.0f, 3.0f);
        g.fillEllipse (k.x + d - 1.5f, k.y + d - 1.5f, 3.0f, 3.0f);
        if (k.bipolar) g.fillEllipse (k.x - 1.5f, k.y - k.r - 1.5f, 3.0f, 3.0f);
        const auto c = text().withMultipliedAlpha (a);
        if (k.place == Place::Below)       textIn (g, k.label, labelFont(), k.x + 0.6f, k.labelY, c, J::centred);
        else if (k.place == Place::Right)  textIn (g, k.label, labelFont(), k.x + 19.0f, k.labelY, c, J::centredLeft);
        else                               textIn (g, k.label, labelFont(), k.x - 18.0f, k.labelY, c, J::centredRight);
    }

    // ---- the bunkers' small texts
    for (int s = 0; s < bg::kNumSides; ++s)
    {
        const auto just = s == 0 ? J::centredRight : J::centredLeft;
        textIn (g, "ROOM", boxFont(), mirror (s, 308), 81.3f, goldText(), just);
        textIn (g, "FILTER", boxFont(), mirror (s, 308), 221.9f, goldText(), just);
        textIn (g, "STATIC", boxFont(), mirror (s, 308), 367.9f, goldText(), just);
        textIn (g, "IN", labelFont(), mirror (s, 25), 123.0f, text(), J::centred);
        textAt (g, "NOW", mirror (s, 170), kRow2 - 2.0f, muted(), 8.5f, J::centred, false, 0.8f);
        textIn (g, "LOUDNESS", labelFont(), mirror (s, 262), kRow3 + 29.0f, text(), J::centred);
        if (shown.chops == bg::ChopDry) textAt (g, "TO MIX", mirror (s, 115), kRow3 - 18.5f, muted(), 7.6f, J::centred, false, 0.2f);
    }

    // ---- the shared sections
    textAt (g, "OFF: TAILS DIE AWAY", 590.0f, 126.0f, muted(), 7.6f, J::centred, false, 0.2f);
    textAt (g, "ON: PLAYS BY ITSELF", 590.0f, 137.0f, muted(), 7.6f, J::centred, false, 0.2f);
    textIn (g, "TYPE", labelFont(), 510.0f, 266.0f, text(), J::centred);
    textIn (g, "DIVISIONS", labelFont(), 423.0f, 372.0f, text(), J::centred);
    textAt (g, juce::CharPointer_UTF8 ("FAST \xc2\xb7 MID \xc2\xb7 SLOW"), 423.0f, 384.0f, muted(), 7.6f, J::centred, false, 0.4f);
    textIn (g, "CHOPS", labelFont(), 528.0f, 372.0f, text(), J::centred);
    textIn (g, "LISTENS TO", font (8.5f, false, 1.0f), 417.0f, 474.0f, text().withMultipliedAlpha (isLive (listensTo) ? 1.0f : dimAlpha), J::centred);
    textAt (g, "RIGHT KNOBS FOLLOW LEFT", 478.0f, 526.0f, muted(), 7.6f, J::centredLeft, false, 0.3f);

    // ---- Movement, Output, Presets
    for (int i = 0; i < 2; ++i)
    {
        textIn (g, "LFO " + juce::String (i + 1), rowFont(), kLfoX[i], kBottomY + 24.0f, goldText(), J::centredLeft);
        textIn (g, "TO", labelFont(), kLfoX[i] + 92.0f, kBottomY + 104.0f, text(), J::centred);
    }
    line (g, { { 240.0f, kBottomY + 18.0f }, { 240.0f, kBottomY + 142.0f } }, false, 0.6f, 0.7f);
    line (g, { { 500.0f, kMixY }, { kMixX - 23.0f, kMixY } });
    arrow (g, kMixX - 23.0f, kMixY, 1, 0);
    node (g, 500.0f, kMixY);
    textAt (g, "DRY", 508.0f, kMixY - 6.0f, muted(), 8.5f, J::centred, false, 1.0f);
    line (g, { { kMixX + 23.0f, kMixY }, { kOutX - 23.0f, kMixY } });
    arrow (g, kOutX - 23.0f, kMixY, 1, 0);
    line (g, { { kOutX + 23.0f, kMixY }, { 684.0f, kMixY } });
    arrow (g, 684.0f, kMixY, 1, 0);
    box (g, 684.0f, kBottomY + 26.0f, 54.0f, 100.0f);
    textAt (g, "L", 699.5f, kBottomY + 138.0f, muted(), 8.5f);
    textAt (g, "R", 721.5f, kBottomY + 138.0f, muted(), 8.5f);
    textAt (g, "LIMITER ALWAYS ON", 598.0f, kBottomY + 138.0f, muted(), 8.5f, J::centred, false, 0.8f);
    textAt (g, "KEEPS QUALITY", kPresetX, kBottomY + 108.0f, muted(), 8.5f, J::centred, false, 0.8f);
    line (g, { { 790.0f, kBottomY + 130.0f }, { 812.0f, kBottomY + 130.0f } });
    textAt (g, "SOUND", 818.0f, kBottomY + 133.0f, muted(), 8.5f, J::centredLeft, false, 0.8f);
    line (g, { { 880.0f, kBottomY + 130.0f }, { 902.0f, kBottomY + 130.0f } }, true);
    textAt (g, "PUSH", 908.0f, kBottomY + 133.0f, muted(), 8.5f, J::centredLeft, false, 0.8f);
}

// ------------------------------------------------------------------------------------------------ live drawing

juce::String BetongeistPanel::valueText (const KnobInfo& k) const
{
    if (k.side >= 0)
    {
        const auto& s = shown.side[k.side];
        const auto& id = side[k.side];
        if (k.id == id[Input]) return inputText (s.input);
        if (k.id == id[Feedback]) return percentText (s.feedback);
        if (k.id == id[FeedbackPush]) return signedText (s.feedbackPush);
        if (k.id == id[Q]) return qText (s.q);
        if (k.id == id[FilterPush]) return signedText (s.filterPush);
        if (k.id == id[Static]) return percentText (s.stat);
        return levelText (s.level);
    }
    if (k.id == acoustics) return percentText (shown.acoustics);
    if (k.id == starve) return percentText (shown.starve);
    if (k.id == filter) return filterText (shown.filter);
    if (k.id == step) return percentText (shown.step);
    if (k.id == speed) return msText (bg::speedMs (shown.speed));
    for (int i = 0; i < 2; ++i)
    {
        if (k.id == lfoRate[i]) return rateText (shown.lfoRate[i], shown.lfoSync[i]);
        if (k.id == lfoAmount[i]) return signedText (shown.lfoAmount[i]);
        if (k.id == lfoSpread[i]) return spreadText (shown.lfoSpread[i]);
    }
    if (k.id == mix) return percentText (shown.mix);
    return levelText (shown.out);
}

void BetongeistPanel::paintOverChildren (juce::Graphics& g)
{
    using J = juce::Justification;
    const auto& eng = proc.getEngine();

    // (each part is skipped when it is not being redrawn)
    const auto& info = knobInfo();
    for (size_t i = 0; i < info.size() && i < values.size(); ++i)
        if (g.clipRegionIntersects (valueArea (info[i])))
        {
            const auto& k = info[i];
            const auto c = muted().withMultipliedAlpha (values[i].live ? 1.0f : dimAlpha);
            if (k.place == Place::Below)      textAt (g, values[i].text, k.x, k.labelY + 13.0f, c, 9.5f);
            else if (k.place == Place::Right) textAt (g, values[i].text, k.x + 19.0f, k.labelY + 13.0f, c, 9.5f, J::centredLeft);
            else                              textAt (g, values[i].text, k.x + 17.0f, k.labelY, c, 9.5f, J::centredLeft);
        }

    for (int s = 0; s < bg::kNumSides; ++s)
    {
        const float x0 = boxX (s);
        // The room: what is ringing in it, the newest sound at the side it came in
        {
            juce::Path bars;
            const float mid = kRoomY + 22.0f;
            for (int i = 0; i < bg::Engine::kRoomBars; ++i)
            {
                const float h = 0.7f + 18.0f * std::pow (std::min (1.0f, eng.roomBar (s, i) / 0.62f), 0.7f);
                const float x = s == 0 ? x0 + 5.0f + 3.9f * (float) i : x0 + kBoxW - 7.4f - 3.9f * (float) i;
                g.setColour (text().withAlpha (0.62f - 0.42f * (float) i / (float) bg::Engine::kRoomBars));
                g.fillRect (x, mid - h, 2.4f, 2.0f * h);
            }
        }
        // The filter as it is now, and a gold mark where the shared Filter knob points
        {
            const float hz = eng.filterNow (s), q = bg::filterQ (shown.used (s).q);
            juce::Path p;
            for (int i = 0; i <= 131; ++i)
            {
                const float f = 40.0f * std::pow (375.0f, (float) i / 131.0f) / hz, f2 = f * f;
                const float top = shown.filterType == bg::TypeLow ? 1.0f : (shown.filterType == bg::TypeBand ? 1.6f * f / q : f2);
                const float db = 20.0f * std::log10 (std::max (1.0e-4f, top / std::sqrt ((1.0f - f2) * (1.0f - f2) + f2 / (q * q))));
                const juce::Point<float> pt (x0 + 6.0f + 2.0f * (float) i, juce::jlimit (kFilterY + 3.0f, kFilterY + 41.5f, kFilterY + 22.0f - 1.05f * db));
                if (i == 0) p.startNewSubPath (pt); else p.lineTo (pt);
            }
            g.setColour (text().withAlpha (0.85f));
            g.strokePath (p, juce::PathStrokeType (1.2f));
            g.setColour (gold());
            g.fillRect (filterX (x0, bg::filterHz (shown.filter)) - 0.7f, kFilterY + 37.0f, 1.4f, 6.5f);
            char buf[32];
            bg::formatHz (hz, buf, (int) sizeof (buf));
            textAt (g, buf, mirror (s, 170), kRow2 + 13.0f, text(), 11.0f, J::centred, false, 0.2f);
        }
        // The static: open is tall, shut is flat, the newest at the outer side
        {
            juce::RectangleList<float> bars;
            for (int i = 0; i < bg::Engine::kStaticBars; ++i)
            {
                const float h = 0.7f + 14.3f * juce::jlimit (0.0f, 1.0f, eng.staticBar (s, i));
                const float x = s == 0 ? x0 + 5.0f + 2.0f * (float) i : x0 + kBoxW - 7.0f - 2.0f * (float) i;
                bars.addWithoutMerging ({ x, kStaticY + 22.0f - h, 2.0f, 2.0f * h });
            }
            g.setColour (text().withAlpha (0.6f));
            g.fillRectList (bars);
        }
        // How far the other side is pushing this one: a cream arc from the middle of each Push knob
        for (bool toFilter : { false, true })
        {
            const float v = pushedBy (s, toFilter);
            if (std::fabs (v) < 0.01f) continue;
            juce::Path arc;
            arc.addCentredArc (mirror (s, 262), toFilter ? kRow2 : kRow1, kPushR + 3.6f, kPushR + 3.6f, 0.0f, 0.0f, juce::degreesToRadians (135.0f * juce::jlimit (-1.0f, 1.0f, v)), true);
            g.setColour (text().withAlpha (0.8f));
            g.strokePath (arc, juce::PathStrokeType (2.2f, juce::PathStrokeType::curved, juce::PathStrokeType::butt));
        }
        // This side's loudness, over the 28 dB that push
        const float db = eng.loudness (s);
        const int on = juce::jlimit (0, 12, juce::roundToInt (12.0f * (db + 38.0f) / 28.0f));
        for (int i = 0; i < 12; ++i)
        {
            const float x = mirror (s, 226.0f + 6.2f * (float) i);
            light (g, s == 0 ? x : x - 4.6f, kRow3 - 7.0f, 4.6f, 14.0f, i < on);
        }
        textAt (g, loudnessText (db), mirror (s, 262), kRow3 + 42.0f, muted(), 9.5f);
    }

    for (int c = 0; c < 2; ++c)
    {
        const int o = lit (eng.outPeak (c), 14);
        for (int i = 0; i < 14; ++i) light (g, 690.0f + 22.0f * (float) c, kBottomY + 117.0f - 6.4f * (float) i, 19.0f, 4.6f, i < o);
    }
    // an LFO's lamp lights in its upper half, so it blinks at its rate
    for (int k = 0; k < 2; ++k) drawLamp (g, kLfoX[k] + 42.0f, kBottomY + 20.6f, shown.lfoTo[k] != bg::ToOff && eng.lfoNow (k) > 0.0f, 3.0f);

    if (g.clipRegionIntersects (presetLineArea()))
        textAt (g, bg::presets::kInfo[juce::jlimit (0, bg::presets::kNumPresets - 1, proc.getCurrentProgram())].line, kPresetX, 644.0f, text(), 9.5f);
}

// ================================================================================================ editor

BetongeistAudioProcessorEditor::BetongeistAudioProcessorEditor (BetongeistAudioProcessor& p)
    : juce::AudioProcessorEditor (p), proc (p), panel (p)
{
    addAndMakeVisible (panel);
    panel.setBounds (0, 0, panelW, panelH);
    panel.onZoomChosen = [this] (int z) { applyZoom (z); };
    setResizable (false, false);
    applyZoom (proc.getZoom());
}

void BetongeistAudioProcessorEditor::applyZoom (int z)
{
    proc.setZoom (z);
    const float s = BetongeistAudioProcessor::kZooms[proc.getZoom()];
    setSize (juce::roundToInt ((float) panelW * s), juce::roundToInt ((float) panelH * s));
}

void BetongeistAudioProcessorEditor::paint (juce::Graphics& g)
{
    g.fillAll (window());
}

void BetongeistAudioProcessorEditor::resized()
{
    const float s = (float) getWidth() / (float) panelW;
    panel.setTransform (juce::AffineTransform::scale (s));
}
