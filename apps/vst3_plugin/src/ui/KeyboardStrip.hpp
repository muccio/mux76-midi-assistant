#pragma once

#include "MuxLookAndFeel.hpp"
#include "PluginProcessor.hpp"
#include "harmonic/PerformanceEngine.hpp"
#include <juce_gui_basics/juce_gui_basics.h>
#include <algorithm>
#include <functional>
#include <vector>

namespace mux76 {

// Native 5-octave vector piano (C1..C6, MIDI 24..84) with Scale, Active, Bind, and Keyswitch indicators
class KeyboardStrip : public juce::Component {
public:
    static constexpr int kStartNote = 24; // C1
    static constexpr int kEndNote   = 84; // C6 (inclusive)

    explicit KeyboardStrip(Mux76MidiAssistantProcessor& proc) : processor_(proc) {}

    void updateOverlay(const harmonic::ProgressionState& st) {
        activeScale_ = st.activeScale;
        perfConfig_ = st.perfConfig;
        size_t slotCount = (st.perfConfig.bindTarget == harmonic::BindTarget::MainProgression)
                               ? st.slots.size()
                               : st.activeScale.intervals.size();
        bindKeys_ = harmonic::PerformanceEngine::getBindTriggerNotes(slotCount, st.perfConfig, st.activeScale);
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto bounds = getLocalBounds().toFloat().reduced(2.0f);
        g.setColour(Palette::surface);
        g.fillRoundedRectangle(bounds, 6.0f);

        // Count white keys in [kStartNote, kEndNote]
        std::vector<int> whiteNotes;
        for (int n = kStartNote; n <= kEndNote; ++n) {
            if (harmonic::isWhiteKey(static_cast<harmonic::PitchClass>(n % 12))) {
                whiteNotes.push_back(n);
            }
        }
        const float whiteW = bounds.getWidth() / static_cast<float>(whiteNotes.size());
        const float whiteH = bounds.getHeight();
        const float blackW = whiteW * 0.62f;
        const float blackH = whiteH * 0.60f;

        keyRects_.clear();

        auto isBound = [&](int n) {
            return std::find(bindKeys_.begin(), bindKeys_.end(), static_cast<uint8_t>(n)) != bindKeys_.end();
        };
        auto isKeyswitch = [&](int n) {
            return harmonic::PerformanceEngine::matchKeyswitch(static_cast<uint8_t>(n), perfConfig_).has_value();
        };

        // 1. Draw White Keys
        for (size_t i = 0; i < whiteNotes.size(); ++i) {
            int note = whiteNotes[i];
            juce::Rectangle<float> r(bounds.getX() + static_cast<float>(i) * whiteW,
                                     bounds.getY(), whiteW - 1.0f, whiteH);
            keyRects_.push_back({note, false, r});

            const bool active = processor_.isMidiNoteActive(static_cast<uint8_t>(note));
            const bool inScale = activeScale_.containsPitchClass(static_cast<harmonic::PitchClass>(note % 12));
            const bool bound = isBound(note);
            const bool ks = isKeyswitch(note);

            juce::Colour fill = juce::Colour(0xFFE2E8F0);
            if (active) fill = Palette::cyan;
            else if (bound) fill = juce::Colour(0xFFFEF3C7);
            else if (ks) fill = juce::Colour(0xFFD1FAE5);

            g.setColour(fill);
            g.fillRoundedRectangle(r, 2.5f);
            g.setColour(Palette::bgDark.withAlpha(0.5f));
            g.drawRoundedRectangle(r, 2.5f, 0.8f);

            // Indicator dot at bottom
            if (bound) {
                g.setColour(Palette::amber);
                g.fillEllipse(r.getCentreX() - 3.5f, r.getBottom() - 12.0f, 7.0f, 7.0f);
            } else if (ks) {
                g.setColour(Palette::emerald.darker(0.2f));
                g.fillRect(r.getCentreX() - 3.0f, r.getBottom() - 11.0f, 6.0f, 6.0f);
            } else if (inScale) {
                g.setColour(active ? Palette::bgDark : Palette::cyan.darker(0.3f));
                g.fillEllipse(r.getCentreX() - 2.5f, r.getBottom() - 11.0f, 5.0f, 5.0f);
            }

            if (note % 12 == 0) {
                g.setColour(Palette::bgDark.withAlpha(0.75f));
                g.setFont(juce::FontOptions(9.5f, juce::Font::bold));
                g.drawText(harmonic::midiNoteName(static_cast<uint8_t>(note)),
                           r.withTrimmedTop(whiteH - 24.0f).withHeight(12.0f),
                           juce::Justification::centred);
            }
        }

        // 2. Draw Black Keys
        for (size_t i = 0; i < whiteNotes.size(); ++i) {
            int wn = whiteNotes[i];
            int nextNote = wn + 1;
            if (nextNote > kEndNote) continue;
            if (harmonic::isWhiteKey(static_cast<harmonic::PitchClass>(nextNote % 12))) continue;

            float x = bounds.getX() + (static_cast<float>(i) + 1.0f) * whiteW - blackW * 0.5f;
            juce::Rectangle<float> r(x, bounds.getY(), blackW, blackH);
            keyRects_.push_back({nextNote, true, r});

            const bool active = processor_.isMidiNoteActive(static_cast<uint8_t>(nextNote));
            const bool inScale = activeScale_.containsPitchClass(static_cast<harmonic::PitchClass>(nextNote % 12));
            const bool bound = isBound(nextNote);
            const bool ks = isKeyswitch(nextNote);

            juce::Colour fill = juce::Colour(0xFF1E2430);
            if (active) fill = Palette::cyan.darker(0.15f);
            else if (bound) fill = Palette::amber.darker(0.55f);
            else if (ks) fill = Palette::emerald.darker(0.65f);

            g.setColour(fill);
            g.fillRoundedRectangle(r, 2.0f);
            g.setColour(Palette::bgDark);
            g.drawRoundedRectangle(r, 2.0f, 1.0f);

            if (inScale && !active) {
                g.setColour(Palette::cyan);
                g.fillEllipse(r.getCentreX() - 2.0f, r.getBottom() - 9.0f, 4.0f, 4.0f);
            }
        }
    }

    void mouseDown(const juce::MouseEvent& e) override {
        int note = hitTestNote(e.position);
        if (note >= 0) {
            mouseNote_ = note;
            processor_.triggerUiNotesAudition({static_cast<uint8_t>(note)}, 100);
        }
    }

    void mouseUp(const juce::MouseEvent&) override {
        if (mouseNote_ >= 0) {
            processor_.releaseUiAudition();
            mouseNote_ = -1;
        }
    }

private:
    struct KeyGeom {
        int note;
        bool isBlack;
        juce::Rectangle<float> rect;
    };

    int hitTestNote(juce::Point<float> p) const {
        // Black keys have priority
        for (const auto& k : keyRects_) {
            if (k.isBlack && k.rect.contains(p)) return k.note;
        }
        for (const auto& k : keyRects_) {
            if (!k.isBlack && k.rect.contains(p)) return k.note;
        }
        return -1;
    }

    Mux76MidiAssistantProcessor& processor_;
    harmonic::Scale activeScale_ = harmonic::ScaleCatalog::makeScale(0, "major");
    harmonic::PerformanceConfig perfConfig_;
    std::vector<uint8_t> bindKeys_;
    std::vector<KeyGeom> keyRects_;
    int mouseNote_ = -1;
};

} // namespace mux76
