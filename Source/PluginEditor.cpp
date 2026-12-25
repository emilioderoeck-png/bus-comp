#include "PluginEditor.h"

namespace
{
    struct KnobSpec
    {
        const char* id;
        const char* title;
        float x, y, radius;                   // centre and size of the knob
        std::array<const char*, 7> marks;     // evenly spaced scale legends
        int numMarks;
    };

    // Same order as BusCompEditor::knobs.
    const std::array<KnobSpec, 7> knobSpecs {{
        { ParamIDs::threshold, "THRESHOLD",  112.0f, 328.0f, 36.0f, { "-15", "-10", "-5", "0", "5", "10", "15" }, 7 },
        { ParamIDs::makeup,    "MAKE-UP",    328.0f, 328.0f, 36.0f, { "-15", "-10", "-5", "0", "5", "10", "15" }, 7 },
        { ParamIDs::attack,    "ATTACK  ms", 112.0f, 462.0f, 36.0f, { ".1", ".3", "1", "3", "10", "30" }, 6 },
        { ParamIDs::release,   "RELEASE  s", 328.0f, 462.0f, 36.0f, { ".1", ".3", ".6", "1.2", "AUTO" }, 5 },
        { ParamIDs::ratio,     "RATIO",      112.0f, 592.0f, 36.0f, { "2", "4", "10" }, 3 },
        { ParamIDs::hpf,       "S/C HPF  Hz",328.0f, 592.0f, 36.0f, { "OFF", "30", "60", "106", "125", "185" }, 6 },
        { ParamIDs::mix,       "MIX  %",     220.0f, 722.0f, 27.0f, { "0", "25", "50", "75", "100" }, 5 } }};

    const juce::Rectangle<float> meterBezel { 34.0f, 64.0f, 372.0f, 168.0f };

    void engrave (juce::Graphics& g, const juce::String& text, juce::Rectangle<float> area, float size)
    {
        g.setFont (Panel::font (size));
        g.setColour (juce::Colours::black.withAlpha (0.8f));
        g.drawText (text, area.translated (0.0f, -1.0f), juce::Justification::centred, false);
        g.setColour (Panel::legend);
        g.drawText (text, area, juce::Justification::centred, false);
    }
}

//==============================================================================
void Faceplate::paint (juce::Graphics& g)
{
    const float scale = juce::jmax (1.0f, g.getInternalContext().getPhysicalPixelScaleFactor());
    const int w = juce::roundToInt (Layout::width * scale);

    if (cache.isNull() || cache.getWidth() != w)
    {
        cache = juce::Image (juce::Image::RGB, w, juce::roundToInt (Layout::height * scale), true);
        render (cache, scale);
    }

    g.drawImage (cache, getLocalBounds().toFloat());
}

void Faceplate::render (juce::Image& image, float scale)
{
    juce::Graphics g (image);
    g.addTransform (juce::AffineTransform::scale (scale));
    const auto full = juce::Rectangle<float> ((float) Layout::width, (float) Layout::height);
    juce::Random random (1976);

    // dark, hammered and brushed steel
    g.setGradientFill ({ juce::Colour (0xff56534c), 0.0f, 0.0f, juce::Colour (0xff2b2925), full.getRight(), full.getBottom(), false });
    g.fillRect (full);

    for (int i = 0; i < 2600; ++i)
    {
        const float r = 2.0f + random.nextFloat() * 5.0f;
        const juce::Point<float> p (random.nextFloat() * full.getWidth(), random.nextFloat() * full.getHeight());
        g.setColour (juce::Colours::white.withAlpha (0.022f));
        g.fillEllipse (juce::Rectangle<float> (r, r).withCentre (p.translated (-0.8f, -0.8f)));
        g.setColour (juce::Colours::black.withAlpha (0.045f));
        g.fillEllipse (juce::Rectangle<float> (r, r).withCentre (p.translated (0.8f, 0.8f)));
    }

    for (int i = 0; i < 5200; ++i)
    {
        const float y = random.nextFloat() * full.getHeight(), x = random.nextFloat() * full.getWidth() - 30.0f;
        g.setColour ((random.nextBool() ? juce::Colours::white : juce::Colours::black).withAlpha (0.02f + 0.04f * random.nextFloat()));
        g.fillRect (x, y, 8.0f + random.nextFloat() * 70.0f, 0.55f);
    }

    // bevelled edge
    g.setColour (juce::Colours::white.withAlpha (0.25f));
    g.fillRect (0.0f, 0.0f, full.getWidth(), 2.0f);
    g.fillRect (0.0f, 0.0f, 2.0f, full.getHeight());
    g.setColour (juce::Colours::black.withAlpha (0.6f));
    g.fillRect (0.0f, full.getBottom() - 2.0f, full.getWidth(), 2.0f);
    g.fillRect (full.getRight() - 2.0f, 0.0f, 2.0f, full.getHeight());

    // name
    engrave (g, "FOUNDRY", { 0.0f, 10.0f, full.getWidth(), 28.0f }, 25.0f);
    g.setColour (Panel::brass);
    g.setFont (Panel::font (11.0f));
    g.drawText ("S T E R E O   B U S   C O M P R E S S O R", juce::Rectangle<float> (0.0f, 40.0f, full.getWidth(), 16.0f),
                juce::Justification::centred);

    for (float x : { 18.0f, full.getWidth() - 18.0f })
        for (float y : { 18.0f, full.getHeight() - 18.0f })
            Panel::drawScrew (g, { x, y }, 7.0f, random.nextFloat() * 3.14f);

    // recess behind the meter
    g.setColour (juce::Colours::black.withAlpha (0.55f));
    g.fillRoundedRectangle (meterBezel.expanded (6.0f), 10.0f);

    // grooves between sections
    for (float y : { 250.0f, 646.0f })
    {
        g.setColour (juce::Colours::black.withAlpha (0.6f));
        g.fillRect (22.0f, y, full.getWidth() - 44.0f, 2.0f);
        g.setColour (juce::Colours::white.withAlpha (0.18f));
        g.fillRect (22.0f, y + 2.0f, full.getWidth() - 44.0f, 1.0f);
    }

    for (const auto& k : knobSpecs)
    {
        const juce::Point<float> c (k.x, k.y);
        const bool isMix = k.radius < 30.0f;
        engrave (g, k.title, juce::Rectangle<float> (140.0f, 16.0f).withCentre ({ k.x, k.y - k.radius - (isMix ? 34.0f : 30.0f) }),
                 isMix ? 12.0f : 13.0f);

        for (int i = 0; i < k.numMarks; ++i)
        {
            const float a = juce::jmap ((float) i / (float) (k.numMarks - 1), Panel::startAngle, Panel::endAngle);
            g.setColour (Panel::legend.withAlpha (0.85f));
            g.drawLine ({ c.getPointOnCircumference (k.radius + 2.0f, a), c.getPointOnCircumference (k.radius + 7.0f, a) }, 1.5f);

            if (isMix && (i == 1 || i == 3))
                continue;

            engrave (g, k.marks[(size_t) i],
                     juce::Rectangle<float> (36.0f, 14.0f).withCentre (c.getPointOnCircumference (k.radius + (isMix ? 16.0f : 17.0f), a)),
                     11.0f);
        }
    }
}

//==============================================================================
GainReductionMeter::GainReductionMeter (BusCompProcessor& p) : processor (p)
{
    setInterceptsMouseClicks (false, false);
    startTimerHz (60);
}

void GainReductionMeter::timerCallback()
{
    const float target = juce::jlimit (0.0f, 21.0f, processor.takeGainReductionDb());
    const bool isIn = processor.apvts.getRawParameterValue (ParamIDs::compIn)->load() > 0.5f;

    // damped coil: about 100 ms to settle, with a touch of overshoot
    constexpr float dt = 1.0f / 60.0f, w = 2.0f * juce::MathConstants<float>::pi * 6.0f, zeta = 0.75f;
    for (int i = 0; i < 4; ++i)
    {
        velocity += (w * w * (target - needle) - 2.0f * zeta * w * velocity) * dt / 4.0f;
        needle += velocity * dt / 4.0f;
    }

    if (std::abs (needle - shown) > 0.03f || isIn != lit)
    {
        shown = needle;
        lit = isIn;
        repaint();
    }
}

void GainReductionMeter::paint (juce::Graphics& g)
{
    const auto bezel = getLocalBounds().toFloat();
    g.setGradientFill ({ juce::Colour (0xffd6d2c8), 0.0f, 0.0f, juce::Colour (0xff5d5a53), 0.0f, bezel.getBottom(), false });
    g.fillRoundedRectangle (bezel, 8.0f);
    g.setColour (juce::Colour (0xff0e0d0b));
    g.fillRoundedRectangle (bezel.reduced (7.0f), 5.0f);

    const auto face = bezel.reduced (12.0f);
    g.setGradientFill ({ juce::Colour (lit ? 0xfff8e6b4 : 0xffa89c80), face.getCentreX(), face.getCentreY(),
                         juce::Colour (lit ? 0xffd9b774 : 0xff7d735f), face.getX(), face.getY(), true });
    g.fillRoundedRectangle (face, 3.0f);

    const juce::Point<float> pivot (face.getCentreX(), face.getBottom() + 34.0f);
    const float radius = 144.0f;
    const auto angleFor = [] (float db) { return juce::jmap (db, 0.0f, 20.0f, -0.82f, 0.82f); };
    const auto ink = juce::Colour (0xff211b12);

    g.setColour (ink);
    juce::Path arc;
    arc.addCentredArc (pivot.x, pivot.y, radius, radius, 0.0f, angleFor (0.0f), angleFor (20.0f), true);
    g.strokePath (arc, juce::PathStrokeType (1.4f));

    for (int db = 0; db <= 20; ++db)
    {
        const float a = angleFor ((float) db);
        const bool major = db % 4 == 0;
        g.setColour (ink);
        g.drawLine ({ pivot.getPointOnCircumference (radius, a), pivot.getPointOnCircumference (radius + (major ? 11.0f : 6.0f), a) },
                    major ? 1.8f : 1.0f);

        if (major)
        {
            g.setFont (Panel::font (13.0f));
            g.drawText (juce::String (db), juce::Rectangle<float> (30.0f, 14.0f).withCentre (pivot.getPointOnCircumference (radius + 21.0f, a)),
                        juce::Justification::centred, false);
        }
    }

    g.setFont (Panel::font (12.0f));
    g.drawText ("COMPRESSION  dB", face.withTrimmedTop (face.getHeight() - 58.0f).withHeight (18.0f), juce::Justification::centred);

    {
        juce::Graphics::ScopedSaveState state (g);
        g.reduceClipRegion (face.toNearestInt());
        const float a = angleFor (juce::jlimit (-0.4f, 20.6f, needle));
        const auto tip = pivot.getPointOnCircumference (radius + 9.0f, a);
        g.setColour (juce::Colours::black.withAlpha (0.2f));
        g.drawLine ({ pivot.translated (3.0f, 3.0f), tip.translated (3.0f, 3.0f) }, 2.0f);
        g.setColour (juce::Colour (0xff9e1f14));
        g.drawLine ({ pivot, tip }, 1.8f);
    }

    // needle boss and glass reflection
    g.setColour (juce::Colour (0xff15130f));
    g.fillRoundedRectangle (face.withTrimmedTop (face.getHeight() - 24.0f).reduced (face.getWidth() * 0.36f, 0.0f), 6.0f);
    g.setGradientFill ({ juce::Colours::white.withAlpha (0.22f), face.getX(), face.getY(),
                         juce::Colours::white.withAlpha (0.0f), face.getX() + 90.0f, face.getCentreY(), false });
    g.fillRoundedRectangle (face.withHeight (face.getHeight() * 0.55f), 3.0f);
}

//==============================================================================
BusCompEditor::BusCompEditor (BusCompProcessor& p)
    : AudioProcessorEditor (p), meter (p)
{
    setLookAndFeel (&lookAndFeel);
    addAndMakeVisible (content);
    content.setBounds (0, 0, Layout::width, Layout::height);
    content.addAndMakeVisible (faceplate);
    faceplate.setBounds (content.getLocalBounds());
    content.addAndMakeVisible (meter);
    meter.setBounds (meterBezel.toNearestInt());

    for (size_t i = 0; i < knobs.size(); ++i)
    {
        const auto& spec = knobSpecs[i];
        auto& knob = knobs[i];
        knob.setSliderStyle (juce::Slider::RotaryHorizontalVerticalDrag);
        knob.setTextBoxStyle (juce::Slider::NoTextBox, false, 0, 0);
        knob.setRotaryParameters (Panel::startAngle + juce::MathConstants<float>::twoPi,
                                  Panel::endAngle + juce::MathConstants<float>::twoPi, true);
        content.addAndMakeVisible (knob);
        knob.setBounds (juce::Rectangle<float> (2.0f * spec.radius + 6.0f, 2.0f * spec.radius + 6.0f)
                            .withCentre ({ spec.x, spec.y }).toNearestInt());
        knobAttachments[i] = std::make_unique<SliderAttachment> (p.apvts, spec.id, knob);

        if (auto* param = p.apvts.getParameter (spec.id))
        {
            knob.setTitle (param->getName (64));
            knob.setDoubleClickReturnValue (true, param->convertFrom0to1 (param->getDefaultValue()));
        }

        knob.setPopupDisplayEnabled (true, false, this);
    }

    const auto addButton = [this] (juce::ToggleButton& b, juce::Colour lamp, float x, const char* title)
    {
        b.getProperties().set ("lamp", (int) lamp.getARGB());
        b.setTitle (title);
        content.addAndMakeVisible (b);
        b.setBounds (juce::Rectangle<float> (72.0f, 66.0f).withCentre ({ x, 712.0f }).toNearestInt());
    };

    addButton (inButton, Panel::lampRed, 84.0f, "Comp In");
    addButton (analogButton, Panel::lampAmber, 356.0f, "Analog");
    inAttachment     = std::make_unique<ButtonAttachment> (p.apvts, ParamIDs::compIn, inButton);
    analogAttachment = std::make_unique<ButtonAttachment> (p.apvts, ParamIDs::analog, analogButton);

    setResizable (true, true);
    setResizeLimits (Layout::width * 3 / 5, Layout::height * 3 / 5, Layout::width * 2, Layout::height * 2);
    getConstrainer()->setFixedAspectRatio ((double) Layout::width / Layout::height);
    setSize (Layout::width, Layout::height);
}

BusCompEditor::~BusCompEditor()
{
    setLookAndFeel (nullptr);
}

void BusCompEditor::resized()
{
    content.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) Layout::width));
}
