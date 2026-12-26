// SPDX-License-Identifier: AGPL-3.0-or-later
#include "PluginEditor.h"
#include "PresetBrowser.h"
#include "ControlHelp.h"
#include "Graphs.h"

namespace rvui
{
// ---------------------------------------------------------------- look and feel
LookAndFeel::LookAndFeel()
{
    setColour (juce::ResizableWindow::backgroundColourId, colours::background);
    setColour (juce::Label::textColourId, colours::ivory);
    setColour (juce::Slider::textBoxTextColourId, colours::ivory);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::ComboBox::backgroundColourId, colours::track);
    setColour (juce::ComboBox::outlineColourId, colours::panelEdge);
    setColour (juce::ComboBox::textColourId, colours::ivory);
    setColour (juce::ComboBox::arrowColourId, colours::brass);
    setColour (juce::PopupMenu::backgroundColourId, colours::panel);
    setColour (juce::PopupMenu::textColourId, colours::ivory);
    setColour (juce::PopupMenu::highlightedBackgroundColourId, colours::brass.withAlpha (0.35f));
    setColour (juce::TextButton::buttonColourId, colours::track);
    setColour (juce::TextButton::buttonOnColourId, colours::ice);
    setColour (juce::TextButton::textColourOffId, colours::ivory);
    setColour (juce::TextButton::textColourOnId, colours::background);
    setColour (juce::ToggleButton::textColourId, colours::ivory);
    setColour (juce::ToggleButton::tickColourId, colours::brass);
}

void LookAndFeel::drawRotarySlider (juce::Graphics& g, int x, int y, int w, int h, float pos,
                                    float startAngle, float endAngle, juce::Slider& slider)
{
    const auto bounds = juce::Rectangle<int> (x, y, w, h).toFloat().reduced (2.0f);
    const float radius = juce::jmin (bounds.getWidth(), bounds.getHeight()) * 0.5f;
    const auto centre = bounds.getCentre();
    const float lineW = juce::jmax (2.5f, radius * 0.14f);
    const float arcR = radius - lineW * 0.5f;
    const float angle = startAngle + pos * (endAngle - startAngle);

    juce::Path track;
    track.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, startAngle, endAngle, true);
    g.setColour (colours::track);
    g.strokePath (track, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));

    if (slider.isEnabled())
    {
        juce::Path value;
        const bool bipolar = slider.getProperties()["bipolar"];     // the arc grows from zero
        const float zero = bipolar ? startAngle + (float) slider.valueToProportionOfLength (0.0) * (endAngle - startAngle) : startAngle;
        value.addCentredArc (centre.x, centre.y, arcR, arcR, 0.0f, juce::jmin (zero, angle), juce::jmax (zero, angle), true);
        g.setColour (colours::brass);
        g.strokePath (value, juce::PathStrokeType (lineW, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }

    const float knobR = arcR - lineW * 1.4f;
    g.setColour (colours::panelEdge.brighter (slider.isMouseOverOrDragging() ? 0.4f : 0.15f));
    g.fillEllipse (centre.x - knobR, centre.y - knobR, knobR * 2.0f, knobR * 2.0f);
    const juce::Point<float> tip (centre.x + knobR * 0.8f * std::sin (angle), centre.y - knobR * 0.8f * std::cos (angle));
    g.setColour (colours::ivory);
    g.drawLine ({ centre, tip }, 2.0f);
}

// ---------------------------------------------------------------- keyboard
StringKeyboard::StringKeyboard (ResonanceVerbProcessor& p)
    : juce::MidiKeyboardComponent (p.keyboardState, horizontalKeyboard), proc (p)
{
    setAvailableRange (21, 108);
    setScrollButtonsVisible (false);
    setVelocity (0.8f, true);
    setTitle ("String keyboard");
    setDescription ("Open strings glow with their resonance. Click a key to open that string.");
}

void StringKeyboard::refresh()
{
    bool changed = false;
    for (int note = 21; note <= 108; ++note)
    {
        const int look = juce::roundToInt (glowFor (note) * 60.0f) * 2 + (proc.isStringOpen (note) ? 1 : 0);
        changed |= std::exchange (drawn[(size_t) note], look) != look;
    }
    if (changed) repaint();
}

float StringKeyboard::glowFor (int note) const
{
    const float db = 10.0f * std::log10 (proc.getStringEnergy (note) + 1e-20f);
    return juce::jlimit (0.0f, 1.0f, (db + 70.0f) / 50.0f);
}

void StringKeyboard::drawWhiteNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                                    juce::Colour, juce::Colour)
{
    g.setColour (colours::ivory.darker (0.05f));
    g.fillRect (area);
    const float glow = glowFor (note);
    if (glow > 0.0f)
    {
        g.setColour (colours::glow.withAlpha (0.2f + 0.75f * glow));
        g.fillRect (area.withTrimmedTop (area.getHeight() * (1.0f - 0.35f - 0.65f * glow)));
    }
    if (proc.isStringOpen (note))
    {
        g.setColour (colours::brass);
        g.fillRect (area.removeFromBottom (5.0f).reduced (1.0f, 0.0f));
    }
    if (isDown || isOver)
    {
        g.setColour (juce::Colours::black.withAlpha (isDown ? 0.25f : 0.08f));
        g.fillRect (area);
    }
    g.setColour (colours::background.withAlpha (0.6f));
    g.drawLine (area.getRight(), area.getY(), area.getRight(), area.getBottom(), 1.0f);
    if (note % 12 == 0)
    {
        g.setColour (colours::background.withAlpha (0.75f));
        g.setFont (juce::FontOptions (10.5f));
        g.drawText (juce::MidiMessage::getMidiNoteName (note, true, true, 4),
                    area.withTrimmedBottom (6.0f).toNearestInt(), juce::Justification::centredBottom);
    }
}

void StringKeyboard::drawBlackNote (int note, juce::Graphics& g, juce::Rectangle<float> area, bool isDown, bool isOver,
                                    juce::Colour)
{
    g.setColour (juce::Colour (0xff1a1714));
    g.fillRect (area);
    const float glow = glowFor (note);
    if (glow > 0.0f)
    {
        g.setColour (colours::glow.withAlpha (0.25f + 0.75f * glow));
        g.fillRect (area.reduced (2.0f, 0.0f).withTrimmedTop (area.getHeight() * (1.0f - 0.35f - 0.65f * glow)));
    }
    if (proc.isStringOpen (note))
    {
        g.setColour (colours::brass);
        g.fillRect (area.removeFromBottom (4.0f).reduced (2.0f, 0.0f));
    }
    if (isDown || isOver)
    {
        g.setColour (juce::Colours::white.withAlpha (isDown ? 0.2f : 0.08f));
        g.fillRect (area);
    }
}

// ---------------------------------------------------------------- MIDI learn overlay
LearnOverlay::LearnOverlay (ResonanceVerbProcessor& p, int i, juce::String displayName)
    : proc (p), index (i), name (std::move (displayName))
{
    setTitle ("MIDI learn: " + p.getParameters()[i]->getName (64));
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
}

void LearnOverlay::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (1.0f);
    const bool target = proc.getMidiLearnTarget() == index;
    const int cc = proc.getCcForParameter (index);
    g.setColour (colours::brass.withAlpha (target ? 0.30f : (cc >= 0 ? 0.16f : 0.06f)));
    g.fillRoundedRectangle (r, 5.0f);
    g.setColour (target ? colours::glow : colours::brass.withAlpha (cc >= 0 ? 0.9f : 0.5f));
    g.drawRoundedRectangle (r, 5.0f, target ? 2.0f : 1.0f);

    const auto sep = juce::String::fromUTF8 (" \xc2\xb7 ");
    const auto text = target ? juce::String ("Move a control") : (cc >= 0 ? name + sep + "CC " + juce::String (cc) : name);
    // A solid pill over the label row keeps the control itself visible; small overlays
    // (e.g. the Freeze button) get a full solid fill so the text stays readable.
    const bool small = getHeight() < 44;
    const auto pill = small ? r.reduced (1.0f) : r.withHeight (17.0f).reduced (4.0f, 1.0f);
    g.setColour (target ? colours::glow : (cc >= 0 ? colours::brass : colours::track));
    g.fillRoundedRectangle (pill, small ? 4.0f : 7.0f);
    g.setColour (target || cc >= 0 ? colours::background : colours::ivory);
    g.setFont (juce::FontOptions (11.5f, juce::Font::bold));
    g.drawFittedText (text, pill.toNearestInt(), juce::Justification::centred, 1);
}

void LearnOverlay::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu())
    {
        juce::PopupMenu m;
        m.addItem (1, "Learn MIDI CC");
        m.addItem (2, "Clear mapping", proc.getCcForParameter (index) >= 0);
        m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this),
                         [safe = juce::Component::SafePointer<LearnOverlay> (this)] (int r)
                         {
                             if (safe == nullptr) return;
                             if (r == 1) safe->proc.startMidiLearn (safe->index);
                             if (r == 2) safe->proc.clearMidiMapping (safe->index);
                             if (auto* parent = safe->getParentComponent()) parent->repaint();
                         });
        return;
    }
    proc.startMidiLearn (proc.getMidiLearnTarget() == index ? -1 : index);
    if (auto* parent = getParentComponent()) parent->repaint();
}

// ---------------------------------------------------------------- knob
Knob::Knob (ResonanceVerbProcessor& p, juce::RangedAudioParameter& pr)
    : juce::Slider (juce::Slider::RotaryHorizontalVerticalDrag, juce::Slider::TextBoxBelow), proc (p), param (pr)
{
    setTextBoxStyle (juce::Slider::TextBoxBelow, false, 76, 16);
    setColour (juce::Slider::textBoxOutlineColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxBackgroundColourId, juce::Colours::transparentBlack);
    setColour (juce::Slider::textBoxTextColourId, colours::ivory);
    setTitle (param.getName (64));
    setTooltip (helpFor (param.getParameterID()));
    setPopupDisplayEnabled (false, false, nullptr);
    const auto range = param.getNormalisableRange();
    getProperties().set ("bipolar", range.start < 0.0f && range.end > 0.0f);
    setDoubleClickReturnValue (true, (double) param.convertFrom0to1 (param.getDefaultValue()));
}

void Knob::mouseDown (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu())
    {
        setMouseDragSensitivity (e.mods.isShiftDown() ? 1500 : 250);
        juce::Slider::mouseDown (e);
        return;
    }
    const int index = param.getParameterIndex(), cc = proc.getCcForParameter (index);
    juce::PopupMenu m;
    m.addSectionHeader (param.getName (64));
    m.addItem ("Type a value...", [safe = juce::Component::SafePointer<Knob> (this)] { if (safe != nullptr) safe->showTextBox(); });
    m.addItem ("Reset to " + param.getText (param.getDefaultValue(), 32), [safe = juce::Component::SafePointer<Knob> (this)]
    {
        if (safe == nullptr) return;
        safe->param.beginChangeGesture();
        safe->param.setValueNotifyingHost (safe->param.getDefaultValue());
        safe->param.endChangeGesture();
    });
    m.addSeparator();
    m.addItem ("MIDI Learn", [safe = juce::Component::SafePointer<Knob> (this), index]
    {
        if (safe == nullptr) return;
        if (auto* editor = safe->findParentComponentOfClass<ResonanceVerbEditor>()) editor->setLearnMode (true);
        safe->proc.startMidiLearn (index);
    });
    if (cc >= 0) m.addItem ("Forget CC " + juce::String (cc), [safe = juce::Component::SafePointer<Knob> (this), index] { if (safe != nullptr) safe->proc.clearMidiMapping (index); });
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this));
}

void Knob::mouseDrag (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) juce::Slider::mouseDrag (e); }
void Knob::mouseUp (const juce::MouseEvent& e) { if (! e.mods.isPopupMenu()) juce::Slider::mouseUp (e); }

// ---------------------------------------------------------------- panel
/** False while the other settings leave this one nothing to do */
static bool isRelevant (const ResonanceVerbProcessor& proc, const juce::String& id)
{
    const auto value = [&] (const char* other) { return proc.apvts.getRawParameterValue (other)->load(); };
    const bool scale = value ("mode") > 1.5f, follow = value ("follow") > 0.5f;
    if (id == "scale" || id == "scaleRoot") return scale;
    if (id == "scaleLow" || id == "scaleHigh") return scale || follow || value ("laneOn") > 0.5f;
    if (id == "followTime") return follow;
    if (id == "detune") return value ("unison") > 0.5f;
    if (id == "bodySize") return value ("body") > 0.0f || value ("bleed") > 0.0f;
    if (id == "a4" || id == "stretch" || id == "temper") return ! proc.noteTuning.isMtsConnected() && proc.noteTuning.getName() == "Standard";
    if (id == "root") return isRelevant (proc, "temper") && value ("temper") > 0.5f;
    if (id == "blurSize" || id == "blurTail" || id == "blurMod") return value ("blur") > 0.0f;
    if (id == "duckRel") return value ("duck") > 0.0f;
    if (id == "compThr" || id == "compAtk" || id == "compRel") return value ("compRatio") > 1.001f;
    return true;
}

Panel::Panel (juce::String t, ResonanceVerbProcessor& p,
              std::vector<std::pair<juce::String, juce::String>> idsAndLabels)
    : proc (p), title (std::move (t))
{
    setTitle (title);
    setFocusContainerType (FocusContainerType::focusContainer);
    auto& apvts = proc.apvts;

    for (auto& [id, text] : idsAndLabels)
    {
        auto* param = apvts.getParameter (id);
        jassert (param != nullptr);
        if (param == nullptr) continue;

        auto c = std::make_unique<Control>();
        c->parameterIndex = param->getParameterIndex();
        c->id = id;
        c->label = std::make_unique<juce::Label> (id + "_label", text);
        c->label->setJustificationType (juce::Justification::centred);
        c->label->setFont (juce::FontOptions (13.0f));
        c->label->setColour (juce::Label::textColourId, colours::dimText);
        c->label->setInterceptsMouseClicks (false, false);

        if (auto* choice = dynamic_cast<juce::AudioParameterChoice*> (param))
        {
            auto box = std::make_unique<juce::ComboBox>();
            box->addItemList (choice->choices, 1);
            box->setTitle (param->getName (64));
            box->setTooltip (helpFor (id));
            c->comboAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (apvts, id, *box);
            c->widget = std::move (box);
            c->span = 2;
        }
        else if (dynamic_cast<juce::AudioParameterBool*> (param) != nullptr)
        {
            auto button = std::make_unique<juce::ToggleButton> (text);
            button->setTitle (param->getName (64));
            c->buttonAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (apvts, id, *button);
            c->widget = std::move (button);
        }
        else
        {
            auto slider = std::make_unique<Knob> (proc, *dynamic_cast<juce::RangedAudioParameter*> (param));
            c->sliderAtt = std::make_unique<juce::AudioProcessorValueTreeState::SliderAttachment> (apvts, id, *slider);
            c->widget = std::move (slider);
        }

        c->overlay = std::make_unique<LearnOverlay> (proc, c->parameterIndex, text);
        addAndMakeVisible (*c->label);
        addAndMakeVisible (*c->widget);
        addChildComponent (*c->overlay);
        controls.push_back (std::move (c));
    }
}

// ---------------------------------------------------------------- chord lane
ChordLaneStrip::ChordLaneStrip (ResonanceVerbProcessor& p) : proc (p), onAtt (p.apvts, "laneOn", onButton)
{
    onButton.setClickingTogglesState (true);
    onButton.setTitle ("Chord lane");
    onButton.setTooltip ("Open the strings of these chords, between Low and High, in time with the song. While the song is stopped, the chord at its position stays open");
    onButton.setColour (juce::TextButton::buttonOnColourId, colours::brass);
    onButton.setColour (juce::TextButton::textColourOnId, colours::background);
    lengthBox.addItemList (ChordLane::lengthNames(), 1);
    lengthBox.setTitle ("Chord length");
    lengthBox.setTooltip ("How long each chord lasts");
    for (int i = 1; i <= ChordLane::kSteps; ++i)
        countBox.addItem (i == 1 ? juce::String ("1 chord") : juce::String (i) + " chords", i);
    countBox.setTitle ("Number of chords");
    countBox.setTooltip ("How many chords there are before the lane starts again");
    lengthAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "laneLen", lengthBox);
    countAtt = std::make_unique<juce::AudioProcessorValueTreeState::ComboBoxAttachment> (proc.apvts, "laneCount", countBox);
    for (auto* c : std::initializer_list<juce::Component*> { &onButton, &lengthBox, &countBox }) addAndMakeVisible (c);
    for (int i = 0; i < ChordLane::kSteps; ++i)
    {
        auto& b = steps[(size_t) i];
        b.setTitle ("Chord " + juce::String (i + 1));
        b.setTooltip ("Choose a chord. Keep stays on the chord before; None closes the strings");
        b.onClick = [this, i] { showMenu (i); };
        addAndMakeVisible (b);
    }
    timerCallback();
    startTimerHz (20);
}

void ChordLaneStrip::paint (juce::Graphics& g)
{
    g.setColour (colours::panel);
    g.fillRoundedRectangle (getLocalBounds().toFloat(), 5.0f);
    if (playing >= 0 && playing < (int) steps.size())
    {
        g.setColour (colours::brass);
        g.fillRect (steps[(size_t) playing].getBounds().withY (getHeight() - 3).withHeight (2).reduced (4, 0));
    }
}

void ChordLaneStrip::resized()
{
    auto area = getLocalBounds().reduced (4, 4);
    onButton.setBounds (area.removeFromLeft (76));
    area.removeFromLeft (4);
    lengthBox.setBounds (area.removeFromLeft (92));
    area.removeFromLeft (4);
    countBox.setBounds (area.removeFromLeft (100));
    area.removeFromLeft (8);
    const int count = juce::jmax (1, shownCount);
    for (int i = 0; i < count; ++i)
        steps[(size_t) i].setBounds (area.getX() + area.getWidth() * i / count, area.getY(), area.getWidth() / count - 4, area.getHeight());
}

void ChordLaneStrip::showMenu (int step)
{
    const auto names = ChordLane::stepNames();
    const int now = ChordLane::choiceOf (proc.apvts.getRawParameterValue (ChordLane::stepId (step)));
    const int shapes = (int) rv::ChordFollower::shapes().size();
    const auto choose = [safe = juce::Component::SafePointer<ChordLaneStrip> (this), step] (int choice)
    {
        return [safe, step, choice] { if (safe != nullptr) safe->setStep (step, choice); };
    };
    juce::PopupMenu menu;
    menu.addItem ("Keep the chord before", true, now == ChordLane::kKeep, choose (ChordLane::kKeep));
    menu.addItem ("None", true, now == ChordLane::kNone, choose (ChordLane::kNone));
    menu.addSeparator();
    for (int root = 0; root < 12; ++root)
    {
        juce::PopupMenu chords;
        for (int s = 0; s < shapes; ++s)
        {
            const int choice = ChordLane::choiceFor (root, s);
            chords.addItem (names[choice], true, now == choice, choose (choice));
        }
        menu.addSubMenu (names[ChordLane::choiceFor (root, 0)], chords, true, nullptr,
                         now >= ChordLane::choiceFor (root, 0) && now < ChordLane::choiceFor (root, 0) + shapes);
    }
    menu.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&steps[(size_t) step]));
}

void ChordLaneStrip::setStep (int step, int choice)
{
    auto* p = proc.apvts.getParameter (ChordLane::stepId (step));
    p->beginChangeGesture();
    p->setValueNotifyingHost (p->convertTo0to1 ((float) choice));
    p->endChangeGesture();
    timerCallback();
}

void ChordLaneStrip::timerCallback()
{
    const bool on = proc.apvts.getRawParameterValue ("laneOn")->load() > 0.5f;
    const int count = ChordLane::choiceOf (proc.apvts.getRawParameterValue ("laneCount")) + 1;
    for (int i = 0; i < ChordLane::kSteps; ++i)
    {
        const int choice = ChordLane::choiceOf (proc.apvts.getRawParameterValue (ChordLane::stepId (i)));
        steps[(size_t) i].setButtonText (choice == ChordLane::kKeep ? juce::String ("-")
                                         : proc.apvts.getParameter (ChordLane::stepId (i))->getCurrentValueAsText());
        steps[(size_t) i].setVisible (i < count);
        steps[(size_t) i].setAlpha (on ? 1.0f : 0.5f);
    }
    if (std::exchange (shownCount, count) != count) resized();
    if (const int step = proc.getLaneStep(); step != playing)
    {
        playing = step;
        repaint();
    }
}

// ---------------------------------------------------------------- decay curve
DecayCurve::DecayCurve (ResonanceVerbProcessor& p, juce::MidiKeyboardComponent& k) : proc (p), keyboard (k)
{
    for (int i = 0; i < (int) params.size(); ++i)
        params[(size_t) i] = proc.apvts.getParameter (ResonanceVerbProcessor::decayPointId (i));
    setTitle ("Decay by register");
    setTooltip ("Draw how long the strings of each register ring: above the line longer, below it shorter than Decay says. Double-click to make it flat");
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    startTimerHz (20);
}

DecayCurve::~DecayCurve()
{
    release();
}

rv::ResonatorSettings DecayCurve::current() const
{
    rv::ResonatorSettings s;
    for (size_t i = 0; i < params.size(); ++i)
        s.decayCurve[i] = params[i]->convertFrom0to1 (params[i]->getValue());
    return s;
}

float DecayCurve::xOf (int point) const
{
    return keyboard.getRectangleForKey ((int) rv::ResonatorSettings::decayPointNote (point)).getCentreX();
}

int DecayCurve::nearestPoint (float x) const
{
    int best = 0;
    for (int i = 1; i < (int) params.size(); ++i)
        if (std::abs (xOf (i) - x) < std::abs (xOf (best) - x)) best = i;
    return best;
}

void DecayCurve::paint (juce::Graphics& g)
{
    const auto area = getLocalBounds().toFloat().reduced (0.5f, 2.0f);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (area, 5.0f);
    g.setColour (colours::panelEdge);
    g.drawRoundedRectangle (area, 5.0f, 1.0f);
    g.setColour (colours::track);
    g.drawHorizontalLine ((int) area.getCentreY(), area.getX() + 4.0f, area.getRight() - 4.0f);

    const auto s = current();
    const auto yFor = [&] (float factor) { return area.getCentreY() - (area.getHeight() * 0.5f - 5.0f) * std::log10 (juce::jlimit (0.1f, 10.0f, factor)); };
    juce::Path line;
    for (float x = area.getX(); x <= area.getRight(); x += 2.0f)
    {
        // The note at this place; the points sit above their keys
        int i = 0;
        while (i < (int) params.size() - 2 && x > xOf (i + 1)) ++i;
        const float note = rv::ResonatorSettings::decayPointNote (i) + 18.0f * (x - xOf (i)) / (xOf (i + 1) - xOf (i));
        const float y = yFor (s.decayFactor (note));
        if (x <= area.getX()) line.startNewSubPath (x, y); else line.lineTo (x, y); // isEmpty() stays true until there is a line
    }
    auto fill = line;
    fill.lineTo (area.getRight(), area.getCentreY());
    fill.lineTo (area.getX(), area.getCentreY());
    fill.closeSubPath();
    g.setColour (colours::brass.withAlpha (0.18f));
    g.fillPath (fill);
    g.setColour (colours::brass);
    g.strokePath (line, juce::PathStrokeType (1.6f));
    for (int i = 0; i < (int) params.size(); ++i)
    {
        const bool lit = held[(size_t) i] || hover == i;
        const auto dot = juce::Rectangle<float> (lit ? 9.0f : 6.0f, lit ? 9.0f : 6.0f).withCentre ({ xOf (i), yFor (s.decayCurve[(size_t) i]) });
        g.setColour (lit ? colours::ivory : colours::brass);
        g.fillEllipse (dot);
    }

    g.setFont (juce::FontOptions (11.0f));
    g.setColour (colours::dimText);
    const auto value = hover >= 0 ? params[(size_t) hover]->getName (32) + "  " + params[(size_t) hover]->getCurrentValueAsText() : juce::String ("Decay by register");
    g.drawText (value, area.reduced (8.0f, 2.0f), juce::Justification::topRight);
}

void DecayCurve::setFrom (juce::Point<float> p)
{
    const float half = (float) getHeight() * 0.5f - 7.0f;
    const auto set = [&] (int i, float y)
    {
        if (! std::exchange (held[(size_t) i], true)) params[(size_t) i]->beginChangeGesture();
        const float factor = std::pow (10.0f, juce::jlimit (-1.0f, 1.0f, ((float) getHeight() * 0.5f - y) / half));
        params[(size_t) i]->setValueNotifyingHost (params[(size_t) i]->convertTo0to1 (std::abs (factor - 1.0f) < 0.08f ? 1.0f : factor));
    };
    // A quick stroke passes points between two mouse positions
    for (int i = 0; i < (int) params.size(); ++i)
        if (const float x = xOf (i); (x > juce::jmin (last.x, p.x) && x < juce::jmax (last.x, p.x)))
            set (i, juce::jmap (x, last.x, p.x, last.y, p.y));
    hover = nearestPoint (p.x);
    set (hover, p.y);
    last = p;
    repaint();
}

void DecayCurve::mouseDown (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu()) return;
    proc.setJoinGestures (true);
    last = e.position;
    setFrom (e.position);
}

void DecayCurve::mouseDrag (const juce::MouseEvent& e)
{
    if (! e.mods.isPopupMenu()) setFrom (e.position);
}

void DecayCurve::mouseUp (const juce::MouseEvent&) { release(); }

void DecayCurve::release()
{
    for (size_t i = 0; i < params.size(); ++i)
        if (std::exchange (held[i], false)) params[i]->endChangeGesture();
    proc.setJoinGestures (false);
}

void DecayCurve::mouseDoubleClick (const juce::MouseEvent&)
{
    release();
    proc.setJoinGestures (true);
    for (auto* p : params)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->getDefaultValue());
        p->endChangeGesture();
    }
    proc.setJoinGestures (false);
    repaint();
}

void DecayCurve::mouseMove (const juce::MouseEvent& e)
{
    if (const int n = nearestPoint (e.position.x); n != hover) { hover = n; repaint(); }
}

void DecayCurve::mouseExit (const juce::MouseEvent&) { hover = -1; repaint(); }

void DecayCurve::timerCallback()
{
    bool changed = false;
    for (size_t i = 0; i < params.size(); ++i)
        changed |= std::exchange (shown[i], params[i]->getValue()) != params[i]->getValue();
    if (changed) repaint();
}

void Panel::addExtra (std::unique_ptr<juce::Component> component, const juce::String& text, int span)
{
    auto c = std::make_unique<Control>();
    c->label = std::make_unique<juce::Label> (juce::String(), text);
    c->label->setJustificationType (juce::Justification::centred);
    c->label->setFont (juce::FontOptions (12.0f));
    c->label->setColour (juce::Label::textColourId, colours::dimText);
    c->label->setInterceptsMouseClicks (false, false);
    c->widget = std::move (component);
    c->span = span;
    addAndMakeVisible (*c->label);
    addAndMakeVisible (*c->widget);
    controls.push_back (std::move (c));
}

void Panel::setGraph (std::unique_ptr<juce::Component> picture)
{
    graph = std::move (picture);
    addAndMakeVisible (*graph);
}

void Panel::updateRelevance()
{
    for (auto& c : controls)
    {
        const float alpha = c->id.isEmpty() || isRelevant (proc, c->id) ? 1.0f : 0.4f;
        if (! juce::approximatelyEqual (c->widget->getAlpha(), alpha)) { c->widget->setAlpha (alpha); c->label->setAlpha (alpha); }
    }
}

void Panel::setLearnMode (bool on)
{
    learnMode = on;
    for (auto& c : controls) if (c->overlay != nullptr) c->overlay->setVisible (on);
    repaint();
}

void Panel::paint (juce::Graphics& g)
{
    const auto r = getLocalBounds().toFloat().reduced (0.5f);
    g.setColour (colours::panel);
    g.fillRoundedRectangle (r, 6.0f);
    g.setColour (colours::panelEdge);
    g.drawRoundedRectangle (r, 6.0f, 1.0f);
    g.setColour (colours::brass);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText (title.toUpperCase(), getLocalBounds().removeFromTop (24).reduced (10, 0), juce::Justification::centredLeft);
}

void Panel::paintOverChildren (juce::Graphics& g)
{
    if (learnMode) return;   // overlays show the mappings
    g.setFont (juce::FontOptions (10.0f, juce::Font::bold));
    for (auto& c : controls)
        if (const int cc = c->parameterIndex >= 0 ? proc.getCcForParameter (c->parameterIndex) : -1; cc >= 0)
        {
            const auto badge = c->label->getBounds().removeFromRight (34).withHeight (14).toFloat();
            g.setColour (colours::brass.withAlpha (0.25f));
            g.fillRoundedRectangle (badge, 3.0f);
            g.setColour (colours::brass);
            g.drawText ("CC" + juce::String (cc), badge, juce::Justification::centred);
        }
}

void Panel::resized()
{
    auto area = getLocalBounds().reduced (6);
    area.removeFromTop (20);
    if (graph != nullptr) graph->setBounds (area.removeFromTop (area.getHeight() - 84).reduced (4, 2));
    constexpr int cols = 5;
    int cells = 0;
    for (auto& c : controls) cells += c->span;
    const int rows = juce::jmax (1, (cells + cols - 1) / cols);
    const int rowH = area.getHeight() / rows;
    // How many cells each row holds; its controls share the whole width
    std::vector<int> used { 0 };
    for (auto& c : controls)
    {
        if (used.back() + c->span > cols) used.push_back (0);
        used.back() += c->span;
    }

    int col = 0, row = 0;
    for (auto& c : controls)
    {
        if (col + c->span > cols) { col = 0; ++row; }
        auto cell = juce::Rectangle<int> (area.getX() + col * area.getWidth() / used[(size_t) row], area.getY() + row * rowH, area.getWidth() * c->span / used[(size_t) row], rowH).reduced (3);
        if (dynamic_cast<juce::Slider*> (c->widget.get()) != nullptr && cell.getHeight() > 92)
            cell = cell.withSizeKeepingCentre (cell.getWidth(), 92);           // consistent knob size
        if (c->overlay != nullptr) c->overlay->setBounds (cell);
        c->label->setBounds (cell.removeFromTop (16));
        if (dynamic_cast<juce::Slider*> (c->widget.get()) != nullptr)
            c->widget->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), juce::jmin (cell.getHeight(), 76)));
        else
            c->widget->setBounds (cell.withSizeKeepingCentre (cell.getWidth(), juce::jmin (26, cell.getHeight())));
        col += c->span;
    }
}
} // namespace rvui

// ---------------------------------------------------------------- editor
ResonanceVerbEditor::ResonanceVerbEditor (ResonanceVerbProcessor& p)
    : AudioProcessorEditor (p), proc (p), keyboard (p)
{
    setLookAndFeel (&lnf);
    setWantsKeyboardFocus (true);

    undoButton.setTooltip ("Undo (Cmd/Ctrl+Z)");
    redoButton.setTooltip ("Redo (Shift+Cmd+Z / Ctrl+Y)");
    undoButton.onClick = [this] { proc.getUndoManager().undo(); updateUndoButtons(); };
    redoButton.onClick = [this] { proc.getUndoManager().redo(); updateUndoButtons(); };

    prevButton.setTooltip ("Previous preset");
    nextButton.setTooltip ("Next preset");
    prevButton.onClick = [this] { proc.getPresetManager().loadNext (-1); };
    nextButton.onClick = [this] { proc.getPresetManager().loadNext (+1); };
    presetButton.setTooltip ("Open the preset browser");
    presetButton.setTitle ("Current preset");
    presetButton.onClick = [this] { setBrowserVisible (browser == nullptr || ! browser->isVisible()); };
    saveButton.setTooltip ("Save: overwrites the current user preset, or opens Save As for factory presets");
    saveButton.onClick = [this] { quickSave(); };

    midiButton.setTooltip ("MIDI Learn and mappings");
    midiButton.setColour (juce::TextButton::buttonOnColourId, rvui::colours::brass);
    midiButton.onClick = [this] { showMidiMenu(); };

    freezeButton.setClickingTogglesState (true);
    freezeButton.setTitle ("Freeze");
    freezeButton.setTooltip ("Hold everything that is ringing; new input is ignored");
    freezeAtt = std::make_unique<juce::AudioProcessorValueTreeState::ButtonAttachment> (proc.apvts, "freeze", freezeButton);
    freezeOverlay = std::make_unique<rvui::LearnOverlay> (proc, proc.apvts.getParameter ("freeze")->getParameterIndex(), "Freeze");

    for (auto* c : std::initializer_list<juce::Component*> { &undoButton, &redoButton, &abButton, &prevButton, &nextButton, &presetButton,
                                                             &saveButton, &midiButton, &freezeButton, &keyboard })
        canvas.addAndMakeVisible (c);
    canvas.addChildComponent (*freezeOverlay);

    using P = rvui::Panel;
    using L = std::vector<std::pair<juce::String, juce::String>>;
    panels.push_back (std::make_unique<P> ("Performance", proc, L {
        { "mode", "Mode" }, { "scale", "Scale" }, { "pedal", "Pedal" },
        { "scaleRoot", "Root" }, { "scaleLow", "Low" }, { "scaleHigh", "High" } }));
    panels.push_back (std::make_unique<P> ("Input", proc, L {
        { "inHP", "High-Pass" }, { "inLP", "Low-Pass" }, { "drive", "Drive" }, { "excite", "Excite" },
        { "exciteSrc", "Source" }, { "follow", "Follow" }, { "followTime", "Follow Time" } }));
    panels.push_back (std::make_unique<P> ("Strings", proc, L {
        { "decay", "Decay" }, { "release", "Damper" }, { "hfDamp", "HF Damp" }, { "bright", "Bright" },
        { "detune", "Detune" }, { "inharm", "Inharm." }, { "velSens", "Velocity" }, { "spread", "Spread" },
        { "unison", "Unison" } }));
    panels.push_back (std::make_unique<P> ("Character", proc, L {
        { "halo", "Halo" }, { "doubleDecay", "Dbl Decay" }, { "body", "Body" }, { "bodySize", "Body Size" },
        { "bleed", "Bleed" }, { "strSet", "String Set" }, { "prepared", "Prepared" }, { "bow", "E-Bow" } }));
    panels.push_back (std::make_unique<P> ("Tuning", proc, L {
        { "a4", "A4" }, { "stretch", "Stretch" }, { "bendRange", "Bend" },
        { "temper", "Temperament" }, { "root", "Temp. Root" } }));
    {
        auto button = std::make_unique<TuningButton> (proc.noteTuning, "Standard");
        button->setTooltip ("Scala scales, keyboard maps and MTS-ESP. When one is in use, it replaces A4, Stretch and Temperament.");
        button->onTuningChanged = [&p] { p.updateHostDisplay (juce::AudioProcessorListener::ChangeDetails().withNonParameterStateChanged (true)); };
        tuningButton = button.get();
        panels.back()->addExtra (std::move (button), "Scale", 2);
    }
    panels.push_back (std::make_unique<P> ("Blur", proc, L {
        { "blur", "Amount" }, { "blurSize", "Size" }, { "blurTail", "Tail" }, { "blurMod", "Motion" } }));
    panels.push_back (std::make_unique<P> ("Space & Tone", proc, L {
        { "preDelay", "Pre-Delay" }, { "lowCut", "Low Cut" }, { "tilt", "Tilt" }, { "duck", "Duck" },
        { "duckRel", "Duck Rel." } }));
    panels.push_back (std::make_unique<P> ("Dynamics", proc, L {
        { "compThr", "Threshold" }, { "compRatio", "Ratio" }, { "compAtk", "Attack" }, { "compRel", "Release" },
        { "makeup", "Makeup" } }));
    panels.push_back (std::make_unique<P> ("Output", proc, L {
        { "width", "Width" }, { "mix", "Dry/Wet" }, { "out", "Output" } }));
    panels[5]->setGraph (std::make_unique<rvui::BlurGraph> (proc));
    panels[6]->setGraph (std::make_unique<rvui::ToneGraph> (proc));
    panels[7]->setGraph (std::make_unique<rvui::DynamicsGraph> (proc));
    panels[8]->setGraph (std::make_unique<rvui::LevelGraph> (proc));
    for (auto& panel : panels) canvas.addAndMakeVisible (*panel);

    canvas.addAndMakeVisible (decayCurve);
    canvas.addAndMakeVisible (chordLane);
    addAndMakeVisible (canvas);
    canvas.setSize (kWidth, kHeight);
    layoutCanvas();

    const int width = proc.editorWidth.load();      // before the limits, which size the window
    setResizable (true, true);
    setResizeLimits (kWidth * 6 / 10, kHeight * 6 / 10, kWidth * 2, kHeight * 2);
    getConstrainer()->setFixedAspectRatio ((double) kWidth / kHeight);
    setSize (width, juce::roundToInt (width * (double) kHeight / kWidth));
    timerCallback();
    startTimerHz (30);
}

ResonanceVerbEditor::~ResonanceVerbEditor()
{
    stopTimer();
    proc.startMidiLearn (-1);
    setLookAndFeel (nullptr);
}

void ResonanceVerbEditor::setBrowserVisible (bool show)
{
    if (show && browser == nullptr)
    {
        browser = std::make_unique<rvui::PresetBrowser> (proc);
        browser->onClose = [this] { setBrowserVisible (false); };
        canvas.addChildComponent (*browser);
        browser->setBounds (panelArea);
    }
    if (browser == nullptr) return;
    if (show) { setLearnMode (false); browser->refresh(); }
    browser->setVisible (show);
    if (show) browser->toFront (true);
    else grabKeyboardFocus();
}

void ResonanceVerbEditor::setLearnMode (bool on)
{
    learnMode = on;
    if (on && browser != nullptr) browser->setVisible (false);
    if (! on) proc.startMidiLearn (-1);
    for (auto& panel : panels) panel->setLearnMode (on);
    freezeOverlay->setVisible (on);
    if (on) freezeOverlay->toFront (false);
    midiButton.setToggleState (on, juce::dontSendNotification);
    midiButton.setColour (juce::TextButton::buttonColourId, on ? rvui::colours::brass : rvui::colours::track);
    midiButton.setColour (juce::TextButton::textColourOffId, on ? rvui::colours::background : rvui::colours::ivory);
    repaint();
}

void ResonanceVerbEditor::showMidiMenu()
{
    juce::PopupMenu m;
    m.addItem (1, "MIDI Learn mode", true, learnMode);
    m.addSeparator();
    bool anyMapped = false;
    juce::PopupMenu mappings;
    const auto& params = proc.getParameters();
    for (int i = 0; i < params.size(); ++i)
        if (const int cc = proc.getCcForParameter (i); cc >= 0)
        {
            anyMapped = true;
            mappings.addItem (1000 + i, "CC " + juce::String (cc) + "  ->  " + params[i]->getName (40) + "   (click to clear)");
        }
    m.addSubMenu ("Current mappings", mappings, anyMapped);
    m.addItem (2, "Clear all mappings", anyMapped);
    m.addSeparator();
    m.addItem (3, "Save mappings as default", anyMapped);
    m.addItem (4, "Recall default mappings");

    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (&midiButton),
                     [safe = juce::Component::SafePointer<ResonanceVerbEditor> (this)] (int r)
    {
        auto* self = safe.getComponent();
        if (self == nullptr || r == 0) return;
        auto& pr = self->proc;
        if (r == 1) self->setLearnMode (! self->learnMode);
        else if (r == 2) pr.clearAllMidiMappings();
        else if (r == 3) pr.saveMidiMapAsDefault();
        else if (r == 4) pr.recallDefaultMidiMap();
        else if (r >= 1000) pr.clearMidiMapping (r - 1000);
        self->repaint();
    });
}

void ResonanceVerbEditor::quickSave()
{
    auto& pm = proc.getPresetManager();
    const auto cur = pm.getCurrent();
    if (! cur.isFactory && cur.isValid())
    {
        if (const auto r = pm.save (cur.name, cur.category, cur.author, cur.description, true); r.failed())
            juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                              .withTitle ("Save failed").withMessage (r.getErrorMessage()).withButton ("OK", 0), nullptr);
        if (browser != nullptr) browser->refresh();
        return;
    }
    setBrowserVisible (true);
    browser->openSaveAs();
}

bool ResonanceVerbEditor::keyPressed (const juce::KeyPress& k)
{
    const auto cmd = juce::ModifierKeys::commandModifier;
    if (k == juce::KeyPress ('z', cmd, 0))
    {
        proc.getUndoManager().undo(); updateUndoButtons(); return true;
    }
    if (k == juce::KeyPress ('z', cmd | juce::ModifierKeys::shiftModifier, 0) || k == juce::KeyPress ('y', cmd, 0))
    {
        proc.getUndoManager().redo(); updateUndoButtons(); return true;
    }
    if (k == juce::KeyPress::escapeKey && learnMode) { setLearnMode (false); return true; }
    return false;
}

void ResonanceVerbEditor::updateUndoButtons()
{
    auto& um = proc.getUndoManager();
    undoButton.setEnabled (um.canUndo());
    redoButton.setEnabled (um.canRedo());
    undoButton.setTooltip (um.canUndo() ? "Undo " + um.getUndoDescription() + "  (Cmd/Ctrl+Z)" : juce::String ("Nothing to undo"));
    redoButton.setTooltip (um.canRedo() ? "Redo " + um.getRedoDescription() + "  (Shift+Cmd+Z / Ctrl+Y)" : juce::String ("Nothing to redo"));
}

void ResonanceVerbEditor::paintCanvas (juce::Graphics& g)
{
    auto title = canvas.getLocalBounds().removeFromTop (52).reduced (16, 6).removeFromLeft (230);
    g.setColour (rvui::colours::ivory);
    g.setFont (juce::FontOptions (22.0f, juce::Font::bold));
    g.drawText ("RESONANCE VERB", title.removeFromTop (26), juce::Justification::bottomLeft);
    g.setColour (rvui::colours::dimText);
    g.setFont (juce::FontOptions (11.5f));
    g.setColour (lastChordText.isEmpty() ? rvui::colours::dimText : rvui::colours::brass);
    g.drawText (lastChordText.isEmpty() ? juce::String ("sympathetic string resonator") : lastChordText, title, juce::Justification::topLeft);

    const int ringing = proc.getActiveVoices();
    g.setColour (ringing > 0 ? rvui::colours::glow : rvui::colours::dimText);
    g.setFont (juce::FontOptions (13.0f));
    g.drawText (ringing == 0 ? juce::String ("No strings ringing") : juce::String (ringing) + " of 64 strings ringing", stringsArea, juce::Justification::centredRight);
}

void ResonanceVerbEditor::paintOverCanvas (juce::Graphics& g)
{
    if (! learnMode) return;
    const auto banner = keyboard.getBounds().removeFromBottom (26).reduced (keyboard.getWidth() / 4, 0).toFloat();
    g.setColour (rvui::colours::background.withAlpha (0.85f));
    g.fillRoundedRectangle (banner, 6.0f);
    g.setColour (rvui::colours::glow);
    g.setFont (juce::FontOptions (13.0f, juce::Font::bold));
    g.drawText ("MIDI LEARN: click a control, then move a knob on your controller. Right-click to clear. Esc to finish.",
                banner, juce::Justification::centred);
}

void ResonanceVerbEditor::resized()
{
    proc.editorWidth = getWidth();
    canvas.setTransform (juce::AffineTransform::scale ((float) getWidth() / (float) kWidth));
}

void ResonanceVerbEditor::layoutCanvas()
{
    auto area = canvas.getLocalBounds();
    auto header = area.removeFromTop (52).reduced (16, 11);
    freezeButton.setBounds (header.removeFromRight (92));
    freezeOverlay->setBounds (freezeButton.getBounds().expanded (2));
    header.removeFromRight (8);
    midiButton.setBounds (header.removeFromRight (64));
    header.removeFromRight (14);
    saveButton.setBounds (header.removeFromRight (56));
    header.removeFromRight (4);
    nextButton.setBounds (header.removeFromRight (28));
    header.removeFromRight (4);
    presetButton.setBounds (header.removeFromRight (250));
    header.removeFromRight (4);
    prevButton.setBounds (header.removeFromRight (28));
    header.removeFromRight (12);
    abButton.setBounds (header.removeFromRight (42));
    header.removeFromRight (4);
    redoButton.setBounds (header.removeFromRight (54));
    header.removeFromRight (4);
    undoButton.setBounds (header.removeFromRight (54));
    header.removeFromRight (14);
    header.removeFromLeft (236);
    stringsArea = header;

    auto kb = area.removeFromTop (96).reduced (16, 4);
    keyboard.setBounds (kb);
    keyboard.setKeyWidth ((float) kb.getWidth() / 52.0f);   // 52 white keys, A0..C8

    decayCurve.setBounds (area.removeFromTop (40).reduced (16, 0));
    area.removeFromTop (4);
    chordLane.setBounds (area.removeFromTop (34).reduced (16, 0));

    area.reduce (12, 8);
    panelArea = area;
    const int rowH = area.getHeight() / 3;
    const int colW = area.getWidth() / 3;
    for (size_t i = 0; i < panels.size(); ++i)
    {
        const int r = (int) i / 3, c = (int) i % 3;
        panels[i]->setBounds (juce::Rectangle<int> (area.getX() + c * colW, area.getY() + r * rowH, colW, rowH).reduced (4));
    }
    if (browser != nullptr) browser->setBounds (panelArea);
}

void ResonanceVerbEditor::timerCallback()
{
    keyboard.refresh();
    if (const int ringing = proc.getActiveVoices(); std::exchange (lastRinging, ringing) != ringing) canvas.repaint (stringsArea);
    for (auto& panel : panels) panel->updateRelevance();
    updateUndoButtons();

    const int follow = (int) proc.apvts.getRawParameterValue ("follow")->load();
    const auto chord = proc.getFollowedChordName();
    const auto chordText = follow == 0 ? juce::String()
                         : follow % 2 == 0 ? juce::String ("Following the notes")
                         : chord.isEmpty() ? juce::String ("Listening for a chord") : "Following: " + chord;
    if (chordText != lastChordText)
    {
        lastChordText = chordText;
        canvas.repaint (0, 0, 240, 52);
    }
    if (tuningButton != nullptr)
        tuningButton->setButtonText (proc.noteTuning.isMtsConnected() ? juce::String ("MTS-ESP") : proc.noteTuning.getName());

    auto& pm = proc.getPresetManager();
    const auto text = pm.getCurrent().name + (pm.isModified() ? " *" : "");
    if (text != lastPresetText)
    {
        lastPresetText = text;
        presetButton.setButtonText (text);
    }

    const int version = proc.getMidiMapVersion(), target = proc.getMidiLearnTarget();
    if (version != lastMapVersion || target != lastLearnTarget)
    {
        lastMapVersion = version;
        lastLearnTarget = target;
        for (auto& panel : panels) panel->repaint();
        freezeOverlay->repaint();
    }
}
