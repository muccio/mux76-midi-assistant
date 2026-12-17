#pragma once

#include "ChordTheory.hpp"
#include "Pitch.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace mux76::harmonic {

struct ScaleDefinition {
    std::string id;
    std::string name;
    std::string mood;
    std::vector<uint8_t> intervals; // semitones from root (always starts with 0)
};

struct Scale {
    PitchClass root = 0;
    std::string definitionId = "major";
    std::string name = "Major";
    std::string mood = "Bright / Stable";
    std::vector<uint8_t> intervals = {0, 2, 4, 5, 7, 9, 11};

    uint16_t pitchClassMask() const noexcept;
    std::vector<PitchClass> pitchClasses() const;
    bool containsPitchClass(PitchClass pc) const noexcept;
    std::string displayName(bool preferFlats = false) const;
    std::vector<Chord> diatonicChords(ChordColorPreset color = ChordColorPreset::Triads) const;
    std::string romanNumeral(size_t degreeIndex, const Chord& chord) const;
};

struct ScaleMatchResult {
    Scale scale;
    int noteMatchCount = 0;
    int totalInputNotes = 0;
    int chordMatchCount = 0;
    float score = 0.0f;
};

class ScaleCatalog {
public:
    static const std::vector<ScaleDefinition>& definitions();
    static Scale makeScale(PitchClass root, const std::string& definitionId);
    static std::vector<Scale> allScales();

    // Rank scales by matching pitch classes and/or detected chords
    static std::vector<ScaleMatchResult> rankScales(const std::vector<PitchClass>& inputNotes,
                                                    const std::vector<Chord>& inputChords = {},
                                                    std::optional<PitchClass> requiredRoot = std::nullopt);

    // Transpose chord to best match target scale (Lock to Scale)
    static Chord transposeChordToScale(const Chord& chord, const Scale& sourceScale, const Scale& targetScale);
};

} // namespace mux76::harmonic
