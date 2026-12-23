#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "PanelLookAndFeel.h"

/** Everything is laid out at this size; the window scales it. */
namespace Layout
{
    inline constexpr int width = 440, height = 780;
}

//==============================================================================
/** Metal, engravings, scales and screws. Drawn once into an image. */
class Faceplate final : public juce::Component
{
public:
    Faceplate()                             { setInterceptsMouseClicks (false, false); setOpaque (true); }
    void paint (juce::Graphics&) override;

private:
    void render (juce::Image&, float scale);
    juce::Image cache;
};

//==============================================================================
/** Moving-coil gain reduction meter, 0..20 dB linear. */
class GainReductionMeter final : public juce::Component, private juce::Timer
{
public:
    explicit GainReductionMeter (BusCompProcessor&);
    void paint (juce::Graphics&) override;
    void tick()                             { timerCallback(); }

private:
    void timerCallback() override;

    BusCompProcessor& processor;
    float needle = 0.0f, velocity = 0.0f, shown = -1.0f;
    bool lit = true;
};

//==============================================================================
class BusCompEditor final : public juce::AudioProcessorEditor
{
public:
    explicit BusCompEditor (BusCompProcessor&);
    ~BusCompEditor() override;

    void paint (juce::Graphics&) override {}
    void resized() override;

private:
    using SliderAttachment = juce::AudioProcessorValueTreeState::SliderAttachment;
    using ButtonAttachment = juce::AudioProcessorValueTreeState::ButtonAttachment;

    PanelLookAndFeel lookAndFeel;
    juce::Component content;
    Faceplate faceplate;
    GainReductionMeter meter;

    std::array<juce::Slider, 7> knobs;
    std::array<std::unique_ptr<SliderAttachment>, 7> knobAttachments;
    juce::ToggleButton inButton { "IN" }, analogButton { "ANALOG" };
    std::unique_ptr<ButtonAttachment> inAttachment, analogAttachment;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BusCompEditor)
};
