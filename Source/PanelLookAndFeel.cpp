#include "PanelLookAndFeel.h"

juce::Font Panel::font (float height, bool bold)
{
    return juce::Font (juce::FontOptions (height, bold ? juce::Font::bold : juce::Font::plain));
}

void Panel::drawScrew (juce::Graphics& g, juce::Point<float> c, float r, float slotAngle)
{
    const auto area = juce::Rectangle<float> (2.0f * r, 2.0f * r).withCentre (c);
    g.setColour (juce::Colours::black.withAlpha (0.5f));
    g.fillEllipse (area.expanded (1.5f).translated (0.0f, 1.0f));
    g.setGradientFill ({ juce::Colour (0xffd8d4cc), c.x - r, c.y - r, juce::Colour (0xff4a4844), c.x + r, c.y + r, false });
    g.fillEllipse (area);
    juce::Path slot;
    slot.addRectangle (-r * 0.8f, -r * 0.16f, r * 1.6f, r * 0.32f);
    g.setColour (juce::Colour (0xff25231f));
    g.fillPath (slot, juce::AffineTransform::rotation (slotAngle).translated (c.x, c.y));
}

PanelLookAndFeel::PanelLookAndFeel()
{
    setColour (juce::BubbleComponent::backgroundColourId, juce::Colour (0xff15130f));
    setColour (juce::BubbleComponent::outlineColourId, Panel::brass);
    setColour (juce::TooltipWindow::textColourId, juce::Colour (0xffffb23c));
    setColour (juce::Slider::textBoxTextColourId, juce::Colour (0xffffb23c));
}

void PanelLookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int width, int height, float position,
                                         float start, float end, juce::Slider&)
{
    const auto bounds = juce::Rectangle<int> (x, y, width, height).toFloat().reduced (3.0f);
    const auto c = bounds.getCentre();
    const float r = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const float angle = start + position * (end - start);
    const auto circle = [c] (float radius) { return juce::Rectangle<float> (2.0f * radius, 2.0f * radius).withCentre (c); };

    // drop shadow
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (juce::Colours::black.withAlpha (0.11f));
        g.fillEllipse (circle (r + (float) i * 0.7f).translated (0.0f, (float) i * 1.2f));
    }

    // knurled black skirt
    g.setGradientFill ({ juce::Colour (0xff4a4640), c.x, c.y - r, juce::Colour (0xff0d0c0a), c.x, c.y + r, false });
    g.fillEllipse (circle (r));

    for (int i = 0; i < 48; ++i)
    {
        const float a = angle + juce::MathConstants<float>::twoPi * (float) i / 48.0f;
        g.setColour (juce::Colours::white.withAlpha (0.07f + 0.09f * juce::jmax (0.0f, std::cos (a + 0.6f))));
        g.drawLine ({ c.getPointOnCircumference (r * 0.80f, a), c.getPointOnCircumference (r * 0.97f, a) }, 1.3f);
    }

    // spun aluminium cap: fixed light, so it reads as metal while turning
    const float cap = r * 0.62f;
    juce::ColourGradient metal (juce::Colour (0xffe6e2d8), c.x - cap, c.y - cap, juce::Colour (0xff6e6a63), c.x + cap, c.y + cap, false);
    metal.addColour (0.5, juce::Colour (0xffaaa59b));
    g.setGradientFill (metal);
    g.fillEllipse (circle (cap));

    for (float ring = 2.0f; ring < cap; ring += 2.0f)
    {
        g.setColour ((((int) ring / 2) % 2 == 0 ? juce::Colours::white : juce::Colours::black).withAlpha (0.08f));
        g.drawEllipse (circle (ring), 0.6f);
    }

    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.drawEllipse (circle (cap), 1.2f);

    // pointer
    g.setColour (juce::Colour (0xfff4ead0));
    g.drawLine ({ c.getPointOnCircumference (r * 0.34f, angle), c.getPointOnCircumference (r * 0.96f, angle) }, 3.2f);
}

void PanelLookAndFeel::drawToggleButton (juce::Graphics& g, juce::ToggleButton& button, bool highlighted, bool down)
{
    auto area = button.getLocalBounds().toFloat();
    const bool on = button.getToggleState();
    const auto lamp = juce::Colour ((juce::uint32) (int) button.getProperties().getWithDefault ("lamp", (int) 0xffff5a3c));

    // lamp
    const juce::Point<float> l (area.getCentreX(), area.getY() + 10.0f);
    if (on)
    {
        g.setGradientFill ({ lamp.withAlpha (0.55f), l.x, l.y, lamp.withAlpha (0.0f), l.x + 17.0f, l.y, true });
        g.fillEllipse (juce::Rectangle<float> (34.0f, 34.0f).withCentre (l));
    }
    g.setColour (juce::Colour (0xffb9b4a8));
    g.fillEllipse (juce::Rectangle<float> (13.0f, 13.0f).withCentre (l));
    g.setColour (on ? lamp : lamp.withMultipliedBrightness (0.28f));
    g.fillEllipse (juce::Rectangle<float> (9.0f, 9.0f).withCentre (l));

    // square push button
    auto cap = area.withTrimmedTop (22.0f).reduced (4.0f, 2.0f);
    g.setColour (juce::Colour (0xff0c0b09));
    g.fillRoundedRectangle (cap.expanded (2.5f), 4.0f);
    if (on || down)
        cap = cap.translated (0.0f, 1.0f).reduced (0.5f);
    g.setGradientFill ({ juce::Colour (on ? 0xffb5b0a4 : 0xffd9d5ca), cap.getX(), cap.getY(),
                         juce::Colour (on ? 0xff77726a : 0xff8b867c), cap.getX(), cap.getBottom(), false });
    g.fillRoundedRectangle (cap, 3.0f);

    if (highlighted)
    {
        g.setColour (juce::Colours::white.withAlpha (0.12f));
        g.fillRoundedRectangle (cap, 3.0f);
    }

    g.setColour (juce::Colour (0xff1d1b17));
    g.setFont (Panel::font (12.0f));
    g.drawText (button.getButtonText(), cap, juce::Justification::centred);
}
