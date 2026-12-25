# The Betongeist plugin wrapper: what Logic sees (AU, and VST3), the controls and the panel.
# The sound itself lives in ../engine.
#
# The identifiers below were chosen once, for the first build (0.1.0), and must never change (Logic finds saved projects'
# plugins by them). Plugin code Btgs is used by no other particledots plugin (checked against every repo, 2026-12-24).
# PRODUCT_NAME is the file name (Betongeist.component / .vst3); PLUGIN_NAME is the name Logic shows.

juce_add_plugin(Betongeist
    COMPANY_NAME                "particledots"
    BUNDLE_ID                   com.particledots.betongeist
    PLUGIN_MANUFACTURER_CODE    Pdot
    PLUGIN_CODE                 Btgs
    FORMATS                     AU VST3
    PRODUCT_NAME                "Betongeist"
    PLUGIN_NAME                 "Betongeist"
    DESCRIPTION                 "Two small broken rooms that push each other (inspired by the Djupviks Elektronik Bunker Archeology modules; not affiliated)"
    IS_SYNTH                    FALSE
    NEEDS_MIDI_INPUT            FALSE
    NEEDS_MIDI_OUTPUT           FALSE
    IS_MIDI_EFFECT              FALSE
    COPY_PLUGIN_AFTER_BUILD     FALSE
    VST3_CATEGORIES             Fx Reverb
    AU_MAIN_TYPE                kAudioUnitType_Effect
)

target_sources(Betongeist PRIVATE
    Source/Parameters.h
    Source/Parameters.cpp
    Source/PluginProcessor.h
    Source/PluginProcessor.cpp
    Source/PluginEditor.h
    Source/PluginEditor.cpp
    Source/Controls.h
    Source/Controls.cpp
    Source/Style.h
)

target_compile_definitions(Betongeist PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
)

target_link_libraries(Betongeist
    PRIVATE
        betongeist_engine
        BetongeistFonts
        juce::juce_audio_processors
        juce::juce_gui_basics
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags
)
