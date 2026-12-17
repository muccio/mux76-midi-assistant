#pragma once

#include "ChordTheory.hpp"
#include "Pitch.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace mux76::harmonic {

enum class VoicingProfile : uint8_t {
    Off = 0,
    Dynamic,
    DynamicC2B3,
    DynamicC3B4,
    Open,
    Drop2,
    Drop3,
    Guitar,
    Count
};

inline std::string voicingProfileName(VoicingProfile p) {
    switch (p) {
        case VoicingProfile::Off:         return "Off (Root)";
        case VoicingProfile::Dynamic:     return "Dynamic";
        case VoicingProfile::DynamicC2B3: return "Dynamic C2-B3";
        case VoicingProfile::DynamicC3B4: return "Dynamic C3-B4";
        case VoicingProfile::Open:        return "Open";
        case VoicingProfile::Drop2:       return "Drop 2";
        case VoicingProfile::Drop3:       return "Drop 3";
        case VoicingProfile::Guitar:      return "Guitar";
        case VoicingProfile::Count:
        default:                          return "Off (Root)";
    }
}

class VoiceLeading {
public:
    // Produce voiced MIDI notes for a chord given profile, tonal center pitch class, and optional previous chord notes
    static std::vector<uint8_t> voiceChord(const Chord& chord,
                                           VoicingProfile profile,
                                           PitchClass tonalCenter = 0,
                                           int baseOctave = 4,
                                           const std::vector<uint8_t>& previousNotes = {});

    // Invert a sorted set of MIDI notes up (+1) or down (-1)
    static std::vector<uint8_t> invertNotes(std::vector<uint8_t> notes, int steps);
};

} // namespace mux76::harmonic
