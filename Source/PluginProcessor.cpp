#include "PluginProcessor.h"
#include "PluginEditor.h"

namespace
{
    juce::String formatDb (float v, int)      { return (v > 0.0f ? "+" : "") + juce::String (v, 1) + " dB"; }
    juce::String formatPercent (float v, int) { return juce::String (juce::roundToInt (v)) + " %"; }
}

BusCompProcessor::BusCompProcessor()
    : AudioProcessor (BusesProperties()
                          .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                          .withOutput ("Output", juce::AudioChannelSet::stereo(), true)),
      apvts (*this, nullptr, "FoundryBusComp", createParameterLayout())
{
    apvts.state.setProperty ("stateVersion", currentStateVersion, nullptr);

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

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::attack, 2 }, "Attack", attackChoices(), 4,
        AudioParameterChoiceAttributes().withLabel ("ms")));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::release, 2 }, "Release", releaseChoices(), buscomp::autoReleaseIndex,
        AudioParameterChoiceAttributes().withLabel ("s")));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::ratio, 2 }, "Ratio", ratioChoices(), 1,
        AudioParameterChoiceAttributes().withLabel (":1")));

    params.push_back (std::make_unique<AudioParameterFloat> (
        ParameterID { ParamIDs::mix, 1 }, "Mix",
        NormalisableRange<float> (0.0f, 100.0f, 1.0f), 100.0f,
        Attr().withLabel ("%").withStringFromValueFunction (formatPercent)));

    params.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::analog, 1 }, "Analog", false));
    params.push_back (std::make_unique<AudioParameterBool> (ParameterID { ParamIDs::compIn, 1 }, "Comp In", true));

    params.push_back (std::make_unique<AudioParameterChoice> (
        ParameterID { ParamIDs::hpf, 1 }, "Sidechain HPF", hpfChoices(), 0,
        AudioParameterChoiceAttributes().withLabel ("Hz")));

    return { params.begin(), params.end() };
}

buscomp::Settings BusCompProcessor::readSettings() const
{
    buscomp::Settings s;
    s.thresholdDb = thresholdParam->load();
    s.makeupDb    = makeupParam->load();
    s.mix         = mixParam->load() * 0.01;
    s.attack      = juce::roundToInt (attackParam->load());
    s.release     = juce::roundToInt (releaseParam->load());
    s.ratio       = juce::roundToInt (ratioParam->load());
    s.hpfHz       = hpfIndexToHz (juce::roundToInt (hpfParam->load()));
    s.compIn      = compInParam->load() > 0.5f;
    s.analog      = analogParam->load() > 0.5f;
    return s;
}

void BusCompProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    const auto channels = (size_t) juce::jlimit (1, 2, getTotalNumInputChannels());
    const int stages = sampleRate <= 50000.0 ? 2 : sampleRate <= 100000.0 ? 1 : 0;   // 4x, 2x, none

    maxBlock = juce::jmax (1, samplesPerBlock);
    oversampler.reset();
    int latency = 0;

    if (stages > 0)
    {
        oversampler = std::make_unique<juce::dsp::Oversampling<float>> (
            channels, (size_t) stages, juce::dsp::Oversampling<float>::filterHalfBandFIREquiripple, true, true);
        oversampler->initProcessing ((size_t) maxBlock);
        latency = juce::roundToInt (oversampler->getLatencyInSamples());
    }

    setLatencySamples (latency);
    bypassDelay.prepare ({ sampleRate, (juce::uint32) maxBlock, (juce::uint32) channels });
    bypassDelay.setDelay ((float) latency);

    engine.setSettings (readSettings());
    engine.prepare (sampleRate * (1 << stages));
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

    const int numChannels = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    const int numSamples = buffer.getNumSamples();

    if (numChannels == 0 || numSamples == 0)
        return;

    // A NaN would otherwise stay in the oversampling filters for good.
    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int i = 0; i < numSamples; ++i)
            if (! std::isfinite (d[i]))
                d[i] = 0.0f;
    }

    engine.setSettings (readSettings());

    double deepest = 0.0;
    juce::dsp::AudioBlock<float> whole (buffer.getArrayOfWritePointers(), (size_t) numChannels, (size_t) numSamples);

    for (int start = 0; start < numSamples; start += maxBlock)
    {
        auto block = whole.getSubBlock ((size_t) start, (size_t) juce::jmin (maxBlock, numSamples - start));

        // Keep the bypass delay fed so switching bypass doesn't replay old audio.
        for (size_t ch = 0; ch < block.getNumChannels(); ++ch)
            for (size_t i = 0; i < block.getNumSamples(); ++i)
            {
                bypassDelay.pushSample ((int) ch, block.getSample ((int) ch, (int) i));
                bypassDelay.popSample ((int) ch);
            }

        auto up = oversampler != nullptr ? oversampler->processSamplesUp (block) : block;
        float* left  = up.getChannelPointer (0);
        float* right = up.getNumChannels() > 1 ? up.getChannelPointer (1) : nullptr;
        deepest = juce::jmax (deepest, engine.process (left, right, (int) up.getNumSamples()));

        if (oversampler != nullptr)
            oversampler->processSamplesDown (block);
    }

    const auto gr = (float) deepest;
    grLatest.store (gr);
    for (float prev = grPeak.load(); gr > prev && ! grPeak.compare_exchange_weak (prev, gr);) {}
}

void BusCompProcessor::processBlockBypassed (juce::AudioBuffer<float>& buffer, juce::MidiBuffer&)
{
    const int numChannels = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());

    for (int ch = 0; ch < numChannels; ++ch)
    {
        auto* d = buffer.getWritePointer (ch);
        for (int i = 0; i < buffer.getNumSamples(); ++i)
        {
            bypassDelay.pushSample (ch, d[i]);
            d[i] = bypassDelay.popSample (ch);
        }
    }

    grLatest.store (0.0f);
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
        {
            migrateState (*xml);
            apvts.replaceState (juce::ValueTree::fromXml (*xml));
        }
}

juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new BusCompProcessor();
}
