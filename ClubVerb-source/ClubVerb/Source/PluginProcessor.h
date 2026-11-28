#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include <cstdint>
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

    // Lock-free copy of the audio just before / after the EQ, for the analyser in the editor.
    struct TapBuffer
    {
        static constexpr uint32_t size = 16384;
        void push (float x)
        {
            const uint32_t p = pos.load (std::memory_order_relaxed);
            data[p & (size - 1)] = x;
            pos.store (p + 1, std::memory_order_release);
        }
        void copyLatest (float* dest, int n) const
        {
            const uint32_t p = pos.load (std::memory_order_acquire);
            for (int i = 0; i < n; ++i) dest[i] = data[(p - (uint32_t) n + (uint32_t) i) & (size - 1)];
        }
        std::array<float, size> data {};
        std::atomic<uint32_t> pos { 0 };
    };
    TapBuffer preEqTap, postEqTap;
    double getCurrentSampleRate() const { return sr; }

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
