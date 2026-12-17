#pragma once

#include "ChordTheory.hpp"
#include "ScaleCatalog.hpp"
#include "VoiceLeading.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mux76::harmonic {

enum class BindTarget : uint8_t {
    Off = 0,
    MainProgression,
    CurrentScale
};

enum class BindKeyLayout : uint8_t {
    WhiteKeys = 0,
    AllKeys,
    ScaleKeys
};

enum class KeysLockMode : uint8_t {
    Off = 0,
    ScaleNotesMapped,
    ScaleNotesOnly,
    ScaleWhiteKeys,
    ChordNotes,
    ChordExtensions,
    ChordScales
};

enum class MotionMode : uint8_t {
    Off = 0,       // Play chord simultaneously
    ArpUp,
    ArpDown,
    ArpUpDown,
    StrumUp,
    StrumDown,
    Pulse8th,
    BassAndChord
};

enum class MotionRate : uint8_t {
    Quarter = 0,   // 1/4 (1.0 beat)
    Eighth,        // 1/8 (0.5 beat)
    Sixteenth,     // 1/16 (0.25 beat)
    EighthTriplet  // 1/8T (1/3 beat)
};

inline double motionRateToBeats(MotionRate r) noexcept {
    switch (r) {
        case MotionRate::Quarter:       return 1.0;
        case MotionRate::Eighth:        return 0.5;
        case MotionRate::Sixteenth:     return 0.25;
        case MotionRate::EighthTriplet: return 1.0 / 3.0;
        default:                        return 0.5;
    }
}

inline std::string keysLockModeName(KeysLockMode m) {
    switch (m) {
        case KeysLockMode::Off:              return "Off";
        case KeysLockMode::ScaleNotesMapped: return "Scale Notes Mapped";
        case KeysLockMode::ScaleNotesOnly:   return "Scale Notes Only";
        case KeysLockMode::ScaleWhiteKeys:   return "Scale White Keys";
        case KeysLockMode::ChordNotes:       return "Chord Notes";
        case KeysLockMode::ChordExtensions:  return "Chord Extensions";
        case KeysLockMode::ChordScales:      return "Chord Scales";
        default:                             return "Off";
    }
}

inline std::string motionModeName(MotionMode m) {
    switch (m) {
        case MotionMode::Off:          return "Off (Block Chord)";
        case MotionMode::ArpUp:        return "Arp Up";
        case MotionMode::ArpDown:      return "Arp Down";
        case MotionMode::ArpUpDown:    return "Arp Up-Down";
        case MotionMode::StrumUp:      return "Strum Up";
        case MotionMode::StrumDown:    return "Strum Down";
        case MotionMode::Pulse8th:     return "Rhythmic Pulse";
        case MotionMode::BassAndChord: return "Bass + Chord";
        default:                       return "Off (Block Chord)";
    }
}

struct PerformanceConfig {
    BindTarget bindTarget = BindTarget::MainProgression;
    BindKeyLayout bindLayout = BindKeyLayout::WhiteKeys;
    uint8_t bindStartMidiNote = 36; // C2
    bool keyswitchesEnabled = true; // C1..G1 (MIDI 24..31) select VoicingProfile
    KeysLockMode keysLockMode = KeysLockMode::Off;
    VoicingProfile voicingProfile = VoicingProfile::Dynamic;
    MotionMode motionMode = MotionMode::Off;
    MotionRate motionRate = MotionRate::Eighth;
    float humanizeAmount = 0.0f; // 0.0 .. 1.0 (velocity & micro-timing)
    int8_t globalTransposeSemitones = 0; // -12 .. +12
};

struct ScheduledMotionNote {
    uint8_t midiNote = 60;
    float velocityScale = 1.0f; // 0.0 .. 1.0
    double offsetBeats = 0.0;   // offset from chord start in beats
    double durationBeats = 0.5; // note length in beats
};

class PerformanceEngine {
public:
    // Check if an incoming MIDI note is a keyswitch (C1..G1 = MIDI 24..31)
    static std::optional<VoicingProfile> matchKeyswitch(uint8_t midiNote, const PerformanceConfig& cfg) noexcept;

    // Map an incoming MIDI note to a bound chord index (0..slotCount-1), or nullopt if outside bind range
    static std::optional<size_t> mapNoteToBoundSlot(uint8_t midiNote,
                                                    size_t slotCount,
                                                    const PerformanceConfig& cfg,
                                                    const Scale& activeScale) noexcept;

    // Return the MIDI note numbers currently acting as bind triggers (for keyboard visualization)
    static std::vector<uint8_t> getBindTriggerNotes(size_t slotCount,
                                                    const PerformanceConfig& cfg,
                                                    const Scale& activeScale);

    // Apply Keys Lock transformation to a non-bound incoming MIDI note.
    // Returns nullopt if the key is disabled (e.g. black keys in ScaleWhiteKeys mode).
    static std::optional<uint8_t> applyKeysLock(uint8_t incomingMidiNote,
                                                const PerformanceConfig& cfg,
                                                const Scale& activeScale,
                                                const std::optional<Chord>& lastPlayedChord) noexcept;

    // Expand a voiced chord into timed motion notes over a given chord duration (in beats)
    static std::vector<ScheduledMotionNote> generateMotionNotes(const std::vector<uint8_t>& voicedNotes,
                                                                double chordDurationBeats,
                                                                MotionMode mode,
                                                                MotionRate rate,
                                                                float humanizeAmount = 0.0f,
                                                                uint32_t seed = 1337u);
};

} // namespace mux76::harmonic
