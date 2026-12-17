#include "harmonic/PerformanceEngine.hpp"
#include <algorithm>
#include <cmath>

namespace mux76::harmonic {

std::optional<VoicingProfile> PerformanceEngine::matchKeyswitch(uint8_t midiNote,
                                                                const PerformanceConfig& cfg) noexcept {
    if (!cfg.keyswitchesEnabled) return std::nullopt;
    // Keyswitches on C1..G1 (MIDI 24..31), unless overridden by bind start
    if (midiNote >= 24 && midiNote < 24 + static_cast<uint8_t>(VoicingProfile::Count)) {
        if (cfg.bindTarget != BindTarget::Off && midiNote >= cfg.bindStartMidiNote) {
            return std::nullopt; // Bind keys take priority when overlapping
        }
        return static_cast<VoicingProfile>(midiNote - 24);
    }
    return std::nullopt;
}

std::vector<uint8_t> PerformanceEngine::getBindTriggerNotes(size_t slotCount,
                                                            const PerformanceConfig& cfg,
                                                            const Scale& activeScale) {
    std::vector<uint8_t> keys;
    if (cfg.bindTarget == BindTarget::Off || slotCount == 0) return keys;
    keys.reserve(slotCount);

    int note = static_cast<int>(cfg.bindStartMidiNote);
    while (keys.size() < slotCount && note <= 127) {
        PitchClass pc = normalizePitchClass(note);
        bool include = false;
        switch (cfg.bindLayout) {
            case BindKeyLayout::WhiteKeys: include = isWhiteKey(pc); break;
            case BindKeyLayout::AllKeys:   include = true; break;
            case BindKeyLayout::ScaleKeys: include = activeScale.containsPitchClass(pc); break;
        }
        if (include) keys.push_back(static_cast<uint8_t>(note));
        ++note;
    }
    return keys;
}

std::optional<size_t> PerformanceEngine::mapNoteToBoundSlot(uint8_t midiNote,
                                                            size_t slotCount,
                                                            const PerformanceConfig& cfg,
                                                            const Scale& activeScale) noexcept {
    if (cfg.bindTarget == BindTarget::Off || slotCount == 0 || midiNote < cfg.bindStartMidiNote) {
        return std::nullopt;
    }

    size_t idx = 0;
    for (int n = static_cast<int>(cfg.bindStartMidiNote); n <= static_cast<int>(midiNote) && idx < slotCount; ++n) {
        PitchClass pc = normalizePitchClass(n);
        bool include = false;
        switch (cfg.bindLayout) {
            case BindKeyLayout::WhiteKeys: include = isWhiteKey(pc); break;
            case BindKeyLayout::AllKeys:   include = true; break;
            case BindKeyLayout::ScaleKeys: include = activeScale.containsPitchClass(pc); break;
        }
        if (include) {
            if (n == static_cast<int>(midiNote)) return idx;
            ++idx;
        }
    }
    return std::nullopt;
}

static uint8_t snapToNearestMask(uint8_t note, uint16_t pcMask) noexcept {
    if (pcMask == 0) return note;
    if (pcMask & pitchClassBit(normalizePitchClass(note))) return note;
    for (int d = 1; d <= 6; ++d) {
        if (note + d <= 127 && (pcMask & pitchClassBit(normalizePitchClass(note + d)))) {
            return static_cast<uint8_t>(note + d);
        }
        if (note >= d && (pcMask & pitchClassBit(normalizePitchClass(note - d)))) {
            return static_cast<uint8_t>(note - d);
        }
    }
    return note;
}

static std::optional<int> whiteKeyDegree(PitchClass pc) noexcept {
    switch (pc % 12) {
        case 0:  return 0; // C
        case 2:  return 1; // D
        case 4:  return 2; // E
        case 5:  return 3; // F
        case 7:  return 4; // G
        case 9:  return 5; // A
        case 11: return 6; // B
        default: return std::nullopt;
    }
}

std::optional<uint8_t> PerformanceEngine::applyKeysLock(uint8_t incomingMidiNote,
                                                        const PerformanceConfig& cfg,
                                                        const Scale& activeScale,
                                                        const std::optional<Chord>& lastPlayedChord) noexcept {
    switch (cfg.keysLockMode) {
        case KeysLockMode::Off:
            return incomingMidiNote;

        case KeysLockMode::ScaleNotesMapped:
        case KeysLockMode::ScaleNotesOnly:
            return snapToNearestMask(incomingMidiNote, activeScale.pitchClassMask());

        case KeysLockMode::ScaleWhiteKeys: {
            auto deg = whiteKeyDegree(normalizePitchClass(incomingMidiNote));
            if (!deg.has_value()) return std::nullopt; // Black keys disabled
            if (activeScale.intervals.empty()) return incomingMidiNote;
            const int oct = static_cast<int>(incomingMidiNote) / 12;
            const size_t n = activeScale.intervals.size();
            const int mapped = oct * 12 + static_cast<int>(activeScale.root)
                             + static_cast<int>(activeScale.intervals[static_cast<size_t>(*deg) % n]);
            return clampMidiNote(mapped);
        }

        case KeysLockMode::ChordNotes: {
            if (!lastPlayedChord.has_value() || lastPlayedChord->intervals.empty()) {
                return snapToNearestMask(incomingMidiNote, activeScale.pitchClassMask());
            }
            auto deg = whiteKeyDegree(normalizePitchClass(incomingMidiNote));
            if (!deg.has_value()) return std::nullopt;
            const auto& ivs = lastPlayedChord->intervals;
            const int oct = static_cast<int>(incomingMidiNote) / 12;
            const int extraOct = (*deg) / static_cast<int>(ivs.size());
            const int iv = ivs[static_cast<size_t>(*deg) % ivs.size()];
            return clampMidiNote((oct + extraOct) * 12 + static_cast<int>(lastPlayedChord->root) + iv);
        }

        case KeysLockMode::ChordExtensions: {
            if (!lastPlayedChord.has_value()) {
                return snapToNearestMask(incomingMidiNote, activeScale.pitchClassMask());
            }
            auto deg = whiteKeyDegree(normalizePitchClass(incomingMidiNote));
            if (!deg.has_value()) return std::nullopt;
            // Extend chord with 9th/11th/13th tones relative to root
            static constexpr std::array<int, 7> kExtOffsets = {0, 4, 7, 11, 14, 17, 21};
            const bool isMin = (lastPlayedChord->quality == ChordQuality::Minor ||
                                lastPlayedChord->quality == ChordQuality::Minor7 ||
                                lastPlayedChord->quality == ChordQuality::Minor9);
            int offset = kExtOffsets[static_cast<size_t>(*deg) % 7];
            if (isMin && offset == 4) offset = 3;
            if (isMin && offset == 11) offset = 10;
            const int oct = static_cast<int>(incomingMidiNote) / 12;
            return clampMidiNote(oct * 12 + static_cast<int>(lastPlayedChord->root) + offset);
        }

        case KeysLockMode::ChordScales: {
            auto deg = whiteKeyDegree(normalizePitchClass(incomingMidiNote));
            if (!deg.has_value()) return std::nullopt;
            Scale dynamicScale = activeScale;
            if (lastPlayedChord.has_value()) {
                const bool isMin = (lastPlayedChord->quality == ChordQuality::Minor ||
                                    lastPlayedChord->quality == ChordQuality::Minor7 ||
                                    lastPlayedChord->quality == ChordQuality::Minor9);
                dynamicScale = ScaleCatalog::makeScale(lastPlayedChord->root, isMin ? "minor" : "major");
            }
            const int oct = static_cast<int>(incomingMidiNote) / 12;
            const int iv = dynamicScale.intervals[static_cast<size_t>(*deg) % dynamicScale.intervals.size()];
            return clampMidiNote(oct * 12 + static_cast<int>(dynamicScale.root) + iv);
        }
    }
    return incomingMidiNote;
}

static float deterministicNoise(uint32_t& state) noexcept {
    // xorshift32 -> [-1.0, +1.0]
    state ^= state << 13;
    state ^= state >> 17;
    state ^= state << 5;
    return (static_cast<float>(state & 0xFFFFu) / 32767.5f) - 1.0f;
}

std::vector<ScheduledMotionNote> PerformanceEngine::generateMotionNotes(const std::vector<uint8_t>& voicedNotes,
                                                                        double chordDurationBeats,
                                                                        MotionMode mode,
                                                                        MotionRate rate,
                                                                        float humanizeAmount,
                                                                        uint32_t seed) {
    std::vector<ScheduledMotionNote> events;
    if (voicedNotes.empty() || chordDurationBeats <= 0.0) return events;

    auto notes = voicedNotes;
    std::sort(notes.begin(), notes.end());
    const double stepBeats = motionRateToBeats(rate);
    uint32_t rng = seed ? seed : 1337u;
    const float hum = std::clamp(humanizeAmount, 0.0f, 1.0f);

    auto addEvent = [&](uint8_t n, double off, double dur, float baseVel) {
        double jitterBeats = hum * 0.035 * static_cast<double>(deterministicNoise(rng));
        double finalOff = std::clamp(off + jitterBeats, 0.0, std::max(0.0, chordDurationBeats - 0.02));
        double finalDur = std::min(dur, std::max(0.02, chordDurationBeats - finalOff));
        float vel = std::clamp(baseVel + hum * 0.18f * deterministicNoise(rng), 0.2f, 1.0f);
        events.push_back({n, vel, finalOff, finalDur});
    };

    switch (mode) {
        case MotionMode::Off: {
            for (uint8_t n : notes) {
                addEvent(n, 0.0, chordDurationBeats * 0.96, 0.85f);
            }
            break;
        }

        case MotionMode::StrumUp:
        case MotionMode::StrumDown: {
            const double strumSpacing = std::min(0.06, stepBeats * 0.2);
            const size_t count = notes.size();
            for (size_t i = 0; i < count; ++i) {
                size_t idx = (mode == MotionMode::StrumUp) ? i : (count - 1 - i);
                double off = static_cast<double>(i) * strumSpacing;
                addEvent(notes[idx], off, chordDurationBeats - off - 0.02, 0.82f + 0.03f * static_cast<float>(i));
            }
            break;
        }

        case MotionMode::ArpUp:
        case MotionMode::ArpDown:
        case MotionMode::ArpUpDown: {
            std::vector<uint8_t> pattern = notes;
            if (mode == MotionMode::ArpDown) {
                std::reverse(pattern.begin(), pattern.end());
            } else if (mode == MotionMode::ArpUpDown && notes.size() >= 3) {
                for (size_t i = notes.size() - 2; i > 0; --i) {
                    pattern.push_back(notes[i]);
                }
            }
            size_t stepIdx = 0;
            for (double t = 0.0; t + 1e-6 < chordDurationBeats; t += stepBeats, ++stepIdx) {
                uint8_t n = pattern[stepIdx % pattern.size()];
                float accent = (stepIdx % 4 == 0) ? 0.92f : 0.76f;
                addEvent(n, t, stepBeats * 0.88, accent);
            }
            break;
        }

        case MotionMode::Pulse8th: {
            size_t stepIdx = 0;
            for (double t = 0.0; t + 1e-6 < chordDurationBeats; t += stepBeats, ++stepIdx) {
                float accent = (stepIdx % 2 == 0) ? 0.88f : 0.65f;
                for (uint8_t n : notes) {
                    addEvent(n, t, stepBeats * 0.72, accent);
                }
            }
            break;
        }

        case MotionMode::BassAndChord: {
            size_t stepIdx = 0;
            for (double t = 0.0; t + 1e-6 < chordDurationBeats; t += stepBeats, ++stepIdx) {
                if (stepIdx % 2 == 0) {
                    addEvent(notes.front(), t, stepBeats * 0.9, 0.92f);
                } else {
                    for (size_t i = (notes.size() > 1 ? 1 : 0); i < notes.size(); ++i) {
                        addEvent(notes[i], t, stepBeats * 0.8, 0.78f);
                    }
                }
            }
            break;
        }
    }

    std::sort(events.begin(), events.end(), [](const ScheduledMotionNote& a, const ScheduledMotionNote& b) {
        return a.offsetBeats < b.offsetBeats;
    });
    return events;
}

} // namespace mux76::harmonic
