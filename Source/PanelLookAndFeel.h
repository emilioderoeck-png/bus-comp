#pragma once

#include <juce_audio_processors/juce_audio_processors.h>

namespace Panel
{
    inline const juce::Colour legend { 0xffe8dfc8 };
    inline const juce::Colour brass  { 0xffc09a5b };
    inline const juce::Colour lampRed { 0xffff5a3c };
    inline const juce::Colour lampAmber { 0xffffb23c };

    inline constexpr float startAngle = -2.35619f, endAngle = 2.35619f;   // +/-135 degrees from 12 o'clock

    juce::Font font (float height, bool bold = true);
    void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float slotAngle);
}

/** Knurled, spun-aluminium-capped knobs and lit push buttons, all drawn in code. */
class PanelLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    PanelLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height, float position,
                           float startAngle, float endAngle, juce::Slider&) override;
    void drawToggleButton (juce::Graphics&, juce::ToggleButton&, bool highlighted, bool down) override;
    juce::Font getSliderPopupFont (juce::Slider&) override  { return Panel::font (15.0f); }
};
