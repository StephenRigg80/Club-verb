#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static String hzText (float v, int)
{
    return v >= 1000.0f ? String (v / 1000.0f, 2) + " kHz" : String (roundToInt (v)) + " Hz";
}
static String dbText (float v, int) { return String (v, 1) + " dB"; }
static String msText (float v, int) { return String (v, 1) + " ms"; }
static String secText (float v, int) { return String (v, 2) + " s"; }
static String pctText (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; }

AudioProcessorValueTreeState::ParameterLayout ClubVerbProcessor::createLayout()
{
    using FP = AudioParameterFloat;
    using Attr = AudioParameterFloatAttributes;
    auto skewed = [] (float lo, float hi, float centre) {
        NormalisableRange<float> r (lo, hi);
        r.setSkewForCentre (centre);
        return r;
    };

    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    // --- reverb
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "type", 1 }, "Type", StringArray { "Room", "Plate", "Spring" }, 0));
    p.push_back (std::make_unique<FP> (ParameterID { "size", 1 }, "Size", NormalisableRange<float> (0.3f, 1.5f), 0.55f, Attr().withStringFromValueFunction (pctText)));
    p.push_back (std::make_unique<FP> (ParameterID { "decay", 1 }, "Decay", skewed (0.2f, 5.0f, 1.2f), 0.9f, Attr().withStringFromValueFunction (secText)));
    p.push_back (std::make_unique<FP> (ParameterID { "predelay", 1 }, "Pre-delay", NormalisableRange<float> (0.0f, 100.0f), 12.0f, Attr().withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<FP> (ParameterID { "damping", 1 }, "Damping", skewed (1000.0f, 16000.0f, 5000.0f), 4500.0f, Attr().withStringFromValueFunction (hzText)));
    p.push_back (std::make_unique<FP> (ParameterID { "early", 1 }, "Early Refl", NormalisableRange<float> (0.0f, 1.0f), 0.6f, Attr().withStringFromValueFunction (pctText)));
    p.push_back (std::make_unique<FP> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 0.25f, Attr().withStringFromValueFunction (pctText)));
    // --- EQ (after reverb)
    p.push_back (std::make_unique<FP> (ParameterID { "lowcut", 1 }, "Low Cut", skewed (20.0f, 600.0f, 120.0f), 120.0f, Attr().withStringFromValueFunction (hzText)));
    p.push_back (std::make_unique<FP> (ParameterID { "lowshelf", 1 }, "Low Shelf", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), -2.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "midfreq", 1 }, "Mid Freq", skewed (200.0f, 6000.0f, 1500.0f), 1500.0f, Attr().withStringFromValueFunction (hzText)));
    p.push_back (std::make_unique<FP> (ParameterID { "midgain", 1 }, "Mid Gain", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "midq", 1 }, "Mid Q", skewed (0.3f, 8.0f, 1.0f), 0.9f, Attr().withStringFromValueFunction ([] (float v, int) { return String (v, 2); })));
    p.push_back (std::make_unique<FP> (ParameterID { "highshelf", 1 }, "High Shelf", NormalisableRange<float> (-12.0f, 12.0f, 0.1f), -3.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "highcut", 1 }, "High Cut", skewed (2000.0f, 20000.0f, 8000.0f), 12000.0f, Attr().withStringFromValueFunction (hzText)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "eqall", 1 }, "EQ Dry Too", false));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "rtapre", 1 }, "Analyser Pre", true, AudioParameterBoolAttributes().withAutomatable (false)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "rtapost", 1 }, "Analyser Post", true, AudioParameterBoolAttributes().withAutomatable (false)));
    p.push_back (std::make_unique<FP> (ParameterID { "output", 1 }, "Output", NormalisableRange<float> (-18.0f, 12.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (dbText)));
    return { p.begin(), p.end() };
}

ClubVerbProcessor::ClubVerbProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool ClubVerbProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void ClubVerbProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    reverbL.prepare (sr);
    for (auto* b : { &lowCut, &lowShelf, &mid, &highShelf, &highCut }) b->reset();
    mixSm.reset (sr, 0.03);  mixSm.setCurrentAndTargetValue (param ("mix"));
    outSm.reset (sr, 0.03);  outSm.setCurrentAndTargetValue (Decibels::decibelsToGain (param ("output")));
    updateEq();
}

void ClubVerbProcessor::updateEq()
{
    using T = clubverb::Biquad::Type;
    constexpr double q = 0.7071;
    lowCut.set (T::HighPass, sr, param ("lowcut"), q, 0.0);
    lowShelf.set (T::LowShelf, sr, 250.0, q, param ("lowshelf"));
    mid.set (T::Peak, sr, param ("midfreq"), param ("midq"), param ("midgain"));
    highShelf.set (T::HighShelf, sr, 6000.0, q, param ("highshelf"));
    highCut.set (T::LowPass, sr, param ("highcut"), q, 0.0);
}

void ClubVerbProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;

    clubverb::ClubReverb::Params rp;
    rp.type = (int) (param ("type") + 0.5f);
    rp.size = param ("size");
    rp.decay = param ("decay");
    rp.preDelayMs = param ("predelay");
    rp.dampHz = param ("damping");
    rp.earlyLevel = param ("early");
    reverbL.setParams (rp);
    updateEq();

    mixSm.setTargetValue (param ("mix"));
    outSm.setTargetValue (Decibels::decibelsToGain (param ("output")));
    const bool eqAll = param ("eqall") > 0.5f;

    float* l = buffer.getWritePointer (0);
    float* r = buffer.getWritePointer (1);
    for (int i = 0; i < buffer.getNumSamples(); ++i)
    {
        const float dl = l[i], dr = r[i];
        float wl, wr;
        reverbL.process (dl, dr, wl, wr);
        const float mix = mixSm.getNextValue();
        const float og = outSm.getNextValue();
        float ol, orr;
        if (eqAll)
        {
            const float ml = dl * (1.0f - mix) + wl * mix, mr = dr * (1.0f - mix) + wr * mix;
            ol  = eq (0, ml);
            orr = eq (1, mr);
            preEqTap.push (0.5f * (ml + mr));
            postEqTap.push (0.5f * (ol + orr));
        }
        else
        {
            const float el = eq (0, wl), er = eq (1, wr);
            preEqTap.push (0.5f * (wl + wr));      // what goes into the EQ: the reverb signal
            postEqTap.push (0.5f * (el + er));     // what comes out of it
            ol  = dl * (1.0f - mix) + el * mix;
            orr = dr * (1.0f - mix) + er * mix;
        }
        l[i] = ol * og;
        r[i] = orr * og;
    }
}

void ClubVerbProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms()) return;
    currentProgram = index;
    const auto& pr = clubverb::presets()[(size_t) index];
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    set ("type", (float) pr.type);
    set ("size", pr.size);       set ("decay", pr.decay);       set ("predelay", pr.predelay);
    set ("damping", pr.damping); set ("early", pr.early);       set ("mix", pr.mix);
    set ("lowcut", pr.lowcut);   set ("lowshelf", pr.lowshelf); set ("midfreq", pr.midfreq);
    set ("midgain", pr.midgain); set ("midq", pr.midq);         set ("highshelf", pr.highshelf);
    set ("highcut", pr.highcut); set ("output", pr.output);     set ("eqall", 0.0f);
}

void ClubVerbProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void ClubVerbProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* ClubVerbProcessor::createEditor() { return new ClubVerbEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new ClubVerbProcessor(); }
