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
    raw.seqOn = get (pid::seqOn);         raw.seqRate = get (pid::seqRate);     raw.seqSteps = get (pid::seqSteps);
    raw.midiMode = get (pid::midiMode);
    for (size_t f = 0; f < hg::NumFx; ++f)
        for (size_t k = 0; k < 3; ++k)
            fxRaw[f][k] = get (fx::paramIds[f][k]);   raw.freezeQuant = get (pid::freezeQuant);

    syncFlag->store (raw.sync->load() > 0.5f);

    // morph table: every parameter except morph/freeze can be blended towards B
    morphRaw = get (pid::morph);
    for (auto* prm : getParameters())
    {
        auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm);
        if (rp == nullptr || (int) morphTable.size() >= kMaxParams) continue;
        const bool discrete = dynamic_cast<juce::AudioParameterFloat*> (rp) == nullptr;
        const auto& id = rp->paramID;
        const bool morphable = id != pid::morph && id != pid::freeze && id != pid::freezeQuant && ! id.endsWith ("Src") && ! id.endsWith ("Dst")
                               && ! id.startsWith ("seq") && id != pid::midiMode;
        morphTable.push_back ({ apvts.getRawParameterValue (rp->paramID), rp, discrete, morphable });
    }

    // modulation matrix
    for (int i = 0; i < pid::numModSlots; ++i)
        modSlots[(size_t) i] = { get (pid::modSrc (i).toRawUTF8()), get (pid::modDst (i).toRawUTF8()), get (pid::modAmt (i).toRawUTF8()) };
    for (size_t t = 0; t < mod::targets.size(); ++t)
        targetTableIndex[t] = tableIndexOf (mod::targets[t].id);
    morphIndex = tableIndexOf (pid::morph);
    lfo1RateRaw = get (pid::lfo1Rate); lfo1ShapeRaw = get (pid::lfo1Shape);
    lfo2RateRaw = get (pid::lfo2Rate); lfo2ShapeRaw = get (pid::lfo2Shape);
    rndRateRaw  = get (pid::rndRate);
    for (auto& d : modDisplay) d.store (0.0f);
    for (auto& d : srcDisplay) d.store (0.0f);

    // default sequencer pattern
    const int defaultTrig[] = { 0, 3, 6, 8, 11, 14 };
    for (int lane = 0; lane < NumLanes; ++lane)
        for (int st = 0; st < kSteps; ++st)
            seq[(size_t) lane][(size_t) st].store (0);
    for (int st : defaultTrig) seq[Trig][(size_t) st].store (1);
    for (auto& step : plocks)
        for (auto& v : step) v.store (std::numeric_limits<float>::quiet_NaN());
    for (auto& row : fxGrid)
        for (auto& v : row) v.store (0);
    for (auto& d : fxDisplay) d.store (0.0f);
    seqToState();
    fxToState();
    presets.onStateLoaded = [this] { seqFromState(); fxFromState(); };
    apvts.state.addListener (this);
}

int HeisenBoxProcessor::tableIndexOf (const juce::String& id) const
{
    for (size_t i = 0; i < morphTable.size(); ++i)
        if (morphTable[i].param->paramID == id) return (int) i;
    return -1;
}

float HeisenBoxProcessor::P (std::atomic<float>* r) const
{
    const float a = r->load();
    for (size_t i = 0; i < morphTable.size(); ++i)
    {
        const auto& e = morphTable[i];
        if (e.raw != r) continue;

        float v = a;
        if (morphNow > 0.0f && e.morphable)
        {
            const float b = bValues[i].load();
            if (e.discrete) v = morphNow >= 0.5f ? b : a;
            else
            {
                const float na = e.param->convertTo0to1 (a), nb = e.param->convertTo0to1 (b);
                v = e.param->convertFrom0to1 (na + morphNow * (nb - na));
            }
        }
        if (modOffset[i] != 0.0f)
            v = e.param->convertFrom0to1 (juce::jlimit (0.0f, 1.0f, e.param->convertTo0to1 (v) + modOffset[i]));
        return v;
    }
    return a;
}

void HeisenBoxProcessor::updateMorph()
{
    if (! hasB.load() || morphRaw == nullptr) { morphNow = 0.0f; return; }
    const float off = morphIndex >= 0 ? modOffset[(size_t) morphIndex] : 0.0f;
    morphNow = juce::jlimit (0.0f, 1.0f, morphRaw->load() * 0.01f + off);
}

void HeisenBoxProcessor::updateModulation (int n, bool sync, bool playing, bool hasPpq, double ppq, double beatsPerSample,
                                           const juce::AudioBuffer<float>& input)
{
    auto periodBeats = [] (float norm) { return map::rateDivs[(size_t) map::rateDivIndex (norm)].beats; };
    auto advance = [&] (double& phase, float rateNorm, bool& wrapped)
    {
        const double old = phase;
        if (sync && playing && hasPpq)
        {
            const double per = periodBeats (rateNorm);
            phase = ppq / per - std::floor (ppq / per);
        }
        else
        {
            const double inc = sync ? beatsPerSample / periodBeats (rateNorm) : map::rateHz (rateNorm) / sampleRate;
            phase += inc * (double) n;
            phase -= std::floor (phase);
        }
        wrapped = phase < old;
    };
    auto shapeValue = [this] (double ph, int shape, float& sh, bool wrapped)
    {
        switch (shape)
        {
            case 1:  return (float) (1.0 - 4.0 * std::abs (ph - 0.5));
            case 2:  return (float) (1.0 - 2.0 * ph);
            case 3:  return ph < 0.5 ? 1.0f : -1.0f;
            case 4:  if (wrapped) sh = modRandom.nextFloat() * 2.0f - 1.0f; return sh;
            default: return (float) std::sin (juce::MathConstants<double>::twoPi * ph);
        }
    };

    bool w1 = false, w2 = false, wr = false;
    advance (lfo1Phase, lfo1RateRaw->load(), w1);
    advance (lfo2Phase, lfo2RateRaw->load(), w2);
    advance (rndPhase,  rndRateRaw->load(),  wr);
    if (wr) rndTarget = modRandom.nextFloat() * 2.0f - 1.0f;

    const float rndInc = (float) juce::jmin (1.0, (sync ? beatsPerSample / periodBeats (rndRateRaw->load())
                                                        : map::rateHz (rndRateRaw->load()) / sampleRate) * (double) n * 4.0);
    rndValue += rndInc * (rndTarget - rndValue);

    float peak = 0.0f;
    for (int c = 0; c < juce::jmin (2, input.getNumChannels()); ++c)
        peak = juce::jmax (peak, input.getMagnitude (c, 0, n));
    const float tau = peak > envValue ? 0.01f : 0.25f;
    envValue += (1.0f - std::exp (-(float) n / (tau * (float) sampleRate))) * (peak - envValue);

    const float src[5] = { 0.0f,
                           shapeValue (lfo1Phase, (int) lfo1ShapeRaw->load(), sh1, w1),
                           shapeValue (lfo2Phase, (int) lfo2ShapeRaw->load(), sh2, w2),
                           juce::jmin (1.0f, envValue * 2.0f),
                           rndValue };
    for (size_t k = 0; k < 5; ++k) srcDisplay[k].store (src[k], std::memory_order_relaxed);

    std::fill (modOffset.begin(), modOffset.end(), 0.0f);
    for (auto& slot : modSlots)
    {
        const int s = (int) slot.src->load();
        const int t = (int) slot.dst->load();
        if (s <= 0 || s > 4 || ! juce::isPositiveAndBelow (t, (int) mod::targets.size())) continue;
        const int idx = targetTableIndex[(size_t) t];
        if (idx < 0) continue;
        const float amt = slot.amt->load() * 0.01f;
        modOffset[(size_t) idx] += amt * (s == 3 ? src[s] : 0.5f * src[s]);
    }
    for (size_t i = 0; i < morphTable.size(); ++i)
        modDisplay[i].store (modOffset[i], std::memory_order_relaxed);
}

int HeisenBoxProcessor::assignModulation (int source, const juce::String& targetId)
{
    const int t = mod::targetIndex (targetId);
    if (t < 0 || source < 1 || source > 4) return -1;

    auto setParam = [this] (const juce::String& id, float plain)
    {
        if (auto* p = apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (plain));
    };

    // existing slot with this source -> target?
    for (int i = 0; i < pid::numModSlots; ++i)
        if ((int) modSlots[(size_t) i].src->load() == source && (int) modSlots[(size_t) i].dst->load() == t)
            return i;

    for (int i = 0; i < pid::numModSlots; ++i)
    {
        if ((int) modSlots[(size_t) i].src->load() == 0)
        {
            undoManager.beginNewTransaction ("Add modulation");
            setParam (pid::modDst (i), (float) t);
            setParam (pid::modAmt (i), 50.0f);
            setParam (pid::modSrc (i), (float) source);
            undoManager.beginNewTransaction();
            return i;
        }
    }
    return -1;
}

float HeisenBoxProcessor::getModOffset (const juce::String& id) const
{
    const int i = tableIndexOf (id);
    return i >= 0 ? modDisplay[(size_t) i].load (std::memory_order_relaxed) : 0.0f;
}

void HeisenBoxProcessor::setStep (int step, int lane, int value)
{
    if (! juce::isPositiveAndBelow (step, kSteps) || ! juce::isPositiveAndBelow (lane, (int) NumLanes)) return;
    seq[(size_t) lane][(size_t) step].store (value);
    seqToState();
}

void HeisenBoxProcessor::setFx (int f, int step, int value)
{
    if (! juce::isPositiveAndBelow (f, (int) hg::NumFx) || ! juce::isPositiveAndBelow (step, kSteps)) return;
    fxGrid[(size_t) f][(size_t) step].store (juce::jlimit (0, 2, value));
    fxToState();
}

void HeisenBoxProcessor::fxToState (juce::UndoManager* um)
{
    juce::StringArray rows;
    bool any = false;
    for (auto& row : fxGrid)
    {
        juce::String r;
        for (auto& v : row) { r << v.load(); any |= v.load() != 0; }
        rows.add (r);
    }
    apvts.state.setProperty ("fx", any ? rows.joinIntoString (";") : juce::String(), um);
}

void HeisenBoxProcessor::fxFromState()
{
    juce::StringArray rows;
    rows.addTokens (apvts.state.getProperty ("fx").toString(), ";", {});
    for (int f = 0; f < (int) hg::NumFx; ++f)
        for (int st = 0; st < kSteps; ++st)
        {
            const auto& row = rows[f];
            const int v = st < row.length() ? (int) (row[st] - '0') : 0;
            fxGrid[(size_t) f][(size_t) st].store (juce::jlimit (0, 2, v));
        }
}

void HeisenBoxProcessor::seqToState (juce::UndoManager* um)
{
    juce::StringArray steps;
    for (int st = 0; st < kSteps; ++st)
        steps.add (juce::String (seq[Trig][(size_t) st].load()) + "," + juce::String (seq[Reps][(size_t) st].load()) + ","
                   + juce::String (seq[Pitch][(size_t) st].load()) + "," + juce::String (seq[Rev][(size_t) st].load()));
    apvts.state.setProperty ("seq", steps.joinIntoString (";"), um);

    juce::StringArray locksOut;
    for (int st = 0; st < kSteps; ++st)
        for (int sl = 0; sl < plock::NumSlots; ++sl)
        {
            const float v = plocks[(size_t) st][(size_t) sl].load();
            if (! std::isnan (v)) locksOut.add (juce::String (st) + "." + plock::ids[(size_t) sl] + "=" + juce::String (v));
        }
    apvts.state.setProperty ("plocks", locksOut.joinIntoString (";"), um);
}

float HeisenBoxProcessor::getLock (int step, int slot) const
{
    if (! juce::isPositiveAndBelow (step, kSteps) || ! juce::isPositiveAndBelow (slot, (int) plock::NumSlots))
        return std::numeric_limits<float>::quiet_NaN();
    return plocks[(size_t) step][(size_t) slot].load();
}

void HeisenBoxProcessor::setLock (int step, int slot, float plain)
{
    if (! juce::isPositiveAndBelow (step, kSteps) || ! juce::isPositiveAndBelow (slot, (int) plock::NumSlots)) return;
    plocks[(size_t) step][(size_t) slot].store (plain);
    seqToState();
}

void HeisenBoxProcessor::clearLock (int step, int slot)
{
    setLock (step, slot, std::numeric_limits<float>::quiet_NaN());
}

void HeisenBoxProcessor::clearStepLocks (int step)
{
    if (! juce::isPositiveAndBelow (step, kSteps)) return;
    for (auto& v : plocks[(size_t) step]) v.store (std::numeric_limits<float>::quiet_NaN());
    seqToState();
}

bool HeisenBoxProcessor::stepHasLocks (int step) const
{
    if (! juce::isPositiveAndBelow (step, kSteps)) return false;
    for (auto& v : plocks[(size_t) step]) if (! std::isnan (v.load())) return true;
    return false;
}

void HeisenBoxProcessor::valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier& prop)
{
    // keeps the pattern in sync when the "seq" property changes outside setStep (undo/redo of a dice roll)
    if ((prop == juce::Identifier ("seq") || prop == juce::Identifier ("plocks")) && tree == apvts.state)
        seqFromState();
    if (prop == juce::Identifier ("fx") && tree == apvts.state)
        fxFromState();
}

void HeisenBoxProcessor::seqFromState()
{
    for (auto& step : plocks)
        for (auto& v : step) v.store (std::numeric_limits<float>::quiet_NaN());
    {
        juce::StringArray items;
        items.addTokens (apvts.state.getProperty ("plocks").toString(), ";", {});
        for (auto& it : items)
        {
            const int st = it.upToFirstOccurrenceOf (".", false, false).getIntValue();
            const int sl = plock::slotOf (it.fromFirstOccurrenceOf (".", false, false).upToFirstOccurrenceOf ("=", false, false));
            if (juce::isPositiveAndBelow (st, kSteps) && sl >= 0 && it.containsChar ('='))
                plocks[(size_t) st][(size_t) sl].store (it.fromFirstOccurrenceOf ("=", false, false).getFloatValue());
        }
    }

    const auto str = apvts.state.getProperty ("seq").toString();
    if (str.isEmpty()) { seqToState(); return; }
    juce::StringArray steps;
    steps.addTokens (str, ";", {});
    for (int st = 0; st < juce::jmin (kSteps, steps.size()); ++st)
    {
        juce::StringArray v;
        v.addTokens (steps[st], ",", {});
        for (int lane = 0; lane < NumLanes; ++lane)
            seq[(size_t) lane][(size_t) st].store (v[lane].getIntValue());
    }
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
        engine.setAnchorNormalised (req, windowSamplesFor (P (raw.sync) > 0.5f, sampleRate * 60.0 / hostBpm.load()));
}

double HeisenBoxProcessor::windowSamplesFor (bool sync, double samplesPerBeat) const
{
    const float seconds = P (raw.window);
    if (! sync) return seconds * sampleRate;
    const auto* prm = apvts.getParameter (pid::window);
    return map::windowDivs[(size_t) map::windowDivIndex (prm->convertTo0to1 (seconds))].beats * samplesPerBeat;
}

namespace
{
    std::unique_ptr<juce::PropertiesFile> openGlobalSettings()
    {
        juce::PropertiesFile::Options o;
        o.applicationName     = "settings";
        o.filenameSuffix      = ".xml";
        hg::PresetManager::userDataFolder();   // migrates the folder of the old company spelling first
        o.folderName          = juce::String (JucePlugin_Manufacturer) + juce::File::getSeparatorString() + JucePlugin_Name;
        o.osxLibrarySubFolder = "Application Support";
        o.storageFormat       = juce::PropertiesFile::storeAsXML;
        return std::make_unique<juce::PropertiesFile> (o);
    }
}

int HeisenBoxProcessor::getSavedEditorWidth (int fallback) const
{
    // 1) this instance (saved with the project), 2) last size used anywhere, 3) default
    const int own = (int) apvts.state.getProperty ("editorWidth", 0);
    if (own > 0) return own;
    if (auto settings = openGlobalSettings())
        if (const int last = settings->getIntValue ("editorWidth", 0); last > 0) return last;
    return fallback;
}

void HeisenBoxProcessor::setSavedEditorWidth (int width)
{
    if (width <= 0 || (int) apvts.state.getProperty ("editorWidth", 0) == width) return;
    apvts.state.setProperty ("editorWidth", width, nullptr);
    if (auto settings = openGlobalSettings())
    {
        settings->setValue ("editorWidth", width);
        settings->saveIfNeeded();
    }
}

void HeisenBoxProcessor::randomise()
{
    juce::Random rnd;
    auto set = [this] (const juce::String& id, float plain)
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

    // ---- modulation matrix (optional)
    if (getDiceInclude (DiceMatrix))
    {
        set (pid::lfo1Rate, range (0.1f, 0.75f));
        set (pid::lfo1Shape, (float) rnd.nextInt (5));
        set (pid::lfo2Rate, range (0.2f, 0.9f));
        set (pid::lfo2Shape, (float) rnd.nextInt (5));
        set (pid::rndRate, range (0.2f, 0.85f));

        // targets: never a locked knob, never Mix, Morph only when a B snapshot exists
        juce::Array<int> candidates;
        for (int t = 0; t < (int) mod::targets.size(); ++t)
        {
            const juce::String id (mod::targets[(size_t) t].id);
            if (isLocked (id) || id == pid::mix || (id == pid::morph && ! hasB.load())) continue;
            candidates.add (t);
        }
        for (int i = candidates.size() - 1; i > 0; --i)
            candidates.swap (i, rnd.nextInt (i + 1));

        const int count = juce::jmin (candidates.size(), 1 + rnd.nextInt (4));
        for (int i = 0; i < pid::numModSlots; ++i)
        {
            if (i < count)
            {
                const int t = candidates[i];
                const bool isPitch = juce::String (mod::targets[(size_t) t].id) == pid::pitch;
                const float amount = (isPitch ? range (4.0f, 20.0f) : range (15.0f, 60.0f)) * (chance (0.3f) ? -1.0f : 1.0f);
                set (pid::modDst (i), (float) t);
                set (pid::modAmt (i), amount);
                set (pid::modSrc (i), pick ({ 1.0f, 1.0f, 2.0f, 2.0f, 4.0f, 4.0f, 3.0f }));
            }
            else
            {
                set (pid::modSrc (i), 0.0f);
            }
        }
    }

    // ---- sequencer (optional)
    if (getDiceInclude (DiceSeq))
    {
        set (pid::seqOn, 1.0f);
        set (pid::seqRate, pick ({ 1.0f, 1.0f, 1.0f, 0.0f, 2.0f }));   // mostly 1/16
        set (pid::seqSteps, pick ({ 3.0f, 3.0f, 3.0f, 1.0f }));        // mostly 16 steps

        const int scaleMode = (int) apvts.getRawParameterValue (pid::scale)->load();
        auto pitchJump = [&]() -> int
        {
            switch (scaleMode)
            {
                case 6:  return (int) pick ({ 12.0f, -12.0f });
                case 5:  return (int) pick ({ 7.0f, -5.0f, 12.0f, -12.0f });
                case 0:  return (int) pick ({ 12.0f, -12.0f, 7.0f, -5.0f, 5.0f });
                default: return (int) pick ({ 12.0f, -12.0f, 7.0f, -5.0f, 5.0f, 3.0f, -2.0f, 2.0f });
            }
        };

        std::array<std::array<int, kSteps>, NumLanes> pat {};
        int triggers = 0;
        for (int st = 0; st < kSteps; ++st)
        {
            const float p = st % 4 == 0 ? 0.35f : (st % 2 == 1 ? 0.55f : 0.4f);   // bias towards off-beats
            if (! chance (p)) continue;
            ++triggers;
            pat[Trig][(size_t) st]  = 1;
            pat[Reps][(size_t) st]  = chance (0.6f) ? 0 : (int) pick ({ 2.0f, 2.0f, 4.0f, 4.0f, 8.0f });
            pat[Pitch][(size_t) st] = chance (0.75f) ? 0 : pitchJump();
            pat[Rev][(size_t) st]   = chance (0.15f) ? 1 : 0;
        }
        for (int st = 0; triggers < 3 && st < kSteps; st += 3)
            if (pat[Trig][(size_t) st] == 0) { pat[Trig][(size_t) st] = 1; ++triggers; }

        for (int lane = 0; lane < NumLanes; ++lane)
            for (int st = 0; st < kSteps; ++st)
                seq[(size_t) lane][(size_t) st].store (pat[(size_t) lane][(size_t) st]);
        for (auto& step : plocks)                                   // a new pattern starts without locks
            for (auto& v : step) v.store (std::numeric_limits<float>::quiet_NaN());
    }

    // ---- FX section (optional)
    if (getDiceInclude (DiceFx))
    {
        set (pid::fxDlyTime, pick ({ 1.0f, 3.0f, 4.0f, 5.0f, 5.0f, 6.0f, 7.0f }));
        set (pid::fxDlyFb,   range (20.0f, 75.0f));
        set (pid::fxDlyMix,  range (25.0f, 60.0f));
        set (pid::fxRevSize, range (30.0f, 100.0f));
        set (pid::fxRevTone, range (20.0f, 80.0f));
        set (pid::fxRevMix,  range (25.0f, 60.0f));
        set (pid::fxCrBits,  (float) juce::roundToInt (range (3.0f, 10.0f)));
        set (pid::fxCrRate,  range (0.0f, 80.0f));
        set (pid::fxCrMix,   range (60.0f, 100.0f));
        set (pid::fxDrAmt,   range (25.0f, 90.0f));
        set (pid::fxDrTone,  range (25.0f, 85.0f));
        set (pid::fxDrMix,   range (60.0f, 100.0f));
        set (pid::fxChRate,  range (0.1f, 3.0f, 2.0f));
        set (pid::fxChDepth, range (30.0f, 100.0f));
        set (pid::fxChMix,   range (60.0f, 100.0f));

        int cells = 0;
        for (size_t f = 0; f < NumFx; ++f)
        {
            const float density = pick ({ 0.0f, 0.0f, 0.08f, 0.12f, 0.2f });
            for (size_t st = 0; st < (size_t) kSteps; ++st)
            {
                const int v = chance (density) ? (chance (0.5f) ? 1 : 2) : 0;
                fxGrid[f][st].store (v);
                cells += v != 0;
            }
        }
        for (int k = 0; cells < 2 && k < 4; ++k, ++cells)                 // at least two moments
            fxGrid[(size_t) rnd.nextInt ((int) NumFx)][(size_t) (3 + 4 * k)].store (2);
    }

    // flush the parameter changes into the state now, so that they land in the same undo step
    apvts.copyState();
    if (getDiceInclude (DiceSeq))
        seqToState (&undoManager);
    if (getDiceInclude (DiceFx))
        fxToState (&undoManager);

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
            if (r == 0.0f) r = 0.0f;   // no "-0 st" for tiny negative values
            return (r > 0 ? "+" : "") + String (r, std::abs (r - std::round (r)) < 0.05f ? 0 : 1) + " st";
        })));

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::direction, v }, "Direction",
        StringArray { "Fwd", "Rev", "Bounce", "Random" }, 0));

    layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::xfade, v }, "X-Fade",
        NormalisableRange<float> (0.0f, 100.0f, 0.1f), 30.0f, pctAttr));

    {
        NormalisableRange<float> winRange (0.05f, 8.0f, 0.0f, 0.4f);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::window, v }, "Buffer", winRange, 2.0f,
            AudioParameterFloatAttributes().withLabel ("s").withStringFromValueFunction ([sync, winRange] (float x, int)
            {
                if (sync->load()) return String (map::windowDivs[(size_t) map::windowDivIndex (winRange.convertTo0to1 (x))].name);
                return x < 1.0f ? String (roundToInt (x * 1000.0f)) + " ms" : String (x, 2) + " s";
            })));
    }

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
        { if (std::abs (x) < 0.05f) x = 0.0f;   // no "-0.0 dB"
          return (x > 0.05f ? "+" : "") + String (x, 1) + " dB"; })));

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

    // modulation matrix
    rateParam (pid::lfo1Rate, "LFO 1 Rate", 0.3);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::lfo1Shape, v }, "LFO 1 Shape", mod::lfoShapes, 0));
    rateParam (pid::lfo2Rate, "LFO 2 Rate", 2.0);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::lfo2Shape, v }, "LFO 2 Shape", mod::lfoShapes, 1));
    rateParam (pid::rndRate, "Random Rate", 1.0);
    for (int i = 0; i < pid::numModSlots; ++i)
    {
        const auto n = "Mod " + String (i + 1);
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::modSrc (i), v }, n + " Source", mod::sourceNames, 0));
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::modDst (i), v }, n + " Target", mod::targetNames(), 0));
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::modAmt (i), v }, n + " Amount",
            NormalisableRange<float> (-100.0f, 100.0f, 0.1f), 50.0f,
            AudioParameterFloatAttributes().withLabel ("%").withStringFromValueFunction ([] (float x, int)
            { return (x > 0 ? "+" : "") + String (roundToInt (x)) + " %"; })));
    }

    // sequencer + MIDI
    layout.add (std::make_unique<AudioParameterBool> (ParameterID { pid::seqOn, v }, "Sequencer", false));
    StringArray seqRateNames;
    for (auto& d : mod::seqRates) seqRateNames.add (d.name);
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::seqRate, v }, "Seq Rate", seqRateNames, 1));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::seqSteps, v }, "Seq Steps", StringArray { "4", "8", "12", "16" }, 3));
    // ---- FX section
    {
        StringArray delayNames;
        for (auto& d : fx::delayDivs) delayNames.add (d.name);
        layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::fxDlyTime, v }, "Delay Time", delayNames, 5));
        auto pctParam = [&] (const char* id, const char* name, float def, float maxV = 100.0f)
        {
            layout.add (std::make_unique<AudioParameterFloat> (ParameterID { id, v }, name,
                NormalisableRange<float> (0.0f, maxV, 0.1f), def, pctAttr));
        };
        pctParam (pid::fxDlyFb, "Delay Feedback", 45.0f, 95.0f);
        pctParam (pid::fxDlyMix, "Delay Mix", 35.0f);
        pctParam (pid::fxRevSize, "Reverb Size", 60.0f);
        pctParam (pid::fxRevTone, "Reverb Tone", 50.0f);
        pctParam (pid::fxRevMix, "Reverb Mix", 35.0f);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::fxCrBits, v }, "Crush Bits",
            NormalisableRange<float> (1.0f, 16.0f, 1.0f), 6.0f,
            AudioParameterFloatAttributes().withLabel ("bit").withStringFromValueFunction ([] (float x, int)
            { return String (roundToInt (x)) + " bit"; })));
        pctParam (pid::fxCrRate, "Crush Rate", 40.0f);
        pctParam (pid::fxCrMix, "Crush Mix", 100.0f);
        pctParam (pid::fxDrAmt, "Drive Amount", 50.0f);
        pctParam (pid::fxDrTone, "Drive Tone", 50.0f);
        pctParam (pid::fxDrMix, "Drive Mix", 100.0f);
        layout.add (std::make_unique<AudioParameterFloat> (ParameterID { pid::fxChRate, v }, "Chorus Rate",
            NormalisableRange<float> (0.05f, 5.0f, 0.0f, 0.4f), 0.6f,
            AudioParameterFloatAttributes().withLabel ("Hz").withStringFromValueFunction ([] (float x, int)
            { return String (x, x < 1.0f ? 2 : 1) + " Hz"; })));
        pctParam (pid::fxChDepth, "Chorus Depth", 60.0f);
        pctParam (pid::fxChMix, "Chorus Mix", 100.0f);
    }

    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::freezeQuant, v }, "Freeze Quantize",
        StringArray { "Off", "Beat", "Bar" }, 0));
    layout.add (std::make_unique<AudioParameterChoice> (ParameterID { pid::midiMode, v }, "MIDI Mode",
        StringArray { "Off", "Gate", "Pitch", "Freeze" }, 0));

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
    fxChain.prepare (sr);
    lastClockIndex = std::numeric_limits<juce::int64>::min();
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
    lenLfo = pitchLfo = filterLfo = gateLfo = {};
    lfo1Phase = lfo2Phase = rndPhase = 0.0;
    sh1 = sh2 = rndValue = rndTarget = envValue = 0.0f;
    std::fill (modOffset.begin(), modOffset.end(), 0.0f);
    seqWet = 1.0f; midiGate = 1.0f; stepActive = false; activeStep = -1; seqFreePos = 0.0;
    lastSeqIndex = std::numeric_limits<juce::int64>::min();
    notesHeld.fill (false); heldCount = 0; midiPitch = 0; midiFreeze = false;
    fbNow = raw.feedback->load() * 0.01f; diffNow = raw.diffusion->load() * 0.01f; resoNow = raw.resonance->load() * 0.01f;
    freezeActive = false; lastFreezeIndex = std::numeric_limits<juce::int64>::min(); freezeArmed.store (false);
    lastGridIndex = std::numeric_limits<juce::int64>::min();
    coefCountdown = 0;
}

void HeisenBoxProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;
    const int n = buffer.getNumSamples();
    const int numCh = juce::jmin (2, buffer.getNumChannels());
    if (numCh == 0 || n == 0) return;

    // ---- host tempo
    double bpm = 120.0, ppq = 0.0, barStart = 0.0;
    int beatsPerBar = 4;
    bool playing = false, hasPpq = false;
    if (auto* ph = getPlayHead())
    {
        if (auto pos = ph->getPosition())
        {
            if (auto b = pos->getBpm()) bpm = juce::jlimit (20.0, 999.0, *b);
            if (auto p = pos->getPpqPosition()) { ppq = *p; hasPpq = true; }
            if (auto bs = pos->getPpqPositionOfLastBarStart()) barStart = *bs;
            if (auto ts = pos->getTimeSignature())
                if (ts->numerator > 0 && ts->denominator > 0)
                    beatsPerBar = juce::jmax (1, juce::roundToInt (ts->numerator * 4.0 / ts->denominator));
            playing = pos->getIsPlaying();
        }
    }
    hostBpm.store (bpm);

    const double samplesPerBeat = sampleRate * 60.0 / bpm;
    const double beatsPerSample = 1.0 / samplesPerBeat;

    updateModulation (n, raw.sync->load() > 0.5f, playing, hasPpq, ppq, beatsPerSample, buffer);
    updateMorph();
    applyPendingAnchor();
    const bool sync = P (raw.sync) > 0.5f;
    syncFlag->store (sync);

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
    gs.window        = windowSamplesFor (sync, samplesPerBeat);

    // ---- freeze, optionally quantised to the next beat / bar while the host is playing
    const bool freezeRequest = P (raw.freeze) > 0.5f;
    const int  freezeQuant   = (int) P (raw.freezeQuant);
    const bool quantiseFreeze = freezeQuant > 0 && playing && hasPpq;
    const double freezeGrid  = freezeQuant == 1 ? 1.0 : (double) beatsPerBar;
    if (! quantiseFreeze) { freezeActive = freezeRequest; lastFreezeIndex = std::numeric_limits<juce::int64>::min(); }
    gs.freeze = freezeActive;
    gs.shuffle       = P (raw.shuffle) * 0.01;
    gs.randomize     = P (raw.randomize) * 0.01;
    gs.lenModDepth   = P (raw.lenModDepth) * 0.01;
    gs.pitchModDepth = P (raw.pitchModDepth);
    gs.density       = (int) P (raw.density);
    gs.spray         = P (raw.spray) * 0.001 * sampleRate;
    gs.width         = P (raw.width) * 0.01;
    gs.shape         = (int) P (raw.shape);
    gs.scale         = (int) P (raw.scale);

    const float feedbackBase  = P (raw.feedback) * 0.01f;
    const float diffusionBase = P (raw.diffusion) * 0.01f;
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
    const float resoBase = P (raw.resonance) * 0.01f;
    const float cutoffBase = P (raw.cutoff), mixBase = P (raw.mix) * 0.01f;
    float fbTarget = feedbackBase, diffTarget = diffusionBase, resoTarget = resoBase;
    const float paramCoef = 1.0f - std::exp (-1.0f / (0.005f * (float) sampleRate));
    const float lfoDepth = P (raw.lfoDepth) * 0.01f;
    const float gateCoef = 1.0f - std::exp (-1.0f / (0.002f * (float) sampleRate));

    outSmooth.setTargetValue (juce::Decibels::decibelsToGain (P (raw.output)));

    auto* chL = buffer.getWritePointer (0);
    auto* chR = numCh > 1 ? buffer.getWritePointer (1) : nullptr;

    // ---- sequencer + MIDI state for this block
    const bool  seqOn    = raw.seqOn != nullptr && P (raw.seqOn) > 0.5f;
    const double stepBeats = mod::seqRates[(size_t) juce::jlimit (0, 3, (int) P (raw.seqRate))].beats;
    const int   numSteps = 4 * (1 + juce::jlimit (0, 3, (int) P (raw.seqSteps)));
    const int   midiMode = (int) P (raw.midiMode);
    if (! seqOn) { stepActive = false; activeStep = -1; lastSeqIndex = std::numeric_limits<juce::int64>::min(); seqCurrent.store (-1); }
    if (midiMode == 0) { heldCount = 0; notesHeld.fill (false); midiFreeze = false; midiPitch = 0; }
    const float wetCoef = 1.0f - std::exp (-1.0f / (0.003f * (float) sampleRate));

    GrainSettings cur = gs;
    auto rebuild = [&]
    {
        cur = gs;
        if (seqOn && stepActive && activeStep >= 0)
        {
            const int reps = seq[Reps][(size_t) activeStep].load();
            if (reps > 0) cur.repeats = reps;
            cur.pitchSemis += (double) seq[Pitch][(size_t) activeStep].load();
            if (seq[Rev][(size_t) activeStep].load() != 0) cur.direction = 1;
        }
        if (midiMode == 2) cur.pitchSemis += (double) midiPitch;
        if (midiMode == 3) cur.freeze = cur.freeze || midiFreeze;

        // parameter locks of the active step replace the knob values (only on steps with TRIG on)
        float cutoffT = cutoffBase, mixT = mixBase;
        fbTarget = feedbackBase; diffTarget = diffusionBase; resoTarget = resoBase;
        if (seqOn && stepActive && activeStep >= 0)
        {
            auto lockOr = [&] (int slot, float base) { const float v = plocks[(size_t) activeStep][(size_t) slot].load(); return std::isnan (v) ? base : v; };
            cur.density = juce::jlimit (1, 16, juce::roundToInt (lockOr (plock::Density, (float) gs.density)));
            cur.spray   = (double) lockOr (plock::Spray, (float) (gs.spray / (0.001 * sampleRate))) * 0.001 * sampleRate;
            cur.width   = (double) lockOr (plock::Width, (float) (gs.width * 100.0)) * 0.01;
            const float pitchLock = plocks[(size_t) activeStep][(size_t) plock::Pitch].load();
            if (! std::isnan (pitchLock)) cur.pitchSemis += (double) pitchLock - gs.pitchSemis;
            cutoffT    = lockOr (plock::Cutoff, cutoffBase);
            resoTarget = lockOr (plock::Resonance, resoBase * 100.0f) * 0.01f;
            fbTarget   = lockOr (plock::Feedback, feedbackBase * 100.0f) * 0.01f;
            diffTarget = lockOr (plock::Diffusion, diffusionBase * 100.0f) * 0.01f;
            mixT       = lockOr (plock::Mix, mixBase * 100.0f) * 0.01f;
        }
        cutoffSmooth.setTargetValue (cutoffT);
        mixSmooth.setTargetValue (mixT);
    };
    rebuild();

    // ---- FX section: settings for this block, targets per step / hold pad
    FxSettings fxs;
    fxs.delaySamples  = (float) (fx::delayDivs[(size_t) juce::jlimit (0, (int) fx::delayDivs.size() - 1, (int) P (fxRaw[FxDelay][0]))].beats
                                 * samplesPerBeat);
    fxs.delayFeedback = P (fxRaw[FxDelay][1]) * 0.01f;
    fxs.reverbSize    = P (fxRaw[FxReverb][0]) * 0.01f;
    fxs.reverbTone    = P (fxRaw[FxReverb][1]) * 0.01f;
    fxs.crushBits     = P (fxRaw[FxCrush][0]);
    fxs.crushRate     = P (fxRaw[FxCrush][1]) * 0.01f;
    fxs.driveAmount   = P (fxRaw[FxDrive][0]) * 0.01f;
    fxs.driveTone     = P (fxRaw[FxDrive][1]) * 0.01f;
    fxs.chorusRateHz  = P (fxRaw[FxChorus][0]);
    fxs.chorusDepth   = P (fxRaw[FxChorus][1]) * 0.01f;
    std::array<float, NumFx> fxMix {};
    for (size_t f = 0; f < NumFx; ++f) fxMix[f] = P (fxRaw[f][2]) * 0.01f;
    const int holdMask = fxHold.load();
    int fxStep = lastClockIndex == std::numeric_limits<juce::int64>::min()
                     ? -1 : (int) (((lastClockIndex % numSteps) + numSteps) % numSteps);
    std::array<float, NumFx> fxTargets {};
    auto updateFxTargets = [&]
    {
        for (size_t f = 0; f < NumFx; ++f)
        {
            const int cell = fxStep >= 0 ? fxGrid[f][(size_t) fxStep].load() : 0;
            float level = cell == 2 ? 1.0f : cell == 1 ? 0.5f : 0.0f;
            if ((holdMask >> f) & 1) level = 1.0f;                     // hold pad = full strength
            fxTargets[f] = level * fxMix[f];
        }
        fxCurrent.store (fxStep);
    };
    updateFxTargets();

    auto midiIt = midiMessages.cbegin();
    const auto midiEnd = midiMessages.cend();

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

        // ---- quantised freeze: switch exactly on the beat / bar
        if (quantiseFreeze)
        {
            const double beat = ppq + (double) i * beatsPerSample;
            const auto idx = (juce::int64) std::floor ((beat - barStart) / freezeGrid + 1e-9);
            const bool boundary = lastFreezeIndex != std::numeric_limits<juce::int64>::min() && idx != lastFreezeIndex;
            lastFreezeIndex = idx;
            if (boundary && freezeRequest != freezeActive)
            {
                freezeActive = freezeRequest;
                gs.freeze = freezeActive;
                if (freezeActive)
                    engine.setAnchorNormalised (0.0, gs.window);   // loop the last window, starting on the grid
                rebuild();
            }
        }

        // ---- MIDI (sample accurate)
        while (midiIt != midiEnd && (*midiIt).samplePosition <= i)
        {
            const auto msg = (*midiIt).getMessage();
            ++midiIt;
            if (midiMode == 0) continue;
            if (msg.isNoteOn())
            {
                const int note = msg.getNoteNumber();
                if (! notesHeld[(size_t) note]) { notesHeld[(size_t) note] = true; ++heldCount; }
                midiPitch = note - 60;
                midiFreeze = true;
                engine.retrigger();
                rebuild();
            }
            else if (msg.isNoteOff())
            {
                const int note = msg.getNoteNumber();
                if (notesHeld[(size_t) note]) { notesHeld[(size_t) note] = false; --heldCount; }
                if (heldCount <= 0) { heldCount = 0; midiFreeze = false; rebuild(); }
            }
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
            {
                notesHeld.fill (false); heldCount = 0; midiFreeze = false; rebuild();
            }
        }

        // ---- step clock (shared by the step sequencer and the FX grid)
        juce::int64 idx;
        if (playing && hasPpq)
            idx = (juce::int64) std::floor ((ppq + (double) i * beatsPerSample) / stepBeats + 1e-9);
        else
        {
            seqFreePos += beatsPerSample / stepBeats;
            idx = (juce::int64) std::floor (seqFreePos);
        }
        if (idx != lastClockIndex)
        {
            lastClockIndex = idx;
            fxStep = (int) (((idx % numSteps) + numSteps) % numSteps);
            updateFxTargets();
        }

        // ---- step sequencer
        if (seqOn)
        {
            if (idx != lastSeqIndex)
            {
                lastSeqIndex = idx;
                activeStep = (int) (((idx % numSteps) + numSteps) % numSteps);
                stepActive = seq[Trig][(size_t) activeStep].load() != 0;
                if (stepActive) engine.retrigger();
                seqCurrent.store (activeStep);
                rebuild();
            }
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
        fbNow   += paramCoef * (fbTarget - fbNow);
        diffNow += paramCoef * (diffTarget - diffNow);
        resoNow += paramCoef * (resoTarget - resoNow);
        if (fbNow > 1.0e-5f)
        {
            recL += fbNow * std::tanh (fbL);
            recR += fbNow * std::tanh (fbR);
        }

        float wl, wr;
        engine.process (recL, recR, wl, wr, cur, sine (lenLfo.phase), tri (pitchLfo.phase), gridTick);

        // ---- diffusion (allpass smear)
        if (diffNow > 1.0e-4f)
        {
            const float diffusion = diffNow;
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
                svfK = 2.0f - 1.96f * resoNow;   // Q 0.5 .. 50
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
        // wet is muted on inactive sequencer steps and (MIDI gate/pitch mode) without held notes
        const float seqTarget  = seqOn ? (stepActive ? 1.0f : 0.0f) : 1.0f;
        const float midiTarget = (midiMode == 1 || midiMode == 2) ? (heldCount > 0 ? 1.0f : 0.0f) : 1.0f;
        seqWet   += wetCoef * (seqTarget - seqWet);
        midiGate += wetCoef * (midiTarget - midiGate);

        const float m = mixSmooth.getNextValue() * seqWet * midiGate;
        const float o = outSmooth.getNextValue();
        float mixL = inL * (1.0f - m) + wl * m;
        float mixR = inR * (1.0f - m) + wr * m;
        fxChain.process (mixL, mixR, fxTargets, fxs);                  // FX on the mixed signal (spectacular moments)
        const float outL = mixL * o;
        const float outR = mixR * o;

        if (chR) { chL[i] = outL; chR[i] = outR; }
        else     { chL[i] = 0.5f * (outL + outR); }
    }

    for (int c = 2; c < buffer.getNumChannels(); ++c) buffer.clear (c, 0, n);

    // oscilloscope in the header: keep the last output samples (read by the editor)
    {
        int w = scopeWrite.load (std::memory_order_relaxed);
        for (int i = 0; i < n; ++i)
            scopeRing[(size_t) ((w + i) & (kScopeSize - 1))] = chR ? 0.5f * (chL[i] + chR[i]) : chL[i];
        scopeWrite.store ((w + n) & (kScopeSize - 1), std::memory_order_release);
    }

    engine.publishDisplayState (gs.window);
    for (int f = 0; f < (int) NumFx; ++f) fxDisplay[(size_t) f].store (fxChain.getAmount (f));
    midiActive.store (heldCount > 0);

    // beat grid for the buffer view (the ppq of the newest recorded sample)
    freezeArmed.store (quantiseFreeze && freezeRequest != freezeActive);
    if (! freezeActive) ppqAtWrite = ppq + (double) n * beatsPerSample;
    gridVisible.store (sync && playing && hasPpq);
    gridPpq.store (ppqAtWrite);
    gridBpm.store (bpm);
    gridBarStart.store (barStart);
    gridBeatsPerBar.store (beatsPerBar);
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

            // push every value explicitly: replaceState skips parameters whose stored (denormalised)
            // value did not change, which can leave e.g. a bool at an in-between normalised value
            for (auto* prm : getParameters())
                if (auto* rp = dynamic_cast<juce::RangedAudioParameter*> (prm))
                {
                    auto child = tree.getChildWithProperty ("id", rp->paramID);
                    const float target = child.isValid() && child.hasProperty ("value")
                                             ? rp->convertTo0to1 ((float) child["value"]) : rp->getDefaultValue();
                    if (rp->getValue() != target) rp->setValueNotifyingHost (target);
                }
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
            seqFromState();
            fxFromState();
            undoManager.clearUndoHistory();
        }
    }
}

juce::AudioProcessorEditor* HeisenBoxProcessor::createEditor() { return new HeisenBoxEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new HeisenBoxProcessor(); }

int HeisenBoxProcessor::readScope (float* dest, int maxSamples) const
{
    const int count = juce::jmin (maxSamples, kScopeSize / 2);
    const int end = scopeWrite.load (std::memory_order_acquire);
    for (int i = 0; i < count; ++i)
        dest[i] = scopeRing[(size_t) ((end - count + i) & (kScopeSize - 1))];
    return count;
}
