#include "PluginEditor.h"

using namespace juce;

ClubVerbEditor::ClubVerbEditor (ClubVerbProcessor& p) : AudioProcessorEditor (&p), proc (p)
{
    addKnob (reverbKnobs, "size", "Size");
    addKnob (reverbKnobs, "decay", "Decay");
    addKnob (reverbKnobs, "predelay", "Pre-delay");
    addKnob (reverbKnobs, "damping", "Damping");
    addKnob (reverbKnobs, "early", "Early Refl");
    addKnob (reverbKnobs, "mix", "Mix");

    addKnob (eqKnobs, "lowcut", "Low Cut");
    addKnob (eqKnobs, "lowshelf", "Low Shelf");
    addKnob (eqKnobs, "midfreq", "Mid Freq");
    addKnob (eqKnobs, "midgain", "Mid Gain");
    addKnob (eqKnobs, "midq", "Mid Q");
    addKnob (eqKnobs, "highshelf", "High Shelf");
    addKnob (eqKnobs, "highcut", "High Cut");
    addKnob (eqKnobs, "output", "Output");

    addAndMakeVisible (eqAllButton);
    eqAllAttach = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "eqall", eqAllButton);
    setSize (800, 460);
}

void ClubVerbEditor::addKnob (std::vector<std::unique_ptr<Knob>>& group, const String& id, const String& name)
{
    auto k = std::make_unique<Knob>();
    k->slider.setSliderStyle (Slider::RotaryHorizontalVerticalDrag);
    k->slider.setTextBoxStyle (Slider::TextBoxBelow, false, 80, 18);
    k->slider.setColour (Slider::rotarySliderFillColourId, Colour (0xffe8a33d));
    k->slider.setColour (Slider::thumbColourId, Colours::white);
    k->label.setText (name, dontSendNotification);
    k->label.setJustificationType (Justification::centred);
    k->label.setColour (Label::textColourId, Colours::white.withAlpha (0.85f));
    addAndMakeVisible (k->slider);
    addAndMakeVisible (k->label);
    k->attach = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (proc.apvts, id, k->slider);
    group.push_back (std::move (k));
}

void ClubVerbEditor::layoutRow (std::vector<std::unique_ptr<Knob>>& group, Rectangle<int> area)
{
    const int w = area.getWidth() / (int) group.size();
    for (auto& k : group)
    {
        auto cell = area.removeFromLeft (w);
        k->label.setBounds (cell.removeFromTop (20));
        k->slider.setBounds (cell.reduced (4));
    }
}

void ClubVerbEditor::paint (Graphics& g)
{
    g.fillAll (Colour (0xff17141a));
    g.setColour (Colour (0xffe8a33d));
    g.setFont (FontOptions (26.0f, Font::bold));
    g.drawText ("CLUB VERB", 20, 10, 300, 34, Justification::centredLeft);
    g.setColour (Colours::white.withAlpha (0.5f));
    g.setFont (FontOptions (13.0f));
    g.drawText ("live-room reverb  >  EQ", 20, 40, 300, 18, Justification::centredLeft);
    g.setFont (FontOptions (15.0f, Font::bold));
    g.setColour (Colours::white.withAlpha (0.7f));
    g.drawText ("REVERB", 20, 66, 200, 20, Justification::centredLeft);
    g.drawText ("EQ (AFTER REVERB)", 20, 252, 300, 20, Justification::centredLeft);
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawHorizontalLine (246, 20.0f, (float) getWidth() - 20.0f);
}

void ClubVerbEditor::resized()
{
    auto area = getLocalBounds().reduced (20);
    area.removeFromTop (70);
    layoutRow (reverbKnobs, area.removeFromTop (165));
    area.removeFromTop (40);
    eqAllButton.setBounds (getWidth() - 220, 250, 200, 22);
    layoutRow (eqKnobs, area.removeFromTop (165));
}
