#pragma once

#include "MuxLookAndFeel.hpp"
#include "harmonic/ModulationEngine.hpp"
#include "harmonic/Pitch.hpp"
#include <juce_gui_basics/juce_gui_basics.h>
#include <cmath>
#include <functional>

namespace mux76 {

// Interactive native JUCE vector Circle of Fifths (Outer = Major, Inner = Relative Minor)
class CircleOfFifthsComponent : public juce::Component {
public:
    std::function<void(harmonic::PitchClass root, bool isMinor)> onKeySelected;

    void setActiveKey(harmonic::PitchClass root, bool isMinor) {
        activeRoot_ = harmonic::normalizePitchClass(root);
        activeMinor_ = isMinor;
        repaint();
    }

    void paint(juce::Graphics& g) override {
        auto bounds = getLocalBounds().toFloat().reduced(8.0f);
        const float dim = std::min(bounds.getWidth(), bounds.getHeight());
        auto centre = bounds.getCentre();
        const float rOuter = dim * 0.48f;
        const float rMid   = dim * 0.31f;
        const float rInner = dim * 0.16f;

        const auto order = harmonic::ModulationEngine::circleOfFifthsOrder();
        constexpr float stepAngle = juce::MathConstants<float>::twoPi / 12.0f;

        for (int i = 0; i < 12; ++i) {
            const float a0 = -juce::MathConstants<float>::halfPi + (static_cast<float>(i) - 0.5f) * stepAngle;
            const float a1 = a0 + stepAngle;
            const float aMid = (a0 + a1) * 0.5f;

            // Outer ring: Major key
            const harmonic::PitchClass majPc = order[static_cast<size_t>(i)];
            const bool majSelected = (!activeMinor_ && activeRoot_ == majPc);
            drawWedge(g, centre, rMid, rOuter, a0, a1,
                      majSelected ? Palette::cyan.withAlpha(0.32f) : Palette::surfaceAlt,
                      majSelected ? Palette::cyan : Palette::border);

            auto majPos = centre.getPointOnCircumference((rMid + rOuter) * 0.5f, aMid + juce::MathConstants<float>::halfPi);
            g.setColour(majSelected ? Palette::cyan : Palette::textPrimary);
            g.setFont(juce::FontOptions(12.5f, juce::Font::bold));
            g.drawText(harmonic::pitchClassName(majPc, i >= 7),
                       juce::Rectangle<float>(majPos.x - 18.0f, majPos.y - 10.0f, 36.0f, 20.0f),
                       juce::Justification::centred);

            // Inner ring: Relative Minor key (root + 9 semitones)
            const harmonic::PitchClass minPc = harmonic::normalizePitchClass(majPc + 9);
            const bool minSelected = (activeMinor_ && activeRoot_ == minPc);
            drawWedge(g, centre, rInner, rMid, a0, a1,
                      minSelected ? Palette::violet.withAlpha(0.35f) : Palette::surface,
                      minSelected ? Palette::violet : Palette::border);

            auto minPos = centre.getPointOnCircumference((rInner + rMid) * 0.5f, aMid + juce::MathConstants<float>::halfPi);
            g.setColour(minSelected ? Palette::violet : Palette::textMuted);
            g.setFont(juce::FontOptions(10.5f, juce::Font::plain));
            g.drawText(harmonic::pitchClassName(minPc, i >= 7) + "m",
                       juce::Rectangle<float>(minPos.x - 18.0f, minPos.y - 9.0f, 36.0f, 18.0f),
                       juce::Justification::centred);
        }

        // Center hub
        g.setColour(Palette::bgDark);
        g.fillEllipse(centre.x - rInner, centre.y - rInner, rInner * 2.0f, rInner * 2.0f);
        g.setColour(Palette::border);
        g.drawEllipse(centre.x - rInner, centre.y - rInner, rInner * 2.0f, rInner * 2.0f, 1.2f);
        g.setColour(Palette::textPrimary);
        g.setFont(juce::FontOptions(11.0f, juce::Font::bold));
        g.drawText(harmonic::pitchClassName(activeRoot_) + (activeMinor_ ? "m" : ""),
                   juce::Rectangle<float>(centre.x - rInner, centre.y - 12.0f, rInner * 2.0f, 24.0f),
                   juce::Justification::centred);
    }

    void mouseDown(const juce::MouseEvent& e) override {
        auto bounds = getLocalBounds().toFloat().reduced(8.0f);
        const float dim = std::min(bounds.getWidth(), bounds.getHeight());
        auto centre = bounds.getCentre();
        const float rOuter = dim * 0.48f;
        const float rMid   = dim * 0.31f;
        const float rInner = dim * 0.16f;

        const float dx = e.position.x - centre.x;
        const float dy = e.position.y - centre.y;
        const float dist = std::hypot(dx, dy);
        if (dist < rInner || dist > rOuter) return;

        // Angle clockwise from 12 o'clock
        float angle = std::atan2(dy, dx) + juce::MathConstants<float>::halfPi;
        if (angle < 0.0f) angle += juce::MathConstants<float>::twoPi;
        constexpr float stepAngle = juce::MathConstants<float>::twoPi / 12.0f;
        int sector = static_cast<int>(std::floor((angle + stepAngle * 0.5f) / stepAngle)) % 12;

        const auto order = harmonic::ModulationEngine::circleOfFifthsOrder();
        const bool isMinor = (dist < rMid);
        harmonic::PitchClass root = isMinor
            ? harmonic::normalizePitchClass(order[static_cast<size_t>(sector)] + 9)
            : order[static_cast<size_t>(sector)];

        setActiveKey(root, isMinor);
        if (onKeySelected) onKeySelected(root, isMinor);
    }

private:
    static void drawWedge(juce::Graphics& g, juce::Point<float> c, float rIn, float rOut,
                          float a0, float a1, juce::Colour fill, juce::Colour stroke) {
        juce::Path p;
        // JUCE addCentredArc uses 0 = 12 o'clock clockwise, whereas our a0/a1 are standard math radians (-pi/2 = 12 o'clock)
        float j0 = a0 + juce::MathConstants<float>::halfPi;
        float j1 = a1 + juce::MathConstants<float>::halfPi;
        p.addCentredArc(c.x, c.y, rOut, rOut, 0.0f, j0, j1, true);
        p.addCentredArc(c.x, c.y, rIn, rIn, 0.0f, j1, j0, false);
        p.closeSubPath();
        g.setColour(fill);
        g.fillPath(p);
        g.setColour(stroke);
        g.strokePath(p, juce::PathStrokeType(1.0f));
    }

    harmonic::PitchClass activeRoot_ = 0;
    bool activeMinor_ = false;
};

} // namespace mux76
