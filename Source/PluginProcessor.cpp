#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String formatDb (float v, int)        { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; }
    juce::String formatRatio (float v, int)     { return juce::String (v, 1) + ":1"; }
    juce::String formatPercent (float v, int)   { return juce::String (juce::roundToInt (v)) + " %"; }

    juce::String formatAttack (float v, int)
    {
        return v < 1.0f ? juce::String (v, 2) + " ms"
             : v < 10.0f ? juce::String (v, 1) + " ms"
                         : juce::String (juce::roundToInt (v)) + " ms";
    }

    juce::String formatRelease (float v, int)
    {
        return v > 1.25f ? juce::String ("AUTO") : juce::String (v, 2) + " s";
    }

    float parseRelease (const juce::String& t)
    {
        return t.trim().equalsIgnoreCase ("auto") ? CompressorEngine::autoReleaseValue : t.getFloatValue();
    }
}

BusCompProcessor::BusCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FoundryBusComp", createParameterLayout())
{
    thresholdParam = apvts.getRawParameterValue (ParamIDs::threshold);
    makeupParam    = apvts.getRawParameterValue (ParamIDs::makeup);
    attackParam    = apvts.getRawParameterValue (ParamIDs::attack);
    releaseParam   = apvts.getRawParameterValue (ParamIDs::release);
    ratioParam     = apvts.getRawParameterValue (ParamIDs::ratio);
    mixParam       = apvts.getRawParameterValue (ParamIDs::mix);
    analogParam    = apvts.getRawParameterValue (ParamIDs::analog);
    compInParam    = apvts.getRawParameterValue (ParamIDs::compIn);
    hpfParam       = apvts.getRawParameterValue (ParamIDs::hpf);
}

juce::AudioProcessorValueTreeState::ParameterLayout BusCompProcessor::createParameterLayout()
{
    using namespace juce;
    using Attr = AudioParameterFloatAttributes;

    std::vector<std::unique_ptr<RangedAudioParameter>> params;

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::threshold, 1 }, "Threshold",
        NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f,
        Attr().withLabel ("dB").withStringFromValueFunction (formatDb)));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::makeup, 1 }, "Make-Up",
        NormalisableRange<float> (-15.0f, 15.0f, 0.1f), 0.0f,
        Attr().withLabel ("dB").withStringFromValueFunction (formatDb)));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::attack, 1 }, "Attack",
        makeLogRange (0.1f, 30.0f), 10.0f,
        Attr().withLabel ("ms").withStringFromValueFunction (formatAttack)));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::release, 1 }, "Release",
        makeReleaseRange(), CompressorEngine::autoReleaseValue,
        Attr().withLabel ("s").withStringFromValueFunction (formatRelease).withValueFromStringFunction (parseRelease)));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::ratio, 1 }, "Ratio",
        NormalisableRange<float> (2.0f, 10.0f, 0.1f, 0.6f), 4.0f,
        Attr().withStringFromValueFunction (formatRatio)));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
        Attr().withLabel ("%").withStringFromValueFunction (formatPercent)));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { ParamIDs::analog, 1 }, "Analog", false));

    params.push_back (std::make_unique<AudioParameterBool> (
        ParameterID { ParamIDs::compIn, 1 }, "Comp In", true));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::hpf, 1 }, "Sidechain HPF", hpfChoices(), 0,
        AudioParameterChoiceAttributes().withLabel ("Hz")));

    return { params.begin(), params.end() };
}

void BusCompProcessor::updateEngineSettings()
{
    CompressorEngine::Settings s;
    s.thresholdDb = thresholdParam->load();
    s.makeupDb    = makeupParam->load();
    s.attackMs    = attackParam->load();
    s.releaseSec  = releaseParam->load();
    s.ratio       = ratioParam->load();
    s.mix         = mixParam->load() * 0.01f;
    s.analog      = analogParam->load() > 0.5f;
    s.compIn      = compInParam->load() > 0.5f;
    s.hpfHz       = hpfIndexToHz (juce::roundToInt (hpfParam->load()));
    engine.setSettings (s);
}

void BusCompProcessor::prepareToPlay (double sampleRate, int)
{
    engine.prepare (sampleRate);
    updateEngineSettings();
    engine.reset();
    grLatest.store (0.0f);
    grPeak.store (0.0f);
}

bool BusCompProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
    const auto& out = layouts.getMainOutputChannelSet();

    if (out != juce::AudioChannelSet::stereo() && out != juce::AudioChannelSet::mono())
        return false;

    return layouts.getMainInputChannelSet() == out;
}

void BusCompProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    juce::ScopedNoDenormals noDenormals;

    const int numIn  = getTotalNumInputChannels();
    const int numOut = getTotalNumOutputChannels();

    for (int ch = numIn; ch < numOut; ++ch)
        buffer.clear (ch, 0, buffer.getNumSamples());

    if (numIn == 0 || buffer.getNumSamples() == 0)
        return;

    updateEngineSettings();

    float* left  = buffer.getWritePointer (0);
    float* right = numIn > 1 ? buffer.getWritePointer (1) : nullptr;

    const float gr = engine.process (left, right, buffer.getNumSamples());
    grLatest.store (gr);
    for (float prev = grPeak.load(); gr < prev && ! grPeak.compare_exchange_weak (prev, gr);) {}
}

juce::AudioProcessorEditor* BusCompProcessor::createEditor()
{
    return new BusCompEditor (*this);
}

void BusCompProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    if (auto xml = apvts.copyState().createXml())
        copyXmlToBinary (*xml, destData);
}

void BusCompProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BusCompProcessor();
}
