#pragma once

#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace mux76 {

enum class PreviewSynthPreset : int {
    WarmEP = 0,
    FeltPad,
    CrystalPluck,
    MidiOnlyMuted
};

// Lightweight, zero-allocation polyphonic preview synth for instant chord auditioning inside VST3
class PreviewSynth {
public:
    static constexpr int kMaxVoices = 16;

    void prepare(double sampleRate) noexcept {
        sr_ = (sampleRate > 8000.0) ? sampleRate : 44100.0;
        reset();
    }

    void reset() noexcept {
        for (auto& v : voices_) v.active = false;
        lpL_ = lpR_ = 0.0f;
    }

    void setPreset(PreviewSynthPreset p) noexcept { preset_ = p; }
    void setGain(float linearGain) noexcept { masterGain_ = std::clamp(linearGain, 0.0f, 1.5f); }
    void setCutoffNormalized(float norm) noexcept { cutoffNorm_ = std::clamp(norm, 0.05f, 1.0f); }

    void noteOn(int midiNote, float velocity) noexcept {
        if (preset_ == PreviewSynthPreset::MidiOnlyMuted) return;

        // Reuse existing voice for same note, else free voice, else steal oldest
        Voice* target = nullptr;
        for (auto& v : voices_) {
            if (v.active && v.midiNote == midiNote) {
                target = &v;
                break;
            }
        }
        if (!target) {
            for (auto& v : voices_) {
                if (!v.active) {
                    target = &v;
                    break;
                }
            }
        }
        if (!target) {
            target = &voices_[0];
            for (auto& v : voices_) {
                if (v.age > target->age) target = &v;
            }
        }

        target->active = true;
        target->released = false;
        target->midiNote = midiNote;
        target->velocity = std::clamp(velocity, 0.05f, 1.0f);
        target->phase1 = 0.0;
        target->phase2 = 0.0;
        target->freq = 440.0 * std::pow(2.0, (static_cast<double>(midiNote) - 69.0) / 12.0);
        target->env = 0.0f;
        target->envStage = 0; // attack
        target->age = 0;
        // Subtle stereo spread based on pitch
        float pan = std::clamp((static_cast<float>(midiNote) - 60.0f) / 36.0f, -0.65f, 0.65f);
        target->gainL = std::cos((pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi);
        target->gainR = std::sin((pan + 1.0f) * 0.25f * juce::MathConstants<float>::pi);
    }

    void noteOff(int midiNote) noexcept {
        for (auto& v : voices_) {
            if (v.active && v.midiNote == midiNote && !v.released) {
                v.released = true;
                v.envStage = 3; // release
            }
        }
    }

    void allNotesOff() noexcept {
        for (auto& v : voices_) {
            if (v.active) {
                v.released = true;
                v.envStage = 3;
            }
        }
    }

    void renderSample(float& outL, float& outR) noexcept {
        if (preset_ == PreviewSynthPreset::MidiOnlyMuted) {
            outL = 0.0f;
            outR = 0.0f;
            return;
        }

        float attackSec = 0.008f, decaySec = 0.65f, sustain = 0.35f, releaseSec = 0.35f;
        switch (preset_) {
            case PreviewSynthPreset::WarmEP:
                attackSec = 0.006f; decaySec = 0.70f; sustain = 0.30f; releaseSec = 0.35f;
                break;
            case PreviewSynthPreset::FeltPad:
                attackSec = 0.14f;  decaySec = 0.50f; sustain = 0.78f; releaseSec = 0.75f;
                break;
            case PreviewSynthPreset::CrystalPluck:
                attackSec = 0.003f; decaySec = 0.28f; sustain = 0.08f; releaseSec = 0.22f;
                break;
            case PreviewSynthPreset::MidiOnlyMuted:
                break;
        }

        const float atkStep = 1.0f / std::max(1.0f, static_cast<float>(sr_) * attackSec);
        const float decCoef = std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr_) * decaySec));
        const float relCoef = std::exp(-1.0f / std::max(1.0f, static_cast<float>(sr_) * releaseSec));

        float sumL = 0.0f;
        float sumR = 0.0f;
        constexpr double twoPi = juce::MathConstants<double>::twoPi;

        for (auto& v : voices_) {
            if (!v.active) continue;
            ++v.age;

            // Envelope
            if (v.envStage == 0) {
                v.env += atkStep;
                if (v.env >= 1.0f) {
                    v.env = 1.0f;
                    v.envStage = 1;
                }
            } else if (v.envStage == 1) {
                v.env = sustain + (v.env - sustain) * decCoef;
            } else {
                v.env *= relCoef;
                if (v.env < 0.0005f) {
                    v.active = false;
                    continue;
                }
            }

            // Oscillator per preset
            const double inc = (v.freq / sr_) * twoPi;
            v.phase1 += inc;
            if (v.phase1 >= twoPi) v.phase1 -= twoPi;

            float osc = 0.0f;
            if (preset_ == PreviewSynthPreset::WarmEP) {
                v.phase2 += inc * 2.0;
                if (v.phase2 >= twoPi) v.phase2 -= twoPi;
                const float tine = 0.22f * v.env * static_cast<float>(std::sin(v.phase2 * 2.0));
                osc = 0.72f * static_cast<float>(std::sin(v.phase1 + tine))
                    + 0.20f * static_cast<float>(std::sin(v.phase2));
            } else if (preset_ == PreviewSynthPreset::FeltPad) {
                v.phase2 += (v.freq * 1.0035 / sr_) * twoPi;
                if (v.phase2 >= twoPi) v.phase2 -= twoPi;
                const float tri1 = static_cast<float>((2.0 / juce::MathConstants<double>::pi) * std::asin(std::sin(v.phase1)));
                const float sin2 = static_cast<float>(std::sin(v.phase2));
                osc = 0.5f * tri1 + 0.5f * sin2;
            } else {
                v.phase2 += inc * 3.0;
                if (v.phase2 >= twoPi) v.phase2 -= twoPi;
                osc = 0.65f * static_cast<float>(std::sin(v.phase1))
                    + 0.25f * v.env * static_cast<float>(std::sin(v.phase2))
                    + 0.12f * v.env * static_cast<float>(std::sin(v.phase1 * 4.0));
            }

            const float sample = osc * v.env * v.velocity * 0.22f;
            sumL += sample * v.gainL;
            sumR += sample * v.gainR;
        }

        // Gentle one-pole low-pass filter
        const float cutoffHz = 280.0f * std::pow(48.0f, cutoffNorm_);
        const float alpha = 1.0f - std::exp(-juce::MathConstants<float>::twoPi * cutoffHz / static_cast<float>(sr_));
        lpL_ += alpha * (sumL - lpL_);
        lpR_ += alpha * (sumR - lpR_);

        // Soft anti-clip saturation
        outL = std::tanh(lpL_ * masterGain_);
        outR = std::tanh(lpR_ * masterGain_);
    }

private:
    struct Voice {
        bool active = false;
        bool released = false;
        int midiNote = 60;
        float velocity = 0.8f;
        double freq = 261.63;
        double phase1 = 0.0;
        double phase2 = 0.0;
        float env = 0.0f;
        int envStage = 0;
        uint64_t age = 0;
        float gainL = 0.707f;
        float gainR = 0.707f;
    };

    double sr_ = 44100.0;
    PreviewSynthPreset preset_ = PreviewSynthPreset::WarmEP;
    float masterGain_ = 0.85f;
    float cutoffNorm_ = 0.78f;
    float lpL_ = 0.0f;
    float lpR_ = 0.0f;
    std::array<Voice, kMaxVoices> voices_;
};

} // namespace mux76
