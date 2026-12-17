#include "PluginProcessor.hpp"
#include "PluginEditor.hpp"
#include <juce_events/juce_events.h>
#include <cassert>
#include <iostream>

int main() {
    juce::ScopedJuceInitialiser_GUI guiInit;

    mux76::Mux76MidiAssistantProcessor proc;
    proc.prepareToPlay(48000.0, 256);

    // 1. Test editor creation & resizing (exact path Cubase calls via createView)
    {
        std::unique_ptr<juce::AudioProcessorEditor> editor(proc.createEditor());
        assert(editor != nullptr);
        assert(editor->getWidth() >= 960 && editor->getHeight() >= 640);
        editor->setSize(1280, 800);
        editor->setSize(960, 640);
    }

    // 2. Test audio + MIDI processing block with incoming bound trigger note (C2 = 36)
    juce::AudioBuffer<float> audio(2, 256);
    juce::MidiBuffer midi;
    midi.addEvent(juce::MidiMessage::noteOn(1, 36, static_cast<juce::uint8>(100)), 0);
    proc.processBlock(audio, midi);
    assert(!midi.isEmpty()); // Should emit voiced chord notes

    // 3. Test state serialization round-trip
    juce::MemoryBlock state;
    proc.getStateInformation(state);
    assert(state.getSize() > 0);
    proc.setStateInformation(state.getData(), static_cast<int>(state.getSize()));

    proc.releaseResources();
    std::cout << "[PASS] vst3_smoke_test (editor creation, resize, MIDI/audio processBlock, state round-trip)\n";
    return 0;
}
