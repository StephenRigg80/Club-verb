#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Dsp.h"
#include "Presets.h"

class ClubVerbProcessor : public juce::AudioProcessor
{
public:
    ClubVerbProcessor();
    ~ClubVerbProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Club Verb"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 6.0; }

    int getNumPrograms() override { return (int) clubverb::presets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override
    {
        return (i >= 0 && i < getNumPrograms()) ? juce::String (clubverb::presets()[(size_t) i].name) : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }
    void updateEq();
    inline float eq (int ch, float x)
    {
        x = lowCut.process (ch, x);
        x = lowShelf.process (ch, x);
        x = mid.process (ch, x);
        x = highShelf.process (ch, x);
        return highCut.process (ch, x);
    }

    clubverb::ClubReverb reverbL;   // single stereo reverb instance
    clubverb::Biquad lowCut, lowShelf, mid, highShelf, highCut;
    juce::SmoothedValue<float> mixSm, outSm;
    double sr = 44100.0;
    int currentProgram = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ClubVerbProcessor)
};
