#include "PluginProcessor.hpp"
#include "PluginEditor.hpp"
#include <algorithm>
#include <cmath>

namespace mux76 {

Mux76MidiAssistantProcessor::Mux76MidiAssistantProcessor()
    : AudioProcessor(BusesProperties()
                         .withOutput("Output", juce::AudioChannelSet::stereo(), true)) {
    progressionState_ = harmonic::ProgressionState::createDefault();
    compiledState_ = compileState(progressionState_);
    rtState_ = compiledState_;
}

std::shared_ptr<const Mux76MidiAssistantProcessor::CompiledState>
Mux76MidiAssistantProcessor::compileState(const harmonic::ProgressionState& st) const {
    auto cs = std::make_shared<CompiledState>();
    cs->source = st;
    cs->scaleChords = st.activeScale.diatonicChords(st.activeColor);

    std::vector<uint8_t> prevScaleNotes;
    for (const auto& ch : cs->scaleChords) {
        auto v = harmonic::VoiceLeading::voiceChord(
            ch, st.perfConfig.voicingProfile, st.activeScale.root, st.scaleOctave, prevScaleNotes);
        for (auto& n : v) {
            n = harmonic::clampMidiNote(static_cast<int>(n) + st.perfConfig.globalTransposeSemitones);
        }
        prevScaleNotes = v;
        cs->scaleVoicedChords.push_back(std::move(v));
    }

    double cursor = 0.0;
    std::vector<uint8_t> prevProgNotes;
    uint32_t seed = 1001u;
    for (const auto& slot : st.slots) {
        CompiledSlot cslot;
        cslot.chord = slot.chord;
        cslot.startBeat = cursor;
        cslot.durationBeats = std::max(0.5, slot.durationBeats);

        auto profile = slot.voicingOverride.value_or(st.perfConfig.voicingProfile);
        auto voiced = harmonic::VoiceLeading::voiceChord(
            slot.chord, profile, st.activeScale.root, st.scaleOctave, prevProgNotes);
        if (slot.inversion != 0) {
            voiced = harmonic::VoiceLeading::invertNotes(voiced, slot.inversion);
        }
        for (auto& n : voiced) {
            n = harmonic::clampMidiNote(static_cast<int>(n) + st.perfConfig.globalTransposeSemitones);
        }
        prevProgNotes = voiced;
        cslot.voicedNotes = voiced;
        cslot.motionEvents = harmonic::PerformanceEngine::generateMotionNotes(
            voiced, cslot.durationBeats, st.perfConfig.motionMode,
            st.perfConfig.motionRate, st.perfConfig.humanizeAmount, seed++);

        cursor += cslot.durationBeats;
        cs->compiledSlots.push_back(std::move(cslot));
    }
    cs->totalBeats = cursor;
    return cs;
}

void Mux76MidiAssistantProcessor::prepareToPlay(double sampleRate, int /*samplesPerBlock*/) {
    sampleRate_ = (sampleRate > 8000.0) ? sampleRate : 44100.0;
    synth_.prepare(sampleRate_);
    activeOutputRefCount_.fill(0);
    activeNotesLow_.store(0, std::memory_order_relaxed);
    activeNotesHigh_.store(0, std::memory_order_relaxed);
    for (auto& ht : heldTriggers_) ht.active = false;
    uiHeldCount_ = 0;
    internalBeatCursor_ = 0.0;
    prevBlockEndBeat_ = -1.0;
    wasPlaying_ = false;
}

void Mux76MidiAssistantProcessor::releaseResources() {
    synth_.reset();
}

bool Mux76MidiAssistantProcessor::isBusesLayoutSupported(const BusesLayout& layouts) const {
    const auto& mainOut = layouts.getMainOutputChannelSet();
    return mainOut == juce::AudioChannelSet::stereo() || mainOut == juce::AudioChannelSet::mono();
}

void Mux76MidiAssistantProcessor::emitNoteOn(juce::MidiBuffer& outMidi, int sampleOffset,
                                             uint8_t note, uint8_t velocity, double beatPos) {
    if (note > 127) return;
    if (activeOutputRefCount_[note] == 0) {
        outMidi.addEvent(juce::MidiMessage::noteOn(1, static_cast<int>(note), velocity), sampleOffset);
        synth_.noteOn(note, static_cast<float>(velocity) / 127.0f);
    }
    if (activeOutputRefCount_[note] < 250) {
        ++activeOutputRefCount_[note];
    }

    if (note < 64) {
        activeNotesLow_.fetch_or(uint64_t{1} << note, std::memory_order_relaxed);
    } else {
        activeNotesHigh_.fetch_or(uint64_t{1} << (note - 64), std::memory_order_relaxed);
    }

    if (captureMidiActive_.load(std::memory_order_relaxed)) {
        if (!captureHasOrigin_) {
            captureOriginBeat_ = beatPos;
            captureHasOrigin_ = true;
        }
        int s1, n1, s2, n2;
        captureFifo_.prepareToWrite(1, s1, n1, s2, n2);
        if (n1 >= 1) {
            captureRing_[static_cast<size_t>(s1)] = {std::max(0.0, beatPos - captureOriginBeat_), note, velocity, true};
            captureFifo_.finishedWrite(1);
        }
    }
}

void Mux76MidiAssistantProcessor::emitNoteOff(juce::MidiBuffer& outMidi, int sampleOffset,
                                              uint8_t note, double beatPos) {
    if (note > 127) return;
    if (activeOutputRefCount_[note] > 0) {
        --activeOutputRefCount_[note];
        if (activeOutputRefCount_[note] == 0) {
            outMidi.addEvent(juce::MidiMessage::noteOff(1, static_cast<int>(note)), sampleOffset);
            synth_.noteOff(note);
            if (note < 64) {
                activeNotesLow_.fetch_and(~(uint64_t{1} << note), std::memory_order_relaxed);
            } else {
                activeNotesHigh_.fetch_and(~(uint64_t{1} << (note - 64)), std::memory_order_relaxed);
            }
            if (captureMidiActive_.load(std::memory_order_relaxed) && captureHasOrigin_) {
                int s1, n1, s2, n2;
                captureFifo_.prepareToWrite(1, s1, n1, s2, n2);
                if (n1 >= 1) {
                    captureRing_[static_cast<size_t>(s1)] = {std::max(0.0, beatPos - captureOriginBeat_), note, 0, false};
                    captureFifo_.finishedWrite(1);
                }
            }
        }
    }
}

void Mux76MidiAssistantProcessor::flushAllActiveNotes(juce::MidiBuffer& outMidi, int sampleOffset, double beatPos) {
    for (uint8_t n = 0; n < 128; ++n) {
        while (activeOutputRefCount_[n] > 0) {
            emitNoteOff(outMidi, sampleOffset, n, beatPos);
        }
    }
    outMidi.addEvent(juce::MidiMessage::allNotesOff(1), sampleOffset);
    synth_.allNotesOff();
    for (auto& ht : heldTriggers_) ht.active = false;
    uiHeldCount_ = 0;
}

void Mux76MidiAssistantProcessor::pushDetectedChordFromRt(const harmonic::Chord& chord) {
    // Non-blocking try_lock on audio thread to avoid priority inversion
    if (detectedMutex_.try_lock()) {
        if (detectedChords_.empty() || !(detectedChords_.back() == chord)) {
            if (detectedChords_.size() >= 64) {
                detectedChords_.erase(detectedChords_.begin());
            }
            detectedChords_.push_back(chord);
        }
        detectedMutex_.unlock();
    }
}

void Mux76MidiAssistantProcessor::processBlock(juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages) {
    juce::ScopedNoDenormals noDenormals;
    const int numSamples = buffer.getNumSamples();
    buffer.clear();

    // Grab current immutable compiled state without blocking
    std::shared_ptr<const CompiledState> state;
    {
        const juce::SpinLock::ScopedTryLockType tryLock(rtSwapLock_);
        if (tryLock.isLocked()) {
            state = rtState_;
        }
    }
    if (!state) return;

    // Update synth parameters
    synth_.setPreset(static_cast<PreviewSynthPreset>(synthPreset_.load(std::memory_order_relaxed)));
    synth_.setGain(synthGain_.load(std::memory_order_relaxed));
    synth_.setCutoffNormalized(synthCutoff_.load(std::memory_order_relaxed));

    // Determine transport timing (DAW Sync vs Internal Clock)
    double bpm = manualBpm_.load(std::memory_order_relaxed);
    bool playing = internalPlaying_.load(std::memory_order_relaxed);
    double blockStartBeat = internalBeatCursor_;

    if (dawSyncEnabled_.load(std::memory_order_relaxed)) {
        if (auto* ph = getPlayHead()) {
            if (auto pos = ph->getPosition()) {
                if (auto hostBpm = pos->getBpm()) {
                    if (*hostBpm >= 20.0 && *hostBpm <= 300.0) bpm = *hostBpm;
                }
                if (pos->getIsPlaying()) {
                    playing = true;
                    if (auto ppq = pos->getPpqPosition()) {
                        blockStartBeat = std::max(0.0, *ppq);
                    }
                } else {
                    playing = internalPlaying_.load(std::memory_order_relaxed);
                }
            }
        }
    }

    const double beatsPerSample = (bpm / 60.0) / sampleRate_;
    const double blockBeats = static_cast<double>(numSamples) * beatsPerSample;
    currentBpmTelemetry_.store(bpm, std::memory_order_relaxed);
    isPlayingTelemetry_.store(playing, std::memory_order_relaxed);

    juce::MidiBuffer outMidi;

    // Handle MIDI Panic immediately
    if (panicRequested_.exchange(false, std::memory_order_acq_rel)) {
        flushAllActiveNotes(outMidi, 0, blockStartBeat);
    }

    // 1. Drain UI Audition Commands
    {
        int s1, n1, s2, n2;
        auditionFifo_.prepareToRead(auditionFifo_.getNumReady(), s1, n1, s2, n2);
        auto processAudition = [&](const UiAuditionCommand& cmd) {
            // Release previous UI audition notes first
            for (uint8_t i = 0; i < uiHeldCount_; ++i) {
                emitNoteOff(outMidi, 0, uiHeldNotes_[i], blockStartBeat);
            }
            uiHeldCount_ = 0;
            if (cmd.isNoteOn) {
                for (uint8_t i = 0; i < cmd.noteCount && i < 12; ++i) {
                    uiHeldNotes_[uiHeldCount_++] = cmd.notes[i];
                    emitNoteOn(outMidi, 0, cmd.notes[i], cmd.velocity, blockStartBeat);
                }
            }
        };
        for (int i = 0; i < n1; ++i) processAudition(auditionBuffer_[static_cast<size_t>(s1 + i)]);
        for (int i = 0; i < n2; ++i) processAudition(auditionBuffer_[static_cast<size_t>(s2 + i)]);
        auditionFifo_.finishedRead(n1 + n2);
    }

    // 2. Process Incoming MIDI Events (Detect MIDI, Keyswitches, Chord Binding, Keys Lock)
    const auto& perfCfg = state->source.perfConfig;
    const bool detectOn = detectMidiActive_.load(std::memory_order_relaxed);

    for (const auto metadata : midiMessages) {
        const auto msg = metadata.getMessage();
        const int samplePos = std::clamp(metadata.samplePosition, 0, std::max(0, numSamples - 1));
        const double eventBeat = blockStartBeat + static_cast<double>(samplePos) * beatsPerSample;

        if (msg.isNoteOn()) {
            const uint8_t inNote = static_cast<uint8_t>(msg.getNoteNumber());
            const uint8_t vel = static_cast<uint8_t>(std::clamp(static_cast<int>(msg.getVelocity()), 1, 127));

            // Live Detect MIDI capture
            if (detectOn) {
                detectHeldNotes_[inNote] = true;
                detectSamplesSinceLastChange_ = 0;
                detectPendingCommit_ = true;
            }

            // Keyswitch check (C1..G1 -> live VoicingProfile switch)
            if (auto ks = harmonic::PerformanceEngine::matchKeyswitch(inNote, perfCfg)) {
                rtVoicingOverride_.store(static_cast<int>(*ks), std::memory_order_relaxed);
                continue;
            }

            // Chord Bind check
            size_t bindCount = 0;
            if (perfCfg.bindTarget == harmonic::BindTarget::MainProgression) {
                bindCount = state->compiledSlots.size();
            } else if (perfCfg.bindTarget == harmonic::BindTarget::CurrentScale) {
                bindCount = state->scaleVoicedChords.size();
            }

            if (auto slotIdx = harmonic::PerformanceEngine::mapNoteToBoundSlot(
                    inNote, bindCount, perfCfg, state->source.activeScale)) {
                // Release any previous held trigger on same key
                auto& ht = heldTriggers_[inNote];
                if (ht.active) {
                    for (uint8_t i = 0; i < ht.count; ++i) emitNoteOff(outMidi, samplePos, ht.emittedNotes[i], eventBeat);
                    ht.active = false;
                }

                const harmonic::Chord* triggeredChord = nullptr;
                std::vector<uint8_t> notesToPlay;
                int ksOverride = rtVoicingOverride_.load(std::memory_order_relaxed);

                if (perfCfg.bindTarget == harmonic::BindTarget::MainProgression) {
                    triggeredChord = &state->compiledSlots[*slotIdx].chord;
                    if (ksOverride >= 0) {
                        notesToPlay = harmonic::VoiceLeading::voiceChord(
                            *triggeredChord, static_cast<harmonic::VoicingProfile>(ksOverride),
                            state->source.activeScale.root, state->source.scaleOctave);
                    } else {
                        notesToPlay = state->compiledSlots[*slotIdx].voicedNotes;
                    }
                } else {
                    triggeredChord = &state->scaleChords[*slotIdx];
                    if (ksOverride >= 0) {
                        notesToPlay = harmonic::VoiceLeading::voiceChord(
                            *triggeredChord, static_cast<harmonic::VoicingProfile>(ksOverride),
                            state->source.activeScale.root, state->source.scaleOctave);
                    } else {
                        notesToPlay = state->scaleVoicedChords[*slotIdx];
                    }
                }

                if (triggeredChord) rtLastPlayedChord_ = *triggeredChord;
                ht.active = true;
                ht.count = 0;
                for (uint8_t n : notesToPlay) {
                    if (ht.count < 12) {
                        ht.emittedNotes[ht.count++] = n;
                        emitNoteOn(outMidi, samplePos, n, vel, eventBeat);
                    }
                }
                continue;
            }

            // Keys Lock for non-bound notes
            auto mapped = harmonic::PerformanceEngine::applyKeysLock(
                inNote, perfCfg, state->source.activeScale, rtLastPlayedChord_);
            if (mapped.has_value()) {
                auto& ht = heldTriggers_[inNote];
                if (ht.active) {
                    for (uint8_t i = 0; i < ht.count; ++i) emitNoteOff(outMidi, samplePos, ht.emittedNotes[i], eventBeat);
                }
                ht.active = true;
                ht.count = 1;
                ht.emittedNotes[0] = *mapped;
                emitNoteOn(outMidi, samplePos, *mapped, vel, eventBeat);
            }
        } else if (msg.isNoteOff()) {
            const uint8_t inNote = static_cast<uint8_t>(msg.getNoteNumber());
            if (detectOn) {
                detectHeldNotes_[inNote] = false;
            }
            auto& ht = heldTriggers_[inNote];
            if (ht.active) {
                for (uint8_t i = 0; i < ht.count; ++i) {
                    emitNoteOff(outMidi, samplePos, ht.emittedNotes[i], eventBeat);
                }
                ht.active = false;
                ht.count = 0;
            }
        } else if (msg.isAllNotesOff() || msg.isAllSoundOff()) {
            flushAllActiveNotes(outMidi, samplePos, eventBeat);
        } else {
            // Pass through CC, PitchBend, Sustain Pedal, etc.
            outMidi.addEvent(msg, samplePos);
        }
    }

    // Live Detect MIDI chord commit after brief 35ms debounce
    if (detectOn && detectPendingCommit_) {
        detectSamplesSinceLastChange_ += static_cast<uint64_t>(numSamples);
        if (detectSamplesSinceLastChange_ >= static_cast<uint64_t>(sampleRate_ * 0.035)) {
            std::vector<uint8_t> held;
            held.reserve(12);
            for (uint8_t n = 0; n < 128; ++n) {
                if (detectHeldNotes_[n]) held.push_back(n);
            }
            if (held.size() >= 2) {
                if (auto det = harmonic::ChordTheory::detectChord(held)) {
                    pushDetectedChordFromRt(det->chord);
                }
            }
            detectPendingCommit_ = false;
        }
    }

    // 3. Main Progression Sequencer + Motion Playback
    if (playing && state->totalBeats > 0.0 && !state->compiledSlots.empty()) {
        const double total = state->totalBeats;
        const bool loop = loopEnabled_.load(std::memory_order_relaxed);
        double curBeat = blockStartBeat;
        double endBeat = curBeat + blockBeats;

        if (!loop && curBeat >= total) {
            internalPlaying_.store(false, std::memory_order_relaxed);
            flushAllActiveNotes(outMidi, 0, curBeat);
            playingSlotTelemetry_.store(-1, std::memory_order_relaxed);
        } else {
            double wrappedStart = loop ? std::fmod(curBeat, total) : curBeat;
            if (wrappedStart < 0.0) wrappedStart += total;
            double wrappedEnd = wrappedStart + blockBeats;

            // Detect which slot is currently active for UI highlight
            int currentSlotIdx = -1;
            for (size_t si = 0; si < state->compiledSlots.size(); ++si) {
                const auto& cs = state->compiledSlots[si];
                if (wrappedStart >= cs.startBeat && wrappedStart < cs.startBeat + cs.durationBeats) {
                    currentSlotIdx = static_cast<int>(si);
                    rtLastPlayedChord_ = cs.chord;
                    break;
                }
            }
            playingSlotTelemetry_.store(currentSlotIdx, std::memory_order_relaxed);

            // Schedule note-on and note-off events falling inside [wrappedStart, wrappedEnd)
            auto scheduleWindow = [&](double wStart, double wEnd, double beatBaseOffset) {
                for (const auto& cs : state->compiledSlots) {
                    for (const auto& ev : cs.motionEvents) {
                        const double evOn = cs.startBeat + ev.offsetBeats;
                        const double evOff = evOn + ev.durationBeats;

                        if (evOn >= wStart && evOn < wEnd) {
                            int samp = std::clamp(
                                static_cast<int>((evOn - wStart + beatBaseOffset) / beatsPerSample),
                                0, std::max(0, numSamples - 1));
                            uint8_t vel = static_cast<uint8_t>(std::clamp(static_cast<int>(ev.velocityScale * 110.0f), 1, 127));
                            emitNoteOn(outMidi, samp, ev.midiNote, vel, curBeat + (evOn - wStart + beatBaseOffset));
                        }
                        if (evOff >= wStart && evOff < wEnd) {
                            int samp = std::clamp(
                                static_cast<int>((evOff - wStart + beatBaseOffset) / beatsPerSample),
                                0, std::max(0, numSamples - 1));
                            emitNoteOff(outMidi, samp, ev.midiNote, curBeat + (evOff - wStart + beatBaseOffset));
                        }
                    }
                }
            };

            if (loop && wrappedEnd >= total) {
                scheduleWindow(wrappedStart, total, 0.0);
                scheduleWindow(0.0, wrappedEnd - total, total - wrappedStart);
            } else {
                scheduleWindow(wrappedStart, std::min(wrappedEnd, total), 0.0);
            }

            internalBeatCursor_ = loop ? std::fmod(endBeat, total) : endBeat;
            prevBlockEndBeat_ = endBeat;
        }
        wasPlaying_ = true;
    } else {
        if (wasPlaying_) {
            flushAllActiveNotes(outMidi, 0, blockStartBeat);
            wasPlaying_ = false;
            playingSlotTelemetry_.store(-1, std::memory_order_relaxed);
        }
        internalBeatCursor_ += blockBeats;
    }

    // 4. Render Internal Preview Synth Audio
    auto* left = buffer.getWritePointer(0);
    auto* right = (buffer.getNumChannels() > 1) ? buffer.getWritePointer(1) : nullptr;
    float peak = 0.0f;

    for (int i = 0; i < numSamples; ++i) {
        float l = 0.0f, r = 0.0f;
        synth_.renderSample(l, r);
        left[i] = l;
        if (right) right[i] = r;
        peak = std::max(peak, std::max(std::abs(l), std::abs(r)));
    }
    outputPeak_.store(peak, std::memory_order_relaxed);

    // Replace outgoing MIDI buffer with generated + passed-through MIDI
    midiMessages.swapWith(outMidi);
}

// --- Thread-safe State API ---

harmonic::ProgressionState Mux76MidiAssistantProcessor::getProgressionStateCopy() const {
    std::lock_guard<std::mutex> lock(stateMutex_);
    return progressionState_;
}

void Mux76MidiAssistantProcessor::setProgressionState(const harmonic::ProgressionState& newState) {
    auto compiled = compileState(newState);
    {
        std::lock_guard<std::mutex> lock(stateMutex_);
        progressionState_ = newState;
        compiledState_ = compiled;
    }
    {
        const juce::SpinLock::ScopedLockType rtLock(rtSwapLock_);
        rtState_ = compiled;
    }
    rtVoicingOverride_.store(-1, std::memory_order_relaxed);
    stateRevision_.fetch_add(1, std::memory_order_release);
}

void Mux76MidiAssistantProcessor::setInternalPlaying(bool playing) {
    if (playing && !internalPlaying_.load(std::memory_order_relaxed)) {
        internalBeatCursor_ = 0.0;
    }
    internalPlaying_.store(playing, std::memory_order_relaxed);
}

void Mux76MidiAssistantProcessor::triggerUiChordAudition(const harmonic::Chord& chord, uint8_t velocity) {
    auto st = getProgressionStateCopy();
    auto notes = harmonic::VoiceLeading::voiceChord(
        chord, st.perfConfig.voicingProfile, st.activeScale.root, st.scaleOctave);
    for (auto& n : notes) {
        n = harmonic::clampMidiNote(static_cast<int>(n) + st.perfConfig.globalTransposeSemitones);
    }
    triggerUiNotesAudition(notes, velocity);
}

void Mux76MidiAssistantProcessor::triggerUiNotesAudition(const std::vector<uint8_t>& notes, uint8_t velocity) {
    UiAuditionCommand cmd;
    cmd.isNoteOn = !notes.empty();
    cmd.velocity = velocity;
    cmd.noteCount = static_cast<uint8_t>(std::min<size_t>(notes.size(), 12));
    for (uint8_t i = 0; i < cmd.noteCount; ++i) cmd.notes[i] = notes[i];

    int s1, n1, s2, n2;
    auditionFifo_.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 >= 1) {
        auditionBuffer_[static_cast<size_t>(s1)] = cmd;
        auditionFifo_.finishedWrite(1);
    }
}

void Mux76MidiAssistantProcessor::releaseUiAudition() {
    UiAuditionCommand cmd;
    cmd.isNoteOn = false;
    cmd.noteCount = 0;
    int s1, n1, s2, n2;
    auditionFifo_.prepareToWrite(1, s1, n1, s2, n2);
    if (n1 >= 1) {
        auditionBuffer_[static_cast<size_t>(s1)] = cmd;
        auditionFifo_.finishedWrite(1);
    }
}

void Mux76MidiAssistantProcessor::setDetectMidiActive(bool active) {
    detectHeldNotes_.fill(false);
    detectPendingCommit_ = false;
    detectMidiActive_.store(active, std::memory_order_relaxed);
}

std::vector<harmonic::Chord> Mux76MidiAssistantProcessor::getDetectedChords() const {
    std::lock_guard<std::mutex> lock(detectedMutex_);
    return detectedChords_;
}

void Mux76MidiAssistantProcessor::clearDetectedChords() {
    std::lock_guard<std::mutex> lock(detectedMutex_);
    detectedChords_.clear();
}

bool Mux76MidiAssistantProcessor::importMidiFileForDetection(const juce::File& midiFile) {
    juce::FileInputStream fis(midiFile);
    if (!fis.openedOk()) return false;

    juce::MidiFile mf;
    if (!mf.readFrom(fis)) return false;
    mf.convertTimestampTicksToSeconds();

    // Merge all tracks into chronological note-on clusters (100ms window)
    juce::MidiMessageSequence merged;
    for (int t = 0; t < mf.getNumTracks(); ++t) {
        if (const auto* trk = mf.getTrack(t)) {
            merged.addSequence(*trk, 0.0);
        }
    }
    merged.sort();

    std::vector<harmonic::Chord> found;
    std::vector<uint8_t> cluster;
    double clusterStart = -1.0;

    auto flushCluster = [&]() {
        if (cluster.size() >= 2) {
            if (auto det = harmonic::ChordTheory::detectChord(cluster)) {
                if (found.empty() || !(found.back() == det->chord)) {
                    found.push_back(det->chord);
                }
            }
        }
        cluster.clear();
    };

    for (int i = 0; i < merged.getNumEvents(); ++i) {
        const auto& m = merged.getEventPointer(i)->message;
        if (!m.isNoteOn()) continue;
        double ts = m.getTimeStamp();
        if (clusterStart < 0.0 || (ts - clusterStart) <= 0.10) {
            if (clusterStart < 0.0) clusterStart = ts;
            cluster.push_back(static_cast<uint8_t>(m.getNoteNumber()));
        } else {
            flushCluster();
            clusterStart = ts;
            cluster.push_back(static_cast<uint8_t>(m.getNoteNumber()));
        }
    }
    flushCluster();

    if (found.empty()) return false;
    {
        std::lock_guard<std::mutex> lock(detectedMutex_);
        detectedChords_ = std::move(found);
    }
    return true;
}

void Mux76MidiAssistantProcessor::setCaptureMidiActive(bool active) {
    if (active) {
        drainCaptureFifo();
        std::lock_guard<std::mutex> lock(captureStorageMutex_);
        capturedEvents_.clear();
        captureHasOrigin_ = false;
    } else {
        captureMidiActive_.store(false, std::memory_order_relaxed);
        drainCaptureFifo();
        return;
    }
    captureMidiActive_.store(true, std::memory_order_relaxed);
}

void Mux76MidiAssistantProcessor::drainCaptureFifo() const {
    int s1, n1, s2, n2;
    captureFifo_.prepareToRead(captureFifo_.getNumReady(), s1, n1, s2, n2);
    if (n1 + n2 > 0) {
        std::lock_guard<std::mutex> lock(captureStorageMutex_);
        for (int i = 0; i < n1; ++i) capturedEvents_.push_back(captureRing_[static_cast<size_t>(s1 + i)]);
        for (int i = 0; i < n2; ++i) capturedEvents_.push_back(captureRing_[static_cast<size_t>(s2 + i)]);
    }
    captureFifo_.finishedRead(n1 + n2);
}

size_t Mux76MidiAssistantProcessor::getCapturedEventCount() const {
    drainCaptureFifo();
    std::lock_guard<std::mutex> lock(captureStorageMutex_);
    return capturedEvents_.size();
}

bool Mux76MidiAssistantProcessor::exportCapturedMidiToFile(const juce::File& destFile) const {
    drainCaptureFifo();
    std::vector<CapturedMidiEvent> events;
    {
        std::lock_guard<std::mutex> lock(captureStorageMutex_);
        events = capturedEvents_;
    }
    if (events.empty()) return false;

    constexpr int kPpq = 960;
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(kPpq);
    juce::MidiMessageSequence seq;
    const double bpm = getCurrentBpm();
    seq.addEvent(juce::MidiMessage::tempoMetaEvent(static_cast<int>(60000000.0 / bpm)), 0.0);

    for (const auto& ev : events) {
        double tick = std::max(0.0, ev.timeBeats * static_cast<double>(kPpq));
        if (ev.isNoteOn) {
            seq.addEvent(juce::MidiMessage::noteOn(1, static_cast<int>(ev.note), ev.velocity), tick);
        } else {
            seq.addEvent(juce::MidiMessage::noteOff(1, static_cast<int>(ev.note)), tick);
        }
    }
    seq.sort();
    seq.updateMatchedPairs();
    mf.addTrack(seq);

    destFile.deleteFile();
    juce::FileOutputStream fos(destFile);
    if (!fos.openedOk()) return false;
    return mf.writeTo(fos);
}

bool Mux76MidiAssistantProcessor::exportProgressionToMidiFile(const juce::File& destFile) const {
    auto cs = compileState(getProgressionStateCopy());
    if (cs->compiledSlots.empty()) return false;

    constexpr int kPpq = 960;
    juce::MidiFile mf;
    mf.setTicksPerQuarterNote(kPpq);
    juce::MidiMessageSequence seq;
    const double bpm = getCurrentBpm();
    seq.addEvent(juce::MidiMessage::tempoMetaEvent(static_cast<int>(60000000.0 / bpm)), 0.0);

    for (const auto& slot : cs->compiledSlots) {
        for (const auto& ev : slot.motionEvents) {
            double onTick = (slot.startBeat + ev.offsetBeats) * static_cast<double>(kPpq);
            double offTick = (slot.startBeat + ev.offsetBeats + ev.durationBeats) * static_cast<double>(kPpq);
            uint8_t vel = static_cast<uint8_t>(std::clamp(static_cast<int>(ev.velocityScale * 110.0f), 1, 127));
            seq.addEvent(juce::MidiMessage::noteOn(1, static_cast<int>(ev.midiNote), vel), onTick);
            seq.addEvent(juce::MidiMessage::noteOff(1, static_cast<int>(ev.midiNote)), offTick);
        }
    }
    seq.sort();
    seq.updateMatchedPairs();
    mf.addTrack(seq);

    destFile.deleteFile();
    juce::FileOutputStream fos(destFile);
    if (!fos.openedOk()) return false;
    return mf.writeTo(fos);
}

bool Mux76MidiAssistantProcessor::isMidiNoteActive(uint8_t note) const noexcept {
    if (note < 64) {
        return (activeNotesLow_.load(std::memory_order_relaxed) & (uint64_t{1} << note)) != 0;
    }
    return (activeNotesHigh_.load(std::memory_order_relaxed) & (uint64_t{1} << (note - 64))) != 0;
}

// --- JSON Serialization ---

juce::String Mux76MidiAssistantProcessor::serializeStateToJson() const {
    auto st = getProgressionStateCopy();
    auto* root = new juce::DynamicObject();
    root->setProperty("schemaVersion", 1);
    root->setProperty("product", "mux76 MIDI Assistant");
    root->setProperty("scaleRoot", static_cast<int>(st.activeScale.root));
    root->setProperty("scaleId", juce::String(st.activeScale.definitionId));
    root->setProperty("colorPreset", static_cast<int>(st.activeColor));
    root->setProperty("scaleOctave", st.scaleOctave);

    root->setProperty("bindTarget", static_cast<int>(st.perfConfig.bindTarget));
    root->setProperty("bindLayout", static_cast<int>(st.perfConfig.bindLayout));
    root->setProperty("bindStartNote", static_cast<int>(st.perfConfig.bindStartMidiNote));
    root->setProperty("keyswitches", st.perfConfig.keyswitchesEnabled);
    root->setProperty("keysLockMode", static_cast<int>(st.perfConfig.keysLockMode));
    root->setProperty("voicingProfile", static_cast<int>(st.perfConfig.voicingProfile));
    root->setProperty("motionMode", static_cast<int>(st.perfConfig.motionMode));
    root->setProperty("motionRate", static_cast<int>(st.perfConfig.motionRate));
    root->setProperty("humanize", static_cast<double>(st.perfConfig.humanizeAmount));
    root->setProperty("transpose", static_cast<int>(st.perfConfig.globalTransposeSemitones));

    root->setProperty("synthPreset", synthPreset_.load(std::memory_order_relaxed));
    root->setProperty("synthGain", static_cast<double>(synthGain_.load(std::memory_order_relaxed)));
    root->setProperty("synthCutoff", static_cast<double>(synthCutoff_.load(std::memory_order_relaxed)));
    root->setProperty("dawSync", dawSyncEnabled_.load(std::memory_order_relaxed));
    root->setProperty("loop", loopEnabled_.load(std::memory_order_relaxed));
    root->setProperty("manualBpm", manualBpm_.load(std::memory_order_relaxed));

    juce::Array<juce::var> slotsArr;
    for (const auto& s : st.slots) {
        auto* so = new juce::DynamicObject();
        so->setProperty("root", static_cast<int>(s.chord.root));
        so->setProperty("bass", static_cast<int>(s.chord.bass));
        so->setProperty("quality", static_cast<int>(s.chord.quality));
        so->setProperty("durationBeats", s.durationBeats);
        so->setProperty("inversion", static_cast<int>(s.inversion));
        slotsArr.add(juce::var(so));
    }
    root->setProperty("slots", slotsArr);
    return juce::JSON::toString(juce::var(root), true);
}

bool Mux76MidiAssistantProcessor::deserializeStateFromJson(const juce::String& jsonText) {
    auto parsed = juce::JSON::parse(jsonText);
    auto* obj = parsed.getDynamicObject();
    if (!obj) return false;

    harmonic::ProgressionState st;
    int sRoot = obj->getProperty("scaleRoot");
    juce::String sId = obj->getProperty("scaleId").toString();
    st.activeScale = harmonic::ScaleCatalog::makeScale(
        harmonic::normalizePitchClass(sRoot), sId.isNotEmpty() ? sId.toStdString() : "major");
    st.activeColor = static_cast<harmonic::ChordColorPreset>(
        std::clamp(static_cast<int>(obj->getProperty("colorPreset")), 0, 5));
    st.scaleOctave = std::clamp(static_cast<int>(obj->getProperty("scaleOctave")), 2, 6);

    st.perfConfig.bindTarget = static_cast<harmonic::BindTarget>(
        std::clamp(static_cast<int>(obj->getProperty("bindTarget")), 0, 2));
    st.perfConfig.bindLayout = static_cast<harmonic::BindKeyLayout>(
        std::clamp(static_cast<int>(obj->getProperty("bindLayout")), 0, 2));
    st.perfConfig.bindStartMidiNote = harmonic::clampMidiNote(static_cast<int>(obj->getProperty("bindStartNote")));
    if (st.perfConfig.bindStartMidiNote == 0) st.perfConfig.bindStartMidiNote = 36;
    st.perfConfig.keyswitchesEnabled = static_cast<bool>(obj->getProperty("keyswitches"));
    st.perfConfig.keysLockMode = static_cast<harmonic::KeysLockMode>(
        std::clamp(static_cast<int>(obj->getProperty("keysLockMode")), 0, 6));
    st.perfConfig.voicingProfile = static_cast<harmonic::VoicingProfile>(
        std::clamp(static_cast<int>(obj->getProperty("voicingProfile")), 0, static_cast<int>(harmonic::VoicingProfile::Count) - 1));
    st.perfConfig.motionMode = static_cast<harmonic::MotionMode>(
        std::clamp(static_cast<int>(obj->getProperty("motionMode")), 0, 7));
    st.perfConfig.motionRate = static_cast<harmonic::MotionRate>(
        std::clamp(static_cast<int>(obj->getProperty("motionRate")), 0, 3));
    st.perfConfig.humanizeAmount = std::clamp(static_cast<float>(static_cast<double>(obj->getProperty("humanize"))), 0.0f, 1.0f);
    st.perfConfig.globalTransposeSemitones = static_cast<int8_t>(std::clamp(static_cast<int>(obj->getProperty("transpose")), -12, 12));

    if (obj->hasProperty("synthPreset")) setSynthPreset(static_cast<PreviewSynthPreset>(static_cast<int>(obj->getProperty("synthPreset"))));
    if (obj->hasProperty("synthGain")) setSynthGain(static_cast<float>(static_cast<double>(obj->getProperty("synthGain"))));
    if (obj->hasProperty("synthCutoff")) setSynthCutoff(static_cast<float>(static_cast<double>(obj->getProperty("synthCutoff"))));
    if (obj->hasProperty("dawSync")) setDawSyncEnabled(static_cast<bool>(obj->getProperty("dawSync")));
    if (obj->hasProperty("loop")) setLoopEnabled(static_cast<bool>(obj->getProperty("loop")));
    if (obj->hasProperty("manualBpm")) setManualBpm(static_cast<double>(obj->getProperty("manualBpm")));

    if (auto* arr = obj->getProperty("slots").getArray()) {
        for (const auto& item : *arr) {
            if (auto* so = item.getDynamicObject()) {
                harmonic::ProgressionSlot slot;
                auto r = harmonic::normalizePitchClass(static_cast<int>(so->getProperty("root")));
                auto b = harmonic::normalizePitchClass(static_cast<int>(so->getProperty("bass")));
                auto q = static_cast<harmonic::ChordQuality>(
                    std::clamp(static_cast<int>(so->getProperty("quality")), 0, static_cast<int>(harmonic::ChordQuality::Custom)));
                slot.chord = harmonic::ChordTheory::makeChord(r, q, b);
                slot.durationBeats = std::clamp(static_cast<double>(so->getProperty("durationBeats")), 0.5, 16.0);
                slot.inversion = static_cast<int8_t>(std::clamp(static_cast<int>(so->getProperty("inversion")), -2, 2));
                st.slots.push_back(slot);
            }
        }
    }

    setProgressionState(st);
    return true;
}

void Mux76MidiAssistantProcessor::getStateInformation(juce::MemoryBlock& destData) {
    auto json = serializeStateToJson();
    juce::MemoryOutputStream mos(destData, true);
    mos.writeString(json);
}

void Mux76MidiAssistantProcessor::setStateInformation(const void* data, int sizeInBytes) {
    juce::MemoryInputStream mis(data, static_cast<size_t>(sizeInBytes), false);
    auto json = mis.readString();
    deserializeStateFromJson(json);
}

juce::AudioProcessorEditor* Mux76MidiAssistantProcessor::createEditor() {
    return new Mux76MidiAssistantEditor(*this);
}

} // namespace mux76

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() {
    return new mux76::Mux76MidiAssistantProcessor();
}
