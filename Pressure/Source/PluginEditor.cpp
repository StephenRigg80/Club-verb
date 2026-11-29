#include "PluginEditor.h"
using namespace juce;

// ---------------------------------------------------------------- look
PressLook::PressLook()
{
    setColour (ComboBox::backgroundColourId, ui::panel);
    setColour (ComboBox::textColourId, ui::text);
    setColour (ComboBox::outlineColourId, ui::line);
    setColour (ComboBox::arrowColourId, ui::dim);
    setColour (PopupMenu::backgroundColourId, ui::panel);
    setColour (PopupMenu::textColourId, ui::text);
    setColour (PopupMenu::highlightedBackgroundColourId, ui::line);
    setColour (PopupMenu::highlightedTextColourId, ui::accent);
    setColour (Label::textColourId, ui::text);
    setColour (Slider::textBoxTextColourId, ui::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
}

void PressLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (6.0f);
    const float d = jmin (b.getWidth(), b.getHeight()), r = d * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0;
    const float zeroPos = bipolar ? (float) s.valueToProportionOfLength (0.0) : 0.0f;
    const float angZero = a0 + zeroPos * (a1 - a0);

    g.setColour (ui::panel);
    g.fillEllipse (c.x - r, c.y - r, d, d);
    Path track; track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
    g.setColour (ui::line); g.strokePath (track, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    Path val; val.addCentredArc (c.x, c.y, r - 3, r - 3, 0, bipolar ? jmin (angZero, ang) : a0, bipolar ? jmax (angZero, ang) : ang, true);
    g.setColour (s.isEnabled() ? ui::accent : ui::dim); g.strokePath (val, PathStrokeType (3.5f, PathStrokeType::curved, PathStrokeType::rounded));
    // pointer
    const float ir = r - 11.0f;
    Line<float> ptr (c.getPointOnCircumference (ir * 0.35f, ang), c.getPointOnCircumference (ir, ang));
    g.setColour (ui::text); g.drawLine (ptr, 2.4f);
    g.setColour (s.isMouseOverOrDragging() ? ui::accent.withAlpha (0.5f) : ui::line);
    g.drawEllipse (c.x - ir - 2, c.y - ir - 2, (ir + 2) * 2, (ir + 2) * 2, 1.0f);
}

void PressLook::drawToggleButton (Graphics& g, ToggleButton& b, bool over, bool)
{
    auto r = b.getLocalBounds().toFloat().reduced (1.0f);
    const bool on = b.getToggleState();
    g.setColour (on ? ui::accent.withAlpha (0.18f) : ui::panel); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (on ? ui::accent : (over ? ui::dim : ui::line)); g.drawRoundedRectangle (r, 6.0f, 1.2f);
    g.setColour (on ? ui::accent : ui::dim); g.setFont (FontOptions (12.5f, Font::bold));
    g.drawText (b.getButtonText(), r, Justification::centred);
}

void PressLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (ui::panel); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (box.hasKeyboardFocus (false) ? ui::accent : ui::line); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    Path a; a.addTriangle ((float) w - 22, h * 0.42f, (float) w - 10, h * 0.42f, (float) w - 16, h * 0.62f);
    g.setColour (ui::dim); g.fillPath (a);
}

// ---------------------------------------------------------------- live display
LiveDisplay::LiveDisplay (PressureProcessor& p) : proc (p) { setMouseCursor (MouseCursor::UpDownResizeCursor); }

void LiveDisplay::pull()
{
    const uint32_t pos = proc.ringPos.load (std::memory_order_acquire);
    uint32_t n = pos - lastPos;
    if (n > PressureProcessor::ringSize / 2) { n = PressureProcessor::ringSize / 2; hist.clear(); }
    for (uint32_t i = 0; i < n; ++i)
        hist.push_back (proc.ring[(pos - n + i) & (PressureProcessor::ringSize - 1)]);
    lastPos = pos;
    const size_t maxFrames = (size_t) (windowSec * (float) proc.getCurrentSampleRate() / PressureProcessor::frameSamples) + 8;
    if (hist.size() > maxFrames) hist.erase (hist.begin(), hist.begin() + (long) (hist.size() - maxFrames));
}

void LiveDisplay::setThreshold (float db)
{
    if (auto* prm = proc.apvts.getParameter ("threshold"))
        prm->setValueNotifyingHost (prm->convertTo0to1 (jlimit (-60.0f, 0.0f, db)));
}
void LiveDisplay::mouseDown (const MouseEvent& e)
{
    dragging = true;
    if (auto* prm = proc.apvts.getParameter ("threshold")) prm->beginChangeGesture();
    setThreshold (dbForY ((float) e.y));
}
void LiveDisplay::mouseDrag (const MouseEvent& e) { setThreshold (dbForY ((float) e.y)); }
void LiveDisplay::mouseUp (const MouseEvent&)
{
    dragging = false;
    if (auto* prm = proc.apvts.getParameter ("threshold")) prm->endChangeGesture();
}
void LiveDisplay::mouseMove (const MouseEvent& e)
{
    const float ty = yForDb (*proc.apvts.getRawParameterValue ("threshold"));
    const bool h = std::abs ((float) e.y - ty) < 12.0f;
    if (h != hover) { hover = h; repaint(); }
}

void LiveDisplay::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float W = b.getWidth(), H = b.getHeight();
    g.setColour (ui::panel); g.fillRoundedRectangle (b, 10.0f);
    Graphics::ScopedSaveState ss (g);
    Path clip; clip.addRoundedRectangle (b, 10.0f); g.reduceClipRegion (clip);

    // grid
    g.setFont (FontOptions (11.0f));
    for (int db = -60; db <= 0; db += 12)
    {
        const float y = yForDb ((float) db);
        g.setColour (ui::line.withAlpha (0.7f)); g.drawHorizontalLine ((int) y, 0.0f, W);
        g.setColour (ui::dim); g.drawText (String (db), (int) W - 34, (int) y + 1, 30, 14, Justification::right);
    }
    for (int s = 1; s < (int) windowSec; ++s)
    {
        g.setColour (ui::line.withAlpha (0.35f));
        g.drawVerticalLine ((int) (W * (1.0f - (float) s / windowSec)), 0.0f, H);
    }

    const double fs = proc.getCurrentSampleRate();
    const float framesPerPx = (float) (windowSec * fs / PressureProcessor::frameSamples) / W;
    const int cols = (int) W;
    const int total = (int) hist.size();
    Path inArea, outLine, grArea;
    bool started = false;
    std::vector<float> inY ((size_t) cols, H), outY ((size_t) cols, H), grH ((size_t) cols, 0.0f);
    for (int x = 0; x < cols; ++x)
    {
        // column x covers frames [total - (cols-x)*fpp, total - (cols-x-1)*fpp)
        const float f0 = (float) total - (float) (cols - x) * framesPerPx, f1 = f0 + framesPerPx;
        const int i0 = jmax (0, (int) std::floor (f0)), i1 = jmin (total, (int) std::ceil (f1));
        if (i1 <= i0) continue;
        float mi = -100.0f, mo = -100.0f, mg = 0.0f;
        for (int i = i0; i < i1; ++i) { mi = jmax (mi, hist[(size_t) i].in); mo = jmax (mo, hist[(size_t) i].out); mg = jmin (mg, hist[(size_t) i].gr); }
        inY[(size_t) x] = yForDb (jmax (mi, dbLo)); outY[(size_t) x] = yForDb (jmax (mo, dbLo));
        grH[(size_t) x] = jmin (H, -mg / (dbHi - dbLo) * H * 1.6f);
    }
    inArea.startNewSubPath (0, H);
    for (int x = 0; x < cols; ++x)
    {
        inArea.lineTo ((float) x, inY[(size_t) x]);
        if (! started) { outLine.startNewSubPath ((float) x, outY[(size_t) x]); started = true; } else outLine.lineTo ((float) x, outY[(size_t) x]);
    }
    inArea.lineTo ((float) cols, H); inArea.closeSubPath();
    g.setGradientFill (ColourGradient (ui::inCol.withAlpha (0.55f), 0, 0, ui::inCol.withAlpha (0.12f), 0, H, false));
    g.fillPath (inArea);
    // gain reduction hanging from the top
    for (int x = 0; x < cols; ++x)
        if (grH[(size_t) x] > 0.3f)
        {
            g.setColour (ui::grCol.withAlpha (0.85f));
            g.fillRect ((float) x, 0.0f, 1.0f, grH[(size_t) x]);
        }
    g.setColour (ui::outCol); g.strokePath (outLine, PathStrokeType (1.6f, PathStrokeType::curved));

    // threshold
    const float thr = *proc.apvts.getRawParameterValue ("threshold");
    const float ty = yForDb (thr);
    const bool hot = hover || dragging;
    g.setColour (ui::text.withAlpha (hot ? 1.0f : 0.7f));
    const float dashes[] = { 6.0f, 4.0f };
    g.drawDashedLine (Line<float> (0, ty, W - 40, ty), dashes, 2, hot ? 2.0f : 1.2f);
    g.setColour (hot ? ui::accent : ui::text.withAlpha (0.85f));
    g.fillRoundedRectangle (W - 74, ty - 9, 40, 18, 5.0f);
    g.setColour (ui::bg); g.setFont (FontOptions (11.5f, Font::bold));
    g.drawText (String (thr, 1), Rectangle<float> (W - 74, ty - 9, 40, 18), Justification::centred);

    // legend
    g.setFont (FontOptions (11.5f, Font::bold));
    g.setColour (ui::bg.withAlpha (0.8f)); g.fillRoundedRectangle (6.0f, 6.0f, 330.0f, 24.0f, 6.0f);
    int lx = 14;
    auto leg = [&] (Colour c, const char* t) { g.setColour (c); g.fillRoundedRectangle ((float) lx, 13.0f, 10, 10, 2); g.setColour (ui::dim); g.drawText (t, lx + 15, 8, 84, 20, Justification::left); lx += 104; };
    leg (ui::inCol, "INPUT"); leg (ui::outCol, "OUTPUT"); leg (ui::grCol, "REDUCTION");
}

// ---------------------------------------------------------------- transfer curve
CurveView::CurveView (PressureProcessor& p) : proc (p) {}

void CurveView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (ui::panel); g.fillRoundedRectangle (b, 10.0f);
    auto r = b.reduced (16.0f, 18.0f);
    auto X = [&] (float db) { return r.getX() + (db + 60.0f) / 60.0f * r.getWidth(); };
    auto Y = [&] (float db) { return r.getBottom() - (db + 60.0f) / 60.0f * r.getHeight(); };
    g.setColour (ui::line.withAlpha (0.8f));
    for (int d = -60; d <= 0; d += 12) { g.drawVerticalLine ((int) X ((float) d), r.getY(), r.getBottom()); g.drawHorizontalLine ((int) Y ((float) d), r.getX(), r.getRight()); }
    g.setColour (ui::dim.withAlpha (0.5f)); g.drawLine (X (-60), Y (-60), X (0), Y (0), 1.0f);

    const float thr = *proc.apvts.getRawParameterValue ("threshold"), ratio = *proc.apvts.getRawParameterValue ("ratio"), knee = *proc.apvts.getRawParameterValue ("knee");
    const float mk = *proc.apvts.getRawParameterValue ("makeup") + (*proc.apvts.getRawParameterValue ("auto") > 0.5f ? -0.5f * thr * (1.0f - 1.0f / jmax (1.0f, ratio)) : 0.0f);
    Path curve; bool first = true;
    for (float in = -60.0f; in <= 0.0f; in += 0.5f)
    {
        const float out = jlimit (-60.0f, 0.0f, in + comp::computeGrDb (in, thr, ratio, knee) + mk);
        if (first) { curve.startNewSubPath (X (in), Y (out)); first = false; } else curve.lineTo (X (in), Y (out));
    }
    g.setColour (ui::accent); g.strokePath (curve, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
    // threshold tick
    g.setColour (ui::text.withAlpha (0.6f)); g.drawVerticalLine ((int) X (thr), Y (0), Y (-60));
    // live dot
    if (liveIn > -60.0f)
    {
        const float out = jlimit (-60.0f, 0.0f, liveIn + liveGr + mk);
        g.setColour (ui::grCol.withAlpha (0.35f)); g.fillEllipse (X (liveIn) - 9, Y (out) - 9, 18, 18);
        g.setColour (ui::grCol); g.fillEllipse (X (liveIn) - 4.5f, Y (out) - 4.5f, 9, 9);
    }
    g.setColour (ui::dim); g.setFont (FontOptions (11.0f));
    g.drawText ("IN dB", Rectangle<float> (r.getRight() - 50, r.getBottom() + 2, 50, 14), Justification::right);
    g.drawText ("OUT", Rectangle<float> (r.getX(), r.getY() - 16, 40, 14), Justification::left);
}

// ---------------------------------------------------------------- style bar
StyleBar::StyleBar (AudioProcessorValueTreeState& a) : apvts (a) {}
void StyleBar::paint (Graphics& g)
{
    const int sel = (int) (*apvts.getRawParameterValue ("style") + 0.5f);
    const char* names[] = { "CLEAN", "GLUE", "VINTAGE" };
    const float w = (float) getWidth() / 3.0f;
    g.setColour (ui::panel); g.fillRoundedRectangle (getLocalBounds().toFloat(), 8.0f);
    for (int i = 0; i < 3; ++i)
    {
        auto r = Rectangle<float> (w * (float) i, 0, w, (float) getHeight()).reduced (3.0f);
        if (i == sel) { g.setColour (ui::accent.withAlpha (0.18f)); g.fillRoundedRectangle (r, 6.0f); g.setColour (ui::accent); g.drawRoundedRectangle (r, 6.0f, 1.2f); }
        g.setColour (i == sel ? ui::accent : ui::dim); g.setFont (FontOptions (12.5f, Font::bold));
        g.drawText (names[i], r, Justification::centred);
    }
}
void StyleBar::mouseDown (const MouseEvent& e)
{
    const int i = jlimit (0, 2, (int) (e.position.x / ((float) getWidth() / 3.0f)));
    if (auto* p = apvts.getParameter ("style")) { p->beginChangeGesture(); p->setValueNotifyingHost (p->convertTo0to1 ((float) i)); p->endChangeGesture(); }
    repaint();
}

// ---------------------------------------------------------------- editor
void PressureEditor::addKnob (Knob& k, const char* id, const char* label)
{
    k.s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (Slider::TextBoxBelow, false, 90, 20);
    k.s.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    k.s.setLookAndFeel (&look);
    k.s.setDoubleClickReturnValue (true, proc.apvts.getParameter (id)->convertFrom0to1 (proc.apvts.getParameter (id)->getDefaultValue()));
    k.name.setText (label, dontSendNotification);
    k.name.setJustificationType (Justification::centred);
    k.name.setFont (FontOptions (11.5f, Font::bold));
    k.name.setColour (Label::textColourId, ui::dim);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name);
    k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
}

PressureEditor::PressureEditor (PressureProcessor& p)
    : AudioProcessorEditor (&p), proc (p), display (p), curve (p), styleBar (p.apvts)
{
    setLookAndFeel (&look);
    setSize (980, 590);
    addAndMakeVisible (display); addAndMakeVisible (curve); addAndMakeVisible (styleBar);
    addKnob (kThr, "threshold", "THRESHOLD"); addKnob (kRatio, "ratio", "RATIO"); addKnob (kKnee, "knee", "KNEE");
    addKnob (kAtt, "attack", "ATTACK");      addKnob (kRel, "release", "RELEASE"); addKnob (kLook, "lookahead", "LOOKAHEAD");
    addKnob (kHpf, "hpf", "SIDECHAIN HPF");  addKnob (kMix, "mix", "MIX");         addKnob (kMake, "makeup", "MAKEUP");
    addAndMakeVisible (autoBtn);
    autoAtt = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, "auto", autoBtn);

    String lastGroup; int id = 1;
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        const auto& pr = comp::presets()[(size_t) i];
        if (lastGroup != pr.group) { if (lastGroup.isNotEmpty()) presets.getRootMenu()->addSeparator(); presets.getRootMenu()->addSectionHeader (pr.group); lastGroup = pr.group; }
        presets.addItem (pr.name, id++);
    }
    presets.setTextWhenNothingSelected ("Presets");
    presets.onChange = [this] { proc.setCurrentProgram (presets.getSelectedId() - 1); };
    addAndMakeVisible (presets);
    startTimerHz (30);
}

PressureEditor::~PressureEditor()
{
    for (auto* k : { &kThr, &kRatio, &kKnee, &kAtt, &kRel, &kLook, &kHpf, &kMix, &kMake }) k->s.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void PressureEditor::timerCallback()
{
    display.pull();
    curve.setLive (proc.liveInDb.load(), proc.liveGrDb.load());
    const float gr = proc.liveGrDb.load();
    grShown += (gr - grShown) * 0.4f;
    display.repaint(); curve.repaint(); repaint (grBox);
    styleBar.repaint();
}

void PressureEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setColour (ui::text); g.setFont (FontOptions (26.0f, Font::bold));
    g.drawText ("PRESSURE", 24, 14, 200, 34, Justification::left);
    g.setColour (ui::accent); g.fillRoundedRectangle (24, 50, 36, 3, 1.5f);
    // GR readout
    g.setColour (ui::panel); g.fillRoundedRectangle (grBox.toFloat(), 8.0f);
    g.setColour (ui::dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("GAIN REDUCTION", grBox.withHeight (18).translated (0, 4), Justification::centred);
    g.setColour (grShown < -0.05f ? ui::grCol : ui::dim); g.setFont (FontOptions (24.0f, Font::bold));
    g.drawText (String (grShown, 1) + " dB", grBox.withTrimmedTop (18), Justification::centred);
}

void PressureEditor::resized()
{
    auto r = getLocalBounds().reduced (20, 14);
    auto top = r.removeFromTop (44);
    presets.setBounds (top.removeFromRight (210).reduced (0, 6));
    top.removeFromRight (12);
    styleBar.setBounds (top.removeFromRight (270).reduced (0, 4));
    top.removeFromRight (12);
    grBox = top.removeFromRight (170).reduced (0, 0);
    r.removeFromTop (10);
    auto main = r.removeFromTop (330);
    curve.setBounds (main.removeFromRight (300));
    main.removeFromRight (12);
    display.setBounds (main);
    r.removeFromTop (14);
    auto row = r;
    const int n = 9;
    const int kw = (row.getWidth() - 84) / n;
    for (auto* k : { &kThr, &kRatio, &kKnee, &kAtt, &kRel, &kLook, &kHpf, &kMix, &kMake })
    {
        auto cell = row.removeFromLeft (kw);
        k->name.setBounds (cell.removeFromTop (16));
        k->s.setBounds (cell);
    }
    autoBtn.setBounds (row.withSizeKeepingCentre (70, 28).translated (6, -22));
}
