#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include <vector>
#include "PluginProcessor.h"

namespace ui
{
const juce::Colour bg     { 0xff0d1016 };
const juce::Colour panel  { 0xff151a23 };
const juce::Colour line   { 0xff262d3a };
const juce::Colour text   { 0xffe6ebf2 };
const juce::Colour dim    { 0xff7d8799 };
const juce::Colour inCol  { 0xff5b7a9d };
const juce::Colour outCol { 0xff3fe0c5 };
const juce::Colour maxCol { 0xffff8a3d };   // MAX line / gain cut
const juce::Colour minCol { 0xff7be36a };   // MIN line / gain boost
}

class PlateauLook : public juce::LookAndFeel_V4
{
public:
    PlateauLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (14.0f); }
};

// Scrolling levels with three draggable lines (MAX, MIN, FLOOR) and a gain lane underneath.
class LiveDisplay : public juce::Component
{
public:
    explicit LiveDisplay (PlateauProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void pull();
    static constexpr float dbLo = -60.0f, dbHi = 0.0f, gainRange = 18.0f;
private:
    int laneH() const { return 74; }
    float mainH() const { return (float) getHeight() - (float) laneH(); }
    float yForDb (float db) const { return mainH() * (dbHi - db) / (dbHi - dbLo); }
    float dbForY (float y) const { return dbHi - (dbHi - dbLo) * y / mainH(); }
    int pickLine (float y) const;
    void setParam (const char* id, float v);
    float val (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    PlateauProcessor& proc;
    std::vector<PlateauProcessor::MeterFrame> hist;
    uint32_t lastPos = 0;
    int dragging = -1, hover = -1;       // 0 max, 1 min, 2 floor
    float windowSec = 5.0f;
};

// "Plateau" curve: hit level in -> hit level out
class CurveView : public juce::Component
{
public:
    explicit CurveView (PlateauProcessor&);
    void paint (juce::Graphics&) override;
private:
    PlateauProcessor& proc;
};

class PlateauEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PlateauEditor (PlateauProcessor&);
    ~PlateauEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    struct Knob { juce::Slider s; juce::Label name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const char* id, const char* label);

    PlateauProcessor& proc;
    PlateauLook look;
    LiveDisplay display;
    CurveView curve;
    juce::ComboBox presets;
    Knob kMin, kMax, kFloor, kStr, kBoost, kLook, kHold, kRel, kHpf, kLpf, kMix, kOut;
    float gainShown = 0.0f;
    juce::Rectangle<int> gainBox;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlateauEditor)
};
