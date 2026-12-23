// Plug-in level tests (needs JUCE). Also renders the panel: processor_tests --snapshot panel.png [scale]
#include "PluginEditor.h"
#include "PluginProcessor.h"

#include <cstdio>

static int failures = 0;

static void check (bool ok, const juce::String& name, double value)
{
    std::printf ("%s %-52s %.6f\n", ok ? "ok  " : "FAIL", name.toRawUTF8(), value);
    if (! ok) ++failures;
}

static void set (BusCompProcessor& p, const char* id, float value)
{
    auto* param = p.apvts.getParameter (id);
    param->setValueNotifyingHost (param->convertTo0to1 (value));
}

static int get (BusCompProcessor& p, const char* id)     { return juce::roundToInt (p.apvts.getRawParameterValue (id)->load()); }

static void transparencyAndLatency (double rate, int channels)
{
    BusCompProcessor p;
    const auto set_ = channels == 1 ? juce::AudioChannelSet::mono() : juce::AudioChannelSet::stereo();
    juce::AudioProcessor::BusesLayout layout;
    layout.inputBuses.add (set_);
    layout.outputBuses.add (set_);
    p.setBusesLayout (layout);
    set (p, ParamIDs::threshold, 15.0f);
    p.prepareToPlay (rate, 256);
    const int latency = p.getLatencySamples();
    const auto tag = " " + juce::String ((int) rate) + (channels == 1 ? " mono" : " stereo");

    juce::MidiBuffer midi;
    juce::Random r (7);
    for (const bool bypassed : { false, true })
    {
        std::vector<float> in, out;
        for (int block = 0; block < 60; ++block)
        {
            const int n = block % 5 == 0 ? 700 : 1 + r.nextInt (256);      // includes oversized blocks
            juce::AudioBuffer<float> b (channels, n);
            for (int i = 0; i < n; ++i)
            {
                const auto t = (double) in.size() / rate;
                const auto x = (float) (0.05 * std::sin (juce::MathConstants<double>::twoPi * 997.0 * t));
                in.push_back (x);
                for (int ch = 0; ch < channels; ++ch) b.setSample (ch, i, x);
            }
            if (bypassed) p.processBlockBypassed (b, midi); else p.processBlock (b, midi);
            for (int i = 0; i < n; ++i) out.push_back (b.getSample (channels - 1, i));
        }

        double worst = 0.0;
        for (size_t i = 2000; i < in.size(); ++i)
            worst = juce::jmax (worst, (double) std::abs (out[i] - in[i - (size_t) latency]));

        check (worst < (bypassed ? 1.0e-6 : 1.0e-3), juce::String (bypassed ? "bypass" : "below threshold")
                   + " matches delayed input" + tag, worst);
        p.reset();
        p.prepareToPlay (rate, 256);
    }
}

static void compresses (double rate)
{
    BusCompProcessor p;
    set (p, ParamIDs::threshold, -10.0f);
    p.prepareToPlay (rate, 512);
    juce::MidiBuffer midi;
    juce::AudioBuffer<float> b (2, 512);
    float gr = 0.0f;
    bool finite = true;
    long n = 0;

    for (int block = 0; block < 200; ++block)
    {
        for (int i = 0; i < 512; ++i, ++n)
        {
            const auto x = (float) (0.5 * std::sin (juce::MathConstants<double>::twoPi * 100.0 * (double) n / rate));
            b.setSample (0, i, block == 50 && i == 3 ? std::numeric_limits<float>::quiet_NaN() : x);
            b.setSample (1, i, x);
        }
        p.processBlock (b, midi);
        finite = finite && std::isfinite (b.getMagnitude (0, 512));
        gr = p.takeGainReductionDb();
    }

    check (finite && gr > 3.0f && gr < 30.0f, "compresses and recovers from NaN at " + juce::String ((int) rate), gr);
}

static void savedState()
{
    BusCompProcessor a, b;
    set (a, ParamIDs::attack, 1.0f);
    set (a, ParamIDs::release, 2.0f);
    set (a, ParamIDs::ratio, 2.0f);
    set (a, ParamIDs::hpf, 3.0f);
    juce::MemoryBlock data;
    a.getStateInformation (data);
    b.setStateInformation (data.getData(), (int) data.getSize());
    check (get (b, ParamIDs::attack) == 1 && get (b, ParamIDs::release) == 2
               && get (b, ParamIDs::ratio) == 2 && get (b, ParamIDs::hpf) == 3, "state round trip", 0.0);

    // A session saved by version 1.
    juce::XmlElement old ("FoundryBusComp");
    const std::pair<const char*, double> values[] { { "threshold", -4.0 }, { "attack", 2.6 }, { "release", 1.3 }, { "ratio", 8.0 } };
    for (const auto& v : values)
    {
        auto* e = old.createNewChildElement ("PARAM");
        e->setAttribute ("id", v.first);
        e->setAttribute ("value", v.second);
    }
    juce::MemoryBlock oldData;
    juce::AudioProcessor::copyXmlToBinary (old, oldData);
    BusCompProcessor c;
    c.setStateInformation (oldData.getData(), (int) oldData.getSize());
    check (get (c, ParamIDs::attack) == 3 && get (c, ParamIDs::release) == 4 && get (c, ParamIDs::ratio) == 2
               && std::abs (c.apvts.getRawParameterValue (ParamIDs::threshold)->load() + 4.0f) < 0.01f, "version 1 session moves to nearest positions", get (c, ParamIDs::attack));
}

static bool snapshot (const juce::File& file, float scale)
{
    BusCompProcessor p;
    set (p, ParamIDs::threshold, -6.0f);
    set (p, ParamIDs::makeup, 4.0f);
    p.prepareToPlay (48000.0, 512);
    std::unique_ptr<juce::AudioProcessorEditor> editor (p.createEditor());

    // feed a tone so the needle shows some compression
    juce::AudioBuffer<float> b (2, 512);
    juce::MidiBuffer midi;
    for (int k = 0; k < 40; ++k)
    {
        for (int ch = 0; ch < 2; ++ch)
            for (int i = 0; i < 512; ++i)
                b.setSample (ch, i, 0.35f * (float) std::sin (juce::MathConstants<double>::twoPi * 375.0 * i / 48000.0));
        p.processBlock (b, midi);
    }

    // No message loop here, so move the meter needle by hand.
    for (auto* child : editor->getChildComponent (0)->getChildren())
        if (auto* m = dynamic_cast<GainReductionMeter*> (child))
            for (int i = 0; i < 90; ++i)
            {
                p.processBlock (b, midi);
                m->tick();
            }

    const auto image = editor->createComponentSnapshot (editor->getLocalBounds(), true, scale);
    file.deleteFile();
    juce::FileOutputStream out (file);
    return out.openedOk() && juce::PNGImageFormat().writeImageToStream (image, out);
}

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI gui;

    if (argc > 2 && juce::String (argv[1]) == "--snapshot")
        return snapshot (juce::File::getCurrentWorkingDirectory().getChildFile (argv[2]),
                         argc > 3 ? juce::String (argv[3]).getFloatValue() : 2.0f) ? 0 : 1;

    for (double rate : { 44100.0, 96000.0, 192000.0 })
    {
        transparencyAndLatency (rate, 2);
        compresses (rate);
    }
    transparencyAndLatency (48000.0, 1);
    savedState();

    std::printf ("%d failure(s)\n", failures);
    return failures == 0 ? 0 : 1;
}
