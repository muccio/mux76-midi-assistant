#include "harmonic/VoiceLeading.hpp"
#include <algorithm>
#include <cmath>
#include <limits>

namespace mux76::harmonic {

std::vector<uint8_t> VoiceLeading::invertNotes(std::vector<uint8_t> notes, int steps) {
    if (notes.size() < 2 || steps == 0) return notes;
    std::sort(notes.begin(), notes.end());
    if (steps > 0) {
        for (int i = 0; i < steps; ++i) {
            uint8_t lowest = notes.front();
            notes.erase(notes.begin());
            notes.push_back(clampMidiNote(static_cast<int>(lowest) + 12));
            std::sort(notes.begin(), notes.end());
        }
    } else {
        for (int i = 0; i < -steps; ++i) {
            uint8_t highest = notes.back();
            notes.pop_back();
            notes.insert(notes.begin(), clampMidiNote(static_cast<int>(highest) - 12));
            std::sort(notes.begin(), notes.end());
        }
    }
    return notes;
}

static int averagePitch(const std::vector<uint8_t>& notes) {
    if (notes.empty()) return 60;
    int sum = 0;
    for (uint8_t n : notes) sum += n;
    return sum / static_cast<int>(notes.size());
}

static int voiceDistance(const std::vector<uint8_t>& a, const std::vector<uint8_t>& b) {
    if (a.empty() || b.empty()) return 0;
    int dist = 0;
    for (uint8_t na : a) {
        int best = 127;
        for (uint8_t nb : b) {
            best = std::min(best, std::abs(static_cast<int>(na) - static_cast<int>(nb)));
        }
        dist += best;
    }
    return dist;
}

std::vector<uint8_t> VoiceLeading::voiceChord(const Chord& chord,
                                              VoicingProfile profile,
                                              PitchClass tonalCenter,
                                              int baseOctave,
                                              const std::vector<uint8_t>& previousNotes) {
    auto notes = chord.rawMidiNotes(baseOctave);
    if (notes.empty() || profile == VoicingProfile::Off) {
        return notes;
    }

    switch (profile) {
        case VoicingProfile::Dynamic:
        case VoicingProfile::DynamicC2B3:
        case VoicingProfile::DynamicC3B4: {
            int lowBound = 48;  // C3
            int highBound = 72; // C5
            int anchorCenter = 60 + static_cast<int>(tonalCenter);

            if (profile == VoicingProfile::DynamicC2B3) {
                lowBound = 36;  // C2
                highBound = 59; // B3
                anchorCenter = 48;
            } else if (profile == VoicingProfile::DynamicC3B4) {
                lowBound = 48;  // C3
                highBound = 71; // B4
                anchorCenter = 60;
            }

            // Build upper voices within target range minimizing distance to previous chord or tonal center
            std::vector<uint8_t> upper;
            for (int8_t iv : chord.intervals) {
                PitchClass pc = normalizePitchClass(static_cast<int>(chord.root) + iv);
                int bestNote = anchorCenter;
                int bestCost = std::numeric_limits<int>::max();

                for (int oct = 1; oct <= 7; ++oct) {
                    int candidate = oct * 12 + static_cast<int>(pc);
                    if (candidate < lowBound || candidate > highBound) continue;
                    // Extensions (> 12 semitones) prefer slightly higher register
                    int target = anchorCenter + (iv >= 12 ? 7 : 0);
                    int cost = std::abs(candidate - target);
                    if (!previousNotes.empty()) {
                        int minPrev = 127;
                        for (uint8_t pn : previousNotes) {
                            minPrev = std::min(minPrev, std::abs(candidate - static_cast<int>(pn)));
                        }
                        cost = cost + minPrev * 2;
                    }
                    if (cost < bestCost) {
                        bestCost = cost;
                        bestNote = candidate;
                    }
                }
                upper.push_back(clampMidiNote(bestNote));
            }

            // For Dynamic profile, add bass note below upper register
            if (profile == VoicingProfile::Dynamic) {
                int bassNote = (baseOctave - 1) * 12 + static_cast<int>(chord.bass);
                while (bassNote >= lowBound - 3) bassNote -= 12;
                while (bassNote < 31) bassNote += 12;
                upper.push_back(clampMidiNote(bassNote));
            }

            std::sort(upper.begin(), upper.end());
            upper.erase(std::unique(upper.begin(), upper.end()), upper.end());
            return upper;
        }

        case VoicingProfile::Open: {
            // Spread chord: drop root down an octave, raise middle tone up an octave
            if (notes.size() >= 3) {
                notes[0] = clampMidiNote(static_cast<int>(notes[0]) - 12);
                notes[1] = clampMidiNote(static_cast<int>(notes[1]) + 12);
                std::sort(notes.begin(), notes.end());
            }
            return notes;
        }

        case VoicingProfile::Drop2: {
            // Lower the 2nd voice from the top by one octave
            if (notes.size() >= 3) {
                size_t idx = notes.size() - 2;
                notes[idx] = clampMidiNote(static_cast<int>(notes[idx]) - 12);
                std::sort(notes.begin(), notes.end());
            }
            return notes;
        }

        case VoicingProfile::Drop3: {
            // Lower the 3rd voice from the top by one octave
            if (notes.size() >= 4) {
                size_t idx = notes.size() - 3;
                notes[idx] = clampMidiNote(static_cast<int>(notes[idx]) - 12);
                std::sort(notes.begin(), notes.end());
            } else if (notes.size() == 3) {
                notes[0] = clampMidiNote(static_cast<int>(notes[0]) - 12);
                std::sort(notes.begin(), notes.end());
            }
            return notes;
        }

        case VoicingProfile::Guitar: {
            // Guitar-friendly E2..E5 spread: bass in E2..E3, 5th/root/3rd/7th stacked comfortably
            std::vector<uint8_t> g;
            int bass = 40 + ((static_cast<int>(chord.bass) - 4 + 12) % 12); // E2..Eb3
            g.push_back(clampMidiNote(bass));
            int cursor = bass + 7;
            for (size_t i = 1; i < chord.intervals.size() && g.size() < 6; ++i) {
                PitchClass pc = normalizePitchClass(static_cast<int>(chord.root) + chord.intervals[i]);
                int n = cursor;
                while (normalizePitchClass(n) != pc) ++n;
                if (n - g.back() < 3) n += 12;
                g.push_back(clampMidiNote(n));
                cursor = n + 3;
            }
            // Evaluate slight octave shift if previous chord was close
            if (!previousNotes.empty()) {
                int avgPrev = averagePitch(previousNotes);
                if (voiceDistance(g, previousNotes) > 24 && avgPrev > 64) {
                    for (auto& n : g) n = clampMidiNote(static_cast<int>(n) + 12);
                }
            }
            std::sort(g.begin(), g.end());
            g.erase(std::unique(g.begin(), g.end()), g.end());
            return g;
        }

        default:
            return notes;
    }
}

} // namespace mux76::harmonic
