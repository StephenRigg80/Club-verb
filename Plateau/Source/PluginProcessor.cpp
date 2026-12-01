#include "PluginProcessor.h"
#include "PluginEditor.h"
using namespace juce;

static String dbText (float v, int) { return String (v, 1) + " dB"; }
static String gainText (float v, int) { return (v > 0.05f ? "+" : "") + String (v, 1) + " dB"; }
static String msText (float v, int) { return v < 10.0f ? String (v, 1) + " ms" : v < 1000.0f ? String (roundToInt (v)) + " ms" : String (v / 1000.0f, 2) + " s"; }
static String pctText (float v, int) { return String (roundToInt (v * 100.0f)) + " %"; }
static String hpfText (float v, int) { return v <= 20.5f ? String ("Off") : String (roundToInt (v)) + " Hz"; }
static String lpfText (float v, int) { return v >= 19900.0f ? String ("Off") : v >= 1000.0f ? String (v / 1000.0f, 1) + " kHz" : String (roundToInt (v)) + " Hz"; }

AudioProcessorValueTreeState::ParameterLayout PlateauProcessor::createLayout()
{
    using FP = AudioParameterFloat; using A = AudioParameterFloatAttributes;
    auto skew = [] (float lo, float hi, float c) { NormalisableRange<float> r (lo, hi); r.setSkewForCentre (c); return r; };
    std::vector<std::unique_ptr<RangedAudioParameter>> p;
    p.push_back (std::make_unique<FP> (ParameterID { "min", 1 },      "Min",       NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -20.0f, A().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "max", 1 },      "Max",       NormalisableRange<float> (-60.0f, 0.0f, 0.1f), -12.0f, A().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "floor", 1 },    "Floor",     NormalisableRange<float> (-60.0f, -20.0f, 0.1f), -50.0f, A().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "strength", 1 }, "Strength",  NormalisableRange<float> (0.0f, 1.0f), 1.0f, A().withStringFromValueFunction (pctText)));
    p.push_back (std::make_unique<FP> (ParameterID { "boost", 1 },    "Max Boost", NormalisableRange<float> (0.0f, 30.0f, 0.1f), 18.0f, A().withStringFromValueFunction (dbText)));
    p.push_back (std::make_unique<FP> (ParameterID { "lookahead", 1 },"Lookahead", NormalisableRange<float> (1.0f, 20.0f, 0.1f), 8.0f, A().withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<FP> (ParameterID { "hold", 1 },     "Hit Length",skew (10.0f, 400.0f, 100.0f), 120.0f, A().withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<FP> (ParameterID { "release", 1 },  "Release",   skew (10.0f, 1000.0f, 150.0f), 150.0f, A().withStringFromValueFunction (msText)));
    p.push_back (std::make_unique<FP> (ParameterID { "hpf", 1 },      "Detect HPF",skew (20.0f, 500.0f, 100.0f), 20.0f, A().withStringFromValueFunction (hpfText)));
    p.push_back (std::make_unique<FP> (ParameterID { "lpf", 1 },      "Detect LPF",skew (1000.0f, 20000.0f, 5000.0f), 20000.0f, A().withStringFromValueFunction (lpfText)));
    p.push_back (std::make_unique<FP> (ParameterID { "mix", 1 },      "Mix",       NormalisableRange<float> (0.0f, 1.0f), 1.0f, A().withStringFromValueFunction (pctText)));
    p.push_back (std::make_unique<FP> (ParameterID { "output", 1 },   "Output",    NormalisableRange<float> (-12.0f, 12.0f, 0.1f), 0.0f, A().withStringFromValueFunction (gainText)));
    return { p.begin(), p.end() };
}

PlateauProcessor::PlateauProcessor()
    : AudioProcessor (BusesProperties().withInput ("Input", AudioChannelSet::stereo(), true)
                                       .withOutput ("Output", AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout()) {}

bool PlateauProcessor::isBusesLayoutSupported (const BusesLayout& l) const
{
    return l.getMainInputChannelSet() == AudioChannelSet::stereo() && l.getMainOutputChannelSet() == AudioChannelSet::stereo();
}

void PlateauProcessor::prepareToPlay (double sampleRate, int)
{
    sr = sampleRate;
    for (auto& d : delay) { d.prepare ((int) (0.025 * sr)); d.clear(); }
    for (auto& f : hp) f.reset();
    for (auto& f : lp) f.reset();
    fEnv = sEnv = hitPeak = gainDb = 0.0f; lastHitDb = -100.0f; holdCnt = refrac = 0;
    accIn = accOut = accGain = 0.0f; accCount = 0;
    mixSm.reset (sr, 0.02); mixSm.setCurrentAndTargetValue (param ("mix"));
    outSm.reset (sr, 0.02); outSm.setCurrentAndTargetValue (param ("output"));
    lastLatency = -1;
}

void PlateauProcessor::processBlock (AudioBuffer<float>& buffer, MidiBuffer&)
{
    ScopedNoDenormals noDenormals;
    if (buffer.getNumChannels() < 2) return;

    const float fs = (float) sr;
    const float maxDb = param ("max"), minDb = jmin (param ("min"), maxDb), floorDb = param ("floor");
    const float strength = param ("strength"), boost = param ("boost");
    const int look = jlimit (1, (int) (0.02 * sr), roundToInt (param ("lookahead") * 0.001 * sr));
    const int holdN = (int) (param ("hold") * 0.001f * fs);
    const int refracN = jlimit ((int) (0.010f * fs), (int) (0.060f * fs), holdN / 2);
    const float floorLin = Decibels::decibelsToGain (floorDb), maxLin = Decibels::decibelsToGain (maxDb);
    if (look != lastLatency) { setLatencySamples (look); lastLatency = look; }
    for (auto& f : hp) f.setHigh (sr, param ("hpf"));
    for (auto& f : lp) f.setLow (sr, jmin (param ("lpf"), (float) (0.45 * sr)));
    const bool lpOn = param ("lpf") < 19900.0f, hpOn = param ("hpf") > 20.5f;
    mixSm.setTargetValue (param ("mix")); outSm.setTargetValue (param ("output"));

    const float relF = lvl::coefMs (3.0f, fs);                       // fast peak follower release
    const float sA = 1.0f - lvl::coefMs (25.0f, fs);                  // slow average
    const float cFast = lvl::coefMs (jmax (0.5f, param ("lookahead") * 0.3f), fs);   // gain moves in time for the hit
    const float cRel = lvl::coefMs (param ("release"), fs);

    float* d[2] = { buffer.getWritePointer (0), buffer.getWritePointer (1) };
    const int n = buffer.getNumSamples();

    for (int i = 0; i < n; ++i)
    {
        const float inL = d[0][i], inR = d[1][i];
        delay[0].push (inL); delay[1].push (inR);
        const float aL = delay[0].tap (look), aR = delay[1].tap (look);

        // detector sees the signal "look" samples before the audio that gets processed
        float sl = inL, sr_ = inR;
        if (hpOn) { sl = hp[0].process (sl); sr_ = hp[1].process (sr_); }
        if (lpOn) { sl = lp[0].process (sl); sr_ = lp[1].process (sr_); }
        const float sc = jmax (std::abs (sl), std::abs (sr_));
        fEnv = jmax (sc, fEnv * relF);
        const float sPrev = sEnv;
        sEnv += (sc - sEnv) * sA;

        if (refrac > 0) --refrac;
        if (refrac == 0 && fEnv > floorLin && fEnv > 2.2f * sPrev)     // new hit
        {
            hitPeak = fEnv; holdCnt = holdN; refrac = refracN;
        }
        else if (holdCnt > 0)
            hitPeak = jmax (hitPeak, fEnv);                              // peak keeps growing during the hit

        float targetDb = 0.0f;
        if (holdCnt > 0)
        {
            --holdCnt;
            const float hitDb = Decibels::gainToDecibels (hitPeak, -100.0f);
            targetDb = lvl::hitGainDb (hitDb, minDb, maxDb, floorDb, boost, strength);
            lastHitDb = hitDb;
        }
        // MAX is a ceiling at all times, even without a detected hit
        const bool ceil = fEnv > maxLin && strength > 0.0f;
        if (ceil) targetDb = jmin (targetDb, lvl::hitGainDb (Decibels::gainToDecibels (fEnv, -100.0f), minDb, maxDb, floorDb, boost, strength));

        const float c = (holdCnt > 0 || ceil) ? cFast : cRel;
        gainDb = targetDb + (gainDb - targetDb) * c;

        const float g = Decibels::decibelsToGain (gainDb + outSm.getNextValue());
        const float mix = mixSm.getNextValue();
        const float oL = aL * (1.0f - mix) + aL * g * mix, oR = aR * (1.0f - mix) + aR * g * mix;
        d[0][i] = oL; d[1][i] = oR;

        accIn = jmax (accIn, jmax (std::abs (inL), std::abs (inR)));
        accOut = jmax (accOut, jmax (std::abs (oL), std::abs (oR)));
        if (std::abs (gainDb) > std::abs (accGain)) accGain = gainDb;
        if (++accCount >= frameSamples)
        {
            MeterFrame f; f.in = Decibels::gainToDecibels (accIn, -100.0f); f.out = Decibels::gainToDecibels (accOut, -100.0f); f.gain = accGain;
            const uint32_t pw = ringPos.load (std::memory_order_relaxed);
            ring[pw & (ringSize - 1)] = f;
            ringPos.store (pw + 1, std::memory_order_release);
            accIn = accOut = accGain = 0.0f; accCount = 0;
        }
    }
    liveHitDb.store (lastHitDb, std::memory_order_relaxed);
    liveGainDb.store (gainDb, std::memory_order_relaxed);
}

void PlateauProcessor::setCurrentProgram (int index)
{
    if (index < 0 || index >= getNumPrograms()) return;
    currentProgram = index;
    const auto& p = lvl::presets()[(size_t) index];
    auto set = [this] (const char* id, float v) { if (auto* q = apvts.getParameter (id)) q->setValueNotifyingHost (q->convertTo0to1 (v)); };
    set ("min", p.mn); set ("max", p.mx); set ("floor", p.floor); set ("strength", p.strength); set ("boost", p.boost);
    set ("lookahead", p.look); set ("hold", p.hold); set ("release", p.release); set ("hpf", p.hpf); set ("lpf", p.lpf);
    set ("mix", p.mix); set ("output", p.out);
}

void PlateauProcessor::getStateInformation (MemoryBlock& dest)
{ if (auto xml = apvts.copyState().createXml()) copyXmlToBinary (*xml, dest); }

void PlateauProcessor::setStateInformation (const void* data, int size)
{
    if (auto xml = getXmlFromBinary (data, size))
        if (xml->hasTagName (apvts.state.getType())) apvts.replaceState (ValueTree::fromXml (*xml));
}

AudioProcessorEditor* PlateauProcessor::createEditor() { return new PlateauEditor (*this); }
AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new PlateauProcessor(); }
