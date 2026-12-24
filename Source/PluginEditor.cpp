#include "PluginEditor.h"
#include "BinaryData.h"

using namespace hg;
using namespace hg::ui;

HeisenBoxEditor::HeisenBoxEditor (HeisenBoxProcessor& p)
    : AudioProcessorEditor (p), proc (p),
      presetBar (p.presets, [this] { openBrowser(); }, [this] { openSaveDialog(); }),
      timing     (*p.apvts.getParameter (pid::sync),       { "Free", "Sync" }),
      direction  (*p.apvts.getParameter (pid::direction),  { "Fwd", "Rev", "Bounce", "Rnd" }),
      shape      (*p.apvts.getParameter (pid::shape),      { "Smooth", "Perc", "Swell", "Square" }),
      filterType (*p.apvts.getParameter (pid::filterType), { "Off", "LP", "BP", "HP" }),
      scale      (*p.apvts.getParameter (pid::scale),      { "Off", "Chr", "Maj", "Min", "Pent", "5th", "Oct" }),
      freeze     (*p.apvts.getParameter (pid::freeze)),
      bufferView (p),
      length (p.apvts, pid::length, "Length"),
      repeats (p.apvts, pid::repeats, "Repeats"),
      offset (p.apvts, pid::offset, "Offset", true),
      pitch (p.apvts, pid::pitch, "Pitch", true),
      xfade (p.apvts, pid::xfade, "X-Fade"),
      window (p.apvts, pid::window, "Buffer"),
      lenModDepth (p.apvts, pid::lenModDepth, "Depth"),
      lenModRate (p.apvts, pid::lenModRate, "Rate"),
      pitchModDepth (p.apvts, pid::pitchModDepth, "Depth"),
      pitchModRate (p.apvts, pid::pitchModRate, "Rate"),
      shuffle (p.apvts, pid::shuffle, "Shuffle"),
      randomize (p.apvts, pid::randomize, "Random"),
      gateDepth (p.apvts, pid::gateDepth, "Depth"),
      gateRate (p.apvts, pid::gateRate, "Rate"),
      cutoff (p.apvts, pid::cutoff, "Cutoff"),
      resonance (p.apvts, pid::resonance, "Reso"),
      lfoDepth (p.apvts, pid::lfoDepth, "Depth"),
      lfoRate (p.apvts, pid::lfoRate, "Rate"),
      mix (p.apvts, pid::mix, "Mix"),
      output (p.apvts, pid::output, "Output"),
      density (p.apvts, pid::density, "Density"),
      spray (p.apvts, pid::spray, "Spray"),
      width (p.apvts, pid::width, "Width"),
      feedback (p.apvts, pid::feedback, "Feedback"),
      diffusion (p.apvts, pid::diffusion, "Diffusion"),
      transient (p.apvts, pid::transient, "Transient"),
      tabs (juce::StringArray { "Modulation", "Matrix", "Sequencer", "FX" }, [this] (int t) { showTab (t); }),
      lfo1Src (p, 1, "LFO 1", true), lfo2Src (p, 2, "LFO 2", true), envSrc (p, 3, "Envelope", false), rndSrc (p, 4, "Random", true),
      lfo1RateK (p.apvts, pid::lfo1Rate, "Rate"), lfo2RateK (p.apvts, pid::lfo2Rate, "Rate"), rndRateK (p.apvts, pid::rndRate, "Rate"),
      seqOn (*p.apvts.getParameter (pid::seqOn)),
      seqRate (*p.apvts.getParameter (pid::seqRate), { "1/32", "1/16", "1/8", "1/4" }),
      seqSteps (*p.apvts.getParameter (pid::seqSteps), { "4", "8", "12", "16" }),
      midiMode (*p.apvts.getParameter (pid::midiMode), { "Off", "Gate", "Pitch", "Freeze" }),
      stepGrid (p),
      fxGrid (p),
      scope ([&p] (float* d, int n) { return p.readScope (d, n); }),
      browser (p.presets)
{
    setLookAndFeel (&laf);
    logo = juce::ImageCache::getFromMemory (BinaryData::Logo_png, BinaryData::Logo_pngSize);

    addAndMakeVisible (root);
    for (auto* c : std::initializer_list<juce::Component*> {
             &presetBar, &timing, &direction, &shape, &filterType, &scale, &freeze, &bufferView,
             &density, &spray, &width, &feedback, &diffusion, &transient,
             &length, &repeats, &offset, &pitch, &xfade, &window,
             &lenModDepth, &lenModRate, &pitchModDepth, &pitchModRate,
             &shuffle, &randomize, &gateDepth, &gateRate,
             &cutoff, &resonance, &lfoDepth, &lfoRate, &mix, &output })
        root.addAndMakeVisible (c);

    // morph
    captureB.setTooltip ("Store the current sound as B");
    swapAB.setTooltip ("Swap A and B (compare)");
    captureB.onClick = [this] { proc.captureB(); root.repaint(); };
    swapAB.onClick   = [this] { proc.swapAB(); root.repaint(); };
    morph.setSliderStyle (juce::Slider::LinearHorizontal);
    morph.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    morph.setTooltip ("Morph between A (current) and B");
    morphAttachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, pid::morph, morph);
    morph.setDoubleClickReturnValue (true, 0.0);

    lockKnobs = { &density, &spray, &width, &pitch, &cutoff, &resonance, &feedback, &diffusion, &mix };
    for (auto* k : lockKnobs)
        k->setLockSlot (&proc, hg::plock::slotOf (k->getName()));
    for (auto* c : std::initializer_list<juce::Component*> { &captureB, &swapAB, &morph })
        root.addAndMakeVisible (c);

    // undo / redo / dice
    undoBtn.setTooltip ("Undo (Ctrl/Cmd+Z)");
    redoBtn.setTooltip ("Redo (Ctrl/Cmd+Shift+Z)");
    diceBtn.setTooltip ("Dice: random sound (right-click a knob to lock it)");
    undoBtn.onClick = [this] { proc.undoManager.undo(); };
    redoBtn.onClick = [this] { proc.undoManager.redo(); };
    diceBtn.onClick = [this] { proc.randomise(); };
    diceMtx.setTooltip ("Dice also randomises the modulation matrix");
    diceSeq.setTooltip ("Dice also randomises the step sequencer");
    diceMtx.onClick = [this] { proc.setDiceInclude (HeisenBoxProcessor::DiceMatrix, ! proc.getDiceInclude (HeisenBoxProcessor::DiceMatrix)); };
    diceSeq.onClick = [this] { proc.setDiceInclude (HeisenBoxProcessor::DiceSeq, ! proc.getDiceInclude (HeisenBoxProcessor::DiceSeq)); };
    diceFx.setTooltip ("Dice also randomises the FX section (knobs and grid)");
    diceFx.onClick  = [this] { proc.setDiceInclude (HeisenBoxProcessor::DiceFx, ! proc.getDiceInclude (HeisenBoxProcessor::DiceFx)); };
    for (auto* c : std::initializer_list<juce::Component*> { &undoBtn, &redoBtn, &diceBtn, &diceMtx, &diceSeq, &diceFx })
        root.addAndMakeVisible (c);

    // freeze quantisation (#3)
    freezeQuant = std::make_unique<hg::ui::Segmented> (*proc.apvts.getParameter (pid::freezeQuant),
                                                       juce::StringArray { "Now", "Beat", "Bar" });
    root.addAndMakeVisible (*freezeQuant);

    // dice locks on every knob
    for (auto* k : { &length, &repeats, &offset, &pitch, &xfade, &window, &lenModDepth, &lenModRate,
                     &pitchModDepth, &pitchModRate, &shuffle, &randomize, &gateDepth, &gateRate, &cutoff,
                     &resonance, &lfoDepth, &lfoRate, &density, &spray, &width, &feedback, &diffusion, &transient,
                     &lfo1RateK, &lfo2RateK, &rndRateK })
    {
        const auto id = k->getName();
        k->isLocked   = [this, id] { return proc.isLocked (id); };
        k->toggleLock = [this, id] { proc.toggleLock (id); };
    }

    // bottom tabs
    root.addAndMakeVisible (tabs);
    tabComponents[0] = { &lenModDepth, &lenModRate, &pitchModDepth, &pitchModRate, &gateDepth, &gateRate,
                         &cutoff, &resonance, &lfoDepth, &lfoRate };

    for (auto* cb : { &lfo1Shape, &lfo2Shape }) cb->addItemList (mod::lfoShapes, 1);
    lfo1ShapeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::lfo1Shape, lfo1Shape);
    lfo2ShapeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, pid::lfo2Shape, lfo2Shape);
    tabComponents[1] = { &lfo1Src, &lfo2Src, &envSrc, &rndSrc, &lfo1RateK, &lfo2RateK, &rndRateK, &lfo1Shape, &lfo2Shape };
    for (int i = 0; i < pid::numModSlots; ++i)
    {
        slotRows.push_back (std::make_unique<hg::ui::ModSlotRow> (proc, i));
        tabComponents[1].add (slotRows.back().get());
    }
    // parameter locks (#2)
    pLockBtn.setTooltip ("P-LOCK: click a TRIG step, then turn a highlighted knob to lock its value on that step");
    pLockBtn.onClick = [this]
    {
        pLockMode = ! pLockMode;
        if (! pLockMode) proc.setLockEditStep (-1);
        root.repaint();
    };
    stepGrid.isLockMode = [this] { return pLockMode; };
    tabComponents[2] = { &seqOn, &seqRate, &seqSteps, &midiMode, &stepGrid, &pLockBtn };

    // FX tab (#7)
    fxGrid.onSelectFx = [this] (int f) { selectFx (f); };
    tabComponents[3] = { &fxGrid };
    for (int f = 0; f < (int) hg::NumFx; ++f)
    {
        holdPads.push_back (std::make_unique<hg::ui::HoldPad> (proc, f));
        tabComponents[3].add (holdPads.back().get());
        for (int k = 0; k < 3; ++k)
        {
            fxKnobs.push_back (std::make_unique<hg::ui::Knob> (proc.apvts, fx::paramIds[(size_t) f][(size_t) k],
                                                               fx::knobLabels[(size_t) f][(size_t) k]));
            auto* kn = fxKnobs.back().get();
            const auto id = kn->getName();
            kn->isLocked   = [this, id] { return proc.isLocked (id); };
            kn->toggleLock = [this, id] { proc.toggleLock (id); };
            root.addChildComponent (kn);
        }
    }
    for (auto& list : tabComponents)
        for (auto* c : list) root.addChildComponent (c);

    // knobs: modulation rings + drop targets
    allKnobs = { &length, &repeats, &offset, &pitch, &xfade, &window, &lenModDepth, &lenModRate,
                 &pitchModDepth, &pitchModRate, &shuffle, &randomize, &gateDepth, &gateRate, &cutoff,
                 &resonance, &lfoDepth, &lfoRate, &mix, &output, &density, &spray, &width, &feedback, &diffusion, &transient };
    for (auto* k : allKnobs)
    {
        const auto id = k->getName();
        if (mod::targetIndex (id) < 0) continue;
        k->getModOffset = [this, id] { return proc.getModOffset (id); };
        k->onModDrop = [this, id] (int src)
        {
            if (proc.assignModulation (src, id) < 0)
                juce::AlertWindow::showAsync (juce::MessageBoxOptions().withTitle ("MATRIX FULL")
                                                .withMessage ("All 8 modulation slots are in use. Remove one in the Matrix tab.")
                                                .withButton ("OK").withAssociatedComponent (this), nullptr);
        };
    }

    // logo -> credits (#5)
    logoButton = std::make_unique<hg::ui::LogoButton> (logo);
    logoButton->setTooltip ("Credits");
    logoButton->onClick = [this] { showCredits (true); };
    root.addAndMakeVisible (*logoButton);
    root.addAndMakeVisible (scope);
    credits = std::make_unique<hg::ui::CreditsOverlay> (logo);
    credits->onClose = [this] { showCredits (false); };
    root.addChildComponent (*credits);

    saveOverlay.nameExists = [this] (const juce::String& n)
    {
        for (auto& pr : proc.presets.getAllPresets())
            if (! pr.isFactory && pr.name.equalsIgnoreCase (n)) return true;
        return false;
    };
    saveOverlay.save = [this] (const juce::String& n, const juce::String& c) { return proc.presets.saveUser (n, c); };
    root.addChildComponent (saveOverlay);

    root.addChildComponent (browser);
    browser.onClose = [this] { browser.setVisible (false); };

    // value texts of length/rate knobs depend on the sync mode
    proc.apvts.addParameterListener (pid::sync, this);

    layoutRoot();
    showTab (0);

    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) kW / (double) kH);
        c->setSizeLimits (kW / 2, kH / 2, kW * 3 / 2, kH * 3 / 2);
    }
    // restore the last window size (per project, otherwise the last size used)
    {
        const int minW = kW / 2, maxW = kW * 3 / 2;
        const int w = juce::jlimit (minW, maxW, proc.getSavedEditorWidth (kW * 3 / 4));
        setSize (w, juce::roundToInt ((double) w * kH / kW));
        sizeRestored = true;
    }
    setWantsKeyboardFocus (true);
    startTimerHz (30);
}

void HeisenBoxEditor::timerCallback()
{
    // close an undo transaction once the mouse is released
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        proc.undoManager.beginNewTransaction();
    undoBtn.setEnabled (proc.undoManager.canUndo());
    redoBtn.setEnabled (proc.undoManager.canRedo());
    swapAB.setToggleState (proc.hasMorphTarget(), juce::dontSendNotification);
    for (auto* k : allKnobs) k->refreshMod();
    for (auto* k : lockKnobs) k->refreshLock();
    pLockBtn.setToggleState (pLockMode, juce::dontSendNotification);
    if (pLockMode != lastPLockMode || proc.getLockEditStep() != lastLockStep)
    {
        lastPLockMode = pLockMode; lastLockStep = proc.getLockEditStep();
        root.repaint();
    }
    diceMtx.setToggleState (proc.getDiceInclude (HeisenBoxProcessor::DiceMatrix), juce::dontSendNotification);
    diceSeq.setToggleState (proc.getDiceInclude (HeisenBoxProcessor::DiceSeq), juce::dontSendNotification);
    diceFx.setToggleState (proc.getDiceInclude (HeisenBoxProcessor::DiceFx), juce::dontSendNotification);
    morph.setEnabled (proc.hasMorphTarget());
}

void HeisenBoxEditor::showCredits (bool show)
{
    if (credits == nullptr) return;
    credits->setVisible (show);
    if (show)
    {
        credits->toFront (true);
        credits->grabKeyboardFocus();
    }
}

void HeisenBoxEditor::selectFx (int f)
{
    selectedFx = juce::jlimit (0, (int) hg::NumFx - 1, f);
    fxGrid.selectedFx = selectedFx;
    for (size_t i = 0; i < fxKnobs.size(); ++i)
        fxKnobs[i]->setVisible (currentTab == 3 && (int) i / 3 == selectedFx);
    root.repaint();
}

void HeisenBoxEditor::showTab (int t)
{
    currentTab = t;
    tabs.setSelected (t);
    for (int i = 0; i < 4; ++i)
        for (auto* c : tabComponents[i]) c->setVisible (i == t);
    selectFx (selectedFx);
    root.repaint();
}

bool HeisenBoxEditor::keyPressed (const juce::KeyPress& k)
{
    if (k.getModifiers().isCommandDown() && k.getKeyCode() == 'Z')
    {
        if (k.getModifiers().isShiftDown()) proc.undoManager.redo(); else proc.undoManager.undo();
        return true;
    }
    return false;
}

HeisenBoxEditor::~HeisenBoxEditor()
{
    stopTimer();
    proc.apvts.removeParameterListener (pid::sync, this);
    setLookAndFeel (nullptr);
}

void HeisenBoxEditor::resized()
{
    root.setBounds (0, 0, kW, kH);
    root.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kW));
    if (sizeRestored)
        proc.setSavedEditorWidth (getWidth());
}

void HeisenBoxEditor::layoutRoot()
{
    // Same grid as outSIDer: 1200 x 940, header 94 px, global strip, brushed panels, 70 px knobs.
    captions.clear();
    auto cap = [this] (const juce::String& t, int x, int y, int w, juce::Justification j = juce::Justification::centredLeft, int tab = -1)
    { captions.add ({ t, { (float) x, (float) y, (float) w, 16.0f }, j, tab }); };

    // ---- header
    presetBar.setBounds (330, 32, 390, 34);       // prev / preset / next / save (outSIDer positions)
    scope.setBounds (782, 32, 112, 34);
    logoButton->setBounds (kW - 32 - 262, 22, 262, 56);

    // ---- global strip
    topBar = { 24.0f, 94.0f, (float) kW - 48.0f, 88.0f };
    {
        struct G { const char* name; juce::Component* ctl; int w; };
        G groups[] = { { "Timing", &timing, 150 }, { "Direction", &direction, 280 }, { "Shape", &shape, 300 },
                       { "Filter", &filterType, 230 }, { "Freeze", &freeze, 70 } };
        int total = 0;
        for (auto& gr : groups) total += gr.w;
        const int gap = ((int) topBar.getWidth() - 40 - total) / 4;
        int x = (int) topBar.getX() + 20;
        for (auto& gr : groups)
        {
            cap (gr.name, x, 94 + 14, gr.w, juce::Justification::centred);
            if (gr.ctl == &freeze) gr.ctl->setBounds (x + gr.w / 2 - 23, 94 + 40, 46, 32);
            else                   gr.ctl->setBounds (x, 94 + 40, gr.w, 34);
            x += gr.w + gap;
        }
    }

    // ---- buffer
    const int by = 194, bh = 160;
    bufferView.setBounds (24, by, kW - 48, bh);
    if (freezeQuant != nullptr) freezeQuant->setBounds (264, by + 10, 210, 32);
    undoBtn.setBounds (774, by + 10, 32, 32);
    redoBtn.setBounds (812, by + 10, 32, 32);
    diceBtn.setBounds (858, by + 10, 32, 32);
    diceMtx.setBounds (898, by + 11, 50, 30);
    diceSeq.setBounds (954, by + 11, 50, 30);
    diceFx.setBounds (1010, by + 11, 50, 30);

    // ---- main panels
    static constexpr int kw = 70, kh = 86;
    const int py = by + bh + 8, ph = 298;
    auto row = [&] (std::initializer_list<Knob*> knobs, juce::Rectangle<float> panel, int y)
    {
        // knobs spread evenly across the panel, 70 px wide like outSIDer
        const int n = (int) knobs.size();
        const float slot = (panel.getWidth() - 36.0f) / 3.0f;
        float x = panel.getCentreX() - slot * (float) n * 0.5f;
        for (auto* k : knobs) { k->setBounds (juce::roundToInt (x + (slot - kw) * 0.5f), y, kw, kh); x += slot; }
    };
    const float pw = 300.0f, ppw = 352.0f, ow = (float) kW - 48.0f - 2 * pw - ppw - 24.0f;
    grainPanel = { 24.0f, (float) py, pw, (float) ph };
    pitchPanel = { grainPanel.getRight() + 8.0f, (float) py, ppw, (float) ph };
    cloudPanel = { pitchPanel.getRight() + 8.0f, (float) py, pw, (float) ph };
    outPanel   = { cloudPanel.getRight() + 8.0f, (float) py, ow, (float) ph };

    const int r1 = py + 58, c2 = py + 170, r2 = py + 192;
    auto title = [&] (const juce::String& t, juce::Rectangle<float> panel)
    { captions.add ({ t, { panel.getX() + 22.0f, (float) py + 16.0f, panel.getWidth() - 44.0f, 30.0f }, juce::Justification::centredLeft, -1 }); };
    auto sub = [&] (const juce::String& t, juce::Rectangle<float> panel)
    { cap (t, (int) panel.getX() + 22, c2, (int) panel.getWidth() - 44); };

    title ("Grain", grainPanel);
    row ({ &length, &repeats, &offset }, grainPanel, r1);
    sub ("Playback", grainPanel);
    row ({ &xfade, &window, &transient }, grainPanel, r2);

    title ("Pitch & Chaos", pitchPanel);
    row ({ &pitch, &randomize, &shuffle }, pitchPanel, r1);
    sub ("Scale", pitchPanel);
    const int px = (int) pitchPanel.getX() + 18, pInner = (int) pitchPanel.getWidth() - 36;
    scale.setBounds (px, c2 + 22, pInner, 30);
    cap ("Morph A / B", px + 4, c2 + 64, 200);
    captureB.setBounds (px, c2 + 86, 56, 28);
    swapAB.setBounds (px + 62, c2 + 86, 76, 28);
    morph.setBounds (px + 146, c2 + 86, pInner - 146, 28);

    title ("Cloud", cloudPanel);
    row ({ &density, &spray, &width }, cloudPanel, r1);
    sub ("Space", cloudPanel);
    row ({ &feedback, &diffusion }, cloudPanel, r2);

    title ("Output", outPanel);
    mix.setBounds ((int) outPanel.getCentreX() - kw / 2, r1, kw, kh);
    sub ("Level", outPanel);
    output.setBounds ((int) outPanel.getCentreX() - kw / 2, r2, kw, kh);

    // ---- bottom panel with tabs
    const int my = py + ph + 8, mh = kH - 18 - my;
    modPanel = { 24.0f, (float) my, (float) kW - 48.0f, (float) mh };
    tabs.setBounds (44, my + 14, 480, 32);
    const int y0 = my + 62, x0 = 44, x1 = kW - 44;

    // tab 0: classic modulators
    modDividers.clear();
    {
        const int gw = (x1 - x0) / 5;
        auto group = [&] (int i, const juce::String& name, Knob& a, Knob& b)
        {
            const int gx = x0 + i * gw;
            captions.add ({ name, { (float) gx, (float) y0 + 24.0f, (float) gw, 16.0f }, juce::Justification::centred, 0 });
            a.setBounds (gx + gw / 2 - 72, y0 + 56, kw, kh);
            b.setBounds (gx + gw / 2 + 2, y0 + 56, kw, kh);
            if (i > 0) modDividers.add ((float) gx);
        };
        group (0, "Length Mod", lenModDepth, lenModRate);
        group (1, "Pitch Mod",  pitchModDepth, pitchModRate);
        group (2, "Gate",       gateDepth, gateRate);
        group (3, "Filter",     cutoff, resonance);
        group (4, "Filter LFO", lfoDepth, lfoRate);
    }

    // tab 1: matrix
    tiles.clear();
    {
        hg::ui::ModSource* sources[] = { &lfo1Src, &lfo2Src, &envSrc, &rndSrc };
        Knob* rateKnobs[] = { &lfo1RateK, &lfo2RateK, nullptr, &rndRateK };
        juce::ComboBox* shapes[] = { &lfo1Shape, &lfo2Shape, nullptr, nullptr };
        const int tw = 164, th = mh - 62 - 16;
        for (int i = 0; i < 4; ++i)
        {
            const int tx = x0 + i * (tw + 10);
            tiles.add ({ (float) tx, (float) y0 - 4.0f, (float) tw, (float) th });
            sources[i]->setBounds (tx + 12, y0, tw - 24, 62);
            if (rateKnobs[i] != nullptr) rateKnobs[i]->setBounds (tx + 8, y0 + 68, kw, kh);
            if (shapes[i] != nullptr)
            {
                shapes[i]->setBounds (tx + 84, y0 + 110, 70, 26);
                captions.add ({ "Shape", { (float) tx + 84.0f, (float) y0 + 86.0f, 70.0f, 16.0f }, juce::Justification::centred, 1 });
            }
        }
        captions.add ({ "Follows input", { (float) x0 + 2 * (tw + 10), (float) y0 + 104.0f, (float) tw, 16.0f }, juce::Justification::centred, 1 });
        const int sx = x0 + 4 * (tw + 10) + 8, sw = (x1 - sx - 10) / 2;
        for (int i = 0; i < (int) slotRows.size(); ++i)
            slotRows[(size_t) i]->setBounds (sx + (i % 2) * (sw + 10), y0 - 4 + (i / 2) * (th + 4) / 4, sw, (th + 4) / 4 - 6);
    }

    // tab 2: sequencer + MIDI
    {
        auto seqRow = [&] (const juce::String& name, juce::Component& c, int yy, int w)
        {
            captions.add ({ name, { (float) x0, (float) yy + 8.0f, 64.0f, 16.0f }, juce::Justification::centredLeft, 2 });
            c.setBounds (x0 + 64, yy, w, 32);
        };
        seqOn.setBounds (x0 + 64, y0 - 4, 60, 32);
        captions.add ({ "Seq", { (float) x0, (float) y0 + 4.0f, 64.0f, 16.0f }, juce::Justification::centredLeft, 2 });
        pLockBtn.setBounds (x0 + 136, y0 - 3, 96, 30);
        seqRow ("Rate",  seqRate,  y0 + 40, 230);
        seqRow ("Steps", seqSteps, y0 + 84, 230);
        seqRow ("MIDI",  midiMode, y0 + 128, 230);
        stepGrid.setBounds (x0 + 330, y0 - 4, x1 - x0 - 330, 172);
    }

    // tab 3: FX
    for (int f = 0; f < (int) holdPads.size(); ++f)
        holdPads[(size_t) f]->setBounds (x0, y0 - 4 + f * 34, 64, 28);
    fxGrid.setBounds (x0 + 76, y0 - 4, 720, 5 * 34 - 6);
    fxKnobArea = { (float) x0 + 820.0f, (float) y0 - 4.0f, (float) (x1 - x0 - 820), 170.0f };
    for (size_t i = 0; i < fxKnobs.size(); ++i)
        fxKnobs[i]->setBounds ((int) fxKnobArea.getX() + 12 + (int) (i % 3) * 92, y0 + 44, kw + 12, kh);

    browser.setBounds (0, 0, kW, kH);
    saveOverlay.setBounds (0, 0, kW, kH);
    if (credits != nullptr) credits->setBounds (0, 0, kW, kH);
}

void HeisenBoxEditor::paintRoot (juce::Graphics& g)
{
    g.fillAll (col::bg);

    // header like outSIDer: product name with the version, subtitle below
    drawProductName (g, { 42.0f, 22.0f, 280.0f, 38.0f }, 30.0f, juce::Justification::centredLeft);
    g.setColour (col::dim.brighter (0.25f));
    drawSpaced (g, juce::String::fromUTF8 ("GRANULAR \xc2\xb7 BUFFER EFFECT"), { 46.0f, 58.0f, 360.0f, 16.0f },
                juce::Justification::centredLeft, font (Weight::SemiBold, 10.0f, 0.22f));

    drawPanel (g, topBar);
    for (auto r : { grainPanel, pitchPanel, cloudPanel, outPanel, modPanel })
        drawPanel (g, r);

    g.setColour (col::border);
    if (currentTab == 0)
        for (auto dx : modDividers)
            g.drawVerticalLine ((int) dx, modPanel.getY() + 66.0f, modPanel.getBottom() - 20.0f);
    if (currentTab == 1)
    {
        for (auto t : tiles)
        {
            g.setColour (col::well.withAlpha (0.8f));
            g.fillRoundedRectangle (t, 10.0f);
            g.setColour (col::pillBorder);
            g.drawRoundedRectangle (t.reduced (0.5f), 10.0f, 1.0f);
        }
        if (! pLockMode)
        {
            g.setColour (col::dim.brighter (0.3f));
            drawSpaced (g, "DRAG A SOURCE ONTO ANY KNOB", { 700.0f, modPanel.getY() + 22.0f, 456.0f, 16.0f },
                        juce::Justification::centredRight, captionFont());
        }
    }
    if (currentTab == 3)
    {
        g.setColour (col::label);
        drawSpaced (g, fx::names[selectedFx].toUpperCase(), fxKnobArea.withHeight (16.0f).translated (0.0f, 12.0f),
                    juce::Justification::centred, captionFont());
        g.setColour (col::border);
        g.drawVerticalLine ((int) fxKnobArea.getX() - 12, modPanel.getY() + 66.0f, modPanel.getBottom() - 20.0f);
    }
    if (pLockMode)
    {
        const int st = proc.getLockEditStep();
        const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
        const juce::String hint = st >= 0 ? "P-LOCK STEP " + juce::String (st + 1) + dot + "TURN AN ORANGE-RINGED KNOB"
                                          : "P-LOCK" + dot + "CLICK A TRIG STEP IN THE SEQUENCER";
        g.setColour (col::accent);
        drawSpaced (g, hint, { 540.0f, modPanel.getY() + 22.0f, 616.0f, 16.0f }, juce::Justification::centredRight, captionFont());
    }
    if (currentTab == 2 && proc.isMidiActive())
    {
        g.setColour (col::accent);
        g.fillEllipse ((float) midiMode.getRight() + 10.0f, (float) midiMode.getBounds().getCentreY() - 4.0f, 8.0f, 8.0f);
    }

    for (auto& c : captions)
    {
        if (c.tab >= 0 && c.tab != currentTab) continue;
        g.setColour (col::label);
        drawSpaced (g, c.text.toUpperCase(), c.r, c.j, captionFont());
    }
}

void HeisenBoxEditor::openBrowser()
{
    browser.refresh();
    browser.setVisible (true);
    browser.toFront (true);
}

void HeisenBoxEditor::openSaveDialog()
{
    saveOverlay.open (proc.presets.isCurrentUser() ? proc.presets.getCurrentName() : juce::String(),
                      proc.presets.getCurrentCategory());
}
