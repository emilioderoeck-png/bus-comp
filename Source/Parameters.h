#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "CompressorEngine.h"

namespace ParamIDs
{
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* makeup    = "makeup";
    inline constexpr const char* attack    = "attack";
    inline constexpr const char* release   = "release";
    inline constexpr const char* ratio     = "ratio";
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* analog    = "analog";
    inline constexpr const char* compIn    = "compin";
    inline constexpr const char* hpf       = "schpf";
}

/** Sidechain high-pass positions (Hz, 0 = off), as listed for the later 500-series module. */
inline const juce::StringArray& hpfChoices()
{
    static const juce::StringArray c { "OFF", "30", "60", "105", "125", "185" };
    return c;
}

inline float hpfIndexToHz (int index)
{
    return index <= 0 ? 0.0f : hpfChoices()[index].getFloatValue();
}

/** A range that moves logarithmically, so short times get as much knob travel as long ones. */
inline juce::NormalisableRange<float> makeLogRange (float minValue, float maxValue)
{
    return { minValue, maxValue,
             [] (float start, float end, float t)  { return start * std::pow (end / start, t); },
             [] (float start, float end, float v)  { return std::log (v / start) / std::log (end / start); },
             [] (float start, float end, float v)  { return juce::jlimit (start, end, v); } };
}

/** Release: 0.1 s .. 1.2 s (logarithmic) over most of the travel, then an AUTO
    position at the end, like the last step of the hardware's release switch. */
inline juce::NormalisableRange<float> makeReleaseRange()
{
    constexpr float lo = 0.1f, hi = 1.2f, autoV = CompressorEngine::autoReleaseValue;
    constexpr float autoStart = 0.9f;   // last 10 % of the knob is AUTO

    return { lo, autoV,
             [=] (float, float, float t)
             {
                 return t >= autoStart ? autoV : lo * std::pow (hi / lo, t / autoStart);
             },
             [=] (float, float, float v)
             {
                 return v > hi + 0.01f ? 1.0f
                                       : autoStart * std::log (juce::jlimit (lo, hi, v) / lo) / std::log (hi / lo);
             },
             [=] (float, float, float v)
             {
                 return v > 0.5f * (hi + autoV) ? autoV : juce::jlimit (lo, hi, v);
             } };
}
