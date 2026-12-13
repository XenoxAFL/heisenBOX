#pragma once
#include <juce_core/juce_core.h>
#include <array>
#include <cmath>
#include <vector>

namespace hg
{
/*  FX section (issue #7): five effects for "spectacular moments".

    Punch-in effects (active only while their amount is > 0):
      Drive   - tanh saturation with level compensation and a tone filter
      Crush   - bit reduction + sample-rate reduction (sample & hold)
      Chorus  - stereo modulated delay
    Throw effects (the amount is a send level, the tail rings out):
      Delay   - tempo-synced ping-pong delay with damped feedback
      Reverb  - 8-line feedback delay network

    Amounts are smoothed per sample (no clicks). Idle effects cost no CPU. */

struct FxSettings
{
    float delaySamples = 12000.0f, delayFeedback = 0.45f;
    float reverbSize = 0.6f, reverbTone = 0.5f;
    float crushBits = 6.0f, crushRate = 0.4f;
    float driveAmount = 0.5f, driveTone = 0.5f;
    float chorusRateHz = 0.6f, chorusDepth = 0.6f;
};

enum FxIndex { FxDelay = 0, FxReverb, FxCrush, FxDrive, FxChorus, NumFx };

class FxChain
{
public:
    void prepare (double newSampleRate)
    {
        sr = newSampleRate;
        const float scale = (float) (sr / 48000.0);
        for (auto& d : delayBuf) d.assign ((size_t) kDelaySize, 0.0f);
        for (auto& c : chorusBuf) c.assign ((size_t) kChorusSize, 0.0f);
        for (int i = 0; i < kLines; ++i)
            fdn[(size_t) i].assign ((size_t) kFdnSize, 0.0f);
        for (int i = 0; i < 2; ++i)
        {
            const int len = juce::jmax (8, (int) std::round (kDiffLens[i] * scale));
            diffuser[(size_t) i].buf.assign ((size_t) len, 0.0f);
        }
        ampCoef = 1.0f - std::exp (-1.0f / (0.003f * (float) sr));
        timeCoef = 1.0f - std::exp (-1.0f / (0.08f * (float) sr));
        reset();
    }

    void reset()
    {
        for (auto& d : delayBuf) std::fill (d.begin(), d.end(), 0.0f);
        for (auto& c : chorusBuf) std::fill (c.begin(), c.end(), 0.0f);
        for (auto& l : fdn) std::fill (l.begin(), l.end(), 0.0f);
        for (auto& df : diffuser) { std::fill (df.buf.begin(), df.buf.end(), 0.0f); df.idx = 0; }
        amount.fill (0.0f);
        delayPos = chorusPos = fdnPos = 0;
        delayLpL = delayLpR = 0.0f;
        fdnLp.fill (0.0f);
        driveLpL = driveLpR = 0.0f;
        crushHoldL = crushHoldR = 0.0f; crushPhase = 0.0f;
        chorusPhase = 0.0;
        smoothedDelay = -1.0f;
        smoothedLen.fill (-1.0f);
        fdnGain.fill (0.0f);
        gainCountdown = 0;
        delayAwake = reverbAwake = false;
        delayQuiet = reverbQuiet = 0;
    }

    /** Smoothed amount of an effect (0..1) - for tests/display. */
    float getAmount (int fx) const { return amount[(size_t) fx]; }
    bool isDelayAwake() const  { return delayAwake; }
    bool isReverbAwake() const { return reverbAwake; }

    /** Process one stereo sample in place. targets: amount per effect (0..1, already × mix). */
    inline void process (float& l, float& r, const std::array<float, NumFx>& targets, const FxSettings& s)
    {
        for (size_t i = 0; i < NumFx; ++i)
        {
            amount[i] += ampCoef * (targets[i] - amount[i]);
            if (amount[i] < 1.0e-6f && targets[i] == 0.0f) amount[i] = 0.0f;
        }

        // chorus line is always written, so a punch-in starts with fresh audio
        chorusBuf[0][(size_t) chorusPos] = l;
        chorusBuf[1][(size_t) chorusPos] = r;

        // ---- punch-ins: Drive -> Crush -> Chorus
        if (amount[FxDrive] > 0.0f)
        {
            const float g = 1.0f + s.driveAmount * s.driveAmount * 30.0f;
            const float k = 0.25f / std::tanh (0.25f * g);
            const float fc = 800.0f * std::pow (20.0f, s.driveTone);           // 800 Hz .. 16 kHz
            const float a = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);
            float dl = std::tanh (g * l) * k, dr = std::tanh (g * r) * k;
            driveLpL += a * (dl - driveLpL); driveLpR += a * (dr - driveLpR);
            const float w = amount[FxDrive];
            l += w * (driveLpL - l); r += w * (driveLpR - r);
        }

        if (amount[FxCrush] > 0.0f)
        {
            const float levels = std::exp2 (juce::jlimit (1.0f, 16.0f, s.crushBits) - 1.0f);
            const float holdLen = 1.0f + s.crushRate * s.crushRate * 31.0f;
            crushPhase += 1.0f;
            if (crushPhase >= holdLen)
            {
                crushPhase -= holdLen;
                crushHoldL = std::round (l * levels) / levels;
                crushHoldR = std::round (r * levels) / levels;
            }
            const float w = amount[FxCrush];
            l += w * (crushHoldL - l); r += w * (crushHoldR - r);
        }

        if (amount[FxChorus] > 0.0f)
        {
            chorusPhase += (double) s.chorusRateHz / sr;
            chorusPhase -= std::floor (chorusPhase);
            const float base = 0.012f * (float) sr, depth = s.chorusDepth * 0.006f * (float) sr;
            const float dL = base + depth * (float) std::sin (juce::MathConstants<double>::twoPi * chorusPhase);
            const float dR = base + depth * (float) std::sin (juce::MathConstants<double>::twoPi * (chorusPhase + 0.25));
            const float cl = 0.7071f * (l + readFrac (chorusBuf[0], kChorusSize, (float) chorusPos - dL));
            const float cr = 0.7071f * (r + readFrac (chorusBuf[1], kChorusSize, (float) chorusPos - dR));
            const float w = amount[FxChorus];
            l += w * (cl - l); r += w * (cr - r);
        }
        chorusPos = (chorusPos + 1) & (kChorusSize - 1);

        // ---- throws: Delay + Reverb (sends, tails ring out)
        const float mono = 0.5f * (l + r);
        float outL = l, outR = r;

        if (amount[FxDelay] > 0.0f || delayAwake)
        {
            if (amount[FxDelay] > 0.0f) { delayAwake = true; delayQuiet = 0; }
            if (smoothedDelay < 0.0f) smoothedDelay = s.delaySamples;
            smoothedDelay += timeCoef * (s.delaySamples - smoothedDelay);
            const float d = juce::jlimit (4.0f, (float) kDelaySize - 4.0f, smoothedDelay);
            const float yl = readFrac (delayBuf[0], kDelaySize, (float) delayPos - d);
            const float yr = readFrac (delayBuf[1], kDelaySize, (float) delayPos - d);
            delayLpL += 0.35f * (yl - delayLpL);
            delayLpR += 0.35f * (yr - delayLpR);
            // ping-pong: input into the left line, feedback crosses sides
            delayBuf[0][(size_t) delayPos] = mono * amount[FxDelay] + s.delayFeedback * delayLpR;
            delayBuf[1][(size_t) delayPos] = s.delayFeedback * delayLpL;
            delayPos = (delayPos + 1) & (kDelaySize - 1);
            outL += yl; outR += yr;
            sleepCheck (delayAwake, delayQuiet, amount[FxDelay], std::abs (yl) + std::abs (yr));
        }

        if (amount[FxReverb] > 0.0f || reverbAwake)
        {
            if (amount[FxReverb] > 0.0f) { reverbAwake = true; reverbQuiet = 0; }
            float rl, rr;
            processReverb (mono * amount[FxReverb], s, rl, rr);
            outL += rl; outR += rr;
            sleepCheck (reverbAwake, reverbQuiet, amount[FxReverb], std::abs (rl) + std::abs (rr));
        }

        l = outL; r = outR;
    }

private:
    static constexpr int kDelaySize = 1 << 18;    // ~2.7 s @ 96 kHz
    static constexpr int kChorusSize = 1 << 12;
    static constexpr int kLines = 8;
    static constexpr int kFdnSize = 1 << 14;
    static constexpr float kFdnLens[kLines] = { 1031.0f, 1327.0f, 1523.0f, 1801.0f, 2063.0f, 2339.0f, 2593.0f, 2909.0f };
    static constexpr float kDiffLens[2] = { 142.0f, 379.0f };

    struct Allpass { std::vector<float> buf; int idx = 0; };

    static inline float readFrac (const std::vector<float>& buf, int size, float pos)
    {
        const float fl = std::floor (pos);
        const int i0 = (int) fl;
        const float t = pos - fl;
        const float a = buf[(size_t) (i0 & (size - 1))], b = buf[(size_t) ((i0 + 1) & (size - 1))];
        return a + t * (b - a);
    }

    inline void sleepCheck (bool& awake, int& quiet, float send, float level)
    {
        if (send > 0.0f || level > 1.0e-6f) { quiet = 0; return; }
        if (++quiet > (int) (sr * 0.25)) awake = false;   // tail has died away -> stop processing
    }

    inline void processReverb (float in, const FxSettings& s, float& outL, float& outR)
    {
        // pre-diffusion
        for (auto& ap : diffuser)
        {
            const float d = ap.buf[(size_t) ap.idx];
            const float y = d - 0.6f * in;
            ap.buf[(size_t) ap.idx] = in + 0.6f * y;
            if (++ap.idx >= (int) ap.buf.size()) ap.idx = 0;
            in = y;
        }

        const float scale = (float) (sr / 48000.0) * (0.5f + 1.1f * s.reverbSize);
        const float rt60 = 0.6f + 7.0f * s.reverbSize * s.reverbSize;
        const float fc = 1500.0f * std::pow (9.0f, s.reverbTone);              // 1.5 .. 13.5 kHz
        const float lpA = 1.0f - std::exp (-juce::MathConstants<float>::twoPi * fc / (float) sr);

        std::array<float, kLines> y {};
        float sum = 0.0f;
        for (int i = 0; i < kLines; ++i)
        {
            auto& len = smoothedLen[(size_t) i];
            const float target = juce::jmin ((float) kFdnSize - 4.0f, kFdnLens[i] * scale);
            len = len < 0.0f ? target : len + 0.0005f * (target - len);
            if (gainCountdown <= 0)
                fdnGain[(size_t) i] = std::pow (10.0f, -3.0f * len / (rt60 * (float) sr));
            float v = readFrac (fdn[(size_t) i], kFdnSize, (float) fdnPos - len) * fdnGain[(size_t) i];
            fdnLp[(size_t) i] += lpA * (v - fdnLp[(size_t) i]);
            y[(size_t) i] = fdnLp[(size_t) i];
            sum += y[(size_t) i];
        }
        if (--gainCountdown < 0) gainCountdown = 32;
        const float hh = 2.0f / (float) kLines * sum;                         // Householder feedback matrix
        for (int i = 0; i < kLines; ++i)
            fdn[(size_t) i][(size_t) fdnPos] = (y[(size_t) i] - hh) + ((i & 1) ? -in : in);
        fdnPos = (fdnPos + 1) & (kFdnSize - 1);

        outL = 0.35f * (y[0] + y[2] + y[4] + y[6]);
        outR = 0.35f * (y[1] + y[3] + y[5] + y[7]);
    }

    double sr = 48000.0;
    float ampCoef = 0.01f, timeCoef = 0.001f;
    std::array<float, NumFx> amount {};

    std::array<std::vector<float>, 2> delayBuf, chorusBuf;
    int delayPos = 0, chorusPos = 0;
    float delayLpL = 0.0f, delayLpR = 0.0f, smoothedDelay = -1.0f;
    bool delayAwake = false, reverbAwake = false;
    int delayQuiet = 0, reverbQuiet = 0;

    std::array<std::vector<float>, kLines> fdn;
    std::array<float, kLines> fdnLp {}, smoothedLen {}, fdnGain {};
    int gainCountdown = 0;
    std::array<Allpass, 2> diffuser;
    int fdnPos = 0;

    float driveLpL = 0.0f, driveLpR = 0.0f;
    float crushHoldL = 0.0f, crushHoldR = 0.0f, crushPhase = 0.0f;
    double chorusPhase = 0.0;
};
} // namespace hg
