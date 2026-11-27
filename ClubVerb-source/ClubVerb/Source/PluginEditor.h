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
    juce::AudioProcessorValueTreeState& apvts;
private:
    void timerCallback() override { repaint(); }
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
        g.drawText ("ROOM RESPONSE", head, Justification::centredLeft);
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

        // early reflections
        static constexpr float taps[8] = { 5.3f, 11.7f, 17.9f, 23.3f, 31.1f, 41.3f, 53.9f, 67.7f };
        if (er > 0.01f)
            for (int k = 0; k < 8; ++k)
            {
                const float gdb = jmax (-60.0f, Decibels::gainToDecibels (er * 0.9f * std::pow (0.8f, (float) k)) - 6.0f);
                const float t = taps[k] * 0.001f * (0.5f + 0.5f * size);
                g.setColour (Colours::white.withAlpha (0.85f));
                g.drawLine (X (t), Y (-60), X (t), Y (gdb), 1.5f);
            }

        // pre-delay marker
        g.setColour (Colours::white.withAlpha (0.3f));
        g.drawVerticalLine ((int) X (pre), plot.getY(), plot.getBottom());
    }
};

// Live EQ curve (the five filters after the reverb, combined).
struct EqDisplay : public DisplayBase
{
    using DisplayBase::DisplayBase;
    static double mag (const clubverb::Biquad& b, double w)
    {
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        const auto num = (double) b.b0 + (double) b.b1 * z1 + (double) b.b2 * z2;
        const auto den = 1.0 + (double) b.a1 * z1 + (double) b.a2 * z2;
        return std::abs (num / den);
    }
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        using T = clubverb::Biquad::Type;
        auto b = getLocalBounds().toFloat();
        g.setColour (ink); g.fillRoundedRectangle (b, 8.0f);
        g.setColour (Colours::white.withAlpha (0.07f)); g.drawRoundedRectangle (b.reduced (0.5f), 8.0f, 1.0f);

        const double fs = 48000.0, q = 0.7071;
        clubverb::Biquad f[5];
        f[0].set (T::HighPass, fs, get ("lowcut"), q, 0.0);
        f[1].set (T::LowShelf, fs, 250.0, q, get ("lowshelf"));
        f[2].set (T::Peak, fs, get ("midfreq"), get ("midq"), get ("midgain"));
        f[3].set (T::HighShelf, fs, 6000.0, q, get ("highshelf"));
        f[4].set (T::LowPass, fs, get ("highcut"), q, 0.0);

        auto plot = b.reduced (12.0f, 10.0f);
        auto head = plot.removeFromTop (14.0f);
        plot.removeFromTop (6.0f);
        auto foot = plot.removeFromBottom (14.0f);
        g.setFont (FontOptions (10.5f, Font::bold).withKerningFactor (0.08f));
        g.setColour (Colours::white.withAlpha (0.45f));
        g.drawText ("EQ CURVE", head, Justification::centredLeft);

        const float range = 15.0f;
        auto Y = [&] (float db) { return plot.getCentreY() - plot.getHeight() * 0.5f * jlimit (-1.0f, 1.0f, db / range); };
        auto X = [&] (double hz) { return plot.getX() + plot.getWidth() * (float) (std::log (hz / 20.0) / std::log (1000.0)); };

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
        g.setGradientFill (ColourGradient (teal.withAlpha (0.28f), 0, plot.getY(), teal.withAlpha (0.02f), 0, plot.getBottom(), false));
        g.fillPath (area);
        g.setColour (teal);
        g.strokePath (curve, PathStrokeType (2.0f, PathStrokeType::curved, PathStrokeType::rounded));
    }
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
    juce::ToggleButton eqAllButton { "EQ DRY TOO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqAllAttach;
    juce::Rectangle<int> reverbPanel, eqPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClubVerbEditor)
};
