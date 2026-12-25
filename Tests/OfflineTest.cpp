// Offline test: runs the processor without a host, checks pass-through accuracy,
// renders every factory preset to WAV and checks for NaN/Inf/excessive levels.
// Optional: renders a screenshot of the editor (needs a display / Xvfb).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

using namespace juce;

namespace
{
    // simulated host transport
    struct TestPlayHead : public AudioPlayHead
    {
        double ppq = 0.0, bpm = 120.0;
        bool playing = true;
        Optional<PositionInfo> getPosition() const override
        {
            PositionInfo info;
            info.setBpm (bpm);
            info.setPpqPosition (ppq);
            info.setPpqPositionOfLastBarStart (std::floor (ppq / 4.0) * 4.0);
            info.setTimeSignature (TimeSignature { 4, 4 });
            info.setIsPlaying (playing);
            return info;
        }
    };

    constexpr double sr = 48000.0;
    constexpr int block = 512;

    AudioBuffer<float> makeTestSignal (int numSamples)
    {
        // drum-ish loop at 120 bpm: kick on beats, hat on 8ths, plus a melody
        AudioBuffer<float> b (2, numSamples);
        b.clear();
        Random rnd (1);
        const int beat = (int) (sr * 0.5);
        double ph = 0.0;
        const double notes[] = { 220.0, 261.63, 329.63, 392.0, 329.63, 261.63, 196.0, 246.94 };
        for (int i = 0; i < numSamples; ++i)
        {
            const int inBeat = i % beat;
            const int beatIdx = i / beat;
            float s = 0.0f;
            const float tk = (float) inBeat / (float) sr;
            s += 0.8f * std::exp (-tk * 18.0f) * std::sin (2.0f * MathConstants<float>::pi * (50.0f + 120.0f * std::exp (-tk * 40.0f)) * tk);
            const int inHalf = i % (beat / 2);
            s += 0.15f * std::exp (-(float) inHalf / (float) sr * 70.0f) * (rnd.nextFloat() * 2.0f - 1.0f);
            ph += notes[beatIdx % 8] / sr;
            s += 0.18f * (float) std::sin (MathConstants<double>::twoPi * ph) * std::exp (-tk * 3.0f);
            b.setSample (0, i, s);
            b.setSample (1, i, s);
        }
        return b;
    }

    struct Result { float peak = 0, rms = 0; bool finite = true; };

    Result render (HeisenBoxProcessor& p, const AudioBuffer<float>& in, AudioBuffer<float>& out)
    {
        out.makeCopyOf (in);
        MidiBuffer midi;
        Result r;
        for (int pos = 0; pos < out.getNumSamples(); pos += block)
        {
            const int n = jmin (block, out.getNumSamples() - pos);
            AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, n);
            p.processBlock (view, midi);
        }
        double sum = 0;
        for (int c = 0; c < 2; ++c)
            for (int i = 0; i < out.getNumSamples(); ++i)
            {
                const float v = out.getSample (c, i);
                if (! std::isfinite (v)) r.finite = false;
                r.peak = jmax (r.peak, std::abs (v));
                sum += (double) v * v;
            }
        r.rms = (float) std::sqrt (sum / (2.0 * out.getNumSamples()));
        return r;
    }

    void writeWav (const AudioBuffer<float>& b, const File& f)
    {
        f.deleteFile();
        WavAudioFormat wav;
        std::unique_ptr<OutputStream> os (f.createOutputStream().release());
        if (os == nullptr) return;
        if (auto w = wav.createWriterFor (os, AudioFormatWriterOptions().withSampleRate (sr).withNumChannels (2).withBitsPerSample (24)))
            w->writeFromAudioSampleBuffer (b, 0, b.getNumSamples());
    }
}

int main (int argc, char** argv)
{
    ScopedJuceInitialiser_GUI gui;
    const File outDir = File::getCurrentWorkingDirectory().getChildFile ("test-output");
    outDir.createDirectory();
    int failures = 0;

    HeisenBoxProcessor p;
    p.setPlayConfigDetails (2, 2, sr, block);
    p.prepareToPlay (sr, block);

    const auto input = makeTestSignal ((int) (sr * 8.0));
    writeWav (input, outDir.getChildFile ("00 Input.wav"));

    // 1) pass-through check with Init preset (offset 100 %, repeats 1, pitch 0)
    {
        p.presets.loadFactory (0);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out;
        render (p, input, out);
        double bestErr = 1e9; int bestLag = 0;
        for (int lag = 0; lag < 16; ++lag)
        {
            double err = 0, ref = 0;
            for (int i = (int) sr; i < input.getNumSamples() - 16; ++i)
            {
                const double d = out.getSample (0, i + lag) - input.getSample (0, i);
                err += d * d; ref += (double) input.getSample (0, i) * input.getSample (0, i);
            }
            const double rel = std::sqrt (err / ref);
            if (rel < bestErr) { bestErr = rel; bestLag = lag; }
        }
        const bool ok = bestErr < 0.01;
        std::printf ("[%s] pass-through: latency %d samples, rel. error %.5f\n", ok ? " OK " : "FAIL", bestLag, bestErr);
        if (! ok) ++failures;
    }

    // 1b) dense cloud without chaos must still be (nearly) transparent
    {
        p.presets.loadFactory (0);
        p.apvts.getParameter (hg::pid::density)->setValueNotifyingHost (p.apvts.getParameter (hg::pid::density)->convertTo0to1 (4.0f));
        p.apvts.getParameter (hg::pid::xfade)->setValueNotifyingHost (1.0f);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out;
        render (p, input, out);
        double err = 0, ref = 0;
        for (int i = (int) sr; i < input.getNumSamples() - 16; ++i)
        {
            const double d = out.getSample (0, i + 3) - input.getSample (0, i);
            err += d * d; ref += (double) input.getSample (0, i) * input.getSample (0, i);
        }
        const double rel = std::sqrt (err / ref);
        const bool ok = rel < 0.02;
        std::printf ("[%s] density 4 coherent: rel. error %.5f\n", ok ? " OK " : "FAIL", rel);
        if (! ok) ++failures;
    }

    // 1c) scale quantiser
    {
        using E = hg::GrainEngine;
        const bool ok = E::quantise (1.2, 2) == 2.0 && E::quantise (-1.0, 4) == 0.0 && E::quantise (6.0, 5) == 7.0
                     && E::quantise (13.4, 3) == 14.0 && E::quantise (5.0, 6) == 0.0 && E::quantise (0.3, 0) == 0.3;
        std::printf ("[%s] scale quantiser\n", ok ? " OK " : "FAIL");
        if (! ok) ++failures;
    }

    // 2) every factory preset
    for (int i = 0; i < p.presets.getNumFactory(); ++i)
    {
        p.presets.loadFactory (i);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out;
        const auto r = render (p, input, out);
        const bool ok = r.finite && r.peak < 4.0f && r.rms > 0.005f;
        std::printf ("[%s] %-18s peak %.3f  rms %.3f\n", ok ? " OK " : "FAIL",
                     p.presets.getCurrentName().toRawUTF8(), r.peak, r.rms);
        if (! ok) ++failures;
        writeWav (out, outDir.getChildFile (File::createLegalFileName (String (i + 1).paddedLeft ('0', 2) + " " + p.presets.getCurrentName().replace ("/", "-") + ".wav")));
    }

    // 2b) presets embedded from Presets/*.hgpreset load with their parameters and pattern
    {
        int found = 0; bool valuesOk = true;
        for (int i = 0; i < p.presets.getNumFactory(); ++i)
        {
            p.presets.loadFactory (i);
            const auto name = p.presets.getCurrentName();
            if (name == "Rauschenbach")
            {
                ++found;
                valuesOk &= (int) p.apvts.getRawParameterValue (hg::pid::density)->load() == 8
                          && std::abs (p.apvts.getRawParameterValue (hg::pid::pitch)->load() - 24.0f) < 0.01f
                          && p.presets.getCurrentCategory() == "CLOUD";
            }
            if (name == "Background Mover")
            {
                ++found;
                valuesOk &= p.apvts.getRawParameterValue (hg::pid::freeze)->load() < 0.5f          // freeze removed
                          && p.getStep (5, HeisenBoxProcessor::Reps) == 8 && p.getStep (5, HeisenBoxProcessor::Pitch) == -5;
            }
        }
        const bool ok = found == 2 && valuesOk;
        std::printf ("[%s] embedded factory presets (%d total)\n", ok ? " OK " : "FAIL", p.presets.getNumFactory());
        if (! ok) ++failures;
    }

    // 2c) company rename: user folder of the old spelling is copied once (temporary folders only)
    {
        auto tmp = File::getSpecialLocation (File::tempDirectory).getChildFile ("hb-migrate-" + String (Random().nextInt (1 << 30)));
        auto oldF = tmp.getChildFile ("Particular Sound").getChildFile ("heisenBOX");
        auto newF = tmp.getChildFile ("Particular-Sound").getChildFile ("heisenBOX");
        oldF.getChildFile ("Presets").createDirectory();
        oldF.getChildFile ("Presets").getChildFile ("Mine.hgpreset").replaceWithText ("<HeisenBoxPreset name=\"Mine\"/>");
        oldF.getChildFile ("settings.xml").replaceWithText ("<PROPERTIES/>");
        const bool first  = hg::PresetManager::migrateFolder (oldF, newF);
        const bool copied = newF.getChildFile ("Presets").getChildFile ("Mine.hgpreset").existsAsFile()
                         && newF.getChildFile ("settings.xml").existsAsFile();
        const bool oldKept = oldF.getChildFile ("Presets").getChildFile ("Mine.hgpreset").existsAsFile();
        newF.getChildFile ("Presets").getChildFile ("New.hgpreset").replaceWithText ("x");
        const bool second = hg::PresetManager::migrateFolder (oldF, newF);      // must not run again / overwrite
        const bool untouched = newF.getChildFile ("Presets").getChildFile ("New.hgpreset").existsAsFile();
        tmp.deleteRecursively();
        const bool ok = first && copied && oldKept && ! second && untouched
                     && String (JucePlugin_Manufacturer) == "Particular-Sound"
                     && hg::PresetManager::userPresetFolder().getFullPathName().contains ("Particular-Sound");
        std::printf ("[%s] company folder migration (copied %d, old kept %d, runs once %d)\n", ok ? " OK " : "FAIL", copied, oldKept, ! second);
        if (! ok) ++failures;
    }

    // 3) parameter fuzz: random parameter jumps every block
    {
        Random rnd (42);
        AudioBuffer<float> out (input);
        MidiBuffer midi;
        bool finite = true; float peak = 0;
        for (int pos = 0; pos + block <= out.getNumSamples(); pos += block)
        {
            if (rnd.nextInt (4) == 0)
                for (auto* prm : p.getParameters())
                    if (rnd.nextInt (3) == 0) prm->setValue (rnd.nextFloat());
            AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, block);
            p.processBlock (view, midi);
            for (int c = 0; c < 2; ++c)
                for (int k = 0; k < block; ++k)
                {
                    const float v = view.getSample (c, k);
                    finite &= std::isfinite (v);
                    peak = jmax (peak, std::abs (v));
                }
        }
        const bool ok = finite && peak < 20.0f;
        std::printf ("[%s] parameter fuzz: peak %.3f\n", ok ? " OK " : "FAIL", peak);
        if (! ok) ++failures;
    }

    // 3b) pluginval-style state restoration with in-between values on bool/choice parameters
    {
        Random rnd (7);
        for (auto* prm : p.getParameters()) prm->setValueNotifyingHost (rnd.nextFloat());
        MemoryBlock mb; p.getStateInformation (mb);
        Array<float> saved;
        for (auto* prm : p.getParameters()) saved.add (prm->getValue());
        for (auto* prm : p.getParameters()) prm->setValueNotifyingHost (rnd.nextFloat());
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        int bad = 0;
        for (int k = 0; k < p.getParameters().size(); ++k)
        {
            auto* prm = p.getParameters()[k];
            // compare like pluginval: restored value vs. the value of the saved denormalised state
            auto* rp = dynamic_cast<RangedAudioParameter*> (prm);
            const float expected = rp->convertTo0to1 (rp->convertFrom0to1 (saved[k]));
            if (std::abs (prm->getValue() - expected) > 0.01f)
            {
                if (bad < 3) std::printf ("   %s: saved %.3f restored %.3f\n", rp->paramID.toRawUTF8(), saved[k], prm->getValue());
                ++bad;
            }
        }
        std::printf ("[%s] state restoration with random values (%d mismatches)\n", bad == 0 ? " OK " : "FAIL", bad);
        if (bad != 0) ++failures;
    }

    // 4) state round trip
    {
        p.presets.loadFactory (5);
        MemoryBlock mb;
        p.getStateInformation (mb);
        p.presets.loadFactory (0);
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool ok = p.presets.getCurrentName() == "Timestretch 1/4"
                     && (int) p.apvts.getRawParameterValue (hg::pid::repeats)->load() == 4;
        std::printf ("[%s] state round trip (%s)\n", ok ? " OK " : "FAIL", p.presets.getCurrentName().toRawUTF8());
        if (! ok) ++failures;
    }

    // 4b) morph A->B: Init morphed fully to a captured Downsampler must sound like the Downsampler
    {
        p.presets.loadFactory (1);               // Downsampler
        p.prepareToPlay (sr, block);
        AudioBuffer<float> ref;
        render (p, input, ref);
        p.captureB();
        p.presets.loadFactory (0);               // Init (A)
        p.apvts.getParameter (hg::pid::morph)->setValueNotifyingHost (1.0f);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out;
        render (p, input, out);
        double err = 0, e = 0;
        for (int i = 0; i < out.getNumSamples(); ++i)
        {
            const double d = out.getSample (0, i) - ref.getSample (0, i);
            err += d * d; e += (double) ref.getSample (0, i) * ref.getSample (0, i);
        }
        const bool ok = std::sqrt (err / e) < 1e-4;
        std::printf ("[%s] morph A->B 100%% matches B (rel. error %.6f)\n", ok ? " OK " : "FAIL", std::sqrt (err / e));
        if (! ok) ++failures;
        p.apvts.getParameter (hg::pid::morph)->setValueNotifyingHost (0.0f);
    }

    // 4c) undo / redo + dice with locks
    {
        auto* mm = MessageManager::getInstance();
        p.presets.loadFactory (0);
        mm->runDispatchLoopUntil (150);
        p.undoManager.clearUndoHistory();
        auto* rep = p.apvts.getParameter (hg::pid::repeats);
        rep->setValueNotifyingHost (rep->convertTo0to1 (7.0f));
        mm->runDispatchLoopUntil (150);
        p.undoManager.beginNewTransaction();
        p.undoManager.undo();
        mm->runDispatchLoopUntil (150);
        const int afterUndo = (int) p.apvts.getRawParameterValue (hg::pid::repeats)->load();
        p.undoManager.redo();
        mm->runDispatchLoopUntil (150);
        const int afterRedo = (int) p.apvts.getRawParameterValue (hg::pid::repeats)->load();
        bool ok = afterUndo == 1 && afterRedo == 7;
        std::printf ("[%s] undo/redo (repeats: undo -> %d, redo -> %d)\n", ok ? " OK " : "FAIL", afterUndo, afterRedo);
        if (! ok) ++failures;

        p.toggleLock (hg::pid::pitch);
        p.apvts.getParameter (hg::pid::pitch)->setValueNotifyingHost (p.apvts.getParameter (hg::pid::pitch)->convertTo0to1 (3.0f));
        bool lockedKept = true, changed = false;
        for (int k = 0; k < 20; ++k)
        {
            p.randomise();
            lockedKept &= std::abs (p.apvts.getRawParameterValue (hg::pid::pitch)->load() - 3.0f) < 0.01f;
            changed |= (int) p.apvts.getRawParameterValue (hg::pid::repeats)->load() != 7;
        }
        AudioBuffer<float> out;
        p.prepareToPlay (sr, block);
        const auto r = render (p, input, out);
        ok = lockedKept && changed && r.finite;
        std::printf ("[%s] dice keeps locked parameters\n", ok ? " OK " : "FAIL");
        if (! ok) ++failures;
        p.toggleLock (hg::pid::pitch);
    }

    auto setP = [&p] (const String& id, float plain)
    {
        auto* prm = p.apvts.getParameter (id);
        prm->setValueNotifyingHost (prm->convertTo0to1 (plain));
    };
    auto relDiff = [] (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from)
    {
        double err = 0, ref = 1e-12;
        for (int i = from; i < a.getNumSamples(); ++i)
        {
            const double d = a.getSample (0, i) - b.getSample (0, i);
            err += d * d; ref += (double) b.getSample (0, i) * b.getSample (0, i);
        }
        return std::sqrt (err / ref);
    };

    // 4c2) dice with MTX / SEQ scopes (issue #1)
    {
        auto* mm = MessageManager::getInstance();
        auto snapshot = [&p]
        {
            String str;
            for (int i = 0; i < hg::pid::numModSlots; ++i)
                str << (int) p.apvts.getRawParameterValue (hg::pid::modSrc (i))->load() << "/"
                    << (int) p.apvts.getRawParameterValue (hg::pid::modDst (i))->load() << "/"
                    << p.apvts.getRawParameterValue (hg::pid::modAmt (i))->load() << " ";
            str << "| " << p.apvts.state.getProperty ("seq").toString()
                << " | seqOn " << p.apvts.getRawParameterValue (hg::pid::seqOn)->load();
            return str;
        };
        auto matrixPart = [] (const String& s) { return s.upToFirstOccurrenceOf ("|", false, false); };
        auto seqPart    = [] (const String& s) { return s.fromFirstOccurrenceOf ("|", false, false); };

        p.presets.loadFactory (0);
        mm->runDispatchLoopUntil (100);

        // a) both scopes off: matrix and sequencer untouched
        p.setDiceInclude (HeisenBoxProcessor::DiceMatrix, false);
        p.setDiceInclude (HeisenBoxProcessor::DiceSeq, false);
        const auto before = snapshot();
        for (int k = 0; k < 10; ++k) p.randomise();
        const bool offOk = snapshot() == before;

        // b) MTX on, with locked knobs: slots filled, locked parameters never targeted
        p.toggleLock (hg::pid::cutoff);
        p.toggleLock (hg::pid::pitch);
        p.setDiceInclude (HeisenBoxProcessor::DiceMatrix, true);
        bool mtxOk = true, anySlot = false;
        for (int k = 0; k < 30; ++k)
        {
            p.randomise();
            for (int i = 0; i < hg::pid::numModSlots; ++i)
            {
                if ((int) p.apvts.getRawParameterValue (hg::pid::modSrc (i))->load() == 0) continue;
                anySlot = true;
                const auto dst = String (hg::mod::targets[(size_t) (int) p.apvts.getRawParameterValue (hg::pid::modDst (i))->load()].id);
                if (dst == hg::pid::cutoff || dst == hg::pid::pitch || dst == hg::pid::mix) mtxOk = false;
            }
        }
        mtxOk = mtxOk && anySlot && seqPart (snapshot()) == seqPart (before);
        p.toggleLock (hg::pid::cutoff);
        p.toggleLock (hg::pid::pitch);

        // c) SEQ on: new pattern, sequencer switched on, at least 3 triggers
        p.setDiceInclude (HeisenBoxProcessor::DiceSeq, true);
        const auto seqBefore = seqPart (snapshot());
        p.randomise();
        int trig = 0;
        for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st) trig += p.getStep (st, HeisenBoxProcessor::Trig);
        const bool seqOk = seqPart (snapshot()) != seqBefore && p.apvts.getRawParameterValue (hg::pid::seqOn)->load() > 0.5f && trig >= 3;

        // d) one undo step reverts parameters, matrix and pattern
        mm->runDispatchLoopUntil (100);
        p.undoManager.beginNewTransaction();
        const auto beforeRoll = snapshot();
        const float repBefore = p.apvts.getRawParameterValue (hg::pid::xfade)->load();
        p.randomise();
        mm->runDispatchLoopUntil (100);
        const auto afterRoll = snapshot();
        p.undoManager.undo();
        mm->runDispatchLoopUntil (100);
        const bool undoOk = afterRoll != beforeRoll && snapshot() == beforeRoll
                         && std::abs (p.apvts.getRawParameterValue (hg::pid::xfade)->load() - repBefore) < 0.01f;
        p.undoManager.redo();
        mm->runDispatchLoopUntil (100);
        const bool redoOk = snapshot() == afterRoll;

        // e) scope switches are stored in the plugin state
        MemoryBlock mb; p.getStateInformation (mb);
        p.setDiceInclude (HeisenBoxProcessor::DiceMatrix, false);
        p.setDiceInclude (HeisenBoxProcessor::DiceSeq, false);
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool stateOk = p.getDiceInclude (HeisenBoxProcessor::DiceMatrix) && p.getDiceInclude (HeisenBoxProcessor::DiceSeq);

        const bool ok = offOk && mtxOk && seqOk && undoOk && redoOk && stateOk;
        std::printf ("[%s] dice scopes (off %d, mtx %d, seq %d, undo %d, redo %d, state %d)\n", ok ? " OK " : "FAIL",
                     offOk, mtxOk, seqOk, undoOk, redoOk, stateOk);
        if (! ok) ++failures;

        p.setDiceInclude (HeisenBoxProcessor::DiceMatrix, false);
        p.setDiceInclude (HeisenBoxProcessor::DiceSeq, false);
        p.presets.loadFactory (0);
        mm->runDispatchLoopUntil (100);
    }

    // 4c3) tempo-aware freeze + buffer in bars (issue #3)
    {
        TestPlayHead ph;
        p.setPlayHead (&ph);
        p.presets.loadFactory (0);
        setP (hg::pid::sync, 1.0f);
        auto* winPrm = p.apvts.getParameter (hg::pid::window);
        winPrm->setValueNotifyingHost (hg::map::divNorm<5> (2));        // "1 Bar"
        setP (hg::pid::freezeQuant, 2.0f);                              // Bar
        setP (hg::pid::length, hg::map::divNorm<15> (hg::map::findLengthDiv ("1/16")));   // grain grid divides the bar
        p.prepareToPlay (sr, block);

        const double spb = sr * 60.0 / ph.bpm;                          // 24000 samples per beat
        ph.ppq = 0.5;                                                   // transport starts in the middle of beat 1
        AudioBuffer<float> b (2, block);
        MidiBuffer m;
        juce::int64 startWrite = 0;
        int processed = 0;
        bool requested = false, armedSeen = false;
        juce::int64 frozenAt = -1;
        for (int k = 0; k < 600 && frozenAt < 0; ++k)
        {
            if (! requested && ph.ppq >= 1.3) { setP (hg::pid::freeze, 1.0f); requested = true; }
            for (int c = 0; c < 2; ++c)
                for (int i = 0; i < block; ++i) b.setSample (c, i, input.getSample (c, (processed + i) % input.getNumSamples()));
            const auto before = p.engine.getDisplayWrite();
            p.processBlock (b, m);
            armedSeen |= p.isFreezeArmed();
            const auto after = p.engine.getDisplayWrite();
            if (k == 0) startWrite = after - block;                     // display values are published per block
            if (requested && after - before < block) frozenAt = after - startWrite;
            processed += block;
            ph.ppq += block / spb;
        }
        // the next bar line after ppq 1.3 is ppq 4.0 -> (4.0 - 0.5) beats after the start
        const auto expected = (juce::int64) std::ceil ((4.0 - 0.5) * spb);
        const double win = p.engine.getDisplayWindow();
        const bool ok = armedSeen && frozenAt == expected && std::abs (win - 4.0 * spb) < 1.0 && ! p.isFreezeArmed();
        std::printf ("[%s] freeze on the bar line (frozen after %lld samples, expected %lld; buffer %.0f = 1 bar)\n",
                     ok ? " OK " : "FAIL", (long long) frozenAt, (long long) expected, win);
        if (! ok) ++failures;

        // the frozen loop repeats exactly every bar: compare two consecutive bars of output
        AudioBuffer<float> out (2, ((int) (4.0 * spb) * 3 / block + 1) * block);   // whole blocks only
        for (int pos = 0; pos + block <= out.getNumSamples(); pos += block)
        {
            AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, block);
            view.clear();                                               // silence in -> only the frozen loop is heard
            p.processBlock (view, m);
            ph.ppq += block / spb;
        }
        const int bar = (int) (4.0 * spb);
        double err = 0, ref = 1e-12;
        for (int i = bar; i < 2 * bar; ++i)
        {
            const double d = out.getSample (0, i + bar) - out.getSample (0, i);
            err += d * d; ref += (double) out.getSample (0, i) * out.getSample (0, i);
        }
        const double rel = std::sqrt (err / ref);
        const bool loopOk = rel < 1e-3 && ref > 1.0;
        std::printf ("[%s] frozen loop length is exactly one bar (rel. difference %.6f)\n", loopOk ? " OK " : "FAIL", rel);
        if (! loopOk) ++failures;

        // quantisation "Now": immediate
        setP (hg::pid::freeze, 0.0f);
        setP (hg::pid::freezeQuant, 0.0f);
        p.processBlock (b, m);
        const auto w0 = p.engine.getDisplayWrite();
        setP (hg::pid::freeze, 1.0f);
        p.processBlock (b, m);
        const bool nowOk = p.engine.getDisplayWrite() == w0;
        std::printf ("[%s] freeze quantise 'Now' switches immediately\n", nowOk ? " OK " : "FAIL");
        if (! nowOk) ++failures;

        p.setPlayHead (nullptr);
        p.presets.loadFactory (0);
        p.prepareToPlay (sr, block);
    }

    // 4c4) parameter locks per step (issue #2)
    {
        p.presets.loadFactory (0);
        for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st)
        {
            for (int lane = 0; lane < HeisenBoxProcessor::NumLanes; ++lane) p.setStep (st, lane, 0);
            p.setStep (st, HeisenBoxProcessor::Trig, st == 5 ? 0 : 1);     // step 6 has no TRIG
            p.clearStepLocks (st);
        }
        setP (hg::pid::seqOn, 1.0f);
        setP (hg::pid::seqRate, 1.0f);                                       // 1/16 at 120 BPM = 6000 samples
        const int stepLen = 6000;

        auto renderNow = [&] (AudioBuffer<float>& out) { p.prepareToPlay (sr, block); render (p, input, out); };
        AudioBuffer<float> plain, locked;
        renderNow (plain);

        // a) API: set / get / clear
        p.setLock (2, hg::plock::Mix, 0.0f);
        p.setLock (5, hg::plock::Mix, 0.0f);                                 // stored, but step 6 has no TRIG -> not applied
        bool apiOk = p.getLock (2, hg::plock::Mix) == 0.0f && p.stepHasLocks (2) && ! p.stepHasLocks (3)
                  && std::isnan (p.getLock (2, hg::plock::Cutoff));
        p.setLock (3, hg::plock::Cutoff, 500.0f);
        p.clearLock (3, hg::plock::Cutoff);
        apiOk = apiOk && ! p.stepHasLocks (3);
        renderNow (locked);

        // b) the locked step (mix 0 -> dry) differs, unlocked steps stay identical (ignoring the 5 ms ramp)
        auto stepDiff = [&] (int step)
        {
            double err = 0, ref = 1e-12;
            for (int bar = 1; bar < 4; ++bar)
            {
                const int start = bar * 16 * stepLen + step * stepLen + 600;
                for (int i = start; i < start + stepLen - 600; ++i)
                {
                    const double d = locked.getSample (0, i) - plain.getSample (0, i);
                    err += d * d; ref += (double) plain.getSample (0, i) * plain.getSample (0, i);
                }
            }
            return std::sqrt (err / ref);
        };
        auto dryDiff = [&] (int step)
        {
            double err = 0, ref = 1e-12;
            for (int bar = 1; bar < 4; ++bar)
            {
                const int stepStart = bar * 16 * stepLen + step * stepLen;
                for (int i = stepStart + 1500; i < stepStart + stepLen; ++i)      // after the 30 ms mix ramp
                {
                    const double d = locked.getSample (0, i) - input.getSample (0, i);
                    err += d * d; ref += (double) input.getSample (0, i) * input.getSample (0, i);
                }
            }
            return std::sqrt (err / ref);
        };
        const double lockedStep = dryDiff (2), otherStep = stepDiff (8), noTrigStep = stepDiff (5);
        const bool audioOk = lockedStep < 0.01 && otherStep < 1e-4 && noTrigStep < 1e-4 && stepDiff (2) > 0.1;

        // c) click-free: the largest sample-to-sample jump stays in the range of the unlocked render
        float maxJumpPlain = 0, maxJumpLocked = 0;
        for (int i = 1; i < locked.getNumSamples(); ++i)
        {
            maxJumpPlain  = jmax (maxJumpPlain,  std::abs (plain.getSample (0, i)  - plain.getSample (0, i - 1)));
            maxJumpLocked = jmax (maxJumpLocked, std::abs (locked.getSample (0, i) - locked.getSample (0, i - 1)));
        }
        const bool clickOk = maxJumpLocked <= maxJumpPlain * 1.25f + 1e-4f;

        // d) stored in the project state and in user presets
        MemoryBlock mb; p.getStateInformation (mb);
        p.clearStepLocks (2);
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        bool storeOk = p.getLock (2, hg::plock::Mix) == 0.0f && p.getLock (5, hg::plock::Mix) == 0.0f;
        p.setLock (7, hg::plock::Pitch, 7.0f);
        p.presets.saveUser ("zz P-Lock Test", "OTHER");
        p.presets.loadFactory (0);                                         // pattern untouched by Init, but...
        p.clearStepLocks (7);
        for (auto& info : p.presets.getAllPresets())
            if (! info.isFactory && info.name == "zz P-Lock Test") { p.presets.load (info); info.file.deleteFile(); }
        storeOk = storeOk && p.getLock (7, hg::plock::Pitch) == 7.0f && p.getLock (2, hg::plock::Mix) == 0.0f;

        const bool ok = apiOk && audioOk && clickOk && storeOk;
        std::printf ("[%s] parameter locks (api %d; locked step vs dry %.4f, other step %.6f, no-TRIG step %.6f; "
                     "max jump %.3f vs %.3f; stored %d)\n", ok ? " OK " : "FAIL", apiOk, lockedStep, otherStep, noTrigStep,
                     maxJumpLocked, maxJumpPlain, storeOk);
        if (! ok) ++failures;

        for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st) p.clearStepLocks (st);
        setP (hg::pid::seqOn, 0.0f);
        p.presets.loadFactory (0);
    }

    // 4c5) FX section (issue #7)
    {
        using HB = HeisenBoxProcessor;
        const int stepLen = 6000;                                         // 1/16 at 120 BPM
        auto clearFx = [&p] { for (int f = 0; f < (int) hg::NumFx; ++f) for (int st = 0; st < HB::kSteps; ++st) p.setFx (f, st, 0); };
        auto renderNow = [&] (AudioBuffer<float>& out) { p.prepareToPlay (sr, block); render (p, input, out); };
        auto relDiffRange = [] (const AudioBuffer<float>& a, const AudioBuffer<float>& b, int from, int to)
        {
            double err = 0, ref = 1e-12;
            for (int i = from; i < to; ++i)
            {
                const double d = a.getSample (0, i) - b.getSample (0, i);
                err += d * d; ref += (double) b.getSample (0, i) * b.getSample (0, i);
            }
            return std::sqrt (err / ref);
        };

        p.presets.loadFactory (0);
        setP (hg::pid::seqRate, 1.0f);
        clearFx();
        const bool paramsOk = p.getParameters().size() <= 96;

        // a) dry by default: empty grid = bit-identical to the input path, effects asleep
        AudioBuffer<float> plain; renderNow (plain);

        // b) punch-in: Crush full on step 3 only -> differs on step 3, identical elsewhere
        p.setFx (hg::FxCrush, 2, 2);
        AudioBuffer<float> crushed; renderNow (crushed);
        const int bar = 16 * stepLen;
        const double onStep  = relDiffRange (crushed, plain, bar + 2 * stepLen + 300, bar + 3 * stepLen);
        const double offStep = relDiffRange (crushed, plain, bar + 5 * stepLen, bar + 15 * stepLen);
        // half strength = less change than full
        p.setFx (hg::FxCrush, 2, 1);
        AudioBuffer<float> half; renderNow (half);
        const double onHalf = relDiffRange (half, plain, bar + 2 * stepLen + 300, bar + 3 * stepLen);
        const bool punchOk = onStep > 0.05 && offStep < 1e-6 && onHalf > 0.01 && onHalf < onStep;
        clearFx();

        // c) throw: Delay on step 1 only; with silence after the step the echoes keep ringing
        p.setFx (hg::FxDelay, 0, 2);
        setP (hg::pid::fxDlyMix, 100.0f);
        AudioBuffer<float> thrown (input);
        for (int i = stepLen; i < thrown.getNumSamples(); ++i) { thrown.setSample (0, i, 0.0f); thrown.setSample (1, i, 0.0f); }
        AudioBuffer<float> silentIn (thrown), noFx;
        clearFx();
        p.prepareToPlay (sr, block); render (p, silentIn, noFx);
        p.setFx (hg::FxDelay, 0, 2);
        AudioBuffer<float> withDelay;
        p.prepareToPlay (sr, block); render (p, silentIn, withDelay);
        double tail = 0, tailNoFx = 0;
        for (int i = stepLen * 3; i < stepLen * 8; ++i) { tail += std::abs (withDelay.getSample (0, i)); tailNoFx += std::abs (noFx.getSample (0, i)); }
        clearFx();
        p.setFx (hg::FxReverb, 0, 2);
        AudioBuffer<float> withReverb;
        p.prepareToPlay (sr, block); render (p, silentIn, withReverb);
        double revTail = 0;
        for (int i = stepLen * 3; i < stepLen * 8; ++i) revTail += std::abs (withReverb.getSample (0, i));
        const bool throwOk = tail > 50.0 * (tailNoFx + 1e-3) && revTail > 50.0 * (tailNoFx + 1e-3);
        clearFx();
        setP (hg::pid::fxDlyMix, 35.0f);

        // d) hold pad: drive at full strength while held, nothing after release
        p.setFxHold (hg::FxDrive, true);
        AudioBuffer<float> held; renderNow (held);
        p.setFxHold (hg::FxDrive, false);
        AudioBuffer<float> released; renderNow (released);
        const bool holdOk = relDiffRange (held, plain, (int) sr, (int) sr * 3) > 0.05 && relDiffRange (released, plain, (int) sr, (int) sr * 7) < 1e-6;

        // e) dice FX: grid + knobs change, locked knob kept, one undo reverts the grid
        auto* mm = MessageManager::getInstance();
        auto gridString = [&p]
        {
            String s;
            for (int f = 0; f < (int) hg::NumFx; ++f) for (int st = 0; st < HB::kSteps; ++st) s << p.getFx (f, st);
            return s;
        };
        p.toggleLock (hg::pid::fxRevSize);
        setP (hg::pid::fxRevSize, 12.0f);
        p.setDiceInclude (HB::DiceFx, true);
        mm->runDispatchLoopUntil (100);
        p.undoManager.beginNewTransaction();
        const auto gridBefore = gridString();
        p.randomise();
        mm->runDispatchLoopUntil (100);
        const auto gridAfter = gridString();
        const bool lockKept = std::abs (p.apvts.getRawParameterValue (hg::pid::fxRevSize)->load() - 12.0f) < 0.01f;
        p.undoManager.undo();
        mm->runDispatchLoopUntil (100);
        const bool diceOk = gridAfter != gridBefore && gridAfter.containsAnyOf ("12") && lockKept && gridString() == gridBefore;
        p.toggleLock (hg::pid::fxRevSize);
        p.setDiceInclude (HB::DiceFx, false);

        // f) state round trip + factory presets start dry
        clearFx();
        p.setFx (hg::FxChorus, 7, 1);
        p.setFx (hg::FxReverb, 15, 2);
        MemoryBlock mb; p.getStateInformation (mb);
        clearFx();
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool stateOk = p.getFx (hg::FxChorus, 7) == 1 && p.getFx (hg::FxReverb, 15) == 2;
        p.presets.loadFactory (3);
        bool presetDry = true;
        for (int f = 0; f < (int) hg::NumFx; ++f) for (int st = 0; st < HB::kSteps; ++st) presetDry &= p.getFx (f, st) == 0;

        p.presets.loadFactory (0);                                         // measure on the Init sound
        AudioBuffer<float> initOut;
        p.prepareToPlay (sr, block);
        const auto rInit = render (p, input, initOut);
        float soloMinDb = 100.0f, soloMaxDb = -100.0f;
        for (int ff = 0; ff < (int) hg::NumFx; ++ff)
        {
            clearFx();
            for (int st = 0; st < HB::kSteps; ++st) p.setFx (ff, st, 2);
            AudioBuffer<float> one;
            p.prepareToPlay (sr, block);
            const auto r1 = render (p, input, one);
            const float db = Decibels::gainToDecibels (r1.rms / rInit.rms);
            soloMinDb = jmin (soloMinDb, db); soloMaxDb = jmax (soloMaxDb, db);
            std::printf ("   %-7s on every step: %+.1f dB vs. dry\n", hg::fx::names[ff].toRawUTF8(), db);
        }
        clearFx();
        // g) worst case: all five effects on every step -> level sane, CPU well below real time
        for (int f = 0; f < (int) hg::NumFx; ++f) for (int st = 0; st < HB::kSteps; ++st) p.setFx (f, st, 2);
        setP (hg::pid::fxDlyFb, 90.0f);
        setP (hg::pid::fxRevSize, 100.0f);
        AudioBuffer<float> all;
        const auto t0 = Time::getMillisecondCounterHiRes();
        p.prepareToPlay (sr, block);
        const auto rAll = render (p, input, all);
        const double cpu = (Time::getMillisecondCounterHiRes() - t0) / 1000.0 / (input.getNumSamples() / sr);
        const float allDb = Decibels::gainToDecibels (rAll.rms / rInit.rms);
        const bool worstOk = rAll.finite && rAll.peak < 6.0f && cpu < 0.35 && soloMinDb > -6.0f && soloMaxDb < 6.0f
                          && allDb > -9.0f && allDb < 9.0f;
        std::printf ("   all FX on every step: %+.1f dB vs. dry, peak %.2f, CPU %.1f %% of real time (this machine, single core)\n",
                     Decibels::gainToDecibels (rAll.rms / rInit.rms), rAll.peak, cpu * 100.0);
        clearFx();
        setP (hg::pid::fxDlyFb, 45.0f);
        setP (hg::pid::fxRevSize, 60.0f);

        const bool ok = paramsOk && worstOk && punchOk && throwOk && holdOk && diceOk && stateOk && presetDry;
        std::printf ("[%s] FX section (%d params; crush on step %.3f / half %.3f / other steps %.7f; delay tail %.1f, "
                     "reverb tail %.1f vs %.4f; hold %d; dice %d; state %d; presets dry %d)\n", ok ? " OK " : "FAIL",
                     p.getParameters().size(), onStep, onHalf, offStep, tail, revTail, tailNoFx, holdOk, diceOk, stateOk, presetDry);
        if (! ok) ++failures;
        clearFx();
        p.presets.loadFactory (0);
    }

    // 4d) modulation matrix
    {
        p.presets.loadFactory (0);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> plain;
        render (p, input, plain);
        setP (hg::pid::lfo1Rate, hg::map::rateNormFromHz (3.0));
        const int slot = p.assignModulation (1, hg::pid::pitch);
        setP (hg::pid::modAmt (slot), 100.0f);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out;
        const auto r = render (p, input, out);
        float maxOff = 0;
        { // run a few blocks and look at the modulation offset
            AudioBuffer<float> b (2, block); MidiBuffer m;
            for (int k = 0; k < 40; ++k) { b.clear(); p.processBlock (b, m); maxOff = jmax (maxOff, std::abs (p.getModOffset (hg::pid::pitch))); }
        }
        const bool ok = slot == 0 && r.finite && relDiff (out, plain, (int) sr) > 0.1 && maxOff > 0.2f;
        std::printf ("[%s] mod matrix LFO1 -> Pitch (slot %d, max offset %.2f)\n", ok ? " OK " : "FAIL", slot, maxOff);
        if (! ok) ++failures;
    }

    // 4e) sequencer: all steps off -> dry signal, steps on -> effect
    {
        p.presets.loadFactory (11);   // Stutter 1/16
        for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st)
            for (int lane = 0; lane < HeisenBoxProcessor::NumLanes; ++lane) p.setStep (st, lane, 0);
        setP (hg::pid::seqOn, 1.0f);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out;
        render (p, input, out);
        const double offErr = relDiff (out, input, (int) (sr * 0.1));
        for (int st = 0; st < HeisenBoxProcessor::kSteps; st += 2) { p.setStep (st, HeisenBoxProcessor::Trig, 1); p.setStep (st, HeisenBoxProcessor::Reps, 4); }
        p.setStep (4, HeisenBoxProcessor::Rev, 1);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out2;
        const auto r = render (p, input, out2);
        const double onErr = relDiff (out2, input, (int) (sr * 0.1));
        const bool ok = offErr < 1e-4 && onErr > 0.1 && r.finite;
        std::printf ("[%s] sequencer (all off: %.5f, steps on: %.3f)\n", ok ? " OK " : "FAIL", offErr, onErr);
        if (! ok) ++failures;

        // state round trip of the pattern
        MemoryBlock mb; p.getStateInformation (mb);
        p.setStep (0, HeisenBoxProcessor::Trig, 0);
        p.setStateInformation (mb.getData(), (int) mb.getSize());
        const bool ok2 = p.getStep (0, HeisenBoxProcessor::Trig) == 1 && p.getStep (4, HeisenBoxProcessor::Rev) == 1
                      && p.getStep (2, HeisenBoxProcessor::Reps) == 4;
        std::printf ("[%s] sequencer pattern saved in state\n", ok2 ? " OK " : "FAIL");
        if (! ok2) ++failures;
        setP (hg::pid::seqOn, 0.0f);
    }

    // 4f) MIDI gate: no note -> dry, note held -> grains
    {
        p.presets.loadFactory (7);   // Octave Up
        setP (hg::pid::midiMode, 1.0f);
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out (input);
        MidiBuffer midi;
        double dryErr = 0, dryRef = 1e-12, wetErr = 0, wetRef = 1e-12;
        for (int pos = 0; pos + block <= out.getNumSamples(); pos += block)
        {
            midi.clear();
            if (pos == (int) sr * 3 / block * block) midi.addEvent (MidiMessage::noteOn (1, 60, (uint8) 100), 10);
            AudioBuffer<float> view (out.getArrayOfWritePointers(), 2, pos, block);
            p.processBlock (view, midi);
            for (int k = 0; k < block; ++k)
            {
                const double d = view.getSample (0, k) - input.getSample (0, pos + k);
                const double rr = (double) input.getSample (0, pos + k) * input.getSample (0, pos + k);
                if (pos > sr * 0.2 && pos < sr * 2.9) { dryErr += d * d; dryRef += rr; }
                if (pos > sr * 3.5)                   { wetErr += d * d; wetRef += rr; }
            }
        }
        const double a = std::sqrt (dryErr / dryRef), b = std::sqrt (wetErr / wetRef);
        const bool ok = a < 1e-4 && b > 0.3 && p.isMidiActive();
        std::printf ("[%s] MIDI gate (no note: %.5f, note held: %.3f)\n", ok ? " OK " : "FAIL", a, b);
        if (! ok) ++failures;
        setP (hg::pid::midiMode, 0.0f);
    }

    // 4b) value texts: no "-0" for tiny negative values
    {
        HeisenBoxProcessor pt;
        auto* pitch = pt.apvts.getParameter (hg::pid::pitch);
        auto* out   = pt.apvts.getParameter (hg::pid::output);
        const auto t1 = pitch->getText (pitch->convertTo0to1 (-0.004f), 0);
        const auto t2 = pitch->getText (pitch->convertTo0to1 (-2.0f), 0);
        const auto t3 = out->getText (out->convertTo0to1 (-0.02f), 0);
        const bool ok = t1 == "0 st" && t2 == "-2 st" && t3 == "0.0 dB";
        std::printf ("[%s] value texts without \"-0\" (%s, %s, %s)\n", ok ? " OK " : "FAIL",
                     t1.toRawUTF8(), t2.toRawUTF8(), t3.toRawUTF8());
        if (! ok) ++failures;
    }

    // 5) optional editor snapshot
    if (argc > 1 && String (argv[1]) == "--snapshot")
    {
        p.presets.loadFactory (21);
        p.captureB();
        p.prepareToPlay (sr, block);
        AudioBuffer<float> out;
        render (p, input, out);
        std::unique_ptr<AudioProcessorEditor> ed (p.createEditor());
        ed->setSize (HeisenBoxEditor::kW, HeisenBoxEditor::kH);
        PNGImageFormat png;
        auto* hed = dynamic_cast<HeisenBoxEditor*> (ed.get());
        p.assignModulation (1, hg::pid::cutoff);
        p.assignModulation (3, hg::pid::spray);
        { AudioBuffer<float> b2; render (p, input, b2); }
        for (int t = 0; t < 3; ++t)
        {
            hed->showTab (t);
            MessageManager::getInstance()->runDispatchLoopUntil (300);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile (t == 0 ? "editor.png" : "editor-tab" + String (t) + ".png"); f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
        }
        hed->showTab (0);

        // credits overlay (#5): opens from the logo, closes with Esc / Close / click outside
        hg::ui::CreditsOverlay* cr = nullptr;
        std::function<void (Component*)> find = [&] (Component* c)
        {
            if (auto* x = dynamic_cast<hg::ui::CreditsOverlay*> (c)) cr = x;
            for (auto* ch : c->getChildren()) find (ch);
        };
        find (ed.get());
        hg::ui::ClickArea* logoArea = nullptr;
        std::function<void (Component*)> findLogo = [&] (Component* c)
        {
            if (auto* x = dynamic_cast<hg::ui::ClickArea*> (c)) logoArea = x;
            for (auto* ch : c->getChildren()) findLogo (ch);
        };
        findLogo (ed.get());
        bool creditsOk = cr != nullptr && logoArea != nullptr && ! hed->isShowingCredits();
        if (creditsOk)
        {
            logoArea->onClick();
            creditsOk = hed->isShowingCredits();
            MessageManager::getInstance()->runDispatchLoopUntil (200);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("credits.png"); f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
            cr->keyPressed (KeyPress (KeyPress::escapeKey));
            creditsOk = creditsOk && ! hed->isShowingCredits();
        }
        std::printf ("[%s] credits overlay opens from the logo and closes with Esc\n", creditsOk ? " OK " : "FAIL");
        if (! creditsOk) ++failures;
        // P-LOCK mode snapshot (sequencer tab + main knobs)
        {
            p.apvts.getParameter (hg::pid::seqOn)->setValueNotifyingHost (1.0f);
            for (int st = 0; st < HeisenBoxProcessor::kSteps; st += 2) p.setStep (st, HeisenBoxProcessor::Trig, 1);
            p.setLock (2, hg::plock::Density, 9.0f);
            p.setLock (2, hg::plock::Cutoff, 900.0f);
            p.setLock (6, hg::plock::Pitch, 12.0f);
            std::function<void (Component*)> clickPLock = [&] (Component* c)
            {
                if (auto* b = dynamic_cast<Button*> (c)) if (b->getButtonText() == "P-LOCK") b->triggerClick();
                for (auto* ch : c->getChildren()) clickPLock (ch);
            };
            hed->showTab (2);
            clickPLock (ed.get());
            MessageManager::getInstance()->runDispatchLoopUntil (100);
            p.setLockEditStep (2);
            MessageManager::getInstance()->runDispatchLoopUntil (300);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("editor-plock.png"); f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
            clickPLock (ed.get());                                             // leave P-LOCK mode
            MessageManager::getInstance()->runDispatchLoopUntil (100);
            for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st) p.clearStepLocks (st);
            hed->showTab (0);
        }

        // FX tab snapshot
        {
            const int pattern[5][16] = { { 0,0,0,2, 0,0,0,0, 0,0,0,2, 0,0,0,0 }, { 0,0,0,0, 0,0,0,0, 0,0,0,0, 0,0,0,2 },
                                         { 0,0,0,0, 0,1,1,0, 0,0,0,0, 0,0,0,0 }, { 0,0,0,0, 0,0,0,0, 2,0,0,0, 0,0,0,0 },
                                         { 0,0,0,0, 0,0,0,0, 0,0,0,0, 2,1,0,0 } };
            for (int f = 0; f < 5; ++f) for (int st = 0; st < 16; ++st) p.setFx (f, st, pattern[f][st]);
            p.presets.loadFactory (0);
            for (int f = 0; f < 5; ++f) for (int st = 0; st < 16; ++st) p.setFx (f, st, pattern[f][st]);
            p.prepareToPlay (sr, block);
            AudioBuffer<float> fb; render (p, input, fb);
            writeWav (fb, outDir.getChildFile ("fx-demo.wav"));
            p.setFxHold (hg::FxCrush, true);
            { AudioBuffer<float> fb2; render (p, input, fb2); }
            hed->showTab (3);
            MessageManager::getInstance()->runDispatchLoopUntil (300);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("editor-fx.png"); f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
            p.setFxHold (hg::FxCrush, false);
            for (int ff = 0; ff < 5; ++ff) for (int st = 0; st < 16; ++st) p.setFx (ff, st, 0);
            hed->showTab (0);
        }

        // beat grid + freeze quantise selector with a running (simulated) host
        {
            TestPlayHead ph2;
            p.setPlayHead (&ph2);
            p.apvts.getParameter (hg::pid::sync)->setValueNotifyingHost (1.0f);
            p.apvts.getParameter (hg::pid::freezeQuant)->setValueNotifyingHost (1.0f);
            p.apvts.getParameter (hg::pid::window)->setValueNotifyingHost (hg::map::divNorm<5> (3));   // 2 bars
            AudioBuffer<float> gb (input);
            MidiBuffer gm;
            for (int pos = 0; pos + block <= gb.getNumSamples(); pos += block)
            {
                AudioBuffer<float> view (gb.getArrayOfWritePointers(), 2, pos, block);
                p.processBlock (view, gm);
                ph2.ppq += block / (sr * 60.0 / ph2.bpm);
            }
            MessageManager::getInstance()->runDispatchLoopUntil (200);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f = outDir.getChildFile ("editor-grid.png"); f.deleteFile();
            if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);
            p.setPlayHead (nullptr);
        }

        if (argc > 2 && String (argv[2]) == "--browser")
        {
            hg::ui::PresetBrowser* browser = nullptr;
            std::function<void (Component*)> findBrowser = [&] (Component* c)
            {
                if (auto* x = dynamic_cast<hg::ui::PresetBrowser*> (c)) browser = x;
                for (auto* ch : c->getChildren()) findBrowser (ch);
            };
            findBrowser (ed.get());
            if (browser != nullptr) { browser->refresh(); browser->setVisible (true); }
            auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f2 = outDir.getChildFile ("browser.png"); f2.deleteFile();
            if (auto os = f2.createOutputStream()) png.writeImageToStream (img2, *os);
            if (browser != nullptr) browser->setVisible (false);

            // save dialog (snapshot only - nothing is written)
            hg::ui::SavePresetOverlay* save = nullptr;
            std::function<void (Component*)> findSave = [&] (Component* c)
            {
                if (auto* x = dynamic_cast<hg::ui::SavePresetOverlay*> (c)) save = x;
                for (auto* ch : c->getChildren()) findSave (ch);
            };
            findSave (ed.get());
            if (save != nullptr)
            {
                save->open ("My Cloud", "Cloud");
                auto img3 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
                auto f3 = outDir.getChildFile ("save.png"); f3.deleteFile();
                if (auto os = f3.createOutputStream()) png.writeImageToStream (img3, *os);
                save->close();
            }
        }
        // window size is remembered (per instance via the state, and as default for new instances)
        {
            const int wantW = 1100, wantH = juce::roundToInt (1100.0 * HeisenBoxEditor::kH / HeisenBoxEditor::kW);
            ed->setSize (wantW, wantH);
            ed.reset();
            ed.reset (p.createEditor());                        // close + reopen
            const bool reopenOk = ed->getWidth() == wantW && ed->getHeight() == wantH;

            MemoryBlock mb; p.getStateInformation (mb);
            ed.reset();
            HeisenBoxProcessor p2;                               // e.g. project reloaded
            p2.setStateInformation (mb.getData(), (int) mb.getSize());
            std::unique_ptr<AudioProcessorEditor> ed2 (p2.createEditor());
            const bool stateOk = ed2->getWidth() == wantW;
            ed2.reset();

            HeisenBoxProcessor p3;                               // fresh instance -> last used size
            std::unique_ptr<AudioProcessorEditor> ed3 (p3.createEditor());
            const bool defaultOk = ed3->getWidth() == wantW;
            ed3.reset();

            const bool ok = reopenOk && stateOk && defaultOk;
            std::printf ("[%s] window size remembered (reopen %d, project %d, new instance %d)\n", ok ? " OK " : "FAIL",
                         reopenOk, stateOk, defaultOk);
            if (! ok) ++failures;
        }
        std::printf ("editor snapshot written\n");
    }

    std::printf (failures == 0 ? "\nALL TESTS PASSED\n" : "\n%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
