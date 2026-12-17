#include "harmonic/ChordTheory.hpp"
#include "harmonic/ModulationEngine.hpp"
#include "harmonic/PerformanceEngine.hpp"
#include "harmonic/ProgressionModel.hpp"
#include "harmonic/ScaleCatalog.hpp"
#include "harmonic/VoiceLeading.hpp"

#include <cassert>
#include <iostream>

using namespace mux76::harmonic;

static void testScaleAndDiatonicChords() {
    auto cMaj = ScaleCatalog::makeScale(0, "major");
    assert(cMaj.displayName() == "C Major (Ionian)");
    assert(cMaj.containsPitchClass(0));
    assert(!cMaj.containsPitchClass(1));

    auto triads = cMaj.diatonicChords(ChordColorPreset::Triads);
    assert(triads.size() == 7);
    assert(triads[0].symbol() == "C");
    assert(triads[1].symbol() == "Dm");
    assert(triads[2].symbol() == "Em");
    assert(triads[3].symbol() == "F");
    assert(triads[4].symbol() == "G");
    assert(triads[5].symbol() == "Am");
    assert(triads[6].symbol() == "Bdim");

    auto sevenths = cMaj.diatonicChords(ChordColorPreset::Sevenths);
    assert(sevenths[0].symbol() == "Cmaj7");
    assert(sevenths[4].symbol() == "G7");
    assert(sevenths[6].symbol() == "Bm7b5");
    std::cout << "[PASS] testScaleAndDiatonicChords\n";
}

static void testChordDetection() {
    // C major triad: C4(60), E4(64), G4(67)
    auto r1 = ChordTheory::detectChord({60, 64, 67});
    assert(r1.has_value());
    assert(r1->chord.root == 0);
    assert(r1->chord.quality == ChordQuality::Major);
    assert(r1->chord.symbol() == "C");

    // A minor 7 in first inversion (C in bass): C3(48), E4(64), G4(67), A4(69)
    auto r2 = ChordTheory::detectChord({48, 64, 67, 69});
    assert(r2.has_value());
    assert(r2->chord.symbol() == "C6" || r2->chord.symbol() == "Am7/C");

    // G dominant 7: G3(55), B3(59), D4(62), F4(65)
    auto r3 = ChordTheory::detectChord({55, 59, 62, 65});
    assert(r3.has_value());
    assert(r3->chord.root == 7);
    assert(r3->chord.quality == ChordQuality::Dominant7);

    // Scale ranking for C, D, E, F, G, A, B
    auto ranked = ScaleCatalog::rankScales({0, 2, 4, 5, 7, 9, 11}, {r1->chord, r3->chord});
    assert(!ranked.empty());
    assert(ranked.front().scale.root == 0);
    assert(ranked.front().scale.definitionId == "major");
    std::cout << "[PASS] testChordDetection\n";
}

static void testVoiceLeading() {
    auto cMaj = ChordTheory::makeChord(0, ChordQuality::Major7);
    auto aMin = ChordTheory::makeChord(9, ChordQuality::Minor7);

    auto v1 = VoiceLeading::voiceChord(cMaj, VoicingProfile::Dynamic, 0, 4);
    auto v2 = VoiceLeading::voiceChord(aMin, VoicingProfile::Dynamic, 0, 4, v1);
    assert(v1.size() >= 4);
    assert(v2.size() >= 4);

    auto d2 = VoiceLeading::voiceChord(cMaj, VoicingProfile::Drop2, 0, 4);
    assert(d2.size() == 4);
    auto g = VoiceLeading::voiceChord(cMaj, VoicingProfile::Guitar, 0, 4);
    assert(g.size() >= 4);
    std::cout << "[PASS] testVoiceLeading\n";
}

static void testModulationAndNeoRiemannian() {
    auto cMaj = ChordTheory::makeChord(0, ChordQuality::Major);
    auto nr = ModulationEngine::neoRiemannian(cMaj);
    assert(nr.parallel.symbol() == "Cm");
    assert(nr.leadingTone.symbol() == "Em");
    assert(nr.relative.symbol() == "Am");

    // Involutions: P(P(C)) == C, L(L(C)) == C, R(R(C)) == C
    assert(ModulationEngine::neoRiemannian(nr.parallel).parallel.symbol() == "C");
    assert(ModulationEngine::neoRiemannian(nr.leadingTone).leadingTone.symbol() == "C");
    assert(ModulationEngine::neoRiemannian(nr.relative).relative.symbol() == "C");

    auto med = ModulationEngine::chromaticMediants(cMaj);
    assert(med.upperMajorThirdMaj.symbol() == "E");
    assert(med.lowerMajorThirdMaj.symbol() == "G#");

    auto gMajScale = ScaleCatalog::makeScale(7, "major");
    auto cMajScale = ScaleCatalog::makeScale(0, "major");
    auto pivots = ModulationEngine::modulationPivotChords(cMajScale, gMajScale);
    assert(pivots.size() >= 4); // C, Em, G, Am are shared

    auto sug = ModulationEngine::suggestNextChords(cMajScale, cMaj);
    assert(sug.size() >= 10);
    std::cout << "[PASS] testModulationAndNeoRiemannian\n";
}

static void testPerformanceEngine() {
    auto cMaj = ScaleCatalog::makeScale(0, "major");
    PerformanceConfig cfg;
    cfg.bindTarget = BindTarget::MainProgression;
    cfg.bindLayout = BindKeyLayout::WhiteKeys;
    cfg.bindStartMidiNote = 36; // C2
    cfg.keyswitchesEnabled = true;

    // C1 (24) -> VoicingProfile::Off, C#1 (25) -> Dynamic
    assert(PerformanceEngine::matchKeyswitch(24, cfg) == VoicingProfile::Off);
    assert(PerformanceEngine::matchKeyswitch(25, cfg) == VoicingProfile::Dynamic);

    // White keys from C2: C2(36)->0, D2(38)->1, E2(40)->2, F2(41)->3; C#2(37)->nullopt
    assert(PerformanceEngine::mapNoteToBoundSlot(36, 4, cfg, cMaj) == 0);
    assert(!PerformanceEngine::mapNoteToBoundSlot(37, 4, cfg, cMaj).has_value());
    assert(PerformanceEngine::mapNoteToBoundSlot(38, 4, cfg, cMaj) == 1);
    assert(PerformanceEngine::mapNoteToBoundSlot(41, 4, cfg, cMaj) == 3);

    // Keys Lock: ScaleWhiteKeys maps C4(60) in D Major to D4(62), C#4(61) disabled
    auto dMaj = ScaleCatalog::makeScale(2, "major");
    cfg.keysLockMode = KeysLockMode::ScaleWhiteKeys;
    assert(PerformanceEngine::applyKeysLock(60, cfg, dMaj, std::nullopt) == 62);
    assert(!PerformanceEngine::applyKeysLock(61, cfg, dMaj, std::nullopt).has_value());

    // Motion generation: ArpUp 8th notes over 4 beats = 8 notes
    auto arp = PerformanceEngine::generateMotionNotes({60, 64, 67, 71}, 4.0, MotionMode::ArpUp, MotionRate::Eighth, 0.0f);
    assert(arp.size() == 8);
    assert(arp[0].midiNote == 60 && arp[1].midiNote == 64 && arp[4].midiNote == 60);
    std::cout << "[PASS] testPerformanceEngine\n";
}

int main() {
    testScaleAndDiatonicChords();
    testChordDetection();
    testVoiceLeading();
    testModulationAndNeoRiemannian();
    testPerformanceEngine();
    std::cout << "All harmonic_core tests passed.\n";
    return 0;
}
