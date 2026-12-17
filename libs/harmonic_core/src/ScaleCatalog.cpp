#include "harmonic/ScaleCatalog.hpp"
#include <algorithm>

namespace mux76::harmonic {

uint16_t Scale::pitchClassMask() const noexcept {
    uint16_t mask = 0;
    for (uint8_t iv : intervals) {
        mask |= pitchClassBit(normalizePitchClass(static_cast<int>(root) + iv));
    }
    return mask;
}

std::vector<PitchClass> Scale::pitchClasses() const {
    std::vector<PitchClass> out;
    out.reserve(intervals.size());
    for (uint8_t iv : intervals) {
        out.push_back(normalizePitchClass(static_cast<int>(root) + iv));
    }
    return out;
}

bool Scale::containsPitchClass(PitchClass pc) const noexcept {
    return (pitchClassMask() & pitchClassBit(pc)) != 0;
}

std::string Scale::displayName(bool preferFlats) const {
    return pitchClassName(root, preferFlats) + " " + name;
}

std::vector<Chord> Scale::diatonicChords(ChordColorPreset color) const {
    auto pcs = pitchClasses();
    std::vector<Chord> chords;
    chords.reserve(pcs.size());
    for (size_t i = 0; i < pcs.size(); ++i) {
        chords.push_back(ChordTheory::applyColorToDiatonicDegree(pcs, i, color));
    }
    return chords;
}

std::string Scale::romanNumeral(size_t degreeIndex, const Chord& chord) const {
    static constexpr std::array<const char*, 7> kUpper = {"I", "II", "III", "IV", "V", "VI", "VII"};
    static constexpr std::array<const char*, 7> kLower = {"i", "ii", "iii", "iv", "v", "vi", "vii"};
    const size_t idx = degreeIndex % 7;

    switch (chord.quality) {
        case ChordQuality::Minor:
        case ChordQuality::Minor7:
        case ChordQuality::Minor9:
        case ChordQuality::Minor11:
        case ChordQuality::Minor6:
        case ChordQuality::MinorAdd9:
        case ChordQuality::MinorMajor7:
            return kLower[idx];
        case ChordQuality::Diminished:
        case ChordQuality::Diminished7:
            return std::string(kLower[idx]) + "o";
        case ChordQuality::HalfDiminished7:
            return std::string(kLower[idx]) + "ø";
        case ChordQuality::Augmented:
        case ChordQuality::Augmented7:
            return std::string(kUpper[idx]) + "+";
        default:
            return kUpper[idx];
    }
}

const std::vector<ScaleDefinition>& ScaleCatalog::definitions() {
    static const std::vector<ScaleDefinition> kDefs = {
        {"major",            "Major (Ionian)",     "Bright / Stable",      {0, 2, 4, 5, 7, 9, 11}},
        {"minor",            "Natural Minor",      "Melancholic / Deep",   {0, 2, 3, 5, 7, 8, 10}},
        {"dorian",           "Dorian",             "Jazzy / Cool",         {0, 2, 3, 5, 7, 9, 10}},
        {"phrygian",         "Phrygian",           "Dark / Spanish",       {0, 1, 3, 5, 7, 8, 10}},
        {"lydian",           "Lydian",             "Dreamy / Cinematic",   {0, 2, 4, 6, 7, 9, 11}},
        {"mixolydian",       "Mixolydian",         "Groovy / Bluesy",      {0, 2, 4, 5, 7, 9, 10}},
        {"locrian",          "Locrian",            "Tense / Unstable",     {0, 1, 3, 5, 6, 8, 10}},
        {"harmonic_minor",   "Harmonic Minor",     "Dramatic / Classical", {0, 2, 3, 5, 7, 8, 11}},
        {"melodic_minor",    "Melodic Minor",      "Sophisticated / Jazz", {0, 2, 3, 5, 7, 9, 11}},
        {"phrygian_dom",     "Phrygian Dominant",  "Exotic / Middle East", {0, 1, 4, 5, 7, 8, 10}},
        {"double_harmonic",  "Double Harmonic",    "Byzantine / Epic",     {0, 1, 4, 5, 7, 8, 11}},
        {"pentatonic_major", "Major Pentatonic",   "Open / Uplifting",     {0, 2, 4, 7, 9}},
        {"pentatonic_minor", "Minor Pentatonic",   "Soulful / Rock",       {0, 3, 5, 7, 10}},
        {"blues",            "Blues",              "Expressive / Gritty",  {0, 3, 5, 6, 7, 10}},
        {"whole_tone",       "Whole Tone",         "Floating / Surreal",   {0, 2, 4, 6, 8, 10}},
        {"diminished_hw",    "Diminished (H-W)",   "Suspense / Symmetrical",{0, 1, 3, 4, 6, 7, 9, 10}}
    };
    return kDefs;
}

Scale ScaleCatalog::makeScale(PitchClass root, const std::string& definitionId) {
    const auto& defs = definitions();
    for (const auto& d : defs) {
        if (d.id == definitionId) {
            return Scale{normalizePitchClass(root), d.id, d.name, d.mood, d.intervals};
        }
    }
    const auto& fallback = defs.front();
    return Scale{normalizePitchClass(root), fallback.id, fallback.name, fallback.mood, fallback.intervals};
}

std::vector<Scale> ScaleCatalog::allScales() {
    const auto& defs = definitions();
    std::vector<Scale> out;
    out.reserve(defs.size() * 12);
    for (PitchClass r = 0; r < 12; ++r) {
        for (const auto& d : defs) {
            out.push_back(Scale{r, d.id, d.name, d.mood, d.intervals});
        }
    }
    return out;
}

std::vector<ScaleMatchResult> ScaleCatalog::rankScales(const std::vector<PitchClass>& inputNotes,
                                                       const std::vector<Chord>& inputChords,
                                                       std::optional<PitchClass> requiredRoot) {
    uint16_t uniqueInputMask = 0;
    int totalNotes = 0;
    for (PitchClass pc : inputNotes) {
        uint16_t b = pitchClassBit(normalizePitchClass(pc));
        if ((uniqueInputMask & b) == 0) {
            uniqueInputMask |= b;
            ++totalNotes;
        }
    }
    for (const auto& ch : inputChords) {
        uint16_t cm = ch.pitchClassMask();
        for (int pc = 0; pc < 12; ++pc) {
            uint16_t b = static_cast<uint16_t>(1u << pc);
            if ((cm & b) && !(uniqueInputMask & b)) {
                uniqueInputMask |= b;
                ++totalNotes;
            }
        }
    }

    std::vector<ScaleMatchResult> results;
    const auto& defs = definitions();

    for (PitchClass r = 0; r < 12; ++r) {
        if (requiredRoot.has_value() && normalizePitchClass(*requiredRoot) != r) continue;
        for (const auto& d : defs) {
            Scale s{r, d.id, d.name, d.mood, d.intervals};
            uint16_t smask = s.pitchClassMask();

            int noteMatches = 0;
            for (int pc = 0; pc < 12; ++pc) {
                uint16_t b = static_cast<uint16_t>(1u << pc);
                if ((uniqueInputMask & b) && (smask & b)) ++noteMatches;
            }

            int chordMatches = 0;
            for (const auto& ch : inputChords) {
                uint16_t cm = ch.pitchClassMask();
                if ((cm & smask) == cm) ++chordMatches;
            }

            float score = 0.0f;
            if (totalNotes > 0) {
                score += (static_cast<float>(noteMatches) / static_cast<float>(totalNotes)) * 100.0f;
            }
            if (!inputChords.empty()) {
                score += (static_cast<float>(chordMatches) / static_cast<float>(inputChords.size())) * 45.0f;
                // Bonus if first chord root matches scale tonic
                if (inputChords.front().root == r) score += 8.0f;
            }
            // Slight preference for 7-note common scales on ties
            if (d.id == "major" || d.id == "minor") score += 3.0f;
            else if (d.intervals.size() == 7) score += 1.5f;

            results.push_back(ScaleMatchResult{s, noteMatches, totalNotes, chordMatches, score});
        }
    }

    std::stable_sort(results.begin(), results.end(), [](const ScaleMatchResult& a, const ScaleMatchResult& b) {
        return a.score > b.score;
    });
    return results;
}

Chord ScaleCatalog::transposeChordToScale(const Chord& chord, const Scale& sourceScale, const Scale& targetScale) {
    int delta = static_cast<int>(targetScale.root) - static_cast<int>(sourceScale.root);
    Chord out = chord;
    out.root = normalizePitchClass(static_cast<int>(chord.root) + delta);
    out.bass = normalizePitchClass(static_cast<int>(chord.bass) + delta);
    out.customLabel.clear();
    return out;
}

} // namespace mux76::harmonic
