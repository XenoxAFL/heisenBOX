#pragma once
#include "PluginProcessor.h"
#include "UI.h"

class HeisenBoxEditor : public juce::AudioProcessorEditor,
                          private juce::AudioProcessorValueTreeState::Listener,
                          private juce::AsyncUpdater,
                          private juce::Timer
{
public:
    static constexpr int kW = 1320, kH = 1112;

    explicit HeisenBoxEditor (HeisenBoxProcessor&);
    ~HeisenBoxEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    class Root : public juce::Component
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

    hg::ui::PresetBrowser browser;
    std::unique_ptr<juce::AlertWindow> saveWindow;

    // section rectangles (design coordinates) for painting
    juce::Rectangle<float> topBar, grainPanel, pitchPanel, cloudPanel, outPanel, modPanel;
    juce::Array<float> modDividers;
    struct Caption { juce::String text; juce::Rectangle<float> r; juce::Justification j; };
    juce::Array<Caption> captions;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (HeisenBoxEditor)
};
