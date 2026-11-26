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

// Small-room "live club" reverb:
//   dry -> early reflections (multi-tap, different per side)
//       -> pre-delay -> 8-line feedback delay network (Hadamard mix,
//          per-line decay for a given RT60, high-frequency damping, slow modulation)
class ClubReverb
{
public:
    static constexpr int N = 8;
    static constexpr int numTaps = 8;

    struct Params { float size = 0.55f, decay = 0.9f, preDelayMs = 12.0f, dampHz = 4500.0f, earlyLevel = 0.6f; };

    void prepare (double sampleRate)
    {
        fs = sampleRate;
        const int maxSamples = (int) (0.2 * fs);
        for (auto& l : lines) l.prepare (maxSamples);
        erL.prepare (maxSamples); erR.prepare (maxSamples);
        preL.prepare (maxSamples); preR.prepare (maxSamples);
        sizeSm.reset (fs, 0.08); preSm.reset (fs, 0.08);
        sizeSm.setCurrentAndTargetValue (params.size);
        preSm.setCurrentAndTargetValue (params.preDelayMs);
        const double twoPi = juce::MathConstants<double>::twoPi;
        for (int i = 0; i < N; ++i)
        {
            phase[i] = (float) i * 0.7f;
            phaseInc[i] = (float) (twoPi * (0.11 + 0.037 * i) / fs);
        }
        modDepth = (float) (0.0004 * fs);   // ~0.4 ms of movement
        reset();
        setParams (params);
    }

    void reset()
    {
        for (auto& l : lines) l.clear();
        erL.clear(); erR.clear(); preL.clear(); preR.clear();
        lp.fill (0.0f);
    }

    void setParams (const Params& p)
    {
        params = p;
        sizeSm.setTargetValue (p.size);
        preSm.setTargetValue (p.preDelayMs);
        dampCoef = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * p.dampHz / (float) fs);
        const float rt = std::max (0.1f, p.decay) * 1.13f;   // compensates measured ~12% short RT60
        for (int i = 0; i < N; ++i)
        {
            const float sec = baseMs[i] * 0.001f * p.size;
            gain[i] = std::pow (10.0f, -3.0f * sec / rt);
        }
    }

    void process (float inL, float inR, float& outL, float& outR)
    {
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
        const float xl = preL.read (pdSamples), xr = preR.read (pdSamples);

        float d[N], v[N];
        for (int i = 0; i < N; ++i)
        {
            const float mod = std::sin (phase[i]);
            phase[i] += phaseInc[i];
            if (phase[i] > juce::MathConstants<float>::twoPi) phase[i] -= juce::MathConstants<float>::twoPi;
            const float len = baseMs[i] * msToSamp * size + mod * modDepth;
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
        const float tailL = s[0] - s[2] + s[4] - s[6];
        const float tailR = s[1] - s[3] - s[5] + s[7];
        outL = 0.5f * tailL + params.earlyLevel * 0.35f * eL;
        outR = 0.5f * tailR + params.earlyLevel * 0.35f * eR;
    }

private:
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
    std::array<DelayLine, N> lines;
    DelayLine erL, erR, preL, preR;
    std::array<float, N> lp {};
    float gain[N] {}, phase[N] {}, phaseInc[N] {};
    float dampCoef = 0.5f, modDepth = 0;
    juce::SmoothedValue<float> sizeSm, preSm;

    // line lengths (ms at size = 1): mutually "unrelated" values to avoid ringing
    static constexpr float baseMs[N] = { 23.1f, 29.7f, 34.3f, 41.9f, 47.3f, 53.9f, 61.1f, 67.7f };
    static constexpr float inSign[N] = { 1, -1, 1, 1, -1, 1, -1, -1 };
    static constexpr float tapMsL[numTaps] = { 5.3f, 11.7f, 17.9f, 23.3f, 31.1f, 41.3f, 53.9f, 67.7f };
    static constexpr float tapMsR[numTaps] = { 7.1f, 13.1f, 19.7f, 27.7f, 35.9f, 45.7f, 59.3f, 73.1f };
};
} // namespace clubverb
