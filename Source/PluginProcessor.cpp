#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace hg;

namespace
{
    juce::String pct (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
}

HeisenBoxProcessor::HeisenBoxProcessor()
    : AudioProcessor (BusesProperties()
                        .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                        .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, &undoManager, "HeisenBoxState", createLayout()),
      presets (apvts)
{
    auto get = [this] (const char* id) { return apvts.getRawParameterValue (id); };
    raw.sync = get (pid::sync);           raw.length = get (pid::length);       raw.repeats = get (pid::repeats);
    raw.offset = get (pid::offset);       raw.pitch = get (pid::pitch);         raw.direction = get (pid::direction);
    raw.xfade = get (pid::xfade);         raw.window = get (pid::window);       raw.freeze = get (pid::freeze);
    raw.shuffle = get (pid::shuffle);     raw.randomize = get (pid::randomize);
    raw.lenModDepth = get (pid::lenModDepth);     raw.lenModRate = get (pid::lenModRate);
    raw.pitchModDepth = get (pid::pitchModDepth); raw.pitchModRate = get (pid::pitchModRate);
    raw.gateDepth = get (pid::gateDepth); raw.gateRate = get (pid::gateRate);
    raw.filterType = get (pid::filterType); raw.cutoff = get (pid::cutoff); raw.resonance = get (pid::resonance);
    raw.lfoDepth = get (pid::lfoDepth);   raw.lfoRate = get (pid::lfoRate);
    raw.mix = get (pid::mix);             raw.output = get (pid::output);
    raw.density = get (pid::density);     raw.spray = get (pid::spray);         raw.width = get (pid::width);
    raw.shape = get (pid::shape);         raw.scale = get (pid::scale);         raw.feedback = get (pid::feedback);
    raw.diffusion = get (pid::diffusion); raw.transient = get (pid::transient);

    syncFlag->store (raw.sync->load() > 0.5f);

    // morph table: every parameter except morph/freeze can be blended towards B
    morphRaw = get (pid::morph);
    for (auto* prm : getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (rp == nullptr || (int) morphTable.size() >= kMaxParams) continue;
        const bool discrete = dynamic_cast<juce::AudioParameterFloat*> (rp) == nullptr;
        const bool morphable = rp->paramID != pid::morph && rp->paramID != pid::freeze;
        morphTable.push_back ({ apvts.getRawParameterValue (rp->paramID), rp, discrete, morphable });
    }
}

float HeisenBoxProcessor::P (std::atomic<float>* r) const
{
    const float a = r->load();
    if (morphNow <= 0.0f) return a;
    for (size_t i = 0; i < morphTable.size(); ++i)
    {
        const auto& e = morphTable[i];
        if (e.raw != r) continue;
        if (! e.morphable) return a;
        const float b = bValues[i].load();
        if (e.discrete) return morphNow >= 0.5f ? b : a;
        const float na = e.param->convertTo0to1 (a), nb = e.param->convertTo0to1 (b);
        return e.param->convertFrom0to1 (na + morphNow * (nb - na));
    }
    return a;
}

void HeisenBoxProcessor::captureB()
{
    for (size_t i = 0; i < morphTable.size(); ++i)
        bValues[i].store (morphTable[i].raw->load());
    hasB.store (true);
}

void HeisenBoxProcessor::swapAB()
{
    if (! hasB.load()) { captureB(); return; }
    undoManager.beginNewTransaction ("Swap A/B");
    for (size_t i = 0; i < morphTable.size(); ++i)
    {
        auto& e = morphTable[i];
        if (! e.morphable) continue;
        const float a = e.raw->load();
        const float b = bValues[i].exchange (a);
        e.param->setValueNotifyingHost (e.param->convertTo0to1 (b));
    }
    undoManager.beginNewTransaction();
}

void HeisenBoxProcessor::applyPendingAnchor()
{
    const double req = anchorRequest.exchange (-1.0);
    if (req >= 0.0)
        engine.setAnchorNormalised (req, P (raw.window) * sampleRate);
}

void HeisenBoxProcessor::randomise()
{
    juce::Random rnd;
    auto set = [this] (const char* id, float plain)
    {
        if (isLocked (id)) return;
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (plain));
    };
    auto pick = [&rnd] (std::initializer_list<float> l) { return *(l.begin() + rnd.nextInt ((int) l.size())); };
    auto chance = [&rnd] (float p) { return rnd.nextFloat() < p; };
    auto range = [&rnd] (float lo, float hi, float curve = 1.0f) { return lo + (hi - lo) * std::pow (rnd.nextFloat(), curve); };

    undoManager.beginNewTransaction ("Dice");
    const bool sync = chance (0.4f);
    set (pid::sync, sync ? 1.0f : 0.0f);
    set (pid::length, sync ? map::divNorm<15> (rnd.nextInt ({ 3, 14 })) : range (0.35f, 1.0f));
    set (pid::repeats, (float) juce::roundToInt (range (1.0f, 8.0f, 2.5f)));
    set (pid::offset, pick ({ 100.0f, 100.0f, 100.0f, 50.0f, 200.0f, -100.0f, 25.0f }));
    set (pid::pitch, pick ({ 0.0f, 0.0f, 0.0f, 12.0f, -12.0f, 7.0f, -5.0f, 5.0f }));
    set (pid::direction, (float) pick ({ 0, 0, 1, 2, 3 }));
    set (pid::xfade, range (5.0f, 100.0f));
    set (pid::window, range (0.5f, 5.0f, 1.5f));
    set (pid::shape, (float) pick ({ 0, 0, 1, 2, 3 }));
    set (pid::scale, (float) pick ({ 0, 0, 2, 3, 4, 5, 6 }));
    set (pid::density, (float) juce::roundToInt (range (1.0f, 10.0f, 2.0f)));
    set (pid::spray, chance (0.5f) ? 0.0f : range (5.0f, 1200.0f, 2.0f));
    set (pid::width, range (0.0f, 100.0f));
    set (pid::shuffle, chance (0.6f) ? 0.0f : range (5.0f, 80.0f, 1.5f));
    set (pid::randomize, chance (0.5f) ? 0.0f : range (5.0f, 60.0f, 1.5f));
    set (pid::transient, chance (0.75f) ? 0.0f : range (30.0f, 80.0f));
    set (pid::feedback, chance (0.5f) ? 0.0f : range (10.0f, 65.0f, 1.5f));
    set (pid::diffusion, chance (0.4f) ? 0.0f : range (10.0f, 90.0f));
    set (pid::lenModDepth, chance (0.6f) ? 0.0f : range (5.0f, 70.0f, 1.5f));
    set (pid::lenModRate, range (0.1f, 0.8f));
    set (pid::pitchModDepth, chance (0.6f) ? 0.0f : range (0.2f, 12.0f, 2.0f));
    set (pid::pitchModRate, range (0.1f, 0.8f));
    set (pid::gateDepth, chance (0.65f) ? 0.0f : range (40.0f, 100.0f));
    set (pid::gateRate, range (0.4f, 0.95f));
    set (pid::filterType, (float) pick ({ 0, 0, 1, 1, 2, 3 }));
    set (pid::cutoff, range (300.0f, 12000.0f, 2.0f));
    set (pid::resonance, range (0.0f, 70.0f));
    set (pid::lfoDepth, chance (0.5f) ? 0.0f : range (10.0f, 80.0f));
    set (pid::lfoRate, range (0.1f, 0.8f));
    undoManager.beginNewTransaction();
    presets.setCurrent ("Dice", "OTHER", false, -1);
}

juce::AudioProcessorValueTreeState::ParameterLayout HeisenBoxProcessor::createLayout()
{
    using namespace juce;
    AudioProcessorValueTreeState::ParameterLayout layout;
    auto sync = syncFlag;
    const int v = 1;

    auto pctAttr = AudioParameterFloatAttributes().withStringFromValueFunction (pct).withLabel ("%");

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid::sync, v }, "Tempo Sync", false,
        AudioParameterBoolAttributes().withStringFromValueFunction ([] (bool b, int) { return b ? String ("Sync") : String ("Free"); })));

    // Length: one knob, meaning depends on sync (samples or note division)
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::length, v }, "Length",
        NormalisableRange<float> (0.0f, 1.0f), map::lengthNormFromSamples (2048.0),
        AudioParameterFloatAttributes().withStringFromValueFunction ([sync] (float x, int)
        {
            if (sync->load()) return String (map::lengthDivs[(size_t) map::lengthDivIndex (x)].name);
            return String ((int) map::lengthSamples (x)) + " smp";
        })));

    layout.add (std::make_unique<AudioParameterInt> (ParameterID { pid::repeats, v }, "Repeats", 1, 16, 1));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::offset, v }, "Offset",
        NormalisableRange<float> (-400.0f, 400.0f, 1.0f), 100.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float x, int)
        { return (x > 0 ? "+" : "") + String (roundToInt (x)) + " %"; })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::pitch, v }, "Pitch",
        NormalisableRange<float> (-24.0f, 24.0f, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction ([] (float x, int)
        {
            auto r = std::round (x * 10.0f) / 10.0f;
            return (r > 0 ? "+" : "") + String (r, std::abs (r - std::round (r)) < 0.05f ? 0 : 1) + " st";
        })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::direction, v }, "Direction",
        StringArray { "Fwd", "Rev", "Bounce", "Random" }, 0));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::xfade, v }, "X-Fade",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, pctAttr));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::window, v }, "Buffer",
        NormalisableRange<float> (0.05f, 8.0f, 0.0f, 0.4f), 2.0f,
        AudioParameterFloatAttributes().withLabel ("s").withStringFromValueFunction ([] (float x, int)
        { return x < 1.0f ? String (roundToInt (x * 1000.0f)) + " ms" : String (x, 2) + " s"; })));

    layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid::freeze, v }, "Freeze", false));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::shuffle, v }, "Shuffle",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::randomize, v }, "Randomize",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr));

    auto rateText = [sync] (float x, int)
    {
        if (sync->load()) return String (map::rateDivs[(size_t) map::rateDivIndex (x)].name);
        const double h = map::rateHz (x);
        return String (h, h < 1.0 ? 2 : 1) + " Hz";
    };
    auto rateParam = [&] (const char* id, const char* name, double defHz)
    {
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, v }, name,
            NormalisableRange<float> (0.0f, 1.0f), map::rateNormFromHz (defHz),
            AudioParameterFloatAttributes().withStringFromValueFunction (rateText)));
    };

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::lenModDepth, v }, "Length Mod",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr));
    rateParam (pid::lenModRate, "Length Mod Rate", 0.5);

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::pitchModDepth, v }, "Pitch Mod",
        NormalisableRange<float> (0.0f, 24.0f, 0.01f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("st").withStringFromValueFunction ([] (float x, int)
        { return String (x, x < 10.0f ? 1 : 0) + " st"; })));
    rateParam (pid::pitchModRate, "Pitch Mod Rate", 0.5);

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::gateDepth, v }, "Gate",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr));
    rateParam (pid::gateRate, "Gate Rate", 4.0);

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::filterType, v }, "Filter",
        StringArray { "Off", "LP", "BP", "HP" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::cutoff, v }, "Cutoff",
        NormalisableRange<float> (20.0f, 20000.0f, 0.0f, 0.25f), 2000.0f,
        AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float x, int)
        { return x >= 1000.0f ? String (x / 1000.0f, 2) + " kHz" : String (roundToInt (x)) + " Hz"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::resonance, v }, "Resonance",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 20.0f, pctAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::lfoDepth, v }, "LFO Depth",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr));
    rateParam (pid::lfoRate, "LFO Rate", 0.5);

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::mix, v }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 100.0f, pctAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::output, v }, "Output",
        NormalisableRange<float> (-24.0f, 12.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("dB").withStringFromValueFunction ([] (float x, int)
        { return (x > 0.05f ? "+" : "") + String (x, 1) + " dB"; })));

    // ---- cloud / space
    layout.add (std::make_unique<AudioParameterInt> (ParameterID { pid::density, v }, "Density", 1, 16, 1));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::spray, v }, "Spray",
        NormalisableRange<float> (0.0f, 2000.0f, 0.0f, 0.35f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("ms").withStringFromValueFunction ([] (float x, int)
        { return x < 10.0f ? String (x, 1) + " ms" : String (roundToInt (x)) + " ms"; })));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::width, v }, "Width",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::shape, v }, "Shape",
        StringArray { "Smooth", "Perc", "Swell", "Square" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::scale, v }, "Scale",
        StringArray { "Off", "Chrom", "Major", "Minor", "Penta", "5th", "Oct" }, 0));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::feedback, v }, "Feedback",
        NormalisableRange<float> (0.0f, 95.0f, 0.1f), 0.0f, pctAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::diffusion, v }, "Diffusion",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f, pctAttr));
    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::transient, v }, "Transient",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float x, int)
        { return x < 0.5f ? String ("Off") : String (roundToInt (x)) + " %"; })));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::morph, v }, "Morph A-B",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 0.0f,
        AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float x, int)
        { return x < 0.5f ? String ("A") : x > 99.5f ? String ("B") : String (roundToInt (x)) + " %"; })));

    return layout;
}

bool HeisenBoxProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo()) return false;
    return layouts.getMainInputChannelSet() == out;
}

void HeisenBoxProcessor::prepareToPlay (double sr, int)
{
    sampleRate = sr;
    engine.prepare (sr);
    for (auto& s : svf) s = {};
    mixSmooth.reset (sr, 0.03);   mixSmooth.setCurrentAndTargetValue (raw.mix->load() * 0.01f);
    outSmooth.reset (sr, 0.03);   outSmooth.setCurrentAndTargetValue (juce::Decibels::decibelsToGain (raw.output->load()));
    cutoffSmooth.reset (sr, 0.02); cutoffSmooth.setCurrentAndTargetValue (raw.cutoff->load());
    gateGain = 1.0f;
    const int apLens[4] = { 142, 107, 379, 277 };
    for (int c = 0; c < 2; ++c)
        for (int k = 0; k < 4; ++k)
        {
            const int len = juce::jmax (8, (int) std::lround ((apLens[k] + (c == 1 ? 23 : 0)) * sr / 48000.0 * 3.0));
            diffusers[c][k].buf.assign ((size_t) len, 0.0f);
            diffusers[c][k].idx = 0;
        }
    fbL = fbR = dcL = dcR = dcInL = dcInR = 0.0f;
    envFast = envSlow = 0.0f; onsetHold = 0;
    lastGridIndex = std::numeric_limits<juce::int64>::min();
    coefCountdown = 0;
}

void HeisenBoxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = juce::jmin (2, buffer.getNumChannels());
    if (numCh == 0 || n == 0) return;

    // ---- host tempo
    double bpm = 120.0, ppq = 0.0;
    bool playing = false, hasPpq = false;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 999.0, *b);
            if (auto p = pos->getPpqPosition()) { ppq = *p; hasPpq = true; }
            playing = pos->getIsPlaying();
        }
    }
    hostBpm.store (bpm);

    updateMorph();
    applyPendingAnchor();
    const bool sync = P (raw.sync) > 0.5f;
    syncFlag->store (sync);
    const double samplesPerBeat = sampleRate * 60.0 / bpm;
    const double beatsPerSample = 1.0 / samplesPerBeat;

    // ---- grain settings
    GrainSettings gs;
    double gridBeats = 0.0;
    if (sync)
    {
        gridBeats = map::lengthDivs[(size_t) map::lengthDivIndex (P (raw.length))].beats;
        gs.baseLength = gridBeats * samplesPerBeat;
    }
    else
    {
        gs.baseLength = map::lengthSamples (P (raw.length));
    }
    const bool gridMode = sync && playing && hasPpq;
    gs.gridTrigger   = gridMode;
    gs.repeats       = (int) P (raw.repeats);
    gs.offsetRatio   = P (raw.offset) * 0.01;
    gs.pitchSemis    = P (raw.pitch);
    gs.direction     = (int) P (raw.direction);
    gs.xfade         = P (raw.xfade) * 0.01;
    gs.window        = P (raw.window) * sampleRate;
    gs.freeze        = P (raw.freeze) > 0.5f;
    gs.shuffle       = P (raw.shuffle) * 0.01;
    gs.randomize     = P (raw.randomize) * 0.01;
    gs.lenModDepth   = P (raw.lenModDepth) * 0.01;
    gs.pitchModDepth = P (raw.pitchModDepth);
    gs.density       = (int) P (raw.density);
    gs.spray         = P (raw.spray) * 0.001 * sampleRate;
    gs.width         = P (raw.width) * 0.01;
    gs.shape         = (int) P (raw.shape);
    gs.scale         = (int) P (raw.scale);

    const float feedback  = P (raw.feedback) * 0.01f;
    const float diffusion = P (raw.diffusion) * 0.01f;
    const float transient = P (raw.transient) * 0.01f;
    const float onsetRatio = 1.25f + 4.0f * (1.0f - transient);
    const float aFast = 1.0f - std::exp (-1.0f / (0.001f * (float) sampleRate));
    const float rFast = 1.0f - std::exp (-1.0f / (0.015f * (float) sampleRate));
    const float aSlow = 1.0f - std::exp (-1.0f / (0.120f * (float) sampleRate));
    const int   holdSamples = (int) (0.08 * sampleRate);

    if (! gridMode) lastGridIndex = std::numeric_limits<juce::int64>::min();

    // ---- modulator rates
    auto periodBeats = [] (float norm) { return map::rateDivs[(size_t) map::rateDivIndex (norm)].beats; };
    auto incFor = [&] (float norm)
    {
        if (sync) return beatsPerSample / periodBeats (norm);
        return map::rateHz (norm) / sampleRate;
    };
    const double lenInc = incFor (P (raw.lenModRate)), pitchInc = incFor (P (raw.pitchModRate)),
                 filtInc = incFor (P (raw.lfoRate)), gateInc = incFor (P (raw.gateRate));
    const double lenPer = periodBeats (P (raw.lenModRate)), pitchPer = periodBeats (P (raw.pitchModRate)),
                 filtPer = periodBeats (P (raw.lfoRate)), gatePer = periodBeats (P (raw.gateRate));

    const float gateDepth = P (raw.gateDepth) * 0.01f;
    const int   filterType = (int) P (raw.filterType);
    const float reso = P (raw.resonance) * 0.01f;
    const float lfoDepth = P (raw.lfoDepth) * 0.01f;
    const float gateCoef = 1.0f - std::exp (-1.0f / (0.002f * (float) sampleRate));

    mixSmooth.setTargetValue (P (raw.mix) * 0.01f);
    outSmooth.setTargetValue (juce::Decibels::decibelsToGain (P (raw.output)));
    cutoffSmooth.setTargetValue (P (raw.cutoff));
    svfK = 2.0f - 1.96f * reso;   // Q 0.5 .. 50

    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    auto tri = [] (double ph) { return (float) (1.0 - 4.0 * std::abs (ph - 0.5)); }; // -1..1 (phase 0 -> -1)
    auto sine = [] (double ph) { return (float) std::sin (juce::MathConstants<double>::twoPi * ph); };

    for (int i = 0; i < n; ++i)
    {
        const float inL = chL[i];
        const float inR = chR ? chR[i] : inL;

        // ---- modulator phases (tempo locked when the host is playing)
        bool gridTick = false;
        if (sync && playing && hasPpq)
        {
            const double beat = ppq + (double) i * beatsPerSample;
            lenLfo.phase    = beat / lenPer   - std::floor (beat / lenPer);
            pitchLfo.phase  = beat / pitchPer - std::floor (beat / pitchPer);
            filterLfo.phase = beat / filtPer  - std::floor (beat / filtPer);
            gateLfo.phase   = beat / gatePer  - std::floor (beat / gatePer);

            const auto gridIndex = (juce::int64) std::floor (beat / gridBeats + 1e-9);
            if (gridIndex != lastGridIndex) { gridTick = true; lastGridIndex = gridIndex; }
        }
        else
        {
            lenLfo.phase    += lenInc;   lenLfo.phase    -= std::floor (lenLfo.phase);
            pitchLfo.phase  += pitchInc; pitchLfo.phase  -= std::floor (pitchLfo.phase);
            filterLfo.phase += filtInc;  filterLfo.phase -= std::floor (filterLfo.phase);
            gateLfo.phase   += gateInc;  gateLfo.phase   -= std::floor (gateLfo.phase);
        }

        // ---- transient detection -> restart the pattern from "now"
        if (transient > 0.0f)
        {
            const float lvl = std::abs (inL) + std::abs (inR);
            envFast += (lvl > envFast ? aFast : rFast) * (lvl - envFast);
            envSlow += aSlow * (lvl - envSlow);
            if (onsetHold > 0) --onsetHold;
            else if (envFast > 0.02f && envFast > envSlow * onsetRatio)
            {
                engine.retrigger();
                onsetHold = holdSamples;
                onsetFlash.store (1);
            }
        }

        // ---- feedback into the recording buffer (soft-clipped, DC-blocked)
        float recL = inL, recR = inR;
        if (feedback > 0.0f)
        {
            recL += feedback * std::tanh (fbL);
            recR += feedback * std::tanh (fbR);
        }

        float wl, wr;
        engine.process (recL, recR, wl, wr, gs, sine (lenLfo.phase), tri (pitchLfo.phase), gridTick);

        // ---- diffusion (allpass smear)
        if (diffusion > 0.0f)
        {
            const float gAp = 0.45f + 0.25f * diffusion;
            float* io[2] = { &wl, &wr };
            for (int c = 0; c < 2; ++c)
            {
                float x = *io[c];
                for (auto& ap : diffusers[c])
                {
                    const float d = ap.buf[(size_t) ap.idx];
                    const float y = d - gAp * x;
                    ap.buf[(size_t) ap.idx] = x + gAp * y;
                    if (++ap.idx >= (int) ap.buf.size()) ap.idx = 0;
                    x = y;
                }
                *io[c] = *io[c] + diffusion * (x - *io[c]);
            }
        }

        // ---- LFO filter
        if (filterType != 0)
        {
            if (--coefCountdown <= 0)
            {
                coefCountdown = 16;
                const float fc = cutoffSmooth.getNextValue() * std::exp2 (4.0f * lfoDepth * sine (filterLfo.phase));
                const float f = juce::jlimit (20.0f, (float) sampleRate * 0.45f, fc);
                svfG = std::tan (juce::MathConstants<float>::pi * f / (float) sampleRate);
                svfA1 = 1.0f / (1.0f + svfG * (svfG + svfK));
                svfA2 = svfG * svfA1;
                svfA3 = svfG * svfA2;
                cutoffSmooth.skip (15);
            }
            float* io[2] = { &wl, &wr };
            for (int c = 0; c < 2; ++c)
            {
                auto& st = svf[c];
                const float v0 = *io[c];
                const float v3 = v0 - st.ic2;
                const float v1 = svfA1 * st.ic1 + svfA2 * v3;
                const float v2 = st.ic2 + svfA2 * st.ic1 + svfA3 * v3;
                st.ic1 = 2.0f * v1 - st.ic1;
                st.ic2 = 2.0f * v2 - st.ic2;
                *io[c] = filterType == 1 ? v2 : filterType == 2 ? v1 * svfK : v0 - svfK * v1 - v2;
            }
        }
        else
        {
            cutoffSmooth.getNextValue();
        }

        // feedback taps the wet signal after filter + diffusion (DC blocked)
        dcL = wl - dcInL + 0.995f * dcL; dcInL = wl;
        dcR = wr - dcInR + 0.995f * dcR; dcInR = wr;
        fbL = dcL; fbR = dcR;

        // ---- gate
        const float gateTarget = (gateLfo.phase < 0.5) ? 1.0f : 1.0f - gateDepth;
        gateGain += gateCoef * (gateTarget - gateGain);
        wl *= gateGain; wr *= gateGain;

        // ---- mix / output
        const float m = mixSmooth.getNextValue();
        const float o = outSmooth.getNextValue();
        const float outL = (inL * (1.0f - m) + wl * m) * o;
        const float outR = (inR * (1.0f - m) + wr * m) * o;

        if (chR) { chL[i] = outL; chR[i] = outR; }
        else     { chL[i] = 0.5f * (outL + outR); }
    }

    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);
    engine.publishDisplayState (gs.window);
}

//==============================================================================
int HeisenBoxProcessor::getNumPrograms()                { return presets.getNumFactory(); }
int HeisenBoxProcessor::getCurrentProgram()             { return juce::jmax (0, presets.getCurrentFactoryIndex()); }
const juce::String HeisenBoxProcessor::getProgramName (int i)
{
    auto all = presets.getAllPresets();
    return juce::isPositiveAndBelow (i, all.size()) ? all[i].name : juce::String();
}
void HeisenBoxProcessor::setCurrentProgram (int i)
{
    if (i != presets.getCurrentFactoryIndex()) presets.loadFactory (i);
}

void HeisenBoxProcessor::getStateInformation (juce::MemoryBlock& dest)
{
    auto state = apvts.copyState();
    state.setProperty ("presetName", presets.getCurrentName(), nullptr);
    state.setProperty ("presetCategory", presets.getCurrentCategory(), nullptr);
    state.setProperty ("presetUser", presets.isCurrentUser(), nullptr);
    state.setProperty ("presetFactory", presets.getCurrentFactoryIndex(), nullptr);
    state.setProperty ("locks", locks.joinIntoString (","), nullptr);
    if (hasB.load())
    {
        juce::StringArray b;
        for (size_t i = 0; i < morphTable.size(); ++i)
            b.add (morphTable[i].param->paramID + "=" + juce::String (bValues[i].load()));
        state.setProperty ("morphB", b.joinIntoString (";"), nullptr);
    }
    if (auto xml = state.createXml()) copyXmlToBinary (*xml, dest);
}

void HeisenBoxProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
    {
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto tree = juce::ValueTree::fromXml (*xml);
            apvts.replaceState (tree);
            presets.setCurrent (tree.getProperty ("presetName", "Init").toString(),
                                tree.getProperty ("presetCategory", "OTHER").toString(),
                                (bool) tree.getProperty ("presetUser", false),
                                (int) tree.getProperty ("presetFactory", -1));
            syncFlag->store (raw.sync->load() > 0.5f);

            locks.clear();
            locks.addTokens (tree.getProperty ("locks").toString(), ",", {});
            locks.removeEmptyStrings();

            const auto bStr = tree.getProperty ("morphB").toString();
            hasB.store (false);
            if (bStr.isNotEmpty())
            {
                for (size_t i = 0; i < morphTable.size(); ++i)
                    bValues[i].store (morphTable[i].raw->load());
                juce::StringArray items;
                items.addTokens (bStr, ";", {});
                for (auto& it : items)
                    for (size_t i = 0; i < morphTable.size(); ++i)
                        if (morphTable[i].param->paramID == it.upToFirstOccurrenceOf ("=", false, false))
                            bValues[i].store (it.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
                hasB.store (true);
            }
            undoManager.clearUndoHistory();
        }
    }
}

juce::AudioProcessorEditor* HeisenBoxProcessor::createEditor() { return new HeisenBoxEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HeisenBoxProcessor(); }
