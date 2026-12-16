#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "PluginProcessor.h"
#include "FoundryLookAndFeel.h"

/** Fixed design size of the faceplate. The window can be scaled up/down from this. */
namespace Layout
{
    constexpr int width  = 880;
    constexpr int height = 470;
    constexpr int headerHeight = 56;

    inline juce::Rectangle<float> meter()        { return { 32.0f, 80.0f, 264.0f, 196.0f }; }
    inline juce::Rectangle<float> inSwitch()     { return { 124.0f, 318.0f, 80.0f, 118.0f }; }
    inline juce::Rectangle<float> analogSwitch() { return { 214.0f, 318.0f, 80.0f, 118.0f }; }
    inline juce::Point<float>     hpfCentre()    { return { 74.0f, 382.0f }; }
    constexpr float hpfRadius = 21.0f;

    inline juce::Rectangle<float> knobCell (int index)
    {
        const float x0 = 326.0f, y0 = 64.0f;
        const float w  = (width - x0 - 18.0f) / 3.0f, h = 196.0f;
        return { x0 + (float) (index % 3) * w, y0 + (float) (index / 3) * h, w, h };
    }

    inline juce::Point<float> knobCentre (int index)
    {
        const auto cell = knobCell (index);
        return { cell.getCentreX(), cell.getY() + 102.0f };
    }

    constexpr float knobRadius = 48.0f;
}

//==============================================================================
/** Static parts of the faceplate: metal, screws, engravings, scales. Cached as an image. */
class FacePlate final : public juce::Component
{
public:
    explicit FacePlate (juce::AudioProcessorValueTreeState&);
    void paint (juce::Graphics&) override;

private:
    juce::AudioProcessorValueTreeState& apvts;
    juce::Image brushed;
};

//==============================================================================
/** Needle meter showing gain reduction (a guess at a useful extra). */
class GainReductionMeter final : public juce::Component, private juce::Timer
{
public:
    explicit GainReductionMeter (BusCompProcessor&);
    void paint (juce::Graphics&) override;

private:
    void timerCallback() override;
    static float toNormalised (float grDb);

    BusCompProcessor& processor;
    float needle = 0.0f, velocity = 0.0f, paintedDb = -1.0f;   // moving-coil needle state (dB)
};

//==============================================================================
/** Bat-handle toggle switch with a jewel pilot lamp above it (used for IN and ANALOG). */
class ToggleSwitch final : public juce::Button
{
public:
    ToggleSwitch (const juce::String& name, juce::Colour lampColour, const juce::String& tooltip);
    void paintButton (juce::Graphics&, bool highlighted, bool down) override;

private:
    juce::Colour lamp;
};

//==============================================================================
/** Small inset window under each knob showing the exact value. */
class ValueReadout final : public juce::Component
{
public:
    void setText (const juce::String& t)    { if (t != text) { text = t; repaint(); } }
    void paint (juce::Graphics&) override;

private:
    juce::String text;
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
    struct Knob
    {
        juce::Slider slider;
        ValueReadout readout;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> attachment;
    };

    BusCompProcessor& processorRef;
    FoundryLookAndFeel lookAndFeel;

    juce::Component content;          // everything lives here at design size, then gets scaled
    FacePlate facePlate;
    GainReductionMeter meter;
    ToggleSwitch inSwitch, analogSwitch;
    juce::Slider hpfKnob;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> inAttachment, analogAttachment;
    std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> hpfAttachment;
    std::array<Knob, 6> knobs;

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (BusCompEditor)
};
