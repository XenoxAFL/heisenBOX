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
    for (auto* c : std::initializer_list<juce::Component*> { &captureB, &swapAB, &morph })
        root.addAndMakeVisible (c);

    // undo / redo / dice
    undoBtn.setTooltip ("Undo (Ctrl/Cmd+Z)");
    redoBtn.setTooltip ("Redo (Ctrl/Cmd+Shift+Z)");
    diceBtn.setTooltip ("Dice: random sound (right-click a knob to lock it)");
    undoBtn.onClick = [this] { proc.undoManager.undo(); };
    redoBtn.onClick = [this] { proc.undoManager.redo(); };
    diceBtn.onClick = [this] { proc.randomise(); };
    for (auto* c : std::initializer_list<juce::Component*> { &undoBtn, &redoBtn, &diceBtn })
        root.addAndMakeVisible (c);

    // dice locks on every knob
    for (auto* k : { &length, &repeats, &offset, &pitch, &xfade, &window, &lenModDepth, &lenModRate,
                     &pitchModDepth, &pitchModRate, &shuffle, &randomize, &gateDepth, &gateRate, &cutoff,
                     &resonance, &lfoDepth, &lfoRate, &density, &spray, &width, &feedback, &diffusion, &transient })
    {
        const auto id = k->getName();
        k->isLocked   = [this, id] { return proc.isLocked (id); };
        k->toggleLock = [this, id] { proc.toggleLock (id); };
    }

    root.addChildComponent (browser);
    browser.onClose = [this] { browser.setVisible (false); };

    // value texts of length/rate knobs depend on the sync mode
    proc.apvts.addParameterListener (pid::sync, this);

    layoutRoot();

    setResizable (true, true);
    if (auto* c = getConstrainer())
    {
        c->setFixedAspectRatio ((double) kW / (double) kH);
        c->setSizeLimits (kW / 2, kH / 2, kW * 4 / 3, kH * 4 / 3);
    }
    setSize (kW * 7 / 10, kH * 7 / 10);
    setWantsKeyboardFocus (true);
    startTimerHz (10);
}

void HeisenBoxEditor::timerCallback()
{
    // close an undo transaction once the mouse is released
    if (! juce::ModifierKeys::currentModifiers.isAnyMouseButtonDown())
        proc.undoManager.beginNewTransaction();
    undoBtn.setEnabled (proc.undoManager.canUndo());
    redoBtn.setEnabled (proc.undoManager.canRedo());
    swapAB.setToggleState (proc.hasMorphTarget(), juce::dontSendNotification);
    morph.setEnabled (proc.hasMorphTarget());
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
}

void HeisenBoxEditor::layoutRoot()
{
    captions.clear();
    auto cap = [this] (const juce::String& t, float x, float y, float w, juce::Justification j = juce::Justification::centredLeft)
    { captions.add ({ t, { x, y, w, 18.0f }, j }); };

    // header
    presetBar.setBounds (366, 34, 580, 58);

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
    undoBtn.setBounds (972, 254, 36, 36);
    redoBtn.setBounds (1016, 254, 36, 36);
    diceBtn.setBounds (1060, 254, 36, 36);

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

    // modulation row
    const int my = 878, mh = 214;
    modPanel = { 20.0f, (float) my, (float) kW - 40.0f, (float) mh };
    modDividers.clear();
    int x = 44;
    auto group = [&] (const juce::String& name, std::initializer_list<Knob*> knobs)
    {
        cap (name, (float) x, (float) my + 20, (float) (112 * (int) knobs.size()), juce::Justification::centred);
        row (knobs, x, my + 50, 112);
        x += 112 * (int) knobs.size() + 30;
        modDividers.add ((float) x - 15.0f);
    };
    group ("Length Mod", { &lenModDepth, &lenModRate });
    group ("Pitch Mod",  { &pitchModDepth, &pitchModRate });
    group ("Gate",       { &gateDepth, &gateRate });
    group ("Filter",     { &cutoff, &resonance });
    group ("Filter LFO", { &lfoDepth, &lfoRate });
    modDividers.removeLast();

    browser.setBounds (0, 0, kW, kH);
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
        g.drawImage (logo, juce::Rectangle<float> ((float) kW - 40.0f - w, 30.0f, w, h), juce::RectanglePlacement::stretchToFit);
    }

    drawPanel (g, topBar);
    for (auto r : { grainPanel, pitchPanel, cloudPanel, outPanel, modPanel })
        drawPanel (g, r);
    g.setColour (col::border);
    for (auto dx : modDividers)
        g.drawVerticalLine ((int) dx, modPanel.getY() + 24.0f, modPanel.getBottom() - 24.0f);

    for (auto& c : captions)
    {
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
