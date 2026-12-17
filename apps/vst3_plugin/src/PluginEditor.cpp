#include "PluginEditor.hpp"
#include <algorithm>

namespace mux76 {

Mux76MidiAssistantEditor::Mux76MidiAssistantEditor(Mux76MidiAssistantProcessor& p)
    : AudioProcessorEditor(&p), processor_(p), keyboardStrip_(p) {
    setLookAndFeel(&lookAndFeel_);

    // --- Header ---
    addAndMakeVisible(playBtn_);
    playBtn_.setClickingTogglesState(true);
    playBtn_.onClick = [this]() {
        processor_.setInternalPlaying(playBtn_.getToggleState());
    };

    addAndMakeVisible(loopBtn_);
    loopBtn_.setClickingTogglesState(true);
    loopBtn_.onClick = [this]() {
        processor_.setLoopEnabled(loopBtn_.getToggleState());
    };

    addAndMakeVisible(dawSyncBtn_);
    dawSyncBtn_.setClickingTogglesState(true);
    dawSyncBtn_.onClick = [this]() {
        processor_.setDawSyncEnabled(dawSyncBtn_.getToggleState());
    };

    addAndMakeVisible(bpmLabel_);
    bpmLabel_.setJustificationType(juce::Justification::centred);
    bpmLabel_.setColour(juce::Label::textColourId, Palette::cyan);
    bpmLabel_.setFont(juce::FontOptions(12.5f, juce::Font::bold));

    addAndMakeVisible(captureBtn_);
    captureBtn_.setClickingTogglesState(true);
    captureBtn_.onClick = [this]() {
        bool rec = captureBtn_.getToggleState();
        processor_.setCaptureMidiActive(rec);
        captureBtn_.setButtonText(rec ? "Stop Cap" : "Capture MIDI");
        captureBtn_.setColour(juce::TextButton::buttonOnColourId, Palette::rose.withAlpha(0.35f));
    };

    captureDragPill_ = std::make_unique<MidiDragPill>("Drag Cap .mid", [this](const juce::File& f) {
        return processor_.exportCapturedMidiToFile(f);
    });
    addAndMakeVisible(*captureDragPill_);

    addAndMakeVisible(saveCapturedBtn_);
    saveCapturedBtn_.onClick = [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Save Captured MIDI", juce::File::getSpecialLocation(juce::File::userDesktopDirectory), "*.mid");
        fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [safe = juce::Component::SafePointer<Mux76MidiAssistantEditor>(this)](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (safe && f != juce::File{}) safe->processor_.exportCapturedMidiToFile(f.withFileExtension(".mid"));
            });
    };

    addAndMakeVisible(panicBtn_);
    panicBtn_.setColour(juce::TextButton::textColourOffId, Palette::rose);
    panicBtn_.onClick = [this]() { processor_.triggerMidiPanic(); };

    addAndMakeVisible(synthPresetBox_);
    synthPresetBox_.addItem("Warm EP", 1);
    synthPresetBox_.addItem("Felt Pad", 2);
    synthPresetBox_.addItem("Crystal Pluck", 3);
    synthPresetBox_.addItem("MIDI Only (Mute)", 4);
    synthPresetBox_.onChange = [this]() {
        processor_.setSynthPreset(static_cast<PreviewSynthPreset>(synthPresetBox_.getSelectedId() - 1));
    };

    auto setupMiniSlider = [this](juce::Slider& s, juce::Label& l, double minV, double maxV, std::function<void(double)> cb) {
        addAndMakeVisible(l);
        l.setFont(juce::FontOptions(10.5f, juce::Font::plain));
        l.setColour(juce::Label::textColourId, Palette::textMuted);
        addAndMakeVisible(s);
        s.setSliderStyle(juce::Slider::LinearHorizontal);
        s.setTextBoxStyle(juce::Slider::NoTextBox, true, 0, 0);
        s.setRange(minV, maxV, 0.01);
        s.onValueChange = [slider = &s, callback = std::move(cb)]() { callback(slider->getValue()); };
    };
    setupMiniSlider(cutoffSlider_, cutoffLbl_, 0.05, 1.0, [this](double v) { processor_.setSynthCutoff(static_cast<float>(v)); });
    setupMiniSlider(gainSlider_, gainLbl_, 0.0, 1.3, [this](double v) { processor_.setSynthGain(static_cast<float>(v)); });

    // --- Tabs ---
    auto setupTab = [this](juce::TextButton& b, int idx) {
        addAndMakeVisible(b);
        b.setClickingTogglesState(true);
        b.setRadioGroupId(42);
        b.onClick = [this, idx]() {
            activeTab_ = idx;
            updateActiveTabVisibility();
        };
    };
    setupTab(tabBrowseBtn_, 0);
    setupTab(tabCreateBtn_, 1);
    setupTab(tabArrangeBtn_, 2);
    tabBrowseBtn_.setToggleState(true, juce::dontSendNotification);

    // --- Tab 0: Browse & Detect ---
    addAndMakeVisible(browsePanel_);
    browsePanel_.addAndMakeVisible(rootBox_);
    for (int i = 0; i < 12; ++i) rootBox_.addItem(harmonic::pitchClassName(static_cast<harmonic::PitchClass>(i)), i + 1);
    rootBox_.onChange = [this]() {
        int r = rootBox_.getSelectedId() - 1;
        if (r < 0) return;
        mutateState([r](harmonic::ProgressionState& st) {
            st.activeScale = harmonic::ScaleCatalog::makeScale(static_cast<harmonic::PitchClass>(r), st.activeScale.definitionId);
        });
    };

    browsePanel_.addAndMakeVisible(scaleBox_);
    const auto& defs = harmonic::ScaleCatalog::definitions();
    for (size_t i = 0; i < defs.size(); ++i) scaleBox_.addItem(defs[i].name, static_cast<int>(i + 1));
    scaleBox_.onChange = [this]() {
        int idx = scaleBox_.getSelectedId() - 1;
        const auto& d = harmonic::ScaleCatalog::definitions();
        if (idx < 0 || static_cast<size_t>(idx) >= d.size()) return;
        mutateState([&](harmonic::ProgressionState& st) {
            st.activeScale = harmonic::ScaleCatalog::makeScale(st.activeScale.root, d[static_cast<size_t>(idx)].id);
        });
    };

    browsePanel_.addAndMakeVisible(colorBox_);
    colorBox_.addItem("Triads", 1);
    colorBox_.addItem("Sevenths (7)", 2);
    colorBox_.addItem("Ninths (9)", 3);
    colorBox_.addItem("Sus / Add9", 4);
    colorBox_.addItem("Sixths (6)", 5);
    colorBox_.addItem("Open / Power", 6);
    colorBox_.onChange = [this]() {
        int c = colorBox_.getSelectedId() - 1;
        if (c < 0) return;
        mutateState([c](harmonic::ProgressionState& st) {
            st.activeColor = static_cast<harmonic::ChordColorPreset>(c);
        });
    };

    browsePanel_.addAndMakeVisible(octaveBox_);
    for (int o = 2; o <= 6; ++o) octaveBox_.addItem("Oct " + juce::String(o), o);
    octaveBox_.onChange = [this]() {
        int o = octaveBox_.getSelectedId();
        if (o < 2) return;
        mutateState([o](harmonic::ProgressionState& st) { st.scaleOctave = o; });
    };

    browsePanel_.addAndMakeVisible(bindScaleBtn_);
    bindScaleBtn_.setClickingTogglesState(true);
    bindScaleBtn_.onClick = [this]() {
        bool on = bindScaleBtn_.getToggleState();
        mutateState([on](harmonic::ProgressionState& st) {
            st.perfConfig.bindTarget = on ? harmonic::BindTarget::CurrentScale : harmonic::BindTarget::Off;
        });
    };

    browsePanel_.addAndMakeVisible(scaleMoodLabel_);
    scaleMoodLabel_.setColour(juce::Label::textColourId, Palette::textMuted);
    scaleMoodLabel_.setFont(juce::FontOptions(11.5f, juce::Font::italic));

    browsePanel_.addAndMakeVisible(scaleChordsContainer_);

    // Detect MIDI section
    browsePanel_.addAndMakeVisible(detectRecBtn_);
    detectRecBtn_.setClickingTogglesState(true);
    detectRecBtn_.onClick = [this]() {
        bool on = detectRecBtn_.getToggleState();
        processor_.setDetectMidiActive(on);
        detectRecBtn_.setButtonText(on ? "Listening MIDI..." : "Detect MIDI");
    };

    browsePanel_.addAndMakeVisible(detectImportBtn_);
    detectImportBtn_.onClick = [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Import MIDI File for Chord Detection",
            juce::File::getSpecialLocation(juce::File::userDesktopDirectory), "*.mid;*.midi");
        fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe = juce::Component::SafePointer<Mux76MidiAssistantEditor>(this)](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (safe && f.existsAsFile()) {
                    safe->processor_.importMidiFileForDetection(f);
                    safe->rebuildDetectedChordsUi();
                }
            });
    };

    browsePanel_.addAndMakeVisible(detectClearBtn_);
    detectClearBtn_.onClick = [this]() {
        processor_.clearDetectedChords();
        rebuildDetectedChordsUi();
    };

    browsePanel_.addAndMakeVisible(detectApplyScaleBtn_);
    detectApplyScaleBtn_.onClick = [this]() {
        auto det = processor_.getDetectedChords();
        if (det.empty()) return;
        auto ranked = harmonic::ScaleCatalog::rankScales({}, det);
        if (!ranked.empty()) {
            auto topScale = ranked.front().scale;
            mutateState([topScale](harmonic::ProgressionState& st) { st.activeScale = topScale; });
        }
    };

    browsePanel_.addAndMakeVisible(detectAddAllBtn_);
    detectAddAllBtn_.onClick = [this]() {
        auto det = processor_.getDetectedChords();
        if (det.empty()) return;
        mutateState([&det](harmonic::ProgressionState& st) {
            for (const auto& c : det) {
                if (st.slots.size() < 16) st.slots.push_back({c, 4.0, 0, std::nullopt});
            }
        });
    };

    browsePanel_.addAndMakeVisible(detectStatusLabel_);
    detectStatusLabel_.setColour(juce::Label::textColourId, Palette::textMuted);
    detectStatusLabel_.setFont(juce::FontOptions(11.5f, juce::Font::plain));
    browsePanel_.addAndMakeVisible(detectedChordsContainer_);

    // --- Tab 1: Create & Suggest ---
    addChildComponent(createPanel_);
    createPanel_.addAndMakeVisible(circleOfFifths_);
    circleOfFifths_.onKeySelected = [this](harmonic::PitchClass root, bool isMinor) {
        mutateState([root, isMinor](harmonic::ProgressionState& st) {
            st.activeScale = harmonic::ScaleCatalog::makeScale(root, isMinor ? "minor" : "major");
        });
        auto tonic = harmonic::ChordTheory::makeChord(root, isMinor ? harmonic::ChordQuality::Minor7 : harmonic::ChordQuality::Major7);
        setSelectedChord(tonic, -1);
        processor_.triggerUiChordAudition(tonic);
        juce::Timer::callAfterDelay(450, [safe = juce::Component::SafePointer<Mux76MidiAssistantEditor>(this)]() {
            if (safe) safe->processor_.releaseUiAudition();
        });
    };

    createPanel_.addAndMakeVisible(suggestFilterBox_);
    suggestFilterBox_.addItem("All Suggestions", 1);
    suggestFilterBox_.addItem("Diatonic Only", 2);
    suggestFilterBox_.addItem("Borrowed (Modal Interchange)", 3);
    suggestFilterBox_.addItem("Adventurous (SecDom / NR / Mediants)", 4);
    suggestFilterBox_.setSelectedId(1, juce::dontSendNotification);
    suggestFilterBox_.onChange = [this]() { rebuildSuggestions(); };

    createPanel_.addAndMakeVisible(suggestContextLabel_);
    suggestContextLabel_.setColour(juce::Label::textColourId, Palette::cyan);
    suggestContextLabel_.setFont(juce::FontOptions(12.5f, juce::Font::bold));
    createPanel_.addAndMakeVisible(suggestContainer_);

    createPanel_.addAndMakeVisible(neoLabel_);
    neoLabel_.setColour(juce::Label::textColourId, Palette::violet);
    neoLabel_.setFont(juce::FontOptions(12.0f, juce::Font::bold));
    createPanel_.addAndMakeVisible(neoContainer_);

    // --- Tab 2: Arrange & Motion ---
    addChildComponent(arrangePanel_);

    auto addLbl = [&](juce::Label& l) {
        arrangePanel_.addAndMakeVisible(l);
        l.setColour(juce::Label::textColourId, Palette::textMuted);
        l.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    };
    addLbl(lblVoicing_); addLbl(lblMotion_); addLbl(lblRate_); addLbl(lblHumanize_);
    addLbl(lblKeysLock_); addLbl(lblBindTarget_); addLbl(lblBindLayout_); addLbl(lblBindStart_); addLbl(lblTranspose_);

    arrangePanel_.addAndMakeVisible(voicingBox_);
    for (int i = 0; i < static_cast<int>(harmonic::VoicingProfile::Count); ++i) {
        voicingBox_.addItem(harmonic::voicingProfileName(static_cast<harmonic::VoicingProfile>(i)), i + 1);
    }
    voicingBox_.onChange = [this]() {
        int id = voicingBox_.getSelectedId() - 1;
        if (id >= 0) mutateState([id](harmonic::ProgressionState& st) {
            st.perfConfig.voicingProfile = static_cast<harmonic::VoicingProfile>(id);
        });
    };

    arrangePanel_.addAndMakeVisible(motionModeBox_);
    for (int i = 0; i <= static_cast<int>(harmonic::MotionMode::BassAndChord); ++i) {
        motionModeBox_.addItem(harmonic::motionModeName(static_cast<harmonic::MotionMode>(i)), i + 1);
    }
    motionModeBox_.onChange = [this]() {
        int id = motionModeBox_.getSelectedId() - 1;
        if (id >= 0) mutateState([id](harmonic::ProgressionState& st) {
            st.perfConfig.motionMode = static_cast<harmonic::MotionMode>(id);
        });
    };

    arrangePanel_.addAndMakeVisible(motionRateBox_);
    motionRateBox_.addItem("1/4 Note", 1);
    motionRateBox_.addItem("1/8 Note", 2);
    motionRateBox_.addItem("1/16 Note", 3);
    motionRateBox_.addItem("1/8 Triplet", 4);
    motionRateBox_.onChange = [this]() {
        int id = motionRateBox_.getSelectedId() - 1;
        if (id >= 0) mutateState([id](harmonic::ProgressionState& st) {
            st.perfConfig.motionRate = static_cast<harmonic::MotionRate>(id);
        });
    };

    arrangePanel_.addAndMakeVisible(humanizeSlider_);
    humanizeSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    humanizeSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 40, 20);
    humanizeSlider_.setRange(0.0, 100.0, 1.0);
    humanizeSlider_.setTextValueSuffix("%");
    humanizeSlider_.onValueChange = [this]() {
        float h = static_cast<float>(humanizeSlider_.getValue() / 100.0);
        mutateState([h](harmonic::ProgressionState& st) { st.perfConfig.humanizeAmount = h; });
    };

    arrangePanel_.addAndMakeVisible(keysLockBox_);
    for (int i = 0; i <= static_cast<int>(harmonic::KeysLockMode::ChordScales); ++i) {
        keysLockBox_.addItem(harmonic::keysLockModeName(static_cast<harmonic::KeysLockMode>(i)), i + 1);
    }
    keysLockBox_.onChange = [this]() {
        int id = keysLockBox_.getSelectedId() - 1;
        if (id >= 0) mutateState([id](harmonic::ProgressionState& st) {
            st.perfConfig.keysLockMode = static_cast<harmonic::KeysLockMode>(id);
        });
    };

    arrangePanel_.addAndMakeVisible(bindTargetBox_);
    bindTargetBox_.addItem("Off", 1);
    bindTargetBox_.addItem("Main Progression", 2);
    bindTargetBox_.addItem("Current Scale", 3);
    bindTargetBox_.onChange = [this]() {
        int id = bindTargetBox_.getSelectedId() - 1;
        if (id >= 0) mutateState([id](harmonic::ProgressionState& st) {
            st.perfConfig.bindTarget = static_cast<harmonic::BindTarget>(id);
        });
    };

    arrangePanel_.addAndMakeVisible(bindLayoutBox_);
    bindLayoutBox_.addItem("White Keys", 1);
    bindLayoutBox_.addItem("All Keys (Chromatic)", 2);
    bindLayoutBox_.addItem("Scale Keys Only", 3);
    bindLayoutBox_.onChange = [this]() {
        int id = bindLayoutBox_.getSelectedId() - 1;
        if (id >= 0) mutateState([id](harmonic::ProgressionState& st) {
            st.perfConfig.bindLayout = static_cast<harmonic::BindKeyLayout>(id);
        });
    };

    arrangePanel_.addAndMakeVisible(bindStartBox_);
    for (int n : {24, 36, 48, 60}) {
        bindStartBox_.addItem(harmonic::midiNoteName(static_cast<uint8_t>(n)), n);
    }
    bindStartBox_.onChange = [this]() {
        int id = bindStartBox_.getSelectedId();
        if (id >= 24) mutateState([id](harmonic::ProgressionState& st) {
            st.perfConfig.bindStartMidiNote = static_cast<uint8_t>(id);
        });
    };

    arrangePanel_.addAndMakeVisible(keyswitchesToggle_);
    keyswitchesToggle_.onClick = [this]() {
        bool en = keyswitchesToggle_.getToggleState();
        mutateState([en](harmonic::ProgressionState& st) { st.perfConfig.keyswitchesEnabled = en; });
    };

    arrangePanel_.addAndMakeVisible(transposeSlider_);
    transposeSlider_.setSliderStyle(juce::Slider::LinearHorizontal);
    transposeSlider_.setTextBoxStyle(juce::Slider::TextBoxRight, false, 42, 20);
    transposeSlider_.setRange(-12, 12, 1);
    transposeSlider_.setTextValueSuffix(" st");
    transposeSlider_.onValueChange = [this]() {
        int t = static_cast<int>(transposeSlider_.getValue());
        mutateState([t](harmonic::ProgressionState& st) { st.perfConfig.globalTransposeSemitones = static_cast<int8_t>(t); });
    };

    // Selected Slot Editing Bar
    arrangePanel_.addAndMakeVisible(slotEditLabel_);
    slotEditLabel_.setColour(juce::Label::textColourId, Palette::amber);
    slotEditLabel_.setFont(juce::FontOptions(12.5f, juce::Font::bold));

    arrangePanel_.addAndMakeVisible(slotDurationBox_);
    slotDurationBox_.addItem("1/2 Bar (2 beats)", 2);
    slotDurationBox_.addItem("1 Bar (4 beats)", 4);
    slotDurationBox_.addItem("2 Bars (8 beats)", 8);
    slotDurationBox_.onChange = [this]() {
        int beats = slotDurationBox_.getSelectedId();
        if (beats <= 0) return;
        mutateState([this, beats](harmonic::ProgressionState& st) {
            if (selectedProgSlot_ >= 0 && static_cast<size_t>(selectedProgSlot_) < st.slots.size()) {
                st.slots[static_cast<size_t>(selectedProgSlot_)].durationBeats = static_cast<double>(beats);
            }
        });
    };

    auto addSlotBtn = [&](juce::TextButton& b, std::function<void()> fn) {
        arrangePanel_.addAndMakeVisible(b);
        b.onClick = std::move(fn);
    };
    addSlotBtn(slotInvDownBtn_, [this]() {
        mutateState([this](harmonic::ProgressionState& st) {
            if (selectedProgSlot_ >= 0 && static_cast<size_t>(selectedProgSlot_) < st.slots.size()) {
                auto& inv = st.slots[static_cast<size_t>(selectedProgSlot_)].inversion;
                inv = static_cast<int8_t>(std::max(-2, static_cast<int>(inv) - 1));
            }
        });
    });
    addSlotBtn(slotInvUpBtn_, [this]() {
        mutateState([this](harmonic::ProgressionState& st) {
            if (selectedProgSlot_ >= 0 && static_cast<size_t>(selectedProgSlot_) < st.slots.size()) {
                auto& inv = st.slots[static_cast<size_t>(selectedProgSlot_)].inversion;
                inv = static_cast<int8_t>(std::min(2, static_cast<int>(inv) + 1));
            }
        });
    });
    addSlotBtn(slotMoveLeftBtn_, [this]() {
        mutateState([this](harmonic::ProgressionState& st) {
            if (selectedProgSlot_ > 0 && static_cast<size_t>(selectedProgSlot_) < st.slots.size()) {
                std::swap(st.slots[static_cast<size_t>(selectedProgSlot_)], st.slots[static_cast<size_t>(selectedProgSlot_ - 1)]);
                --selectedProgSlot_;
            }
        });
    });
    addSlotBtn(slotMoveRightBtn_, [this]() {
        mutateState([this](harmonic::ProgressionState& st) {
            if (selectedProgSlot_ >= 0 && static_cast<size_t>(selectedProgSlot_ + 1) < st.slots.size()) {
                std::swap(st.slots[static_cast<size_t>(selectedProgSlot_)], st.slots[static_cast<size_t>(selectedProgSlot_ + 1)]);
                ++selectedProgSlot_;
            }
        });
    });
    addSlotBtn(slotDupBtn_, [this]() {
        mutateState([this](harmonic::ProgressionState& st) {
            if (selectedProgSlot_ >= 0 && static_cast<size_t>(selectedProgSlot_) < st.slots.size() && st.slots.size() < 16) {
                auto copy = st.slots[static_cast<size_t>(selectedProgSlot_)];
                st.slots.insert(st.slots.begin() + selectedProgSlot_ + 1, copy);
                ++selectedProgSlot_;
            }
        });
    });
    addSlotBtn(slotDelBtn_, [this]() {
        mutateState([this](harmonic::ProgressionState& st) {
            if (selectedProgSlot_ >= 0 && static_cast<size_t>(selectedProgSlot_) < st.slots.size()) {
                st.slots.erase(st.slots.begin() + selectedProgSlot_);
                if (selectedProgSlot_ >= static_cast<int>(st.slots.size())) {
                    selectedProgSlot_ = static_cast<int>(st.slots.size()) - 1;
                }
            }
        });
    });
    addSlotBtn(progClearBtn_, [this]() {
        mutateState([this](harmonic::ProgressionState& st) {
            st.slots.clear();
            selectedProgSlot_ = -1;
        });
    });
    addSlotBtn(progExportMidiBtn_, [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Export Main Progression as MIDI",
            juce::File::getSpecialLocation(juce::File::userDesktopDirectory), "*.mid");
        fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [safe = juce::Component::SafePointer<Mux76MidiAssistantEditor>(this)](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (safe && f != juce::File{}) safe->processor_.exportProgressionToMidiFile(f.withFileExtension(".mid"));
            });
    });
    addSlotBtn(progSaveJsonBtn_, [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Save Progression JSON",
            juce::File::getSpecialLocation(juce::File::userDesktopDirectory), "*.json");
        fileChooser_->launchAsync(juce::FileBrowserComponent::saveMode | juce::FileBrowserComponent::canSelectFiles,
            [safe = juce::Component::SafePointer<Mux76MidiAssistantEditor>(this)](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (safe && f != juce::File{}) f.withFileExtension(".json").replaceWithText(safe->processor_.serializeStateToJson());
            });
    });
    addSlotBtn(progLoadJsonBtn_, [this]() {
        fileChooser_ = std::make_unique<juce::FileChooser>("Load Progression JSON",
            juce::File::getSpecialLocation(juce::File::userDesktopDirectory), "*.json");
        fileChooser_->launchAsync(juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
            [safe = juce::Component::SafePointer<Mux76MidiAssistantEditor>(this)](const juce::FileChooser& fc) {
                auto f = fc.getResult();
                if (safe && f.existsAsFile()) {
                    safe->processor_.deserializeStateFromJson(f.loadFileAsString());
                    safe->syncControlsFromProcessor();
                }
            });
    });

    // --- Persistent Bottom Progression Strip & Keyboard ---
    addAndMakeVisible(progStripLabel_);
    progStripLabel_.setFont(juce::FontOptions(11.0f, juce::Font::bold));
    progStripLabel_.setColour(juce::Label::textColourId, Palette::textMuted);

    addAndMakeVisible(bindProgBtn_);
    bindProgBtn_.setClickingTogglesState(true);
    bindProgBtn_.onClick = [this]() {
        bool on = bindProgBtn_.getToggleState();
        mutateState([on](harmonic::ProgressionState& st) {
            st.perfConfig.bindTarget = on ? harmonic::BindTarget::MainProgression : harmonic::BindTarget::Off;
        });
    };

    progDragPill_ = std::make_unique<MidiDragPill>("Drag Prog .mid", [this](const juce::File& f) {
        return processor_.exportProgressionToMidiFile(f);
    });
    addAndMakeVisible(*progDragPill_);

    addAndMakeVisible(progSlotsContainer_);
    addAndMakeVisible(keyboardStrip_);

    syncControlsFromProcessor();
    updateActiveTabVisibility();
    setResizable(true, true);
    setResizeLimits(960, 640, 1600, 1020);
    setSize(1140, 730);
    startTimerHz(30);
}

Mux76MidiAssistantEditor::~Mux76MidiAssistantEditor() {
    stopTimer();
    setLookAndFeel(nullptr);
}

void Mux76MidiAssistantEditor::mutateState(const std::function<void(harmonic::ProgressionState&)>& fn) {
    auto st = processor_.getProgressionStateCopy();
    fn(st);
    processor_.setProgressionState(st);
    syncControlsFromProcessor();
}

void Mux76MidiAssistantEditor::setSelectedChord(const harmonic::Chord& ch, int progSlotIndex) {
    selectedChord_ = ch;
    if (progSlotIndex >= 0) selectedProgSlot_ = progSlotIndex;
    rebuildSuggestions();
    rebuildProgressionStrip();
}

void Mux76MidiAssistantEditor::syncControlsFromProcessor() {
    auto st = processor_.getProgressionStateCopy();
    lastRevision_ = processor_.getStateRevision();

    playBtn_.setToggleState(processor_.isPlaying(), juce::dontSendNotification);
    loopBtn_.setToggleState(processor_.isLoopEnabled(), juce::dontSendNotification);
    dawSyncBtn_.setToggleState(processor_.isDawSyncEnabled(), juce::dontSendNotification);
    synthPresetBox_.setSelectedId(static_cast<int>(processor_.getSynthPreset()) + 1, juce::dontSendNotification);
    cutoffSlider_.setValue(processor_.getSynthCutoff(), juce::dontSendNotification);
    gainSlider_.setValue(processor_.getSynthGain(), juce::dontSendNotification);

    rootBox_.setSelectedId(static_cast<int>(st.activeScale.root) + 1, juce::dontSendNotification);
    const auto& defs = harmonic::ScaleCatalog::definitions();
    for (size_t i = 0; i < defs.size(); ++i) {
        if (defs[i].id == st.activeScale.definitionId) {
            scaleBox_.setSelectedId(static_cast<int>(i + 1), juce::dontSendNotification);
            break;
        }
    }
    colorBox_.setSelectedId(static_cast<int>(st.activeColor) + 1, juce::dontSendNotification);
    octaveBox_.setSelectedId(st.scaleOctave, juce::dontSendNotification);
    scaleMoodLabel_.setText("Mood: " + st.activeScale.mood + "  |  " + st.activeScale.displayName(), juce::dontSendNotification);

    bindScaleBtn_.setToggleState(st.perfConfig.bindTarget == harmonic::BindTarget::CurrentScale, juce::dontSendNotification);
    bindProgBtn_.setToggleState(st.perfConfig.bindTarget == harmonic::BindTarget::MainProgression, juce::dontSendNotification);

    voicingBox_.setSelectedId(static_cast<int>(st.perfConfig.voicingProfile) + 1, juce::dontSendNotification);
    motionModeBox_.setSelectedId(static_cast<int>(st.perfConfig.motionMode) + 1, juce::dontSendNotification);
    motionRateBox_.setSelectedId(static_cast<int>(st.perfConfig.motionRate) + 1, juce::dontSendNotification);
    humanizeSlider_.setValue(static_cast<double>(st.perfConfig.humanizeAmount) * 100.0, juce::dontSendNotification);
    keysLockBox_.setSelectedId(static_cast<int>(st.perfConfig.keysLockMode) + 1, juce::dontSendNotification);
    bindTargetBox_.setSelectedId(static_cast<int>(st.perfConfig.bindTarget) + 1, juce::dontSendNotification);
    bindLayoutBox_.setSelectedId(static_cast<int>(st.perfConfig.bindLayout) + 1, juce::dontSendNotification);
    bindStartBox_.setSelectedId(static_cast<int>(st.perfConfig.bindStartMidiNote), juce::dontSendNotification);
    keyswitchesToggle_.setToggleState(st.perfConfig.keyswitchesEnabled, juce::dontSendNotification);
    transposeSlider_.setValue(st.perfConfig.globalTransposeSemitones, juce::dontSendNotification);

    circleOfFifths_.setActiveKey(st.activeScale.root, st.activeScale.definitionId == "minor");
    keyboardStrip_.updateOverlay(st);

    if (selectedProgSlot_ >= 0 && static_cast<size_t>(selectedProgSlot_) < st.slots.size()) {
        selectedChord_ = st.slots[static_cast<size_t>(selectedProgSlot_)].chord;
        const auto& sl = st.slots[static_cast<size_t>(selectedProgSlot_)];
        slotEditLabel_.setText("Slot #" + juce::String(selectedProgSlot_ + 1) + ": " + sl.chord.symbol()
                               + " (Inv " + juce::String(sl.inversion) + ")", juce::dontSendNotification);
        slotDurationBox_.setSelectedId(static_cast<int>(sl.durationBeats), juce::dontSendNotification);
    } else if (!st.slots.empty()) {
        selectedProgSlot_ = 0;
        selectedChord_ = st.slots.front().chord;
    } else {
        slotEditLabel_.setText("No progression slot selected", juce::dontSendNotification);
    }

    rebuildScaleChords();
    rebuildProgressionStrip();
    rebuildSuggestions();
    rebuildDetectedChordsUi();
    resized();
}

void Mux76MidiAssistantEditor::rebuildScaleChords() {
    auto st = processor_.getProgressionStateCopy();
    auto chords = st.activeScale.diatonicChords(st.activeColor);
    scaleChordPads_.clear();
    scaleChordsContainer_.removeAllChildren();

    for (size_t i = 0; i < chords.size(); ++i) {
        auto pad = std::make_unique<ChordPadButton>(
            chords[i], st.activeScale.romanNumeral(i, chords[i]), Palette::cyan, true);
        pad->onAuditionDown = [this](const harmonic::Chord& c) { processor_.triggerUiChordAudition(c); };
        pad->onAuditionUp = [this]() { processor_.releaseUiAudition(); };
        pad->onSelect = [this](const harmonic::Chord& c) { setSelectedChord(c, -1); };
        pad->onAddClicked = [this](const harmonic::Chord& c) {
            mutateState([c](harmonic::ProgressionState& s) {
                if (s.slots.size() < 16) s.slots.push_back({c, 4.0, 0, std::nullopt});
            });
        };
        scaleChordsContainer_.addAndMakeVisible(*pad);
        scaleChordPads_.push_back(std::move(pad));
    }
    resized();
}

void Mux76MidiAssistantEditor::rebuildProgressionStrip() {
    auto st = processor_.getProgressionStateCopy();
    const int playIdx = processor_.getPlayingSlotIndex();
    progPads_.clear();
    progSlotsContainer_.removeAllChildren();

    for (size_t i = 0; i < st.slots.size(); ++i) {
        const auto& sl = st.slots[i];
        juce::String sub = juce::String(static_cast<int>(sl.durationBeats)) + "b";
        if (sl.inversion != 0) sub += " inv" + juce::String(sl.inversion);
        auto pad = std::make_unique<ChordPadButton>(sl.chord, sub, Palette::amber, false);
        pad->setSelected(static_cast<int>(i) == selectedProgSlot_);
        pad->setPlaying(static_cast<int>(i) == playIdx);
        pad->onAuditionDown = [this, idx = static_cast<int>(i)](const harmonic::Chord&) {
            auto cur = processor_.getProgressionStateCopy();
            if (idx >= 0 && static_cast<size_t>(idx) < cur.slots.size()) {
                const auto& slot = cur.slots[static_cast<size_t>(idx)];
                auto notes = harmonic::VoiceLeading::voiceChord(
                    slot.chord, cur.perfConfig.voicingProfile, cur.activeScale.root, cur.scaleOctave);
                if (slot.inversion != 0) notes = harmonic::VoiceLeading::invertNotes(notes, slot.inversion);
                for (auto& n : notes) n = harmonic::clampMidiNote(static_cast<int>(n) + cur.perfConfig.globalTransposeSemitones);
                processor_.triggerUiNotesAudition(notes, 100);
            }
        };
        pad->onAuditionUp = [this]() { processor_.releaseUiAudition(); };
        pad->onSelect = [this, idx = static_cast<int>(i)](const harmonic::Chord& c) {
            selectedProgSlot_ = idx;
            setSelectedChord(c, idx);
            syncControlsFromProcessor();
        };
        progSlotsContainer_.addAndMakeVisible(*pad);
        progPads_.push_back(std::move(pad));
    }
    resized();
}

void Mux76MidiAssistantEditor::rebuildSuggestions() {
    auto st = processor_.getProgressionStateCopy();
    suggestContextLabel_.setText("Suggestions from: " + selectedChord_.symbol() + "  (in " + st.activeScale.displayName() + ")",
                                 juce::dontSendNotification);

    auto allSugs = harmonic::ModulationEngine::suggestNextChords(st.activeScale, selectedChord_, st.activeColor);
    const int filterId = suggestFilterBox_.getSelectedId();

    suggestPads_.clear();
    suggestContainer_.removeAllChildren();

    int added = 0;
    for (const auto& sug : allSugs) {
        if (filterId == 2 && sug.category != harmonic::SuggestionCategory::Diatonic) continue;
        if (filterId == 3 && sug.category != harmonic::SuggestionCategory::Borrowed) continue;
        if (filterId == 4 && sug.category != harmonic::SuggestionCategory::Adventurous) continue;
        if (added >= 12) break;

        juce::Colour accent = Palette::emerald;
        if (sug.category == harmonic::SuggestionCategory::Borrowed) accent = Palette::violet;
        else if (sug.category == harmonic::SuggestionCategory::Adventurous) accent = Palette::rose;

        auto pad = std::make_unique<ChordPadButton>(sug.chord, sug.rationale, accent, true);
        pad->onAuditionDown = [this](const harmonic::Chord& c) { processor_.triggerUiChordAudition(c); };
        pad->onAuditionUp = [this]() { processor_.releaseUiAudition(); };
        pad->onAddClicked = [this](const harmonic::Chord& c) {
            mutateState([c](harmonic::ProgressionState& s) {
                if (s.slots.size() < 16) s.slots.push_back({c, 4.0, 0, std::nullopt});
            });
        };
        suggestContainer_.addAndMakeVisible(*pad);
        suggestPads_.push_back(std::move(pad));
        ++added;
    }

    // Neo-Riemannian & Chromatic Mediants
    neoPads_.clear();
    neoContainer_.removeAllChildren();
    auto nr = harmonic::ModulationEngine::neoRiemannian(selectedChord_);
    auto med = harmonic::ModulationEngine::chromaticMediants(selectedChord_);

    std::vector<std::pair<harmonic::Chord, juce::String>> items = {
        {nr.parallel, "NR: P (Parallel)"},
        {nr.leadingTone, "NR: L (Leading)"},
        {nr.relative, "NR: R (Relative)"},
        {nr.slide, "NR: Slide"},
        {nr.hexatonicPole, "NR: HexPole"},
        {med.lowerMajorThirdMaj, "Mediant -M3"},
        {med.upperMinorThirdMaj, "Mediant +m3"},
        {med.upperMajorThirdMaj, "Mediant +M3"}
    };

    for (const auto& [ch, lbl] : items) {
        auto pad = std::make_unique<ChordPadButton>(ch, lbl, Palette::violet, true);
        pad->onAuditionDown = [this](const harmonic::Chord& c) { processor_.triggerUiChordAudition(c); };
        pad->onAuditionUp = [this]() { processor_.releaseUiAudition(); };
        pad->onAddClicked = [this](const harmonic::Chord& c) {
            mutateState([c](harmonic::ProgressionState& s) {
                if (s.slots.size() < 16) s.slots.push_back({c, 4.0, 0, std::nullopt});
            });
        };
        neoContainer_.addAndMakeVisible(*pad);
        neoPads_.push_back(std::move(pad));
    }
    resized();
}

void Mux76MidiAssistantEditor::rebuildDetectedChordsUi() {
    auto det = processor_.getDetectedChords();
    lastDetectedCount_ = det.size();

    detectedChordPads_.clear();
    detectedChordsContainer_.removeAllChildren();

    if (det.empty()) {
        detectStatusLabel_.setText("Press 'Detect MIDI' and play chords on your controller/DAW, or import a .mid file.",
                                   juce::dontSendNotification);
    } else {
        auto ranked = harmonic::ScaleCatalog::rankScales({}, det);
        juce::String topScales = "Top scales: ";
        for (size_t i = 0; i < std::min<size_t>(3, ranked.size()); ++i) {
            if (i > 0) topScales += "  |  ";
            topScales += juce::String(ranked[i].scale.displayName()) + " (" + juce::String(ranked[i].chordMatchCount) + "/" + juce::String(det.size()) + ")";
        }
        detectStatusLabel_.setText(topScales, juce::dontSendNotification);

        size_t startIdx = det.size() > 8 ? det.size() - 8 : 0;
        for (size_t i = startIdx; i < det.size(); ++i) {
            auto pad = std::make_unique<ChordPadButton>(det[i], "Detected #" + juce::String(i + 1), Palette::emerald, true);
            pad->onAuditionDown = [this](const harmonic::Chord& c) { processor_.triggerUiChordAudition(c); };
            pad->onAuditionUp = [this]() { processor_.releaseUiAudition(); };
            pad->onAddClicked = [this](const harmonic::Chord& c) {
                mutateState([c](harmonic::ProgressionState& s) {
                    if (s.slots.size() < 16) s.slots.push_back({c, 4.0, 0, std::nullopt});
                });
            };
            detectedChordsContainer_.addAndMakeVisible(*pad);
            detectedChordPads_.push_back(std::move(pad));
        }
    }
    resized();
}

void Mux76MidiAssistantEditor::updateActiveTabVisibility() {
    browsePanel_.setVisible(activeTab_ == 0);
    createPanel_.setVisible(activeTab_ == 1);
    arrangePanel_.setVisible(activeTab_ == 2);
    repaint();
}

void Mux76MidiAssistantEditor::timerCallback() {
    bpmLabel_.setText(juce::String(processor_.getCurrentBpm(), 1) + " BPM", juce::dontSendNotification);
    playBtn_.setToggleState(processor_.isPlaying(), juce::dontSendNotification);
    playBtn_.setButtonText(processor_.isPlaying() ? "Stop" : "Play");

    if (processor_.getStateRevision() != lastRevision_) {
        syncControlsFromProcessor();
    }

    const int curPlaySlot = processor_.getPlayingSlotIndex();
    if (curPlaySlot != lastPlayingSlot_) {
        lastPlayingSlot_ = curPlaySlot;
        for (size_t i = 0; i < progPads_.size(); ++i) {
            progPads_[i]->setPlaying(static_cast<int>(i) == curPlaySlot);
        }
    }

    auto det = processor_.getDetectedChords();
    if (det.size() != lastDetectedCount_) {
        rebuildDetectedChordsUi();
    }

    keyboardStrip_.repaint();
}

void Mux76MidiAssistantEditor::paint(juce::Graphics& g) {
    g.fillAll(Palette::bgDark);

    // Header background
    auto header = getLocalBounds().removeFromTop(54);
    g.setColour(Palette::surface);
    g.fillRect(header);
    g.setColour(Palette::border);
    g.drawHorizontalLine(header.getBottom() - 1, 0.0f, static_cast<float>(getWidth()));

    // Brand mark
    g.setColour(Palette::cyan);
    g.setFont(juce::FontOptions(17.0f, juce::Font::bold));
    g.drawText("mux76", 14, 8, 70, 22, juce::Justification::centredLeft);
    g.setColour(Palette::textPrimary);
    g.setFont(juce::FontOptions(14.5f, juce::Font::bold));
    g.drawText("MIDI ASSISTANT", 76, 9, 145, 22, juce::Justification::centredLeft);
    g.setColour(Palette::textMuted);
    g.setFont(juce::FontOptions(10.5f, juce::Font::plain));
    g.drawText("v" MUX76_VERSION_STRING "  VST3", 14, 30, 160, 16, juce::Justification::centredLeft);

    // Bottom progression & keyboard container background
    auto bottomPanel = getLocalBounds().removeFromBottom(212);
    g.setColour(Palette::surface);
    g.fillRect(bottomPanel);
    g.setColour(Palette::border);
    g.drawHorizontalLine(bottomPanel.getY(), 0.0f, static_cast<float>(getWidth()));
}

void Mux76MidiAssistantEditor::resized() {
    if (getWidth() <= 0 || getHeight() <= 0) return;
    auto area = getLocalBounds();

    // 1. Header Bar (54 px)
    auto header = area.removeFromTop(54).reduced(10, 10);
    header.removeFromLeft(210); // brand area
    playBtn_.setBounds(header.removeFromLeft(62));
    header.removeFromLeft(5);
    loopBtn_.setBounds(header.removeFromLeft(54));
    header.removeFromLeft(5);
    dawSyncBtn_.setBounds(header.removeFromLeft(78));
    header.removeFromLeft(6);
    bpmLabel_.setBounds(header.removeFromLeft(76));
    header.removeFromLeft(8);

    captureBtn_.setBounds(header.removeFromLeft(96));
    header.removeFromLeft(5);
    if (captureDragPill_) captureDragPill_->setBounds(header.removeFromLeft(96));
    header.removeFromLeft(5);
    saveCapturedBtn_.setBounds(header.removeFromLeft(70));
    header.removeFromLeft(8);

    panicBtn_.setBounds(header.removeFromRight(58));
    header.removeFromRight(8);
    gainSlider_.setBounds(header.removeFromRight(72));
    gainLbl_.setBounds(header.removeFromRight(24));
    header.removeFromRight(6);
    cutoffSlider_.setBounds(header.removeFromRight(72));
    cutoffLbl_.setBounds(header.removeFromRight(32));
    header.removeFromRight(6);
    synthPresetBox_.setBounds(header.removeFromRight(124));

    // 2. Bottom Persistent Section (212 px): Progression Strip + Keyboard
    auto bottom = area.removeFromBottom(212).reduced(10, 8);
    auto progHeader = bottom.removeFromTop(26);
    progStripLabel_.setBounds(progHeader.removeFromLeft(150));
    bindProgBtn_.setBounds(progHeader.removeFromLeft(86));
    progHeader.removeFromLeft(8);
    if (progDragPill_) progDragPill_->setBounds(progHeader.removeFromLeft(110));

    bottom.removeFromTop(4);
    progSlotsContainer_.setBounds(bottom.removeFromTop(66));
    bottom.removeFromTop(6);
    keyboardStrip_.setBounds(bottom);

    // Layout progression pads horizontally
    if (!progPads_.empty()) {
        auto pr = progSlotsContainer_.getLocalBounds();
        int count = static_cast<int>(progPads_.size());
        int w = std::min(130, std::max(64, pr.getWidth() / std::max(1, count)));
        for (int i = 0; i < count; ++i) {
            progPads_[static_cast<size_t>(i)]->setBounds(i * w, 0, w - 4, pr.getHeight());
        }
    }

    // 3. Tab Bar (38 px)
    auto tabBar = area.removeFromTop(38).reduced(10, 5);
    tabBrowseBtn_.setBounds(tabBar.removeFromLeft(150));
    tabBar.removeFromLeft(6);
    tabCreateBtn_.setBounds(tabBar.removeFromLeft(150));
    tabBar.removeFromLeft(6);
    tabArrangeBtn_.setBounds(tabBar.removeFromLeft(150));

    // 4. Active Workspace Content
    auto content = area.reduced(10, 6);
    browsePanel_.setBounds(content);
    createPanel_.setBounds(content);
    arrangePanel_.setBounds(content);

    // --- Tab 0 Layout (Browse & Detect) ---
    {
        auto b = browsePanel_.getLocalBounds();
        auto topBar = b.removeFromTop(32);
        rootBox_.setBounds(topBar.removeFromLeft(74));
        topBar.removeFromLeft(6);
        scaleBox_.setBounds(topBar.removeFromLeft(195));
        topBar.removeFromLeft(6);
        colorBox_.setBounds(topBar.removeFromLeft(130));
        topBar.removeFromLeft(6);
        octaveBox_.setBounds(topBar.removeFromLeft(84));
        topBar.removeFromLeft(6);
        bindScaleBtn_.setBounds(topBar.removeFromLeft(90));
        topBar.removeFromLeft(10);
        scaleMoodLabel_.setBounds(topBar);

        b.removeFromTop(10);
        scaleChordsContainer_.setBounds(b.removeFromTop(110));
        if (!scaleChordPads_.empty()) {
            auto sr = scaleChordsContainer_.getLocalBounds();
            int n = static_cast<int>(scaleChordPads_.size());
            int w = sr.getWidth() / std::max(1, n);
            for (int i = 0; i < n; ++i) {
                scaleChordPads_[static_cast<size_t>(i)]->setBounds(i * w, 0, w - 6, sr.getHeight());
            }
        }

        b.removeFromTop(14);
        auto detBar = b.removeFromTop(30);
        detectRecBtn_.setBounds(detBar.removeFromLeft(116));
        detBar.removeFromLeft(6);
        detectImportBtn_.setBounds(detBar.removeFromLeft(94));
        detBar.removeFromLeft(6);
        detectClearBtn_.setBounds(detBar.removeFromLeft(64));
        detBar.removeFromLeft(6);
        detectApplyScaleBtn_.setBounds(detBar.removeFromLeft(118));
        detBar.removeFromLeft(6);
        detectAddAllBtn_.setBounds(detBar.removeFromLeft(116));
        detBar.removeFromLeft(10);
        detectStatusLabel_.setBounds(detBar);

        b.removeFromTop(8);
        detectedChordsContainer_.setBounds(b);
        if (!detectedChordPads_.empty()) {
            auto dr = detectedChordsContainer_.getLocalBounds();
            int n = static_cast<int>(detectedChordPads_.size());
            int w = std::min(145, dr.getWidth() / std::max(1, n));
            for (int i = 0; i < n; ++i) {
                detectedChordPads_[static_cast<size_t>(i)]->setBounds(i * w, 0, w - 6, std::min(90, dr.getHeight()));
            }
        }
    }

    // --- Tab 1 Layout (Create & Suggest) ---
    {
        auto c = createPanel_.getLocalBounds();
        auto left = c.removeFromLeft(std::min(340, c.getWidth() / 3));
        circleOfFifths_.setBounds(left);

        c.removeFromLeft(12);
        auto sugTop = c.removeFromTop(28);
        suggestContextLabel_.setBounds(sugTop.removeFromLeft(c.getWidth() - 230));
        suggestFilterBox_.setBounds(sugTop);

        c.removeFromTop(6);
        auto neoArea = c.removeFromBottom(102);
        neoLabel_.setBounds(neoArea.removeFromTop(22));
        neoContainer_.setBounds(neoArea);

        c.removeFromBottom(8);
        suggestContainer_.setBounds(c);

        // 2 rows of 6 suggestions
        if (!suggestPads_.empty()) {
            auto sr = suggestContainer_.getLocalBounds();
            int cols = 6;
            int rows = 2;
            int cw = sr.getWidth() / cols;
            int ch = sr.getHeight() / rows;
            for (size_t i = 0; i < suggestPads_.size(); ++i) {
                int r = static_cast<int>(i) / cols;
                int col = static_cast<int>(i) % cols;
                suggestPads_[i]->setBounds(col * cw, r * ch, cw - 5, ch - 5);
            }
        }
        // 1 row of 8 Neo-Riemannian & Mediants
        if (!neoPads_.empty()) {
            auto nr = neoContainer_.getLocalBounds();
            int n = static_cast<int>(neoPads_.size());
            int w = nr.getWidth() / std::max(1, n);
            for (int i = 0; i < n; ++i) {
                neoPads_[static_cast<size_t>(i)]->setBounds(i * w, 0, w - 5, nr.getHeight());
            }
        }
    }

    // --- Tab 2 Layout (Arrange & Motion) ---
    {
        auto a = arrangePanel_.getLocalBounds();
        auto row1 = a.removeFromTop(54);
        int colW = row1.getWidth() / 5;
        auto placeField = [](juce::Rectangle<int> cell, juce::Label& l, juce::Component& c) {
            cell = cell.reduced(4, 2);
            l.setBounds(cell.removeFromTop(18));
            c.setBounds(cell.removeFromTop(28));
        };
        placeField(row1.removeFromLeft(colW), lblVoicing_, voicingBox_);
        placeField(row1.removeFromLeft(colW), lblMotion_, motionModeBox_);
        placeField(row1.removeFromLeft(colW), lblRate_, motionRateBox_);
        placeField(row1.removeFromLeft(colW), lblHumanize_, humanizeSlider_);
        placeField(row1, lblKeysLock_, keysLockBox_);

        a.removeFromTop(10);
        auto row2 = a.removeFromTop(54);
        placeField(row2.removeFromLeft(colW), lblBindTarget_, bindTargetBox_);
        placeField(row2.removeFromLeft(colW), lblBindLayout_, bindLayoutBox_);
        placeField(row2.removeFromLeft(colW), lblBindStart_, bindStartBox_);
        placeField(row2.removeFromLeft(colW), lblTranspose_, transposeSlider_);
        keyswitchesToggle_.setBounds(row2.reduced(6, 14));

        a.removeFromTop(18);
        slotEditLabel_.setBounds(a.removeFromTop(24));
        a.removeFromTop(6);

        auto editRow = a.removeFromTop(32);
        slotDurationBox_.setBounds(editRow.removeFromLeft(155));
        editRow.removeFromLeft(6);
        slotInvDownBtn_.setBounds(editRow.removeFromLeft(56));
        editRow.removeFromLeft(4);
        slotInvUpBtn_.setBounds(editRow.removeFromLeft(56));
        editRow.removeFromLeft(8);
        slotMoveLeftBtn_.setBounds(editRow.removeFromLeft(68));
        editRow.removeFromLeft(4);
        slotMoveRightBtn_.setBounds(editRow.removeFromLeft(68));
        editRow.removeFromLeft(8);
        slotDupBtn_.setBounds(editRow.removeFromLeft(78));
        editRow.removeFromLeft(4);
        slotDelBtn_.setBounds(editRow.removeFromLeft(64));
        editRow.removeFromLeft(12);
        progClearBtn_.setBounds(editRow.removeFromLeft(84));

        a.removeFromTop(14);
        auto ioRow = a.removeFromTop(32);
        progExportMidiBtn_.setBounds(ioRow.removeFromLeft(112));
        ioRow.removeFromLeft(8);
        progSaveJsonBtn_.setBounds(ioRow.removeFromLeft(102));
        ioRow.removeFromLeft(8);
        progLoadJsonBtn_.setBounds(ioRow.removeFromLeft(102));
    }
}

} // namespace mux76
