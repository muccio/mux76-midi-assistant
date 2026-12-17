juce_add_plugin(mux76MidiAssistant
    COMPANY_NAME "mux76"
    COMPANY_WEBSITE "https://github.com/muccio/mux76-midi-assistant"
    PRODUCT_NAME "mux76 MIDI Assistant"
    BUNDLE_ID "com.mux76.midiassistant"
    PLUGIN_MANUFACTURER_CODE Mx76
    PLUGIN_CODE M76a
    FORMATS VST3
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_CATEGORIES "Instrument" "Tools"
)

target_sources(mux76MidiAssistant
    PRIVATE
        src/PluginProcessor.cpp
        src/PluginEditor.cpp
)

target_include_directories(mux76MidiAssistant
    PRIVATE
        src
)

target_compile_definitions(mux76MidiAssistant
    PUBLIC
        JUCE_WEB_BROWSER=0
        JUCE_USE_CURL=0
        JUCE_VST3_CAN_REPLACE_VST2=0
        MUX76_VERSION_STRING="${PROJECT_VERSION}"
)

target_link_libraries(mux76MidiAssistant
    PRIVATE
        harmonic_core
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags
)

if(BUILD_TESTING)
    add_executable(vst3_smoke_test tests/PluginSmokeTest.cpp)
    target_include_directories(vst3_smoke_test PRIVATE src)
    target_compile_definitions(vst3_smoke_test PRIVATE JUCE_STANDALONE_APPLICATION=1)
    target_link_libraries(vst3_smoke_test PRIVATE
        mux76MidiAssistant
        harmonic_core
        juce::juce_audio_utils
        juce::juce_dsp
        juce::juce_gui_extra
    )
    add_test(NAME vst3_smoke_test COMMAND vst3_smoke_test)
endif()
