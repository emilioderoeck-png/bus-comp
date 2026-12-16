#include "PluginEditor.h"

using namespace juce;
using LAF = FoundryLookAndFeel;

namespace
{
    constexpr float rotaryStart = MathConstants<float>::pi * 1.25f;   // 7:30 o'clock
    constexpr float rotaryEnd   = MathConstants<float>::pi * 2.75f;   // 4:30 o'clock

    struct Tick { float value; const char* label; };

    struct KnobSpec
    {
        const char* paramID;
        const char* title;
        std::vector<Tick> ticks;
    };

    const std::array<KnobSpec, 6>& knobSpecs()
    {
        static const std::array<KnobSpec, 6> specs {{
            { ParamIDs::threshold, "THRESHOLD", { { -15, "-15" }, { -10, "-10" }, { -5, "-5" }, { 0, "0" },
                                                  { 5, "+5" }, { 10, "+10" }, { 15, "+15" } } },
            { ParamIDs::ratio,     "RATIO",     { { 2, "2" }, { 3, "" }, { 4, "4" }, { 6, "6" }, { 8, "" }, { 10, "10" } } },
            { ParamIDs::makeup,    "MAKE-UP",   { { -15, "-15" }, { -10, "-10" }, { -5, "-5" }, { 0, "0" },
                                                  { 5, "+5" }, { 10, "+10" }, { 15, "+15" } } },
            { ParamIDs::attack,    "ATTACK ms", { { 0.1f, ".1" }, { 0.3f, ".3" }, { 1, "1" }, { 3, "3" }, { 10, "10" }, { 30, "30" } } },
            { ParamIDs::release,   "RELEASE s", { { 0.1f, ".1" }, { 0.3f, ".3" }, { 0.6f, ".6" }, { 1.2f, "1.2" }, { 1.3f, "AUTO" } } },
            { ParamIDs::mix,       "MIX",       { { 0, "DRY" }, { 25, "" }, { 50, "50" }, { 75, "" }, { 100, "WET" } } },
        }};
        return specs;
    }

    Point<float> onArc (Point<float> centre, float radius, float angle)
    {
        return centre + Point<float> (std::sin (angle), -std::cos (angle)) * radius;
    }
}

//==============================================================================
FacePlate::FacePlate (AudioProcessorValueTreeState& state) : apvts (state)
{
    setInterceptsMouseClicks (false, false);
    // texture made at 2x so it stays crisp on Retina screens
    brushed = LAF::makeBrushedTexture (Layout::width * 2, Layout::height * 2, Palette::panel, 0x5eed);
    setBufferedToImage (true);
}

void FacePlate::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    // ---- brushed panel + lighting -------------------------------------------
    g.drawImage (brushed, b);

    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.16f), 0.0f, 0.0f,
                                       Colours::black.withAlpha (0.20f), 0.0f, b.getBottom(), false));
    g.fillRect (b);

    // vignette
    g.setGradientFill (ColourGradient (Colours::transparentBlack, b.getCentreX(), b.getCentreY(),
                                       Colours::black.withAlpha (0.28f), 0.0f, 0.0f, true));
    g.fillRect (b);

    // a little patina: faint, soft-edged smudges
    Random rng (42);
    for (int i = 0; i < 26; ++i)
    {
        const auto c   = Point<float> (rng.nextFloat() * b.getWidth(), rng.nextFloat() * b.getHeight());
        const float rr = 20.0f + rng.nextFloat() * 70.0f;
        g.setGradientFill (ColourGradient (Colour (0xff3d3020).withAlpha (0.035f + rng.nextFloat() * 0.03f), c.x, c.y,
                                           Colours::transparentBlack, c.x + rr, c.y, true));
        g.fillEllipse (Rectangle<float> (rr * 2.0f, rr * 2.0f).withCentre (c));
    }

    // fine scratches
    for (int i = 0; i < 40; ++i)
    {
        const auto p   = Point<float> (rng.nextFloat() * b.getWidth(), Layout::headerHeight + rng.nextFloat() * (b.getHeight() - Layout::headerHeight));
        const float a  = (rng.nextFloat() - 0.5f) * 0.6f;
        const float len = 6.0f + rng.nextFloat() * 30.0f;
        g.setColour ((rng.nextBool() ? Colours::white : Colours::black).withAlpha (0.06f + rng.nextFloat() * 0.06f));
        g.drawLine ({ p, p + Point<float> (std::cos (a), std::sin (a)) * len }, 0.5f);
    }

    // ---- dark anodised header strip ----------------------------------------
    const auto header = b.withHeight ((float) Layout::headerHeight);
    g.setColour (Palette::header.withAlpha (0.90f));
    g.fillRect (header);
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.07f), 0.0f, 0.0f,
                                       Colours::transparentWhite, 0.0f, header.getBottom(), false));
    g.fillRect (header);
    g.setColour (Palette::brass);
    g.fillRect (header.withY (header.getBottom() - 3.0f).withHeight (1.5f));
    g.setColour (Colours::black.withAlpha (0.5f));
    g.fillRect (header.withY (header.getBottom() - 1.5f).withHeight (1.5f));

    g.setColour (Palette::cream);
    g.setFont (LAF::labelFont (27.0f, true, 0.32f));
    g.drawText ("FOUNDRY", header.withTrimmedLeft (40.0f).withTrimmedBottom (4.0f), Justification::centredLeft, false);

    g.setColour (Palette::brass);
    g.setFont (LAF::labelFont (10.0f, true, 0.3f));
    g.drawText ("AUDIO WORKS", header.withTrimmedLeft (236.0f).withTrimmedBottom (1.0f), Justification::centredLeft, false);

    g.setColour (Palette::cream);
    g.setFont (LAF::labelFont (15.0f, true, 0.26f));
    g.drawText ("STEREO BUS COMPRESSOR", header.withTrimmedRight (44.0f).withTrimmedBottom (24.0f), Justification::bottomRight, false);
    g.setColour (Palette::cream.withAlpha (0.55f));
    g.setFont (LAF::labelFont (9.5f, false, 0.3f));
    g.drawText ("MODEL FBC-1  /  VCA", header.withTrimmedRight (44.0f).withTrimmedTop (36.0f), Justification::topRight, false);

    // ---- grooves dividing the sections ---------------------------------------
    LAF::drawGroove (g, { 312.0f, 74.0f }, { 312.0f, b.getBottom() - 22.0f });
    LAF::drawGroove (g, { 336.0f, Layout::knobCell (3).getY() - 2.0f }, { b.getRight() - 28.0f, Layout::knobCell (3).getY() - 2.0f });
    LAF::drawGroove (g, { 32.0f, 290.0f }, { 296.0f, 290.0f });

    // ---- knob scales and titles --------------------------------------------
    for (int i = 0; i < (int) knobSpecs().size(); ++i)
    {
        const auto& spec = knobSpecs()[(size_t) i];
        const auto c     = Layout::knobCentre (i);
        const auto cell  = Layout::knobCell (i);
        auto* param      = apvts.getParameter (spec.paramID);

        LAF::drawEngravedText (g, spec.title, cell.withHeight (20.0f).withY (cell.getY() + 2.0f),
                               LAF::labelFont (12.5f, true, 0.22f), Justification::centred);

        // fine graduation dots
        constexpr int dots = 31;
        for (int d = 0; d < dots; ++d)
        {
            const float a = rotaryStart + (rotaryEnd - rotaryStart) * (float) d / (float) (dots - 1);
            g.setColour (Palette::ink.withAlpha (0.55f));
            g.fillEllipse (Rectangle<float> (1.6f, 1.6f).withCentre (onArc (c, Layout::knobRadius + 6.0f, a)));
        }

        for (const auto& t : spec.ticks)
        {
            const float a = rotaryStart + (rotaryEnd - rotaryStart) * param->convertTo0to1 (t.value);

            g.setColour (Colours::white.withAlpha (0.4f));
            g.drawLine ({ onArc (c, Layout::knobRadius + 4.0f, a).translated (0.0f, 1.0f),
                          onArc (c, Layout::knobRadius + 11.0f, a).translated (0.0f, 1.0f) }, 1.6f);
            g.setColour (Palette::ink);
            g.drawLine ({ onArc (c, Layout::knobRadius + 4.0f, a), onArc (c, Layout::knobRadius + 11.0f, a) }, 1.6f);

            if (*t.label != 0)
            {
                const auto p = onArc (c, Layout::knobRadius + 22.0f, a);
                LAF::drawEngravedText (g, t.label, Rectangle<float> (40.0f, 14.0f).withCentre (p),
                                       LAF::labelFont (10.5f, true, 0.02f), Justification::centred);
            }
        }
    }

    // ---- switch + sidechain filter engravings ----------------------------------
    auto engraveSwitch = [&g] (Rectangle<float> sw, const char* title)
    {
        LAF::drawEngravedText (g, title, { sw.getX() - 10.0f, sw.getY() - 20.0f, sw.getWidth() + 20.0f, 16.0f },
                               LAF::labelFont (11.5f, true, 0.2f), Justification::centred);
        LAF::drawEngravedText (g, "ON",  { sw.getX() + 46.0f, sw.getY() + 35.0f, 34.0f, 14.0f },
                               LAF::labelFont (9.5f), Justification::centredLeft);
        LAF::drawEngravedText (g, "OFF", { sw.getX() + 46.0f, sw.getY() + 103.0f, 34.0f, 14.0f },
                               LAF::labelFont (9.5f), Justification::centredLeft);
    };
    engraveSwitch (Layout::inSwitch(), "COMP IN");
    engraveSwitch (Layout::analogSwitch(), "ANALOG");

    {
        const auto c = Layout::hpfCentre();
        LAF::drawEngravedText (g, "S/C HPF", { c.x - 44.0f, Layout::inSwitch().getY() - 20.0f, 88.0f, 16.0f },
                               LAF::labelFont (11.5f, true, 0.2f), Justification::centred);

        const auto& choices = hpfChoices();
        for (int i = 0; i < choices.size(); ++i)
        {
            const float a = rotaryStart + (rotaryEnd - rotaryStart) * (float) i / (float) (choices.size() - 1);
            g.setColour (Palette::ink);
            g.drawLine ({ onArc (c, Layout::hpfRadius + 3.0f, a), onArc (c, Layout::hpfRadius + 7.0f, a) }, 1.4f);
            LAF::drawEngravedText (g, choices[i], Rectangle<float> (30.0f, 12.0f).withCentre (onArc (c, Layout::hpfRadius + 16.0f, a)),
                                   LAF::labelFont (8.5f, true, 0.0f), Justification::centred);
        }

        LAF::drawEngravedText (g, "Hz", Rectangle<float> (30.0f, 12.0f).withCentre (c.translated (0.0f, Layout::hpfRadius + 14.0f)),
                               LAF::labelFont (8.5f, true, 0.1f), Justification::centred);
    }

    LAF::drawEngravedText (g, "STEREO VCA  -  FBC-1", { 32.0f, b.getBottom() - 26.0f, 264.0f, 14.0f },
                           LAF::labelFont (8.5f, false, 0.25f), Justification::centred, Palette::ink.withAlpha (0.6f));

    // ---- screws ------------------------------------------------------------------
    LAF::drawScrew (g, { 16.0f, 16.0f }, 6.0f, 0.4f);
    LAF::drawScrew (g, { b.getRight() - 16.0f, 16.0f }, 6.0f, 1.9f);
    LAF::drawScrew (g, { 16.0f, b.getBottom() - 16.0f }, 6.0f, 2.6f);
    LAF::drawScrew (g, { b.getRight() - 16.0f, b.getBottom() - 16.0f }, 6.0f, 0.9f);

    // ---- bevelled edge -----------------------------------------------------------
    g.setColour (Colours::white.withAlpha (0.35f));
    g.drawLine (0.5f, 0.5f, b.getRight(), 0.5f, 1.0f);
    g.drawLine (0.5f, 0.5f, 0.5f, b.getBottom(), 1.0f);
    g.setColour (Colours::black.withAlpha (0.6f));
    g.drawLine (0.0f, b.getBottom() - 0.5f, b.getRight(), b.getBottom() - 0.5f, 1.0f);
    g.drawLine (b.getRight() - 0.5f, 0.0f, b.getRight() - 0.5f, b.getBottom(), 1.0f);
}

//==============================================================================
GainReductionMeter::GainReductionMeter (BusCompProcessor& p) : processor (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (60);
}

float GainReductionMeter::toNormalised (float grDb)
{
    // the hardware meter is linear in dB: 0..20 dB across the scale
    return jlimit (0.0f, 20.0f, grDb) / 20.0f;
}

void GainReductionMeter::timerCallback()
{
    const float target = -processor.takeGainReductionDb();

    // moving-coil movement: a damped mass on a spring (about 2.5 Hz, slightly under-damped)
    constexpr float w = 2.0f * MathConstants<float>::pi * 2.5f, zeta = 0.72f;
    constexpr int   steps = 8;
    constexpr float dt = 1.0f / (60.0f * (float) steps);

    for (int i = 0; i < steps; ++i)
    {
        const float accel = w * w * (target - needle) - 2.0f * zeta * w * velocity;
        velocity += accel * dt;
        needle   += velocity * dt;
    }

    needle = jlimit (-0.6f, 21.0f, needle);   // the needle rests on its end stops

    if (std::abs (needle - paintedDb) > 0.01f)
    {
        paintedDb = needle;
        repaint();
    }
}

void GainReductionMeter::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    // ---- chrome bezel -------------------------------------------------------------
    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillRoundedRectangle (b.translated (0.0f, 2.0f), 9.0f);
    g.setGradientFill (ColourGradient (Colour (0xffe9e7e2), 0.0f, b.getY(),
                                       Colour (0xff55524c), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b.reduced (1.0f), 8.0f);
    g.setColour (Colour (0xff141312));
    g.fillRoundedRectangle (b.reduced (7.0f), 5.0f);

    const auto face = b.reduced (10.0f);

    Graphics::ScopedSaveState save (g);
    Path facePath;
    facePath.addRoundedRectangle (face, 3.0f);
    g.reduceClipRegion (facePath);

    // ---- warm back-lit face ------------------------------------------------------
    g.setGradientFill (ColourGradient (Palette::meterFace, face.getCentreX(), face.getBottom() - 10.0f,
                                       Colour (0xffc9b27e), face.getX(), face.getY(), true));
    g.fillRect (face);

    const auto pivot = Point<float> (face.getCentreX(), face.getBottom() + face.getHeight() * 0.62f);
    const float R    = face.getHeight() * 1.05f;
    const float span = 0.56f;   // radians either side of vertical
    auto angleFor = [span] (float grDb) { return span - 2.0f * span * toNormalised (grDb); };

    // scale arc
    Path arc;
    arc.addCentredArc (pivot.x, pivot.y, R, R, 0.0f, angleFor (20.0f), angleFor (0.0f), true);
    g.setColour (Palette::ink);
    g.strokePath (arc, PathStrokeType (1.3f));

    Path red;
    red.addCentredArc (pivot.x, pivot.y, R - 3.0f, R - 3.0f, 0.0f, angleFor (20.0f), angleFor (10.0f), true);
    g.setColour (Palette::needleRed);
    g.strokePath (red, PathStrokeType (5.0f));

    for (int v = 1; v < 20; ++v)
    {
        if (v % 4 == 0) continue;
        const float a = angleFor ((float) v);
        g.setColour (v >= 10 ? Palette::needleRed : Palette::ink);
        g.drawLine ({ onArc (pivot, R, a), onArc (pivot, R + (v % 2 == 0 ? 7.0f : 4.5f), a) }, 1.0f);
    }

    const std::pair<float, const char*> major[] = { { 0, "0" }, { 4, "4" }, { 8, "8" }, { 12, "12" }, { 16, "16" }, { 20, "20" } };
    for (auto [v, label] : major)
    {
        const float a = angleFor (v);
        g.setColour (v >= 10.0f ? Palette::needleRed : Palette::ink);
        g.drawLine ({ onArc (pivot, R, a), onArc (pivot, R + 10.0f, a) }, 1.6f);
        g.setFont (LAF::labelFont (11.5f, true, 0.0f));
        g.drawText (label, Rectangle<float> (30.0f, 14.0f).withCentre (onArc (pivot, R + 20.0f, a)), Justification::centred);
    }

    g.setColour (Palette::ink.withAlpha (0.85f));
    g.setFont (LAF::labelFont (10.0f, true, 0.25f));
    g.drawText ("GAIN REDUCTION  dB", face.withTrimmedBottom (34.0f), Justification::centredBottom);

    // ---- needle --------------------------------------------------------------------
    const float a   = span - 2.0f * span * (needle / 20.0f);
    const auto tip  = onArc (pivot, R + 14.0f, a);
    g.setColour (Colours::black.withAlpha (0.18f));
    g.drawLine ({ pivot.translated (3.0f, 2.0f), tip.translated (3.0f, 2.0f) }, 1.8f);
    g.setColour (Colour (0xff181614));
    g.drawLine ({ pivot, tip }, 1.6f);

    // pivot housing
    const auto housing = face.withTop (face.getBottom() - 26.0f);
    g.setGradientFill (ColourGradient (Colour (0xff2b2926), 0.0f, housing.getY(),
                                       Colour (0xff0d0c0b), 0.0f, housing.getBottom(), false));
    g.fillRect (housing);
    g.setColour (Palette::brass.withAlpha (0.8f));
    g.setFont (LAF::labelFont (8.5f, true, 0.35f));
    g.drawText ("FOUNDRY  VU-GR", housing, Justification::centred);

    // ---- glass reflection + inner shadow ------------------------------------------
    g.setGradientFill (ColourGradient (Colours::white.withAlpha (0.28f), 0.0f, face.getY(),
                                       Colours::transparentWhite, 0.0f, face.getY() + face.getHeight() * 0.5f, false));
    g.fillRect (face.withHeight (face.getHeight() * 0.5f));
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawRoundedRectangle (face.translated (0.0f, 1.0f), 3.0f, 2.0f);
}

//==============================================================================
ToggleSwitch::ToggleSwitch (const String& name, Colour lampColour, const String& tip)
    : Button (name), lamp (lampColour)
{
    setClickingTogglesState (true);
    setMouseCursor (MouseCursor::PointingHandCursor);
    setTooltip (tip);
}

void ToggleSwitch::paintButton (Graphics& g, bool highlighted, bool)
{
    const auto b  = getLocalBounds().toFloat();
    const bool on = getToggleState();

    // ---- jewel pilot lamp ------------------------------------------------------------
    const auto lc = Point<float> (b.getX() + 28.0f, b.getY() + 15.0f);

    if (on)
    {
        g.setGradientFill (ColourGradient (lamp.withAlpha (0.5f), lc.x, lc.y, lamp.withAlpha (0.0f), lc.x + 30.0f, lc.y, true));
        g.fillEllipse (Rectangle<float> (60.0f, 60.0f).withCentre (lc));
    }

    g.setGradientFill (ColourGradient (Colour (0xffecebe7), lc.x - 8.0f, lc.y - 10.0f, Colour (0xff4f4c47), lc.x + 8.0f, lc.y + 10.0f, false));
    g.fillEllipse (Rectangle<float> (26.0f, 26.0f).withCentre (lc));
    g.setColour (Colour (0xff1a1917));
    g.fillEllipse (Rectangle<float> (20.0f, 20.0f).withCentre (lc));

    const auto lens = Rectangle<float> (16.0f, 16.0f).withCentre (lc);
    g.setGradientFill (ColourGradient (on ? lamp.brighter (0.9f) : lamp.darker (1.6f), lc.x - 2.0f, lc.y - 2.0f,
                                       on ? lamp.darker (0.3f) : lamp.darker (2.6f), lc.x + 8.0f, lc.y + 8.0f, true));
    g.fillEllipse (lens);

    for (int i = 0; i < 8; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 8.0f;
        Path facet;
        facet.addPieSegment (lens, a, a + MathConstants<float>::twoPi / 8.0f, 0.35f);
        g.setColour ((i % 2 == 0 ? Colours::white : Colours::black).withAlpha (on ? 0.10f : 0.14f));
        g.fillPath (facet);
    }

    g.setColour (Colours::white.withAlpha (on ? 0.85f : 0.3f));
    g.fillEllipse (Rectangle<float> (4.0f, 3.0f).withCentre (lc.translated (-3.0f, -4.0f)));

    // ---- toggle: hex nut + bat handle -------------------------------------------------
    const auto c = Point<float> (b.getX() + 28.0f, b.getY() + 76.0f);

    Path nut;
    for (int i = 0; i < 6; ++i)
    {
        const float a = MathConstants<float>::twoPi * (float) i / 6.0f + 0.52f;
        const auto  p = c + Point<float> (std::cos (a), std::sin (a)) * 19.0f;
        i == 0 ? nut.startNewSubPath (p) : nut.lineTo (p);
    }
    nut.closeSubPath();

    g.setColour (Colours::black.withAlpha (0.35f));
    g.fillPath (nut, AffineTransform::translation (1.5f, 3.0f));
    g.setGradientFill (ColourGradient (Colour (0xfff2f0ec), c.x - 16.0f, c.y - 16.0f, Colour (0xff5d5a55), c.x + 16.0f, c.y + 18.0f, false));
    g.fillPath (nut);
    g.setColour (Colours::black.withAlpha (0.4f));
    g.strokePath (nut, PathStrokeType (0.8f));

    g.setGradientFill (ColourGradient (Colour (0xff3a3835), c.x, c.y - 9.0f, Colour (0xff0e0d0c), c.x, c.y + 9.0f, false));
    g.fillEllipse (Rectangle<float> (17.0f, 17.0f).withCentre (c));

    const float dir = on ? -1.0f : 1.0f;
    const auto  tip = c + Point<float> (0.0f, dir * 33.0f);

    Path lever;
    lever.startNewSubPath (c.x - 3.5f, c.y);
    lever.lineTo (tip.x - 5.0f, tip.y);
    lever.lineTo (tip.x + 5.0f, tip.y);
    lever.lineTo (c.x + 3.5f, c.y);
    lever.closeSubPath();

    g.setColour (Colours::black.withAlpha (0.30f));
    g.fillPath (lever, AffineTransform::translation (4.0f, 5.0f));
    g.fillEllipse (Rectangle<float> (13.0f, 13.0f).withCentre (tip.translated (4.0f, 5.0f)));

    g.setGradientFill (ColourGradient (Colour (0xff6e6b66), c.x - 5.0f, 0.0f, Colour (0xfff7f6f3), c.x + 1.0f, 0.0f, false));
    g.fillPath (lever);
    g.setGradientFill (ColourGradient (Colours::white, tip.x - 3.0f, tip.y - 3.0f, Colour (0xff6a6762), tip.x + 5.0f, tip.y + 5.0f, true));
    g.fillEllipse (Rectangle<float> (13.0f, 13.0f).withCentre (tip));
    g.setColour (Colours::black.withAlpha (0.35f));
    g.drawEllipse (Rectangle<float> (13.0f, 13.0f).withCentre (tip), 0.7f);

    if (highlighted)
    {
        g.setColour (Colours::white.withAlpha (0.05f));
        g.fillRoundedRectangle (b, 6.0f);
    }
}

//==============================================================================
void ValueReadout::paint (Graphics& g)
{
    const auto b = getLocalBounds().toFloat();

    g.setColour (Colours::white.withAlpha (0.4f));
    g.fillRoundedRectangle (b.translated (0.0f, 1.0f), 3.0f);
    g.setGradientFill (ColourGradient (Colour (0xff0b0a09), 0.0f, b.getY(), Colour (0xff24211e), 0.0f, b.getBottom(), false));
    g.fillRoundedRectangle (b, 3.0f);

    g.setColour (Palette::lampOn.withAlpha (0.92f));
    g.setFont (LAF::labelFont (11.5f, true, 0.06f));
    g.drawText (text, b, Justification::centred, false);
}

//==============================================================================
BusCompEditor::BusCompEditor (BusCompProcessor& p)
    : AudioProcessorEditor (&p), processorRef (p), facePlate (p.apvts), meter (p),
      inSwitch ("Comp In", Colour (0xffff4a36), "Turns the compressor on or off (Make-Up stays active, like the hardware)"),
      analogSwitch ("Analog", Palette::lampOn, "Adds very gentle analog-style saturation for warmth")
{
    setLookAndFeel (&lookAndFeel);

    addAndMakeVisible (content);
    content.setBounds (0, 0, Layout::width, Layout::height);

    content.addAndMakeVisible (facePlate);
    facePlate.setBounds (content.getLocalBounds());

    content.addAndMakeVisible (meter);
    meter.setBounds (Layout::meter().toNearestInt());

    content.addAndMakeVisible (inSwitch);
    inSwitch.setBounds (Layout::inSwitch().toNearestInt());
    inAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::compIn, inSwitch);

    content.addAndMakeVisible (analogSwitch);
    analogSwitch.setBounds (Layout::analogSwitch().toNearestInt());
    analogAttachment = std::make_unique<AudioProcessorValueTreeState::ButtonAttachment> (p.apvts, ParamIDs::analog, analogSwitch);

    hpfKnob.setSliderStyle (Slider::RotaryVerticalDrag);
    hpfKnob.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
    hpfKnob.setRotaryParameters (rotaryStart, rotaryEnd, true);
    hpfKnob.setMouseDragSensitivity (120);
    hpfKnob.setMouseCursor (MouseCursor::UpDownResizeCursor);
    hpfKnob.setDoubleClickReturnValue (true, 0.0);
    hpfKnob.setTooltip ("Sidechain high-pass: stops bass from pumping the compressor");
    hpfKnob.setBounds (Rectangle<int> ((int) (Layout::hpfRadius * 2.0f + 8.0f), (int) (Layout::hpfRadius * 2.0f + 8.0f))
                           .withCentre (Layout::hpfCentre().toInt()));
    content.addAndMakeVisible (hpfKnob);
    hpfAttachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, ParamIDs::hpf, hpfKnob);

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        auto& k          = knobs[i];
        const auto& spec = knobSpecs()[i];
        auto* param      = p.apvts.getParameter (spec.paramID);

        k.slider.setSliderStyle (Slider::RotaryVerticalDrag);
        k.slider.setTextBoxStyle (Slider::NoTextBox, false, 0, 0);
        k.slider.setRotaryParameters (rotaryStart, rotaryEnd, true);
        k.slider.setMouseDragSensitivity (260);
        k.slider.setMouseCursor (MouseCursor::UpDownResizeCursor);
        k.slider.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        k.slider.setTooltip ("Drag up/down. Double-click to reset.");

        const auto c = Layout::knobCentre ((int) i);
        const auto d = (int) (Layout::knobRadius * 2.0f + 8.0f);
        k.slider.setBounds (Rectangle<int> (d, d).withCentre (c.toInt()));
        content.addAndMakeVisible (k.slider);

        k.readout.setBounds (Rectangle<int> (74, 20).withCentre ({ (int) c.x, (int) (c.y + 72.0f) }));
        content.addAndMakeVisible (k.readout);

        k.attachment = std::make_unique<AudioProcessorValueTreeState::SliderAttachment> (p.apvts, spec.paramID, k.slider);

        auto update = [&k, param]
        {
            k.readout.setText (param->getText (param->convertTo0to1 ((float) k.slider.getValue()), 16));
        };
        k.slider.onValueChange = update;
        update();
    }

    // The window can be resized from the corner; the faceplate keeps its proportions.
    setResizable (true, true);
    setResizeLimits (Layout::width * 3 / 4, Layout::height * 3 / 4, Layout::width * 2, Layout::height * 2);
    if (auto* c = getConstrainer())
        c->setFixedAspectRatio ((double) Layout::width / (double) Layout::height);

    setSize (Layout::width, Layout::height);
}

BusCompEditor::~BusCompEditor()
{
    setLookAndFeel (nullptr);
}

void BusCompEditor::resized()
{
    const float scale = (float) getWidth() / (float) Layout::width;
    content.setTransform (AffineTransform::scale (scale));
}
