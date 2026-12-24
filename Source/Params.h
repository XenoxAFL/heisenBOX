#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <array>
#include <cmath>

// Parameter IDs and value mappings shared by DSP, UI and presets.
namespace hg::pid
{
    inline constexpr const char* sync        = "sync";
    inline constexpr const char* length      = "length";
    inline constexpr const char* repeats     = "repeats";
    inline constexpr const char* offset      = "offset";
    inline constexpr const char* pitch       = "pitch";
    inline constexpr const char* direction   = "direction";
    inline constexpr const char* xfade       = "xfade";
    inline constexpr const char* window      = "window";
    inline constexpr const char* freeze      = "freeze";
    inline constexpr const char* shuffle     = "shuffle";
    inline constexpr const char* randomize   = "randomize";
    inline constexpr const char* lenModDepth = "lenModDepth";
    inline constexpr const char* lenModRate  = "lenModRate";
    inline constexpr const char* pitchModDepth = "pitchModDepth";
    inline constexpr const char* pitchModRate  = "pitchModRate";
    inline constexpr const char* gateDepth   = "gateDepth";
    inline constexpr const char* gateRate    = "gateRate";
    inline constexpr const char* filterType  = "filterType";
    inline constexpr const char* cutoff      = "cutoff";
    inline constexpr const char* resonance   = "resonance";
    inline constexpr const char* lfoDepth    = "lfoDepth";
    inline constexpr const char* lfoRate     = "lfoRate";
    inline constexpr const char* mix         = "mix";
    inline constexpr const char* output      = "output";
    inline constexpr const char* density     = "density";
    inline constexpr const char* spray       = "spray";
    inline constexpr const char* width       = "width";
    inline constexpr const char* shape       = "shape";
    inline constexpr const char* scale       = "scale";
    inline constexpr const char* feedback    = "feedback";
    inline constexpr const char* diffusion   = "diffusion";
    inline constexpr const char* transient   = "transient";
    inline constexpr const char* morph       = "morph";

    // modulation matrix sources
    inline constexpr const char* lfo1Rate    = "lfo1Rate";
    inline constexpr const char* lfo1Shape   = "lfo1Shape";
    inline constexpr const char* lfo2Rate    = "lfo2Rate";
    inline constexpr const char* lfo2Shape   = "lfo2Shape";
    inline constexpr const char* rndRate     = "rndRate";

    // sequencer + MIDI
    inline constexpr const char* seqOn       = "seqOn";
    inline constexpr const char* seqRate     = "seqRate";
    inline constexpr const char* seqSteps    = "seqSteps";
    inline constexpr const char* midiMode    = "midiMode";
    inline constexpr const char* freezeQuant = "freezeQuant";

    // FX section (issue #7)
    inline constexpr const char* fxDlyTime   = "fxDlyTime";
    inline constexpr const char* fxDlyFb     = "fxDlyFb";
    inline constexpr const char* fxDlyMix    = "fxDlyMix";
    inline constexpr const char* fxRevSize   = "fxRevSize";
    inline constexpr const char* fxRevTone   = "fxRevTone";
    inline constexpr const char* fxRevMix    = "fxRevMix";
    inline constexpr const char* fxCrBits    = "fxCrBits";
    inline constexpr const char* fxCrRate    = "fxCrRate";
    inline constexpr const char* fxCrMix     = "fxCrMix";
    inline constexpr const char* fxDrAmt     = "fxDrAmt";
    inline constexpr const char* fxDrTone    = "fxDrTone";
    inline constexpr const char* fxDrMix     = "fxDrMix";
    inline constexpr const char* fxChRate    = "fxChRate";
    inline constexpr const char* fxChDepth   = "fxChDepth";
    inline constexpr const char* fxChMix     = "fxChMix";

    inline constexpr int numModSlots = 8;
    inline juce::String modSrc (int i) { return "mod" + juce::String (i + 1) + "Src"; }
    inline juce::String modDst (int i) { return "mod" + juce::String (i + 1) + "Dst"; }
    inline juce::String modAmt (int i) { return "mod" + juce::String (i + 1) + "Amt"; }
}

namespace hg::map
{
    struct Division { const char* name; double beats; };

    // Grain length divisions (tempo sync), shortest -> longest
    inline const std::array<Division, 15> lengthDivs {{
        { "1/128", 0.03125 }, { "1/64", 0.0625 }, { "1/32T", 1.0 / 12.0 }, { "1/32", 0.125 },
        { "1/16T", 1.0 / 6.0 }, { "1/16", 0.25 }, { "1/16D", 0.375 }, { "1/8T", 1.0 / 3.0 },
        { "1/8", 0.5 }, { "1/8D", 0.75 }, { "1/4T", 2.0 / 3.0 }, { "1/4", 1.0 },
        { "1/4D", 1.5 }, { "1/2", 2.0 }, { "1 Bar", 4.0 } }};

    // Modulator periods (tempo sync), slowest -> fastest
    inline const std::array<Division, 14> rateDivs {{
        { "8 Bars", 32.0 }, { "4 Bars", 16.0 }, { "2 Bars", 8.0 }, { "1 Bar", 4.0 },
        { "1/2", 2.0 }, { "1/4D", 1.5 }, { "1/4", 1.0 }, { "1/4T", 2.0 / 3.0 },
        { "1/8D", 0.75 }, { "1/8", 0.5 }, { "1/8T", 1.0 / 3.0 }, { "1/16", 0.25 },
        { "1/16T", 1.0 / 6.0 }, { "1/32", 0.125 } }};

    // Length knob (0..1) -> samples, free mode: 1 .. 10000 samples, exponential
    inline double lengthSamples (float norm)          { return std::round (std::pow (10000.0, (double) norm)); }
    inline float  lengthNormFromSamples (double smp)  { return (float) (std::log (juce::jmax (1.0, smp)) / std::log (10000.0)); }

    template <size_t N>
    inline int divIndex (float norm)                  { return juce::jlimit (0, (int) N - 1, (int) std::lround (norm * (float) (N - 1))); }
    template <size_t N>
    inline float divNorm (int index)                  { return (float) index / (float) (N - 1); }

    inline int lengthDivIndex (float norm)            { return divIndex<15> (norm); }

    // Buffer (loop window) in tempo-sync mode
    inline const std::array<Division, 5> windowDivs {{
        { "1/4", 1.0 }, { "1/2", 2.0 }, { "1 Bar", 4.0 }, { "2 Bars", 8.0 }, { "4 Bars", 16.0 } }};
    inline int windowDivIndex (float norm)            { return divIndex<5> (norm); }
    inline int rateDivIndex (float norm)              { return divIndex<14> (norm); }

    // Rate knob (0..1) -> Hz, free mode: 0.05 .. 20 Hz, exponential
    inline double rateHz (float norm)                 { return 0.05 * std::pow (400.0, (double) norm); }
    inline float  rateNormFromHz (double hz)          { return (float) (std::log (hz / 0.05) / std::log (400.0)); }

    inline int findLengthDiv (const char* name)
    {
        for (size_t i = 0; i < lengthDivs.size(); ++i)
            if (juce::String (lengthDivs[i].name) == name) return (int) i;
        jassertfalse; return 8;
    }
    inline int findRateDiv (const char* name)
    {
        for (size_t i = 0; i < rateDivs.size(); ++i)
            if (juce::String (rateDivs[i].name) == name) return (int) i;
        jassertfalse; return 6;
    }
}

namespace hg::mod
{
    inline const juce::StringArray sourceNames { "None", "LFO 1", "LFO 2", "Env", "Random" };
    inline const juce::StringArray lfoShapes   { "Sine", "Tri", "Saw", "Square", "S&H" };

    struct Target { const char* id; const char* name; };
    inline const std::array<Target, 18> targets {{
        { pid::length, "Length" },   { pid::offset, "Offset" },     { pid::pitch, "Pitch" },
        { pid::xfade, "X-Fade" },    { pid::window, "Buffer" },     { pid::density, "Density" },
        { pid::spray, "Spray" },     { pid::width, "Width" },       { pid::shuffle, "Shuffle" },
        { pid::randomize, "Random" },{ pid::feedback, "Feedback" }, { pid::diffusion, "Diffusion" },
        { pid::cutoff, "Cutoff" },   { pid::resonance, "Reso" },    { pid::gateDepth, "Gate" },
        { pid::mix, "Mix" },         { pid::morph, "Morph" },       { pid::repeats, "Repeats" } }};

    inline int targetIndex (const juce::String& id)
    {
        for (size_t i = 0; i < targets.size(); ++i) if (id == targets[i].id) return (int) i;
        return -1;
    }
    inline juce::StringArray targetNames()
    {
        juce::StringArray a;
        for (auto& t : targets) a.add (t.name);
        return a;
    }

    inline const std::array<map::Division, 4> seqRates {{ { "1/32", 0.125 }, { "1/16", 0.25 }, { "1/8", 0.5 }, { "1/4", 1.0 } }};
}

namespace hg::plock
{
    // parameters that can be locked per sequencer step (issue #2)
    inline const std::array<const char*, 9> ids {{ pid::density, pid::spray, pid::width, pid::pitch, pid::cutoff,
                                                   pid::resonance, pid::feedback, pid::diffusion, pid::mix }};
    enum Slot { Density = 0, Spray, Width, Pitch, Cutoff, Resonance, Feedback, Diffusion, Mix, NumSlots };
    inline int slotOf (const juce::String& id)
    {
        for (size_t i = 0; i < ids.size(); ++i) if (id == ids[i]) return (int) i;
        return -1;
    }
}

namespace hg::fx
{
    inline const juce::StringArray names { "Delay", "Reverb", "Crush", "Drive", "Chorus" };
    // per effect: knob 1, knob 2, mix  (row order = FxIndex in FxChain.h)
    inline const std::array<std::array<const char*, 3>, 5> paramIds {{
        {{ pid::fxDlyTime, pid::fxDlyFb,   pid::fxDlyMix }},
        {{ pid::fxRevSize, pid::fxRevTone, pid::fxRevMix }},
        {{ pid::fxCrBits,  pid::fxCrRate,  pid::fxCrMix  }},
        {{ pid::fxDrAmt,   pid::fxDrTone,  pid::fxDrMix  }},
        {{ pid::fxChRate,  pid::fxChDepth, pid::fxChMix  }} }};
    inline const std::array<std::array<const char*, 3>, 5> knobLabels {{
        {{ "Time", "Feedback", "Mix" }}, {{ "Size", "Tone", "Mix" }}, {{ "Bits", "Rate", "Mix" }},
        {{ "Amount", "Tone", "Mix" }},  {{ "Rate", "Depth", "Mix" }} }};
    inline const std::array<map::Division, 9> delayDivs {{
        { "1/32", 0.125 }, { "1/16", 0.25 }, { "1/16D", 0.375 }, { "1/8T", 1.0 / 3.0 }, { "1/8", 0.5 },
        { "1/8D", 0.75 }, { "1/4", 1.0 }, { "1/4D", 1.5 }, { "1/2", 2.0 } }};
}
