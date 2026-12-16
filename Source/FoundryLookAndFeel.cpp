#include "FoundryLookAndFeel.h"

using namespace juce;

FoundryLookAndFeel::FoundryLookAndFeel()
{
    setColour (Slider::textBoxOutlineColourId, Colours::transparentBlack);
}

Font FoundryLookAndFeel::labelFont (float height, bool bold, float kerning)
{
    return Font (FontOptions (height).withStyle (bold ? "Bold" : "Regular").withKerningFactor (kerning));
}

void FoundryLookAndFeel::drawEngravedText (Graphics& g, const String& text, Rectangle<float> area,
                                           const Font& font, Justification just, Colour ink)
{
    g.setFont (font);
    g.setColour (Colours::white.withAlpha (0.42f));
    g.drawText (text, area.translated (0.0f, 1.0f), just, false);
    g.setColour (ink);
    g.drawText (text, area, just, false);
}

void FoundryLookAndFeel::drawGroove (Graphics& g, Point<float> a, Point<float> b)
{
    const bool horizontal = std::abs (a.y - b.y) < std::abs (a.x - b.x);
    const auto offset = horizontal ? Point<float> (0.0f, 1.2f) : Point<float> (1.2f, 0.0f);

    g.setColour (Colours::black.withAlpha (0.38f));
    g.drawLine ({ a, b }, 1.2f);
    g.setColour (Colours::white.withAlpha (0.45f));
    g.drawLine ({ a + offset, b + offset }, 1.0f);
}

void FoundryLookAndFeel::drawScrew (Graphics& g, Point<float> c, float r, float slotAngle)
{
    // countersink shadow
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillEllipse (Rectangle<float> (r * 2.5f, r * 2.5f).withCentre (c.translated (0.0f, 0.6f)));

    ColourGradient head (Colour (0xffe4e1da), c.x - r * 0.6f, c.y - r * 0.8f,
                         Colour (0xff6b6862), c.x + r * 0.7f, c.y + r, true);
    g.setGradientFill (head);
    g.fillEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c));

    g.setColour (Colours::black.withAlpha (0.5f));
    g.drawEllipse (Rectangle<float> (r * 2.0f, r * 2.0f).withCentre (c), 0.8f);

    const auto dir = Point<float> (std::cos (slotAngle), std::sin (slotAngle)) * (r * 0.85f);
    g.setColour (Colour (0xff2e2c29));
    g.drawLine ({ c - dir, c + dir }, r * 0.32f);
    g.setColour (Colours::white.withAlpha (0.35f));
    g.drawLine ({ c - dir + Point<float> (0.0f, r * 0.2f), c + dir + Point<float> (0.0f, r * 0.2f) }, r * 0.1f);
}

Image FoundryLookAndFeel::makeBrushedTexture (int width, int height, Colour base, uint32 seed)
{
    Image img (Image::RGB, width, height, false);
    Random rng ((int64) seed);

    std::vector<float> noise ((size_t) width), streak ((size_t) width);

    // a box blur along x turns white noise into long brushed streaks
    auto blur = [width] (const std::vector<float>& src, std::vector<float>& dst, int radius)
    {
        float sum = 0.0f;
        for (int i = -radius; i <= radius; ++i)
            sum += src[(size_t) jlimit (0, width - 1, i)];

        for (int x = 0; x < width; ++x)
        {
            dst[(size_t) x] = sum / (float) (2 * radius + 1);
            sum += src[(size_t) jlimit (0, width - 1, x + radius + 1)];
            sum -= src[(size_t) jlimit (0, width - 1, x - radius)];
        }
    };

    const float br = base.getFloatRed(), bg = base.getFloatGreen(), bb = base.getFloatBlue();
    Image::BitmapData data (img, Image::BitmapData::writeOnly);
    float rowTone = 0.0f;

    for (int y = 0; y < height; ++y)
    {
        // neighbouring rows are related, so streaks look like real brushing
        rowTone = rowTone * 0.6f + (rng.nextFloat() - 0.5f) * 0.05f;

        for (auto& n : noise)
            n = rng.nextFloat() - 0.5f;

        blur (noise, streak, 30);

        for (int x = 0; x < width; ++x)
        {
            const float grain = (rng.nextFloat() - 0.5f) * 0.035f;
            const float v = 1.0f + rowTone + streak[(size_t) x] * 0.9f + grain;

            data.setPixelColour (x, y, Colour::fromFloatRGBA (jlimit (0.0f, 1.0f, br * v),
                                                              jlimit (0.0f, 1.0f, bg * v),
                                                              jlimit (0.0f, 1.0f, bb * v), 1.0f));
        }
    }

    return img;
}

void FoundryLookAndFeel::drawRotarySlider (Graphics& g, int x, int y, int width, int height,
                                           float pos, float startAngle, float endAngle, Slider&)
{
    const auto area   = Rectangle<float> ((float) x, (float) y, (float) width, (float) height);
    const float r     = jmin (area.getWidth(), area.getHeight()) * 0.5f - 4.0f;
    const auto c      = area.getCentre();
    const float angle = startAngle + pos * (endAngle - startAngle);

    auto circle = [&c] (float radius) { return Rectangle<float> (radius * 2.0f, radius * 2.0f).withCentre (c); };

    // ---- soft drop shadow --------------------------------------------------
    for (int i = 4; i >= 1; --i)
    {
        g.setColour (Colours::black.withAlpha (0.07f * (float) (5 - i)));
        g.fillEllipse (circle (r + (float) i * 1.1f).translated (0.0f, r * 0.10f));
    }

    // ---- knurled skirt -----------------------------------------------------
    g.setGradientFill (ColourGradient (Colour (0xff3a3835), c.x, c.y - r,
                                       Colour (0xff0e0d0c), c.x, c.y + r, false));
    g.fillEllipse (circle (r));

    constexpr int ridges = 64;
    for (int i = 0; i < ridges; ++i)
    {
        const float a  = MathConstants<float>::twoPi * (float) i / (float) ridges;
        const auto dir = Point<float> (std::sin (a), -std::cos (a));
        const float lit = 0.5f + 0.5f * std::cos (a + 0.6f);   // light from upper left

        g.setColour (Colours::white.withAlpha (0.04f + 0.14f * lit));
        g.drawLine ({ c + dir * (r * 0.80f), c + dir * (r - 0.8f) }, 1.0f);
    }

    g.setColour (Colours::black.withAlpha (0.8f));
    g.drawEllipse (circle (r), 1.0f);

    // ---- bakelite body -----------------------------------------------------
    const float bodyR = r * 0.78f;
    g.setGradientFill (ColourGradient (Colour (0xff4a4744), c.x - bodyR * 0.5f, c.y - bodyR * 0.7f,
                                       Colour (0xff121110), c.x + bodyR * 0.5f, c.y + bodyR, true));
    g.fillEllipse (circle (bodyR));
    g.setColour (Colours::white.withAlpha (0.12f));
    g.drawEllipse (circle (bodyR - 0.5f), 1.0f);

    // ---- brushed aluminium cap --------------------------------------------
    const float capR = r * 0.52f;
    g.setColour (Colour (0xffa9a7a2));
    g.fillEllipse (circle (capR));

    // concentric spin-brushing
    Random rng (7);
    for (float rr = capR; rr > 1.0f; rr -= 0.9f)
    {
        g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.05f + rng.nextFloat() * 0.06f));
        g.drawEllipse (circle (rr), 0.7f);
    }

    // anisotropic "bow-tie" reflection typical of spun metal
    constexpr int wedges = 72;
    for (int i = 0; i < wedges; ++i)
    {
        const float a0 = MathConstants<float>::twoPi * (float) i / (float) wedges;
        const float a1 = a0 + MathConstants<float>::twoPi / (float) wedges + 0.01f;
        const float s  = std::pow (std::abs (std::cos (a0 + 0.75f)), 6.0f);

        Path wedge;
        wedge.addPieSegment (circle (capR), a0, a1, 0.0f);
        g.setColour (Colours::white.withAlpha (0.42f * s));
        g.fillPath (wedge);
        g.setColour (Colours::black.withAlpha (0.10f * (1.0f - s)));
        g.fillPath (wedge);
    }

    g.setColour (Colours::black.withAlpha (0.55f));
    g.drawEllipse (circle (capR), 1.0f);

    // ---- pointer -----------------------------------------------------------
    const auto dir   = Point<float> (std::sin (angle), -std::cos (angle));
    const auto start = c + dir * (capR + 1.5f);
    const auto end   = c + dir * (r * 0.95f);

    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawLine ({ start, end }, r * 0.10f);
    g.setColour (Palette::cream);
    g.drawLine ({ start, end }, r * 0.055f);

    // engraved dot on the cap
    g.setColour (Colour (0xff3b3935));
    g.fillEllipse (Rectangle<float> (r * 0.09f, r * 0.09f).withCentre (c + dir * (capR * 0.68f)));
}
