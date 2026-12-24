// SPDX-License-Identifier: AGPL-3.0-or-later
// Resonance Verb — chord lane: a chord progression that opens the strings in time with the song.
#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "dsp/ChordFollower.h"

namespace ChordLane
{
constexpr int kSteps = 8;
constexpr int kKeep = 0, kNone = 1, kFirstChord = 2;   // the choices of a step; then root * shapes + shape

inline juce::StringArray lengthNames() { return { "1 beat", "2 beats", "1 bar", "2 bars", "4 bars" }; }
inline juce::String stepId (int i)     { return "lane" + juce::String (i + 1); }

inline juce::StringArray stepNames()
{
    juce::StringArray names { "Keep", "None" };
    for (const char* root : { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" })
        for (const auto& shape : rv::ChordFollower::shapes())
            names.add (root + juce::String (shape.suffix));
    return names;
}

inline int choiceFor (int root, int shape) { return kFirstChord + root * (int) rv::ChordFollower::shapes().size() + shape; }

/** Quarter notes per step */
inline double stepBeats (int length, double barBeats)
{
    const double beats[] = { 1.0, 2.0, barBeats, 2.0 * barBeats, 4.0 * barBeats };
    return beats[juce::jlimit (0, 4, length)];
}

/** An untouched choice can read as 1.9999999, so round it */
inline int choiceOf (const std::atomic<float>* value) { return juce::roundToInt (value->load()); }

/** The pitch classes a step opens. "Keep" goes back to the step before */
inline uint16_t maskFor (const std::array<std::atomic<float>*, kSteps>& steps, int numSteps, int step)
{
    for (int back = 0; back < numSteps; ++back)
    {
        const int choice = choiceOf (steps[(size_t) ((step - back + numSteps) % numSteps)]);
        if (choice == kKeep) continue;
        if (choice == kNone) return 0;
        const auto& shapes = rv::ChordFollower::shapes();
        const int chord = choice - kFirstChord, root = chord / (int) shapes.size();
        const uint32_t mask = shapes[(size_t) (chord % (int) shapes.size())].mask;
        return (uint16_t) (((mask << root) | (mask >> (12 - root))) & 0xfff);
    }
    return 0;
}
} // namespace ChordLane
