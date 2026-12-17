#pragma once

#include "PreviewSynth.hpp"
#include "harmonic/ChordTheory.hpp"
#include "harmonic/ModulationEngine.hpp"
#include "harmonic/PerformanceEngine.hpp"
#include "harmonic/ProgressionModel.hpp"
#include "harmonic/ScaleCatalog.hpp"
#include "harmonic/VoiceLeading.hpp"

#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <memory>
#include <mutex>
#include <vector>

namespace mux76 {

struct CapturedMidiEvent {
    double timeBeats = 0.0;
    uint8_t note = 60;
    uint8_t velocity = 96;
    bool isNoteOn = true;
};

struct UiAuditionCommand {
    bool isNoteOn = true;
    uint8_t velocity = 96;
    uint8_t noteCount = 0;
    std::array<uint8_t, 12> notes{};
};

class Mux76MidiAssistantProcessor : public juce::AudioProcessor {
public:
    Mux76MidiAssistantProcessor();
    ~Mux76MidiAssistantProcessor() override = default;

    // AudioProcessor overrides
    void prepareToPlay(double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;
    bool isBusesLayoutSupported(const BusesLayout& layouts) const override;
    void processBlock(juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "mux76 MIDI Assistant"; }
    bool acceptsMidi() const override { return true; }
    bool producesMidi() const override { return true; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.8; }

    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const juce::String getProgramName(int) override { return "Default"; }
    void changeProgramName(int, const juce::String&) override {}

    void getStateInformation(juce::MemoryBlock& destData) override;
    void setStateInformation(const void* data, int sizeInBytes) override;

    // --- Thread-safe State API for UI ---
    harmonic::ProgressionState getProgressionStateCopy() const;
    void setProgressionState(const harmonic::ProgressionState& newState);
    uint64_t getStateRevision() const noexcept { return stateRevision_.load(std::memory_order_acquire); }

    // Transport & Sync Controls
    void setInternalPlaying(bool playing);
    bool isPlaying() const noexcept { return isPlayingTelemetry_.load(std::memory_order_relaxed); }
    void setLoopEnabled(bool loop) noexcept { loopEnabled_.store(loop, std::memory_order_relaxed); }
    bool isLoopEnabled() const noexcept { return loopEnabled_.load(std::memory_order_relaxed); }
    void setDawSyncEnabled(bool sync) noexcept { dawSyncEnabled_.store(sync, std::memory_order_relaxed); }
    bool isDawSyncEnabled() const noexcept { return dawSyncEnabled_.load(std::memory_order_relaxed); }
    void setManualBpm(double bpm) noexcept { manualBpm_.store(std::clamp(bpm, 40.0, 240.0), std::memory_order_relaxed); }
    double getCurrentBpm() const noexcept { return currentBpmTelemetry_.load(std::memory_order_relaxed); }
    int getPlayingSlotIndex() const noexcept { return playingSlotTelemetry_.load(std::memory_order_relaxed); }

    // Preview Synth Controls
    void setSynthPreset(PreviewSynthPreset p) noexcept { synthPreset_.store(static_cast<int>(p), std::memory_order_relaxed); }
    PreviewSynthPreset getSynthPreset() const noexcept { return static_cast<PreviewSynthPreset>(synthPreset_.load(std::memory_order_relaxed)); }
    void setSynthGain(float g) noexcept { synthGain_.store(std::clamp(g, 0.0f, 1.5f), std::memory_order_relaxed); }
    float getSynthGain() const noexcept { return synthGain_.load(std::memory_order_relaxed); }
    void setSynthCutoff(float c) noexcept { synthCutoff_.store(std::clamp(c, 0.05f, 1.0f), std::memory_order_relaxed); }
    float getSynthCutoff() const noexcept { return synthCutoff_.load(std::memory_order_relaxed); }

    // UI Audition & Panic
    void triggerUiChordAudition(const harmonic::Chord& chord, uint8_t velocity = 96);
    void triggerUiNotesAudition(const std::vector<uint8_t>& notes, uint8_t velocity = 96);
    void releaseUiAudition();
    void triggerMidiPanic() noexcept { panicRequested_.store(true, std::memory_order_release); }

    // Detect MIDI (Live)
    void setDetectMidiActive(bool active);
    bool isDetectMidiActive() const noexcept { return detectMidiActive_.load(std::memory_order_relaxed); }
    std::vector<harmonic::Chord> getDetectedChords() const;
    void clearDetectedChords();
    bool importMidiFileForDetection(const juce::File& midiFile);

    // Capture MIDI (Record + Export/Drag)
    void setCaptureMidiActive(bool active);
    bool isCaptureMidiActive() const noexcept { return captureMidiActive_.load(std::memory_order_relaxed); }
    size_t getCapturedEventCount() const;
    bool exportCapturedMidiToFile(const juce::File& destFile) const;
    bool exportProgressionToMidiFile(const juce::File& destFile) const;

    // JSON Progression Save/Load
    juce::String serializeStateToJson() const;
    bool deserializeStateFromJson(const juce::String& jsonText);

    // Active Notes Bitmask Telemetry (for 60fps keyboard rendering)
    bool isMidiNoteActive(uint8_t note) const noexcept;
    float getOutputPeakLinear() const noexcept { return outputPeak_.load(std::memory_order_relaxed); }

private:
    struct CompiledSlot {
        harmonic::Chord chord;
        double startBeat = 0.0;
        double durationBeats = 4.0;
        std::vector<uint8_t> voicedNotes;
        std::vector<harmonic::ScheduledMotionNote> motionEvents;
    };

    struct CompiledState {
        harmonic::ProgressionState source;
        std::vector<harmonic::Chord> scaleChords;
        std::vector<std::vector<uint8_t>> scaleVoicedChords;
        std::vector<CompiledSlot> compiledSlots;
        double totalBeats = 0.0;
    };

    std::shared_ptr<const CompiledState> compileState(const harmonic::ProgressionState& st) const;
    void emitNoteOn(juce::MidiBuffer& outMidi, int sampleOffset, uint8_t note, uint8_t velocity, double beatPos);
    void emitNoteOff(juce::MidiBuffer& outMidi, int sampleOffset, uint8_t note, double beatPos);
    void flushAllActiveNotes(juce::MidiBuffer& outMidi, int sampleOffset, double beatPos);
    void pushDetectedChordFromRt(const harmonic::Chord& chord);

    mutable std::mutex stateMutex_;
    harmonic::ProgressionState progressionState_;
    std::shared_ptr<const CompiledState> compiledState_;
    juce::SpinLock rtSwapLock_;
    std::shared_ptr<const CompiledState> rtState_;
    std::atomic<uint64_t> stateRevision_{1};

    // Transport / Sync atomics
    std::atomic<bool> internalPlaying_{false};
    std::atomic<bool> loopEnabled_{true};
    std::atomic<bool> dawSyncEnabled_{true};
    std::atomic<double> manualBpm_{120.0};
    std::atomic<bool> isPlayingTelemetry_{false};
    std::atomic<double> currentBpmTelemetry_{120.0};
    std::atomic<int> playingSlotTelemetry_{-1};
    std::atomic<bool> panicRequested_{false};

    // Synth atomics
    std::atomic<int> synthPreset_{static_cast<int>(PreviewSynthPreset::WarmEP)};
    std::atomic<float> synthGain_{0.85f};
    std::atomic<float> synthCutoff_{0.78f};
    std::atomic<float> outputPeak_{0.0f};

    // RT Synth & Sequencer state
    PreviewSynth synth_;
    double sampleRate_ = 44100.0;
    double internalBeatCursor_ = 0.0;
    double prevBlockEndBeat_ = -1.0;
    bool wasPlaying_ = false;

    // Active output note ref-counts & bitmasks
    std::array<uint8_t, 128> activeOutputRefCount_{};
    std::atomic<uint64_t> activeNotesLow_{0};
    std::atomic<uint64_t> activeNotesHigh_{0};

    // Track held incoming notes -> emitted notes (for clean release on Bound/KeysLock notes)
    struct HeldTrigger {
        bool active = false;
        uint8_t count = 0;
        std::array<uint8_t, 12> emittedNotes{};
    };
    std::array<HeldTrigger, 128> heldTriggers_{};
    std::optional<harmonic::Chord> rtLastPlayedChord_;
    std::atomic<int> rtVoicingOverride_{-1}; // -1 = use config, >=0 = live keyswitch override

    // UI Audition lock-free FIFO
    static constexpr int kAuditionFifoSize = 64;
    juce::AbstractFifo auditionFifo_{kAuditionFifoSize};
    std::array<UiAuditionCommand, kAuditionFifoSize> auditionBuffer_{};
    std::array<uint8_t, 12> uiHeldNotes_{};
    uint8_t uiHeldCount_ = 0;

    // Detect MIDI state
    std::atomic<bool> detectMidiActive_{false};
    std::array<bool, 128> detectHeldNotes_{};
    uint64_t detectSamplesSinceLastChange_ = 0;
    bool detectPendingCommit_ = false;
    mutable std::mutex detectedMutex_;
    std::vector<harmonic::Chord> detectedChords_;

    // Capture MIDI lock-free FIFO -> drain on stop/query
    std::atomic<bool> captureMidiActive_{false};
    double captureOriginBeat_ = 0.0;
    bool captureHasOrigin_ = false;
    static constexpr int kCaptureFifoSize = 4096;
    mutable juce::AbstractFifo captureFifo_{kCaptureFifoSize};
    std::array<CapturedMidiEvent, kCaptureFifoSize> captureRing_{};
    mutable std::mutex captureStorageMutex_;
    mutable std::vector<CapturedMidiEvent> capturedEvents_;
    void drainCaptureFifo() const;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Mux76MidiAssistantProcessor)
};

} // namespace mux76
