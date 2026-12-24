// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "PluginProcessor.h"
#include "TuningButton.h"

namespace rvui
{
namespace colours
{
    const juce::Colour background { 0xff15120f };
    const juce::Colour panel      { 0xff201b16 };
    const juce::Colour panelEdge  { 0xff3a3128 };
    const juce::Colour brass      { 0xffc8a15a };
    const juce::Colour ivory      { 0xffefe6d4 };
    const juce::Colour dimText    { 0xff9c8f7a };
    const juce::Colour track      { 0xff3b342c };
    const juce::Colour ice        { 0xff8fd3f0 };
    const juce::Colour glow       { 0xffffb347 };
}

class LookAndFeel final : public juce::LookAndFeel_V4
{
public:
    LookAndFeel();
    void drawRotarySlider (juce::Graphics&, int x, int y, int w, int h, float pos,
                           float startAngle, float endAngle, juce::Slider&) override;
};

/** 88-key keyboard: open strings glow with their current energy; clicking plays strings. */
class StringKeyboard final : public juce::MidiKeyboardComponent
{
public:
    StringKeyboard (ResonanceVerbProcessor&);
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour noteFillColour) override;

private:
    float glowFor (int note) const;
    ResonanceVerbProcessor& proc;
};

/** Under the keyboard, and as wide: draw how long the strings of each register ring */
class DecayCurve final : public juce::Component, public juce::SettableTooltipClient, private juce::Timer
{
public:
    DecayCurve (ResonanceVerbProcessor&, juce::MidiKeyboardComponent&);
    ~DecayCurve() override;
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseExit (const juce::MouseEvent&) override;

private:
    void timerCallback() override;
    float xOf (int point) const;
    int nearestPoint (float x) const;
    void setFrom (juce::Point<float>);
    void release();
    rv::ResonatorSettings current() const;

    ResonanceVerbProcessor& proc;
    juce::MidiKeyboardComponent& keyboard;
    std::array<juce::RangedAudioParameter*, rv::ResonatorSettings::kDecayPoints> params {};
    std::array<bool, rv::ResonatorSettings::kDecayPoints> held {};
    std::array<float, rv::ResonatorSettings::kDecayPoints> shown {};
    juce::Point<float> last;
    int hover = -1;
};

/** A row of chords that the strings follow in time with the song */
class ChordLaneStrip final : public juce::Component, private juce::Timer
{
public:
    explicit ChordLaneStrip (ResonanceVerbProcessor&);
    void paint (juce::Graphics&) override;
    void resized() override;
    void showMenu (int step);
    void setStep (int step, int choice);

private:
    void timerCallback() override;

    ResonanceVerbProcessor& proc;
    juce::TextButton onButton { "Chords" };
    juce::ComboBox lengthBox, countBox;
    std::array<juce::TextButton, ChordLane::kSteps> steps;
    juce::AudioProcessorValueTreeState::ButtonAttachment onAtt;
    std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> lengthAtt, countAtt;
    int playing = -1;
};

/** Sits over a control in MIDI Learn mode: click to learn, right-click to clear. */
class LearnOverlay final : public juce::Component
{
public:
    LearnOverlay (ResonanceVerbProcessor&, int parameterIndex, juce::String displayName);
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
    int getParameterIndex() const noexcept { return index; }

private:
    ResonanceVerbProcessor& proc;
    int index;
    juce::String name;
};

/** A titled group of controls generated from parameter IDs. */
class Panel final : public juce::Component
{
public:
    Panel (juce::String title, ResonanceVerbProcessor&,
           std::vector<std::pair<juce::String, juce::String>> idsAndLabels);
    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    void setLearnMode (bool);
    /** Adds a component that is not a parameter after the last control */
    void addExtra (std::unique_ptr<juce::Component>, const juce::String& label, int span);

private:
    struct Control
    {
        std::unique_ptr<juce::Component> widget;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<LearnOverlay> overlay;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
        int span = 1;
        int parameterIndex = -1;
    };
    ResonanceVerbProcessor& proc;
    juce::String title;
    bool learnMode = false;
    std::vector<std::unique_ptr<Control>> controls;
};

class PresetBrowser;
} // namespace rvui

class ResonanceVerbEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanceVerbEditor (ResonanceVerbProcessor&);
    ~ResonanceVerbEditor() override;

    void paint (juce::Graphics&) override;
    void paintOverChildren (juce::Graphics&) override;
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // also used by the UI snapshot tool
    void setBrowserVisible (bool);
    void setLearnMode (bool);

private:
    void timerCallback() override;
    void drawMeter (juce::Graphics&, juce::Rectangle<int>, const juce::String& name, float reductionDb, juce::Colour);
    void showMidiMenu();
    void quickSave();
    void updateUndoButtons();

    ResonanceVerbProcessor& proc;
    rvui::LookAndFeel lnf;
    juce::TooltipWindow tooltips { this, 600 };

    juce::TextButton undoButton { "Undo" }, redoButton { "Redo" };
    ABButton abButton { proc.getABCompare() };
    juce::TextButton prevButton { "<" }, nextButton { ">" }, presetButton, saveButton { "Save" };
    juce::TextButton midiButton { "MIDI" };
    juce::TextButton freezeButton { "FREEZE" };
    std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> freezeAtt;
    std::unique_ptr<rvui::LearnOverlay> freezeOverlay;
    rvui::StringKeyboard keyboard;
    rvui::DecayCurve decayCurve { proc, keyboard };
    rvui::ChordLaneStrip chordLane { proc };
    std::vector<std::unique_ptr<rvui::Panel>> panels;
    std::unique_ptr<rvui::PresetBrowser> browser;

    juce::Rectangle<int> meterArea, panelArea;
    bool learnMode = false;
    int lastMapVersion = -1, lastLearnTarget = -2;
    juce::String lastPresetText, lastChordText;
    TuningButton* tuningButton = nullptr;   // owned by the Tuning panel

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanceVerbEditor)
};
