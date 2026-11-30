#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
using juce::String;

struct Preset
{
    const char* name;
    float drive, sauce, lowCut, mudHz, mud, phase, output;
};

// Chain 1 ("hard ash"). More presets get added here as the other chains are matched.
const Preset kPresets[] = {
    { "Hard Ash", 0.75f, 0.39f, 25.0f, 330.0f, -5.5f, -3.7f, 0.0f },
};

String percentText (float v) { return String (juce::roundToInt (v * 100.0f)) + " %"; }
float percentValue (const String& t) { return t.getFloatValue() / 100.0f; }

juce::AudioParameterFloatAttributes attrs (std::function<String (float, int)> toText,
                                           std::function<float (const String&)> fromText)
{
    return juce::AudioParameterFloatAttributes().withStringFromValueFunction (std::move (toText))
                                                 .withValueFromStringFunction (std::move (fromText));
}
} // namespace

juce::AudioProcessorValueTreeState::ParameterLayout BassSaucenerProcessor::createLayout()
{
    using Range = juce::NormalisableRange<float>;
    juce::AudioProcessorValueTreeState::ParameterLayout layout;

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "drive", 1 }, "Drive", Range (0.0f, 1.0f, 0.001f), kPresets[0].drive,
        attrs ([] (float v, int) { return percentText (v); }, percentValue)));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "sauce", 1 }, "Sauce", Range (0.0f, 1.0f, 0.001f), kPresets[0].sauce,
        attrs ([] (float v, int) { return percentText (v); }, percentValue)));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "lowcut", 1 }, "Low Cut", Range (10.0f, 80.0f, 0.1f), kPresets[0].lowCut,
        attrs ([] (float v, int) { return String (v, 1) + " Hz"; },
               [] (const String& t) { return t.getFloatValue(); })));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mudhz", 1 }, "Mud Freq", Range (100.0f, 800.0f, 1.0f, 0.6f), kPresets[0].mudHz,
        attrs ([] (float v, int) { return String (juce::roundToInt (v)) + " Hz"; },
               [] (const String& t) { return t.getFloatValue(); })));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "mud", 1 }, "Mud Cut", Range (-12.0f, 6.0f, 0.1f), kPresets[0].mud,
        attrs ([] (float v, int) { return String (v, 1) + " dB"; },
               [] (const String& t) { return t.getFloatValue(); })));

    // negative = delay the left channel, positive = delay the right channel
    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "phase", 1 }, "Phase Offset", Range (-10.0f, 10.0f, 0.1f), kPresets[0].phase,
        attrs ([] (float v, int) {
                   if (std::fabs (v) < 0.05f)
                       return String ("0.0 ms");
                   return String (std::fabs (v), 1) + " ms " + (v < 0.0f ? "L" : "R");
               },
               [] (const String& t) {
                   float v = t.getFloatValue();
                   if (t.toUpperCase().contains ("L"))
                       v = -std::fabs (v);
                   return v;
               })));

    layout.add (std::make_unique<juce::AudioParameterFloat> (
        juce::ParameterID { "output", 1 }, "Output", Range (-12.0f, 12.0f, 0.1f), kPresets[0].output,
        attrs ([] (float v, int) { return String (v, 1) + " dB"; },
               [] (const String& t) { return t.getFloatValue(); })));

    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "mono", 1 }, "Mono Check", false));
    layout.add (std::make_unique<juce::AudioParameterBool> (juce::ParameterID { "phone", 1 }, "Phone Check", false));

    return layout;
}

BassSaucenerProcessor::BassSaucenerProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput ("Input", juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "STATE", createLayout())
{
    pDrive = apvts.getRawParameterValue ("drive");
    pSauce = apvts.getRawParameterValue ("sauce");
    pLowCut = apvts.getRawParameterValue ("lowcut");
    pMudHz = apvts.getRawParameterValue ("mudhz");
    pMud = apvts.getRawParameterValue ("mud");
    pPhase = apvts.getRawParameterValue ("phase");
    pOutput = apvts.getRawParameterValue ("output");
    pMono = apvts.getRawParameterValue ("mono");
    pPhone = apvts.getRawParameterValue ("phone");
}

bool BassSaucenerProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;
    return out == layouts.getMainInputChannelSet();
}

void BassSaucenerProcessor::updateFilters (float lowCutHz, float mudHz, float mudDb)
{
    // 4th-order Butterworth high-pass = two biquads with these Q values
    const auto h1 = saucener::makeHighpass (sampleRateHz, lowCutHz, 0.5412);
    const auto h2 = saucener::makeHighpass (sampleRateHz, lowCutHz, 1.3066);
    const auto m = saucener::makePeaking (sampleRateHz, mudHz, 0.8, mudDb);

    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        hp1[ch].c = h1;
        hp2[ch].c = h2;
        mud[ch].c = m;
    }
}

void BassSaucenerProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    sampleRateHz = sampleRate;

    oversampler.initProcessing ((size_t) samplesPerBlock);
    oversampler.reset();
    setLatencySamples (juce::roundToInt (oversampler.getLatencyInSamples()));

    const double osRate = sampleRate * (double) (1 << kOversampleOrder);
    driveSm.prepare (osRate, 10.0);
    sauceSm.prepare (osRate, 10.0);
    outSm.prepare (sampleRate, 10.0);
    driveSm.setImmediate (saucener::dbToGain (pDrive->load() * 24.0f));
    sauceSm.setImmediate (pSauce->load());
    outSm.setImmediate (saucener::dbToGain (pOutput->load()));

    widener.prepare (sampleRate);
    widener.reset (pPhase->load());

    updateFilters (pLowCut->load(), pMudHz->load(), pMud->load());
    const auto pHp = saucener::makeHighpass (sampleRate, 350.0, 0.707);
    const auto pLp = saucener::makeLowpass (sampleRate, 5000.0, 0.707);
    for (int ch = 0; ch < kMaxChannels; ++ch)
    {
        hp1[ch].reset();
        hp2[ch].reset();
        mud[ch].reset();
        phoneHp[ch].c = pHp;
        phoneLp[ch].c = pLp;
        phoneHp[ch].reset();
        phoneLp[ch].reset();
    }
}

void BassSaucenerProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numCh = juce::jmin (buffer.getNumChannels(), kMaxChannels);
    const int n = buffer.getNumSamples();
    if (numCh == 0 || n == 0)
        return;

    for (int ch = getTotalNumInputChannels(); ch < getTotalNumOutputChannels(); ++ch)
        buffer.clear (ch, 0, n);

    // ---- parameters for this block
    driveSm.setTarget (saucener::dbToGain (pDrive->load() * 24.0f)); // 0..100% = 0..24 dB pre gain
    sauceSm.setTarget (pSauce->load());
    outSm.setTarget (saucener::dbToGain (pOutput->load()));
    widener.setMs (pPhase->load());
    updateFilters (pLowCut->load(), pMudHz->load(), pMud->load());
    const bool monoCheck = pMono->load() > 0.5f;
    const bool phoneCheck = pPhone->load() > 0.5f;

    // ---- 1) saturation at 4x oversampling (keeps the harmonics from aliasing)
    juce::dsp::AudioBlock<float> block (buffer.getArrayOfWritePointers(), (size_t) numCh, (size_t) n);
    auto up = oversampler.processSamplesUp (block);

    float* upCh[kMaxChannels] = { nullptr, nullptr };
    for (int ch = 0; ch < numCh; ++ch)
        upCh[ch] = up.getChannelPointer ((size_t) ch);

    const size_t upN = up.getNumSamples();
    for (size_t i = 0; i < upN; ++i)
    {
        const float g = driveSm.next();
        const float s = sauceSm.next();
        for (int ch = 0; ch < numCh; ++ch)
            upCh[ch][i] = saucener::saturate (upCh[ch][i], g, s);
    }

    oversampler.processSamplesDown (block);

    // ---- 2) low cut + mud cut
    for (int ch = 0; ch < numCh; ++ch)
    {
        float* d = buffer.getWritePointer (ch);
        for (int i = 0; i < n; ++i)
        {
            float x = d[i];
            x = hp1[ch].process (x);
            x = hp2[ch].process (x);
            x = mud[ch].process (x);
            d[i] = x;
        }
    }

    // ---- 3) stereo phase offset on the full bass signal, then output level
    if (numCh == 2)
    {
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);
        for (int i = 0; i < n; ++i)
        {
            float l = L[i], r = R[i];
            widener.process (l, r);
            const float og = outSm.next();
            L[i] = l * og;
            R[i] = r * og;
        }
    }
    else
    {
        float* d = buffer.getWritePointer (0);
        for (int i = 0; i < n; ++i)
            d[i] *= outSm.next();
    }

    // ---- 4) monitoring aids (not part of the sound: turn off before bouncing)
    if (monoCheck && numCh == 2)
    {
        float* L = buffer.getWritePointer (0);
        float* R = buffer.getWritePointer (1);
        for (int i = 0; i < n; ++i)
            L[i] = R[i] = 0.5f * (L[i] + R[i]);
    }

    if (phoneCheck)
    {
        for (int ch = 0; ch < numCh; ++ch)
        {
            float* d = buffer.getWritePointer (ch);
            for (int i = 0; i < n; ++i)
                d[i] = phoneLp[ch].process (phoneHp[ch].process (d[i]));
        }
    }
}

// ---------------------------------------------------------------- presets
int BassSaucenerProcessor::getNumPrograms() { return (int) (sizeof (kPresets) / sizeof (kPresets[0])); }

const juce::String BassSaucenerProcessor::getProgramName (int index)
{
    return juce::isPositiveAndBelow (index, getNumPrograms()) ? juce::String (kPresets[index].name) : juce::String();
}

void BassSaucenerProcessor::setCurrentProgram (int index)
{
    if (! juce::isPositiveAndBelow (index, getNumPrograms()))
        return;

    currentProgram = index;
    const auto& p = kPresets[index];

    auto set = [this] (const char* id, float v) {
        if (auto* param = apvts.getParameter (id))
            param->setValueNotifyingHost (param->convertTo0to1 (v));
    };

    set ("drive", p.drive);
    set ("sauce", p.sauce);
    set ("lowcut", p.lowCut);
    set ("mudhz", p.mudHz);
    set ("mud", p.mud);
    set ("phase", p.phase);
    set ("output", p.output);
}

// ---------------------------------------------------------------- state
void BassSaucenerProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void BassSaucenerProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessorEditor* BassSaucenerProcessor::createEditor() { return new BassSaucenerEditor (*this); }

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter() { return new BassSaucenerProcessor(); }
