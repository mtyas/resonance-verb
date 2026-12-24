// SPDX-License-Identifier: AGPL-3.0-or-later
// Resonance Verb — listens to a signal and works out which notes or which chord it is playing, so
// the matching strings can be opened without MIDI.
//
//   signal -> low-pass, decimate to about 6 kHz
//          -> one narrow filter per semitone, C2..B6 (two complex one-poles in series)
//          -> every ~20 ms: remove the overtones of lower notes, fold into 12 pitch classes
//          -> Notes: the strong pitch classes.  Chord: the best match among the chord shapes
//          -> a change has to last for the follow time before it is reported
//
// No allocation, no locks. The audio itself is not touched, so there is no added latency.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace rv
{
class ChordFollower
{
public:
    enum Mode { Off = 0, Chord, Notes };

    struct Shape { const char* suffix; uint16_t mask; int size; float bias; };
    static const std::array<Shape, 8>& shapes() noexcept
    {
        // The bias favours simple chords when the evidence is close
        static const std::array<Shape, 8> s { {
            { "",      0x091, 3, 0.0f },     // 0 4 7
            { "m",     0x089, 3, 0.0f },     // 0 3 7
            { "7",     0x491, 4, -0.03f },   // 0 4 7 10
            { "maj7",  0x891, 4, -0.03f },   // 0 4 7 11
            { "m7",    0x489, 4, -0.03f },   // 0 3 7 10
            { "sus4",  0x0A1, 3, -0.03f },   // 0 5 7
            { "sus2",  0x085, 3, -0.03f },   // 0 2 7
            { "dim",   0x049, 3, -0.03f } } };
        return s;
    }

    void prepare (double sampleRate) noexcept
    {
        decimation = std::max (1, (int) std::lround (sampleRate / 6000.0));
        rate = sampleRate / decimation;
        frameLength = std::max (1, (int) std::lround (rate * 0.02));
        lowpassCoefficient = 1.0f - (float) std::exp (-6.283185307 * 2300.0 / sampleRate);
        setReference (reference);
        reset();
    }

    void reset() noexcept
    {
        for (auto& f : filters) f.a = f.b = {};
        lp.fill (0.0f);
        counter = frame = 0;
        current = 0; pendingChord = currentChord = -1; pendingFrames = 0;
        classFrames.fill (0);
    }

    void set (int newMode, float followSeconds, float a4Hz) noexcept
    {
        if (newMode != mode) { mode = newMode; reset(); }
        confirmFrames = std::max (1, (int) std::lround (followSeconds / 0.02f));
        if (a4Hz != reference) setReference (a4Hz);
    }

    /** Returns true when the set of open pitch classes changed */
    bool process (const float* left, const float* right, int numSamples) noexcept
    {
        if (mode == Off) return false;
        bool changed = false;
        for (int i = 0; i < numSamples; ++i)
        {
            float x = right != nullptr ? 0.5f * (left[i] + right[i]) : left[i];
            for (auto& s : lp) { s += lowpassCoefficient * (x - s); x = s; }
            if (++counter < decimation) continue;
            counter = 0;
            for (auto& f : filters)
            {
                f.a = { f.cr * f.a.re - f.ci * f.a.im + f.gain * x, f.cr * f.a.im + f.ci * f.a.re };
                f.b = { f.cr * f.b.re - f.ci * f.b.im + f.gain * f.a.re, f.cr * f.b.im + f.ci * f.b.re + f.gain * f.a.im };
            }
            if (++frame >= frameLength) { frame = 0; changed = analyse() || changed; }
        }
        return changed;
    }

    /** Bit 0 is C */
    uint16_t getMask() const noexcept { return current; }
    /** root + 12 * shape, or -1 if there is no chord yet */
    int getChord() const noexcept { return currentChord; }

private:
    static constexpr int kLowest = 36, kNotes = 60;
    struct Complex { float re = 0.0f, im = 0.0f; };
    struct Filter { Complex a, b; float cr = 0.0f, ci = 0.0f, gain = 0.0f; };

    static uint16_t rotate (uint16_t mask, int root) noexcept
    {
        return (uint16_t) (((mask << root) | (mask >> (12 - root))) & 0x0FFF);
    }

    void setReference (float a4) noexcept
    {
        reference = a4;
        if (rate <= 0.0) return;
        for (int i = 0; i < kNotes; ++i)
        {
            const double f = a4 * std::exp2 ((kLowest + i - 69) / 12.0);
            const double bandwidth = std::max (1.2, 0.012 * f);
            const double r = std::exp (-6.283185307 * bandwidth / rate), w = 6.283185307 * f / rate;
            auto& filter = filters[(size_t) i];
            filter.cr = (float) (r * std::cos (w));
            filter.ci = (float) (r * std::sin (w));
            filter.gain = (float) (1.0 - r);
        }
    }

    bool analyse() noexcept
    {
        std::array<float, kNotes> level {};
        float loudest = 0.0f;
        for (size_t i = 0; i < kNotes; ++i)
        {
            const auto& b = filters[i].b;
            level[i] = 2.0f * std::sqrt (b.re * b.re + b.im * b.im);
            loudest = std::max (loudest, level[i]);
        }
        if (loudest < 1.0e-3f) return false;   // below -60 dB: keep the last strings open

        // What a note adds to the notes of its 2nd to 8th harmonics
        static constexpr std::array<int, 6> steps { 12, 19, 24, 28, 31, 36 };
        static constexpr std::array<float, 6> strengths { 0.6f, 0.45f, 0.35f, 0.3f, 0.25f, 0.2f };
        std::array<float, 12> chroma {};
        int bass = -1;
        for (int i = 0; i < kNotes; ++i)
        {
            float own = level[(size_t) i];
            for (size_t h = 0; h < steps.size(); ++h)
                if (i >= steps[h]) own -= strengths[h] * level[(size_t) (i - steps[h])];
            if (own < 0.06f * loudest) continue;
            // A filter next to a loud note hears some of it, so only peaks count
            if ((i > 0 && level[(size_t) i - 1] > level[(size_t) i]) || (i + 1 < kNotes && level[(size_t) i + 1] > level[(size_t) i])) continue;
            const int pc = (kLowest + i) % 12;
            chroma[(size_t) pc] += std::sqrt (own / loudest);
            if (bass < 0 && own > 0.2f * loudest) bass = pc;
        }
        for (auto& c : chroma) c = std::min (c, 1.5f);
        return mode == Chord ? matchChord (chroma, bass) : matchNotes (chroma);
    }

    bool matchChord (const std::array<float, 12>& chroma, int bass) noexcept
    {
        float energy = 0.0f;
        for (const float c : chroma) energy += c * c;
        if (energy <= 0.0f) return false;
        float best = 0.0f;
        int chord = -1;
        uint16_t mask = 0;
        for (int root = 0; root < 12; ++root)
            for (size_t s = 0; s < shapes().size(); ++s)
            {
                const auto& shape = shapes()[s];
                const auto m = rotate (shape.mask, root);
                float sum = 0.0f;
                for (int pc = 0; pc < 12; ++pc) if (m & (1 << pc)) sum += chroma[(size_t) pc];
                const float score = sum / std::sqrt ((float) shape.size * energy) + shape.bias + (root == bass ? 0.06f : 0.0f);
                if (score > best) { best = score; chord = root + 12 * (int) s; mask = m; }
            }
        if (best < 0.7f) return false;   // noise or drums: nothing worth following
        if (chord == currentChord) { pendingChord = -1; return false; }
        if (chord != pendingChord) { pendingChord = chord; pendingFrames = 0; }
        if (++pendingFrames < confirmFrames) return false;
        currentChord = chord; pendingChord = -1;
        const bool changed = mask != current;
        current = mask;
        return changed;
    }

    bool matchNotes (const std::array<float, 12>& chroma) noexcept
    {
        const float strongest = *std::max_element (chroma.begin(), chroma.end());
        if (strongest <= 0.0f) return false;
        uint16_t mask = current;
        for (int pc = 0; pc < 12; ++pc)
        {
            const bool on = chroma[(size_t) pc] > 0.45f * strongest, isOpen = (current & (1 << pc)) != 0;
            auto& frames = classFrames[(size_t) pc];
            frames = on != isOpen ? frames + 1 : 0;
            if (frames >= confirmFrames) { mask = (uint16_t) (mask ^ (1 << pc)); frames = 0; }
        }
        const bool changed = mask != current;
        current = mask;
        return changed;
    }

    std::array<Filter, kNotes> filters {};
    std::array<float, 4> lp {};
    double rate = 0.0;
    float reference = 440.0f, lowpassCoefficient = 1.0f;
    int mode = Off, decimation = 8, counter = 0, frame = 0, frameLength = 120, confirmFrames = 12;
    uint16_t current = 0;
    int currentChord = -1, pendingChord = -1, pendingFrames = 0;
    std::array<int, 12> classFrames {};
};
} // namespace rv
