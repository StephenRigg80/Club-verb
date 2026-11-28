#pragma once
#include <juce_audio_basics/juce_audio_basics.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <vector>

namespace deck
{
// RBJ biquad (mono state).
struct Biquad
{
    enum class Type { LowShelf, HighShelf, LowPass, HighPass };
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

// Circular delay with 4-point Hermite interpolation (for smooth wow/flutter).
struct DelayLine
{
    void prepare (int maxSamples)
    {
        int n = 1;
        while (n < maxSamples + 8) n <<= 1;
        buf.assign ((size_t) n, 0.0f);
        mask = n - 1; pos = 0;
    }
    void clear() { std::fill (buf.begin(), buf.end(), 0.0f); pos = 0; }
    inline void push (float x) { pos = (pos + 1) & mask; buf[(size_t) pos] = x; }
    inline float tap (int d) const { return buf[(size_t) ((pos - d) & mask)]; }
    // d >= 1 (samples)
    inline float readHermite (float d) const
    {
        d = std::max (1.0f, d);
        const int i = (int) d;
        const float f = d - (float) i;
        const float xm1 = tap (i - 1), x0 = tap (i), x1 = tap (i + 1), x2 = tap (i + 2);
        const float c1 = 0.5f * (x1 - xm1);
        const float c2 = xm1 - 2.5f * x0 + 2.0f * x1 - 0.5f * x2;
        const float c3 = 0.5f * (x2 - xm1) + 1.5f * (x0 - x1);
        return ((c3 * f + c2) * f + c1) * f + x0;
    }
    std::vector<float> buf;
    int mask = 0, pos = 0;
};

// 2x oversampling with a 95-tap windowed-sinc half-band-ish filter (linear phase).
// Total latency (up + down) = 47 samples at the base rate.
struct Oversampler2x
{
    static constexpr int T = 95;
    static constexpr int M = (T - 1) / 2;
    static constexpr int latencySamples = M;   // base-rate samples, up + down together

    Oversampler2x()
    {
        const double fc = 0.235;   // of the 2x rate; base Nyquist is 0.25
        double sum = 0.0;
        for (int n = 0; n < T; ++n)
        {
            const double x = n - M;
            const double sinc = (x == 0.0) ? 2.0 * fc : std::sin (2.0 * juce::MathConstants<double>::pi * fc * x) / (juce::MathConstants<double>::pi * x);
            const double w = 0.42 - 0.5 * std::cos (2.0 * juce::MathConstants<double>::pi * n / (T - 1)) + 0.08 * std::cos (4.0 * juce::MathConstants<double>::pi * n / (T - 1));
            h[(size_t) n] = (float) (sinc * w);
            sum += sinc * w;
        }
        for (auto& v : h) v = (float) (v / sum);
        reset();
    }
    void reset() { xin.fill (0.0f); ve.fill (0.0f); vo.fill (0.0f); wi = we = wo = 0; }

    inline void up (float x, float& a, float& b)
    {
        wi = (wi + 1) & 63; xin[(size_t) wi] = x;
        float sa = 0, sb = 0;
        for (int k = 0; k < 48; ++k) sa += h[(size_t) (2 * k)] * xin[(size_t) ((wi - k) & 63)];
        for (int k = 0; k < 47; ++k) sb += h[(size_t) (2 * k + 1)] * xin[(size_t) ((wi - k) & 63)];
        a = 2.0f * sa; b = 2.0f * sb;
    }
    inline float down (float v0, float v1)
    {
        we = (we + 1) & 63; ve[(size_t) we] = v0;
        float s = 0;
        for (int k = 0; k < 48; ++k) s += h[(size_t) (2 * k)] * ve[(size_t) ((we - k) & 63)];
        for (int k = 0; k < 47; ++k) s += h[(size_t) (2 * k + 1)] * vo[(size_t) ((wo - k) & 63)];
        wo = (wo + 1) & 63; vo[(size_t) wo] = v1;   // odd history is one step behind
        return s;
    }
    std::array<float, T> h {};
    std::array<float, 64> xin {}, ve {}, vo {};
    int wi = 0, we = 0, wo = 0;
};

// ---- the three saturators (input already scaled by Drive; output about +-1) ----------
enum class Sat { Tape = 0, Tube = 1, Crunch = 2 };

inline float saturate (Sat type, float x, float bias)
{
    const float b = bias * 0.6f;
    switch (type)
    {
        case Sat::Tape:   // smooth tanh: soft, mostly gentle 3rd harmonic. (Bias adds even harmonics.)
            return std::tanh (x + b) - std::tanh (b);
        case Sat::Tube:   // asymmetric + an even-order term: lots of 2nd harmonic at every level, "warm octave"
        {
            auto f = [] (float v)
            {
                const float t = std::tanh (v);
                return (v >= 0.0f ? 1.0f - std::exp (-v) : -(1.0f - std::exp (2.2f * v)) / 2.2f) + 0.22f * t * t;
            };
            const float off = 0.35f + b;
            const float slope = std::exp (-std::max (0.0f, off)) + 0.44f * std::tanh (off) * (1.0f - std::tanh (off) * std::tanh (off));
            return (f (x + off) - f (off)) / slope;
        }
        default:          // hard-knee clipper: rich odd harmonics, bright and gritty
        {
            auto f = [] (float v) { const float a = std::abs (v), a2 = a * a, a4 = a2 * a2; return v / std::pow (1.0f + a4 * a4, 0.125f); };
            return f (x + b) - f (b);
        }
    }
}

struct DcBlocker
{
    inline float process (float x) { const float y = x - x1 + 0.995f * y1; x1 = x; y1 = y; return y; }
    void reset() { x1 = y1 = 0; }
    float x1 = 0, y1 = 0;
};

// tape-ish hiss: white noise, high-passed around 1.5 kHz and softly low-passed
struct Hiss
{
    explicit Hiss (uint32_t seed = 1) : s (seed) {}
    inline float next()
    {
        s ^= s << 13; s ^= s >> 17; s ^= s << 5;
        const float n = (float) (int32_t) s * (1.0f / 2147483648.0f);
        lpLow += cLow * (n - lpLow);
        const float hp = n - lpLow;
        lpHigh += cHigh * (hp - lpHigh);
        return lpHigh * 1.6f;
    }
    void prepare (double fs)
    {
        cLow = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 1500.0f / (float) fs);
        cHigh = 1.0f - std::exp (-2.0f * juce::MathConstants<float>::pi * 11000.0f / (float) fs);
    }
    uint32_t s;
    float lpLow = 0, lpHigh = 0, cLow = 0.2f, cHigh = 0.7f;
};

// Minimal radix-2 FFT with a Hann window (for the LED analyser).
struct SimpleFft
{
    static constexpr int N = 4096;
    SimpleFft()
    {
        for (int i = 0; i < N; ++i)
        {
            win[(size_t) i] = 0.5f - 0.5f * std::cos (2.0f * juce::MathConstants<float>::pi * (float) i / (float) N);
            int r = 0;
            for (int b = 0, x = i; b < 12; ++b, x >>= 1) r = (r << 1) | (x & 1);
            rev[(size_t) i] = r;
        }
        for (int k = 0; k < N / 2; ++k)
        {
            const float a = -2.0f * juce::MathConstants<float>::pi * (float) k / (float) N;
            twRe[(size_t) k] = std::cos (a); twIm[(size_t) k] = std::sin (a);
        }
    }
    // in: N samples; mag: N/2 magnitudes. A sine of amplitude A gives A*N/4.
    void magnitudes (const float* in, float* mag)
    {
        for (int i = 0; i < N; ++i) { re[(size_t) rev[(size_t) i]] = in[i] * win[(size_t) i]; im[(size_t) rev[(size_t) i]] = 0.0f; }
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len / 2, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = twRe[(size_t) (j * step)], wi2 = twIm[(size_t) (j * step)];
                    const size_t a = (size_t) (i + j), b = (size_t) (i + j + half);
                    const float vr = re[b] * wr - im[b] * wi2, vi = re[b] * wi2 + im[b] * wr;
                    re[b] = re[a] - vr; im[b] = im[a] - vi;
                    re[a] += vr;        im[a] += vi;
                }
        }
        for (int k = 0; k < N / 2; ++k) mag[k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
    }
    std::array<float, N> win {}, re {}, im {}, twRe {}, twIm {};
    std::array<int, N> rev {};
};
} // namespace deck
