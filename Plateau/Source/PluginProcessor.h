#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include <cstdint>
#include "Dsp.h"
#include "Presets.h"

class PlateauProcessor : public juce::AudioProcessor
{
public:
    PlateauProcessor();
    ~PlateauProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }
    const juce::String getName() const override { return "Plateau"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) lvl::presets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override
    { return (i >= 0 && i < getNumPrograms()) ? juce::String (lvl::presets()[(size_t) i].name) : juce::String(); }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // display data: peak in / peak out / gain applied (dB, + boost, - cut)
    struct MeterFrame { float in = -100.0f, out = -100.0f, gain = 0.0f; };
    static constexpr uint32_t ringSize = 8192;
    static constexpr int frameSamples = 64;
    std::array<MeterFrame, ringSize> ring {};
    std::atomic<uint32_t> ringPos { 0 };
    std::atomic<float> liveHitDb { -100.0f }, liveGainDb { 0.0f };
    double getCurrentSampleRate() const { return sr; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    std::array<lvl::DelayLine, 2> delay;
    std::array<lvl::Biquad2, 2> hp, lp;
    juce::SmoothedValue<float> mixSm, outSm;
    double sr = 44100.0;
    int currentProgram = 0, lastLatency = -1;

    // detector state
    float fEnv = 0.0f, sEnv = 0.0f, hitPeak = 0.0f, gainDb = 0.0f, lastHitDb = -100.0f;
    int holdCnt = 0, refrac = 0;
    float accIn = 0, accOut = 0, accGain = 0;
    int accCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PlateauProcessor)
};
