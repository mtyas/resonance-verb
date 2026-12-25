// SPDX-License-Identifier: AGPL-3.0-or-later
// One sentence for every control, shown when the mouse rests on it
#pragma once

#include <juce_core/juce_core.h>
#include <map>

namespace rvui
{
inline juce::String helpFor (const juce::String& id)
{
    static const std::map<juce::String, const char*> text {
        { "mode", "How strings are opened. MIDI: while you hold their keys. MIDI Latch: the last chord stays open. Scale: every note of the scale between Low and High" },
        { "scale", "The notes that are open in Scale mode" }, { "scaleRoot", "The key of the scale" },
        { "scaleLow", "The lowest string that Scale mode, Follow and the chords may open" }, { "scaleHigh", "The highest string that Scale mode, Follow and the chords may open" },
        { "pedal", "Sustain pedal, also on CC64. Around the middle the dampers only half touch the strings" },
        { "inHP", "Removes rumble before it reaches the strings" }, { "inLP", "Tames sizzle before it reaches the strings" },
        { "drive", "Saturates what goes into the strings, so that more of them start to ring" }, { "excite", "How hard the input drives the strings" },
        { "exciteSrc", "What drives the strings: the track itself, the sidechain, or both" },
        { "follow", "Listens to the sound and opens the strings of the chord, or of every note, that it hears" }, { "followTime", "How long a new chord must last before the strings follow it" },
        { "decay", "How long an open string rings around middle C. Draw the strip under the keyboard to change it by register" }, { "release", "How quickly a string stops when its damper falls" },
        { "hfDamp", "How much faster the high overtones die away" }, { "bright", "Balance between low and high overtones" },
        { "detune", "Difference in pitch between the strings of one note: how fast they beat" }, { "inharm", "Stiffness of the strings. 0 is perfectly harmonic; above 1 they sound like bells" },
        { "velSens", "How much a key's velocity changes the level of its string" }, { "spread", "Spreads the strings from bass on the left to treble on the right" },
        { "unison", "The most strings that one note may have" },
        { "halo", "Lets open strings set each other ringing" }, { "doubleDecay", "A quick first drop, then a long quiet aftersound, as in a piano" },
        { "body", "Colour of the soundboard" }, { "bodySize", "From an upright (small) to a concert grand (large)" }, { "bleed", "The input rings the soundboard directly, even with every string closed" },
        { "strSet", "What is waiting to ring: strings of different instruments, or metal bars" }, { "prepared", "Rubber, bolts and screws between the strings: some notes go dull, some turn into gongs" },
        { "bow", "Keeps open strings sounding at this level once they have been set going" },
        { "a4", "Reference pitch" }, { "stretch", "Stretches the octaves as a piano tuner does" }, { "bendRange", "How far the pitch wheel bends all strings" },
        { "temper", "Historical tunings" }, { "root", "The key that the temperament is built on" },
        { "blur", "From plain strings to a soft wash. 0 % leaves them untouched" }, { "blurSize", "How far each sound is smeared" }, { "blurTail", "Length of the soft tail after the smear" }, { "blurMod", "Slow movement in the wash" },
        { "preDelay", "Delays the strings' answer; the dry sound is not delayed" }, { "lowCut", "Removes lows from the reverb only. 20 Hz is off" }, { "tilt", "Turns the reverb darker (left) or brighter (right)" },
        { "duck", "Turns the reverb down while the dry sound is loud" }, { "duckRel", "How quickly the reverb swells back" },
        { "compThr", "The level above which the reverb is compressed" }, { "compRatio", "How strongly it is compressed above the threshold" }, { "compAtk", "How quickly the compressor reacts" },
        { "compRel", "How quickly the compressor lets go" }, { "makeup", "Turns the reverb up again after the compressor" },
        { "width", "Stereo width of the reverb. 0 % is mono, 100 % as it is" }, { "mix", "Balance between the dry sound and the reverb" }, { "out", "Final level" } };
    const auto found = text.find (id);
    return found != text.end() ? juce::String (found->second) : juce::String();
}
} // namespace rvui
