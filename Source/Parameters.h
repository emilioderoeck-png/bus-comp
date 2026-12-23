#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include <cmath>

namespace ParamIDs
{
    // Unchanged since version 1, so saved projects and automation still line up.
    inline constexpr const char* threshold = "threshold";
    inline constexpr const char* makeup    = "makeup";
    inline constexpr const char* mix       = "mix";
    inline constexpr const char* analog    = "analog";
    inline constexpr const char* compIn    = "compin";
    inline constexpr const char* hpf       = "schpf";

    // Version 2: stepped switches like the hardware. New IDs, see migrateState().
    inline constexpr const char* attack  = "attackSw";
    inline constexpr const char* release = "releaseSw";
    inline constexpr const char* ratio   = "ratioSw";
}

inline constexpr int currentStateVersion = 2;

inline const juce::StringArray& attackChoices()  { static const juce::StringArray c { "0.1", "0.3", "1", "3", "10", "30" }; return c; }
inline const juce::StringArray& releaseChoices() { static const juce::StringArray c { "0.1", "0.3", "0.6", "1.2", "AUTO" }; return c; }
inline const juce::StringArray& ratioChoices()   { static const juce::StringArray c { "2", "4", "10" }; return c; }
inline const juce::StringArray& hpfChoices()     { static const juce::StringArray c { "OFF", "30", "60", "106", "125", "185" }; return c; }

inline double hpfIndexToHz (int index)
{
    return index <= 0 ? 0.0 : hpfChoices()[index].getDoubleValue();
}

/** Index of the switch position closest to an old continuous value (on a log scale). */
inline int nearestPosition (const juce::StringArray& positions, int count, double value)
{
    int best = 0;
    double bestDistance = 1.0e30;

    for (int i = 0; i < count; ++i)
    {
        const double d = std::abs (std::log (juce::jmax (1.0e-3, value) / positions[i].getDoubleValue()));
        if (d < bestDistance) { best = i; bestDistance = d; }
    }

    return best;
}

/** Sessions saved by version 1 had continuous attack, release and ratio knobs. */
inline void migrateState (juce::XmlElement& state)
{
    if (state.getIntAttribute ("stateVersion", 1) >= currentStateVersion)
        return;

    const auto add = [&state] (const char* id, int index)
    {
        auto* p = state.createNewChildElement ("PARAM");
        p->setAttribute ("id", id);
        p->setAttribute ("value", (double) index);
    };

    for (auto* child = state.getFirstChildElement(); child != nullptr; child = child->getNextElement())
    {
        const auto id = child->getStringAttribute ("id");
        const double v = child->getDoubleAttribute ("value");

        if (id == "attack")        add (ParamIDs::attack, nearestPosition (attackChoices(), 6, v));
        else if (id == "release")  add (ParamIDs::release, v >= 1.25 ? 4 : nearestPosition (releaseChoices(), 4, v));
        else if (id == "ratio")    add (ParamIDs::ratio, nearestPosition (ratioChoices(), 3, v));
    }

    state.setAttribute ("stateVersion", currentStateVersion);
}
