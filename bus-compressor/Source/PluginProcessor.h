#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CompressorEngine.h"
#include "Parameters.h"

class BusCompProcessor final : public juce::AudioProcessor
{
public:
    BusCompProcessor();

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override {}
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;
    using AudioProcessor::processBlock;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override                 { return true; }

    const juce::String getName() const override     { return JucePlugin_Name; }
    bool acceptsMidi() const override               { return false; }
    bool producesMidi() const override              { return false; }
    bool isMidiEffect() const override              { return false; }
    double getTailLengthSeconds() const override    { return 0.0; }

    int getNumPrograms() override                   { return 1; }
    int getCurrentProgram() override                { return 0; }
    void setCurrentProgram (int) override           {}
    const juce::String getProgramName (int) override { return {}; }
    void changeProgramName (int, const juce::String&) override {}

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    /** Deepest gain reduction (dB, 0 or negative) since the meter last asked. */
    float takeGainReductionDb() noexcept            { return grPeak.exchange (grLatest.load()); }

    juce::AudioProcessorValueTreeState apvts;

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();
    void updateEngineSettings();

    CompressorEngine engine;
    std::atomic<float> grLatest { 0.0f }, grPeak { 0.0f };

    std::atomic<float>* thresholdParam = nullptr;
    std::atomic<float>* makeupParam    = nullptr;
    std::atomic<float>* attackParam    = nullptr;
    std::atomic<float>* releaseParam   = nullptr;
    std::atomic<float>* ratioParam     = nullptr;
    std::atomic<float>* mixParam       = nullptr;
    std::atomic<float>* analogParam    = nullptr;
    std::atomic<float>* compInParam    = nullptr;
    std::atomic<float>* hpfParam       = nullptr;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BusCompProcessor)
};
