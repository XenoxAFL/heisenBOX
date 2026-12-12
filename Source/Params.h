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
