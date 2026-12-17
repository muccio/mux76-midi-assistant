#include "harmonic/ChordTheory.hpp"
#include <algorithm>
#include <set>

namespace mux76::harmonic {

uint16_t Chord::pitchClassMask() const noexcept {
    uint16_t mask = 0;
    for (int8_t iv : intervals) {
        mask |= pitchClassBit(normalizePitchClass(static_cast<int>(root) + iv));
    }
    mask |= pitchClassBit(bass);
    return mask;
}

std::string Chord::symbol(bool preferFlats) const {
    if (!customLabel.empty()) return customLabel;
    std::string out = pitchClassName(root, preferFlats) + ChordTheory::qualitySuffix(quality);
    if (normalizePitchClass(bass) != normalizePitchClass(root)) {
        out += "/" + pitchClassName(bass, preferFlats);
    }
    return out;
}

std::vector<uint8_t> Chord::rawMidiNotes(int baseOctave) const {
    std::vector<uint8_t> notes;
    notes.reserve(intervals.size() + 1);
    const int rootMidi = (baseOctave + 1 + octaveOffset) * 12 + static_cast<int>(root);
    for (int8_t iv : intervals) {
        notes.push_back(clampMidiNote(rootMidi + iv));
    }
    if (normalizePitchClass(bass) != normalizePitchClass(root)) {
        int bassMidi = (baseOctave + octaveOffset) * 12 + static_cast<int>(bass);
        while (bassMidi >= rootMidi) bassMidi -= 12;
        notes.insert(notes.begin(), clampMidiNote(bassMidi));
    }
    std::sort(notes.begin(), notes.end());
    notes.erase(std::unique(notes.begin(), notes.end()), notes.end());
    return notes;
}

std::vector<int8_t> ChordTheory::intervalsForQuality(ChordQuality q) {
    switch (q) {
        case ChordQuality::Major:           return {0, 4, 7};
        case ChordQuality::Minor:           return {0, 3, 7};
        case ChordQuality::Diminished:      return {0, 3, 6};
        case ChordQuality::Augmented:       return {0, 4, 8};
        case ChordQuality::Sus2:            return {0, 2, 7};
        case ChordQuality::Sus4:            return {0, 5, 7};
        case ChordQuality::Power5:          return {0, 7, 12};
        case ChordQuality::Major7:          return {0, 4, 7, 11};
        case ChordQuality::Minor7:          return {0, 3, 7, 10};
        case ChordQuality::Dominant7:       return {0, 4, 7, 10};
        case ChordQuality::HalfDiminished7: return {0, 3, 6, 10};
        case ChordQuality::Diminished7:     return {0, 3, 6, 9};
        case ChordQuality::MinorMajor7:     return {0, 3, 7, 11};
        case ChordQuality::Augmented7:      return {0, 4, 8, 10};
        case ChordQuality::Major6:          return {0, 4, 7, 9};
        case ChordQuality::Minor6:          return {0, 3, 7, 9};
        case ChordQuality::Add9:            return {0, 4, 7, 14};
        case ChordQuality::MinorAdd9:       return {0, 3, 7, 14};
        case ChordQuality::Major9:          return {0, 4, 7, 11, 14};
        case ChordQuality::Minor9:          return {0, 3, 7, 10, 14};
        case ChordQuality::Dominant9:       return {0, 4, 7, 10, 14};
        case ChordQuality::Major11:         return {0, 4, 7, 11, 14, 17};
        case ChordQuality::Minor11:         return {0, 3, 7, 10, 14, 17};
        case ChordQuality::Dominant11:      return {0, 4, 7, 10, 14, 17};
        case ChordQuality::Major13:         return {0, 4, 7, 11, 14, 21};
        case ChordQuality::Dominant13:      return {0, 4, 7, 10, 14, 21};
        case ChordQuality::Dom7Sharp9:      return {0, 4, 7, 10, 15};
        case ChordQuality::Dom7Flat9:       return {0, 4, 7, 10, 13};
        case ChordQuality::Custom:          return {0, 4, 7};
    }
    return {0, 4, 7};
}

std::string ChordTheory::qualitySuffix(ChordQuality q) {
    switch (q) {
        case ChordQuality::Major:           return "";
        case ChordQuality::Minor:           return "m";
        case ChordQuality::Diminished:      return "dim";
        case ChordQuality::Augmented:       return "aug";
        case ChordQuality::Sus2:            return "sus2";
        case ChordQuality::Sus4:            return "sus4";
        case ChordQuality::Power5:          return "5";
        case ChordQuality::Major7:          return "maj7";
        case ChordQuality::Minor7:          return "m7";
        case ChordQuality::Dominant7:       return "7";
        case ChordQuality::HalfDiminished7: return "m7b5";
        case ChordQuality::Diminished7:     return "dim7";
        case ChordQuality::MinorMajor7:     return "mMaj7";
        case ChordQuality::Augmented7:      return "aug7";
        case ChordQuality::Major6:          return "6";
        case ChordQuality::Minor6:          return "m6";
        case ChordQuality::Add9:            return "add9";
        case ChordQuality::MinorAdd9:       return "m(add9)";
        case ChordQuality::Major9:          return "maj9";
        case ChordQuality::Minor9:          return "m9";
        case ChordQuality::Dominant9:       return "9";
        case ChordQuality::Major11:         return "maj11";
        case ChordQuality::Minor11:         return "m11";
        case ChordQuality::Dominant11:      return "11";
        case ChordQuality::Major13:         return "maj13";
        case ChordQuality::Dominant13:      return "13";
        case ChordQuality::Dom7Sharp9:      return "7#9";
        case ChordQuality::Dom7Flat9:       return "7b9";
        case ChordQuality::Custom:          return "";
    }
    return "";
}

Chord ChordTheory::makeChord(PitchClass root, ChordQuality q, std::optional<PitchClass> bass) {
    Chord c;
    c.root = normalizePitchClass(root);
    c.bass = bass.has_value() ? normalizePitchClass(*bass) : c.root;
    c.quality = q;
    c.intervals = intervalsForQuality(q);
    return c;
}

static ChordQuality classifyIntervals(const std::vector<int8_t>& ivs) {
    auto has = [&](int v) {
        return std::find(ivs.begin(), ivs.end(), static_cast<int8_t>(v)) != ivs.end();
    };
    const bool m3 = has(3), M3 = has(4), d5 = has(6), P5 = has(7), a5 = has(8);
    const bool d7 = has(9), m7 = has(10), M7 = has(11), M9 = has(14);
    const bool s2 = has(2), s4 = has(5);

    if (M3 && P5) {
        if (M7 && M9) return ChordQuality::Major9;
        if (m7 && M9) return ChordQuality::Dominant9;
        if (M7) return ChordQuality::Major7;
        if (m7) return ChordQuality::Dominant7;
        if (M9) return ChordQuality::Add9;
        if (d7) return ChordQuality::Major6;
        return ChordQuality::Major;
    }
    if (m3 && P5) {
        if (m7 && M9) return ChordQuality::Minor9;
        if (M7) return ChordQuality::MinorMajor7;
        if (m7) return ChordQuality::Minor7;
        if (M9) return ChordQuality::MinorAdd9;
        if (d7) return ChordQuality::Minor6;
        return ChordQuality::Minor;
    }
    if (m3 && d5) {
        if (m7) return ChordQuality::HalfDiminished7;
        if (d7) return ChordQuality::Diminished7;
        return ChordQuality::Diminished;
    }
    if (M3 && a5) {
        if (m7) return ChordQuality::Augmented7;
        return ChordQuality::Augmented;
    }
    if (s4 && P5) return ChordQuality::Sus4;
    if (s2 && P5) return ChordQuality::Sus2;
    if (P5 && ivs.size() <= 3) return ChordQuality::Power5;
    return ChordQuality::Custom;
}

Chord ChordTheory::applyColorToDiatonicDegree(const std::vector<PitchClass>& scalePcs,
                                              size_t degreeIndex,
                                              ChordColorPreset color) {
    const size_t n = scalePcs.size();
    if (n < 3) return makeChord(0, ChordQuality::Major);

    const PitchClass root = scalePcs[degreeIndex % n];
    auto stepDist = [&](size_t stepOffset, bool forceUpperOctave = false) -> int8_t {
        PitchClass target = scalePcs[(degreeIndex + stepOffset) % n];
        int diff = (static_cast<int>(target) - static_cast<int>(root) + 12) % 12;
        if (forceUpperOctave || stepOffset >= n) diff += 12;
        return static_cast<int8_t>(diff);
    };

    // For 7-note scales build tertian stacks; for pentatonic/other scales fall back cleanly
    std::vector<int8_t> ivs;
    if (n >= 7) {
        const int8_t third = stepDist(2);
        const int8_t fifth = stepDist(4);
        const int8_t seventh = stepDist(6);
        const int8_t ninth = stepDist(1, true);
        const int8_t second = stepDist(1);
        const int8_t fourth = stepDist(3);
        const int8_t sixth = stepDist(5);

        switch (color) {
            case ChordColorPreset::Triads:
                ivs = {0, third, fifth};
                break;
            case ChordColorPreset::Sevenths:
                ivs = {0, third, fifth, seventh};
                break;
            case ChordColorPreset::Ninths:
                ivs = {0, third, fifth, seventh, ninth};
                break;
            case ChordColorPreset::SusAdd:
                if (fourth == 5 && fifth == 7) ivs = {0, fourth, fifth};
                else if (second == 2 && fifth == 7) ivs = {0, second, fifth};
                else ivs = {0, third, fifth, ninth};
                break;
            case ChordColorPreset::Sixths:
                if (sixth == 9 && fifth == 7) ivs = {0, third, fifth, sixth};
                else ivs = {0, third, fifth, seventh};
                break;
            case ChordColorPreset::OpenPower:
                ivs = {0, fifth, 12};
                break;
        }
    } else {
        // Pentatonic / hexatonic fallback: find best diatonic triad
        ivs = {0, stepDist(1), stepDist(2)};
        if (color == ChordColorPreset::OpenPower) ivs = {0, 7, 12};
    }

    Chord c;
    c.root = root;
    c.bass = root;
    c.intervals = ivs;
    c.quality = classifyIntervals(ivs);
    if (c.quality == ChordQuality::Custom) {
        c.customLabel = pitchClassName(root) + " (scale)";
    }
    return c;
}

std::vector<Chord> ChordTheory::generateVariations(const Chord& baseChord) {
    const PitchClass r = baseChord.root;
    std::vector<Chord> out;
    out.push_back(baseChord);

    const bool isMinorFamily = (baseChord.quality == ChordQuality::Minor ||
                                baseChord.quality == ChordQuality::Minor7 ||
                                baseChord.quality == ChordQuality::Minor9 ||
                                baseChord.quality == ChordQuality::Minor11 ||
                                baseChord.quality == ChordQuality::Minor6 ||
                                baseChord.quality == ChordQuality::MinorAdd9 ||
                                baseChord.quality == ChordQuality::HalfDiminished7 ||
                                baseChord.quality == ChordQuality::Diminished);

    std::vector<ChordQuality> candidates;
    if (isMinorFamily) {
        candidates = {
            ChordQuality::Minor, ChordQuality::Minor7, ChordQuality::Minor9,
            ChordQuality::Minor11, ChordQuality::MinorAdd9, ChordQuality::Minor6,
            ChordQuality::Sus2, ChordQuality::Sus4, ChordQuality::MinorMajor7,
            ChordQuality::HalfDiminished7, ChordQuality::Diminished7
        };
    } else {
        candidates = {
            ChordQuality::Major, ChordQuality::Major7, ChordQuality::Dominant7,
            ChordQuality::Add9, ChordQuality::Major9, ChordQuality::Dominant9,
            ChordQuality::Major6, ChordQuality::Sus2, ChordQuality::Sus4,
            ChordQuality::Major13, ChordQuality::Dominant13,
            ChordQuality::Dom7Sharp9, ChordQuality::Dom7Flat9, ChordQuality::Augmented
        };
    }

    for (auto q : candidates) {
        Chord c = makeChord(r, q);
        if (std::find(out.begin(), out.end(), c) == out.end()) {
            out.push_back(c);
        }
    }

    // Add first & second inversion slash variants
    if (baseChord.intervals.size() >= 3) {
        PitchClass thirdPc = normalizePitchClass(r + baseChord.intervals[1]);
        PitchClass fifthPc = normalizePitchClass(r + baseChord.intervals[2]);
        out.push_back(makeChord(r, baseChord.quality, thirdPc));
        out.push_back(makeChord(r, baseChord.quality, fifthPc));
    }

    return out;
}

std::optional<DetectedChordResult> ChordTheory::detectChord(const std::vector<uint8_t>& midiNotes) {
    if (midiNotes.size() < 2) return std::nullopt;

    std::vector<uint8_t> sorted = midiNotes;
    std::sort(sorted.begin(), sorted.end());
    sorted.erase(std::unique(sorted.begin(), sorted.end()), sorted.end());

    const PitchClass lowestBassPc = normalizePitchClass(sorted.front());

    uint16_t inputMask = 0;
    int distinctPcs = 0;
    for (uint8_t n : sorted) {
        uint16_t bit = pitchClassBit(normalizePitchClass(n));
        if ((inputMask & bit) == 0) {
            inputMask |= bit;
            ++distinctPcs;
        }
    }
    if (distinctPcs < 2) return std::nullopt;

    static constexpr std::array<ChordQuality, 22> kDetectQualities = {
        ChordQuality::Major, ChordQuality::Minor, ChordQuality::Diminished,
        ChordQuality::Augmented, ChordQuality::Sus2, ChordQuality::Sus4,
        ChordQuality::Power5, ChordQuality::Major7, ChordQuality::Minor7,
        ChordQuality::Dominant7, ChordQuality::HalfDiminished7, ChordQuality::Diminished7,
        ChordQuality::MinorMajor7, ChordQuality::Major6, ChordQuality::Minor6,
        ChordQuality::Add9, ChordQuality::MinorAdd9, ChordQuality::Major9,
        ChordQuality::Minor9, ChordQuality::Dominant9, ChordQuality::Dom7Sharp9,
        ChordQuality::Dom7Flat9
    };

    DetectedChordResult best;
    float bestScore = -1e9f;

    for (PitchClass root = 0; root < 12; ++root) {
        for (ChordQuality q : kDetectQualities) {
            auto ivs = intervalsForQuality(q);
            uint16_t tmplMask = 0;
            int tmplCount = 0;
            for (int8_t iv : ivs) {
                uint16_t bit = pitchClassBit(normalizePitchClass(root + iv));
                if ((tmplMask & bit) == 0) {
                    tmplMask |= bit;
                    ++tmplCount;
                }
            }

            // Count intersection, missing template notes, and extra input notes
            int matched = 0, missing = 0, extra = 0;
            for (int pc = 0; pc < 12; ++pc) {
                uint16_t b = static_cast<uint16_t>(1u << pc);
                bool inI = (inputMask & b) != 0;
                bool inT = (tmplMask & b) != 0;
                if (inI && inT) ++matched;
                else if (inT && !inI) ++missing;
                else if (inI && !inT) ++extra;
            }

            if (matched < 2) continue;

            // Root note must be present in input
            if ((inputMask & pitchClassBit(root)) == 0) continue;

            float score = static_cast<float>(matched) * 2.5f
                        - static_cast<float>(missing) * 2.2f
                        - static_cast<float>(extra) * 2.6f;

            // Strong preference when lowest played note is the chord root
            if (root == lowestBassPc) score += 1.4f;

            // Slight preference for simpler exact matches over exotic extensions
            if (missing == 0 && extra == 0) {
                score += 1.5f;
                if (q == ChordQuality::Major || q == ChordQuality::Minor ||
                    q == ChordQuality::Major7 || q == ChordQuality::Minor7 ||
                    q == ChordQuality::Dominant7) {
                    score += 0.35f;
                }
            }

            if (score > bestScore) {
                bestScore = score;
                best.chord = makeChord(root, q, lowestBassPc);
                best.matchedNotes = matched;
                best.extraNotes = extra;
                float denom = static_cast<float>(std::max(distinctPcs, tmplCount));
                best.confidence = std::clamp(
                    (static_cast<float>(matched) - 0.5f * static_cast<float>(extra + missing)) / denom,
                    0.0f, 1.0f);
            }
        }
    }

    if (bestScore < 1.5f) return std::nullopt;
    return best;
}

} // namespace mux76::harmonic
