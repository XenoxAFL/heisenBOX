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
    logoClick.setTooltip ("About heisenBOX");
    logoClick.onClick = [this] { showCredits (true); };
    root.addAndMakeVisible (logoClick);
    credits = std::make_unique<hg::ui::CreditsOverlay> (logo);
    credits->onClose = [this] { showCredits (false); };
    root.addChildComponent (*credits);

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
        c->setSizeLimits (kW / 2, kH / 2, kW * 4 / 3, kH * 4 / 3);
    }
    // restore the last window size (per project, otherwise the last size used)
    {
        const int minW = kW / 2, maxW = kW * 4 / 3;
        const int w = juce::jlimit (minW, maxW, proc.getSavedEditorWidth (kW * 7 / 10));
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
    captions.clear();
    auto cap = [this] (const juce::String& t, float x, float y, float w, juce::Justification j = juce::Justification::centredLeft)
    { captions.add ({ t, { x, y, w, 18.0f }, j }); };

    // header
    presetBar.setBounds (366, 34, 548, 58);

    // top bar
    topBar = { 20.0f, 122.0f, (float) kW - 40.0f, 112.0f };
    const int ty = 122 + 46, th = 50, cy = 138;
    timing.setBounds (44, ty, 180, th);        cap ("Timing",    44,  cy, 180, juce::Justification::centred);
    direction.setBounds (244, ty, 330, th);    cap ("Direction", 244, cy, 330, juce::Justification::centred);
    shape.setBounds (594, ty, 350, th);        cap ("Shape",     594, cy, 350, juce::Justification::centred);
    filterType.setBounds (964, ty, 214, th);   cap ("Filter",    964, cy, 214, juce::Justification::centred);
    freeze.setBounds (1192, ty, 96, th);       cap ("Freeze",    1192, cy, 96, juce::Justification::centred);

    // buffer
    bufferView.setBounds (20, 248, kW - 40, 200);
    undoBtn.setBounds (788, 254, 36, 36);
    redoBtn.setBounds (832, 254, 36, 36);
    diceBtn.setBounds (888, 254, 36, 36);
    diceMtx.setBounds (930, 257, 54, 30);
    diceFx.setBounds (1046, 257, 54, 30);
    if (freezeQuant != nullptr) freezeQuant->setBounds (270, 254, 240, 36);
    diceSeq.setBounds (988, 257, 54, 30);

    // main panels
    const int py = 462, ph = 402;
    const int r1 = py + 50, r2 = py + 240, kh = 150, kw = 108;
    grainPanel = { 20.0f,   (float) py, 372.0f, (float) ph };
    pitchPanel = { 406.0f,  (float) py, 372.0f, (float) ph };
    cloudPanel = { 792.0f,  (float) py, 372.0f, (float) ph };
    outPanel   = { 1178.0f, (float) py, 122.0f, (float) ph };

    auto row = [&] (std::initializer_list<Knob*> knobs, int x0, int y, int w)
    {
        int x = x0;
        for (auto* k : knobs) { k->setBounds (x, y, w, kh); x += w; }
    };

    row ({ &length, &repeats, &offset },  44, r1, kw);
    row ({ &xfade, &window, &transient }, 44, r2, kw);
    cap ("Grain",    44, (float) py + 20, 324, juce::Justification::centred);
    cap ("Playback", 44, (float) r2 - 26, 324, juce::Justification::centred);

    row ({ &pitch, &randomize, &shuffle }, 430, r1, kw);
    cap ("Pitch & Chaos", 430, (float) py + 20, 324, juce::Justification::centred);
    cap ("Scale",         430, (float) r2 - 26, 324, juce::Justification::centred);
    scale.setBounds (426, r2 - 4, 332, 46);
    cap ("Morph",         430, (float) r2 + 60, 324, juce::Justification::centred);
    captureB.setBounds (426, r2 + 88, 64, 38);
    swapAB.setBounds (496, r2 + 88, 82, 38);
    morph.setBounds (590, r2 + 88, 168, 38);

    row ({ &density, &spray, &width },     816, r1, kw);
    row ({ &feedback, &diffusion },       816 + kw / 2, r2, kw);
    cap ("Cloud", 816, (float) py + 20, 324, juce::Justification::centred);
    cap ("Space", 816, (float) r2 - 26, 324, juce::Justification::centred);

    row ({ &mix },    1184, r1, 110);
    row ({ &output }, 1184, r2, 110);
    cap ("Output", 1178, (float) py + 20, 122, juce::Justification::centred);
    cap ("Level",  1178, (float) r2 - 26, 122, juce::Justification::centred);

    // bottom panel with tabs
    const int my = 878, mh = 254;
    modPanel = { 20.0f, (float) my, (float) kW - 40.0f, (float) mh };
    tabs.setBounds (40, my + 14, 600, 42);
    const int y0 = my + 66;

    // tab 0: classic modulators
    modDividers.clear();
    int x = 44;
    auto group = [&] (const juce::String& name, std::initializer_list<Knob*> knobs)
    {
        captions.add ({ name, { (float) x, (float) y0, (float) (112 * (int) knobs.size()), 18.0f }, juce::Justification::centred, 0 });
        row (knobs, x, y0 + 28, 112);
        x += 112 * (int) knobs.size() + 30;
        modDividers.add ((float) x - 15.0f);
    };
    group ("Length Mod", { &lenModDepth, &lenModRate });
    group ("Pitch Mod",  { &pitchModDepth, &pitchModRate });
    group ("Gate",       { &gateDepth, &gateRate });
    group ("Filter",     { &cutoff, &resonance });
    group ("Filter LFO", { &lfoDepth, &lfoRate });
    modDividers.removeLast();

    // tab 1: matrix
    tiles.clear();
    hg::ui::ModSource* sources[] = { &lfo1Src, &lfo2Src, &envSrc, &rndSrc };
    Knob* rateKnobs[] = { &lfo1RateK, &lfo2RateK, nullptr, &rndRateK };
    juce::ComboBox* shapes[] = { &lfo1Shape, &lfo2Shape, nullptr, nullptr };
    for (int i = 0; i < 4; ++i)
    {
        const int tx = 44 + i * 208;
        tiles.add ({ (float) tx, (float) y0 - 4.0f, 196.0f, 178.0f });
        sources[i]->setBounds (tx + 12, y0 + 2, 172, 66);
        if (rateKnobs[i] != nullptr) rateKnobs[i]->setBounds (tx + 4, y0 + 70, 96, 104);
        if (shapes[i] != nullptr)
        {
            shapes[i]->setBounds (tx + 104, y0 + 118, 80, 30);
            captions.add ({ "Shape", { (float) tx + 104.0f, (float) y0 + 94.0f, 80.0f, 18.0f }, juce::Justification::centred, 1 });
        }
    }
    captions.add ({ "Follows input", { (float) 44 + 2 * 208, (float) y0 + 112.0f, 196.0f, 18.0f }, juce::Justification::centred, 1 });
    for (int i = 0; i < (int) slotRows.size(); ++i)
        slotRows[(size_t) i]->setBounds (880 + (i % 2) * 202, y0 - 4 + (i / 2) * 46, 194, 40);

    // tab 2: sequencer + MIDI
    auto seqRow = [&] (const juce::String& name, juce::Component& c, int yy, int w)
    {
        captions.add ({ name, { 44.0f, (float) yy, 70.0f, 38.0f }, juce::Justification::centredLeft, 2 });
        c.setBounds (114, yy, w, 38);
    };
    seqRow ("Seq",   seqOn,    y0 - 4, 90);
    pLockBtn.setBounds (222, y0 - 2, 116, 34);
    seqOn.setBounds (110, y0 - 6, 90, 44);
    seqRow ("Rate",  seqRate,  y0 + 42, 230);
    seqRow ("Steps", seqSteps, y0 + 88, 230);
    seqRow ("MIDI",  midiMode, y0 + 134, 230);
    stepGrid.setBounds (376, y0 - 4, kW - 44 - 376, 180);

    // tab 3: FX
    for (int f = 0; f < (int) holdPads.size(); ++f)
        holdPads[(size_t) f]->setBounds (44, y0 - 4 + f * 36, 70, 30);
    fxGrid.setBounds (126, y0 - 4, 740, 5 * 36 - 6);
    for (size_t i = 0; i < fxKnobs.size(); ++i)
        fxKnobs[i]->setBounds (900 + (int) (i % 3) * 124, y0 + 22, 120, 150);

    browser.setBounds (0, 0, kW, kH);
    if (logo.isValid())
    {
        const float h = 66.0f, w = h * (float) logo.getWidth() / (float) logo.getHeight();
        logoClick.setBounds (juce::Rectangle<float> ((float) kW - 40.0f - w, 30.0f, w, h).toNearestInt());
    }
    if (credits != nullptr) credits->setBounds (0, 0, kW, kH);
}

void HeisenBoxEditor::paintRoot (juce::Graphics& g)
{
    g.fillAll (col::bg);

    // title: heisen + BOX (orange), like outSIDer
    {
        auto f = font (Weight::Bold, 46.0f, 0.04f);
        const juce::String a ("heisen"), b ("BOX");
        const float wa = juce::GlyphArrangement::getStringWidth (f, a);
        const float wb = juce::GlyphArrangement::getStringWidth (f, b);
        g.setFont (f);
        g.setColour (col::text);
        g.drawText (a, juce::Rectangle<float> (40.0f, 30.0f, wa + 4.0f, 56.0f), juce::Justification::centredLeft, false);
        g.setColour (col::accent);
        g.drawText (b, juce::Rectangle<float> (40.0f + wa, 30.0f, wb + 4.0f, 56.0f), juce::Justification::centredLeft, false);

        g.setColour (col::label);
        drawSpaced (g, juce::String::fromUTF8 ("GRANULAR \xc2\xb7 BUFFER EFFECT"), { 44.0f, 84.0f, 360.0f, 20.0f },
                    juce::Justification::centredLeft, font (Weight::SemiBold, 13.0f, 0.3f));
    }

    // logo (top right)
    if (logo.isValid())
    {
        const float h = 66.0f;
        const float w = h * (float) logo.getWidth() / (float) logo.getHeight();
        const auto logoRect = juce::Rectangle<float> ((float) kW - 40.0f - w, 30.0f, w, h);
        g.drawImage (logo, logoRect, juce::RectanglePlacement::stretchToFit);

        // version next to the logo (#6): smaller and darker than the labels
        g.setColour (col::dim);
        drawSpaced (g, "v" + juce::String (JucePlugin_VersionString),
                    { logoRect.getX() - 112.0f, logoRect.getBottom() - 16.0f, 100.0f, 16.0f },
                    juce::Justification::bottomRight, font (Weight::SemiBold, 11.0f, 0.12f));
    }

    drawPanel (g, topBar);
    for (auto r : { grainPanel, pitchPanel, cloudPanel, outPanel, modPanel })
        drawPanel (g, r);
    g.setColour (col::border);
    if (currentTab == 0)
        for (auto dx : modDividers)
            g.drawVerticalLine ((int) dx, modPanel.getY() + 70.0f, modPanel.getBottom() - 20.0f);
    if (currentTab == 1)
    {
        for (auto t : tiles)
        {
            g.setColour (juce::Colour (0xff101010));
            g.fillRoundedRectangle (t, 10.0f);
            g.setColour (col::border);
            g.drawRoundedRectangle (t, 10.0f, 1.0f);
        }
        g.setColour (pLockMode ? juce::Colours::transparentBlack : col::dim);
        drawSpaced (g, "DRAG A SOURCE ONTO ANY KNOB", { 880.0f, modPanel.getY() + 26.0f, 396.0f, 18.0f },
                    juce::Justification::centredRight, font (Weight::SemiBold, 11.5f, 0.18f));
    }
    if (currentTab == 3)
    {
        g.setColour (col::label);
        drawSpaced (g, fx::names[selectedFx].toUpperCase(), { 900.0f, modPanel.getY() + 64.0f, 372.0f, 18.0f },
                    juce::Justification::centred, font (Weight::SemiBold, 13.0f, 0.22f));
        g.setColour (col::border);
        g.drawVerticalLine (884, modPanel.getY() + 70.0f, modPanel.getBottom() - 20.0f);
    }
    if (pLockMode)
    {
        const int st = proc.getLockEditStep();
        const auto dot = juce::String::fromUTF8 ("  \xc2\xb7  ");
        const juce::String hint = st >= 0 ? "P-LOCK STEP " + juce::String (st + 1) + dot + "TURN AN ORANGE-RINGED KNOB"
                                          : "P-LOCK" + dot + "CLICK A TRIG STEP IN THE SEQUENCER";
        g.setColour (col::accent);
        drawSpaced (g, hint, { 560.0f, modPanel.getY() + 26.0f, 716.0f, 18.0f },
                    juce::Justification::centredRight, font (Weight::SemiBold, 11.5f, 0.18f));
    }
    if (currentTab == 2 && proc.isMidiActive())
    {
        g.setColour (col::accent);
        g.fillEllipse (352.0f, (float) midiMode.getBounds().getCentreY() - 4.0f, 8.0f, 8.0f);
    }

    for (auto& c : captions)
    {
        if (c.tab >= 0 && c.tab != currentTab) continue;
        g.setColour (col::label);
        drawSpaced (g, c.text.toUpperCase(), c.r, c.j, font (Weight::SemiBold, 13.0f, 0.22f));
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
    saveWindow = std::make_unique<juce::AlertWindow> ("SAVE PRESET", "Name and category for the user preset.",
                                                      juce::MessageBoxIconType::NoIcon, this);
    saveWindow->setLookAndFeel (&laf);
    saveWindow->addTextEditor ("name", proc.presets.isCurrentUser() ? proc.presets.getCurrentName() : juce::String(), "Name");
    saveWindow->addComboBox ("category", PresetManager::categories(), "Category");
    if (auto* cb = saveWindow->getComboBoxComponent ("category"))
    {
        const int idx = PresetManager::categories().indexOf (proc.presets.getCurrentCategory());
        cb->setSelectedItemIndex (juce::jmax (0, idx), juce::dontSendNotification);
    }
    saveWindow->addButton ("Save", 1, juce::KeyPress (juce::KeyPress::returnKey));
    saveWindow->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));

    saveWindow->enterModalState (true, juce::ModalCallbackFunction::create ([this] (int result)
    {
        if (result == 1 && saveWindow != nullptr)
        {
            auto name = saveWindow->getTextEditorContents ("name").trim();
            auto cat  = saveWindow->getComboBoxComponent ("category")->getText();
            if (name.isNotEmpty())
                proc.presets.saveUser (name, cat);
        }
        saveWindow.reset();
    }), false);
}
