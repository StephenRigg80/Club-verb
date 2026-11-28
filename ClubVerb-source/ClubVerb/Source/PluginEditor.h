#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <complex>
#include "PluginProcessor.h"
#include "Dsp.h"

namespace ui
{
static const juce::Colour amber { 0xffffa63d };
static const juce::Colour teal  { 0xff3dd6c8 };
static const juce::Colour ink   { 0xff0f0d14 };

//==============================================================================
class ClubLookAndFeel : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace juce;
        auto accent = s.findColour (Slider::rotarySliderFillColourId);
        auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (4.0f);
        const float radius = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        auto c = bounds.getCentre();
        const float arcR = radius - 3.0f, thick = 4.5f;
        const float angle = startAngle + pos * (endAngle - startAngle);

        // track
        Path track;
        track.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
        g.setColour (Colour (0xff2b2836));
        g.strokePath (track, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

        // value arc (from the centre detent for +/- parameters)
        float fromAngle = startAngle;
        if (s.getMinimum() < 0.0 && s.getMaximum() > 0.0)
            fromAngle = startAngle + (float) s.valueToProportionOfLength (0.0) * (endAngle - startAngle);
        Path val;
        val.addCentredArc (c.x, c.y, arcR, arcR, 0.0f, jmin (fromAngle, angle), jmax (fromAngle, angle), true);
        g.setColour (accent.withAlpha (0.22f));
        g.strokePath (val, PathStrokeType (thick + 5.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (accent);
        g.strokePath (val, PathStrokeType (thick, PathStrokeType::curved, PathStrokeType::rounded));

        // knob body
        const float bodyR = arcR - 9.0f;
        g.setGradientFill (ColourGradient (Colour (0xff3a3646), c.x, c.y - bodyR,
                                           Colour (0xff17141d), c.x, c.y + bodyR, false));
        g.fillEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2);
        g.setColour (Colours::white.withAlpha (0.08f));
        g.drawEllipse (c.x - bodyR, c.y - bodyR, bodyR * 2, bodyR * 2, 1.0f);

        // pointer
        Path p;
        p.addRoundedRectangle (-1.5f, -bodyR + 3.0f, 3.0f, bodyR * 0.45f, 1.5f);
        g.setColour (accent);
        g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (juce::FontOptions (12.5f));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }

    void drawToggleButton (juce::Graphics& g, juce::ToggleButton& b, bool hover, bool) override
    {
        using namespace juce;
        auto r = b.getLocalBounds().toFloat();
        auto pill = Rectangle<float> (r.getRight() - 38.0f, r.getCentreY() - 9.0f, 36.0f, 18.0f);
        const bool on = b.getToggleState();
        g.setColour (on ? b.findColour (ToggleButton::tickColourId).withAlpha (0.9f) : Colour (0xff2b2836));
        g.fillRoundedRectangle (pill, 9.0f);
        g.setColour (Colours::white.withAlpha (hover ? 0.35f : 0.15f));
        g.drawRoundedRectangle (pill, 9.0f, 1.0f);
        const float d = 12.0f;
        g.setColour (on ? Colour (0xff17141d) : Colours::white.withAlpha (0.75f));
        g.fillEllipse (on ? pill.getRight() - d - 3.0f : pill.getX() + 3.0f, pill.getCentreY() - d * 0.5f, d, d);
        g.setColour (Colours::white.withAlpha (0.6f));
        g.setFont (FontOptions (11.5f, Font::bold).withKerningFactor (0.06f));
        g.drawText (b.getButtonText(), r.withTrimmedRight (46.0f), Justification::centredRight);
    }
};

//==============================================================================
struct DisplayBase : public juce::Component, private juce::Timer
{
    explicit DisplayBase (juce::AudioProcessorValueTreeState& s) : apvts (s) { startTimerHz (30); }
    ~DisplayBase() override { stopTimer(); }
    float get (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    virtual void update() {}
    juce::AudioProcessorValueTreeState& apvts;
private:
    void timerCallback() override { update(); repaint(); }
};

// Shows the reverb as it is set: early reflections, pre-delay and the decay slope (RT60).
struct ReverbDisplay : public DisplayBase
{
    using DisplayBase::DisplayBase;
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        g.setColour (ink); g.fillRoundedRectangle (b, 8.0f);
        g.setColour (Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

        const float decay = get ("decay"), pre = get ("predelay") * 0.001f, size = get ("size"), er = get ("early");
        auto plot = b.reduced (12.0f, 10.0f);
        auto head = plot.removeFromTop (14.0f);
        plot.removeFromTop (6.0f);
        auto foot = plot.removeFromBottom (14.0f);

        g.setFont (FontOptions (10.5f, Font::bold).withKerningFactor (0.08f));
        g.setColour (Colours::white.withAlpha (0.45f));
        const int type = (int) (get ("type") + 0.5f);
        g.drawText (type == 1 ? "PLATE RESPONSE" : type == 2 ? "SPRING RESPONSE" : "ROOM RESPONSE", head, Justification::centredLeft);
        g.setColour (amber);
        g.drawText ("RT60  " + String (decay, 2) + " s", head, Justification::centredRight);

        const float tMax = jmax (1.5f, decay * 1.1f + pre);
        auto X = [&] (float t) { return plot.getX() + plot.getWidth() * std::sqrt (jmax (0.0f, t) / tMax); };
        auto Y = [&] (float db) { return plot.getY() + plot.getHeight() * (-db / 60.0f); };

        g.setColour (Colours::white.withAlpha (0.06f));
        for (float db : { 0.0f, -20.0f, -40.0f, -60.0f }) g.drawHorizontalLine ((int) Y (db), plot.getX(), plot.getRight());
        g.setFont (FontOptions (9.5f));
        for (float t : { 0.1f, 0.25f, 0.5f, 1.0f, 2.0f, 3.0f, 5.0f })
        {
            if (t >= tMax) break;
            g.setColour (Colours::white.withAlpha (0.06f));
            g.drawVerticalLine ((int) X (t), plot.getY(), plot.getBottom());
            g.setColour (Colours::white.withAlpha (0.35f));
            g.drawText (String (t, t < 0.5f ? 2 : 1) + "s", Rectangle<float> (X (t) + 2.0f, foot.getY(), 30.0f, foot.getHeight()), Justification::centredLeft);
        }

        // decay slope after the pre-delay (straight in dB = exponential decay)
        Path line;
        const int steps = 80;
        for (int i = 0; i <= steps; ++i)
        {
            const float t = pre + decay * (float) i / steps;
            const float px = X (t), py = Y (-60.0f * (float) i / steps);
            if (i == 0) line.startNewSubPath (px, py); else line.lineTo (px, py);
        }
        Path fill (line);
        fill.lineTo (X (pre + decay), Y (-60));
        fill.lineTo (X (pre), Y (-60));
        fill.closeSubPath();
        g.setGradientFill (ColourGradient (amber.withAlpha (0.35f), 0, Y (0), amber.withAlpha (0.0f), 0, Y (-60), false));
        g.fillPath (fill);
        g.setColour (amber);
        g.strokePath (line, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

        if (type == 2)
        {
            // spring: repeating chirps every trip around the loop, fading with the decay
            const float loop = clubverb::ClubReverb::springBaseMsL * 0.001f * (0.4f + 0.6f * size);
            for (int k = 1; k < 80; ++k)
            {
                const float dt = (float) k * loop;
                if (dt > decay) break;
                const float t = pre + dt;
                g.setColour (Colours::white.withAlpha (0.85f));
                g.drawLine (X (t), Y (-60), X (t), Y (-60.0f * dt / decay), 1.5f);
            }
        }
        else if (er > 0.01f)
        {
            // early reflections
            static constexpr float taps[8] = { 5.3f, 11.7f, 17.9f, 23.3f, 31.1f, 41.3f, 53.9f, 67.7f };
            for (int k = 0; k < 8; ++k)
            {
                const float gdb = jmax (-60.0f, Decibels::gainToDecibels (er * 0.9f * std::pow (0.8f, (float) k)) - 6.0f);
                const float t = taps[k] * 0.001f * (0.5f + 0.5f * size);
                g.setColour (Colours::white.withAlpha (0.85f));
                g.drawLine (X (t), Y (-60), X (t), Y (gdb), 1.5f);
            }
        }

        // pre-delay marker
        g.setColour (Colours::white.withAlpha (0.3f));
        g.drawVerticalLine ((int) X (pre), plot.getY(), plot.getBottom());
    }
};

// Minimal radix-2 FFT with a Hann window (so the plugin needs no extra JUCE module).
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
    // in: N samples; mag: N/2 magnitudes. Un-normalised: a sine of amplitude A gives A*N/4.
    void magnitudes (const float* in, float* mag)
    {
        for (int i = 0; i < N; ++i) { re[(size_t) rev[(size_t) i]] = in[i] * win[(size_t) i]; im[(size_t) rev[(size_t) i]] = 0.0f; }
        for (int len = 2; len <= N; len <<= 1)
        {
            const int half = len / 2, step = N / len;
            for (int i = 0; i < N; i += len)
                for (int j = 0; j < half; ++j)
                {
                    const float wr = twRe[(size_t) (j * step)], wi = twIm[(size_t) (j * step)];
                    const size_t a = (size_t) (i + j), b = (size_t) (i + j + half);
                    const float vr = re[b] * wr - im[b] * wi, vi = re[b] * wi + im[b] * wr;
                    re[b] = re[a] - vr; im[b] = im[a] - vi;
                    re[a] += vr;        im[a] += vi;
                }
        }
        for (int k = 0; k < N / 2; ++k) mag[k] = std::sqrt (re[(size_t) k] * re[(size_t) k] + im[(size_t) k] * im[(size_t) k]);
    }
    std::array<float, N> win {}, re {}, im {}, twRe {}, twIm {};
    std::array<int, N> rev {};
};

// Live, interactive EQ graph (the five filters after the reverb, combined).
// Drag a point to change it: low cut / high cut move sideways, shelves move up and down,
// the mid point moves both ways, mouse wheel over it changes Q, double-click resets a point.
struct EqDisplay : public DisplayBase
{
    explicit EqDisplay (ClubVerbProcessor& p) : DisplayBase (p.apvts), proc (p)
    {
        preDb.fill (-120.0f); postDb.fill (-120.0f);
    }
    static constexpr float range = 15.0f;

    // ---- real-time analyser ---------------------------------------------------------
    static constexpr int fftSize = SimpleFft::N, numPts = 160;
    static constexpr float dbTop = -10.0f, dbBottom = -100.0f;

    void update() override
    {
        const bool wantPre = get ("rtapre") > 0.5f, wantPost = get ("rtapost") > 0.5f;
        if (wantPre)  analyse (proc.preEqTap, preDb, lastPrePos); else { preDb.fill (-120.0f);  lastPrePos = proc.preEqTap.pos.load(); }
        if (wantPost) analyse (proc.postEqTap, postDb, lastPostPos); else { postDb.fill (-120.0f); lastPostPos = proc.postEqTap.pos.load(); }
    }

    void analyse (const ClubVerbProcessor::TapBuffer& tap, std::array<float, numPts>& out, uint32_t& lastPos)
    {
        const uint32_t pos = tap.pos.load (std::memory_order_acquire);
        const bool active = (pos != lastPos);
        lastPos = pos;
        if (! active) { for (auto& v : out) v = std::max (-120.0f, v - 2.5f); return; }   // no audio: fade away

        tap.copyLatest (scratch.data(), fftSize);
        fft.magnitudes (scratch.data(), mags.data());

        const int nb = fftSize / 2;
        cum[0] = 0.0;
        for (int k = 0; k < nb; ++k)
        {
            const double a = (double) mags[(size_t) k] * 4.0 / fftSize;   // sine of amplitude A -> A
            cum[(size_t) k + 1] = cum[(size_t) k] + a * a / 1.5;             // /1.5 = Hann noise bandwidth, so a full-scale sine reads 0 dB
        }
        const double binHz = std::max (1.0, proc.getCurrentSampleRate()) / fftSize;
        auto C = [&] (double idx)
        {
            idx = juce::jlimit (0.0, (double) nb, idx);
            const int i = (int) idx;
            return i >= nb ? cum[(size_t) nb] : cum[(size_t) i] + (cum[(size_t) i + 1] - cum[(size_t) i]) * (idx - i);
        };
        const double half = std::pow (2.0, 1.0 / 12.0);   // each point is a 1/6-octave band
        for (int i = 0; i < numPts; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, (double) i / (numPts - 1));
            const double power = C (hz * half / binHz) - C (hz / half / binHz);
            const float db = (float) (10.0 * std::log10 (std::max (power, 1.0e-12)));
            out[(size_t) i] += (db - out[(size_t) i]) * (db > out[(size_t) i] ? 0.6f : 0.15f);   // fast attack, slower release
        }
    }

    void drawSpectrum (juce::Graphics& g, const std::array<float, numPts>& a, juce::Rectangle<float> plot, juce::Colour col) const
    {
        using namespace juce;
        if (a[0] < -119.0f && a[numPts / 2] < -119.0f && a[numPts - 1] < -119.0f) return;
        Path line;
        for (int i = 0; i < numPts; ++i)
        {
            const float x = plot.getX() + plot.getWidth() * (float) i / (numPts - 1);
            const float t = jlimit (0.0f, 1.0f, (a[(size_t) i] - dbBottom) / (dbTop - dbBottom));
            const float y = plot.getBottom() - plot.getHeight() * t;
            if (i == 0) line.startNewSubPath (x, y); else line.lineTo (x, y);
        }
        Path fill (line);
        fill.lineTo (plot.getRight(), plot.getBottom()); fill.lineTo (plot.getX(), plot.getBottom()); fill.closeSubPath();
        g.setGradientFill (ColourGradient (col.withAlpha (0.20f), 0, plot.getY(), col.withAlpha (0.02f), 0, plot.getBottom(), false));
        g.fillPath (fill);
        g.setColour (col.withAlpha (0.75f));
        g.strokePath (line, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded));
    }

    ClubVerbProcessor& proc;
    SimpleFft fft;
    std::vector<float> scratch = std::vector<float> ((size_t) fftSize, 0.0f), mags = std::vector<float> ((size_t) fftSize / 2, 0.0f);
    std::vector<double> cum = std::vector<double> ((size_t) fftSize / 2 + 1, 0.0);
    std::array<float, numPts> preDb, postDb;
    uint32_t lastPrePos = 0, lastPostPos = 0;
    // ----------------------------------------------------------------------------------

    static double mag (const clubverb::Biquad& b, double w)
    {
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        const auto num = (double) b.b0 + (double) b.b1 * z1 + (double) b.b2 * z2;
        const auto den = 1.0 + (double) b.a1 * z1 + (double) b.a2 * z2;
        return std::abs (num / den);
    }

    juce::Rectangle<float> plotRect() const
    {
        auto p = getLocalBounds().toFloat().reduced (12.0f, 10.0f);
        p.removeFromTop (20.0f);
        p.removeFromBottom (14.0f);
        return p;
    }
    static float xOf (double hz, juce::Rectangle<float> p) { return p.getX() + p.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0)); }
    static float yOf (float db, juce::Rectangle<float> p) { return p.getCentreY() - p.getHeight() * 0.5f * juce::jlimit (-1.0f, 1.0f, db / range); }
    static double hzOf (float x, juce::Rectangle<float> p) { return 20.0 * std::pow (1000.0, (double) juce::jlimit (0.0f, 1.0f, (x - p.getX()) / p.getWidth())); }

    juce::Point<float> nodePos (int i, juce::Rectangle<float> p) const
    {
        switch (i)
        {
            case 0:  return { xOf (get ("lowcut"), p), yOf (13.0f, p) };
            case 1:  return { xOf (250.0, p), yOf (get ("lowshelf"), p) };
            case 2:  return { xOf (get ("midfreq"), p), yOf (get ("midgain"), p) };
            case 3:  return { xOf (6000.0, p), yOf (get ("highshelf"), p) };
            default: return { xOf (get ("highcut"), p), yOf (13.0f, p) };
        }
    }
    static const char* nodeName (int i) { static const char* n[] = { "LOW CUT", "LOW SHELF", "MID", "HIGH SHELF", "HIGH CUT" }; return n[i]; }
    std::vector<juce::RangedAudioParameter*> nodeParams (int i) const
    {
        auto P = [this] (const char* id) { return apvts.getParameter (id); };
        switch (i)
        {
            case 0:  return { P ("lowcut") };
            case 1:  return { P ("lowshelf") };
            case 2:  return { P ("midfreq"), P ("midgain") };
            case 3:  return { P ("highshelf") };
            default: return { P ("highcut") };
        }
    }
    void setPlain (const char* id, float v) { auto* p = apvts.getParameter (id); p->setValueNotifyingHost (p->convertTo0to1 (v)); }

    int hitNode (juce::Point<float> pos) const
    {
        auto p = plotRect();
        int best = -1; float bestD = 13.0f;
        for (int i = 0; i < 5; ++i)
        {
            const float d = nodePos (i, p).getDistanceFrom (pos);
            if (d < bestD) { bestD = d; best = i; }
        }
        return best;
    }

    void mouseMove (const juce::MouseEvent& e) override
    {
        hover = hitNode (e.position);
        setMouseCursor (hover >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
    }
    void mouseExit (const juce::MouseEvent&) override { if (drag < 0) hover = -1; }
    void mouseDown (const juce::MouseEvent& e) override
    {
        drag = hitNode (e.position);
        if (drag < 0) return;
        active = nodeParams (drag);
        for (auto* p : active) p->beginChangeGesture();
        mouseDrag (e);
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (drag < 0) return;
        auto p = plotRect();
        const float gain = juce::jlimit (-12.0f, 12.0f, (p.getCentreY() - e.position.y) / (p.getHeight() * 0.5f) * range);
        const float hz = (float) hzOf (e.position.x, p);
        switch (drag)
        {
            case 0: setPlain ("lowcut", hz); break;
            case 1: setPlain ("lowshelf", gain); break;
            case 2: setPlain ("midfreq", hz); setPlain ("midgain", gain); break;
            case 3: setPlain ("highshelf", gain); break;
            default: setPlain ("highcut", hz); break;
        }
    }
    void mouseUp (const juce::MouseEvent& e) override
    {
        for (auto* p : active) p->endChangeGesture();
        active.clear();
        drag = -1;
        hover = hitNode (e.position);
    }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int n = hitNode (e.position);
        if (n < 0) return;
        for (auto* p : nodeParams (n)) { p->beginChangeGesture(); p->setValueNotifyingHost (p->getDefaultValue()); p->endChangeGesture(); }
    }
    void mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w) override
    {
        if (hitNode (e.position) != 2) { Component::mouseWheelMove (e, w); return; }
        auto* q = apvts.getParameter ("midq");
        q->beginChangeGesture();
        setPlain ("midq", get ("midq") * std::exp (w.deltaY * 1.2f));
        q->endChangeGesture();
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        using T = clubverb::Biquad::Type;
        auto b = getLocalBounds().toFloat();
        g.setColour (ui::ink); g.fillRoundedRectangle (b, 8.0f);
        g.setColour (Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

        const double fs = 48000.0, q = 0.7071;
        clubverb::Biquad f[5];
        f[0].set (T::HighPass, fs, get ("lowcut"), q, 0.0);
        f[1].set (T::LowShelf, fs, 250.0, q, get ("lowshelf"));
        f[2].set (T::Peak, fs, get ("midfreq"), get ("midq"), get ("midgain"));
        f[3].set (T::HighShelf, fs, 6000.0, q, get ("highshelf"));
        f[4].set (T::LowPass, fs, get ("highcut"), q, 0.0);

        auto plot = plotRect();
        auto head = Rectangle<float> (b.getX() + 12.0f, b.getY() + 10.0f, b.getWidth() - 24.0f, 14.0f);
        auto foot = Rectangle<float> (plot.getX(), plot.getBottom(), plot.getWidth(), 14.0f);

        g.setFont (FontOptions (10.5f, Font::bold).withKerningFactor (0.08f));
        g.setColour (Colours::white.withAlpha (0.45f));
        if (hover < 0 && drag < 0) g.drawText ("EQ  -  DRAG THE POINTS", head, Justification::centredLeft);

        auto Y = [&] (float db) { return yOf (db, plot); };
        auto X = [&] (double hz) { return xOf (hz, plot); };

        g.setFont (FontOptions (9.5f));
        for (float db : { -12.0f, -6.0f, 0.0f, 6.0f, 12.0f })
        {
            g.setColour (Colours::white.withAlpha (std::abs (db) < 0.01f ? 0.16f : 0.06f));
            g.drawHorizontalLine ((int) Y (db), plot.getX(), plot.getRight());
        }
        for (double hz : { 100.0, 1000.0, 10000.0 })
        {
            g.setColour (Colours::white.withAlpha (0.06f));
            g.drawVerticalLine ((int) X (hz), plot.getY(), plot.getBottom());
            g.setColour (Colours::white.withAlpha (0.35f));
            g.drawText (hz >= 1000.0 ? String ((int) (hz / 1000)) + "k" : String ((int) hz),
                        Rectangle<float> (X (hz) + 2.0f, foot.getY(), 30.0f, foot.getHeight()), Justification::centredLeft);
        }

        // analysers: before the EQ in amber, after it in white (dBFS scale on the right edge)
        const bool showPre = get ("rtapre") > 0.5f, showPost = get ("rtapost") > 0.5f;
        if (showPre || showPost)
        {
            g.setFont (FontOptions (8.5f));
            g.setColour (Colours::white.withAlpha (0.22f));
            for (float db : { -20.0f, -40.0f, -60.0f, -80.0f })
            {
                const float y = plot.getBottom() - plot.getHeight() * (db - dbBottom) / (dbTop - dbBottom);
                g.drawText (String ((int) db), Rectangle<float> (plot.getRight() - 24.0f, y - 10.0f, 22.0f, 10.0f), Justification::centredRight);
            }
        }
        if (showPre)  drawSpectrum (g, preDb, plot, ui::amber);
        if (showPost) drawSpectrum (g, postDb, plot, Colours::white);

        Path curve;
        const int n = 240;
        for (int i = 0; i < n; ++i)
        {
            const double hz = 20.0 * std::pow (1000.0, (double) i / (n - 1));
            const double w = 2.0 * MathConstants<double>::pi * hz / fs;
            double m = 1.0;
            for (auto& bq : f) m *= mag (bq, w);
            const float px = X (hz), py = Y ((float) (20.0 * std::log10 (std::max (m, 1.0e-6))));
            if (i == 0) curve.startNewSubPath (px, py); else curve.lineTo (px, py);
        }
        Path area (curve);
        area.lineTo (plot.getRight(), Y (0)); area.lineTo (plot.getX(), Y (0)); area.closeSubPath();
        g.setGradientFill (ColourGradient (ui::teal.withAlpha (0.28f), 0, plot.getY(), ui::teal.withAlpha (0.02f), 0, plot.getBottom(), false));
        g.fillPath (area);
        g.setColour (ui::teal);
        g.strokePath (curve, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));

        // draggable points (cut filters are diamonds on the top row, with a guide line)
        for (int i = 0; i < 5; ++i)
        {
            const auto c = nodePos (i, plot);
            const bool lit = (i == hover || i == drag);
            const bool isCut = (i == 0 || i == 4);
            if (isCut)
            {
                g.setColour (ui::teal.withAlpha (lit ? 0.5f : 0.22f));
                for (float yy = c.y + 8.0f; yy < plot.getBottom(); yy += 6.0f) g.fillRect (c.x - 0.5f, yy, 1.0f, 3.0f);
            }
            if (lit) { g.setColour (ui::teal.withAlpha (0.25f)); g.fillEllipse (c.x - 12, c.y - 12, 24, 24); }
            Path shape;
            if (isCut) { shape.addQuadrilateral (c.x, c.y - 7.5f, c.x + 7.5f, c.y, c.x, c.y + 7.5f, c.x - 7.5f, c.y); }
            else       { shape.addEllipse (c.x - 6, c.y - 6, 12, 12); }
            g.setColour (lit ? ui::teal : ui::ink);
            g.fillPath (shape);
            g.setColour (ui::teal);
            g.strokePath (shape, PathStrokeType (2.0f));
        }

        const int shown = drag >= 0 ? drag : hover;
        if (shown >= 0)
        {
            auto hzText = [] (float v) { return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz"; };
            String t = String (nodeName (shown)) + "  ";
            if (shown == 0) t << hzText (get ("lowcut"));
            else if (shown == 4) t << hzText (get ("highcut"));
            else if (shown == 1) t << String (get ("lowshelf"), 1) << " dB";
            else if (shown == 3) t << String (get ("highshelf"), 1) << " dB";
            else t << hzText (get ("midfreq")) << "  " << String (get ("midgain"), 1) << " dB  Q " << String (get ("midq"), 2);
            g.setColour (ui::teal);
            g.drawText (t, head, Justification::centredRight);
        }
    }

private:
    int hover = -1, drag = -1;
    std::vector<juce::RangedAudioParameter*> active;
};

// Three-way switch for the reverb type (Room / Plate / Spring).
struct TypeSelector : public juce::Component
{
    explicit TypeSelector (juce::AudioProcessorValueTreeState& s)
        : attach (*s.getParameter ("type"), [this] (float v) { index = (int) (v + 0.5f); repaint(); })
    {
        attach.sendInitialUpdate();
    }
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour (Colour (0xff12101a)); g.fillRoundedRectangle (r, r.getHeight() * 0.5f);
        g.setColour (Colours::white.withAlpha (0.1f)); g.drawRoundedRectangle (r.reduced (0.5f), r.getHeight() * 0.5f, 1.0f);
        const char* names[3] = { "ROOM", "PLATE", "SPRING" };
        const float w = r.getWidth() / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            auto seg = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (2.0f);
            if (i == index)
            {
                g.setColour (ui::amber); g.fillRoundedRectangle (seg, seg.getHeight() * 0.5f);
            }
            g.setColour (i == index ? Colour (0xff17141d) : Colours::white.withAlpha (0.6f));
            g.setFont (FontOptions (11.0f, Font::bold).withKerningFactor (0.1f));
            g.drawText (names[i], seg, Justification::centred);
        }
    }
    void mouseDown (const juce::MouseEvent& e) override
    {
        attach.setValueAsCompleteGesture ((float) juce::jlimit (0, 2, (int) (e.position.x / (getWidth() / 3.0f))));
    }
    int index = 0;
    juce::ParameterAttachment attach;
};
} // namespace ui

//==============================================================================
class ClubVerbEditor : public juce::AudioProcessorEditor
{
public:
    explicit ClubVerbEditor (ClubVerbProcessor&);
    ~ClubVerbEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    void addKnob (std::vector<std::unique_ptr<Knob>>&, const juce::String& id, const juce::String& name, juce::Colour accent);
    static void layoutGrid (std::vector<std::unique_ptr<Knob>>&, juce::Rectangle<int> area, int cols);

    ClubVerbProcessor& proc;
    ui::ClubLookAndFeel laf;
    std::vector<std::unique_ptr<Knob>> reverbKnobs, eqKnobs;
    ui::ReverbDisplay reverbDisplay;
    ui::EqDisplay eqDisplay;
    ui::TypeSelector typeSelector;
    juce::ComboBox presetBox;
    juce::ToggleButton eqAllButton { "EQ DRY TOO" }, preButton { "PRE" }, postButton { "POST" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> preAttach, postAttach;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqAllAttach;
    juce::Rectangle<int> reverbPanel, eqPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClubVerbEditor)
};
