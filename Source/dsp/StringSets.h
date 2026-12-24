// SPDX-License-Identifier: AGPL-3.0-or-later
// Resonance Verb: the kinds of strings (and bars) the matrix can model.
#pragma once

#include <algorithm>
#include <array>

namespace rv
{
struct StringSet
{
    const char* name;
    int   strings;          // per note; 0 = like a piano: 1, 2 or 3 depending on the register
    float inharmonicity;    // times the piano's
    float decay;            // times the Decay control, never above 1 (Halo's safety margin counts on it)
    float halving;          // semitones over which the decay halves
    float hfDamping;        // times the piano's
    float detune;           // times the Detune control
    float tilt;             // added to the partials' roll-off exponent; negative is brighter
    float even;             // level of the even partials, low if excited near the middle
    float gain;
    int   numRatios;        // bars: the modes as multiples of the lowest one. 0 = a string's harmonic series
    std::array<float, 6> ratios;
};

/** The order is saved in sessions, so add new ones at the end */
inline const std::array<StringSet, 6>& stringSets() noexcept
{
    static const std::array<StringSet, 6> sets {{
        { "Grand Piano",   0, 1.0f,  1.0f, 36.0f, 1.0f, 1.0f,  0.0f, 1.0f,  1.0f, 0, {} },
        { "Harp",          1, 0.2f,  0.6f, 20.0f, 1.6f, 1.0f,  0.3f, 0.35f, 1.2f, 0, {} },
        { "Sitar Strings", 1, 0.05f, 1.0f, 48.0f, 0.4f, 1.0f, -0.7f, 1.0f,  0.35f, 0, {} },
        { "Dulcimer",      3, 0.5f,  0.5f, 30.0f, 0.8f, 2.5f, -0.3f, 0.8f,  1.0f, 0, {} },
        { "Vibraphone",    1, 0.0f,  0.8f, 30.0f, 1.0f, 1.0f,  0.2f, 1.0f,  1.8f, 4, { 1.0f, 3.98f, 10.4f, 17.8f } },          // bars tuned by undercutting
        { "Chime Bars",    1, 0.0f,  1.0f, 36.0f, 0.3f, 1.0f, -0.2f, 1.0f,  1.5f, 6, { 1.0f, 2.756f, 5.404f, 8.933f, 13.344f, 18.638f } },  // plain bars, free at both ends
    }};
    return sets;
}

inline const StringSet& stringSet (int index) noexcept
{
    return stringSets()[(size_t) std::clamp (index, 0, (int) stringSets().size() - 1)];
}
} // namespace rv
