#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <complex>
#include "PluginProcessor.h"

namespace ui
{
static const juce::Colour amber { 0xffffb347 };
static const juce::Colour rust  { 0xffd9582b };
static const juce::Colour cream { 0xffefe5cb };

//==============================================================================
// Retro hi-fi knobs
class DeckLook : public juce::LookAndFeel_V4
{
public:
    void drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider& s) override
    {
        using namespace juce;
        auto bounds = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (3.0f);
        const float R = jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
        const auto c = bounds.getCentre();
        const float angle = startAngle + pos * (endAngle - startAngle);
        const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
        const float zeroPos = bipolar ? (float) s.valueToProportionOfLength (0.0) : 0.0f;

        // scale ticks
        const int ticks = 11;
        for (int i = 0; i < ticks; ++i)
        {
            const float tp = (float) i / (ticks - 1);
            const float a = startAngle + tp * (endAngle - startAngle);
            const bool lit = bipolar ? (tp >= jmin (zeroPos, pos) - 0.001f && tp <= jmax (zeroPos, pos) + 0.001f)
                                     : tp <= pos + 0.001f;
            const float r1 = R - 1.0f, r2 = R - (i % 5 == 0 ? 8.0f : 5.0f);
            g.setColour (lit ? amber : Colours::white.withAlpha (0.22f));
            g.drawLine (c.x + std::sin (a) * r1, c.y - std::cos (a) * r1, c.x + std::sin (a) * r2, c.y - std::cos (a) * r2, lit ? 2.0f : 1.4f);
        }

        const float body = R - 13.0f;
        // shadow
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillEllipse (c.x - body + 1.5f, c.y - body + 3.0f, body * 2, body * 2);
        // base ring
        g.setGradientFill (ColourGradient (Colour (0xff4a4036), c.x, c.y - body, Colour (0xff15110e), c.x, c.y + body, false));
        g.fillEllipse (c.x - body, c.y - body, body * 2, body * 2);
        // ridges
        g.setColour (Colours::black.withAlpha (0.35f));
        for (int i = 0; i < 40; ++i)
        {
            const float a = (float) i / 40.0f * MathConstants<float>::twoPi;
            g.drawLine (c.x + std::sin (a) * (body - 4.5f), c.y - std::cos (a) * (body - 4.5f), c.x + std::sin (a) * (body - 0.5f), c.y - std::cos (a) * (body - 0.5f), 1.2f);
        }
        // cap
        const float cap = body - 6.0f;
        g.setGradientFill (ColourGradient (Colour (0xfff4ead2), c.x - cap * 0.4f, c.y - cap * 0.6f, Colour (0xffa99a76), c.x + cap * 0.6f, c.y + cap * 0.8f, false));
        g.fillEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2);
        g.setColour (Colours::black.withAlpha (0.25f));
        g.drawEllipse (c.x - cap, c.y - cap, cap * 2, cap * 2, 1.0f);
        // pointer
        Path p;
        p.addRoundedRectangle (-1.8f, -cap + 2.5f, 3.6f, cap * 0.55f, 1.8f);
        g.setColour (rust);
        g.fillPath (p, AffineTransform::rotation (angle).translated (c.x, c.y));
    }

    juce::Label* createSliderTextBox (juce::Slider& s) override
    {
        auto* l = LookAndFeel_V4::createSliderTextBox (s);
        l->setFont (juce::FontOptions (12.5f, juce::Font::bold));
        l->setJustificationType (juce::Justification::centred);
        return l;
    }
};

//==============================================================================
// The cassette. "Wear" (0..1) rises with Drive, Wobble and how hard the signal hits the saturator.
struct CassetteView : public juce::Component, private juce::Timer
{
    explicit CassetteView (DustyDeckProcessor& p) : proc (p)
    {
        juce::Random r (77);
        for (int i = 0; i < 12; ++i)   // cracks: polylines growing from the corners / screws
        {
            Crack c;
            const float cx[4] = { 18.0f, W - 18.0f, 18.0f, W - 18.0f }, cy[4] = { 18.0f, 18.0f, H - 18.0f, H - 18.0f };
            const int k = i % 4;
            float x = cx[k] + (r.nextFloat() - 0.5f) * 10.0f, y = cy[k] + (r.nextFloat() - 0.5f) * 10.0f;
            float a = (k == 0 ? 0.8f : k == 1 ? 2.3f : k == 2 ? -0.8f : -2.3f) + (r.nextFloat() - 0.5f) * 1.2f;
            c.pts.push_back ({ x, y });
            for (int s = 0; s < 8; ++s)
            {
                a += (r.nextFloat() - 0.5f) * 1.1f;
                const float len = 7.0f + r.nextFloat() * 11.0f;
                x += std::cos (a) * len; y += std::sin (a) * len;
                c.pts.push_back ({ x, y });
            }
            cracks.push_back (c);
        }
        for (int i = 0; i < 40; ++i)
        {
            const float x = 8.0f + r.nextFloat() * (W - 16.0f), y = 8.0f + r.nextFloat() * (H - 16.0f);
            const float a = r.nextFloat() * 6.28318f, len = 6.0f + r.nextFloat() * 26.0f;
            scratches.push_back ({ x, y, x + std::cos (a) * len, y + std::sin (a) * len });
        }
        for (int i = 0; i < 110; ++i) dust.push_back ({ 6.0f + r.nextFloat() * (W - 12.0f), 6.0f + r.nextFloat() * (H - 12.0f), 0.7f + r.nextFloat() * 1.3f });
        for (int i = 0; i < 8; ++i)
            ribbons.push_back ({ r.nextFloat(), r.nextFloat() * 6.28f, 0.6f + r.nextFloat() * 0.4f, (r.nextFloat() - 0.5f) * 2.0f, r.nextFloat() * 6.28f });
        for (int i = 0; i < 6; ++i) screwOffset[i] = (r.nextFloat() - 0.5f) * 2.0f;
        startTimerHz (60);
    }
    ~CassetteView() override { stopTimer(); }

    static constexpr float W = 430.0f, H = 258.0f;
    float wear = 0.0f, dyn = 0.0f;

    //------------------------------------------------------------------------------
    void timerCallback() override
    {
        const double now = juce::Time::getMillisecondCounterHiRes() * 0.001;
        const float dt = lastT > 0.0 ? juce::jlimit (0.0f, 0.1f, (float) (now - lastT)) : 0.016f;
        lastT = now; t += dt;

        const float drive01 = proc.apvts.getRawParameterValue ("drive")->load() / 36.0f;
        const float wob = proc.apvts.getRawParameterValue ("wobble")->load();
        dyn += (proc.satMeter.load() - dyn) * (1.0f - std::exp (-dt * 12.0f));
        const float target = juce::jlimit (0.0f, 1.0f, 0.45f * drive01 + 0.35f * dyn + 0.20f * wob);
        wear += (target - wear) * (1.0f - std::exp (-dt * (target > wear ? 5.0f : 0.9f)));

        const float jit = wear * 0.7f;
        angL += dt * 2.4f * (1.0f + jit * std::sin (t * 5.3f) + 0.5f * jit * std::sin (t * 17.0f));
        angR += dt * 2.0f * (1.0f + jit * std::sin (t * 4.1f + 1.0f) + 0.5f * jit * std::sin (t * 13.0f));
        const float amp = std::pow (std::max (0.0f, wear - 0.3f) / 0.7f, 1.5f) * 3.0f * (0.35f + 0.65f * dyn);
        shakeX += ((rnd.nextFloat() * 2 - 1) * amp - shakeX) * 0.55f;
        shakeY += ((rnd.nextFloat() * 2 - 1) * amp - shakeY) * 0.55f;
        repaint();
    }

    //------------------------------------------------------------------------------
    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        const float w = wear;
        const Point<float> origin ((getWidth() - W) * 0.5f, 8.0f);
        const float tilt = std::sin (t * 0.9f) * w * w * 0.04f;

        g.saveState();
        g.addTransform (AffineTransform::rotation (tilt, W * 0.5f, H * 0.5f).translated (origin.x + shakeX, origin.y + shakeY));

        drawShell (g, w);
        drawLabel (g, w);
        drawWindow (g, w);
        drawPlate (g, w);
        drawRibbons (g, w);
        drawScrews (g, w);
        drawDamage (g, w);

        g.restoreState();

        // overload lamp
        const float lamp = jlimit (0.0f, 1.0f, dyn * 1.4f);
        const Point<float> lc ((float) getWidth() - 40.0f, 18.0f);
        g.setColour (Colour (0xffff3b2a).withAlpha (0.15f + 0.85f * lamp));
        g.fillEllipse (lc.x - 6, lc.y - 6, 12, 12);
        if (lamp > 0.05f) { g.setColour (Colour (0xffff3b2a).withAlpha (0.25f * lamp)); g.fillEllipse (lc.x - 14, lc.y - 14, 28, 28); }
        g.setColour (Colours::white.withAlpha (0.5f));
        g.setFont (FontOptions (10.0f, Font::bold).withKerningFactor (0.12f));
        g.drawText ("SAT", Rectangle<float> (lc.x + 10, lc.y - 8, 34, 16), Justification::centredLeft);
    }

private:
    struct Crack { std::vector<juce::Point<float>> pts; };
    struct Scratch { float x1, y1, x2, y2; };
    struct Dust { float x, y, r; };
    struct Ribbon { float pos, phase, len, bend, phase2; };

    DustyDeckProcessor& proc;
    juce::Random rnd;
    std::vector<Crack> cracks;
    std::vector<Scratch> scratches;
    std::vector<Dust> dust;
    std::vector<Ribbon> ribbons;
    float screwOffset[6] {};
    double lastT = 0.0;
    float t = 0.0f, angL = 0.0f, angR = 1.0f, shakeX = 0.0f, shakeY = 0.0f;

    static juce::Colour shellTop() { return juce::Colour (0xffeee4c8); }
    static juce::Colour shellBot() { return juce::Colour (0xffd2c49c); }

    void drawShell (juce::Graphics& g, float w) const
    {
        using namespace juce;
        auto r = Rectangle<float> (0, 0, W, H);
        g.setColour (Colours::black.withAlpha (0.45f));
        g.fillRoundedRectangle (r.translated (3.0f, 6.0f), 16.0f);
        g.setGradientFill (ColourGradient (shellTop().interpolatedWith (Colour (0xffc9a24a), w * 0.35f), 0, 0,
                                           shellBot().interpolatedWith (Colour (0xffa57a2e), w * 0.4f), 0, H, false));
        g.fillRoundedRectangle (r, 16.0f);
        g.setColour (Colours::black.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (0.5f), 16.0f, 1.5f);
        g.setColour (Colours::white.withAlpha (0.35f));
        g.drawRoundedRectangle (r.reduced (5.0f), 12.0f, 1.0f);
    }

    void drawLabel (juce::Graphics& g, float w) const
    {
        using namespace juce;
        const float lx = 26, ly = 20, lw = W - 52, lh = 138;
        g.saveState();
        g.addTransform (AffineTransform::rotation (w * 0.05f, lx + lw * 0.5f, ly + lh * 0.5f));

        auto label = Rectangle<float> (lx, ly, lw, lh);
        g.setColour (Colour (0xfff7f0dc).interpolatedWith (Colour (0xffd9c48a), w * 0.5f));
        g.fillRoundedRectangle (label, 6.0f);
        // stripes
        g.setColour (Colour (0xffe8843a)); g.fillRect (lx, ly, lw, 11.0f);
        g.setColour (Colour (0xffc2382a)); g.fillRect (lx, ly + 11, lw, 8.0f);
        g.setColour (Colour (0xff2f9a9a)); g.fillRect (lx, ly + 19, lw, 6.0f);
        // title
        g.setColour (Colour (0xff3a2a20));
        g.setFont (FontOptions (24.0f, Font::bold).withKerningFactor (0.12f));
        const float smear = jlimit (0.0f, 1.0f, (w - 0.55f) / 0.45f);
        if (smear > 0.0f)
        {
            g.setColour (Colour (0xff3a2a20).withAlpha (0.25f * smear));
            g.drawText ("DUSTY DECK", Rectangle<float> (lx + 12 + 2.5f * smear, ly + 30 + 1.5f * std::sin (t * 7.0f) * smear, lw - 24, 30), Justification::centredLeft);
            g.drawText ("DUSTY DECK", Rectangle<float> (lx + 12 - 2.0f * smear, ly + 30 - 1.0f * smear, lw - 24, 30), Justification::centredLeft);
            g.setColour (Colour (0xff3a2a20));
        }
        g.drawText ("DUSTY DECK", Rectangle<float> (lx + 12, ly + 30, lw - 24, 30), Justification::centredLeft);
        g.setFont (FontOptions (11.0f, Font::bold).withKerningFactor (0.18f));
        g.setColour (Colour (0xff3a2a20).withAlpha (0.65f));
        g.drawText ("SIDE A  -  90 MIN  -  HIGH BIAS", Rectangle<float> (lx + 12, ly + 60, lw - 24, 16), Justification::centredLeft);
        g.setColour (Colour (0xff3b6ea5).withAlpha (0.25f));
        g.drawHorizontalLine ((int) (ly + 84), lx + 12, lx + lw - 12);
        g.setColour (rust.withAlpha (0.75f));
        g.setFont (FontOptions (13.0f, Font::italic));
        g.drawText ("my favourite mix", Rectangle<float> (lx + lw - 160, ly + 36, 148, 20), Justification::centredRight);

        // peeling corner
        const float p = jlimit (0.0f, 1.0f, (w - 0.22f) / 0.78f) * 58.0f;
        if (p > 1.0f)
        {
            const float cx = lx + lw, cy = ly + lh;
            Path hole; hole.addTriangle (cx - p, cy, cx, cy, cx, cy - p);
            g.setColour (shellBot().darker (0.15f)); g.fillPath (hole);
            Path flap; flap.addTriangle (cx - p, cy, cx, cy - p, cx - p, cy - p);
            g.setColour (Colours::black.withAlpha (0.3f));
            g.fillPath (flap, AffineTransform::translation (1.5f, 2.0f));
            g.setColour (Colour (0xffe9dcb4));
            g.fillPath (flap);
            g.setColour (Colours::black.withAlpha (0.25f));
            g.drawLine (cx - p, cy, cx, cy - p, 1.0f);
        }
        g.restoreState();
    }

    void drawReel (juce::Graphics& g, juce::Point<float> c, float packR, float ang, float w, float phase) const
    {
        using namespace juce;
        c += Point<float> (std::sin (t * 13.0f + phase) * w * 2.6f, std::cos (t * 11.0f + phase) * w * 2.6f);
        g.setGradientFill (ColourGradient (Colour (0xff9a6d48), c.x, c.y, Colour (0xff4a2f1d), c.x + packR, c.y, true));
        g.fillEllipse (c.x - packR, c.y - packR, packR * 2, packR * 2);
        g.setColour (Colours::black.withAlpha (0.35f));
        for (float rr = 14.0f; rr < packR; rr += 3.0f) g.drawEllipse (c.x - rr, c.y - rr, rr * 2, rr * 2, 0.6f);
        g.setColour (Colours::white.withAlpha (0.12f));
        g.drawEllipse (c.x - packR + 1, c.y - packR + 1, packR * 2 - 2, packR * 2 - 2, 1.0f);
        const float hub = 12.0f;
        g.setColour (Colour (0xffeae4d2)); g.fillEllipse (c.x - hub, c.y - hub, hub * 2, hub * 2);
        g.setColour (Colour (0xff17110d)); g.fillEllipse (c.x - hub * 0.62f, c.y - hub * 0.62f, hub * 1.24f, hub * 1.24f);
        g.setColour (Colour (0xffeae4d2));
        for (int i = 0; i < 6; ++i)
        {
            const float a = ang + (float) i * MathConstants<float>::twoPi / 6.0f;
            Path tooth; tooth.addRectangle (-1.6f, -hub * 0.62f, 3.2f, hub * 0.34f);
            g.fillPath (tooth, AffineTransform::rotation (a).translated (c.x, c.y));
        }
    }

    void drawWindow (juce::Graphics& g, float w) const
    {
        using namespace juce;
        const auto win = Rectangle<float> (W * 0.5f - 120.0f, 94.0f, 240.0f, 56.0f);
        g.setColour (Colour (0xff120d0a));
        g.fillRoundedRectangle (win, 8.0f);
        g.saveState();
        g.reduceClipRegion (win.reduced (1.0f).toNearestInt());
        const float mix = 0.5f + 0.5f * std::sin (t * 0.05f);
        drawReel (g, { W * 0.5f - 78.0f, 122.0f }, 17.0f + 10.0f * mix, angL, w, 0.0f);
        drawReel (g, { W * 0.5f + 78.0f, 122.0f }, 17.0f + 10.0f * (1.0f - mix), angR, w, 2.0f);
        // glass sheen
        Path sheen; sheen.addQuadrilateral (win.getX() + 30, win.getY(), win.getX() + 80, win.getY(), win.getX() + 55, win.getBottom(), win.getX() + 5, win.getBottom());
        g.setColour (Colours::white.withAlpha (0.07f)); g.fillPath (sheen);
        g.restoreState();
        g.setColour (Colours::black.withAlpha (0.6f));
        g.drawRoundedRectangle (win, 8.0f, 2.0f);
    }

    void drawPlate (juce::Graphics& g, float w) const
    {
        using namespace juce;
        Path plate;
        plate.startNewSubPath (60, 176); plate.lineTo (W - 60, 176); plate.lineTo (W - 36, H - 10); plate.lineTo (36, H - 10); plate.closeSubPath();
        plate = plate.createPathWithRoundedCorners (8.0f);
        g.setGradientFill (ColourGradient (Colour (0xff4a4036), 0, 176, Colour (0xff211a14), 0, H, false));
        g.fillPath (plate);
        g.setColour (Colours::black.withAlpha (0.5f)); g.strokePath (plate, PathStrokeType (1.5f));
        // rollers + head slots
        g.setColour (Colour (0xff0f0b08));
        for (float x : { 92.0f, W - 92.0f }) g.fillEllipse (x - 10, 220 - 10, 20, 20);
        g.fillRoundedRectangle (W * 0.5f - 30, 226, 60, 13, 3.0f);
        g.fillRoundedRectangle (W * 0.5f - 88, 226, 20, 13, 3.0f);
        g.fillRoundedRectangle (W * 0.5f + 68, 226, 20, 13, 3.0f);
        g.setColour (Colour (0xffc9bda0)); g.fillEllipse (92 - 4.0f, 216.0f, 8, 8); g.fillEllipse (W - 92 - 4.0f, 216.0f, 8, 8);
        // tape strand across the bottom (sags as it wears)
        Path strand;
        const float sag = 2.0f + w * 14.0f + std::sin (t * 6.0f) * w * 3.0f;
        strand.startNewSubPath (92, 220); strand.quadraticTo (W * 0.5f, 220 + sag, W - 92, 220);
        g.setColour (Colour (0xff3a2619)); g.strokePath (strand, PathStrokeType (2.2f));
    }

    void drawRibbons (juce::Graphics& g, float w) const
    {
        using namespace juce;
        for (size_t i = 0; i < ribbons.size(); ++i)
        {
            const auto& rb = ribbons[i];
            const float thr = 0.28f + 0.085f * (float) i;
            const float a = jlimit (0.0f, 1.0f, (w - thr) / 0.08f);
            if (a <= 0.0f) continue;
            const float bx = W * 0.5f - 62.0f + rb.pos * 124.0f;
            const float len = (22.0f + w * 52.0f) * rb.len;
            const float sw = std::sin (t * (1.0f + 0.35f * (float) i) + rb.phase) * (4.0f + w * 12.0f);
            const float sw2 = std::sin (t * (1.7f + 0.2f * (float) i) + rb.phase2) * (3.0f + w * 9.0f);
            Path p;
            p.startNewSubPath (bx, H - 8.0f);
            p.cubicTo (bx + rb.bend * 30.0f + sw, H + len * 0.25f,
                       bx - rb.bend * 40.0f + sw2, H + len * 0.6f,
                       bx + rb.bend * 18.0f + sw * 0.6f, H + len);
            if (i % 2 == 0)   // a curl / loop at the end
                p.cubicTo (bx + rb.bend * 18.0f + 30.0f, H + len + 10.0f, bx + rb.bend * 18.0f - 28.0f, H + len - 22.0f, bx + rb.bend * 18.0f + 12.0f + sw2 * 0.3f, H + len - 4.0f);
            g.setColour (Colour (0xff1e130d).withAlpha (a));
            g.strokePath (p, PathStrokeType (4.6f, PathStrokeType::curved, PathStrokeType::rounded));
            g.setColour (Colour (0xff6b4a35).withAlpha (0.55f * a));
            g.strokePath (p, PathStrokeType (1.4f, PathStrokeType::curved, PathStrokeType::rounded), AffineTransform::translation (-0.9f, -0.6f));
        }
    }

    void drawScrews (juce::Graphics& g, float w) const
    {
        using namespace juce;
        const Point<float> pos[6] = { { 18, 18 }, { W - 18, 18 }, { 18, H - 18 }, { W - 18, H - 18 }, { W * 0.5f, 168 }, { W * 0.5f, 12 } };
        for (int i = 0; i < 6; ++i)
        {
            const auto c = pos[i];
            if (i == 3 && w > 0.9f)   // lost a screw
            {
                g.setColour (Colour (0xff1b1510)); g.fillEllipse (c.x - 4, c.y - 4, 8, 8);
                continue;
            }
            g.setGradientFill (ColourGradient (Colour (0xffe8e8e8), c.x - 3, c.y - 3, Colour (0xff7a7770), c.x + 4, c.y + 4, false));
            g.fillEllipse (c.x - 6.5f, c.y - 6.5f, 13, 13);
            g.setColour (Colours::black.withAlpha (0.5f)); g.drawEllipse (c.x - 6.5f, c.y - 6.5f, 13, 13, 1.0f);
            const float ang = 0.6f * (float) i + w * screwOffset[i] * 1.4f;
            g.setColour (Colour (0xff3b3833));
            g.drawLine (c.x + std::cos (ang) * 4.6f, c.y + std::sin (ang) * 4.6f, c.x - std::cos (ang) * 4.6f, c.y - std::sin (ang) * 4.6f, 1.8f);
        }
    }

    void drawDamage (juce::Graphics& g, float w) const
    {
        using namespace juce;
        // yellowing / grime over everything
        g.setColour (Colour (0xffb98a2a).withAlpha (w * 0.20f));
        g.fillRoundedRectangle (0, 0, W, H, 16.0f);
        g.setGradientFill (ColourGradient (Colours::transparentBlack, W * 0.5f, H * 0.5f, Colours::black.withAlpha (w * 0.35f), 0, 0, true));
        g.fillRoundedRectangle (0, 0, W, H, 16.0f);

        // scratches
        const int ns = (int) (w * (float) scratches.size());
        for (int i = 0; i < ns; ++i)
        {
            const auto& s = scratches[(size_t) i];
            g.setColour ((i % 2 ? Colours::white : Colours::black).withAlpha (0.10f + 0.22f * w));
            g.drawLine (s.x1, s.y1, s.x2, s.y2, 0.8f);
        }
        // dust
        const int nd = (int) (std::pow (w, 1.2f) * (float) dust.size());
        for (int i = 0; i < nd; ++i)
        {
            const auto& d = dust[(size_t) i];
            g.setColour ((i % 3 ? Colour (0xff3a2f24) : Colours::white).withAlpha (0.55f));
            g.fillEllipse (d.x, d.y, d.r, d.r);
        }
        // cracks grow with wear
        const float cw = jlimit (0.0f, 1.0f, (w - 0.42f) / 0.5f);
        const int nc = (int) std::ceil (cw * (float) cracks.size());
        for (int i = 0; i < nc; ++i)
        {
            const auto& c = cracks[(size_t) i];
            const float grow = jlimit (0.0f, 1.0f, cw * (float) cracks.size() - (float) i);
            const int segs = std::max (1, (int) (grow * (float) (c.pts.size() - 1)));
            Path p; p.startNewSubPath (c.pts[0]);
            for (int s = 1; s <= segs; ++s) p.lineTo (c.pts[(size_t) s]);
            g.setColour (Colours::white.withAlpha (0.35f)); g.strokePath (p, PathStrokeType (2.0f), AffineTransform::translation (0.7f, 0.7f));
            g.setColour (Colour (0xff1a120c)); g.strokePath (p, PathStrokeType (1.1f));
        }
    }
};

//==============================================================================
// Retro LED spectrum ("visual EQ") with the Bass/Treble curve drawn over it
struct LedSpectrum : public juce::Component, private juce::Timer
{
    explicit LedSpectrum (DustyDeckProcessor& p) : proc (p)
    {
        db.fill (-90.0f); peak.fill (-90.0f); hold.fill (0);
        startTimerHz (30);
    }
    ~LedSpectrum() override { stopTimer(); }

    static constexpr int bands = 24, segs = 16;
    static constexpr float dbTop = -6.0f, dbBottom = -66.0f;

    void timerCallback() override { analyse(); repaint(); }

    void analyse()
    {
        const uint32_t pos = proc.outTap.pos.load (std::memory_order_acquire);
        const bool active = pos != lastPos;
        lastPos = pos;
        if (! active)
            for (auto& v : db) v = std::max (-90.0f, v - 3.0f);
        else
        {
            proc.outTap.copyLatest (scratch.data(), deck::SimpleFft::N);
            fft.magnitudes (scratch.data(), mags.data());
            const int nb = deck::SimpleFft::N / 2;
            cum[0] = 0.0;
            for (int k = 0; k < nb; ++k)
            {
                const double a = (double) mags[(size_t) k] * 4.0 / deck::SimpleFft::N;
                cum[(size_t) k + 1] = cum[(size_t) k] + a * a / 1.5;
            }
            const double binHz = std::max (1.0, proc.getCurrentSampleRate()) / deck::SimpleFft::N;
            auto C = [&] (double idx)
            {
                idx = juce::jlimit (0.0, (double) nb, idx);
                const int i = (int) idx;
                return i >= nb ? cum[(size_t) nb] : cum[(size_t) i] + (cum[(size_t) i + 1] - cum[(size_t) i]) * (idx - i);
            };
            const double r = std::pow (16000.0 / 30.0, 1.0 / bands);
            for (int b = 0; b < bands; ++b)
            {
                const double lo = 30.0 * std::pow (r, b), hi = lo * r, fc = std::sqrt (lo * hi);
                const double power = C (hi / binHz) - C (lo / binHz);
                const float d = (float) (10.0 * std::log10 (std::max (power, 1.0e-12)) + 3.0 * std::log2 (fc / 1000.0));   // +3 dB/oct tilt
                db[(size_t) b] += (d - db[(size_t) b]) * (d > db[(size_t) b] ? 0.65f : 0.18f);
            }
        }
        for (int b = 0; b < bands; ++b)
        {
            if (db[(size_t) b] >= peak[(size_t) b]) { peak[(size_t) b] = db[(size_t) b]; hold[(size_t) b] = 24; }
            else if (hold[(size_t) b] > 0) --hold[(size_t) b];
            else peak[(size_t) b] = std::max (-90.0f, peak[(size_t) b] - 1.4f);
        }
    }

    static double shelfMag (const deck::Biquad& b, double w)
    {
        const std::complex<double> z1 = std::polar (1.0, -w), z2 = std::polar (1.0, -2.0 * w);
        return std::abs (((double) b.b0 + (double) b.b1 * z1 + (double) b.b2 * z2) / (1.0 + (double) b.a1 * z1 + (double) b.a2 * z2));
    }

    void paint (juce::Graphics& g) override
    {
        using namespace juce;
        auto b = getLocalBounds().toFloat();
        g.setGradientFill (ColourGradient (Colour (0xff15110e), 0, 0, Colour (0xff0b0907), 0, b.getBottom(), false));
        g.fillRoundedRectangle (b, 10.0f);
        g.setColour (Colours::white.withAlpha (0.08f)); g.drawRoundedRectangle (b.reduced (0.5f), 10.0f, 1.0f);

        g.setColour (cream.withAlpha (0.6f));
        g.setFont (FontOptions (10.5f, Font::bold).withKerningFactor (0.16f));
        g.drawText ("SPECTRUM", Rectangle<float> (16, 8, 120, 14), Justification::centredLeft);
        g.setColour (amber.withAlpha (0.9f));
        g.drawText ("TONE CURVE", Rectangle<float> (b.getRight() - 136, 8, 120, 14), Justification::centredRight);

        auto area = b.reduced (16.0f, 0.0f).withTrimmedTop (30.0f).withTrimmedBottom (28.0f);
        const float bw = area.getWidth() / bands;
        const float segH = (area.getHeight() - (segs - 1) * 2.0f) / segs;

        for (int i = 0; i < bands; ++i)
        {
            const float lit = jlimit (0.0f, 1.0f, (db[(size_t) i] - dbBottom) / (dbTop - dbBottom)) * segs;
            const float pk = jlimit (0.0f, 1.0f, (peak[(size_t) i] - dbBottom) / (dbTop - dbBottom)) * segs;
            const float x = area.getX() + bw * (float) i + 1.2f;
            for (int s = 0; s < segs; ++s)
            {
                const float y = area.getBottom() - (float) (s + 1) * segH - (float) s * 2.0f;
                const float f = (float) s / segs;
                const Colour col = f < 0.6f ? Colour (0xff5ee06d) : f < 0.84f ? Colour (0xffffc23d) : Colour (0xffff4d3a);
                const bool on = (float) s + 0.5f < lit;
                const bool isPeak = (int) pk == s + 1 && pk > 0.5f;
                auto seg = Rectangle<float> (x, y, bw - 2.4f, segH);
                g.setColour (col.withAlpha (on ? 0.95f : (isPeak ? 0.95f : 0.10f)));
                g.fillRoundedRectangle (seg, 1.5f);
                if (on && s + 1 >= (int) lit) { g.setColour (col.withAlpha (0.22f)); g.fillRoundedRectangle (seg.expanded (3.0f), 3.0f); }
            }
        }

        // frequency labels
        g.setColour (Colours::white.withAlpha (0.4f));
        g.setFont (FontOptions (9.5f));
        const double r = std::pow (16000.0 / 30.0, 1.0 / bands);
        for (double hz : { 50.0, 200.0, 1000.0, 5000.0, 15000.0 })
        {
            const float x = area.getX() + bw * (float) (std::log (hz / 30.0) / std::log (r));
            g.drawText (hz >= 1000.0 ? String ((int) (hz / 1000)) + "k" : String ((int) hz), Rectangle<float> (x - 15, area.getBottom() + 6, 30, 12), Justification::centred);
        }

        // tone curve (bass + treble shelves), +-12 dB around the middle
        deck::Biquad lo, hi;
        lo.set (deck::Biquad::Type::LowShelf, 48000.0, 120.0, 0.7071, proc.apvts.getRawParameterValue ("bass")->load());
        hi.set (deck::Biquad::Type::HighShelf, 48000.0, 6000.0, 0.7071, proc.apvts.getRawParameterValue ("treble")->load());
        Path curve;
        const float midY = area.getCentreY();
        for (int i = 0; i <= 120; ++i)
        {
            const double hz = 30.0 * std::pow (16000.0 / 30.0, (double) i / 120.0);
            const double wv = 2.0 * MathConstants<double>::pi * hz / 48000.0;
            const float dB = (float) (20.0 * std::log10 (std::max (1.0e-6, shelfMag (lo, wv) * shelfMag (hi, wv))));
            const float px = area.getX() + area.getWidth() * (float) i / 120.0f;
            const float py = midY - (area.getHeight() * 0.5f) * jlimit (-1.0f, 1.0f, dB / 14.0f);
            if (i == 0) curve.startNewSubPath (px, py); else curve.lineTo (px, py);
        }
        g.setColour (amber.withAlpha (0.22f)); g.strokePath (curve, PathStrokeType (6.0f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (cream); g.strokePath (curve, PathStrokeType (1.8f, PathStrokeType::curved, PathStrokeType::rounded));
        g.setColour (Colours::white.withAlpha (0.18f));
        g.drawHorizontalLine ((int) midY, area.getX(), area.getRight());
    }

private:
    DustyDeckProcessor& proc;
    deck::SimpleFft fft;
    std::vector<float> scratch = std::vector<float> ((size_t) deck::SimpleFft::N, 0.0f), mags = std::vector<float> ((size_t) deck::SimpleFft::N / 2, 0.0f);
    std::vector<double> cum = std::vector<double> ((size_t) deck::SimpleFft::N / 2 + 1, 0.0);
    std::array<float, bands> db, peak;
    std::array<int, bands> hold;
    uint32_t lastPos = 0;
};

//==============================================================================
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
        g.setColour (Colour (0xff0f0c0a)); g.fillRoundedRectangle (r, 6.0f);
        g.setColour (Colours::white.withAlpha (0.12f)); g.drawRoundedRectangle (r.reduced (0.5f), 6.0f, 1.0f);
        const char* names[3] = { "TAPE", "TUBE", "CRUNCH" };
        const float w = r.getWidth() / 3.0f;
        for (int i = 0; i < 3; ++i)
        {
            auto seg = Rectangle<float> (r.getX() + w * (float) i, r.getY(), w, r.getHeight()).reduced (3.0f);
            if (i == index) { g.setColour (rust); g.fillRoundedRectangle (seg, 4.0f); }
            g.setColour (i == index ? Colours::white : cream.withAlpha (0.6f));
            g.setFont (FontOptions (11.0f, Font::bold).withKerningFactor (0.12f));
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
class DustyDeckEditor : public juce::AudioProcessorEditor
{
public:
    explicit DustyDeckEditor (DustyDeckProcessor&);
    ~DustyDeckEditor() override { setLookAndFeel (nullptr); }
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    void addKnob (const juce::String& id, const juce::String& name);

    DustyDeckProcessor& proc;
    ui::DeckLook laf;
    ui::CassetteView cassette;
    ui::LedSpectrum spectrum;
    ui::TypeSelector typeSelector;
    juce::ComboBox presetBox;
    std::vector<std::unique_ptr<Knob>> knobs;
    juce::Rectangle<int> knobPanel;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DustyDeckEditor)
};
