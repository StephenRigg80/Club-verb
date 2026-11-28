#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static constexpr float typeTrimDb[3] = { 0.0f, 0.9f, -0.7f };   // loudness match between types (measured)

static String dbText (float v, int) { return String (v, 1) + " dB"; }
static String pctText (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; }
static String biasText (float v, int) { return (v > 0.005f ? "+" : "") + String (roundToInt (v * 100.0f)) + " %"; }

AudioProcessorValueTreeState::ParameterLayout DustyDeckProcessor::createLayout()
{
    using FP = AudioParameterFloat;
    using Attr = AudioParameterFloatAttributes;
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "type", 1 }, "Type", StringArray { "Tape", "Tube", "Crunch" }, 0));
    p.push_back (std::make_unique<FP> (ParameterID { "drive", 1 }, "Drive", NormalisableRange<float> (0.0f, 36.0f, 0.1f), 12.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "bias", 1 }, "Bias", NormalisableRange<float> (-1.0f, 1.0f, 0.01f), 0.0f, Attr().withStringFromValueFunction (biasText)));
    p.push_back (std::make_unique<FP> (ParameterID { "bass", 1 }, "Bass", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "treble", 1 }, "Treble", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "wobble", 1 }, "Wobble", NormalisableRange<float> (0.0f, 1.0f), 0.1f, Attr().withStringFromValueFunction (pctText)));
    p.push_back (std::make_unique<FP> (ParameterID { "hiss", 1 }, "Hiss", NormalisableRange<float> (0.0f, 1.0f), 0.1f, Attr().withStringFromValueFunction (pctText)));
    p.push_back (std::make_unique<FP> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f, Attr().withStringFromValueFunction (pctText)));
    p.push_back (std::make_unique<FP> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (dbText)));
    return { p.begin(), p.end() };
}

DustyDeckProcessor::DustyDeckProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    ch[1].hiss.s = 0x9e3779b9u;
}

bool DustyDeckProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void DustyDeckProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& c : ch)
    {
        c.os.reset(); c.dc.reset(); c.bass.reset(); c.treble.reset(); c.pre.reset(); c.post1.reset(); c.post2.reset();
        c.dry.prepare (latency + 8);
        c.wob.prepare ((int) (0.03 * sr));
        c.dry.clear(); c.wob.clear();
        c.hiss.prepare (sr);
    }
    auto setup = [this] (SmoothedValue<float>& s, float v) { s.reset (sr, 0.03); s.setCurrentAndTargetValue (v); };
    setup (driveSm, Decibels::decibelsToGain (param ("drive")));
    setup (mixSm, param ("mix"));
    setup (outSm, Decibels::decibelsToGain (param ("output")));
    setup (wobbleSm, param ("wobble"));
    setup (hissSm, param ("hiss"));
    setup (biasSm, param ("bias"));
    setLatencySamples (latency);
}

void DustyDeckProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;

    const auto type = (deck::Sat) jlimit (0, 2, (int) (param ("type") + 0.5f));
    const float bassDb = param ("bass"), trebleDb = param ("treble");
    using BT = deck::Biquad::Type;
    for (auto& c : ch)
    {
        c.bass.set (BT::LowShelf, sr, 120.0, 0.7071, bassDb);
        c.treble.set (BT::HighShelf, sr, 6000.0, 0.7071, trebleDb);
        // the character of each type: what goes into the saturator and how the result is voiced
        switch (type)
        {
            case deck::Sat::Tape:    // dull, warm: highs roll off, low "head bump"
                c.pre.set (BT::HighShelf, sr, 1500.0, 0.7071, 0.0);
                c.post1.set (BT::LowPass, sr, 7000.0, 0.7071, 0.0);
                c.post2.set (BT::LowShelf, sr, 90.0, 0.7071, 2.5); break;
            case deck::Sat::Tube:    // round and full: smooth top, fat lows
                c.pre.set (BT::HighShelf, sr, 1500.0, 0.7071, 0.0);
                c.post1.set (BT::HighShelf, sr, 7000.0, 0.7071, -3.0);
                c.post2.set (BT::LowShelf, sr, 150.0, 0.7071, 1.5); break;
            default:                 // Crunch: highs pushed into the clipper -> bright and biting
                c.pre.set (BT::HighShelf, sr, 1500.0, 0.7071, 8.0);
                c.post1.set (BT::HighShelf, sr, 5000.0, 0.7071, -3.0);
                c.post2.set (BT::LowShelf, sr, 200.0, 0.7071, 0.0); break;
        }
    }
    const float trim = Decibels::decibelsToGain (typeTrimDb[(int) type]);
    driveSm.setTargetValue (Decibels::decibelsToGain (param ("drive")));
    mixSm.setTargetValue (param ("mix"));
    outSm.setTargetValue (Decibels::decibelsToGain (param ("output")));
    wobbleSm.setTargetValue (param ("wobble"));
    hissSm.setTargetValue (param ("hiss"));
    biasSm.setTargetValue (param ("bias"));

    float* data[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
    const int n = buffer.getNumSamples();
    const float twoPi = MathConstants<float>::twoPi;
    const float inc[4] = { twoPi * 0.55f / (float) sr, twoPi * 0.93f / (float) sr, twoPi * 7.1f / (float) sr, twoPi * 11.3f / (float) sr };
    double sumSq = 0.0;

    for (int i = 0; i < n; ++i)
    {
        const float drive = driveSm.getNextValue(), mix = mixSm.getNextValue(), outG = outSm.getNextValue();
        const float wob = wobbleSm.getNextValue(), hissAmt = hissSm.getNextValue(), bias = biasSm.getNextValue();
        const float makeup = std::pow (drive, -0.65f);
        const float hissGain = hissAmt > 0.001f ? Decibels::decibelsToGain (-70.0f + 40.0f * hissAmt) : 0.0f;

        // tape wow (slow) and flutter (fast): a delay that wobbles around a centre value
        for (int k = 0; k < 4; ++k) { phase[k] += inc[k]; if (phase[k] > twoPi) phase[k] -= twoPi; }
        const float wowMs = 3.0f * wob, flutMs = 0.25f * wob * wob + 0.05f * wob;
        const float delayMs = (wowMs + flutMs)
                            + wowMs * (0.6f * std::sin (phase[0]) + 0.4f * std::sin (phase[1]))
                            + flutMs * (0.55f * std::sin (phase[2]) + 0.45f * std::sin (phase[3]));
        const float delaySamples = 1.0f + delayMs * 0.001f * (float) sr;

        float outMono = 0.0f;
        for (int c = 0; c < 2; ++c)
        {
            auto& s = ch[(size_t) c];
            const float in = data[c][i];
            s.dry.push (in);
            const float dry = s.dry.tap (latency);

            const float x = s.pre.process (in) * drive;
            sumSq += (double) x * x;
            float a, b;
            s.os.up (x, a, b);
            float y = s.os.down (deck::saturate (type, a, bias), deck::saturate (type, b, bias));
            y = s.dc.process (y) * makeup * trim;
            y = s.post2.process (s.post1.process (y));
            y = s.treble.process (s.bass.process (y));
            s.wob.push (y);
            y = s.wob.readHermite (delaySamples);
            y += s.hiss.next() * hissGain;

            const float out = (dry * (1.0f - mix) + y * mix) * outG;
            data[c][i] = out;
            outMono += 0.5f * out;
        }
        outTap.push (outMono);
    }
    const float rms = (float) std::sqrt (sumSq / (double) (2 * std::max (1, n)));
    satMeter.store (jlimit (0.0f, 1.0f, rms / 1.5f), std::memory_order_relaxed);
}

void DustyDeckProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms()) return;
    currentProgram = index;
    const auto& pr = deck::presets()[(size_t) index];
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    set ("type", (float) pr.type);   set ("drive", pr.drive);   set ("bias", pr.bias);
    set ("bass", pr.bass);           set ("treble", pr.treble); set ("wobble", pr.wobble);
    set ("hiss", pr.hiss);           set ("mix", pr.mix);       set ("output", pr.output);
}

void DustyDeckProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void DustyDeckProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* DustyDeckProcessor::createEditor() { return new DustyDeckEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new DustyDeckProcessor(); }
