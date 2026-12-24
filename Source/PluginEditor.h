// SPDX-License-Identifier: AGPL-3.0-or-later
#pragma once

#include "PluginProcessor.h"
#include "TuningButton.h"
#include "Theme.h"

namespace rvui
{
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
    /** Redraws only when a string opens, closes or glows differently */
    void refresh();
    void drawWhiteNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour lineColour, juce::Colour textColour) override;
    void drawBlackNote (int note, juce::Graphics&, juce::Rectangle<float> area, bool isDown, bool isOver,
                        juce::Colour noteFillColour) override;

private:
    float glowFor (int note) const;
    ResonanceVerbProcessor& proc;
    std::array<int, 128> drawn {};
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
    int playing = -1, shownCount = 0;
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

/** Shift turns it finely, a right-click opens a menu, a click on the value lets you type */
class Knob final : public juce::Slider
{
public:
    Knob (ResonanceVerbProcessor&, juce::RangedAudioParameter&);
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

private:
    ResonanceVerbProcessor& proc;
    juce::RangedAudioParameter& param;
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
    /** A picture above the controls, which then share one row */
    void setGraph (std::unique_ptr<juce::Component>);
    /** Dims the controls that do nothing with the other settings as they are */
    void updateRelevance();

private:
    struct Control
    {
        std::unique_ptr<juce::Component> widget;
        std::unique_ptr<juce::Label> label;
        std::unique_ptr<LearnOverlay> overlay;
        std::unique_ptr<juce::AudioProcessorValueTreeState::SliderAttachment> sliderAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ComboBoxAttachment> comboAtt;
        std::unique_ptr<juce::AudioProcessorValueTreeState::ButtonAttachment> buttonAtt;
        juce::String id;
        int span = 1;
        int parameterIndex = -1;
    };
    ResonanceVerbProcessor& proc;
    juce::String title;
    bool learnMode = false;
    std::unique_ptr<juce::Component> graph;
    std::vector<std::unique_ptr<Control>> controls;
};

class PresetBrowser;
} // namespace rvui

class ResonanceVerbEditor final : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    explicit ResonanceVerbEditor (ResonanceVerbProcessor&);
    ~ResonanceVerbEditor() override;

    void paint (juce::Graphics& g) override { g.fillAll (rvui::colours::background); }
    void resized() override;
    bool keyPressed (const juce::KeyPress&) override;

    // also used by the UI snapshot tool
    void setBrowserVisible (bool);
    void setLearnMode (bool);

private:
    void timerCallback() override;
    void paintCanvas (juce::Graphics&);
    void paintOverCanvas (juce::Graphics&);
    void layoutCanvas();
    void showMidiMenu();
    void quickSave();
    void updateUndoButtons();

    /** Everything is laid out on this, at one size, and it is scaled to the window */
    struct Canvas final : juce::Component
    {
        explicit Canvas (ResonanceVerbEditor& e) : editor (e) {}
        void paint (juce::Graphics& g) override { editor.paintCanvas (g); }
        void paintOverChildren (juce::Graphics& g) override { editor.paintOverCanvas (g); }
        ResonanceVerbEditor& editor;
    };
    static constexpr int kWidth = 1240, kHeight = 850;

    ResonanceVerbProcessor& proc;
    rvui::LookAndFeel lnf;
    Canvas canvas { *this };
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

    juce::Rectangle<int> stringsArea, panelArea;
    bool learnMode = false;
    int lastRinging = -1, lastMapVersion = -1, lastLearnTarget = -2;
    juce::String lastPresetText, lastChordText;
    TuningButton* tuningButton = nullptr;   // owned by the Tuning panel

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ResonanceVerbEditor)
};
