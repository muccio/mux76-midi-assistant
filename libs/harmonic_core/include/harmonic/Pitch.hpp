#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string>

namespace mux76::harmonic {

using PitchClass = uint8_t; // 0 = C, 1 = C#/Db, ..., 11 = B

constexpr PitchClass normalizePitchClass(int semitone) noexcept {
    int m = semitone % 12;
    if (m < 0) m += 12;
    return static_cast<PitchClass>(m);
}

constexpr uint8_t clampMidiNote(int note) noexcept {
    return static_cast<uint8_t>(std::clamp(note, 0, 127));
}

constexpr uint16_t pitchClassBit(PitchClass pc) noexcept {
    return static_cast<uint16_t>(1u << (pc % 12));
}

inline std::string pitchClassName(PitchClass pc, bool preferFlats = false) {
    static constexpr std::array<const char*, 12> kSharps = {
        "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"
    };
    static constexpr std::array<const char*, 12> kFlats = {
        "C", "Db", "D", "Eb", "E", "F", "Gb", "G", "Ab", "A", "Bb", "B"
    };
    return preferFlats ? kFlats[pc % 12] : kSharps[pc % 12];
}

inline std::string midiNoteName(uint8_t midiNote, bool preferFlats = false) {
    int octave = (static_cast<int>(midiNote) / 12) - 1;
    return pitchClassName(static_cast<PitchClass>(midiNote % 12), preferFlats) + std::to_string(octave);
}

inline bool isWhiteKey(PitchClass pc) noexcept {
    switch (pc % 12) {
        case 0: case 2: case 4: case 5: case 7: case 9: case 11:
            return true;
        default:
            return false;
    }
}

inline double midiNoteToHz(uint8_t midiNote, double a4Hz = 440.0) noexcept {
    return a4Hz * std::pow(2.0, (static_cast<double>(midiNote) - 69.0) / 12.0);
}

} // namespace mux76::harmonic
