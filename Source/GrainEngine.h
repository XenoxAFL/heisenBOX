#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>

namespace hg
{
/*  Heizenbox-style granulizer with a modern grain cloud.

    Incoming audio is written continuously into a ring buffer. Grains are
    played back from an "anchor" position. Each grain is played `repeats`
    times; afterwards the anchor moves by `offset` (relative to the grain
    spacing). The anchor is kept inside a loop window behind the write head:
    if it runs ahead of "now" it jumps back by one window, if it falls
    behind it jumps forward – the classic back-and-forth movement.

      offset 100 %, repeats 1, pitch 0   -> (almost) clean pass-through
      offset 100 %, repeats 2            -> half-speed time stretch
      offset 100 %, pitch +12            -> granular pitch shift
      length 1, repeats 4, offset 400 %  -> sample & hold down-sampling

    Density > 1 starts several overlapping grain streams (a grain cloud);
    spray, width, shape and scale shape the cloud.                       */

struct GrainSettings
{
    double baseLength    = 2048.0;  // grain body length in output samples (or grid length in grid mode)
    bool   gridTrigger   = false;   // grains are started by host-tempo grid ticks
    int    repeats       = 1;
    double offsetRatio   = 1.0;     // anchor movement after `repeats` grains, × grain spacing
    double pitchSemis    = 0.0;
    int    direction     = 0;       // 0 fwd, 1 rev, 2 bounce, 3 random
    double xfade         = 0.3;     // 0..1 (× grain length)
    double window        = 96000.0; // loop window in samples
    bool   freeze        = false;   // stop recording into the buffer
    double shuffle       = 0.0;     // 0..1 probability to start a grain at a random position
    double randomize     = 0.0;     // 0..1 random length/pitch per grain
    double lenModDepth   = 0.0;     // 0..1  (±2 octaves of length)
    double pitchModDepth = 0.0;     // semitones
    int    density       = 1;       // overlapping grain streams
    double spray         = 0.0;     // random start jitter in samples
    double width         = 0.0;     // 0..1 random stereo position
    int    shape         = 0;       // 0 smooth, 1 perc, 2 reverse perc, 3 square
    int    scale         = 0;       // 0 off, 1 chromatic, 2 major, 3 minor, 4 pentatonic, 5 fifths, 6 octaves
};

class GrainEngine
{
public:
    static constexpr int kSizeLog2  = 20;
    static constexpr int kSize      = 1 << kSizeLog2;    // ~10.9 s @ 96 kHz
    static constexpr int kMask      = kSize - 1;
    static constexpr int kPeakShift = 8;                 // 256 samples per overview bin
    static constexpr int kNumBins   = kSize >> kPeakShift;
    static constexpr int kVoices    = 48;
    static constexpr int kKillLen   = 96;

    GrainEngine() : bufL ((size_t) kSize, 0.0f), bufR ((size_t) kSize, 0.0f)
    {
        for (auto& p : peaks) p.store (0.0f, std::memory_order_relaxed);
        for (auto& p : dispVoicePos) p.store (-1.0, std::memory_order_relaxed);
        for (auto& p : dispVoiceLevel) p.store (0.0f, std::memory_order_relaxed);
        for (auto& p : dispVoicePan) p.store (0.0f, std::memory_order_relaxed);
    }

    void prepare (double newSampleRate) { sampleRate = newSampleRate; reset(); }

    void reset()
    {
        std::fill (bufL.begin(), bufL.end(), 0.0f);
        std::fill (bufR.begin(), bufR.end(), 0.0f);
        for (auto& p : peaks) p.store (0.0f, std::memory_order_relaxed);
        for (auto& v : voices) v = Voice {};
        writeCount = kSize; // start "full" so that the window is valid immediately
        anchor = 0.0; anchorValid = false;
        repeatCount = 0; countdown = 0; subLeft = 0; bounceFlip = false; peakAcc = 0.0f;
    }

    /** Restart the pattern from "now" (used by transient detection, MIDI, sequencer). */
    void retrigger()
    {
        anchorValid = false;
        repeatCount = 0;
        countdown = 0;
        bounceFlip = false;
        pendingRetrigger = true;
    }

    /** Move the anchor to a position relative to the write head (0 = oldest in window, 1 = now). */
    void setAnchorNormalised (double pos01, double windowSamples)
    {
        anchor = (double) writeCount - (1.0 - juce::jlimit (0.0, 1.0, pos01)) * windowSamples;
        anchorValid = true;
    }

    inline void process (float inL, float inR, float& outL, float& outR,
                         const GrainSettings& s, float lenModVal, float pitchModVal, bool gridTick)
    {
        if (! s.freeze)
        {
            const int w = (int) (writeCount & kMask);
            bufL[(size_t) w] = inL;
            bufR[(size_t) w] = inR;
            peakAcc = juce::jmax (peakAcc, std::abs (0.5f * (inL + inR)));
            ++writeCount;
            if ((writeCount & ((1 << kPeakShift) - 1)) == 0)
            {
                peaks[(size_t) (((writeCount - 1) >> kPeakShift) & (kNumBins - 1))].store (peakAcc, std::memory_order_relaxed);
                peakAcc = 0.0f;
            }
        }

        const int density = juce::jlimit (1, 16, s.density);
        bool trigger = false;
        if (pendingRetrigger)
        {
            pendingRetrigger = false;
            for (auto& v : voices)                         // quick release of the running grains
                if (v.active && v.kill == 0) v.kill = kKillLen;
            trigger = true;
            subLeft = s.gridTrigger ? density - 1 : 0;
        }
        else if (s.gridTrigger)
        {
            if (gridTick) { trigger = true; subLeft = density - 1; }
            else if (subLeft > 0 && --countdown <= 0) { trigger = true; --subLeft; }
        }
        else if (--countdown <= 0)
        {
            trigger = true;
        }

        if (trigger)
            spawn (s, density, lenModVal, pitchModVal);

        float l = 0.0f, r = 0.0f;
        for (auto& v : voices)
        {
            if (! v.active) continue;

            float g = envelope (v) * v.gain;
            if (v.kill > 0)
            {
                g *= (float) v.kill / (float) kKillLen;
                if (--v.kill == 0) v.active = false;
            }
            float sl, sr;
            readInterpolated (v.pos, sl, sr);
            // stereo position: keep the image of the source and pan the grain
            l += (sl * v.gll + sr * v.glr) * g;
            r += (sr * v.grr + sl * v.grl) * g;

            v.pos += v.rate;
            if (++v.age >= v.dur) v.active = false;
        }

        outL = l; outR = r;
    }

    //== info for the buffer display (lock-free, approximate) =================
    void publishDisplayState (double windowSamples)
    {
        dispWrite.store (writeCount, std::memory_order_relaxed);
        dispWindow.store (windowSamples, std::memory_order_relaxed);
        dispAnchor.store (anchorValid ? anchor : (double) writeCount, std::memory_order_relaxed);
        for (int i = 0; i < kVoices; ++i)
        {
            const auto& v = voices[i];
            dispVoicePos[i].store (v.active ? v.pos : -1.0, std::memory_order_relaxed);
            dispVoiceLevel[i].store (v.active ? envelope (v) : 0.0f, std::memory_order_relaxed);
            dispVoicePan[i].store (v.pan, std::memory_order_relaxed);
        }
    }

    juce::int64 getDisplayWrite() const     { return dispWrite.load (std::memory_order_relaxed); }
    double getDisplayWindow() const         { return dispWindow.load (std::memory_order_relaxed); }
    double getDisplayAnchor() const         { return dispAnchor.load (std::memory_order_relaxed); }
    double getDisplayVoicePos (int i) const { return dispVoicePos[i].load (std::memory_order_relaxed); }
    float  getDisplayVoiceLevel (int i) const { return dispVoiceLevel[i].load (std::memory_order_relaxed); }
    float  getDisplayVoicePan (int i) const { return dispVoicePan[i].load (std::memory_order_relaxed); }
    float  getPeak (juce::int64 bin) const  { return peaks[(size_t) (bin & (kNumBins - 1))].load (std::memory_order_relaxed); }

    static double quantise (double semis, int scale)
    {
        static const std::vector<int> scales[] = {
            {}, { 0,1,2,3,4,5,6,7,8,9,10,11 }, { 0,2,4,5,7,9,11 }, { 0,2,3,5,7,8,10 },
            { 0,2,4,7,9 }, { 0,7 }, { 0 } };
        if (scale <= 0 || scale > 6) return semis;
        const auto& deg = scales[scale];
        const double oct = std::floor (semis / 12.0);
        const double within = semis - oct * 12.0;
        double best = 0.0, bestDist = 1e9;
        for (int d : deg)
            for (int o = 0; o <= 1; ++o)
            {
                const double cand = d + 12.0 * o;
                if (std::abs (cand - within) < bestDist) { bestDist = std::abs (cand - within); best = cand; }
            }
        return oct * 12.0 + best;
    }

private:
    struct Voice
    {
        bool   active = false;
        double pos = 0.0, rate = 1.0;
        int    age = 0, dur = 0, fadeIn = 0, fadeOut = 0, shape = 0;
        int    kill = 0;
        float  gain = 1.0f, pan = 0.0f;
        float  gll = 1.0f, glr = 0.0f, grr = 1.0f, grl = 0.0f;
    };

    static inline float envelope (const Voice& v)
    {
        const int a = v.age, d = v.dur;
        switch (v.shape)
        {
            case 4: return 1.0f;
            case 1: // percussive: short attack, quadratic decay
            {
                if (a < v.fadeIn) return (float) a / (float) v.fadeIn;
                const float t = (float) (a - v.fadeIn) / (float) juce::jmax (1, d - v.fadeIn);
                return (1.0f - t) * (1.0f - t);
            }
            case 2: // reverse percussive
            {
                const int rem = d - a;
                if (rem < v.fadeOut) return (float) rem / (float) v.fadeOut;
                const float t = (float) (a) / (float) juce::jmax (1, d - v.fadeOut);
                return t * t;
            }
            default: // smooth (raised cosine fades) and square (short linear fades)
            {
                if (a < v.fadeIn)
                    return v.shape == 3 ? (float) a / (float) v.fadeIn
                                        : 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) a / (float) v.fadeIn);
                if (a >= d - v.fadeOut)
                    return v.shape == 3 ? (float) (d - a) / (float) v.fadeOut
                                        : 0.5f - 0.5f * std::cos (juce::MathConstants<float>::pi * (float) (d - a) / (float) v.fadeOut);
                return 1.0f;
            }
        }
    }

    inline float rnd01()  { return random.nextFloat(); }
    inline float rndBip() { return random.nextFloat() * 2.0f - 1.0f; }

    inline void readInterpolated (double pos, float& outL, float& outR) const
    {
        const double fl = std::floor (pos);
        const auto   i  = (juce::int64) fl;
        const float  t  = (float) (pos - fl);

        auto hermite = [t] (float xm1, float x0, float x1, float x2)
        {
            const float c1 = 0.5f * (x1 - xm1);
            const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
            const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
            return ((c3 * t + c2) * t + c1) * t + x0;
        };

        const auto a = (size_t) ((i - 1) & kMask), b = (size_t) (i & kMask),
                   c = (size_t) ((i + 1) & kMask), d = (size_t) ((i + 2) & kMask);
        outL = hermite (bufL[a], bufL[b], bufL[c], bufL[d]);
        outR = hermite (bufR[a], bufR[b], bufR[c], bufR[d]);
    }

    void spawn (const GrainSettings& s, int density, float lenModVal, float pitchModVal)
    {
        // ---- grain length (output samples)
        double body = s.baseLength * std::exp2 (2.0 * s.lenModDepth * (double) lenModVal);
        if (s.randomize > 0.0) body *= 1.0 + 0.5 * s.randomize * (double) rndBip();
        if (s.gridTrigger)     body = juce::jmin (body, s.baseLength);
        body = juce::jlimit (1.0, (double) kSize / 8.0, body);

        const int B = juce::jmax (1, (int) std::lround (body));
        int F = juce::jmax (juce::jmin (32, B / 4), (int) (s.xfade * (double) B));
        F = juce::jmin (F, B);
        const int dur = B + F;

        // grain spacing: one stream = B, cloud = B / density
        const double baseInterval = s.gridTrigger ? s.baseLength : (double) B;
        const int interval = juce::jmax (1, (int) std::lround (baseInterval / (double) density));

        // ---- pitch
        double semis = s.pitchSemis + s.pitchModDepth * (double) pitchModVal;
        if (s.randomize > 0.0) semis += 7.0 * s.randomize * (double) rndBip();
        semis = quantise (semis, s.scale);
        const double rate = std::exp2 (juce::jlimit (-48.0, 48.0, semis) / 12.0);

        // ---- direction
        bool reverse = false;
        switch (s.direction)
        {
            case 1: reverse = true; break;
            case 2: reverse = bounceFlip; break;
            case 3: reverse = rnd01() < 0.5f; break;
            default: break;
        }

        // ---- valid anchor range
        const double now  = (double) writeCount;
        const double span = (double) dur * rate;
        double hi;
        if (s.freeze || reverse) hi = now - span - 4.0;
        else                      hi = (rate <= 1.0) ? now - 4.0 : now - (double) dur * (rate - 1.0) - 4.0;

        const double maxWin = (double) kSize - (double) dur - span - 64.0;
        const double win = juce::jlimit (juce::jmin (span + 8.0, maxWin), juce::jmax (8.0, maxWin), s.window);
        const double lo  = hi - win;

        // the anchor itself wraps against the unpitched range, so that random or
        // modulated pitch does not throw the play position around
        const double hiRef = now - 4.0;   // the loop window always ends at the write head (frozen or not)
        const double loRef = hiRef - win;
        if (! anchorValid) { anchor = hiRef; anchorValid = true; }
        if (anchor > hiRef) anchor -= win * std::ceil ((anchor - hiRef) / win);
        if (anchor < loRef) anchor += win * std::ceil ((loRef - anchor) / win);

        double start = juce::jlimit (lo, hi, anchor);   // this grain must stay inside its valid range
        if (s.spray > 0.0)
            start = juce::jmax (lo, start - (double) rnd01() * s.spray);
        if (s.shuffle > 0.0 && (double) rnd01() < s.shuffle)
            start = lo + (double) rnd01() * (hi - lo);

        // ---- pick a voice (free one, otherwise steal the oldest)
        Voice* v = nullptr;
        for (auto& cand : voices) if (! cand.active) { v = &cand; break; }
        if (v == nullptr)
        {
            v = &voices[0];
            for (auto& cand : voices) if (cand.age > v->age) v = &cand;
        }

        // ---- envelope + level normalisation
        int shp = s.shape, fin = F, fout = F;
        double area = (double) B;                        // smooth: flat part + two half-area fades
        switch (shp)
        {
            case 1:  fin = juce::jmax (1, juce::jmin (32, dur / 8)); fout = 1; area = fin * 0.5 + (dur - fin) / 3.0; break;
            case 2:  fout = juce::jmax (1, juce::jmin (32, dur / 8)); fin = 1; area = fout * 0.5 + (dur - fout) / 3.0; break;
            case 3:  fin = fout = juce::jmax (1, juce::jmin (16, dur / 4)); area = (double) (dur - fin); break;
            default: break;
        }
        if (dur < 8 || (shp == 0 && F == 0)) { shp = 4; fin = fout = 1; area = (double) dur; } // hard grains (down-sampling)

        // coherent sum (pass-through) -> interval/area, incoherent cloud -> sqrt of it
        const double chaos = juce::jlimit (0.0, 1.0, juce::jmax (s.spray > 0.0 ? 1.0 : 0.0, s.shuffle, s.randomize));
        const double overlap = juce::jmax (1.0, area / (double) interval);
        const float gain = (float) std::pow (overlap, -(1.0 - 0.5 * chaos));

        const float pan = s.width > 0.0 ? (float) s.width * rndBip() : 0.0f;

        v->active  = true;
        v->kill    = 0;
        v->age     = 0;
        v->dur     = dur;
        v->fadeIn  = fin;
        v->fadeOut = fout;
        v->shape   = shp;
        v->rate    = reverse ? -rate : rate;
        v->pos     = reverse ? start + span : start;
        v->gain    = gain;
        v->pan     = pan;
        // balance-style panning that keeps a stereo source intact at pan 0
        v->gll = pan <= 0.0f ? 1.0f : 1.0f - pan;
        v->grr = pan >= 0.0f ? 1.0f : 1.0f + pan;
        v->glr = pan < 0.0f ? -pan : 0.0f;
        v->grl = pan > 0.0f ?  pan : 0.0f;

        // ---- schedule next grain / move the anchor
        countdown = interval;

        if (s.direction == 2) bounceFlip = ! bounceFlip;
        if (++repeatCount >= juce::jmax (1, s.repeats))
        {
            repeatCount = 0;
            anchor += s.offsetRatio * (double) interval;
        }
    }

    double sampleRate = 44100.0;
    std::vector<float> bufL, bufR;
    juce::int64 writeCount = kSize;
    double anchor = 0.0;
    bool anchorValid = false, pendingRetrigger = false;
    int repeatCount = 0, countdown = 0, subLeft = 0;
    bool bounceFlip = false;
    float peakAcc = 0.0f;
    Voice voices[kVoices];
    juce::Random random { 0x5eed };

    std::array<std::atomic<float>, kNumBins> peaks;
    std::atomic<juce::int64> dispWrite { 0 };
    std::atomic<double> dispWindow { 0 }, dispAnchor { 0 };
    std::array<std::atomic<double>, kVoices> dispVoicePos;
    std::array<std::atomic<float>, kVoices>  dispVoiceLevel, dispVoicePan;
};
} // namespace hg
