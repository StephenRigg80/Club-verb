#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <cmath>
#include <vector>

namespace lvl
{
struct Biquad2
{
    void setHigh (double fs, double f)
    {
        f = std::clamp (f, 10.0, fs * 0.45);
        const double w = 2.0 * juce::MathConstants<double>::pi * f / fs, cs = std::cos (w), al = std::sin (w) / (2.0 * 0.7071), a0 = 1.0 + al;
        b0 = (float) ((1 + cs) / 2 / a0); b1 = (float) (-(1 + cs) / a0); b2 = b0; a1 = (float) (-2 * cs / a0); a2 = (float) ((1 - al) / a0);
    }
    void setLow (double fs, double f)
    {
        f = std::clamp (f, 10.0, fs * 0.45);
        const double w = 2.0 * juce::MathConstants<double>::pi * f / fs, cs = std::cos (w), al = std::sin (w) / (2.0 * 0.7071), a0 = 1.0 + al;
        b0 = (float) ((1 - cs) / 2 / a0); b1 = (float) ((1 - cs) / a0); b2 = b0; a1 = (float) (-2 * cs / a0); a2 = (float) ((1 - al) / a0);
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
        int n = 1; while (n < maxSamples + 4) n <<= 1;
        buf.assign ((size_t) n, 0.0f); mask = n - 1; pos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    inline void push (float x) { pos = (pos + 1) & mask; buf[(size_t) pos] = x; }
    inline float tap (int d) const { return buf[(size_t) ((pos - d) & mask)]; }
    std::vector<float> buf; int mask = 0, pos = 0;
};

inline float coefMs (float ms, float fs) { return std::exp (-1.0f / (0.001f * std::max (0.01f, ms) * fs)); }

// The "plateau" rule. hitDb = peak level of a hit. Returns the gain (dB) to give that hit.
//  louder than MAX  -> pulled down to MAX
//  quieter than MIN (but above FLOOR) -> lifted up to MIN, never by more than `boost`
//  in between, or below FLOOR -> left alone.   `strength` scales the whole move.
inline float hitGainDb (float hitDb, float mn, float mx, float floorDb, float boost, float strength)
{
    mn = std::min (mn, mx);
    float d = 0.0f;
    if (hitDb > mx) d = mx - hitDb;
    else if (hitDb < mn && hitDb >= floorDb) d = std::min (mn - hitDb, boost);
    return d * strength;
}
} // namespace lvl
