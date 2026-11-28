#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include <cstdint>
#include "Dsp.h"
#include "Presets.h"

class DustyDeckProcessor : public juce::AudioProcessor
{
public:
    DustyDeckProcessor();
    ~DustyDeckProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Dusty Deck"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) deck::presets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override
    {
        return (i >= 0 && i < getNumPrograms()) ? juce::String (deck::presets()[(size_t) i].name) : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // Lock-free copy of the output for the LED analyser in the editor.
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
    TapBuffer outTap;
    // 0..1: how hard the (driven) signal is hitting the saturator right now. Drives the cassette's "wear".
    std::atomic<float> satMeter { 0.0f };
    double getCurrentSampleRate() const { return sr; }

    static constexpr int latency = deck::Oversampler2x::latencySamples + 1;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    struct Channel
    {
        deck::Oversampler2x os;
        deck::DelayLine dry, wob;
        deck::Biquad bass, treble, pre, post1, post2;   // pre/post: the character of each type
        deck::DcBlocker dc;
        deck::Hiss hiss;
    };
    std::array<Channel, 2> ch;
    juce::SmoothedValue<float> driveSm, mixSm, outSm, wobbleSm, hissSm, biasSm;
    double sr = 44100.0;
    int currentProgram = 0;
    float phase[4] { 0, 1.3f, 0.4f, 2.1f };

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (DustyDeckProcessor)
};
