// Offline test: runs the processor without a host, checks pass-through accuracy,
// renders every factory preset to WAV and checks for NaN/Inf/excessive levels.
// Optional: renders a screenshot of the editor (needs a display / Xvfb).
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <juce_audio_formats/juce_audio_formats.h>

using namespace juce;

namespace
{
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
        auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
        PNGImageFormat png;
        auto f = outDir.getChildFile ("editor.png"); f.deleteFile();
        if (auto os = f.createOutputStream()) png.writeImageToStream (img, *os);

        if (argc > 2 && String (argv[2]) == "--browser")
        {
            auto* browser = dynamic_cast<hg::ui::PresetBrowser*> (ed->getChildComponent (0)->getChildComponent (ed->getChildComponent (0)->getNumChildComponents() - 1));
            if (browser != nullptr) { browser->refresh(); browser->setVisible (true); }
            auto img2 = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            auto f2 = outDir.getChildFile ("browser.png"); f2.deleteFile();
            if (auto os = f2.createOutputStream()) png.writeImageToStream (img2, *os);
        }
        std::printf ("editor snapshot written\n");
    }

    std::printf (failures == 0 ? "\nALL TESTS PASSED\n" : "\n%d TEST(S) FAILED\n", failures);
    return failures == 0 ? 0 : 1;
}
