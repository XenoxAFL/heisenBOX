#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <juce_gui_extra/juce_gui_extra.h>
#include "Presets.h"

class HeisenBoxProcessor;

namespace hg::ui
{
//==============================================================================
namespace col
{
    inline const juce::Colour bg       { 0xff0a0a0a };
    inline const juce::Colour panel    { 0xff131313 };
    inline const juce::Colour border   { 0xff202020 };
    inline const juce::Colour segBg    { 0xff151515 };
    inline const juce::Colour segSel   { 0xff2e2e2e };
    inline const juce::Colour knob     { 0xff222222 };
    inline const juce::Colour track    { 0xff2a2a2a };
    inline const juce::Colour accent   { 0xffe6944e };
    inline const juce::Colour label    { 0xff8d8d8d };
    inline const juce::Colour dim      { 0xff5c5c5c };
    inline const juce::Colour text     { 0xfff2f2f2 };
}

enum class Weight { Medium, SemiBold, Bold };
juce::Font font (Weight w, float height, float kerning = 0.0f);
void drawSpaced (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area,
                 juce::Justification just, const juce::Font& f);

void drawPanel (juce::Graphics&, juce::Rectangle<float> r, float radius = 14.0f);
void drawSectionLabel (juce::Graphics&, const juce::String&, float x, float y, float w,
                       juce::Justification just = juce::Justification::centredLeft);

//==============================================================================
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    juce::Font getTextButtonFont (juce::TextButton&, int) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    juce::Font getAlertWindowTitleFont() override;
    juce::Font getAlertWindowMessageFont() override;
    juce::Font getAlertWindowFont() override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getPopupMenuFont() override;
    void fillTextEditorBackground (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawTextEditorOutline (juce::Graphics&, int w, int h, juce::TextEditor&) override;
    void drawAlertBox (juce::Graphics&, juce::AlertWindow&, const juce::Rectangle<int>& textArea, juce::TextLayout&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
};

//==============================================================================
/** Rotary knob: label above, value text below (like outSIDer). */
class Knob : public juce::Component, public juce::DragAndDropTarget
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& label, bool bipolar = false);
    void paint (juce::Graphics&) override;
    void resized() override;

    void paintOverChildren (juce::Graphics&) override;

    // dice lock (right-click on the knob)
    std::function<bool()> isLocked;
    std::function<void()> toggleLock;

    // modulation: ring display + drop target for mod sources ("mod:<n>")
    std::function<float()> getModOffset;
    std::function<void (int source)> onModDrop;
    void refreshMod();

    // parameter lock editing (issue #2): while a sequencer step is selected for locking,
    // the knob edits that step's lock instead of the parameter
    void setLockSlot (HeisenBoxProcessor* proc, int slot) { lockProc = proc; lockSlot = slot; }
    void refreshLock();
    bool isEditingLock() const { return lockStep >= 0; }

    bool isInterestedInDragSource (const SourceDetails& d) override;
    void itemDragEnter (const SourceDetails&) override { dragHover = true; repaint(); }
    void itemDragExit (const SourceDetails&) override  { dragHover = false; repaint(); }
    void itemDropped (const SourceDetails&) override;

private:
    void mouseDown (const juce::MouseEvent&) override;
    float shownMod = 0.0f;
    bool dragHover = false;
    juce::AudioProcessorValueTreeState& state;
    juce::String paramId;
    juce::RangedAudioParameter& param;
    juce::String labelText;
    juce::Slider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    HeisenBoxProcessor* lockProc = nullptr;
    int lockSlot = -1, lockStep = -1;
};

/** Segmented pill selector bound to a choice or bool parameter. */
class Segmented : public juce::Component
{
public:
    Segmented (juce::RangedAudioParameter&, juce::StringArray labels);
    Segmented (juce::StringArray labels, std::function<void (int)> onSelect); // unbound (UI-only)
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void setSelected (int i) { selected = i; repaint(); }
    int  getSelected() const { return selected; }

private:
    juce::StringArray labels;
    int selected = 0;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::function<void (int)> onSelect;
};

/** Small pill text button (A/B etc.). */
class PillButton : public juce::Button
{
public:
    explicit PillButton (const juce::String& t) : juce::Button (t) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

/** Orange pill toggle bound to a bool parameter. */
class Toggle : public juce::Component
{
public:
    explicit Toggle (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    bool on = false;
    juce::ParameterAttachment attachment;
};

//==============================================================================
/** Realtime view of the recording buffer with write head and grain play heads. */
class BufferView : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit BufferView (HeisenBoxProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override { hoverX = -1.0f; }

private:
    void timerCallback() override;
    void scrubTo (float x);
    HeisenBoxProcessor& proc;
    juce::Rectangle<float> waveArea;
    float dragX = -1.0f, hoverX = -1.0f, flash = 0.0f;
};

//==============================================================================
class IconButton : public juce::Button
{
public:
    enum class Icon { Prev, Next, Save, Undo, Redo, Dice };
    explicit IconButton (Icon i) : juce::Button ({}), icon (i) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;

private:
    Icon icon;
};

class PresetBar : public juce::Component, private juce::ChangeListener
{
public:
    PresetBar (PresetManager&, std::function<void()> openBrowser, std::function<void()> save);
    ~PresetBar() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    void changeListenerCallback (juce::ChangeBroadcaster*) override { repaint(); }
    PresetManager& pm;
    IconButton prev { IconButton::Icon::Prev }, next { IconButton::Icon::Next }, save { IconButton::Icon::Save };
    juce::Rectangle<int> boxArea;
    std::function<void()> openBrowser;
};

//==============================================================================
class PresetBrowser : public juce::Component
{
public:
    explicit PresetBrowser (PresetManager&);
    ~PresetBrowser() override;
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    void refresh();
    std::function<void()> onClose;

private:
    class Grid;
    void rebuild();
    juce::Rectangle<int> panelArea() const;

    PresetManager& pm;
    juce::Array<PresetInfo> all;
    juce::String category { "ALL" };
    Segmented source;
    juce::TextEditor search;
    juce::Viewport viewport;
    std::unique_ptr<Grid> grid;
    juce::TextButton showFolder { "Show folder" }, close { "Close" };
    juce::Array<juce::Rectangle<int>> categoryRows;
    int visibleCount = 0;
};
//==============================================================================
/** Drag handle + live meter of a modulation source. */
class ModSource : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    ModSource (HeisenBoxProcessor&, int sourceIndex, juce::String name, bool bipolar);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    HeisenBoxProcessor& proc;
    int source;
    juce::String name;
    bool bipolar;
    std::array<float, 64> history {};
    int writePos = 0;
    bool dragStarted = false;
};

/** One row of the modulation matrix: "LFO 1 -> Cutoff", amount, remove. */
class ModSlotRow : public juce::Component, private juce::Timer
{
public:
    ModSlotRow (HeisenBoxProcessor&, int slot);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    void timerCallback() override;
    HeisenBoxProcessor& proc;
    int slot;
    juce::Slider amount;
    juce::AudioProcessorValueTreeState::SliderAttachment amountAttachment;
    PillButton remove { juce::String::fromUTF8 ("\xc3\x97") };
    int lastSrc = -1, lastDst = -1;
};

/** 16-step stutter sequencer: trigger, repeats, pitch and reverse lanes. */
class StepGrid : public juce::Component, private juce::Timer
{
public:
    explicit StepGrid (HeisenBoxProcessor&);
    std::function<bool()> isLockMode;   // P-LOCK active: clicking a TRIG step selects it for locking
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    juce::Rectangle<float> laneArea (int lane) const;
    juce::Rectangle<float> cell (int lane, int step) const;
    void edit (juce::Point<float>, bool isDown);
    HeisenBoxProcessor& proc;
    int dragLane = -1, paintValue = 0, lastStep = -2;
};

//==============================================================================
/** FX grid (issue #7): one row per effect x 16 steps; click cycles off -> half -> full. */
class FxGrid : public juce::Component, private juce::Timer
{
public:
    explicit FxGrid (HeisenBoxProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    std::function<void (int fx)> onSelectFx;
    int selectedFx = 0;

private:
    void timerCallback() override { repaint(); }
    juce::Rectangle<float> cell (int fx, int step) const;
    int rowAt (float y) const;
    HeisenBoxProcessor& proc;
    int paintValue = -1, dragRow = -1;
};

/** Momentary pad: the effect is on (full strength) while the pad is held. */
class HoldPad : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    HoldPad (HeisenBoxProcessor&, int fx);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    void timerCallback() override { repaint(); }
    HeisenBoxProcessor& proc;
    int fx;
};

//==============================================================================
/** Credits overlay, opened by clicking the Particular Sound logo. */
class CreditsOverlay : public juce::Component
{
public:
    explicit CreditsOverlay (juce::Image logo);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseDown (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void()> onClose;

private:
    juce::Rectangle<int> panelArea() const;
    juce::Image logo;
    juce::HyperlinkButton website { "www.particular-sound.de", juce::URL ("https://www.particular-sound.de") },
                          github  { "github.com/XenoxAFL/heisenBOX", juce::URL ("https://github.com/XenoxAFL/heisenBOX") };
    juce::TextButton close { "Close" };
    juce::Rectangle<float> logoArea, textArea;
};

/** Invisible click area on top of the logo. */
class ClickArea : public juce::Component, public juce::SettableTooltipClient
{
public:
    ClickArea() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
    std::function<void()> onClick;
};

} // namespace hg::ui
