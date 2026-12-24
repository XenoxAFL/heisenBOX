#include "UI.h"
#include "PluginProcessor.h"
#include "BinaryData.h"

namespace hg::ui
{
//==============================================================================
namespace
{
    juce::Typeface::Ptr typeface (Weight w)
    {
        static juce::Typeface::Ptr medium = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratMedium_ttf, BinaryData::MontserratMedium_ttfSize);
        static juce::Typeface::Ptr semi   = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratSemiBold_ttf, BinaryData::MontserratSemiBold_ttfSize);
        static juce::Typeface::Ptr bold   = juce::Typeface::createSystemTypefaceFor (BinaryData::MontserratBold_ttf, BinaryData::MontserratBold_ttfSize);
        switch (w)
        {
            case Weight::Bold:     return bold;
            case Weight::SemiBold: return semi;
            case Weight::Medium:
            default:               return medium;
        }
    }

    float stringWidth (const juce::Font& f, const juce::String& s)
    {
        return juce::GlyphArrangement::getStringWidth (f, s);
    }
}

juce::Font font (Weight w, float height, float kerning)
{
    return juce::Font (juce::FontOptions (typeface (w)).withHeight (height)).withExtraKerningFactor (kerning);
}

void drawSpaced (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area,
                 juce::Justification just, const juce::Font& f)
{
    g.setFont (f);
    g.drawText (text, area, just, false);
}

void drawPanel (juce::Graphics& g, juce::Rectangle<float> r, float radius)
{
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, radius);
    g.setColour (col::border);
    g.drawRoundedRectangle (r.reduced (0.5f), radius, 1.2f);
}

void drawSectionLabel (juce::Graphics& g, const juce::String& t, float x, float y, float w, juce::Justification just)
{
    g.setColour (col::label);
    drawSpaced (g, t.toUpperCase(), { x, y, w, 18.0f }, just, font (Weight::SemiBold, 13.0f, 0.18f));
}

//==============================================================================
LookAndFeel::LookAndFeel()
{
    setDefaultSansSerifTypeface (typeface (Weight::Medium));
    setColour (juce::ResizableWindow::backgroundColourId, col::bg);
    setColour (juce::TextEditor::backgroundColourId, col::segBg);
    setColour (juce::TextEditor::textColourId, col::text);
    setColour (juce::TextEditor::highlightColourId, col::accent.withAlpha (0.35f));
    setColour (juce::TextEditor::outlineColourId, col::track);
    setColour (juce::TextEditor::focusedOutlineColourId, col::accent);
    setColour (juce::CaretComponent::caretColourId, col::accent);
    setColour (juce::TextButton::buttonColourId, col::segBg);
    setColour (juce::TextButton::textColourOffId, col::text);
    setColour (juce::TextButton::textColourOnId, col::text);
    setColour (juce::ComboBox::backgroundColourId, col::segBg);
    setColour (juce::ComboBox::textColourId, col::text);
    setColour (juce::ComboBox::outlineColourId, col::track);
    setColour (juce::ComboBox::arrowColourId, col::label);
    setColour (juce::PopupMenu::backgroundColourId, col::panel);
    setColour (juce::PopupMenu::textColourId, col::text);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, col::segSel);
    setColour (juce::PopupMenu::highlightedTextColourId, col::accent);
    setColour (juce::AlertWindow::backgroundColourId, col::panel);
    setColour (juce::AlertWindow::textColourId, col::text);
    setColour (juce::AlertWindow::outlineColourId, col::border);
    setColour (juce::ScrollBar::thumbColourId, col::segSel);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float start, float end, juce::Slider& s)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat();
    const float size  = juce::jmin (bounds.getWidth(), bounds.getHeight());
    const auto  c     = bounds.getCentre();
    const float rArc  = size * 0.5f - 3.0f;
    const float arcW  = 4.0f;
    const float angle = start + pos * (end - start);

    // track
    juce::Path track;
    track.addCentredArc (c.x, c.y, rArc, rArc, 0.0f, start, end, true);
    g.setColour (col::track);
    g.strokePath (track, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    // value arc (bipolar knobs fill from the centre)
    const bool bipolar = (bool) s.getProperties().getWithDefault ("bipolar", false);
    const float from = bipolar ? (start + end) * 0.5f : start;
    if (std::abs (angle - from) > 0.01f)
    {
        juce::Path val;
        val.addCentredArc (c.x, c.y, rArc, rArc, 0.0f, juce::jmin (from, angle), juce::jmax (from, angle), true);
        g.setColour (col::accent);
        g.strokePath (val, juce::PathStrokeType (arcW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    // body
    const float rBody = rArc - 9.0f;
    juce::ColourGradient grad (juce::Colour (0xff2a2a2a), c.x, c.y - rBody,
                               juce::Colour (0xff141414), c.x, c.y + rBody, false);
    g.setGradientFill (grad);
    g.fillEllipse (c.x - rBody, c.y - rBody, rBody * 2.0f, rBody * 2.0f);
    g.setColour (juce::Colour (0xff050505));
    g.drawEllipse (c.x - rBody, c.y - rBody, rBody * 2.0f, rBody * 2.0f, 1.5f);

    // pointer
    const float p0 = rBody * 0.42f, p1 = rBody * 0.78f;
    const juce::Point<float> a (c.x + p0 * std::sin (angle), c.y - p0 * std::cos (angle));
    const juce::Point<float> b (c.x + p1 * std::sin (angle), c.y - p1 * std::cos (angle));
    g.setColour (col::text);
    g.drawLine ({ a, b }, 3.0f);
}

void LookAndFeel::drawLinearSlider (juce::Graphics& g, int x, int y, int w, int h, float pos, float, float,
                                    juce::Slider::SliderStyle, juce::Slider& s)
{
    auto r = juce::Rectangle<float> ((float) x, (float) y, (float) w, (float) h);
    auto track = r.withSizeKeepingCentre (r.getWidth(), (float) s.getProperties().getWithDefault ("track", 8.0f));
    g.setColour (col::track);
    g.fillRoundedRectangle (track, 4.0f);
    const bool enabled = s.isEnabled();
    g.setColour (enabled ? col::accent : col::dim);
    if ((bool) s.getProperties().getWithDefault ("bipolar", false))
    {
        const float c = track.getCentreX();
        g.fillRoundedRectangle (juce::Rectangle<float>::leftTopRightBottom (juce::jmin (c, pos), track.getY(), juce::jmax (c, pos), track.getBottom()), 4.0f);
    }
    else
        g.fillRoundedRectangle (track.withRight (pos), 4.0f);
    const float d = (float) s.getProperties().getWithDefault ("thumb", 22.0f);
    g.setColour (enabled ? col::text : col::label);
    g.fillEllipse (pos - d * 0.5f, r.getCentreY() - d * 0.5f, d, d);
    g.setColour (juce::Colour (0xff0a0a0a));
    g.drawEllipse (pos - d * 0.5f, r.getCentreY() - d * 0.5f, d, d, 1.5f);
}

juce::Font LookAndFeel::getTextButtonFont (juce::TextButton&, int h) { return font (Weight::SemiBold, juce::jmin (16.0f, h * 0.38f), 0.05f); }

void LookAndFeel::drawButtonBackground (juce::Graphics& g, juce::Button& b, const juce::Colour&, bool over, bool down)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? col::segSel : over ? juce::Colour (0xff222222) : col::segBg);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (col::track);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
}

juce::Font LookAndFeel::getAlertWindowTitleFont()   { return font (Weight::Bold, 18.0f, 0.15f); }
juce::Font LookAndFeel::getAlertWindowMessageFont() { return font (Weight::Medium, 14.0f); }
juce::Font LookAndFeel::getAlertWindowFont()        { return font (Weight::Medium, 14.0f); }
juce::Font LookAndFeel::getComboBoxFont (juce::ComboBox&) { return font (Weight::SemiBold, 14.0f, 0.05f); }
juce::Font LookAndFeel::getPopupMenuFont()          { return font (Weight::SemiBold, 15.0f, 0.05f); }

void LookAndFeel::fillTextEditorBackground (juce::Graphics& g, int w, int h, juce::TextEditor&)
{
    g.setColour (col::segBg);
    g.fillRoundedRectangle (0.0f, 0.0f, (float) w, (float) h, 4.0f);
}

void LookAndFeel::drawTextEditorOutline (juce::Graphics& g, int w, int h, juce::TextEditor& te)
{
    g.setColour (te.hasKeyboardFocus (true) ? col::accent.withAlpha (0.7f) : col::track);
    g.drawRoundedRectangle (0.5f, 0.5f, (float) w - 1.0f, (float) h - 1.0f, 4.0f, 1.2f);
}

void LookAndFeel::drawAlertBox (juce::Graphics& g, juce::AlertWindow& aw, const juce::Rectangle<int>& textArea, juce::TextLayout& tl)
{
    auto r = aw.getLocalBounds().toFloat();
    g.setColour (col::panel);
    g.fillRoundedRectangle (r, 12.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (r.reduced (0.5f), 12.0f, 1.2f);
    tl.draw (g, textArea.toFloat());
}

//==============================================================================
Knob::Knob (juce::AudioProcessorValueTreeState& s, const juce::String& id, const juce::String& label, bool bipolar)
    : state (s), paramId (id), param (*s.getParameter (id)), labelText (label.toUpperCase())
{
    attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (s, id, slider);
    slider.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
    slider.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    slider.setRotaryParameters (juce::MathConstants<float>::pi * 1.25f, juce::MathConstants<float>::pi * 2.75f, true);
    slider.setMouseDragSensitivity (260);
    slider.setVelocityBasedMode (false);
    slider.setDoubleClickReturnValue (true, param.convertFrom0to1 (param.getDefaultValue()));
    slider.getProperties().set ("bipolar", bipolar);
    slider.setPopupMenuEnabled (false);
    slider.addMouseListener (this, false);
    slider.onValueChange = [this] { repaint(); };
    slider.setTooltip (param.getName (64) + "  (right-click: lock for Dice)");
    setName (id);
    addAndMakeVisible (slider);
}

void Knob::resized()
{
    auto r = getLocalBounds();
    r.removeFromTop (24);
    r.removeFromBottom (28);
    const int s = juce::jmin (r.getWidth(), r.getHeight(), 86);
    slider.setBounds (r.withSizeKeepingCentre (s, s));
}

void Knob::refreshMod()
{
    if (! getModOffset) return;
    const float v = getModOffset();
    if (std::abs (v - shownMod) > 0.002f) { shownMod = v; repaint(); }
}

void Knob::paintOverChildren (juce::Graphics& g)
{
    auto sb = slider.getBounds().toFloat();
    const auto c = sb.getCentre();
    const float size = juce::jmin (sb.getWidth(), sb.getHeight());
    const float start = juce::MathConstants<float>::pi * 1.25f, end = juce::MathConstants<float>::pi * 2.75f;

    if (lockStep >= 0)
    {
        // P-lock edit: orange ring marks the knobs that edit the selected step
        g.setColour (col::accent.withAlpha (0.55f));
        g.drawEllipse (sb.expanded (5.0f), 1.5f);
    }
    else if (std::abs (shownMod) > 0.002f)
    {
        const float base = param.getValue();
        const float to   = juce::jlimit (0.0f, 1.0f, base + shownMod);
        const float r = size * 0.5f + 4.0f;
        juce::Path arc;
        arc.addCentredArc (c.x, c.y, r, r, 0.0f, start + juce::jmin (base, to) * (end - start),
                           start + juce::jmax (base, to) * (end - start), true);
        g.setColour (juce::Colours::white.withAlpha (0.75f));
        g.strokePath (arc, juce::PathStrokeType (2.5f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const float a = start + to * (end - start);
        g.fillEllipse (c.x + r * std::sin (a) - 3.0f, c.y - r * std::cos (a) - 3.0f, 6.0f, 6.0f);
    }
    if (dragHover)
    {
        g.setColour (col::accent);
        g.drawEllipse (sb.expanded (7.0f), 2.0f);
    }
}

bool Knob::isInterestedInDragSource (const SourceDetails& d)
{
    return onModDrop != nullptr && d.description.toString().startsWith ("mod:");
}

void Knob::itemDropped (const SourceDetails& d)
{
    dragHover = false;
    if (onModDrop) onModDrop (d.description.toString().fromFirstOccurrenceOf ("mod:", false, false).getIntValue());
    repaint();
}

void Knob::refreshLock()
{
    if (lockProc == nullptr || lockSlot < 0) return;
    const int st = lockProc->getLockEditStep();
    if (st == lockStep) return;
    lockStep = st;

    if (st >= 0)
    {
        attachment.reset();                                    // the knob now edits the step's lock
        const float v = lockProc->getLock (st, lockSlot);
        slider.setValue (std::isnan (v) ? param.convertFrom0to1 (param.getValue()) : v, juce::dontSendNotification);
        slider.onValueChange = [this]
        {
            if (lockStep >= 0) lockProc->setLock (lockStep, lockSlot, (float) slider.getValue());
            repaint();
        };
    }
    else
    {
        slider.onValueChange = [this] { repaint(); };
        attachment = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (state, paramId, slider);
    }
    repaint();
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) return;
    juce::PopupMenu m;
    if (lockStep >= 0)
    {
        const bool has = ! std::isnan (lockProc->getLock (lockStep, lockSlot));
        m.addItem (3, "Clear P-lock on step " + juce::String (lockStep + 1), has);
        m.addSeparator();
    }
    if (toggleLock)
    {
        const bool locked = isLocked && isLocked();
        m.addItem (1, locked ? "Unlock (Dice changes it)" : "Lock (Dice keeps it)");
    }
    if (lockStep < 0) m.addItem (2, "Reset to default");
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this] (int r)
    {
        if (r == 1 && toggleLock) { toggleLock(); repaint(); }
        if (r == 2) param.setValueNotifyingHost (param.getDefaultValue());
        if (r == 3 && lockStep >= 0)
        {
            lockProc->clearLock (lockStep, lockSlot);
            slider.setValue (param.convertFrom0to1 (param.getValue()), juce::dontSendNotification);
            repaint();
        }
    });
}

void Knob::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    if (isLocked && isLocked())
    {
        // small lock symbol next to the label
        auto lk = juce::Rectangle<float> (r.getRight() - 18.0f, r.getY() + 30.0f, 11.0f, 9.0f);
        g.setColour (col::accent);
        g.fillRoundedRectangle (lk, 1.5f);
        juce::Path shackle;
        shackle.addCentredArc (lk.getCentreX(), lk.getY(), 3.5f, 4.0f, 0.0f, -juce::MathConstants<float>::halfPi,
                               juce::MathConstants<float>::halfPi, true);
        g.strokePath (shackle, juce::PathStrokeType (1.6f));
    }
    const bool editing = lockStep >= 0;
    g.setColour (editing ? col::accent : col::label);
    drawSpaced (g, labelText, r.removeFromTop (20.0f), juce::Justification::centred, font (Weight::SemiBold, 13.0f, 0.16f));

    if (editing)
    {
        // locked value in orange, otherwise the knob value dimmed (turning creates the lock)
        const float v = lockProc->getLock (lockStep, lockSlot);
        const bool has = ! std::isnan (v);
        g.setColour (has ? col::accent : col::dim);
        drawSpaced (g, has ? param.getText (param.convertTo0to1 (v), 32) : param.getCurrentValueAsText(),
                    r.removeFromBottom (24.0f), juce::Justification::centred, font (Weight::Bold, 16.0f, 0.02f));
        return;
    }
    g.setColour (col::text);
    drawSpaced (g, param.getCurrentValueAsText(), r.removeFromBottom (24.0f), juce::Justification::centred, font (Weight::Bold, 16.0f, 0.02f));
}

//==============================================================================
Segmented::Segmented (juce::RangedAudioParameter& p, juce::StringArray l) : labels (std::move (l))
{
    attachment = std::make_unique<juce::ParameterAttachment> (p, [this] (float v)
    {
        selected = juce::jlimit (0, labels.size() - 1, juce::roundToInt (v));
        repaint();
    });
    attachment->sendInitialUpdate();
}

Segmented::Segmented (juce::StringArray l, std::function<void (int)> cb) : labels (std::move (l)), onSelect (std::move (cb)) {}

void Segmented::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const float rad = r.getHeight() * 0.5f;
    g.setColour (col::segBg);
    g.fillRoundedRectangle (r, rad);
    g.setColour (col::track);
    g.drawRoundedRectangle (r, rad, 1.2f);

    auto inner = r.reduced (6.0f);
    const float w = inner.getWidth() / (float) labels.size();
    for (int i = 0; i < labels.size(); ++i)
    {
        auto cell = juce::Rectangle<float> (inner.getX() + w * (float) i, inner.getY(), w, inner.getHeight());
        if (i == selected)
        {
            g.setColour (col::segSel);
            g.fillRoundedRectangle (cell, cell.getHeight() * 0.5f);
        }
        g.setColour (i == selected ? col::text : col::label);
        drawSpaced (g, labels[i], cell, juce::Justification::centred,
                    font (i == selected ? Weight::Bold : Weight::SemiBold, juce::jlimit (12.0f, 17.0f, inner.getHeight() * 0.42f), 0.06f));
    }
}

void Segmented::mouseDown (const juce::MouseEvent& e)
{
    auto inner = getLocalBounds().toFloat().reduced (7.0f);
    const int i = juce::jlimit (0, labels.size() - 1, (int) ((e.position.x - inner.getX()) / (inner.getWidth() / (float) labels.size())));
    if (attachment) attachment->setValueAsCompleteGesture ((float) i);
    else { selected = i; repaint(); if (onSelect) onSelect (i); }
}

void PillButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? col::segSel : over ? juce::Colour (0xff222222) : col::segBg);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (getToggleState() ? col::accent : col::track);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);
    g.setColour (isEnabled() ? (getToggleState() ? col::accent : col::text) : col::dim);
    drawSpaced (g, getButtonText(), r, juce::Justification::centred, font (Weight::Bold, 14.0f, 0.08f));
}

//==============================================================================
Toggle::Toggle (juce::RangedAudioParameter& p)
    : attachment (p, [this] (float v) { on = v > 0.5f; repaint(); })
{
    attachment.sendInitialUpdate();
}

void Toggle::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().withSizeKeepingCentre (76.0f, 40.0f);
    g.setColour (on ? col::accent : juce::Colour (0xff1c1c1c));
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    if (! on) { g.setColour (col::track); g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f); }
    const float d = r.getHeight() - 10.0f;
    const float x = on ? r.getRight() - d - 5.0f : r.getX() + 5.0f;
    g.setColour (on ? juce::Colours::white : juce::Colour (0xff6a6a6a));
    g.fillEllipse (x, r.getY() + 5.0f, d, d);
}

void Toggle::mouseDown (const juce::MouseEvent&) { attachment.setValueAsCompleteGesture (on ? 0.0f : 1.0f); }

//==============================================================================
BufferView::BufferView (HeisenBoxProcessor& p) : proc (p)
{
    startTimerHz (40);
    setMouseCursor (juce::MouseCursor::IBeamCursor);
    setTooltip ("Click or drag in the buffer to move the play position");
}

void BufferView::timerCallback()
{
    if (proc.consumeOnsetFlash()) flash = 1.0f;
    else flash *= 0.85f;
    if (dragX >= 0.0f) scrubTo (dragX);   // hold position while the mouse is down
    repaint();
}

void BufferView::scrubTo (float x)
{
    if (waveArea.getWidth() <= 0.0f) return;
    proc.requestAnchor ((double) ((x - waveArea.getX()) / waveArea.getWidth()));
}

void BufferView::mouseDown (const juce::MouseEvent& e)
{
    if (! waveArea.expanded (0.0f, 10.0f).contains (e.position)) return;
    dragX = juce::jlimit (waveArea.getX(), waveArea.getRight(), e.position.x);
    scrubTo (dragX);
}

void BufferView::mouseDrag (const juce::MouseEvent& e)
{
    if (dragX < 0.0f) return;
    dragX = juce::jlimit (waveArea.getX(), waveArea.getRight(), e.position.x);
    scrubTo (dragX);
}

void BufferView::mouseUp (const juce::MouseEvent&) { dragX = -1.0f; }

void BufferView::mouseMove (const juce::MouseEvent& e)
{
    hoverX = waveArea.contains (e.position) ? e.position.x : -1.0f;
}

void BufferView::paint (juce::Graphics& g)
{
    auto& eng = proc.engine;
    auto bounds = getLocalBounds().toFloat();
    drawPanel (g, bounds);

    auto header = bounds.reduced (24.0f, 0.0f).removeFromTop (46.0f);
    drawSectionLabel (g, "Buffer", header.getX(), header.getCentreY() - 9.0f, 200.0f);

    // transient indicator
    {
        auto dot = juce::Rectangle<float> (header.getX() + 84.0f, header.getCentreY() - 4.0f, 8.0f, 8.0f);
        g.setColour (col::track);
        g.fillEllipse (dot);
        if (flash > 0.02f)
        {
            g.setColour (col::accent.withAlpha (flash));
            g.fillEllipse (dot);
            g.setColour (col::accent.withAlpha (flash * 0.25f));
            g.fillEllipse (dot.expanded (5.0f));
        }
    }

    g.setColour (col::label);
    drawSpaced (g, "FREEZE AT", { header.getX() + 130.0f, header.getCentreY() - 9.0f, 110.0f, 18.0f },
                juce::Justification::centredLeft, font (Weight::SemiBold, 13.0f, 0.18f));

    const bool frozen = proc.apvts.getRawParameterValue (pid::freeze)->load() > 0.5f && ! proc.isFreezeArmed();
    const bool armed  = proc.isFreezeArmed();
    const double win = juce::jmax (64.0, eng.getDisplayWindow());
    const double sr  = juce::jmax (1.0, proc.getSampleRate());
    const auto grid = proc.getGridInfo();
    {
        juce::String info = juce::String (win / sr, 2) + " s";
        if (proc.apvts.getRawParameterValue (pid::sync)->load() > 0.5f && grid.bpm > 0.0)
        {
            const double beats = win / (sr * 60.0 / grid.bpm);
            info = beats >= 4.0 ? juce::String (beats / 4.0, beats >= 8.0 ? 0 : 0) + (beats >= 8.0 ? " BARS" : " BAR")
                                : juce::String (beats, 0) + (beats > 1.5 ? " BEATS" : " BEAT");
        }
        if (frozen) info = juce::String::fromUTF8 ("FROZEN  \xc2\xb7  ") + info;
        if (armed)  info = juce::String::fromUTF8 ("ARMED  \xc2\xb7  ") + info;
        const bool blinkOn = ! armed || (juce::Time::getMillisecondCounter() / 250) % 2 == 0;
        g.setColour (frozen || armed ? col::accent.withAlpha (blinkOn ? 1.0f : 0.35f) : col::label);
        drawSpaced (g, info, header, juce::Justification::centredRight, font (Weight::SemiBold, 13.0f, 0.18f));
    }

    auto area = bounds.reduced (24.0f, 0.0f).withTrimmedTop (48.0f).withTrimmedBottom (20.0f);
    g.setColour (juce::Colour (0xff0e0e0e));
    g.fillRoundedRectangle (area, 8.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (area, 8.0f, 1.0f);

    auto wave = area.reduced (10.0f, 10.0f);
    waveArea = wave;
    const float mid = wave.getCentreY();
    const float halfH = wave.getHeight() * 0.5f;

    g.setColour (col::border);
    g.drawHorizontalLine ((int) mid, wave.getX(), wave.getRight());

    const auto writeNow = (double) eng.getDisplayWrite();
    const double startS = writeNow - win;
    const int cols = (int) wave.getWidth();
    const double spp = win / (double) juce::jmax (1, cols);

    // waveform as mirrored bars
    juce::Path wf;
    for (int x = 0; x < cols; x += 2)
    {
        const double s0 = startS + spp * x;
        const double s1 = s0 + spp * 2.0;
        auto b0 = (juce::int64) std::floor (s0 / (double) (1 << hg::GrainEngine::kPeakShift));
        auto b1 = juce::jmax (b0 + 1, (juce::int64) std::floor (s1 / (double) (1 << hg::GrainEngine::kPeakShift)));
        float pk = 0.0f;
        for (auto b = b0; b < b1; ++b) pk = juce::jmax (pk, eng.getPeak (b));
        const float hgt = juce::jmax (0.75f, juce::jmin (1.0f, std::sqrt (pk)) * halfH);
        wf.addRectangle (wave.getX() + (float) x, mid - hgt, 1.4f, hgt * 2.0f);
    }
    g.setColour (frozen ? col::accent.withAlpha (0.4f) : juce::Colour (0xff474747));
    g.fillPath (wf);

    auto xFor = [&] (double pos) { return wave.getX() + (float) ((pos - startS) / win) * wave.getWidth(); };

    // beat / bar grid while synced to a playing host
    if (grid.visible && grid.bpm > 0.0)
    {
        const double spb = sr * 60.0 / grid.bpm;
        const double beatEnd = grid.ppqAtWrite, beatStart = beatEnd - win / spb;
        if (win / spb < 256.0)
            for (double b = std::ceil (beatStart); b <= beatEnd; b += 1.0)
            {
                const double rel = (b - grid.barStart) / (double) juce::jmax (1, grid.beatsPerBar);
                const bool isBar = std::abs (rel - std::round (rel)) < 1e-6;
                const float x = xFor (writeNow - (beatEnd - b) * spb);
                if (isBar)
                {
                    g.setColour (col::text.withAlpha (0.38f));
                    g.fillRect (x - 0.75f, area.getY() + 2.0f, 1.5f, area.getHeight() - 4.0f);
                }
                else
                {
                    g.setColour (col::text.withAlpha (0.10f));
                    g.fillRect (x - 0.5f, wave.getY(), 1.0f, wave.getHeight());
                    g.setColour (col::text.withAlpha (0.45f));
                    g.fillRect (x - 0.5f, area.getY() + 2.0f, 1.0f, 7.0f);
                    g.fillRect (x - 0.5f, area.getBottom() - 9.0f, 1.0f, 7.0f);
                }
            }
    }

    // hover / scrub cursor
    const float cursorX = dragX >= 0.0f ? dragX : hoverX;
    if (cursorX >= 0.0f)
    {
        g.setColour (col::text.withAlpha (dragX >= 0.0f ? 0.5f : 0.15f));
        g.fillRect (cursorX - 0.5f, wave.getY(), 1.0f, wave.getHeight());
    }

    // anchor marker
    const double anchor = eng.getDisplayAnchor();
    if (anchor >= startS && anchor <= writeNow)
    {
        const float ax = xFor (anchor);
        juce::Path tri;
        tri.addTriangle (ax - 6.0f, area.getY() + 2.0f, ax + 6.0f, area.getY() + 2.0f, ax, area.getY() + 10.0f);
        g.setColour (col::accent);
        g.fillPath (tri);
        g.setColour (col::accent.withAlpha (0.25f));
        g.fillRect (ax - 0.5f, wave.getY(), 1.0f, wave.getHeight());
    }

    // grains as glowing particles: x = read position, y = stereo position, size = envelope
    for (int i = 0; i < hg::GrainEngine::kVoices; ++i)
    {
        const double p = eng.getDisplayVoicePos (i);
        if (p < 0.0 || p < startS || p > writeNow) continue;
        const float lvl = juce::jlimit (0.0f, 1.0f, eng.getDisplayVoiceLevel (i));
        const float px = xFor (p);
        const float py = mid - eng.getDisplayVoicePan (i) * halfH * 0.75f;
        const float rad = 2.5f + 5.5f * lvl;

        g.setColour (col::accent.withAlpha (0.12f * lvl));
        g.fillRect (px - 0.75f, wave.getY(), 1.5f, wave.getHeight());
        g.setColour (col::accent.withAlpha (0.18f * lvl + 0.04f));
        g.fillEllipse (px - rad * 2.4f, py - rad * 2.4f, rad * 4.8f, rad * 4.8f);
        g.setColour (col::accent.withAlpha (0.45f + 0.55f * lvl));
        g.fillEllipse (px - rad, py - rad, rad * 2.0f, rad * 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.6f * lvl));
        g.fillEllipse (px - rad * 0.35f, py - rad * 0.35f, rad * 0.7f, rad * 0.7f);
    }

    // write head ("now")
    g.setColour (frozen ? col::dim : col::text.withAlpha (0.8f));
    g.fillRect (wave.getRight() - 1.0f, wave.getY(), 2.0f, wave.getHeight());
}

//==============================================================================
void IconButton::paintButton (juce::Graphics& g, bool over, bool down)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (down ? col::segSel : over ? juce::Colour (0xff1e1e1e) : col::segBg);
    g.fillEllipse (r);
    g.setColour (col::track);
    g.drawEllipse (r, 1.2f);

    auto c = r.getCentre();
    g.setColour (over ? col::text : col::label);
    if (icon == Icon::Save)
    {
        auto d = juce::Rectangle<float> (0, 0, 22, 22).withCentre (c);
        juce::Path p;
        p.startNewSubPath (d.getX(), d.getY() + 2);
        p.lineTo (d.getRight() - 5, d.getY());   p.lineTo (d.getRight(), d.getY() + 5);
        p.lineTo (d.getRight(), d.getBottom());  p.lineTo (d.getX(), d.getBottom());
        p.closeSubPath();
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        g.drawRect (d.getX() + 5, d.getY() + 1, 9.0f, 6.0f, 2.0f);
        g.drawRoundedRectangle (d.getX() + 4, d.getY() + 12, 14.0f, 8.0f, 1.5f, 2.0f);
    }
    else if (icon == Icon::Undo || icon == Icon::Redo)
    {
        const float s = icon == Icon::Undo ? 1.0f : -1.0f;
        juce::Path p;
        p.addCentredArc (c.x, c.y + 1.0f, 7.0f, 6.0f, 0.0f, -2.2f * s, 1.3f * s, true);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
        const auto tip = p.getPointAlongPath (0.0f);
        juce::Path head;
        head.addTriangle (tip.x - 4.0f * s, tip.y - 1.0f, tip.x + 2.5f * s, tip.y - 4.5f, tip.x + 2.0f * s, tip.y + 3.5f);
        g.fillPath (head);
    }
    else if (icon == Icon::Dice)
    {
        auto d = juce::Rectangle<float> (0, 0, 20, 20).withCentre (c);
        g.drawRoundedRectangle (d, 4.0f, 2.0f);
        for (auto pt : { juce::Point<float> (0.28f, 0.28f), { 0.72f, 0.28f }, { 0.5f, 0.5f }, { 0.28f, 0.72f }, { 0.72f, 0.72f } })
            g.fillEllipse (d.getX() + d.getWidth() * pt.x - 1.8f, d.getY() + d.getHeight() * pt.y - 1.8f, 3.6f, 3.6f);
    }
    else
    {
        const float s = icon == Icon::Prev ? -1.0f : 1.0f;
        juce::Path p;
        p.startNewSubPath (c.x - 2.5f * s, c.y - 5.0f);
        p.lineTo (c.x + 2.5f * s, c.y);
        p.lineTo (c.x - 2.5f * s, c.y + 5.0f);
        g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
}

//==============================================================================
PresetBar::PresetBar (PresetManager& m, std::function<void()> open, std::function<void()> saveFn)
    : pm (m), openBrowser (std::move (open))
{
    for (auto* b : { &prev, &next, &save }) addAndMakeVisible (b);
    prev.onClick = [this] { pm.step (-1); };
    next.onClick = [this] { pm.step (+1); };
    save.onClick = std::move (saveFn);
    prev.setTooltip ("Previous preset");
    next.setTooltip ("Next preset");
    save.setTooltip ("Save preset");
    pm.addChangeListener (this);
}

PresetBar::~PresetBar() { pm.removeChangeListener (this); }

void PresetBar::resized()
{
    auto r = getLocalBounds();
    const int h = r.getHeight();
    prev.setBounds (r.removeFromLeft (h).reduced (3));
    r.removeFromLeft (12);
    save.setBounds (r.removeFromRight (h).reduced (3));
    r.removeFromRight (20);
    next.setBounds (r.removeFromRight (h).reduced (3));
    r.removeFromRight (12);
    boxArea = r;
}

void PresetBar::paint (juce::Graphics& g)
{
    auto r = boxArea.toFloat().reduced (1.0f);
    g.setColour (col::segBg);
    g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
    g.setColour (col::track);
    g.drawRoundedRectangle (r, r.getHeight() * 0.5f, 1.2f);

    auto inner = r.reduced (26.0f, 0.0f);
    g.setColour (col::label);
    const auto catFont = font (Weight::SemiBold, 12.0f, 0.18f);
    drawSpaced (g, pm.getCurrentCategory(), inner.removeFromLeft (stringWidth (catFont, pm.getCurrentCategory()) + 6.0f),
                juce::Justification::centredLeft, catFont);

    // chevron
    auto chev = inner.removeFromRight (20.0f);
    juce::Path p;
    const auto c = chev.getCentre();
    p.startNewSubPath (c.x - 7.0f, c.y - 3.5f); p.lineTo (c.x, c.y + 3.5f); p.lineTo (c.x + 7.0f, c.y - 3.5f);
    g.strokePath (p, juce::PathStrokeType (2.0f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    g.setColour (col::text);
    drawSpaced (g, pm.getCurrentName(), inner.reduced (6.0f, 0.0f), juce::Justification::centred, font (Weight::Bold, 17.0f, 0.02f));
}

void PresetBar::mouseDown (const juce::MouseEvent& e)
{
    if (boxArea.contains (e.getPosition()) && openBrowser) openBrowser();
}

//==============================================================================
class PresetBrowser::Grid : public juce::Component
{
public:
    explicit Grid (PresetBrowser& o) : owner (o) {}

    struct Cell { PresetInfo info; juce::Rectangle<int> r; };
    juce::Array<Cell> cells;
    int hover = -1;

    void layout (const juce::Array<PresetInfo>& items, int width)
    {
        cells.clear();
        const int gap = 18, h = 66, colW = (width - gap) / 2;
        for (int i = 0; i < items.size(); ++i)
            cells.add ({ items[i], { (i % 2) * (colW + gap), (i / 2) * (h + 14), colW, h } });
        setSize (width, juce::jmax (1, ((items.size() + 1) / 2) * (h + 14)));
        repaint();
    }

    void paint (juce::Graphics& g) override
    {
        auto& pm = owner.pm;
        for (int i = 0; i < cells.size(); ++i)
        {
            const auto& c = cells.getReference (i);
            const bool current = c.info.name == pm.getCurrentName() && c.info.isFactory == ! pm.isCurrentUser();
            auto r = c.r.toFloat().reduced (1.0f);
            g.setColour (current ? juce::Colour (0xff1d1a17) : (i == hover ? juce::Colour (0xff1c1c1c) : col::segBg));
            g.fillRoundedRectangle (r, 8.0f);
            g.setColour (current ? col::accent : col::track);
            g.drawRoundedRectangle (r, 8.0f, current ? 1.8f : 1.2f);

            auto inner = r.reduced (28.0f, 0.0f);
            auto tag = inner.removeFromRight (90.0f);
            g.setColour (col::label);
            drawSpaced (g, c.info.category, tag, juce::Justification::centredRight, font (Weight::SemiBold, 12.0f, 0.18f));

            if (! c.info.isFactory)
            {
                const float catW = stringWidth (font (Weight::SemiBold, 12.0f, 0.18f), c.info.category);
                auto pill = juce::Rectangle<float> (tag.getRight() - catW - 84.0f, r.getCentreY() - 15.0f, 70.0f, 30.0f);
                g.setColour (col::accent.withAlpha (0.16f));
                g.fillRoundedRectangle (pill, 15.0f);
                g.setColour (col::accent);
                drawSpaced (g, "USER", pill, juce::Justification::centred, font (Weight::Bold, 11.5f, 0.18f));
                inner.removeFromRight (80.0f);
            }

            g.setColour (current ? col::accent : col::text);
            drawSpaced (g, c.info.name, inner, juce::Justification::centredLeft, font (Weight::Bold, 18.0f, 0.02f));
        }
    }

    int cellAt (juce::Point<int> p) const
    {
        for (int i = 0; i < cells.size(); ++i) if (cells.getReference (i).r.contains (p)) return i;
        return -1;
    }

    void mouseMove (const juce::MouseEvent& e) override { auto h = cellAt (e.getPosition()); if (h != hover) { hover = h; repaint(); } }
    void mouseExit (const juce::MouseEvent&) override   { hover = -1; repaint(); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        auto i = cellAt (e.getPosition());
        if (i >= 0) { owner.pm.load (cells.getReference (i).info); repaint(); }
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        if (cellAt (e.getPosition()) >= 0 && owner.onClose) owner.onClose();
    }

private:
    PresetBrowser& owner;
};

PresetBrowser::PresetBrowser (PresetManager& m)
    : pm (m), source (juce::StringArray { "All", "Factory", "User" }, [this] (int) { rebuild(); })
{
    grid = std::make_unique<Grid> (*this);
    viewport.setViewedComponent (grid.get(), false);
    viewport.setScrollBarsShown (true, false);
    viewport.setScrollBarThickness (8);

    search.setTextToShowWhenEmpty ("Search", col::dim);
    search.setFont (font (Weight::Medium, 17.0f));
    search.setIndents (18, 0);
    search.setJustification (juce::Justification::centredLeft);
    search.onTextChange = [this] { rebuild(); };

    showFolder.onClick = [] { auto f = PresetManager::userPresetFolder(); f.createDirectory(); f.startAsProcess(); };
    close.onClick = [this] { if (onClose) onClose(); };

    for (auto* c : std::initializer_list<juce::Component*> { &source, &search, &viewport, &showFolder, &close })
        addAndMakeVisible (c);
}

PresetBrowser::~PresetBrowser() = default;

juce::Rectangle<int> PresetBrowser::panelArea() const
{
    return getLocalBounds().reduced (110, 70);
}

void PresetBrowser::refresh()
{
    all = pm.getAllPresets();
    rebuild();
}

void PresetBrowser::rebuild()
{
    juce::Array<PresetInfo> items;
    const auto q = search.getText().trim();
    for (auto& p : all)
    {
        if (category != "ALL" && p.category != category) continue;
        if (source.getSelected() == 1 && ! p.isFactory) continue;
        if (source.getSelected() == 2 && p.isFactory) continue;
        if (q.isNotEmpty() && ! p.name.containsIgnoreCase (q) && ! p.category.containsIgnoreCase (q)) continue;
        items.add (p);
    }
    visibleCount = items.size();
    grid->layout (items, viewport.getWidth() - 14);
    repaint();
}

void PresetBrowser::resized()
{
    auto p = panelArea().reduced (56, 40);
    auto top = p.removeFromTop (66);
    search.setBounds (top.removeFromRight (520).withSizeKeepingCentre (520, 62));

    auto bottom = p.removeFromBottom (64);
    showFolder.setBounds (bottom.removeFromLeft (260));
    close.setBounds (bottom.removeFromRight (230));
    p.removeFromBottom (28);

    p.removeFromTop (34);
    auto left = p.removeFromLeft (320);
    categoryRows.clear();
    int y = left.getY();
    for (int i = 0; i <= PresetManager::categories().size(); ++i, y += 58)
        categoryRows.add ({ left.getX(), y, left.getWidth(), 50 });

    p.removeFromLeft (46);
    auto srcRow = p.removeFromTop (64);
    source.setBounds (srcRow.removeFromLeft (470));
    p.removeFromTop (30);
    viewport.setBounds (p);
    rebuild();
}

void PresetBrowser::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto panel = panelArea().toFloat();
    g.setColour (juce::Colour (0xff121212));
    g.fillRoundedRectangle (panel, 22.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (panel.reduced (0.5f), 22.0f, 1.5f);

    auto p = panelArea().reduced (56, 40).toFloat();
    g.setColour (col::text);
    drawSpaced (g, "PRESETS", p.removeFromTop (66.0f).withWidth (400.0f), juce::Justification::centredLeft, font (Weight::Bold, 24.0f, 0.22f));

    // categories
    for (int i = 0; i < categoryRows.size(); ++i)
    {
        const juce::String name = i == 0 ? juce::String ("ALL") : PresetManager::categories()[i - 1];
        int count = 0;
        for (auto& pr : all) if (i == 0 || pr.category == name) ++count;
        auto r = categoryRows[i].toFloat();
        const bool sel = name == category;
        if (sel)
        {
            g.setColour (col::segSel);
            g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        }
        auto inner = r.reduced (30.0f, 0.0f);
        g.setColour (sel ? col::accent : col::label.brighter (0.4f));
        drawSpaced (g, name, inner, juce::Justification::centredLeft, font (Weight::Bold, 18.0f, 0.2f));
        g.setColour (col::label);
        drawSpaced (g, juce::String (count), inner, juce::Justification::centredRight, font (Weight::SemiBold, 16.0f));
    }
    if (! categoryRows.isEmpty())
    {
        g.setColour (col::border);
        const float x = (float) categoryRows[0].getRight() + 23.0f;
        g.drawVerticalLine ((int) x, (float) categoryRows[0].getY(), (float) viewport.getBottom());
    }

    // count + hint
    g.setColour (col::label);
    auto src = source.getBounds().toFloat();
    drawSpaced (g, juce::String (visibleCount) + " presets", { src.getRight() + 30.0f, src.getY(), 200.0f, src.getHeight() },
                juce::Justification::centredLeft, font (Weight::SemiBold, 15.0f, 0.04f));

    auto hint = juce::Rectangle<float> ((float) showFolder.getRight(), (float) close.getY(),
                                        (float) (close.getX() - showFolder.getRight()), (float) close.getHeight());
    drawSpaced (g, juce::String::fromUTF8 ("Click to load  \xc2\xb7  double-click to load and close"), hint,
                juce::Justification::centred, font (Weight::Medium, 15.0f, 0.04f));
}

void PresetBrowser::mouseDown (const juce::MouseEvent& e)
{
    if (! panelArea().contains (e.getPosition())) { if (onClose) onClose(); return; }
    for (int i = 0; i < categoryRows.size(); ++i)
    {
        if (categoryRows[i].contains (e.getPosition()))
        {
            category = i == 0 ? juce::String ("ALL") : PresetManager::categories()[i - 1];
            rebuild();
            return;
        }
    }
}
//==============================================================================
ModSource::ModSource (HeisenBoxProcessor& p, int src, juce::String n, bool bi)
    : proc (p), source (src), name (std::move (n)), bipolar (bi)
{
    setMouseCursor (juce::MouseCursor::DraggingHandCursor);
    setTooltip ("Drag onto any knob to modulate it");
    startTimerHz (30);
}

void ModSource::timerCallback()
{
    history[(size_t) writePos] = proc.getSourceValue (source);
    writePos = (writePos + 1) % (int) history.size();
    repaint();
}

void ModSource::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat();
    auto top = r.removeFromTop (30.0f);
    g.setColour (col::text);
    drawSpaced (g, name.toUpperCase(), top.withTrimmedRight (40.0f), juce::Justification::centredLeft, font (Weight::Bold, 14.0f, 0.18f));

    // drag handle
    auto h = top.removeFromRight (30.0f).withSizeKeepingCentre (28.0f, 28.0f);
    g.setColour (col::accent.withAlpha (dragStarted ? 1.0f : 0.85f));
    g.fillEllipse (h);
    g.setColour (juce::Colour (0xff0a0a0a));
    const auto c = h.getCentre();
    for (int k = 0; k < 4; ++k)
    {
        const float a = juce::MathConstants<float>::halfPi * (float) k;
        const juce::Point<float> tip (c.x + 8.0f * std::cos (a), c.y + 8.0f * std::sin (a));
        g.drawLine ({ c, tip }, 1.8f);
    }

    // scope
    auto scope = r.reduced (0.0f, 6.0f);
    g.setColour (juce::Colour (0xff0e0e0e));
    g.fillRoundedRectangle (scope, 6.0f);
    juce::Path line;
    for (int i = 0; i < (int) history.size(); ++i)
    {
        const float v = history[(size_t) ((writePos + i) % (int) history.size())];
        const float y = bipolar ? scope.getCentreY() - v * scope.getHeight() * 0.42f
                                : scope.getBottom() - 4.0f - juce::jlimit (0.0f, 1.0f, v) * (scope.getHeight() - 8.0f);
        const float x = scope.getX() + 4.0f + (scope.getWidth() - 8.0f) * (float) i / (float) (history.size() - 1);
        if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
    }
    g.setColour (col::accent);
    g.strokePath (line, juce::PathStrokeType (1.8f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
}

void ModSource::mouseDown (const juce::MouseEvent&) { dragStarted = false; }

void ModSource::mouseDrag (const juce::MouseEvent& e)
{
    if (dragStarted || e.getDistanceFromDragStart() < 4) return;
    if (auto* container = juce::DragAndDropContainer::findParentDragContainerFor (this))
    {
        juce::Image img (juce::Image::ARGB, 26, 26, true);
        {
            juce::Graphics g (img);
            g.setColour (col::accent);
            g.fillEllipse (1.0f, 1.0f, 24.0f, 24.0f);
        }
        dragStarted = true;
        container->startDragging ("mod:" + juce::String (source), this, juce::ScaledImage (img));
    }
}

//==============================================================================
ModSlotRow::ModSlotRow (HeisenBoxProcessor& p, int s)
    : proc (p), slot (s), amountAttachment (p.apvts, pid::modAmt (s), amount)
{
    amount.setSliderStyle (juce::Slider::LinearHorizontal);
    amount.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
    amount.getProperties().set ("bipolar", true);
    amount.getProperties().set ("thumb", 12.0f);
    amount.getProperties().set ("track", 4.0f);
    amount.setDoubleClickReturnValue (true, 50.0);
    amount.onValueChange = [this] { repaint(); };
    remove.onClick = [this]
    {
        if (auto* prm = proc.apvts.getParameter (pid::modSrc (slot))) prm->setValueNotifyingHost (0.0f);
    };
    remove.setTooltip ("Remove modulation");
    addChildComponent (amount);
    addChildComponent (remove);
    startTimerHz (8);
}

void ModSlotRow::timerCallback()
{
    const int src = (int) proc.apvts.getRawParameterValue (pid::modSrc (slot))->load();
    const int dst = (int) proc.apvts.getRawParameterValue (pid::modDst (slot))->load();
    if (src != lastSrc || dst != lastDst)
    {
        lastSrc = src; lastDst = dst;
        amount.setVisible (src > 0);
        remove.setVisible (src > 0);
        repaint();
    }
}

void ModSlotRow::resized()
{
    auto r = getLocalBounds().reduced (12, 4);
    auto top = r.removeFromTop (20);
    remove.setBounds (top.removeFromRight (26).withSizeKeepingCentre (26, 20));
    r.removeFromRight (40);
    amount.setBounds (r.removeFromTop (18));
}

void ModSlotRow::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    g.setColour (col::segBg);
    g.fillRoundedRectangle (r, 8.0f);
    g.setColour (col::track);
    g.drawRoundedRectangle (r, 8.0f, 1.0f);

    auto inner = getLocalBounds().toFloat().reduced (12.0f, 4.0f);
    auto top = inner.removeFromTop (20.0f);
    if (lastSrc <= 0)
    {
        g.setColour (col::dim);
        drawSpaced (g, "EMPTY SLOT", getLocalBounds().toFloat(), juce::Justification::centred, font (Weight::SemiBold, 11.0f, 0.18f));
        return;
    }
    const auto text = mod::sourceNames[lastSrc].toUpperCase() + juce::String::fromUTF8 ("  \xe2\x86\x92  ")
                    + juce::String (mod::targets[(size_t) juce::jlimit (0, (int) mod::targets.size() - 1, lastDst)].name).toUpperCase();
    g.setColour (col::text);
    drawSpaced (g, text, top.withTrimmedRight (26.0f), juce::Justification::centredLeft, font (Weight::Bold, 11.5f, 0.12f));
    g.setColour (col::label);
    const float amt = proc.apvts.getRawParameterValue (pid::modAmt (slot))->load();
    drawSpaced (g, (amt > 0 ? "+" : "") + juce::String (juce::roundToInt (amt)) + "%",
                inner.removeFromTop (18.0f).removeFromRight (38.0f), juce::Justification::centredRight, font (Weight::SemiBold, 11.0f));
}

//==============================================================================
namespace
{
    constexpr float kLabelW = 70.0f, kGap = 6.0f;
    constexpr float laneH[4] = { 40.0f, 46.0f, 46.0f, 30.0f };
    const char* laneNames[4] = { "TRIG", "REPEAT", "PITCH", "REV" };
}

StepGrid::StepGrid (HeisenBoxProcessor& p) : proc (p) { startTimerHz (25); }

void StepGrid::timerCallback()
{
    const int st = proc.getCurrentStep() * 100 + proc.getLockEditStep();
    if (st != lastStep) { lastStep = st; repaint(); }
}

juce::Rectangle<float> StepGrid::laneArea (int lane) const
{
    float y = 0.0f;
    for (int i = 0; i < lane; ++i) y += laneH[i] + kGap;
    return { kLabelW, y, (float) getWidth() - kLabelW, laneH[lane] };
}

juce::Rectangle<float> StepGrid::cell (int lane, int step) const
{
    auto a = laneArea (lane);
    const float w = a.getWidth() / (float) HeisenBoxProcessor::kSteps;
    const float groupGap = (step % 4 == 0 && step > 0) ? 4.0f : 1.5f;
    return { a.getX() + w * (float) step + groupGap, a.getY(), w - groupGap - 1.5f, a.getHeight() };
}

void StepGrid::paint (juce::Graphics& g)
{
    const int numSteps = 4 * (1 + (int) proc.apvts.getRawParameterValue (pid::seqSteps)->load());
    const bool on = proc.apvts.getRawParameterValue (pid::seqOn)->load() > 0.5f;
    const int current = proc.getCurrentStep();

    for (int lane = 0; lane < 4; ++lane)
    {
        auto la = laneArea (lane);
        g.setColour (col::label);
        drawSpaced (g, laneNames[lane], { 0.0f, la.getY(), kLabelW - 8.0f, la.getHeight() }, juce::Justification::centredLeft,
                    font (Weight::SemiBold, 11.5f, 0.18f));

        for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st)
        {
            auto c = cell (lane, st);
            const float alpha = st < numSteps ? 1.0f : 0.3f;
            const int v = proc.getStep (st, lane);
            const bool isCurrent = on && st == current;

            g.setColour ((isCurrent ? juce::Colour (0xff242424) : col::segBg).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (c, 5.0f);

            switch (lane)
            {
                case HeisenBoxProcessor::Trig:
                case HeisenBoxProcessor::Rev:
                    if (v != 0)
                    {
                        g.setColour (col::accent.withMultipliedAlpha (alpha * (lane == 0 ? 1.0f : 0.8f)));
                        if (lane == 0) g.fillRoundedRectangle (c.reduced (3.0f), 4.0f);
                        else
                        {
                            juce::Path tri;
                            const auto m = c.getCentre();
                            tri.addTriangle (m.x - 6.0f, m.y, m.x + 5.0f, m.y - 6.0f, m.x + 5.0f, m.y + 6.0f);
                            g.fillPath (tri);
                        }
                    }
                    break;
                case HeisenBoxProcessor::Reps:
                {
                    if (v > 0)
                    {
                        auto bar = c.reduced (3.0f);
                        bar = bar.withTop (bar.getBottom() - bar.getHeight() * (float) v / 8.0f);
                        g.setColour (col::accent.withMultipliedAlpha (alpha * 0.85f));
                        g.fillRoundedRectangle (bar, 3.0f);
                    }
                    g.setColour ((v > 0 ? col::text : col::dim).withMultipliedAlpha (alpha));
                    drawSpaced (g, v > 0 ? juce::String (v) : juce::String::fromUTF8 ("\xe2\x80\x93"), c, juce::Justification::centred,
                                font (Weight::Bold, 12.0f));
                    break;
                }
                case HeisenBoxProcessor::Pitch:
                {
                    const float mid = c.getCentreY();
                    if (v != 0)
                    {
                        const float hgt = (c.getHeight() * 0.5f - 3.0f) * (float) std::abs (v) / 12.0f;
                        auto bar = juce::Rectangle<float> (c.getX() + 3.0f, v > 0 ? mid - hgt : mid, c.getWidth() - 6.0f, hgt);
                        g.setColour (col::accent.withMultipliedAlpha (alpha * 0.85f));
                        g.fillRoundedRectangle (bar, 2.0f);
                    }
                    g.setColour (col::track.withMultipliedAlpha (alpha));
                    g.drawHorizontalLine ((int) mid, c.getX() + 3.0f, c.getRight() - 3.0f);
                    if (v != 0)
                    {
                        g.setColour (col::text.withMultipliedAlpha (alpha));
                        drawSpaced (g, (v > 0 ? "+" : "") + juce::String (v), c, juce::Justification::centred, font (Weight::Bold, 11.0f));
                    }
                    break;
                }
                default: break;
            }

            if (lane == 0 && proc.stepHasLocks (st))
            {
                g.setColour (juce::Colours::white.withMultipliedAlpha (alpha));
                g.fillEllipse (c.getRight() - 9.0f, c.getY() + 4.0f, 5.0f, 5.0f);
            }
            if (lane == 0 && st == proc.getLockEditStep())
            {
                auto col_ = cell (0, st).getUnion (cell (3, st)).expanded (2.0f, 3.0f);
                g.setColour (col::accent);
                g.drawRoundedRectangle (col_, 6.0f, 2.0f);
            }

            if (isCurrent && lane == 0)
            {
                g.setColour (col::text);
                g.fillRoundedRectangle (c.getX() + 4.0f, c.getY() - 5.0f, c.getWidth() - 8.0f, 2.5f, 1.0f);
            }
        }
    }
}

void StepGrid::edit (juce::Point<float> p, bool isDown)
{
    int lane = -1;
    for (int l = 0; l < 4; ++l)
        if (laneArea (l).expanded (0.0f, kGap * 0.5f).contains (p.withX (kLabelW + 1.0f))) lane = l;
    if (isDown) dragLane = lane;
    lane = dragLane;
    if (lane < 0 || p.x < kLabelW) return;

    auto la = laneArea (lane);
    const int st = juce::jlimit (0, HeisenBoxProcessor::kSteps - 1,
                                 (int) ((p.x - la.getX()) / (la.getWidth() / (float) HeisenBoxProcessor::kSteps)));
    const float yRel = juce::jlimit (0.0f, 1.0f, (p.y - la.getY()) / la.getHeight());

    int value = 0;
    switch (lane)
    {
        case HeisenBoxProcessor::Trig:
        case HeisenBoxProcessor::Rev:
            if (isDown) paintValue = proc.getStep (st, lane) != 0 ? 0 : 1;
            value = paintValue;
            break;
        case HeisenBoxProcessor::Reps:  value = juce::roundToInt ((1.0f - yRel) * 8.0f); break;
        case HeisenBoxProcessor::Pitch: value = juce::jlimit (-12, 12, juce::roundToInt ((0.5f - yRel) * 26.0f)); break;
        default: break;
    }
    if (proc.getStep (st, lane) != value)
    {
        proc.setStep (st, lane, value);
        if (lane == HeisenBoxProcessor::Trig && value == 0 && proc.getLockEditStep() == st)
            proc.setLockEditStep (-1);                                    // no locks on steps without TRIG
        repaint();
    }
}

void StepGrid::mouseDown (const juce::MouseEvent& e)
{
    auto trigLane = laneArea (0);
    const int st = juce::jlimit (0, HeisenBoxProcessor::kSteps - 1,
                                 (int) ((e.position.x - trigLane.getX()) / (trigLane.getWidth() / (float) HeisenBoxProcessor::kSteps)));
    const bool onTrig = e.position.x >= kLabelW && trigLane.expanded (0.0f, kGap * 0.5f).contains (e.position.withX (kLabelW + 1.0f));

    if (e.mods.isPopupMenu() && onTrig)
    {
        juce::PopupMenu m;
        m.addItem (1, "Clear P-locks on step " + juce::String (st + 1), proc.stepHasLocks (st));
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [this, st] (int r)
        {
            if (r == 1) { proc.clearStepLocks (st); repaint(); }
        });
        return;
    }

    // P-LOCK mode: clicking a step with TRIG on selects (or deselects) it for locking
    if (onTrig && isLockMode && isLockMode())
    {
        dragLane = -1;
        if (proc.getStep (st, HeisenBoxProcessor::Trig) == 0) return;   // locks only on TRIG steps
        proc.setLockEditStep (proc.getLockEditStep() == st ? -1 : st);
        repaint();
        return;
    }
    edit (e.position, true);
}
void StepGrid::mouseDrag (const juce::MouseEvent& e) { if (dragLane >= 0) edit (e.position, false); }

//==============================================================================
namespace
{
    constexpr float kFxLabelW = 96.0f, kFxRowH = 30.0f, kFxGap = 6.0f;
}

FxGrid::FxGrid (HeisenBoxProcessor& p) : proc (p) { startTimerHz (25); }

juce::Rectangle<float> FxGrid::cell (int f, int step) const
{
    const float w = ((float) getWidth() - kFxLabelW) / (float) HeisenBoxProcessor::kSteps;
    const float groupGap = (step % 4 == 0 && step > 0) ? 4.0f : 1.5f;
    return { kFxLabelW + w * (float) step + groupGap, (float) f * (kFxRowH + kFxGap), w - groupGap - 1.5f, kFxRowH };
}

int FxGrid::rowAt (float y) const
{
    const int r = (int) (y / (kFxRowH + kFxGap));
    return juce::isPositiveAndBelow (r, (int) hg::NumFx) ? r : -1;
}

void FxGrid::paint (juce::Graphics& g)
{
    const int numSteps = 4 * (1 + (int) proc.apvts.getRawParameterValue (pid::seqSteps)->load());
    const int current = proc.getFxCurrentStep();

    for (int f = 0; f < (int) hg::NumFx; ++f)
    {
        const float y = (float) f * (kFxRowH + kFxGap);
        const bool sel = f == selectedFx;
        auto label = juce::Rectangle<float> (0.0f, y, kFxLabelW - 10.0f, kFxRowH);
        if (sel)
        {
            g.setColour (col::segSel);
            g.fillRoundedRectangle (label, kFxRowH * 0.5f);
        }
        g.setColour (sel ? col::accent : col::label.brighter (0.3f));
        drawSpaced (g, fx::names[f].toUpperCase(), label.reduced (12.0f, 0.0f), juce::Justification::centredLeft,
                    font (Weight::Bold, 12.0f, 0.16f));

        // activity meter next to the name
        const float amt = juce::jlimit (0.0f, 1.0f, proc.getFxAmount (f));
        if (amt > 0.01f)
        {
            g.setColour (col::accent.withAlpha (0.25f + 0.75f * amt));
            g.fillEllipse (label.getRight() - 14.0f, label.getCentreY() - 3.0f, 6.0f, 6.0f);
        }

        for (int st = 0; st < HeisenBoxProcessor::kSteps; ++st)
        {
            auto c = cell (f, st);
            const float alpha = st < numSteps ? 1.0f : 0.3f;
            const bool isCurrent = st == current;
            g.setColour ((isCurrent ? juce::Colour (0xff242424) : col::segBg).withMultipliedAlpha (alpha));
            g.fillRoundedRectangle (c, 5.0f);
            const int v = proc.getFx (f, st);
            if (v > 0)
            {
                auto inner = c.reduced (3.0f);
                if (v == 1) inner = inner.withTop (inner.getCentreY());           // half
                g.setColour (col::accent.withMultipliedAlpha (alpha * (sel ? 1.0f : 0.8f)));
                g.fillRoundedRectangle (inner, 3.0f);
            }
            if (isCurrent)
            {
                g.setColour (col::text.withAlpha (0.55f));
                g.drawRoundedRectangle (c.reduced (0.5f), 5.0f, 1.0f);
            }
        }
    }
}

void FxGrid::mouseDown (const juce::MouseEvent& e)
{
    const int r = rowAt (e.position.y);
    dragRow = -1;
    if (r < 0) return;
    if (e.position.x < kFxLabelW)
    {
        selectedFx = r;
        if (onSelectFx) onSelectFx (r);
        repaint();
        return;
    }
    const float w = ((float) getWidth() - kFxLabelW) / (float) HeisenBoxProcessor::kSteps;
    const int st = juce::jlimit (0, HeisenBoxProcessor::kSteps - 1, (int) ((e.position.x - kFxLabelW) / w));
    paintValue = (proc.getFx (r, st) + 1) % 3;                            // off -> half -> full -> off
    dragRow = r;
    proc.setFx (r, st, paintValue);
    if (selectedFx != r) { selectedFx = r; if (onSelectFx) onSelectFx (r); }
    repaint();
}

void FxGrid::mouseDrag (const juce::MouseEvent& e)
{
    if (dragRow < 0 || e.position.x < kFxLabelW) return;
    const float w = ((float) getWidth() - kFxLabelW) / (float) HeisenBoxProcessor::kSteps;
    const int st = juce::jlimit (0, HeisenBoxProcessor::kSteps - 1, (int) ((e.position.x - kFxLabelW) / w));
    if (proc.getFx (dragRow, st) != paintValue) { proc.setFx (dragRow, st, paintValue); repaint(); }
}

//==============================================================================
HoldPad::HoldPad (HeisenBoxProcessor& p, int f) : proc (p), fx (f)
{
    setTooltip ("Hold: " + fx::names[f] + " at full strength while pressed");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    startTimerHz (25);
}

void HoldPad::paint (juce::Graphics& g)
{
    auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool held = proc.isFxHeld (fx);
    g.setColour (held ? col::accent : col::segBg);
    g.fillRoundedRectangle (r, 7.0f);
    g.setColour (held ? col::accent : col::track);
    g.drawRoundedRectangle (r, 7.0f, 1.2f);
    g.setColour (held ? juce::Colour (0xff0a0a0a) : col::label);
    drawSpaced (g, "HOLD", r, juce::Justification::centred, font (Weight::Bold, 11.0f, 0.2f));
}

void HoldPad::mouseDown (const juce::MouseEvent&) { proc.setFxHold (fx, true); repaint(); }
void HoldPad::mouseUp (const juce::MouseEvent&)   { proc.setFxHold (fx, false); repaint(); }

//==============================================================================
CreditsOverlay::CreditsOverlay (juce::Image img) : logo (std::move (img))
{
    for (auto* l : { &website, &github })
    {
        l->setFont (font (Weight::SemiBold, 17.0f, 0.03f), false, juce::Justification::centred);
        l->setColour (juce::HyperlinkButton::textColourId, col::accent);
        addAndMakeVisible (l);
    }
    close.onClick = [this] { if (onClose) onClose(); };
    addAndMakeVisible (close);
    setWantsKeyboardFocus (true);
}

juce::Rectangle<int> CreditsOverlay::panelArea() const
{
    return getLocalBounds().withSizeKeepingCentre (820, 680);
}

void CreditsOverlay::resized()
{
    auto p = panelArea().reduced (50, 40);
    logoArea = p.removeFromTop (110).toFloat();
    close.setBounds (p.removeFromBottom (56).withSizeKeepingCentre (200, 56));
    p.removeFromBottom (16);
    textArea = p.toFloat();

    // link positions are fixed relative to the text layout drawn in paint()
    const int y0 = p.getY();
    website.setBounds (p.getCentreX() - 160, y0 + 164, 320, 26);
    github.setBounds  (p.getCentreX() - 200, y0 + 322, 400, 26);
}

void CreditsOverlay::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colours::black.withAlpha (0.72f));
    auto panel = panelArea().toFloat();
    g.setColour (juce::Colour (0xff121212));
    g.fillRoundedRectangle (panel, 22.0f);
    g.setColour (col::border);
    g.drawRoundedRectangle (panel.reduced (0.5f), 22.0f, 1.5f);

    if (logo.isValid())
    {
        const float h = 84.0f, w = h * (float) logo.getWidth() / (float) logo.getHeight();
        g.drawImage (logo, juce::Rectangle<float> (w, h).withCentre (logoArea.getCentre()), juce::RectanglePlacement::stretchToFit);
    }

    auto t = textArea;
    auto line = [&] (const juce::String& text, const juce::Font& f, juce::Colour c, float h)
    {
        g.setColour (c);
        drawSpaced (g, text, t.removeFromTop (h), juce::Justification::centred, f);
    };

    // heisen + BOX title, as in the main window
    {
        auto f = font (Weight::Bold, 34.0f, 0.04f);
        const juce::String a ("heisen"), b ("BOX");
        const float wa = stringWidth (f, a), wb = stringWidth (f, b);
        auto r = t.removeFromTop (44.0f);
        const float x = r.getCentreX() - (wa + wb) * 0.5f;
        g.setFont (f);
        g.setColour (col::text);
        g.drawText (a, juce::Rectangle<float> (x, r.getY(), wa + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
        g.setColour (col::accent);
        g.drawText (b, juce::Rectangle<float> (x + wa, r.getY(), wb + 4.0f, r.getHeight()), juce::Justification::centredLeft, false);
    }
    line ("VERSION " + juce::String (JucePlugin_VersionString), font (Weight::SemiBold, 12.0f, 0.3f), col::label, 22.0f);
    t.removeFromTop (24.0f);

    line ("This plugin is a homage to the original Heizenbox plugin from 2005 by SXP.", font (Weight::Medium, 17.0f), col::text, 30.0f);
    t.removeFromTop (12.0f);
    line ("Idea, GUI and concept by Frank \"Xenox\" Neumann", font (Weight::Bold, 17.0f), col::text, 30.0f);
    t.removeFromTop (30.0f);                                    // website link
    t.removeFromTop (10.0f);
    line ("Built together with Claude (Anthropic).", font (Weight::Medium, 17.0f), col::text, 30.0f);

    t.removeFromTop (22.0f);
    g.setColour (col::border);
    g.drawHorizontalLine ((int) t.getY(), t.getX() + 80.0f, t.getRight() - 80.0f);
    t.removeFromTop (18.0f);

    line ("OPEN SOURCE", font (Weight::SemiBold, 12.0f, 0.3f), col::label, 22.0f);
    line ("Licensed under the GNU AGPL-3.0", font (Weight::Medium, 15.0f), col::label.brighter (0.3f), 26.0f);
    t.removeFromTop (30.0f);                                    // github link
    line (juce::String::fromUTF8 ("JUCE (AGPLv3)  \xc2\xb7  clap-juce-extensions (MIT)  \xc2\xb7  Montserrat font (SIL OFL)"),
          font (Weight::Medium, 13.0f, 0.02f), col::dim, 24.0f);
    line ("VST is a trademark of Steinberg Media Technologies GmbH.", font (Weight::Medium, 12.0f, 0.02f), col::dim, 20.0f);
}

void CreditsOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (! panelArea().contains (e.getPosition()) && onClose) onClose();
}

bool CreditsOverlay::keyPressed (const juce::KeyPress& k)
{
    if (k == juce::KeyPress::escapeKey) { if (onClose) onClose(); return true; }
    return false;
}

} // namespace hg::ui
