#pragma once

#include "Pitch.hpp"
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace mux76::harmonic {

enum class ChordQuality : uint8_t {
    Major = 0,
    Minor,
    Diminished,
    Augmented,
    Sus2,
    Sus4,
    Power5,
    Major7,
    Minor7,
    Dominant7,
    HalfDiminished7,
    Diminished7,
    MinorMajor7,
    Augmented7,
    Major6,
    Minor6,
    Add9,
    MinorAdd9,
    Major9,
    Minor9,
    Dominant9,
    Major11,
    Minor11,
    Dominant11,
    Major13,
    Dominant13,
    Dom7Sharp9,
    Dom7Flat9,
    Custom
};

enum class ChordColorPreset : uint8_t {
    Triads = 0,
    Sevenths,
    Ninths,
    SusAdd,
    Sixths,
    OpenPower
};

struct Chord {
    PitchClass root = 0;
    PitchClass bass = 0; // equals root unless slash/inversion
    ChordQuality quality = ChordQuality::Major;
    std::vector<int8_t> intervals = {0, 4, 7}; // semitones relative to root
    int8_t octaveOffset = 0; // -2 .. +2
    std::string customLabel;

    uint16_t pitchClassMask() const noexcept;
    std::string symbol(bool preferFlats = false) const;
    std::vector<uint8_t> rawMidiNotes(int baseOctave = 4) const;

    bool operator==(const Chord& other) const noexcept = default;
};

struct DetectedChordResult {
    Chord chord;
    float confidence = 0.0f; // 0.0 .. 1.0
    int matchedNotes = 0;
    int extraNotes = 0;
};

class ChordTheory {
public:
    static std::vector<int8_t> intervalsForQuality(ChordQuality q);
    static std::string qualitySuffix(ChordQuality q);
    static Chord makeChord(PitchClass root, ChordQuality q, std::optional<PitchClass> bass = std::nullopt);

    // Apply a color preset (e.g., upgrade triad to 7th, 9th, sus/add) based on scale context
    static Chord applyColorToDiatonicDegree(const std::vector<PitchClass>& scalePcs,
                                            size_t degreeIndex,
                                            ChordColorPreset color);

    // Generate chord variations (triad, 7th, 9th, sus, altered, slash) for a given chord
    static std::vector<Chord> generateVariations(const Chord& baseChord);

    // Real-time MIDI chord recognizer from active MIDI note numbers
    static std::optional<DetectedChordResult> detectChord(const std::vector<uint8_t>& midiNotes);
};

} // namespace mux76::harmonic
