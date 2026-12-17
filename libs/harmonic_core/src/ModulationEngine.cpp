#include "harmonic/ModulationEngine.hpp"
#include <algorithm>

namespace mux76::harmonic {

std::array<PitchClass, 12> ModulationEngine::circleOfFifthsOrder() noexcept {
    return {0, 7, 2, 9, 4, 11, 6, 1, 8, 3, 10, 5};
}

NeoRiemannianSet ModulationEngine::neoRiemannian(const Chord& chord) {
    const PitchClass r = chord.root;
    const bool isMinor = (chord.quality == ChordQuality::Minor ||
                          chord.quality == ChordQuality::Minor7 ||
                          chord.quality == ChordQuality::Minor9 ||
                          chord.quality == ChordQuality::Minor6 ||
                          chord.quality == ChordQuality::Diminished ||
                          chord.quality == ChordQuality::HalfDiminished7);

    NeoRiemannianSet res;
    if (!isMinor) {
        // Major triad transformations (standard Neo-Riemannian group)
        res.parallel      = ChordTheory::makeChord(r, ChordQuality::Minor);                          // P: C -> Cm
        res.leadingTone   = ChordTheory::makeChord(normalizePitchClass(r + 4), ChordQuality::Minor); // L: C -> Em
        res.relative      = ChordTheory::makeChord(normalizePitchClass(r + 9), ChordQuality::Minor); // R: C -> Am
        res.slide         = ChordTheory::makeChord(normalizePitchClass(r + 1), ChordQuality::Minor); // S: C -> C#m
        res.hexatonicPole = ChordTheory::makeChord(normalizePitchClass(r + 8), ChordQuality::Minor); // H: C -> Abm
    } else {
        // Minor triad transformations (exact involutions of P, L, R, S, H)
        res.parallel      = ChordTheory::makeChord(r, ChordQuality::Major);                          // P: Cm -> C
        res.leadingTone   = ChordTheory::makeChord(normalizePitchClass(r + 8), ChordQuality::Major); // L: Em -> C
        res.relative      = ChordTheory::makeChord(normalizePitchClass(r + 3), ChordQuality::Major); // R: Am -> C
        res.slide         = ChordTheory::makeChord(normalizePitchClass(r + 11), ChordQuality::Major);// S: C#m -> C
        res.hexatonicPole = ChordTheory::makeChord(normalizePitchClass(r + 4), ChordQuality::Major); // H: Abm -> C
    }
    return res;
}

MediantSet ModulationEngine::chromaticMediants(const Chord& chord) {
    const PitchClass r = chord.root;
    return MediantSet{
        ChordTheory::makeChord(normalizePitchClass(r - 4), ChordQuality::Minor),
        ChordTheory::makeChord(normalizePitchClass(r - 4), ChordQuality::Major),
        ChordTheory::makeChord(normalizePitchClass(r - 3), ChordQuality::Minor),
        ChordTheory::makeChord(normalizePitchClass(r - 3), ChordQuality::Major),
        ChordTheory::makeChord(normalizePitchClass(r + 3), ChordQuality::Minor),
        ChordTheory::makeChord(normalizePitchClass(r + 3), ChordQuality::Major),
        ChordTheory::makeChord(normalizePitchClass(r + 4), ChordQuality::Minor),
        ChordTheory::makeChord(normalizePitchClass(r + 4), ChordQuality::Major)
    };
}

std::vector<Chord> ModulationEngine::modulationPivotChords(const Scale& sourceScale, const Scale& targetScale) {
    auto srcChords = sourceScale.diatonicChords(ChordColorPreset::Triads);
    auto dstChords = targetScale.diatonicChords(ChordColorPreset::Triads);
    uint16_t dstMask = targetScale.pitchClassMask();

    std::vector<Chord> pivots;
    for (const auto& sc : srcChords) {
        // Exact triad match or all notes contained in target scale
        bool found = false;
        for (const auto& dc : dstChords) {
            if (sc.root == dc.root && sc.quality == dc.quality) {
                found = true;
                break;
            }
        }
        if (found || ((sc.pitchClassMask() & dstMask) == sc.pitchClassMask())) {
            pivots.push_back(sc);
        }
    }
    return pivots;
}

std::vector<Chord> ModulationEngine::secondaryDominantPath(const Chord& targetChord) {
    const PitchClass target = targetChord.root;
    const PitchClass ii = normalizePitchClass(target + 2);
    const PitchClass v  = normalizePitchClass(target + 7);
    const PitchClass tritoneSub = normalizePitchClass(target + 1);

    return {
        ChordTheory::makeChord(ii, ChordQuality::Minor7),
        ChordTheory::makeChord(v, ChordQuality::Dominant7),
        ChordTheory::makeChord(tritoneSub, ChordQuality::Dominant7),
        targetChord
    };
}

std::vector<ChordSuggestion> ModulationEngine::suggestNextChords(const Scale& scale,
                                                                 const Chord& currentChord,
                                                                 ChordColorPreset color) {
    std::vector<ChordSuggestion> out;
    auto pushUnique = [&](const Chord& c, SuggestionCategory cat, const std::string& reason) {
        if (c.root == currentChord.root && c.quality == currentChord.quality) return;
        for (const auto& existing : out) {
            if (existing.chord.root == c.root && existing.chord.quality == c.quality) return;
        }
        out.push_back({c, cat, reason});
    };

    // 1. Diatonic suggestions prioritized by common harmonic motion (V, IV, vi, ii, iii, I)
    auto diatonic = scale.diatonicChords(color);
    const std::array<size_t, 7> order = {4, 3, 5, 1, 2, 0, 6};
    for (size_t idx : order) {
        if (idx < diatonic.size()) {
            pushUnique(diatonic[idx], SuggestionCategory::Diatonic,
                       "Diatonic " + scale.romanNumeral(idx, diatonic[idx]));
        }
    }

    // 2. Borrowed suggestions (parallel minor/major modal interchange)
    Scale parallelScale = (scale.definitionId == "major")
        ? ScaleCatalog::makeScale(scale.root, "minor")
        : ScaleCatalog::makeScale(scale.root, "major");
    auto parallelChords = parallelScale.diatonicChords(ChordColorPreset::Sevenths);
    for (size_t idx : {3u, 5u, 6u, 1u, 2u}) {
        if (idx < parallelChords.size()) {
            pushUnique(parallelChords[idx], SuggestionCategory::Borrowed,
                       "Modal Interchange (" + parallelScale.name + ")");
        }
    }

    // 3. Adventurous suggestions (Secondary Dominants, Tritone Sub, Neo-Riemannian, Chromatic Mediants)
    auto secDom = secondaryDominantPath(currentChord);
    if (secDom.size() >= 3) {
        pushUnique(secDom[1], SuggestionCategory::Adventurous, "Secondary Dominant V7");
        pushUnique(secDom[2], SuggestionCategory::Adventurous, "Tritone Substitution bII7");
    }
    auto nr = neoRiemannian(currentChord);
    pushUnique(nr.parallel, SuggestionCategory::Adventurous, "Neo-Riemannian Parallel (P)");
    pushUnique(nr.leadingTone, SuggestionCategory::Adventurous, "Neo-Riemannian Leading-Tone (L)");
    pushUnique(nr.hexatonicPole, SuggestionCategory::Adventurous, "Neo-Riemannian Hexatonic Pole (H)");

    auto med = chromaticMediants(currentChord);
    pushUnique(med.upperMajorThirdMaj, SuggestionCategory::Adventurous, "Chromatic Mediant (+M3)");
    pushUnique(med.lowerMajorThirdMaj, SuggestionCategory::Adventurous, "Chromatic Mediant (-M3)");

    return out;
}

} // namespace mux76::harmonic
