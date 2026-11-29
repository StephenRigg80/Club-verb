#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include <atomic>
#include <array>
#include <cstdint>
#include "Dsp.h"
#include "Presets.h"

class PressureProcessor : public juce::AudioProcessor
{
public:
    PressureProcessor();
    ~PressureProcessor() override = default;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override { return true; }

    const juce::String getName() const override { return "Pressure"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    double getTailLengthSeconds() const override { return 0.0; }

    int getNumPrograms() override { return (int) comp::presets().size(); }
    int getCurrentProgram() override { return currentProgram; }
    void setCurrentProgram (int) override;
    const juce::String getProgramName (int i) override
    {
        return (i >= 0 && i < getNumPrograms()) ? juce::String (comp::presets()[(size_t) i].name) : juce::String();
    }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock&) override;
    void setStateInformation (const void*, int) override;

    juce::AudioProcessorValueTreeState apvts;

    // ---- data for the live display (written by the audio thread, read by the editor) ----
    struct MeterFrame { float in = -100.0f, out = -100.0f, gr = 0.0f; };   // peak in / peak out / max gain reduction (dB)
    static constexpr uint32_t ringSize = 8192;
    static constexpr int frameSamples = 64;
    std::array<MeterFrame, ringSize> ring {};
    std::atomic<uint32_t> ringPos { 0 };
    std::atomic<float> liveInDb { -100.0f }, liveOutDb { -100.0f }, liveGrDb { 0.0f };
    double getCurrentSampleRate() const { return sr; }

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createLayout();
    float param (const char* id) const { return apvts.getRawParameterValue (id)->load(); }

    std::array<comp::DelayLine, 2> delay;
    std::array<comp::HighPass, 2> hpf;
    juce::SmoothedValue<float> mixSm, makeupSm;
    double sr = 44100.0;
    int currentProgram = 0, lastLatency = -1;
    float rmsState = 0.0f, gr1 = 0.0f, gr2 = 0.0f, lastGr = 0.0f;
    // meter accumulation
    float accIn = 0, accOut = 0, accGr = 0;
    int accCount = 0;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PressureProcessor)
};
