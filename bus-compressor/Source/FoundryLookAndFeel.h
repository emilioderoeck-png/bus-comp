#pragma once

#include <juce_gui_basics/juce_gui_basics.h>

/** Colours and drawing helpers for the vintage brushed-metal look.
    Everything is drawn in code, so there are no image files to manage. */
namespace Palette
{
    inline const juce::Colour panel      { 0xffb4afa4 };   // warm brushed aluminium
    inline const juce::Colour header     { 0xff1d1b19 };   // dark anodised strip
    inline const juce::Colour ink        { 0xff2a2724 };   // engraved lettering
    inline const juce::Colour cream      { 0xffeadfc4 };   // header lettering, pointers
    inline const juce::Colour brass      { 0xffb48f56 };   // pinstripes
    inline const juce::Colour lampOn     { 0xffffa53a };
    inline const juce::Colour lampOff    { 0xff5a3413 };
    inline const juce::Colour meterFace  { 0xfff1e4c0 };
    inline const juce::Colour needleRed  { 0xffa8281f };
}

class FoundryLookAndFeel final : public juce::LookAndFeel_V4
{
public:
    FoundryLookAndFeel();

    void drawRotarySlider (juce::Graphics&, int x, int y, int width, int height,
                           float sliderPosProportional, float rotaryStartAngle,
                           float rotaryEndAngle, juce::Slider&) override;

    // ---- shared helpers ----------------------------------------------------
    static juce::Font labelFont (float height, bool bold = true, float kerning = 0.12f);

    /** Text that looks stamped into the metal: dark ink with a light lower edge. */
    static void drawEngravedText (juce::Graphics&, const juce::String&, juce::Rectangle<float>,
                                  const juce::Font&, juce::Justification,
                                  juce::Colour ink = Palette::ink);

    /** A groove cut into the panel. */
    static void drawGroove (juce::Graphics&, juce::Point<float> a, juce::Point<float> b);

    /** A slotted panel screw. */
    static void drawScrew (juce::Graphics&, juce::Point<float> centre, float radius, float slotAngle);

    /** Generates a brushed-metal texture (horizontal streaks + grain). */
    static juce::Image makeBrushedTexture (int width, int height, juce::Colour base, juce::uint32 seed);
};
