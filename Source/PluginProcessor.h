#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "GrainEngine.h"
#include "Params.h"
#include "Presets.h"

class HeisenBoxProcessor : public juce::AudioProcessor
{
public:
    HeisenBoxProcessor();
    ~HeisenBoxProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout&) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return JucePlugin_Name; }
    bool acceptsMidi() const override  { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return 0.5; }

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
    bool consumeOnsetFlash() { return onsetFlash.exchange (0) != 0; }

    //== Morph A <-> B (A = current parameters, B = stored snapshot) =========
    void captureB();                 // message thread
    void swapAB();                   // message thread
    bool hasMorphTarget() const { return hasB.load(); }

    //== buffer scrubbing (from the GUI) =====================================
    void requestAnchor (double pos01) { anchorRequest.store (juce::jlimit (0.0, 1.0, pos01)); }

    //== dice + locks ========================================================
    void randomise();
    bool isLocked (const juce::String& id) const { return locks.contains (id); }
    void toggleLock (const juce::String& id)     { if (isLocked (id)) locks.removeString (id); else locks.add (id); }

private:
    juce::AudioProcessorValueTreeState::ParameterLayout createLayout();

    static constexpr int kMaxParams = 64;
    struct MorphEntry { std::atomic<float>* raw; juce::RangedAudioParameter* param; bool discrete; bool morphable; };
    std::vector<MorphEntry> morphTable;
    std::array<std::atomic<float>, kMaxParams> bValues {};
    std::atomic<bool> hasB { false };
    std::atomic<float>* morphRaw = nullptr;
    float morphNow = 0.0f;
    void updateMorph() { morphNow = hasB.load() && morphRaw != nullptr ? morphRaw->load() * 0.01f : 0.0f; }
    float P (std::atomic<float>* r) const;

    std::atomic<double> anchorRequest { -1.0 };
    void applyPendingAnchor();

    juce::StringArray locks;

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
