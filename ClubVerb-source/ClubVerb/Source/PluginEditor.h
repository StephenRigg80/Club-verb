#pragma once
#include <juce_audio_utils/juce_audio_utils.h>
#include "PluginProcessor.h"

class ClubVerbEditor : public juce::AudioProcessorEditor
{
public:
    explicit ClubVerbEditor (ClubVerbProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;

private:
    struct Knob
    {
        juce::Slider slider;
        juce::Label label;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attach;
    };
    void addKnob (std::vector<std::unique_ptr<Knob>>& group, const juce::String& id, const juce::String& name);
    static void layoutRow (std::vector<std::unique_ptr<Knob>>& group, juce::Rectangle<int> area);

    ClubVerbProcessor& proc;
    std::vector<std::unique_ptr<Knob>> reverbKnobs, eqKnobs;
    juce::ToggleButton eqAllButton { "EQ the dry signal too" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> eqAllAttach;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClubVerbEditor)
};
