#pragma once

#include "ChordTheory.hpp"
#include "ScaleCatalog.hpp"
#include <string>
#include <vector>

namespace mux76::harmonic {

enum class SuggestionCategory : uint8_t {
    Diatonic = 0,
    Borrowed,
    Adventurous
};

struct ChordSuggestion {
    Chord chord;
    SuggestionCategory category;
    std::string rationale;
};

struct NeoRiemannianSet {
    Chord parallel;     // P: C maj <-> C min
    Chord leadingTone;  // L: C maj <-> E min
    Chord relative;     // R: C maj <-> A min
    Chord slide;        // S (LPR): shares 3rd
    Chord hexatonicPole; // H (LPL)
};

struct MediantSet {
    Chord lowerMajorThirdMin; // root - 4 minor
    Chord lowerMajorThirdMaj; // root - 4 major
    Chord lowerMinorThirdMin; // root - 3 minor
    Chord lowerMinorThirdMaj; // root - 3 major
    Chord upperMinorThirdMin; // root + 3 minor
    Chord upperMinorThirdMaj; // root + 3 major
    Chord upperMajorThirdMin; // root + 4 minor
    Chord upperMajorThirdMaj; // root + 4 major
};

class ModulationEngine {
public:
    // Contextual chord suggestions (Diatonic + Borrowed + Adventurous)
    static std::vector<ChordSuggestion> suggestNextChords(const Scale& scale,
                                                          const Chord& currentChord,
                                                          ChordColorPreset color = ChordColorPreset::Sevenths);

    // Neo-Riemannian P, L, R, Slide, Hexatonic Pole transforms
    static NeoRiemannianSet neoRiemannian(const Chord& chord);

    // Chromatic mediants (+/- 3 and +/- 4 semitones)
    static MediantSet chromaticMediants(const Chord& chord);

    // Pivot chords shared between sourceScale and targetScale for smooth modulation
    static std::vector<Chord> modulationPivotChords(const Scale& sourceScale, const Scale& targetScale);

    // Secondary dominant (V7/X) and predominant (ii7/X) leading to targetChord
    static std::vector<Chord> secondaryDominantPath(const Chord& targetChord);

    // Circle of Fifths pitch classes in clockwise order (C, G, D, A, E, B, F#, Db, Ab, Eb, Bb, F)
    static std::array<PitchClass, 12> circleOfFifthsOrder() noexcept;
};

} // namespace mux76::harmonic
