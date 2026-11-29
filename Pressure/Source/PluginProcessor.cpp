#include "PluginProcessor.h"
#include "PluginEditor.h"

using namespace juce;

static String dbText (float v, int) { return String (v, 1) + " dB"; }
static String msText (float v, int) { return v < 10.0f ? String (v, 2) + " ms" : v < 100.0f ? String (v, 1) + " ms" : v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; }
static String ratioText (float v, int) { return v >= 19.9f ? String ("20:1") : String (v, 1) + ":1"; }
static String hpfText (float v, int) { return v <= 20.5f ? String ("Off") : String (roundToInt (v)) + " Hz"; }
static String pctText (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; }

AudioProcessorValueTreeState::ParameterLayout PressureProcessor::createLayout()
{
    using FP = AudioParameterFloat;
    using Attr = AudioParameterFloatAttributes;
    auto skewed = [] (float lo, float hi, float centre) { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (centre); return r; };
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back (std::make_unique<AudioParameterChoice> (ParameterID { "style", 1 }, "Style", StringArray { "Clean", "Glue", "Vintage" }, 0));
    p.push_back (std::make_unique<FP> (ParameterID { "threshold", 1 }, "Threshold", NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -18.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "ratio", 1 }, "Ratio", skewed (1.0f, 20.0f, 4.0f), 4.0f, Attr().withStringFromValueFunction (ratioText)));
    p.push_back (std::make_unique<FP> (ParameterID { "knee", 1 }, "Knee", NormalisableRange<float> (0.0f, 24.0f, 0.1f), 6.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "attack", 1 }, "Attack", skewed (0.1f, 250.0f, 10.0f), 10.0f, Attr().withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<FP> (ParameterID { "release", 1 }, "Release", skewed (5.0f, 2500.0f, 150.0f), 150.0f, Attr().withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<FP> (ParameterID { "lookahead", 1 }, "Lookahead", NormalisableRange<float> (0.0f, 10.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<FP> (ParameterID { "hpf", 1 }, "Sidechain HPF", skewed (20.0f, 500.0f, 100.0f), 20.0f, Attr().withStringFromValueFunction (hpfText)));
    p.push_back (std::make_unique<FP> (ParameterID { "mix", 1 }, "Mix", NormalisableRange<float> (0.0f, 1.0f), 1.0f, Attr().withStringFromValueFunction (pctText)));
    p.push_back (std::make_unique<FP> (ParameterID { "makeup", 1 }, "Makeup", NormalisableRange<float> (-12.0f, 24.0f, 0.1f), 0.0f, Attr().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<AudioParameterBool> (ParameterID { "auto", 1 }, "Auto Gain", false));
    return { p.begin(), p.end() };
}

PressureProcessor::PressureProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
}

bool PressureProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == AudioChannelSet::stereo()
        && l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void PressureProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& d : delay) { d.prepare ((int) (0.02 * sr)); d.clear(); }
    for (auto& h : hpf) h.reset();
    rmsState = gr1 = gr2 = 0.0f;
    accIn = accOut = accGr = 0.0f; accCount = 0;
    mixSm.reset (sr, 0.02);    mixSm.setCurrentAndTargetValue (param ("mix"));
    makeupSm.reset (sr, 0.02); makeupSm.setCurrentAndTargetValue (0.0f);
    lastLatency = -1;
}

void PressureProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;

    const auto style = (comp::Style) jlimit (0, 2, (int) (param ("style") + 0.5f));
    const float thr = param ("threshold"), ratio = param ("ratio"), knee = param ("knee");
    const float attackMs = param ("attack"), releaseMs = param ("release");
    const int look = jlimit (0, (int) (0.015 * sr), roundToInt (param ("lookahead") * 0.001 * sr));
    const float fsf = (float) sr;
    if (look != lastLatency) { setLatencySamples (look); lastLatency = look; }
    for (auto& h : hpf) h.set (sr, param ("hpf"));

    // auto gain: about half of the gain reduction a full-scale signal would get
    const float autoDb = param ("auto") > 0.5f ? -0.5f * thr * (1.0f - 1.0f / std::max (1.0f, ratio)) : 0.0f;
    makeupSm.setTargetValue (param ("makeup") + autoDb);
    mixSm.setTargetValue (param ("mix"));

    // ballistics per style
    float ca = comp::coefFromMs (attackMs, fsf), crFast = 0, crSlow = 0, ca2 = 0;
    switch (style)
    {
        case comp::Style::Clean:   crSlow = comp::coefFromMs (releaseMs, fsf); break;
        case comp::Style::Glue:    crFast = comp::coefFromMs (releaseMs * 0.4f, fsf); crSlow = comp::coefFromMs (releaseMs, fsf); break;
        case comp::Style::Vintage: ca2 = comp::coefFromMs (attackMs * 2.5f, fsf); crFast = comp::coefFromMs (releaseMs * 0.25f, fsf); crSlow = comp::coefFromMs (releaseMs * 2.0f, fsf); break;
    }
    const float rmsCoef = comp::coefFromMs (10.0f, fsf);

    float* data[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
    const int n = buffer.getNumSamples();
    float blockIn = -100.0f;

    for (int i = 0; i < n; ++i)
    {
        const float inL = data[0][i], inR = data[1][i];
        delay[0].push (inL); delay[1].push (inR);
        const float aL = delay[0].tap (look), aR = delay[1].tap (look);

        // detector: stereo-linked, after the sidechain high-pass
        const float sc = std::max (std::abs (hpf[0].process (inL)), std::abs (hpf[1].process (inR)));
        float levelDb;
        if (style == comp::Style::Glue)
        {
            rmsState += (sc * sc - rmsState) * (1.0f - rmsCoef);
            levelDb = 10.0f * std::log10 (std::max (rmsState, 1.0e-12f)) + 3.01f;   // RMS -> peak-equivalent for sines
        }
        else
            levelDb = 20.0f * std::log10 (std::max (sc, 1.0e-6f));

        const float target = comp::computeGrDb (levelDb, thr, ratio, knee);
        float gr;
        if (style == comp::Style::Clean)
        {
            gr1 = target < gr1 ? ca * gr1 + (1.0f - ca) * target : crSlow * gr1 + (1.0f - crSlow) * target;
            gr = gr1;
        }
        else if (style == comp::Style::Glue)   // release gets slower the deeper the compression (program dependent)
        {
            const float depth = jlimit (0.0f, 1.0f, -gr1 / 12.0f);
            const float cr = crFast + (crSlow - crFast) * depth;
            gr1 = target < gr1 ? ca * gr1 + (1.0f - ca) * target : cr * gr1 + (1.0f - cr) * target;
            gr = gr1;
        }
        else   // Vintage: slower attack, two-stage "opto" release tail
        {
            gr1 = target < gr1 ? ca2 * gr1 + (1.0f - ca2) * target : crFast * gr1 + (1.0f - crFast) * target;
            gr2 = target < gr2 ? ca2 * gr2 + (1.0f - ca2) * target : crSlow * gr2 + (1.0f - crSlow) * target;
            gr = 0.35f * gr1 + 0.65f * gr2;
        }

        lastGr = gr;
        const float gain = std::exp ((gr + makeupSm.getNextValue()) * 0.11512925f);
        float wL = aL * gain, wR = aR * gain;
        if (style == comp::Style::Vintage) { wL = std::tanh (1.15f * wL) / 1.15f; wR = std::tanh (1.15f * wR) / 1.15f; }

        const float mix = mixSm.getNextValue();
        const float oL = aL * (1.0f - mix) + wL * mix, oR = aR * (1.0f - mix) + wR * mix;
        data[0][i] = oL; data[1][i] = oR;

        // metering for the display
        accIn = std::max (accIn, std::max (std::abs (inL), std::abs (inR)));
        accOut = std::max (accOut, std::max (std::abs (oL), std::abs (oR)));
        accGr = std::min (accGr, gr);
        if (++accCount >= PressureProcessor::frameSamples)
        {
            MeterFrame f;
            f.in = Decibels::gainToDecibels (accIn, -100.0f);
            f.out = Decibels::gainToDecibels (accOut, -100.0f);
            f.gr = accGr;
            const uint32_t p = ringPos.load (std::memory_order_relaxed);
            ring[p & (ringSize - 1)] = f;
            ringPos.store (p + 1, std::memory_order_release);
            blockIn = std::max (blockIn, f.in);
            accIn = accOut = 0.0f; accGr = 0.0f; accCount = 0;
        }
    }
    liveInDb.store (blockIn, std::memory_order_relaxed);
    liveGrDb.store (lastGr, std::memory_order_relaxed);
}

void PressureProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms()) return;
    currentProgram = index;
    const auto& pr = comp::presets()[(size_t) index];
    auto set = [this] (const char* id, float v)
    {
        if (auto* prm = apvts.getParameter (id)) prm->setValueNotifyingHost (prm->convertTo0to1 (v));
    };
    set ("style", (float) pr.style);   set ("threshold", pr.threshold); set ("ratio", pr.ratio);
    set ("knee", pr.knee);             set ("attack", pr.attack);       set ("release", pr.release);
    set ("lookahead", pr.lookahead);   set ("hpf", pr.hpf);             set ("mix", pr.mix);
    set ("makeup", pr.makeup);         set ("auto", pr.autoGain);
}

void PressureProcessor::getStateInformation (MemoryBlock& dest)
{
    if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest);
}

void PressureProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* PressureProcessor::createEditor() { return new PressureEditor (*this); }

AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PressureProcessor(); }
