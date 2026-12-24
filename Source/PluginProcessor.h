#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "GrainEngine.h"
#include "FxChain.h"
#include "Params.h"
#include "Presets.h"

class HeisenBoxProcessor : public juce::AudioProcessor,
                           private juce::ValueTree::Listener
{
public:
    HeisenBoxProcessor();
    ~HeisenBoxProcessor() override { apvts.state.removeListener (this); }

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return true; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 8.0; }

    // Host program list = factory presets
    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int) override;
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::UndoManager undoManager { 30000, 40 };

    // shared with parameter value->text lambdas (must be constructed before apvts)
    std::shared_ptr<std::atomic<bool>> syncFlag = std::make_shared<std::atomic<bool>> (false);

    juce::AudioProcessorValueTreeState apvts;
    hg::PresetManager presets;
    hg::GrainEngine engine;

    double getHostBpm() const { return hostBpm.load(); }

    //== editor size: stored per instance (state) and as default for new instances
    int  getSavedEditorWidth (int fallback) const;
    /** Last output samples for the header oscilloscope (message thread); returns how many were copied. */
    int  readScope (float* dest, int maxSamples) const;
    void setSavedEditorWidth (int width);
    bool consumeOnsetFlash() { return onsetFlash.exchange (0) != 0; }

    //== Morph A <-> B (A = current parameters, B = stored snapshot) =========
    void captureB();                 // message thread
    void swapAB();                   // message thread
    bool hasMorphTarget() const { return hasB.load(); }

    //== buffer scrubbing (from the GUI) =====================================
    void requestAnchor (double pos01) { anchorRequest.store (juce::jlimit (0.0, 1.0, pos01)); }

    //== dice + locks ========================================================
    /** Randomises the sound; matrix and sequencer only when included (see setDiceInclude). One undo step. */
    void randomise();
    enum DiceScope { DiceMatrix = 0, DiceSeq, DiceFx };
    bool getDiceInclude (int scope) const          { return (bool) apvts.state.getProperty (diceKey (scope), false); }
    void setDiceInclude (int scope, bool include)  { apvts.state.setProperty (diceKey (scope), include, nullptr); }
    bool isLocked (const juce::String& id) const { return locks.contains (id); }
    void toggleLock (const juce::String& id)     { if (isLocked (id)) locks.removeString (id); else locks.add (id); }

    //== modulation matrix ===================================================
    /** Assigns `source` (1..4) to the parameter; returns the slot or -1 if all slots are in use. */
    int assignModulation (int source, const juce::String& targetId);
    /** Current modulation offset (normalised) of a parameter, for the knob rings. */
    float getModOffset (const juce::String& paramId) const;
    float getSourceValue (int source) const { return juce::isPositiveAndBelow (source, 5) ? srcDisplay[(size_t) source].load() : 0.0f; }

    //== step sequencer (pattern lives in the state, not in parameters) ======
    static constexpr int kSteps = 16;
    enum Lane { Trig = 0, Reps, Pitch, Rev, NumLanes };
    int  getStep (int step, int lane) const { return seq[(size_t) lane][(size_t) step].load(); }
    void setStep (int step, int lane, int value);   // message thread
    int  getCurrentStep() const { return seqCurrent.load(); }
    void seqFromState();                            // message thread
    bool isMidiActive() const { return midiActive.load(); }

    //== parameter locks per step (issue #2): NaN = no lock ==================
    float getLock (int step, int slot) const;
    void  setLock (int step, int slot, float plainValue);   // message thread
    void  clearLock (int step, int slot);                   // message thread
    void  clearStepLocks (int step);                        // message thread
    bool  stepHasLocks (int step) const;
    int   getLockEditStep() const        { return lockEditStep.load(); }   // UI state: step being edited, -1 = none
    void  setLockEditStep (int step)     { lockEditStep.store (step); }

    //== FX section (issue #7): 5 effects x 16 steps, 0 = off, 1 = half, 2 = full
    int  getFx (int fx, int step) const  { return fxGrid[(size_t) fx][(size_t) step].load(); }
    void setFx (int fx, int step, int value);              // message thread
    void setFxHold (int fx, bool held)                     { if (held) fxHold.fetch_or (1 << fx); else fxHold.fetch_and (~(1 << fx)); }
    bool isFxHeld (int fx) const                           { return (fxHold.load() >> fx) & 1; }
    int  getFxCurrentStep() const                          { return fxCurrent.load(); }
    float getFxAmount (int fx) const                       { return fxDisplay[(size_t) fx].load(); }
    void fxFromState();                                    // message thread

    //== tempo-aware freeze + beat grid (issue #3) ===========================
    bool isFreezeArmed() const { return freezeArmed.load(); }
    struct GridInfo { bool visible; double ppqAtWrite, bpm, barStart; int beatsPerBar; };
    GridInfo getGridInfo() const
    {
        return { gridVisible.load(), gridPpq.load(), gridBpm.load(), gridBarStart.load(), gridBeatsPerBar.load() };
    }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int kMaxParams = 96;
    struct MorphEntry { std::atomic<float>* raw; juce::RangedAudioParameter* param; bool discrete; bool morphable; };
    std::vector<MorphEntry> morphTable;
    std::array<std::atomic<float>, kMaxParams> bValues {};
    std::atomic<bool> hasB { false };
    static constexpr int kScopeSize = 4096;                     // power of two
    std::array<float, kScopeSize> scopeRing {};
    std::atomic<int> scopeWrite { 0 };
    std::atomic<float>* morphRaw = nullptr;
    float morphNow = 0.0f;
    void updateMorph();
    float P (std::atomic<float>* r) const;

    std::atomic<double> anchorRequest { -1.0 };
    void applyPendingAnchor();

    juce::StringArray locks;

    // modulation matrix
    struct ModSlotRaw { std::atomic<float>* src; std::atomic<float>* dst; std::atomic<float>* amt; };
    std::array<ModSlotRaw, hg::pid::numModSlots> modSlots {};
    std::array<int, hg::mod::targets.size()> targetTableIndex {};
    std::array<float, kMaxParams> modOffset {};
    std::array<std::atomic<float>, kMaxParams> modDisplay {};
    std::array<std::atomic<float>, 5> srcDisplay {};
    std::atomic<float>* lfo1RateRaw {}; std::atomic<float>* lfo1ShapeRaw {};
    std::atomic<float>* lfo2RateRaw {}; std::atomic<float>* lfo2ShapeRaw {};
    std::atomic<float>* rndRateRaw {};
    double lfo1Phase = 0.0, lfo2Phase = 0.0, rndPhase = 0.0;
    float sh1 = 0.0f, sh2 = 0.0f, rndValue = 0.0f, rndTarget = 0.0f, envValue = 0.0f;
    juce::Random modRandom { 77 };
    int morphIndex = -1;
    int tableIndexOf (const juce::String& id) const;
    void updateModulation (int numSamples, bool sync, bool playing, bool hasPpq, double ppq, double beatsPerSample,
                           const juce::AudioBuffer<float>& input);

    // sequencer
    std::array<std::array<std::atomic<int>, kSteps>, NumLanes> seq {};
    std::atomic<int> seqCurrent { -1 };
    std::array<std::array<std::atomic<float>, hg::plock::NumSlots>, kSteps> plocks;
    std::atomic<int> lockEditStep { -1 };

    // FX section
    hg::FxChain fxChain;
    std::array<std::array<std::atomic<int>, kSteps>, hg::NumFx> fxGrid;
    std::atomic<int> fxHold { 0 }, fxCurrent { -1 };
    std::array<std::atomic<float>, hg::NumFx> fxDisplay {};
    std::array<std::array<std::atomic<float>*, 3>, hg::NumFx> fxRaw {};
    juce::int64 lastClockIndex = std::numeric_limits<juce::int64>::min();
    void fxToState (juce::UndoManager* um = nullptr);
    float fbNow = 0.0f, diffNow = 0.0f, resoNow = 0.2f;       // smoothed (lockable) values
    juce::int64 lastSeqIndex = std::numeric_limits<juce::int64>::min();
    double seqFreePos = 0.0;
    bool stepActive = false;
    int  activeStep = -1;
    float seqWet = 1.0f;
    void seqToState (juce::UndoManager* um = nullptr);
    static juce::Identifier diceKey (int scope)    { return scope == DiceMatrix ? "diceMtx" : scope == DiceSeq ? "diceSeq" : "diceFx"; }
    void valueTreePropertyChanged (juce::ValueTree&, const juce::Identifier&) override;

    // tempo-aware freeze
    bool freezeActive = false;
    juce::int64 lastFreezeIndex = std::numeric_limits<juce::int64>::min();
    std::atomic<bool> freezeArmed { false };
    double ppqAtWrite = 0.0;
    std::atomic<bool> gridVisible { false };
    std::atomic<double> gridPpq { 0.0 }, gridBpm { 120.0 }, gridBarStart { 0.0 };
    std::atomic<int> gridBeatsPerBar { 4 };
    double windowSamplesFor (bool sync, double samplesPerBeat) const;

    // MIDI
    std::array<bool, 128> notesHeld {};
    int heldCount = 0, midiPitch = 0;
    bool midiFreeze = false;
    float midiGate = 1.0f;
    std::atomic<bool> midiActive { false };

    struct Raw
    {
        std::atomic<float>* sync{}; std::atomic<float>* length{}; std::atomic<float>* repeats{};
        std::atomic<float>* offset{}; std::atomic<float>* pitch{}; std::atomic<float>* direction{};
        std::atomic<float>* xfade{}; std::atomic<float>* window{}; std::atomic<float>* freeze{};
        std::atomic<float>* shuffle{}; std::atomic<float>* randomize{};
        std::atomic<float>* lenModDepth{}; std::atomic<float>* lenModRate{};
        std::atomic<float>* pitchModDepth{}; std::atomic<float>* pitchModRate{};
        std::atomic<float>* gateDepth{}; std::atomic<float>* gateRate{};
        std::atomic<float>* filterType{}; std::atomic<float>* cutoff{}; std::atomic<float>* resonance{};
        std::atomic<float>* lfoDepth{}; std::atomic<float>* lfoRate{};
        std::atomic<float>* mix{}; std::atomic<float>* output{};
        std::atomic<float>* density{}; std::atomic<float>* spray{}; std::atomic<float>* width{};
        std::atomic<float>* shape{}; std::atomic<float>* scale{}; std::atomic<float>* feedback{};
        std::atomic<float>* diffusion{}; std::atomic<float>* transient{};
        std::atomic<float>* seqOn{}; std::atomic<float>* seqRate{}; std::atomic<float>* seqSteps{}; std::atomic<float>* midiMode{};
        std::atomic<float>* freezeQuant{};
    } raw;

    // simple modulators
    struct Lfo { double phase = 0.0; };
    Lfo lenLfo, pitchLfo, filterLfo, gateLfo;

    // TPT state-variable filter (stereo)
    struct Svf { float ic1 = 0, ic2 = 0; };
    Svf svf[2];
    float svfG = 0.1f, svfK = 1.0f, svfA1 = 0, svfA2 = 0, svfA3 = 0;
    int   coefCountdown = 0;

    // feedback path + diffuser (4 allpasses per channel)
    struct Allpass { std::vector<float> buf; int idx = 0; };
    Allpass diffusers[2][4];
    float fbL = 0.0f, fbR = 0.0f, dcL = 0.0f, dcR = 0.0f, dcInL = 0.0f, dcInR = 0.0f;

    // transient detection
    float envFast = 0.0f, envSlow = 0.0f;
    int   onsetHold = 0;
    std::atomic<int> onsetFlash { 0 };

    float gateGain = 1.0f;
    juce::SmoothedValue<float> mixSmooth, outSmooth, cutoffSmooth;
    juce::int64 lastGridIndex = std::numeric_limits<juce::int64>::min();
    bool wasPlaying = false;
    double sampleRate = 44100.0;
    std::atomic<double> hostBpm { 120.0 };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeisenBoxProcessor)
};
