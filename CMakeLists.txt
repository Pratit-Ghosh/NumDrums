cmake_minimum_required(VERSION 3.22)

project(NumDrums VERSION 0.1.0)

# Download JUCE automatically at configure time (no manual install needed)
include(FetchContent)
FetchContent_Declare(
    JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.8
    GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(NumDrums
    COMPANY_NAME "Past Tense Studios"
    PRODUCT_NAME "NumDrums"
    IS_SYNTH TRUE                  # shows up as an Instrument in the DAW
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE         # MIDI out to the drum plugin
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE   # needed so the numpad keys reach the plugin window
    COPY_PLUGIN_AFTER_BUILD FALSE
    PLUGIN_MANUFACTURER_CODE Ptst
    PLUGIN_CODE Ndrm
    FORMATS VST3)

# All key artwork (filmstrips) baked into the plugin. Replace the PNGs in Assets/ with your own.
#   key_*.png     : pattern-editor keys, 4 frames (unused / note off / note on / running light)
#   numkey_*.png  : main-panel numpad keys, 2 frames (up / pressed)
#   btn_presets.png / btn_edit.png : Presets and Edit buttons, 3 frames (off / on / mouse-down)
#   bg_main.png / bg_pattern.png   : window backgrounds (see Source/Skin.h)
juce_add_binary_data(NumDrumsAssets SOURCES
    Assets/key_red.png
    Assets/key_orange.png
    Assets/key_yellow.png
    Assets/key_white.png
    Assets/numkey_0.png
    Assets/numkey_1.png
    Assets/numkey_2.png
    Assets/numkey_3.png
    Assets/numkey_4.png
    Assets/numkey_5.png
    Assets/numkey_6.png
    Assets/numkey_7.png
    Assets/numkey_8.png
    Assets/numkey_9.png
    Assets/numkey_period.png
    Assets/btn_presets.png
    Assets/btn_edit.png
    Assets/bg_main.png
    Assets/bg_pattern.png)

target_sources(NumDrums PRIVATE
    Source/PluginProcessor.cpp
    Source/PluginProcessor.h
    Source/PluginEditor.cpp
    Source/PluginEditor.h
    Source/Skin.h)

target_compile_definitions(NumDrums PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(NumDrums
    PRIVATE
        NumDrumsAssets
        juce::juce_audio_utils
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_warning_flags)
