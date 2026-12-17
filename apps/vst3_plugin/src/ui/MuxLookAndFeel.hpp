#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

namespace mux76 {

namespace Palette {
    inline const juce::Colour bgDark      {0xFF10131A};
    inline const juce::Colour surface     {0xFF181D27};
    inline const juce::Colour surfaceAlt  {0xFF202736};
    inline const juce::Colour border      {0xFF2C3548};
    inline const juce::Colour textPrimary {0xFFF1F5F9};
    inline const juce::Colour textMuted   {0xFF94A3B8};
    inline const juce::Colour cyan        {0xFF22D3EE}; // Scale / Active notes
    inline const juce::Colour amber       {0xFFF59E0B}; // Bind keys / Highlight
    inline const juce::Colour emerald     {0xFF34D399}; // Keyswitches / Diatonic
    inline const juce::Colour violet      {0xFFA78BFA}; // Motion / Borrowed / Create
    inline const juce::Colour rose        {0xFFFB7185}; // Record / Panic / Adventurous
}

class MuxLookAndFeel : public juce::LookAndFeel_V4 {
public:
    MuxLookAndFeel() {
        setColour(juce::ResizableWindow::backgroundColourId, Palette::bgDark);
        setColour(juce::ComboBox::backgroundColourId, Palette::surfaceAlt);
        setColour(juce::ComboBox::outlineColourId, Palette::border);
        setColour(juce::ComboBox::textColourId, Palette::textPrimary);
        setColour(juce::ComboBox::arrowColourId, Palette::cyan);
        setColour(juce::PopupMenu::backgroundColourId, Palette::surface);
        setColour(juce::PopupMenu::highlightedBackgroundColourId, Palette::surfaceAlt);
        setColour(juce::PopupMenu::textColourId, Palette::textPrimary);
        setColour(juce::PopupMenu::highlightedTextColourId, Palette::cyan);
        setColour(juce::TextButton::buttonColourId, Palette::surfaceAlt);
        setColour(juce::TextButton::buttonOnColourId, Palette::cyan.withAlpha(0.28f));
        setColour(juce::TextButton::textColourOffId, Palette::textPrimary);
        setColour(juce::TextButton::textColourOnId, Palette::cyan);
        setColour(juce::Slider::thumbColourId, Palette::cyan);
        setColour(juce::Slider::trackColourId, Palette::cyan.withAlpha(0.6f));
        setColour(juce::Slider::backgroundColourId, Palette::border);
        setColour(juce::Label::textColourId, Palette::textPrimary);
        setColour(juce::ListBox::backgroundColourId, Palette::surface);
    }

    void drawButtonBackground(juce::Graphics& g, juce::Button& button,
                              const juce::Colour& backgroundColour,
                              bool isMouseOverButton, bool isButtonDown) override {
        auto bounds = button.getLocalBounds().toFloat().reduced(1.0f);
        auto base = backgroundColour;
        if (isButtonDown) base = base.brighter(0.18f);
        else if (isMouseOverButton) base = base.brighter(0.08f);

        g.setColour(base);
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(button.getToggleState() ? Palette::cyan : Palette::border);
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);
    }

    void drawComboBox(juce::Graphics& g, int width, int height, bool /*isButtonDown*/,
                      int /*buttonX*/, int /*buttonY*/, int /*buttonW*/, int /*buttonH*/,
                      juce::ComboBox& box) override {
        auto bounds = juce::Rectangle<float>(0, 0, static_cast<float>(width), static_cast<float>(height)).reduced(1.0f);
        g.setColour(box.findColour(juce::ComboBox::backgroundColourId));
        g.fillRoundedRectangle(bounds, 6.0f);
        g.setColour(box.findColour(juce::ComboBox::outlineColourId));
        g.drawRoundedRectangle(bounds, 6.0f, 1.0f);

        juce::Path arrow;
        float cx = static_cast<float>(width) - 13.0f;
        float cy = static_cast<float>(height) * 0.5f;
        arrow.addTriangle(cx - 4.0f, cy - 2.0f, cx + 4.0f, cy - 2.0f, cx, cy + 3.0f);
        g.setColour(box.findColour(juce::ComboBox::arrowColourId));
        g.fillPath(arrow);
    }
};

} // namespace mux76
