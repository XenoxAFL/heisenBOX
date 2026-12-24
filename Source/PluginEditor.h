#pragma once
#include "PluginProcessor.h"
#include "UI.h"

class HeisenBoxEditor : public juce::AudioProcessorEditor,
                          private juce::AudioProcessorValueTreeState::Listener,
                          private juce::AsyncUpdater,
                          private juce::Timer
{
public:
    static constexpr int kW = 1200, kH = 940;     // same design size as outSIDer

    explicit HeisenBoxEditor (HeisenBoxProcessor&);
    ~HeisenBoxEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;
    void showTab (int);
    void showCredits (bool show);
    bool isShowingCredits() const { return credits != nullptr && credits->isVisible(); }

private:
    class Root : public juce::Component, public juce::DragAndDropContainer
    {
    public:
        explicit Root (HeisenBoxEditor& e) : ed (e) {}
        void paint (juce::Graphics& g) override { ed.paintRoot (g); }
    private:
        HeisenBoxEditor& ed;
    };

    void paintRoot (juce::Graphics&);
    void layoutRoot();
    void openBrowser();
    void openSaveDialog();
    void parameterChanged (const juce::String&, float) override { triggerAsyncUpdate(); }
    void handleAsyncUpdate() override { root.repaint(); }
    void timerCallback() override;
    bool keyPressed (const juce::KeyPress&) override;

    HeisenBoxProcessor& proc;
    bool sizeRestored = false;   // don't store sizes before the saved one was applied
    hg::ui::LookAndFeel laf;
    Root root { *this };
    juce::Image logo;
    juce::TooltipWindow tooltips { this, 600 };

    hg::ui::PresetBar presetBar;
    hg::ui::Segmented timing, direction, shape, filterType, scale;
    hg::ui::Toggle freeze;
    hg::ui::BufferView bufferView;

    hg::ui::Knob length, repeats, offset, pitch, xfade, window;
    hg::ui::Knob lenModDepth, lenModRate, pitchModDepth, pitchModRate;
    hg::ui::Knob shuffle, randomize, gateDepth, gateRate;
    hg::ui::Knob cutoff, resonance, lfoDepth, lfoRate;
    hg::ui::Knob mix, output;
    hg::ui::Knob density, spray, width, feedback, diffusion, transient;

    // morph A <-> B
    hg::ui::PillButton captureB { juce::String::fromUTF8 ("\xe2\x86\x92 B") }, swapAB { juce::String::fromUTF8 ("A \xe2\x87\x84 B") };
    juce::Slider morph;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> morphAttachment;

    // undo / redo / dice
    hg::ui::IconButton undoBtn { hg::ui::IconButton::Icon::Undo }, redoBtn { hg::ui::IconButton::Icon::Redo },
                       diceBtn { hg::ui::IconButton::Icon::Dice };
    hg::ui::PillButton diceMtx { "MTX" }, diceSeq { "SEQ" }, diceFx { "FX" };
    std::unique_ptr<hg::ui::Segmented> freezeQuant;

    // bottom tabs: Modulation | Matrix | Sequencer
    hg::ui::Segmented tabs;
    int currentTab = 0;
    juce::Array<juce::Component*> tabComponents[4];

    // matrix
    hg::ui::ModSource lfo1Src, lfo2Src, envSrc, rndSrc;
    hg::ui::Knob lfo1RateK, lfo2RateK, rndRateK;
    juce::ComboBox lfo1Shape, lfo2Shape;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lfo1ShapeAtt, lfo2ShapeAtt;
    std::vector<std::unique_ptr<hg::ui::ModSlotRow>> slotRows;
    juce::Array<juce::Rectangle<float>> tiles;

    // sequencer + MIDI
    hg::ui::Toggle seqOn;
    hg::ui::Segmented seqRate, seqSteps, midiMode;
    hg::ui::StepGrid stepGrid;
    hg::ui::PillButton pLockBtn { "P-LOCK" };

    // FX tab (#7)
    hg::ui::FxGrid fxGrid;
    std::vector<std::unique_ptr<hg::ui::HoldPad>> holdPads;
    std::vector<std::unique_ptr<hg::ui::Knob>> fxKnobs;          // 5 effects x 3 knobs
    int selectedFx = 0;
    void selectFx (int);
    bool pLockMode = false, lastPLockMode = false;
    int lastLockStep = -1;
    juce::Array<hg::ui::Knob*> lockKnobs;

    juce::Array<hg::ui::Knob*> allKnobs;

    std::unique_ptr<hg::ui::LogoButton> logoButton;
    hg::ui::Scope scope;
    std::unique_ptr<hg::ui::CreditsOverlay> credits;
    hg::ui::SavePresetOverlay saveOverlay;
    hg::ui::PresetBrowser browser;            // must stay the last child of root (test)

    // section rectangles (design coordinates) for painting
    juce::Rectangle<float> topBar, grainPanel, pitchPanel, cloudPanel, outPanel, modPanel, fxKnobArea;
    juce::Array<float> modDividers;
    struct Caption { juce::String text; juce::Rectangle<float> r; juce::Justification j; int tab = -1; };
    juce::Array<Caption> captions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeisenBoxEditor)
};
