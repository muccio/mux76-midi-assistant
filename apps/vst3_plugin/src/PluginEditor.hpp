#pragma once

#include "PluginProcessor.hpp"
#include "ui/CircleOfFifthsComponent.hpp"
#include "ui/KeyboardStrip.hpp"
#include "ui/MuxLookAndFeel.hpp"

#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include <memory>
#include <vector>

namespace mux76 {

// Clickable chord card with primary audition press + '+' add button
class ChordPadButton : public juce::Component {
public:
    ChordPadButton(const harmonic::Chord& ch, const juce::String& subtitle, juce::Colour accent, bool showAddBtn = true)
        : chord_(ch), subtitle_(subtitle), accent_(accent), showAdd_(showAddBtn) {
        if (showAdd_) {
            addAndMakeVisible(addBtn_);
            addBtn_.setButtonText("+");
            addBtn_.setTooltip("Add to Main Progression");
            addBtn_.onClick = [this]() {
                if (onAddClicked) onAddClicked(chord_);
            };
        }
    }

    std::function<void(const harmonic::Chord&)> onAuditionDown;
    std::function<void()> onAuditionUp;
    std::function<void(const harmonic::Chord&)> onAddClicked;
    std::function<void(const harmonic::Chord&)> onSelect;

    void setSelected(bool sel) { selected_ = sel; repaint(); }
    void setPlaying(bool pl) { playing_ = pl; repaint(); }
    const harmonic::Chord& getChord() const noexcept { return chord_; }

    void resized() override {
        if (showAdd_) {
            addBtn_.setBounds(getWidth() - 24, 4, 20, 20);
        }
    }

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(1.5f);
        auto bg = Palette::surfaceAlt;
        if (playing_) bg = Palette::cyan.withAlpha(0.28f);
        else if (pressed_) bg = accent_.withAlpha(0.30f);
        else if (hovered_) bg = Palette::surfaceAlt.brighter(0.08f);

        g.setColour(bg);
        g.fillRoundedRectangle(r, 7.0f);

        auto borderCol = playing_ ? Palette::cyan : (selected_ ? Palette::amber : accent_.withAlpha(0.55f));
        g.setColour(borderCol);
        g.drawRoundedRectangle(r, 7.0f, (playing_ || selected_) ? 1.8f : 1.0f);

        // Accent top bar
        g.setColour(accent_);
        g.fillRoundedRectangle(r.getX() + 6.0f, r.getY() + 2.0f, r.getWidth() - (showAdd_ ? 34.0f : 12.0f), 2.5f, 1.0f);

        g.setColour(Palette::textPrimary);
        g.setFont(juce::FontOptions(14.5f, juce::Font::bold));
        g.drawText(chord_.symbol(), r.withTrimmedTop(10.0f).withTrimmedBottom(18.0f),
                   juce::Justification::centred, true);

        g.setColour(Palette::textMuted);
        g.setFont(juce::FontOptions(10.0f, juce::Font::plain));
        g.drawText(subtitle_, r.withTrimmedTop(r.getHeight() - 18.0f),
                   juce::Justification::centred, true);
    }

    void mouseEnter(const juce::MouseEvent&) override { hovered_ = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { hovered_ = false; repaint(); }

    void mouseDown(const juce::MouseEvent&) override {
        pressed_ = true;
        repaint();
        if (onSelect) onSelect(chord_);
        if (onAuditionDown) onAuditionDown(chord_);
    }

    void mouseUp(const juce::MouseEvent&) override {
        pressed_ = false;
        repaint();
        if (onAuditionUp) onAuditionUp();
    }

private:
    harmonic::Chord chord_;
    juce::String subtitle_;
    juce::Colour accent_;
    bool showAdd_ = true;
    bool hovered_ = false;
    bool pressed_ = false;
    bool selected_ = false;
    bool playing_ = false;
    juce::TextButton addBtn_;
};

// Draggable MIDI pill that exports a temporary .mid file and triggers native OS drag-and-drop to DAW
class MidiDragPill : public juce::Component {
public:
    MidiDragPill(const juce::String& label, std::function<bool(const juce::File&)> exporter)
        : label_(label), exporter_(std::move(exporter)) {}

    void paint(juce::Graphics& g) override {
        auto r = getLocalBounds().toFloat().reduced(1.0f);
        g.setColour(hovered_ ? Palette::violet.withAlpha(0.28f) : Palette::surfaceAlt);
        g.fillRoundedRectangle(r, 6.0f);
        g.setColour(Palette::violet);
        g.drawRoundedRectangle(r, 6.0f, 1.1f);
        g.setColour(Palette::textPrimary);
        g.setFont(juce::FontOptions(11.5f, juce::Font::bold));
        g.drawText(label_, r, juce::Justification::centred);
    }

    void mouseEnter(const juce::MouseEvent&) override { hovered_ = true; repaint(); }
    void mouseExit(const juce::MouseEvent&) override { hovered_ = false; repaint(); }

    void mouseDrag(const juce::MouseEvent& e) override {
        if (dragStarted_ || e.getDistanceFromDragStart() < 4) return;
        dragStarted_ = true;
        auto tempFile = juce::File::getSpecialLocation(juce::File::tempDirectory)
                            .getChildFile("mux76_midi_assistant_export.mid");
        if (exporter_ && exporter_(tempFile)) {
            juce::DragAndDropContainer::performExternalDragDropOfFiles({tempFile.getFullPathName()}, false, this);
        }
    }

    void mouseUp(const juce::MouseEvent&) override { dragStarted_ = false; }

private:
    juce::String label_;
    std::function<bool(const juce::File&)> exporter_;
    bool hovered_ = false;
    bool dragStarted_ = false;
};

class Mux76MidiAssistantEditor : public juce::AudioProcessorEditor,
                                 private juce::Timer {
public:
    explicit Mux76MidiAssistantEditor(Mux76MidiAssistantProcessor&);
    ~Mux76MidiAssistantEditor() override;

    void paint(juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    void syncControlsFromProcessor();
    void rebuildScaleChords();
    void rebuildProgressionStrip();
    void rebuildSuggestions();
    void rebuildDetectedChordsUi();
    void updateActiveTabVisibility();
    void mutateState(const std::function<void(harmonic::ProgressionState&)>& fn);
    void setSelectedChord(const harmonic::Chord& ch, int progSlotIndex = -1);

    Mux76MidiAssistantProcessor& processor_;
    MuxLookAndFeel lookAndFeel_;
    uint64_t lastRevision_ = 0;
    size_t lastDetectedCount_ = 0;
    int lastPlayingSlot_ = -2;
    int activeTab_ = 0; // 0=Browse, 1=Create, 2=Arrange
    int selectedProgSlot_ = 0;
    harmonic::Chord selectedChord_ = harmonic::ChordTheory::makeChord(0, harmonic::ChordQuality::Major7);

    // Header Controls
    juce::TextButton playBtn_{"Play"};
    juce::TextButton loopBtn_{"Loop"};
    juce::TextButton dawSyncBtn_{"DAW Sync"};
    juce::Label bpmLabel_;
    juce::TextButton captureBtn_{"Capture MIDI"};
    std::unique_ptr<MidiDragPill> captureDragPill_;
    juce::TextButton saveCapturedBtn_{"Save .mid"};
    juce::TextButton panicBtn_{"Panic"};
    juce::ComboBox synthPresetBox_;
    juce::Slider cutoffSlider_;
    juce::Slider gainSlider_;
    juce::Label cutoffLbl_{{}, "Tone"};
    juce::Label gainLbl_{{}, "Vol"};

    // Workspace Tabs
    juce::TextButton tabBrowseBtn_{"Browse & Detect"};
    juce::TextButton tabCreateBtn_{"Create & Suggest"};
    juce::TextButton tabArrangeBtn_{"Arrange & Motion"};

    // Tab 0: Browse & Detect
    juce::Component browsePanel_;
    juce::ComboBox rootBox_;
    juce::ComboBox scaleBox_;
    juce::ComboBox colorBox_;
    juce::ComboBox octaveBox_;
    juce::TextButton bindScaleBtn_{"Bind Scale"};
    juce::Label scaleMoodLabel_;
    juce::Component scaleChordsContainer_;
    std::vector<std::unique_ptr<ChordPadButton>> scaleChordPads_;

    juce::TextButton detectRecBtn_{"Detect MIDI"};
    juce::TextButton detectImportBtn_{"Import .mid"};
    juce::TextButton detectClearBtn_{"Clear"};
    juce::TextButton detectApplyScaleBtn_{"Apply Top Scale"};
    juce::TextButton detectAddAllBtn_{"Add All to Prog"};
    juce::Label detectStatusLabel_;
    juce::Component detectedChordsContainer_;
    std::vector<std::unique_ptr<ChordPadButton>> detectedChordPads_;

    // Tab 1: Create & Suggest
    juce::Component createPanel_;
    CircleOfFifthsComponent circleOfFifths_;
    juce::ComboBox suggestFilterBox_;
    juce::Label suggestContextLabel_;
    juce::Component suggestContainer_;
    std::vector<std::unique_ptr<ChordPadButton>> suggestPads_;
    juce::Label neoLabel_{{}, "Neo-Riemannian & Chromatic Mediants"};
    juce::Component neoContainer_;
    std::vector<std::unique_ptr<ChordPadButton>> neoPads_;

    // Tab 2: Arrange & Motion
    juce::Component arrangePanel_;
    juce::ComboBox voicingBox_;
    juce::ComboBox motionModeBox_;
    juce::ComboBox motionRateBox_;
    juce::Slider humanizeSlider_;
    juce::ComboBox keysLockBox_;
    juce::ComboBox bindTargetBox_;
    juce::ComboBox bindLayoutBox_;
    juce::ComboBox bindStartBox_;
    juce::ToggleButton keyswitchesToggle_{"Keyswitches (C1-G1)"};
    juce::Slider transposeSlider_;

    juce::Label lblVoicing_{{}, "Voicing"};
    juce::Label lblMotion_{{}, "Motion"};
    juce::Label lblRate_{{}, "Rate"};
    juce::Label lblHumanize_{{}, "Humanize"};
    juce::Label lblKeysLock_{{}, "Keys Lock"};
    juce::Label lblBindTarget_{{}, "Bind Target"};
    juce::Label lblBindLayout_{{}, "Bind Layout"};
    juce::Label lblBindStart_{{}, "Bind Start"};
    juce::Label lblTranspose_{{}, "Transpose"};

    juce::Label slotEditLabel_;
    juce::ComboBox slotDurationBox_;
    juce::TextButton slotInvDownBtn_{"Inv -"};
    juce::TextButton slotInvUpBtn_{"Inv +"};
    juce::TextButton slotMoveLeftBtn_{"< Move"};
    juce::TextButton slotMoveRightBtn_{"Move >"};
    juce::TextButton slotDupBtn_{"Duplicate"};
    juce::TextButton slotDelBtn_{"Delete"};
    juce::TextButton progClearBtn_{"Clear Prog"};
    juce::TextButton progExportMidiBtn_{"Export .mid"};
    juce::TextButton progSaveJsonBtn_{"Save JSON"};
    juce::TextButton progLoadJsonBtn_{"Load JSON"};

    // Persistent Bottom Progression Strip & Keyboard
    juce::Label progStripLabel_{{}, "MAIN PROGRESSION"};
    juce::TextButton bindProgBtn_{"Bind Prog"};
    std::unique_ptr<MidiDragPill> progDragPill_;
    juce::Component progSlotsContainer_;
    std::vector<std::unique_ptr<ChordPadButton>> progPads_;
    KeyboardStrip keyboardStrip_;

    std::unique_ptr<juce::FileChooser> fileChooser_;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR(Mux76MidiAssistantEditor)
};

} // namespace mux76
