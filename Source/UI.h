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
    // Particular-Sound design language (new look like eCLIPse: copper red, Barlow, no panel screws)
    inline const juce::Colour bg         { 0xff0a0a0a };
    inline const juce::Colour panel      { 0xff131313 };
    inline const juce::Colour border     { 0xff222222 };   // panel border
    inline const juce::Colour well       { 0xff0f0f0f };   // recessed areas
    inline const juce::Colour wellAlt    { 0xff151515 };
    inline const juce::Colour segBg      { 0xff1a1a1a };   // pill
    inline const juce::Colour pillBorder { 0xff2c2c2c };
    inline const juce::Colour segSel     { 0xff363636 };   // pill on
    inline const juce::Colour knob       { 0xff222222 };
    inline const juce::Colour track      { 0xff272727 };
    inline const juce::Colour accent     { 0xffe05c3d };   // copper red (like eCLIPse)
    inline const juce::Colour accentHi   { 0xffff9f80 };
    inline const juce::Colour label      { 0xff8e8e8e };   // dim text
    inline const juce::Colour dim        { 0xff4a4a4a };   // faint text
    inline const juce::Colour text       { 0xffededed };
}

enum class Weight { Medium, SemiBold, Bold };
juce::Font font (Weight w, float height, float kerning = 0.0f);
inline juce::Font captionFont() { return font (Weight::SemiBold, 10.5f, 0.14f); }   // "FILTER" style
inline juce::Font valueFont()   { return font (Weight::SemiBold, 12.5f, 0.04f); }
void drawSpaced (juce::Graphics&, const juce::String& text, juce::Rectangle<float> area,
                 juce::Justification just, const juce::Font& f);

/** Dark brushed-metal panel (screws optional, off in the new look). */
void drawPanel (juce::Graphics&, juce::Rectangle<float> r, float radius = 14.0f, bool screws = false);
void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float angle);
/** Recessed area (well) with an inner shadow at the top edge. */
void drawWell (juce::Graphics&, juce::Rectangle<float> r, float corner);
void drawInset (juce::Graphics&, juce::Rectangle<float> r, float corner);
void drawSectionLabel (juce::Graphics&, const juce::String&, float x, float y, float w,
                       juce::Justification just = juce::Justification::centredLeft);
/** "heisen" + "BOX" (accent) and a small, darker version number, like outSIDer. */
void drawProductName (juce::Graphics&, juce::Rectangle<float> area, float height, juce::Justification, bool withVersion = true);

//==============================================================================
class LookAndFeel : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float start, float end, juce::Slider&) override;
    void drawLinearSlider (juce::Graphics&, int x, int y, int w, int h, float pos, float minPos, float maxPos,
                           juce::Slider::SliderStyle, juce::Slider&) override;
    void drawButtonBackground (juce::Graphics&, juce::Button&, const juce::Colour&, bool over, bool down) override;
    void drawButtonText (juce::Graphics&, juce::TextButton&, bool over, bool down) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override;
    juce::Font getLabelFont (juce::Label&) override;
    juce::Font getPopupMenuFont() override;
    juce::Font getSliderPopupFont (juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int w, int h, bool down, int bx, int by, int bw, int bh, juce::ComboBox&) override;
    void positionComboBoxText (juce::ComboBox&, juce::Label&) override;
    void drawPopupMenuBackground (juce::Graphics&, int w, int h) override;
    void drawTooltip (juce::Graphics&, const juce::String&, int w, int h) override;
    juce::Rectangle<int> getTooltipBounds (const juce::String&, juce::Point<int>, juce::Rectangle<int>) override;
    juce::Label* createSliderTextBox (juce::Slider&) override;
};

/** Rotary slider with outSIDer drag handling: vertical or horizontal movement, Shift = five times finer. */
class FineSlider : public juce::Slider
{
public:
    std::function<void()> onContextMenu;      // right-click
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
private:
    double dragProportion = 0.0;
    juce::Point<float> lastPos;
};

//==============================================================================
/** Rotary knob like outSIDer: caption above, editable value below (click to type),
    drag with Shift = fine, double-click = default. */
class Knob : public juce::Component, public juce::DragAndDropTarget
{
public:
    Knob (juce::AudioProcessorValueTreeState&, const juce::String& paramID, const juce::String& label, bool bipolar = false);
    void paint (juce::Graphics&) override;
    void resized() override;
    void paintOverChildren (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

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
    void showMenu();
    void updateValueColour();
    juce::Rectangle<float> knobCircle() const;    // rotary area in knob coordinates
    float shownMod = 0.0f;
    bool dragHover = false;
    juce::AudioProcessorValueTreeState& state;
    juce::String paramId;
    juce::RangedAudioParameter& param;
    juce::String labelText;
    FineSlider slider;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    HeisenBoxProcessor* lockProc = nullptr;
    int lockSlot = -1, lockStep = -1;
};

/** Segmented pill selector bound to a choice or bool parameter (outSIDer style). */
class Segmented : public juce::Component
{
public:
    Segmented (juce::RangedAudioParameter&, juce::StringArray labels);
    Segmented (juce::StringArray labels, std::function<void (int)> onSelect); // unbound (UI-only)
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    void setSelected (int i) { selected = i; repaint(); }
    int  getSelected() const { return selected; }

private:
    juce::Rectangle<float> itemBounds (int i) const;
    int itemAt (juce::Point<float>) const;
    juce::StringArray labels;
    int selected = 0, hover = -1;
    std::unique_ptr<juce::ParameterAttachment> attachment;
    std::function<void (int)> onSelect;
};

/** Pill text button (outSIDer TextButton look); toggled = highlighted pill. */
class PillButton : public juce::Button
{
public:
    explicit PillButton (const juce::String& t) : juce::Button (t) {}
    void paintButton (juce::Graphics&, bool over, bool down) override;
};

/** Pill switch bound to a bool parameter (orange when on, like outSIDer). */
class Toggle : public juce::Component
{
public:
    explicit Toggle (juce::RangedAudioParameter&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }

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
    void mouseMove (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override { repaint(); }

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
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    void refresh();
    std::function<void()> onClose;

private:
    class Grid;
    void rebuild();
    juce::Rectangle<int> card() const;
    juce::Rectangle<int> categoryArea() const;
    juce::Rectangle<int> categoryRow (int i) const;
    int countFor (int categoryIndex) const;

    PresetManager& pm;
    juce::Array<PresetInfo> all;
    int category = 0, hoverCategory = -1;              // 0 = all
    Segmented source;
    juce::TextEditor search;
    juce::Viewport viewport;
    std::unique_ptr<Grid> grid;
    juce::TextButton showFolder { "Show folder" }, close { "Close" };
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
/** Credits overlay, opened by clicking the Particular-Sound logo. */
class CreditsOverlay : public juce::Component
{
public:
    explicit CreditsOverlay (juce::Image logo);
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;
    std::function<void()> onClose;

private:
    juce::Rectangle<int> card() const;
    juce::Image logo;
    juce::HyperlinkButton website { "www.particular-sound.de", juce::URL ("https://www.particular-sound.de") },
                          github  { "github.com/XenoxAFL/heisenBOX", juce::URL ("https://github.com/XenoxAFL/heisenBOX") };
};

/** Save dialog drawn on top of the editor (outSIDer style). */
class SavePresetOverlay : public juce::Component
{
public:
    SavePresetOverlay();
    std::function<bool (const juce::String&)> nameExists;
    std::function<bool (const juce::String& name, const juce::String& category)> save;

    void open (const juce::String& suggestedName, const juce::String& suggestedCategory);
    void close();
    void paint (juce::Graphics&) override;
    void resized() override;
    void mouseUp (const juce::MouseEvent&) override;
    bool keyPressed (const juce::KeyPress&) override;

private:
    juce::Rectangle<int> card() const;
    void updateHint();
    void commit();
    juce::TextEditor nameEditor;
    Segmented categorySel;
    int category = 0;
    juce::TextButton saveButton { "Save" }, cancelButton { "Cancel" }, folderButton { "Show folder" };
    juce::String hint;
    bool hintIsWarning = false;
};

/** Click area (base of the logo button). */
class ClickArea : public juce::Component, public juce::SettableTooltipClient
{
public:
    ClickArea() { setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    void mouseUp (const juce::MouseEvent& e) override { if (e.mouseWasClicked() && onClick) onClick(); }
    void mouseEnter (const juce::MouseEvent&) override { repaint(); }
    void mouseExit (const juce::MouseEvent&) override  { repaint(); }
    std::function<void()> onClick;
};

/** Particular-Sound logo in a thin black frame with two screws (opens the credits). */
class LogoButton : public ClickArea
{
public:
    explicit LogoButton (juce::Image img) : logo (std::move (img)) {}
    void paint (juce::Graphics&) override;
private:
    juce::Image logo;
};

/** Small oscilloscope of the plugin output in the header. */
class Scope : public juce::Component, private juce::Timer
{
public:
    explicit Scope (std::function<int (float*, int)> readLatest);
    void paint (juce::Graphics&) override;
private:
    void timerCallback() override;
    std::function<int (float*, int)> read;
    std::vector<float> buf, shown;
    float gain = 1.0f;
};

} // namespace hg::ui
