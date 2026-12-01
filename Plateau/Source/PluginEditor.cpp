#include "PluginEditor.h"
using namespace juce;

// ---------------------------------------------------------------- look
PlateauLook::PlateauLook()
{
    setColour (ComboBox::backgroundColourId, ui::panel); setColour (ComboBox::textColourId, ui::text);
    setColour (ComboBox::outlineColourId, ui::line);     setColour (ComboBox::arrowColourId, ui::dim);
    setColour (PopupMenu::backgroundColourId, ui::panel); setColour (PopupMenu::textColourId, ui::text);
    setColour (PopupMenu::highlightedBackgroundColourId, ui::line); setColour (PopupMenu::highlightedTextColourId, ui::outCol);
    setColour (Label::textColourId, ui::text); setColour (Slider::textBoxTextColourId, ui::text);
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
}

void PlateauLook::drawRotarySlider (Graphics& g, int x, int y, int w, int h, float pos, float a0, float a1, Slider& s)
{
    auto b = Rectangle<float> ((float) x, (float) y, (float) w, (float) h).reduced (5.0f);
    const float d = jmin (b.getWidth(), b.getHeight()), r = d * 0.5f;
    const auto c = b.getCentre();
    const float ang = a0 + pos * (a1 - a0);
    const bool bipolar = s.getMinimum() < 0.0 && s.getMaximum() > 0.0 && s.getMinimum() > -20.0;
    const float angZero = a0 + (bipolar ? (float) s.valueToProportionOfLength (0.0) : 0.0f) * (a1 - a0);
    Colour accent = ui::outCol;
    if (s.getName() == "max") accent = ui::maxCol; else if (s.getName() == "min") accent = ui::minCol;
    g.setColour (ui::panel); g.fillEllipse (c.x - r, c.y - r, d, d);
    Path track; track.addCentredArc (c.x, c.y, r - 3, r - 3, 0, a0, a1, true);
    g.setColour (ui::line); g.strokePath (track, PathStrokeType (3.2f, PathStrokeType::curved, PathStrokeType::rounded));
    Path val; val.addCentredArc (c.x, c.y, r - 3, r - 3, 0, bipolar ? jmin (angZero, ang) : a0, bipolar ? jmax (angZero, ang) : ang, true);
    g.setColour (accent); g.strokePath (val, PathStrokeType (3.2f, PathStrokeType::curved, PathStrokeType::rounded));
    const float ir = r - 10.0f;
    g.setColour (ui::text); g.drawLine (Line<float> (c.getPointOnCircumference (ir * 0.35f, ang), c.getPointOnCircumference (ir, ang)), 2.2f);
    g.setColour (s.isMouseOverOrDragging() ? accent.withAlpha (0.5f) : ui::line);
    g.drawEllipse (c.x - ir - 2, c.y - ir - 2, (ir + 2) * 2, (ir + 2) * 2, 1.0f);
}

void PlateauLook::drawComboBox (Graphics& g, int w, int h, bool, int, int, int, int, ComboBox& box)
{
    auto r = Rectangle<float> (0, 0, (float) w, (float) h).reduced (0.5f);
    g.setColour (ui::panel); g.fillRoundedRectangle (r, 6.0f);
    g.setColour (box.hasKeyboardFocus (false) ? ui::outCol : ui::line); g.drawRoundedRectangle (r, 6.0f, 1.0f);
    Path a; a.addTriangle ((float) w - 22.0f, (float) h * 0.42f, (float) w - 10.0f, (float) h * 0.42f, (float) w - 16.0f, (float) h * 0.62f);
    g.setColour (ui::dim); g.fillPath (a);
}

// ---------------------------------------------------------------- live display
LiveDisplay::LiveDisplay (PlateauProcessor& p) : proc (p) {}

void LiveDisplay::pull()
{
    const uint32_t pos = proc.ringPos.load (std::memory_order_acquire);
    uint32_t n = pos - lastPos;
    if (n > PlateauProcessor::ringSize / 2) { n = PlateauProcessor::ringSize / 2; hist.clear(); }
    for (uint32_t i = 0; i < n; ++i) hist.push_back (proc.ring[(pos - n + i) & (PlateauProcessor::ringSize - 1)]);
    lastPos = pos;
    const size_t maxFrames = (size_t) (windowSec * (float) proc.getCurrentSampleRate() / PlateauProcessor::frameSamples) + 8;
    if (hist.size() > maxFrames) hist.erase (hist.begin(), hist.begin() + (long) (hist.size() - maxFrames));
}

void LiveDisplay::setParam (const char* id, float v)
{
    if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (p->convertTo0to1 (v));
}

int LiveDisplay::pickLine (float y) const
{
    if (y > mainH()) return -1;
    const char* ids[3] = { "max", "min", "floor" };
    int best = -1; float bestD = 13.0f;
    for (int i = 0; i < 3; ++i) { const float d = std::abs (y - yForDb (val (ids[i]))); if (d < bestD) { bestD = d; best = i; } }
    return best;
}

void LiveDisplay::mouseMove (const MouseEvent& e)
{
    const int h = pickLine ((float) e.y);
    setMouseCursor (h >= 0 ? MouseCursor::UpDownResizeCursor : MouseCursor::NormalCursor);
    if (h != hover) { hover = h; repaint(); }
}
void LiveDisplay::mouseDown (const MouseEvent& e)
{
    dragging = pickLine ((float) e.y);
    if (dragging < 0) return;
    for (auto* id : { "max", "min", "floor" }) if (auto* q = proc.apvts.getParameter (id)) q->beginChangeGesture();
    mouseDrag (e);
}
void LiveDisplay::mouseDrag (const MouseEvent& e)
{
    if (dragging < 0) return;
    const float db = std::round (jlimit (dbLo, dbHi, dbForY ((float) e.y)) * 10.0f) / 10.0f;
    float mx = val ("max"), mn = val ("min");
    if (dragging == 0) { mx = db; if (mn > mx) mn = mx; setParam ("max", mx); setParam ("min", mn); }
    else if (dragging == 1) { mn = db; if (mx < mn) mx = mn; setParam ("min", mn); setParam ("max", mx); }
    else setParam ("floor", jlimit (-60.0f, -20.0f, db));
}
void LiveDisplay::mouseUp (const MouseEvent&)
{
    if (dragging >= 0) for (auto* id : { "max", "min", "floor" }) if (auto* q = proc.apvts.getParameter (id)) q->endChangeGesture();
    dragging = -1;
}

void LiveDisplay::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();
    const float W = b.getWidth(), H = b.getHeight(), MH = mainH();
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
    for (int s = 1; s < (int) windowSec; ++s) { g.setColour (ui::line.withAlpha (0.35f)); g.drawVerticalLine ((int) (W * (1.0f - (float) s / windowSec)), 0.0f, H); }

    // target band between MIN and MAX
    const float maxDb = val ("max"), minDb = jmin (val ("min"), maxDb), floorDb = val ("floor");
    const float yMax = yForDb (maxDb), yMin = yForDb (minDb), yFloor = yForDb (floorDb);
    g.setColour (ui::outCol.withAlpha (0.10f)); g.fillRect (0.0f, yMax, W, jmax (1.0f, yMin - yMax));

    // history
    const double fs = proc.getCurrentSampleRate();
    const float framesPerPx = (float) (windowSec * fs / PlateauProcessor::frameSamples) / W;
    const int cols = (int) W, total = (int) hist.size();
    std::vector<float> inY ((size_t) cols, MH), outY ((size_t) cols, MH), gn ((size_t) cols, 0.0f);
    for (int x = 0; x < cols; ++x)
    {
        const float f0 = (float) total - (float) (cols - x) * framesPerPx, f1 = f0 + framesPerPx;
        const int i0 = jmax (0, (int) std::floor (f0)), i1 = jmin (total, (int) std::ceil (f1));
        if (i1 <= i0) continue;
        float mi = -100.0f, mo = -100.0f, mg = 0.0f;
        for (int i = i0; i < i1; ++i) { mi = jmax (mi, hist[(size_t) i].in); mo = jmax (mo, hist[(size_t) i].out); if (std::abs (hist[(size_t) i].gain) > std::abs (mg)) mg = hist[(size_t) i].gain; }
        inY[(size_t) x] = yForDb (jmax (mi, dbLo)); outY[(size_t) x] = yForDb (jmax (mo, dbLo)); gn[(size_t) x] = mg;
    }
    Path inArea, outLine; inArea.startNewSubPath (0, MH);
    for (int x = 0; x < cols; ++x)
    {
        inArea.lineTo ((float) x, inY[(size_t) x]);
        if (x == 0) outLine.startNewSubPath (0, outY[0]); else outLine.lineTo ((float) x, outY[(size_t) x]);
    }
    inArea.lineTo ((float) cols, MH); inArea.closeSubPath();
    g.setGradientFill (ColourGradient (ui::inCol.withAlpha (0.55f), 0, 0, ui::inCol.withAlpha (0.10f), 0, MH, false));
    g.fillPath (inArea);
    g.setColour (ui::outCol); g.strokePath (outLine, PathStrokeType (1.6f, PathStrokeType::curved));

    // gain lane
    const float ly = MH;
    g.setColour (ui::bg.withAlpha (0.55f)); g.fillRect (0.0f, ly, W, (float) laneH());
    g.setColour (ui::line); g.drawHorizontalLine ((int) ly, 0.0f, W);
    const float mid = ly + (float) laneH() * 0.5f, half = (float) laneH() * 0.5f - 6.0f;
    g.setColour (ui::line.withAlpha (0.9f)); g.drawHorizontalLine ((int) mid, 0.0f, W);
    for (int x = 0; x < cols; ++x)
    {
        const float gv = jlimit (-gainRange, gainRange, gn[(size_t) x]);
        if (std::abs (gv) < 0.1f) continue;
        const float hgt = std::abs (gv) / gainRange * half;
        g.setColour ((gv > 0 ? ui::minCol : ui::maxCol).withAlpha (0.9f));
        if (gv > 0) g.fillRect ((float) x, mid - hgt, 1.0f, hgt); else g.fillRect ((float) x, mid, 1.0f, hgt);
    }
    g.setColour (ui::dim); g.setFont (FontOptions (10.5f, Font::bold));
    g.drawText ("BOOST", 10, (int) ly + 3, 60, 12, Justification::left);
    g.drawText ("CUT", 10, (int) (ly + (float) laneH()) - 15, 60, 12, Justification::left);

    // the three lines (drawn last, on top)
    auto drawLine = [&] (float y, Colour c, const char* label, float db, bool hot, bool dashed)
    {
        g.setColour (c.withAlpha (hot ? 1.0f : 0.8f));
        if (dashed) { const float dsh[] = { 5.0f, 4.0f }; g.drawDashedLine (Line<float> (0, y, W - 118, y), dsh, 2, hot ? 2.0f : 1.2f); }
        else g.drawLine (0, y, W - 118, y, hot ? 2.6f : 1.8f);
        g.fillRoundedRectangle (W - 112, y - 9, 78, 18, 5.0f);
        g.setColour (ui::bg); g.setFont (FontOptions (11.0f, Font::bold));
        g.drawText (String (label) + " " + String (db, 1), Rectangle<float> (W - 112, y - 9, 78, 18), Justification::centred);
    };
    drawLine (yFloor, ui::dim, "FLOOR", floorDb, hover == 2 || dragging == 2, true);
    drawLine (yMin, ui::minCol, "MIN", minDb, hover == 1 || dragging == 1, false);
    drawLine (yMax, ui::maxCol, "MAX", maxDb, hover == 0 || dragging == 0, false);

    // legend
    g.setColour (ui::bg.withAlpha (0.8f)); g.fillRoundedRectangle (6.0f, 6.0f, 200.0f, 24.0f, 6.0f);
    g.setFont (FontOptions (11.5f, Font::bold));
    int lx = 14;
    auto leg = [&] (Colour c, const char* t) { g.setColour (c); g.fillRoundedRectangle ((float) lx, 13.0f, 10, 10, 2); g.setColour (ui::dim); g.drawText (t, lx + 15, 8, 70, 20, Justification::left); lx += 92; };
    leg (ui::inCol, "INPUT"); leg (ui::outCol, "OUTPUT");
}

// ---------------------------------------------------------------- plateau curve
CurveView::CurveView (PlateauProcessor& p) : proc (p) {}

void CurveView::paint (Graphics& g)
{
    auto b = getLocalBounds().toFloat();
    g.setColour (ui::panel); g.fillRoundedRectangle (b, 10.0f);
    auto r = b.reduced (16.0f, 20.0f);
    auto X = [&] (float db) { return r.getX() + (db + 60.0f) / 60.0f * r.getWidth(); };
    auto Y = [&] (float db) { return r.getBottom() - (db + 60.0f) / 60.0f * r.getHeight(); };
    g.setColour (ui::line.withAlpha (0.8f));
    for (int d = -60; d <= 0; d += 12) { g.drawVerticalLine ((int) X ((float) d), r.getY(), r.getBottom()); g.drawHorizontalLine ((int) Y ((float) d), r.getX(), r.getRight()); }
    g.setColour (ui::dim.withAlpha (0.5f)); g.drawLine (X (-60), Y (-60), X (0), Y (0), 1.0f);

    auto v = [&] (const char* id) { return proc.apvts.getRawParameterValue (id)->load(); };
    const float mn = v ("min"), mx = v ("max"), fl = v ("floor"), st = v ("strength"), bo = v ("boost");
    Path curve; bool first = true;
    for (float in = -60.0f; in <= 0.0f; in += 0.25f)
    {
        const float out = jlimit (-60.0f, 0.0f, in + lvl::hitGainDb (in, mn, mx, fl, bo, st));
        if (first) { curve.startNewSubPath (X (in), Y (out)); first = false; } else curve.lineTo (X (in), Y (out));
    }
    g.setColour (ui::outCol); g.strokePath (curve, PathStrokeType (2.2f, PathStrokeType::curved, PathStrokeType::rounded));
    // MIN / MAX guide lines on the OUT axis
    g.setColour (ui::minCol.withAlpha (0.55f)); g.drawHorizontalLine ((int) Y (jmin (mn, mx)), r.getX(), r.getRight());
    g.setColour (ui::maxCol.withAlpha (0.55f)); g.drawHorizontalLine ((int) Y (mx), r.getX(), r.getRight());

    const float hit = proc.liveHitDb.load();
    if (hit > -60.0f)
    {
        const float out = jlimit (-60.0f, 0.0f, hit + lvl::hitGainDb (hit, mn, mx, fl, bo, st));
        g.setColour (ui::maxCol.withAlpha (0.35f)); g.fillEllipse (X (hit) - 9, Y (out) - 9, 18, 18);
        g.setColour (ui::maxCol); g.fillEllipse (X (hit) - 4.5f, Y (out) - 4.5f, 9, 9);
    }
    g.setColour (ui::dim); g.setFont (FontOptions (11.0f));
    g.drawText ("HIT IN dB", Rectangle<float> (r.getRight() - 70, r.getBottom() + 3, 70, 14), Justification::right);
    g.drawText ("HIT OUT", Rectangle<float> (r.getX(), r.getY() - 17, 60, 14), Justification::left);
}

// ---------------------------------------------------------------- editor
void PlateauEditor::addKnob (Knob& k, const char* id, const char* label)
{
    k.s.setName (id);
    k.s.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k.s.setTextBoxStyle (Slider::TextBoxBelow, false, 76, 20);
    k.s.setRotaryParameters (MathConstants<float>::pi * 1.2f, MathConstants<float>::pi * 2.8f, true);
    k.s.setLookAndFeel (&look);
    auto* prm = proc.apvts.getParameter (id);
    k.s.setDoubleClickReturnValue (true, prm->convertFrom0to1 (prm->getDefaultValue()));
    k.name.setText (label, dontSendNotification); k.name.setJustificationType (Justification::centred);
    k.name.setFont (FontOptions (10.5f, Font::bold)); k.name.setColour (Label::textColourId, ui::dim);
    addAndMakeVisible (k.s); addAndMakeVisible (k.name);
    k.att = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k.s);
}

PlateauEditor::PlateauEditor (PlateauProcessor& p) : AudioProcessorEditor (&p), proc (p), display (p), curve (p)
{
    setLookAndFeel (&look);
    setSize (1020, 600);
    addAndMakeVisible (display); addAndMakeVisible (curve);
    addKnob (kMin, "min", "MIN");        addKnob (kMax, "max", "MAX");        addKnob (kFloor, "floor", "FLOOR");
    addKnob (kStr, "strength", "STRENGTH"); addKnob (kBoost, "boost", "MAX BOOST"); addKnob (kLook, "lookahead", "LOOKAHEAD");
    addKnob (kHold, "hold", "HIT LENGTH"); addKnob (kRel, "release", "RELEASE"); addKnob (kHpf, "hpf", "DETECT HPF");
    addKnob (kLpf, "lpf", "DETECT LPF");  addKnob (kMix, "mix", "MIX");        addKnob (kOut, "output", "OUTPUT");

    String lastGroup; int id = 1;
    for (int i = 0; i < p.getNumPrograms(); ++i)
    {
        const auto& pr = lvl::presets()[(size_t) i];
        if (lastGroup != pr.group) { if (lastGroup.isNotEmpty()) presets.getRootMenu()->addSeparator(); presets.getRootMenu()->addSectionHeader (pr.group); lastGroup = pr.group; }
        presets.addItem (pr.name, id++);
    }
    presets.setTextWhenNothingSelected ("Presets");
    presets.onChange = [this] { proc.setCurrentProgram (presets.getSelectedId() - 1); };
    addAndMakeVisible (presets);
    startTimerHz (30);
}

PlateauEditor::~PlateauEditor()
{
    for (auto* k : { &kMin, &kMax, &kFloor, &kStr, &kBoost, &kLook, &kHold, &kRel, &kHpf, &kLpf, &kMix, &kOut }) k->s.setLookAndFeel (nullptr);
    setLookAndFeel (nullptr);
}

void PlateauEditor::timerCallback()
{
    display.pull();
    gainShown += (proc.liveGainDb.load() - gainShown) * 0.4f;
    display.repaint(); curve.repaint(); repaint (gainBox);
}

void PlateauEditor::paint (Graphics& g)
{
    g.fillAll (ui::bg);
    g.setColour (ui::text); g.setFont (FontOptions (26.0f, Font::bold));
    g.drawText ("PLATEAU", 24, 14, 200, 34, Justification::left);
    g.setColour (ui::outCol); g.fillRoundedRectangle (24, 50, 36, 3, 1.5f);
    g.setColour (ui::dim); g.setFont (FontOptions (12.0f));
    g.drawText ("hits quieter than MIN are lifted, hits louder than MAX are pulled down", 150, 22, 420, 20, Justification::left);
    g.setColour (ui::panel); g.fillRoundedRectangle (gainBox.toFloat(), 8.0f);
    g.setColour (ui::dim); g.setFont (FontOptions (11.0f, Font::bold));
    g.drawText ("HIT GAIN", gainBox.withHeight (18).translated (0, 4), Justification::centred);
    const bool up = gainShown > 0.05f, dn = gainShown < -0.05f;
    g.setColour (up ? ui::minCol : dn ? ui::maxCol : ui::dim); g.setFont (FontOptions (24.0f, Font::bold));
    g.drawText ((up ? "+" : "") + String (gainShown, 1) + " dB", gainBox.withTrimmedTop (18), Justification::centred);
}

void PlateauEditor::resized()
{
    auto r = getLocalBounds().reduced (20, 14);
    auto top = r.removeFromTop (44);
    presets.setBounds (top.removeFromRight (210).reduced (0, 6));
    top.removeFromRight (12);
    gainBox = top.removeFromRight (170);
    r.removeFromTop (10);
    auto main = r.removeFromTop (350);
    curve.setBounds (main.removeFromRight (300));
    main.removeFromRight (12);
    display.setBounds (main);
    r.removeFromTop (12);
    const int n = 12, kw = r.getWidth() / n;
    for (auto* k : { &kMin, &kMax, &kFloor, &kStr, &kBoost, &kLook, &kHold, &kRel, &kHpf, &kLpf, &kMix, &kOut })
    {
        auto cell = r.removeFromLeft (kw);
        k->name.setBounds (cell.removeFromTop (16));
        k->s.setBounds (cell);
    }
}
