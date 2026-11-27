#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <vector>

namespace clubverb
{
// Power-of-two circular buffer with linear-interpolated reads.
struct DelayLine
{
    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1;
        pos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    inline void push (float x) { pos = (pos + 1) & mask; buf[(size_t) pos] = x; }
    // d = delay in samples (0 = most recently pushed sample)
    inline float read (float d) const
    {
        const int di = (int) d;
        const float fr = d - (float) di;
        const float a = buf[(size_t) ((pos - di) & mask)];
        const float b = buf[(size_t) ((pos - di - 1) & mask)];
        return a + (b - a) * fr;
    }
    std::vector<float> buf;
    int mask = 0, pos = 0;
};

// RBJ biquad, stereo state, no allocation when coefficients change.
struct Biquad
{
    enum class Type { LowPass, HighPass, Peak, LowShelf, HighShelf };

    void set (Type t, double fs, double f, double q, double gainDb)
    {
        f = std::clamp (f, 10.0, fs * 0.45);
        const double w = 2.0 * juce::MathConstants<double>::pi * f / fs;
        const double sn = std::sin (w), cs = std::cos (w);
        const double alpha = sn / (2.0 * q);
        const double A = std::pow (10.0, gainDb / 40.0);
        const double beta = 2.0 * std::sqrt (A) * alpha;
        double B0, B1, B2, A0, A1, A2;
        switch (t)
        {
            case Type::LowPass:
                B0 = (1 - cs) / 2; B1 = 1 - cs; B2 = B0; A0 = 1 + alpha; A1 = -2 * cs; A2 = 1 - alpha; break;
            case Type::HighPass:
                B0 = (1 + cs) / 2; B1 = -(1 + cs); B2 = B0; A0 = 1 + alpha; A1 = -2 * cs; A2 = 1 - alpha; break;
            case Type::Peak:
                B0 = 1 + alpha * A; B1 = -2 * cs; B2 = 1 - alpha * A;
                A0 = 1 + alpha / A; A1 = -2 * cs; A2 = 1 - alpha / A; break;
            case Type::LowShelf:
                B0 = A * ((A + 1) - (A - 1) * cs + beta);
                B1 = 2 * A * ((A - 1) - (A + 1) * cs);
                B2 = A * ((A + 1) - (A - 1) * cs - beta);
                A0 = (A + 1) + (A - 1) * cs + beta;
                A1 = -2 * ((A - 1) + (A + 1) * cs);
                A2 = (A + 1) + (A - 1) * cs - beta; break;
            case Type::HighShelf:
            default:
                B0 = A * ((A + 1) + (A - 1) * cs + beta);
                B1 = -2 * A * ((A - 1) + (A + 1) * cs);
                B2 = A * ((A + 1) + (A - 1) * cs - beta);
                A0 = (A + 1) - (A - 1) * cs + beta;
                A1 = 2 * ((A - 1) - (A + 1) * cs);
                A2 = (A + 1) - (A - 1) * cs - beta; break;
        }
        b0 = (float) (B0 / A0); b1 = (float) (B1 / A0); b2 = (float) (B2 / A0);
        a1 = (float) (A1 / A0); a2 = (float) (A2 / A0);
    }
    void reset() { z1[0] = z1[1] = z2[0] = z2[1] = 0; }
    inline float process (int ch, float x)
    {
        const float y = b0 * x + z1[ch];
        z1[ch] = b1 * x - a1 * y + z2[ch];
        z2[ch] = b2 * x - a2 * y;
        return y;
    }
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
    float z1[2] = { 0, 0 }, z2[2] = { 0, 0 };
};

// Schroeder allpass used for diffusion.
struct Allpass
{
    void prepare (int maxSamples) { d.prepare (maxSamples); }
    void clear() { d.clear(); }
    inline float process (float x, float delaySamples, float g)
    {
        const float dl = d.read (std::max (1.0f, delaySamples - 1.0f));
        const float w = x + g * dl;
        d.push (w);
        return dl - g * w;
    }
    DelayLine d;
};

// One "spring": a feedback delay containing a long chain of allpass filters.
// The allpass chain delays low frequencies more than high ones, which is what makes
// the characteristic chirpy "drip" of a spring tank when it repeats around the loop.
struct Spring
{
    static constexpr int numStages = 36;

    void prepare (int maxSamples) { dl.prepare (maxSamples); reset(); }
    void reset()
    {
        dl.clear();
        std::fill (std::begin (s), std::end (s), 0.0f);
        fb = hpState = lpState = 0.0f;
    }
    inline float run (float in, float loopSamples, float g, float dampCoef, float hpCoef)
    {
        dl.push (in + fb);
        float y = dl.read (std::max (1.0f, loopSamples - 1.0f));
        for (int i = 0; i < numStages; ++i)
        {
            const float o = coef * y + s[i];
            s[i] = y - coef * o;
            y = o;
        }
        hpState += hpCoef * (y - hpState);   // roll off the lows
        y -= hpState;
        lpState += dampCoef * (y - lpState); // roll off the highs
        fb = lpState * g;
        return lpState;
    }
    DelayLine dl;
    float s[numStages] {};
    float coef = 0.68f, fb = 0, hpState = 0, lpState = 0;
};

// Three reverb engines sharing one signal path:
//   Room   - tight early reflections + short damped 8-line feedback network (live club)
//   Plate  - same network with shorter lines, input diffusion and more modulation: dense and bright
//   Spring - two dispersive feedback loops (one per side): the "boing/drip" of a spring tank
// Early reflections and pre-delay are available in every mode.
class ClubReverb
{
public:
    static constexpr int N = 8;
    static constexpr int numTaps = 8;
    enum Type { Room = 0, Plate = 1, Spring_ = 2 };

    struct Params { int type = 0; float size = 0.55f, decay = 0.9f, preDelayMs = 12.0f, dampHz = 4500.0f, earlyLevel = 0.6f; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int maxSamples = (int) (0.2 * fs);
        for (auto& l : lines) l.prepare (maxSamples);
        erL.prepare (maxSamples); erR.prepare (maxSamples);
        preL.prepare (maxSamples); preR.prepare (maxSamples);
        apL1.prepare (maxSamples); apL2.prepare (maxSamples); apR1.prepare (maxSamples); apR2.prepare (maxSamples);
        springL.prepare (maxSamples); springR.prepare (maxSamples);
        sizeSm.reset (fs, 0.08); preSm.reset (fs, 0.08);
        sizeSm.setCurrentAndTargetValue (params.size);
        preSm.setCurrentAndTargetValue (params.preDelayMs);
        const double twoPi = juce::MathConstants<double>::twoPi;
        for (int i = 0; i < N; ++i)
        {
            phase[i] = (float) i * 0.7f;
            phaseInc[i] = (float) (twoPi * (0.11 + 0.037 * i) / fs);
        }
        hpCoef = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 140.0f / (float) fs);
        fadeStep = 1.0f / (0.02f * (float) fs);
        modeGain = 1.0f;
        firstSet = true;
        mode = params.type;
        reset();
        updateGains();
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        erL.clear(); erR.clear(); preL.clear(); preR.clear();
        apL1.clear(); apL2.clear(); apR1.clear(); apR2.clear();
        springL.reset(); springR.reset();
        lp.fill (0.0f);
    }

    void setParams (const Params& p)
    {
        params = p;
        if (firstSet)
        {
            mode = p.type; firstSet = false;
            sizeSm.setCurrentAndTargetValue (p.size);
            preSm.setCurrentAndTargetValue (p.preDelayMs);
        }
        sizeSm.setTargetValue (p.size);
        preSm.setTargetValue (p.preDelayMs);
        dampCoef = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * p.dampHz / (float) fs);
        updateGains();
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
        // switching type: fade out, clear, fade in
        if (params.type != mode)
        {
            modeGain -= fadeStep;
            if (modeGain <= 0.0f)
            {
                modeGain = 0.0f;
                mode = params.type;
                reset();
                updateGains();
            }
        }
        else if (modeGain < 1.0f)
            modeGain = std::min (1.0f, modeGain + fadeStep);

        const float size = sizeSm.getNextValue();
        const float pdSamples = std::max (0.0f, preSm.getNextValue() * 0.001f * (float) fs);
        const float msToSamp = 0.001f * (float) fs;

        // early reflections
        erL.push (inL); erR.push (inR);
        const float erScale = 0.5f + 0.5f * size;
        float eL = 0, eR = 0;
        for (int k = 0; k < numTaps; ++k)
        {
            const float g = 0.9f * std::pow (0.8f, (float) k) * ((k & 1) ? -1.0f : 1.0f);
            eL += g * erL.read (tapMsL[k] * erScale * msToSamp);
            eR += g * erR.read (tapMsR[k] * erScale * msToSamp);
        }

        // pre-delay into the tail
        preL.push (inL); preR.push (inR);
        float xl = preL.read (pdSamples), xr = preR.read (pdSamples);

        float tailL = 0, tailR = 0;

        if (mode == Spring_)
        {
            const float sl = xl * 0.6f + xr * 0.4f, sr = xl * 0.4f + xr * 0.6f;
            const float loopL = springBaseMsL * (0.4f + 0.6f * size) * msToSamp;
            const float loopR = springBaseMsR * (0.4f + 0.6f * size) * msToSamp;
            tailL = springL.run (sl * 0.5f, loopL, springG[0], dampCoef, hpCoef);
            tailR = springR.run (sr * 0.5f, loopR, springG[1], dampCoef, hpCoef);
        }
        else
        {
            const float* base = (mode == Plate) ? basePlate : baseRoom;
            if (mode == Plate)
            {
                xl = apL2.process (apL1.process (xl, 4.3f * msToSamp, 0.65f), 6.7f * msToSamp, 0.65f);
                xr = apR2.process (apR1.process (xr, 5.1f * msToSamp, 0.65f), 7.9f * msToSamp, 0.65f);
            }
            const float depth = (mode == Plate ? 0.0009f : 0.0004f) * (float) fs;

            float d[N], v[N];
            for (int i = 0; i < N; ++i)
            {
                const float mod = std::sin (phase[i]);
                phase[i] += phaseInc[i];
                if (phase[i] > juce::MathConstants<float>::twoPi) phase[i] -= juce::MathConstants<float>::twoPi;
                const float len = base[i] * msToSamp * size + mod * depth;
                d[i] = lines[(size_t) i].read (std::max (1.0f, len - 1.0f));
                lp[(size_t) i] += dampCoef * (d[i] - lp[(size_t) i]);
                v[i] = lp[(size_t) i] * gain[i];
            }
            hadamard (v);
            for (int i = 0; i < N; ++i)
            {
                const float in = ((i & 1) ? xr : xl) * inSign[i] * 0.35f;
                lines[(size_t) i].push (v[i] + in);
            }
            const auto& s = lp;
            tailL = 0.5f * (s[0] - s[2] + s[4] - s[6]);
            tailR = 0.5f * (s[1] - s[3] - s[5] + s[7]);
        }

        const float tg = typeGain[mode] * modeGain;
        outL = tg * tailL + modeGain * params.earlyLevel * 0.35f * eL;
        outR = tg * tailR + modeGain * params.earlyLevel * 0.35f * eR;
    }

    static constexpr float springBaseMsL = 47.0f, springBaseMsR = 53.0f;

private:
    void updateGains()
    {
        const float rt = std::max (0.1f, params.decay) * rtScale[mode];
        if (mode == Spring_)
        {
            const float k = 0.4f + 0.6f * params.size;
            springG[0] = std::pow (10.0f, -3.0f * springBaseMsL * 0.001f * k / rt);
            springG[1] = std::pow (10.0f, -3.0f * springBaseMsR * 0.001f * k / rt);
            return;
        }
        const float* base = (mode == Plate) ? basePlate : baseRoom;
        for (int i = 0; i < N; ++i)
            gain[i] = std::pow (10.0f, -3.0f * base[i] * 0.001f * params.size / rt);
    }

    static void hadamard (float* x)
    {
        for (int h = 1; h < N; h <<= 1)
            for (int i = 0; i < N; i += h << 1)
                for (int j = i; j < i + h; ++j)
                {
                    const float a = x[j], b = x[j + h];
                    x[j] = a + b; x[j + h] = a - b;
                }
        const float sc = 1.0f / std::sqrt ((float) N);
        for (int i = 0; i < N; ++i) x[i] *= sc;
    }

    double fs = 44100.0;
    Params params;
    int mode = 0;
    bool firstSet = true;
    float modeGain = 1.0f, fadeStep = 0.001f;
    std::array<DelayLine, N> lines;
    DelayLine erL, erR, preL, preR;
    Allpass apL1, apL2, apR1, apR2;
    Spring springL, springR;
    std::array<float, N> lp {};
    float gain[N] {}, phase[N] {}, phaseInc[N] {};
    float springG[2] {};
    float dampCoef = 0.5f, hpCoef = 0.02f;
    juce::SmoothedValue<float> sizeSm, preSm;

    // line lengths (ms at size = 1): mutually "unrelated" values to avoid ringing
    static constexpr float baseRoom[N]  = { 23.1f, 29.7f, 34.3f, 41.9f, 47.3f, 53.9f, 61.1f, 67.7f };
    static constexpr float basePlate[N] = { 11.3f, 14.9f, 17.3f, 21.1f, 25.7f, 29.9f, 35.3f, 41.3f };
    static constexpr float inSign[N] = { 1, -1, 1, 1, -1, 1, -1, -1 };
    static constexpr float tapMsL[numTaps] = { 5.3f, 11.7f, 17.9f, 23.3f, 31.1f, 41.3f, 53.9f, 67.7f };
    static constexpr float tapMsR[numTaps] = { 7.1f, 13.1f, 19.7f, 27.7f, 35.9f, 45.7f, 59.3f, 73.1f };
    // calibration (measured): decay-time correction and loudness match per type
    static constexpr float rtScale[3]  = { 1.13f, 1.11f, 1.3f };
    static constexpr float typeGain[3] = { 1.0f, 1.0f, 1.09f };
};
} // namespace clubverb
