// SPDX-License-Identifier: AGPL-3.0-or-later
// The pictures in the panels. Each one is computed from the settings by the same formulas (or the same code) as the
// sound, follows automation, and can be dragged by its handles.
#pragma once

#include "PluginProcessor.h"
#include "Theme.h"

namespace rvui
{
/** A dark plot with handles. Drag to change, Shift for fine, double-click to reset. One drag is one undo step */
class Graph : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    explicit Graph (ResonanceVerbProcessor& p) : proc (p) { startTimerHz (30); }
    ~Graph() override { release(); }

    void paint (juce::Graphics& g) override
    {
        const auto r = getLocalBounds().toFloat();
        g.setColour (colours::well);
        g.fillRoundedRectangle (r, 4.0f);
        g.saveState();
        g.reduceClipRegion (getLocalBounds());
        draw (g, r);
        g.restoreState();
        for (int i = 0; i < (int) handles.size(); ++i)
        {
            const bool lit = i == (held >= 0 ? held : hover);
            const float size = lit ? 11.0f : 8.0f;
            const auto dot = juce::Rectangle<float> (size, size).withCentre (positionOf (i));
            g.setColour (colours::well);
            g.fillEllipse (dot.expanded (1.5f));
            g.setColour (lit ? colours::ivory : handles[(size_t) i].colour);
            g.fillEllipse (dot);
        }
        if (const int i = held >= 0 ? held : hover; i >= 0)
        {
            juce::String text;
            for (auto& id : handles[(size_t) i].ids) text << (text.isEmpty() ? "" : "    ") << param (id).getName (40) << " " << param (id).getCurrentValueAsText();
            const juce::Font font (juce::FontOptions (12.0f, juce::Font::bold));
            const float w = juce::GlyphArrangement::getStringWidth (font, text) + 14.0f;
            const auto box = juce::Rectangle<float> (w, 18.0f).withX (positionOf (i).x > r.getCentreX() ? 4.0f : r.getRight() - w - 4.0f).withY (4.0f);
            g.setColour (colours::background.withAlpha (0.9f));
            g.fillRoundedRectangle (box, 4.0f);
            g.setColour (colours::ivory);
            g.setFont (font);
            g.drawText (text, box, juce::Justification::centred);
        }
    }

    void mouseMove (const juce::MouseEvent& e) override { setHover (handleAt (e.position)); }
    void mouseExit (const juce::MouseEvent&) override { setHover (-1); }
    void mouseDown (const juce::MouseEvent& e) override
    {
        held = e.mods.isPopupMenu() ? -1 : handleAt (e.position);
        if (held < 0) return;
        last = e.position;
        target = positionOf (held);
        proc.setJoinGestures (true);
        for (auto& id : handles[(size_t) held].ids) param (id).beginChangeGesture();
        repaint();
    }
    void mouseDrag (const juce::MouseEvent& e) override
    {
        if (held < 0) return;
        target += (e.position - last) * (e.mods.isShiftDown() ? 0.15f : 1.0f);
        last = e.position;
        handles[(size_t) held].set (target);
        repaint();
    }
    void mouseUp (const juce::MouseEvent&) override { release(); repaint(); }
    void mouseDoubleClick (const juce::MouseEvent& e) override
    {
        const int i = handleAt (e.position);
        if (i < 0) return;
        release();
        proc.setJoinGestures (true);
        for (auto& id : handles[(size_t) i].ids)
        {
            param (id).beginChangeGesture();
            param (id).setValueNotifyingHost (param (id).getDefaultValue());
            param (id).endChangeGesture();
        }
        proc.setJoinGestures (false);
        repaint();
    }

protected:
    struct Handle
    {
        std::vector<juce::String> ids;
        juce::Colour colour;
        std::function<juce::Point<float>()> position;
        std::function<void (juce::Point<float>)> set;
    };

    virtual void draw (juce::Graphics&, juce::Rectangle<float>) = 0;
    /** Called 30 times a second: true if the picture has changed */
    virtual bool update() { return false; }

    juce::RangedAudioParameter& param (const juce::String& id) const { return *proc.apvts.getParameter (id); }
    float value (const char* id) const { return proc.apvts.getRawParameterValue (id)->load(); }
    void setValue (const char* id, float v)
    {
        auto& p = param (id);
        const auto range = p.getNormalisableRange();
        p.setValueNotifyingHost (p.convertTo0to1 (juce::jlimit (range.start, range.end, v)));
    }
    /** True once after any of these has moved */
    bool settingsMoved (std::initializer_list<const char*> ids)
    {
        std::vector<float> now;
        for (auto* id : ids) now.push_back (value (id));
        return std::exchange (shown, now) != now;
    }

    ResonanceVerbProcessor& proc;
    std::vector<Handle> handles;

private:
    juce::Point<float> positionOf (int i) const { return getLocalBounds().toFloat().reduced (5.0f).getConstrainedPoint (handles[(size_t) i].position()); }
    int handleAt (juce::Point<float> p) const
    {
        int best = -1;
        float distance = 34.0f;
        for (int i = 0; i < (int) handles.size(); ++i)
            if (const float d = positionOf (i).getDistanceFrom (p); d < distance) { best = i; distance = d; }
        return best;
    }
    void setHover (int i)
    {
        if (i == hover) return;
        hover = i;
        setMouseCursor (i >= 0 ? juce::MouseCursor::PointingHandCursor : juce::MouseCursor::NormalCursor);
        repaint();
    }
    void release()
    {
        if (held < 0) return;
        for (auto& id : handles[(size_t) held].ids) param (id).endChangeGesture();
        held = -1;
        proc.setJoinGestures (false);
    }
    void timerCallback() override { if (update()) repaint(); }

    std::vector<float> shown;
    juce::Point<float> last, target;
    int held = -1, hover = -1;
};

/** What the blur does to one click: the smear, then the tail */
class BlurGraph final : public Graph
{
public:
    explicit BlurGraph (ResonanceVerbProcessor& p) : Graph (p)
    {
        setTooltip ("What Blur makes of one short click. Drag the point: sideways for Tail, up and down for Amount");
        handles.push_back ({ { "blur", "blurTail" }, colours::brass,
            [this] { return juce::Point<float> (xOf (value ("blurTail")), yOf (value ("blur"))); },
            [this] (juce::Point<float> to)
            {
                const float across = juce::jlimit (0.0f, 1.0f, (to.x - 6.0f) / ((float) getWidth() - 12.0f));
                setValue ("blurTail", kLongest * across * across);
                setValue ("blur", ((float) getHeight() - 8.0f - to.y) / ((float) getHeight() - 16.0f));
            } });
    }

private:
    static constexpr float kLongest = 10.0f;    // seconds; the axis is wider for the first moments
    float xOf (float seconds) const { return 6.0f + ((float) getWidth() - 12.0f) * std::sqrt (seconds / kLongest); }
    float yOf (float amount) const { return (float) getHeight() - 8.0f - ((float) getHeight() - 16.0f) * amount; }

    bool update() override
    {
        if (! settingsMoved ({ "blur", "blurSize", "blurTail", "blurMod" }) && ! levels.empty()) return false;
        constexpr float rate = 12000.0f;
        const float tail = value ("blurTail");
        rv::Diffuser blur;
        blur.set (value ("blur"), value ("blurSize"), tail, value ("blurMod"));
        blur.prepare (rate);
        const int length = (int) (rate * juce::jmin (kLongest, 0.4f + 1.3f * tail));
        std::vector<float> l ((size_t) length), r ((size_t) length);
        l[0] = r[0] = 1.0f;
        blur.process (l.data(), r.data(), length);
        levels.assign (120, -100.0f);
        for (size_t i = 0; i < levels.size(); ++i)
        {
            const auto at = [&] (size_t k) { const float u = (float) k / (float) levels.size(); return (int) (rate * kLongest * u * u); };
            const int from = at (i), to = juce::jmax (from + 60, at (i + 1));
            float sum = 0.0f;
            for (int k = from; k < juce::jmin (to, length); ++k) sum += l[(size_t) k] * l[(size_t) k];
            levels[i] = 10.0f * std::log10 (sum / (float) (to - from) + 1.0e-12f);
        }
        return true;
    }

    void draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setFont (juce::FontOptions (10.5f));
        for (float t : { 0.1f, 0.5f, 1.0f, 2.0f, 5.0f })
        {
            g.setColour (colours::track);
            g.drawVerticalLine ((int) xOf (t), r.getY(), r.getBottom());
            g.setColour (colours::dimText);
            g.drawText (juce::String (t, t < 1.0f ? 1 : 0) + " s", (int) xOf (t) + 3, (int) r.getBottom() - 14, 40, 12, juce::Justification::left);
        }
        if (levels.empty()) return;
        juce::Path wash;
        wash.startNewSubPath (6.0f, r.getBottom());
        for (size_t i = 0; i < levels.size(); ++i)
            wash.lineTo (6.0f + (r.getWidth() - 12.0f) * (float) i / (float) levels.size(),
                         juce::jlimit (4.0f, r.getBottom(), 4.0f - (levels[i] + 18.0f) * (r.getHeight() - 4.0f) / 72.0f));
        wash.lineTo (r.getRight() - 6.0f, r.getBottom());
        g.setGradientFill (juce::ColourGradient (colours::brass.withAlpha (0.55f), 0.0f, 0.0f, colours::brass.withAlpha (0.12f), 0.0f, r.getBottom(), false));
        g.fillPath (wash);
        g.setColour (colours::brass.withAlpha (0.35f));
        g.drawVerticalLine ((int) xOf (value ("blurTail")), yOf (value ("blur")), r.getBottom());
        g.drawHorizontalLine ((int) yOf (value ("blur")), 6.0f, xOf (value ("blurTail")));
    }

    std::vector<float> levels;
};

/** The filters before the strings (blue) and the tone of the reverb after them (brass) */
class ToneGraph final : public Graph
{
public:
    explicit ToneGraph (ResonanceVerbProcessor& p) : Graph (p)
    {
        setTooltip ("Blue: what reaches the strings (High-Pass and Low-Pass). Brass: the tone of the reverb (Low Cut and Tilt). Drag the points");
        handles.push_back ({ { "inHP" }, colours::ice, [this] { const float f = value ("inHP"); return juce::Point<float> (xOf (f), yOf (inputDb (f))); },
                             [this] (juce::Point<float> to) { setValue ("inHP", freqAt (to.x)); } });
        handles.push_back ({ { "inLP" }, colours::ice, [this] { const float f = value ("inLP"); return juce::Point<float> (xOf (f), yOf (inputDb (f))); },
                             [this] (juce::Point<float> to) { setValue ("inLP", freqAt (to.x)); } });
        handles.push_back ({ { "lowCut" }, colours::brass, [this] { const float f = value ("lowCut"); return juce::Point<float> (xOf (f), yOf (wetDb (f, value ("tilt")))); },
                             [this] (juce::Point<float> to) { setValue ("lowCut", freqAt (to.x)); } });
        handles.push_back ({ { "tilt" }, colours::brass, [this] { return juce::Point<float> (xOf (kTiltAt), yOf (wetDb (kTiltAt, value ("tilt")))); },
                             [this] (juce::Point<float> to)
                             {
                                 // The tilt whose curve passes through this height
                                 float lo = -6.0f, hi = 6.0f;
                                 for (int i = 0; i < 20; ++i) { const float mid = 0.5f * (lo + hi); (yOf (wetDb (kTiltAt, mid)) > to.y ? lo : hi) = mid; }
                                 setValue ("tilt", std::abs (lo) < 0.12f ? 0.0f : lo);
                             } });
    }

private:
    static constexpr float kTiltAt = 5000.0f, kTop = 6.0f, kBottom = -15.0f;
    float xOf (float hz) const { return (float) getWidth() * std::log (hz / 20.0f) / std::log (1000.0f); }
    float freqAt (float x) const { return 20.0f * std::pow (1000.0f, x / (float) getWidth()); }
    float yOf (float db) const { return (float) getHeight() * (kTop - db) / (kTop - kBottom); }

    // As in InputStage and OutputStage
    float inputDb (float f) const
    {
        const float hp = value ("inHP") / f, lp = f / value ("inLP");
        return -10.0f * std::log10 ((1.0f + std::pow (hp, 8.0f)) * (1.0f + std::pow (lp, 8.0f)));
    }
    float wetDb (float f, float tilt) const
    {
        const float cut = value ("lowCut"), low = cut > 20.5f ? 1.0f / (1.0f + std::pow (cut / f, 4.0f)) : 1.0f;
        const float lo = std::pow (10.0f, -tilt / 40.0f), hi = 1.0f / lo, r = f / 800.0f;
        return 10.0f * std::log10 (low * (lo * lo + hi * hi * r * r) / (1.0f + r * r) + 1.0e-9f);
    }

    bool update() override { return settingsMoved ({ "inHP", "inLP", "lowCut", "tilt" }); }

    void draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setFont (juce::FontOptions (10.5f));
        for (float f : { 100.0f, 1000.0f, 10000.0f })
        {
            g.setColour (colours::track);
            g.drawVerticalLine ((int) xOf (f), r.getY(), r.getBottom());
            g.setColour (colours::dimText);
            g.drawText (f < 1000.0f ? "100 Hz" : juce::String (f / 1000.0f, 0) + " kHz", (int) xOf (f) + 3, (int) r.getBottom() - 14, 50, 12, juce::Justification::left);
        }
        g.setColour (colours::track);
        g.drawHorizontalLine ((int) yOf (0.0f), r.getX(), r.getRight());
        const float tilt = value ("tilt");
        for (bool wet : { false, true })
        {
            juce::Path line;
            for (float x = 0.0f; x <= r.getWidth(); x += 2.0f)
            {
                const float f = freqAt (x), y = juce::jmin (r.getBottom() + 4.0f, yOf (wet ? wetDb (f, tilt) : inputDb (f)));
                if (x <= 0.0f) line.startNewSubPath (x, y); else line.lineTo (x, y);
            }
            const auto colour = wet ? colours::brass : colours::ice;
            g.setColour (colour);
            g.strokePath (line, juce::PathStrokeType (1.8f));
            line.lineTo (r.getBottomRight());
            line.lineTo (r.getBottomLeft());
            line.closeSubPath();
            g.setColour (colour.withAlpha (0.09f));
            g.fillPath (line);
        }
    }
};

/** Left: the compressor's curve with the reverb moving along it. Right: how much it and Duck turn down, over the last seconds */
class DynamicsGraph final : public Graph
{
public:
    explicit DynamicsGraph (ResonanceVerbProcessor& p) : Graph (p)
    {
        setTooltip ("Left: drag the threshold and the ratio; the bright point is the reverb right now. Right: how far the compressor (brass) and Duck (blue) turn the reverb down");
        handles.push_back ({ { "compThr" }, colours::brass, [this] { const float t = value ("compThr"); return point (t, t + reduction (t)); },
                             [this] (juce::Point<float> to) { setValue ("compThr", dbAt (to.x)); } });
        handles.push_back ({ { "compRatio" }, colours::brass, [this] { return point (0.0f, reduction (0.0f)); },
                             [this] (juce::Point<float> to)
                             {
                                 const float over = -value ("compThr"), out = kLowest * (to.y - 6.0f) / ((float) getHeight() - 12.0f);
                                 if (over > 0.5f) setValue ("compRatio", over / juce::jmax (0.01f, over + juce::jmin (0.0f, out)));
                             } });
    }

private:
    static constexpr float kLowest = -60.0f, kMost = 24.0f;
    float split() const { return (float) getWidth() * 0.42f; }
    juce::Point<float> point (float in, float out) const
    {
        return { 6.0f + (split() - 14.0f) * (1.0f - in / kLowest), 6.0f + ((float) getHeight() - 12.0f) * out / kLowest };
    }
    float dbAt (float x) const { return kLowest * (1.0f - (x - 6.0f) / (split() - 14.0f)); }
    /** The gain computer of OutputStage, in dB */
    float reduction (float in) const
    {
        const float over = in - value ("compThr"), slope = 1.0f / juce::jmax (1.0f, value ("compRatio")) - 1.0f;
        if (over >= 3.0f) return slope * over;
        return over > -3.0f ? slope * (over + 3.0f) * (over + 3.0f) / 12.0f : 0.0f;
    }

    bool update() override
    {
        level = juce::jmax (-100.0f, proc.takeWetLevelDb());
        gain = proc.getGainReductionDb();
        std::move (comp.begin() + 1, comp.end(), comp.begin());
        std::move (duck.begin() + 1, duck.end(), duck.begin());
        comp.back() = gain;
        duck.back() = proc.getDuckReductionDb();
        const bool still = std::all_of (comp.begin(), comp.end(), [this] (float v) { return std::abs (v - comp.back()) < 0.02f; })
                        && std::all_of (duck.begin(), duck.end(), [this] (float v) { return std::abs (v - duck.back()) < 0.02f; });
        const bool settings = settingsMoved ({ "compThr", "compRatio" });
        return settings || ! still || std::abs (level - std::exchange (shownLevel, level)) > 0.1f;
    }

    void draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        g.setColour (colours::track);
        g.drawLine ({ point (kLowest, kLowest), point (0.0f, 0.0f) }, 1.0f);
        juce::Path line;
        for (float in = kLowest; in <= 0.01f; in += 1.0f)
        {
            const auto p = point (in, in + reduction (in));
            if (in <= kLowest) line.startNewSubPath (p); else line.lineTo (p);
        }
        g.setColour (colours::brass);
        g.strokePath (line, juce::PathStrokeType (1.8f));
        if (level > kLowest)
        {
            const auto dot = juce::Rectangle<float> (7.0f, 7.0f).withCentre (point (juce::jmin (0.0f, level), juce::jlimit (kLowest, 0.0f, level + gain)));
            g.setColour (colours::glow.withAlpha (0.3f));
            g.fillEllipse (dot.expanded (4.0f));
            g.setColour (colours::ivory);
            g.fillEllipse (dot);
        }

        const auto area = r.withTrimmedLeft (split() + 6.0f).reduced (0.0f, 6.0f);
        g.setFont (juce::FontOptions (10.5f));
        for (int db : { 0, 6, 12, 18 })
        {
            const float y = area.getY() + area.getHeight() * (float) db / kMost;
            g.setColour (colours::track);
            g.drawHorizontalLine ((int) y, area.getX(), area.getRight() - 28.0f);
            g.setColour (colours::dimText);
            g.drawText (db == 0 ? juce::String ("0 dB") : juce::String (-db), (int) area.getRight() - 28, (int) y - 6, 26, 12, juce::Justification::centredRight);
        }
        const auto trace = [&] (const std::array<float, 120>& values, juce::Colour colour, bool fill)
        {
            juce::Path p;
            for (size_t i = 0; i < values.size(); ++i)
            {
                const juce::Point<float> at (area.getX() + (area.getWidth() - 30.0f) * (float) i / (float) (values.size() - 1), area.getY() + area.getHeight() * juce::jmin (kMost, -values[i]) / kMost);
                if (i == 0) p.startNewSubPath (at); else p.lineTo (at);
            }
            g.setColour (colour);
            g.strokePath (p, juce::PathStrokeType (1.5f));
            if (! fill) return;
            p.lineTo (area.getRight() - 30.0f, area.getY());
            p.lineTo (area.getX(), area.getY());
            p.closeSubPath();
            g.setColour (colour.withAlpha (0.18f));
            g.fillPath (p);
        };
        trace (comp, colours::brass, true);
        if (value ("duck") > 0.0f) trace (duck, colours::ice, false);
    }

    std::array<float, 120> comp {}, duck {};
    float level = -100.0f, shownLevel = -100.0f, gain = 0.0f;
};

/** The level going in, of the reverb alone, and going out, left above right */
class LevelGraph final : public Graph
{
public:
    explicit LevelGraph (ResonanceVerbProcessor& p) : Graph (p) { setTooltip ("Peak levels: the input, the finished reverb alone, and the output, left above right. The thin line is the highest of the last two seconds"); }

private:
    static constexpr float kLowest = -60.0f;

    bool update() override
    {
        bool changed = false;
        for (size_t i = 0; i < bars.size(); ++i)
        {
            auto& b = bars[i];
            const float now = juce::jlimit (kLowest, 6.0f, juce::Decibels::gainToDecibels (proc.takePeak ((int) i), kLowest));
            const float was = b.level, washeld = b.top;
            b.level = juce::jmax (now, b.level - 1.4f);
            if (now >= b.top) { b.top = now; b.wait = 60; }
            else if (--b.wait <= 0) b.top = juce::jmax (now, b.top - 1.0f);
            changed |= ! juce::exactlyEqual (was, b.level) || ! juce::exactlyEqual (washeld, b.top);
        }
        return changed;
    }

    void draw (juce::Graphics& g, juce::Rectangle<float> r) override
    {
        const auto x = [&] (float db) { return 58.0f + (r.getWidth() - 116.0f) * (db - kLowest) / (6.0f - kLowest); };
        g.setFont (juce::FontOptions (10.5f));
        for (int db : { -48, -36, -24, -12, 0 })
        {
            g.setColour (db == 0 ? colours::dimText.withAlpha (0.7f) : colours::track);
            g.drawVerticalLine ((int) x ((float) db), 4.0f, r.getBottom() - 15.0f);
            g.setColour (colours::dimText);
            g.drawText (juce::String (db), (int) x ((float) db) - 20, (int) r.getBottom() - 14, 40, 12, juce::Justification::centred);
        }
        const char* names[] = { "Input", "Reverb", "Output" };
        const float rowH = (r.getHeight() - 20.0f) / 3.0f;
        for (int row = 0; row < 3; ++row)
        {
            const float y = 4.0f + rowH * (float) row, h = juce::jmin (7.0f, rowH * 0.5f - 2.0f), top = y + rowH * 0.5f - h - 0.75f;
            g.setFont (juce::FontOptions (12.0f));
            g.setColour (colours::ivory);
            g.drawText (names[row], 8, (int) y, 48, (int) rowH, juce::Justification::centredLeft);
            for (int ch = 0; ch < 2; ++ch)
            {
                const auto& b = bars[(size_t) (row * 2 + ch)];
                const auto bar = juce::Rectangle<float> (x (kLowest), top + (h + 1.5f) * (float) ch, x (6.0f) - x (kLowest), h);
                g.setColour (colours::track.withAlpha (0.7f));
                g.fillRect (bar);
                g.setColour (b.level > 0.0f ? colours::hot : row == 1 ? colours::glow : colours::brass);
                g.fillRect (bar.withRight (x (b.level)));
                if (b.top > kLowest) { g.setColour (b.top > 0.0f ? colours::hot : colours::ivory); g.fillRect (x (b.top) - 1.0f, bar.getY(), 1.5f, h); }
            }
            const float highest = juce::jmax (bars[(size_t) row * 2].top, bars[(size_t) row * 2 + 1].top);
            g.setColour (highest > 0.0f ? colours::hot : colours::dimText);
            g.drawText (highest <= kLowest ? juce::String ("-") : juce::String (std::abs (highest) < 0.05f ? 0.0f : highest, 1), (int) r.getRight() - 52, (int) y, 46, (int) rowH, juce::Justification::centredRight);
        }
    }

    struct Bar { float level = kLowest, top = kLowest; int wait = 0; };
    std::array<Bar, 6> bars;
};
} // namespace rvui
