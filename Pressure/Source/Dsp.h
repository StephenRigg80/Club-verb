#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace comp
{
// 2nd-order high-pass (sidechain filter)
struct HighPass
{
    void set (double fs, double f)
    {
        f = std::clamp (f, 10.0, fs * 0.45);
        const double w = 2.0 * juce::MathConstants<double>::pi * f / fs;
        const double cs = std::cos (w), alpha = std::sin (w) / (2.0 * 0.7071);
        const double a0 = 1.0 + alpha;
        b0 = (float) ((1 + cs) / 2 / a0); b1 = (float) (-(1 + cs) / a0); b2 = b0;
        a1 = (float) (-2 * cs / a0); a2 = (float) ((1 - alpha) / a0);
    }
    void reset() { z1 = z2 = 0; }
    inline float process (float x)
    {
        const float y = b0 * x + z1;
        z1 = b1 * x - a1 * y + z2;
        z2 = b2 * x - a2 * y;
        return y;
    }
    float b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
};

struct DelayLine
{
    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1; pos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    inline void push (float x) { pos = (pos + 1) & mask; buf[(size_t) pos] = x; }
    inline float tap (int d) const { return buf[(size_t) ((pos - d) & mask)]; }   // tap(0) = newest
    std::vector<float> buf;
    int mask = 0, pos = 0;
};

// Static gain computer in dB: returns gain change (<= 0) for a given input level.
// Soft knee of width `knee` dB centred on the threshold.
inline float computeGrDb (float levelDb, float threshold, float ratio, float knee)
{
    const float over = levelDb - threshold;
    const float slope = 1.0f / std::max (1.0f, ratio) - 1.0f;
    if (knee > 0.01f && 2.0f * over > -knee && 2.0f * over < knee)
    {
        const float x = over + knee * 0.5f;
        return slope * x * x / (2.0f * knee);
    }
    if (2.0f * over >= knee) return slope * over;
    return 0.0f;
}

inline float coefFromMs (float ms, float fs) { return std::exp (-1.0f / (0.001f * std::max (0.01f, ms) * fs)); }

enum class Style { Clean = 0, Glue = 1, Vintage = 2 };
} // namespace comp
