#pragma once

#include "ChordTheory.hpp"
#include "PerformanceEngine.hpp"
#include "ScaleCatalog.hpp"
#include <cstdint>
#include <string>
#include <vector>

namespace mux76::harmonic {

struct ProgressionSlot {
    Chord chord;
    double durationBeats = 4.0; // default 1 bar in 4/4
    int8_t inversion = 0;       // -2 .. +2
    std::optional<VoicingProfile> voicingOverride;
};

struct ProgressionState {
    Scale activeScale = ScaleCatalog::makeScale(0, "major");
    ChordColorPreset activeColor = ChordColorPreset::Sevenths;
    int scaleOctave = 4;
    std::vector<ProgressionSlot> slots;
    PerformanceConfig perfConfig;

    double totalBeats() const noexcept {
        double sum = 0.0;
        for (const auto& s : slots) sum += s.durationBeats;
        return sum;
    }

    static ProgressionState createDefault() {
        ProgressionState st;
        st.activeScale = ScaleCatalog::makeScale(0, "major"); // C Major
        st.activeColor = ChordColorPreset::Sevenths;
        auto diatonic = st.activeScale.diatonicChords(st.activeColor);
        // Classic I - vi - IV - V progression ready out of the box
        if (diatonic.size() >= 6) {
            st.slots.push_back({diatonic[0], 4.0, 0, std::nullopt}); // Cmaj7
            st.slots.push_back({diatonic[5], 4.0, 0, std::nullopt}); // Am7
            st.slots.push_back({diatonic[3], 4.0, 0, std::nullopt}); // Fmaj7
            st.slots.push_back({diatonic[4], 4.0, 0, std::nullopt}); // G7
        }
        return st;
    }
};

} // namespace mux76::harmonic
