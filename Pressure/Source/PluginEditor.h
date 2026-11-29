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
const juce::Colour grCol  { 0xffff8a3d };
const juce::Colour accent { 0xff3fe0c5 };
}

class PressLook : public juce::LookAndFeel_V4
{
public:
    PressLook();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos, float a0, float a1, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool, bool) override;
    void drawComboBox (juce::Graphics&, int, int, bool, int, int, int, int, juce::ComboBox&) override;
    juce::Font getComboBoxFont (juce::ComboBox&) override { return juce::FontOptions (14.0f); }
};

// Scrolling display: input level (area), output level (line), gain reduction (hanging bars). Threshold is draggable.
class LiveDisplay : public juce::Component
{
public:
    LiveDisplay (PressureProcessor&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void pull();   // fetch new frames from the audio thread
    static constexpr float dbLo = -60.0f, dbHi = 0.0f;
private:
    float yForDb (float db) const { return (float) getHeight() * (dbHi - db) / (dbHi - dbLo); }
    float dbForY (float y) const { return dbHi - (dbHi - dbLo) * y / (float) getHeight(); }
    void setThreshold (float db);
    PressureProcessor& proc;
    std::vector<PressureProcessor::MeterFrame> hist;   // newest at the back
    uint32_t lastPos = 0;
    bool dragging = false, hover = false;
    float windowSec = 5.0f;
};

// Transfer curve (in vs out) with a live dot
class CurveView : public juce::Component
{
public:
    explicit CurveView (PressureProcessor&);
    void paint (juce::Graphics&) override;
    void setLive (float inDb, float grDb) { liveIn = inDb; liveGr = grDb; }
private:
    PressureProcessor& proc;
    float liveIn = -100.0f, liveGr = 0.0f;
};

class StyleBar : public juce::Component
{
public:
    explicit StyleBar (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    juce::AudioProcessorValueTreeState& apvts;
};

class PressureEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit PressureEditor (PressureProcessor&);
    ~PressureEditor() override;
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    struct Knob { juce::Slider s; juce::Label name; std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> att; };
    void addKnob (Knob&, const char* id, const char* label);

    PressureProcessor& proc;
    PressLook look;
    LiveDisplay display;
    CurveView curve;
    StyleBar styleBar;
    juce::ComboBox presets;
    juce::ToggleButton autoBtn { "AUTO" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> autoAtt;
    Knob kThr, kRatio, kKnee, kAtt, kRel, kLook, kHpf, kMix, kMake;
    float grShown = 0.0f;
    juce::Rectangle<int> grBox;
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PressureEditor)
};
