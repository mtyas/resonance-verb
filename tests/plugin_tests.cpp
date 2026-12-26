// SPDX-License-Identifier: AGPL-3.0-or-later
// Resonance Verb — headless tests for the plugin layer: undo/redo, presets, MIDI learn,
// session state. Uses a temporary preset folder and settings file; never touches the
// user's real presets, settings or Trash.
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "Graphs.h"
#include "ABCompareTest.h"

namespace
{
int failures = 0;

void check (bool ok, const juce::String& what, const juce::String& detail = {})
{
    std::printf ("  [%s] %-58s %s\n", ok ? "PASS" : "FAIL", what.toRawUTF8(), detail.toRawUTF8());
    if (! ok) ++failures;
}

juce::RangedAudioParameter* param (ResonanceVerbProcessor& p, const juce::String& id)
{
    return p.apvts.getParameter (id);
}

float real (ResonanceVerbProcessor& p, const juce::String& id)
{
    auto* r = param (p, id);
    return r->convertFrom0to1 (r->getValue());
}

/** Finds a part of the window, however deep it lies */
template <typename Type>
Type* findIn (juce::Component& parent)
{
    for (auto* c : parent.getChildren())
    {
        if (auto* found = dynamic_cast<Type*> (c)) return found;
        if (auto* found = findIn<Type> (*c)) return found;
    }
    return nullptr;
}

void gestureSet (ResonanceVerbProcessor& p, const juce::String& id, float realValue)
{
    auto* r = param (p, id);
    r->beginChangeGesture();
    r->setValueNotifyingHost (r->convertTo0to1 (realValue));
    r->endChangeGesture();
}

void sendCC (ResonanceVerbProcessor& p, int cc, int value)
{
    juce::AudioBuffer<float> buffer (2, 256);
    buffer.clear();
    juce::MidiBuffer midi;
    midi.addEvent (juce::MidiMessage::controllerEvent (1, cc, value), 10);
    p.processBlock (buffer, midi);
}

void isolate (ResonanceVerbProcessor& p, const juce::File& dir)
{
    p.getPresetManager().setSettingsFile (dir.getChildFile ("test.settings"));
    p.getPresetManager().setUserDirectory (dir.getChildFile ("Presets"));
    p.clearAllMidiMappings();
    p.getUndoManager().clearUndoHistory();
}
} // namespace

int main()
{
    juce::ScopedJuceInitialiser_GUI gui;
    const auto dir = juce::File::getSpecialLocation (juce::File::tempDirectory)
                         .getChildFile ("rv-plugin-tests-" + juce::Uuid().toString());
    dir.createDirectory();

    auto proc = std::make_unique<ResonanceVerbProcessor>();
    auto& p = *proc;
    isolate (p, dir);
    p.prepareToPlay (48000.0, 512);
    auto& pm = p.getPresetManager();
    auto& um = p.getUndoManager();

    std::puts ("Older sessions");
    {
        ResonanceVerbProcessor old;
        juce::MemoryBlock state;
        old.getStateInformation (state);
        auto xml = juce::AudioProcessor::getXmlFromBinary (state.getData(), (int) state.getSize());
        auto* params = xml->getChildByName ("ResonanceVerb");
        for (auto* e = params->getFirstChildElement(); e != nullptr;)
        {
            auto* next = e->getNextElement();
            if (juce::StringArray ("strSet", "prepared", "bow").contains (e->getStringAttribute ("id"))) params->removeChildElement (e, true);
            e = next;
        }
        juce::AudioProcessor::copyXmlToBinary (*xml, state);
        ResonanceVerbProcessor fresh;
        fresh.apvts.getParameter ("bow")->setValueNotifyingHost (0.8f);
        fresh.apvts.getParameter ("strSet")->setValueNotifyingHost (1.0f);
        fresh.setStateInformation (state.getData(), (int) state.getSize());
        check (fresh.apvts.getRawParameterValue ("bow")->load() == 0.0f && fresh.apvts.getRawParameterValue ("strSet")->load() == 0.0f,
               "Parameters missing from an older session get their defaults", "");
    }

    std::puts ("Factory presets");
    {
        juce::StringArray bad;
        for (const auto& preset : rv::factoryPresets())
            for (const auto& [id, value] : preset.values)
                if (param (p, id) == nullptr) bad.add (juce::String (preset.name) + ":" + id);
        check (bad.isEmpty(), "Every factory preset parameter ID exists", bad.isEmpty() ? juce::String ((int) rv::factoryPresets().size()) + " presets" : bad.joinIntoString (", "));
        p.setCurrentProgram (4);
        check (p.getCurrentProgram() == 4 && pm.getCurrent().name == rv::factoryPresets()[4].name,
               "Host program change loads factory preset", pm.getCurrent().name);
        check (! pm.isModified(), "Freshly loaded preset is not modified");
    }

    std::puts ("Undo / redo");
    {
        pm.loadFactory (0);
        um.clearUndoHistory();
        gestureSet (p, "decay", 12.0f);
        check (um.canUndo() && um.getUndoDescription() == "Decay", "Control gesture is one undo step", um.getUndoDescription());
        um.undo();
        check (std::abs (real (p, "decay") - 8.0f) < 0.01f, "Undo restores the previous value", juce::String (real (p, "decay"), 2) + " s");
        um.redo();
        check (std::abs (real (p, "decay") - 12.0f) < 0.01f, "Redo re-applies it", juce::String (real (p, "decay"), 2) + " s");

        um.clearUndoHistory();
        param (p, "mix")->setValueNotifyingHost (0.9f);            // automation-style: no gesture
        sendCC (p, 1, 64);                                         // unmapped CC
        check (! um.canUndo(), "Automation / MIDI changes are not recorded");

        um.clearUndoHistory();
        pm.loadFactory (2);                                        // Open Grand: Scale mode
        check ((int) real (p, "mode") == 2 && um.getUndoDescription().startsWith ("Load preset"),
               "Preset load is a single undo step", um.getUndoDescription());
        um.undo();
        check ((int) real (p, "mode") == 0 && std::abs (real (p, "mix") - 0.9f) < 0.01f,
               "Undoing a preset load restores every parameter");
    }

    std::puts ("Preset library");
    {
        pm.loadFactory (0);
        check (! pm.isModified(), "Init preset not modified");
        gestureSet (p, "freeze", 1.0f);
        check (! pm.isModified(), "Freeze / pedal don't mark a preset modified");
        gestureSet (p, "freeze", 0.0f);
        gestureSet (p, "decay", 12.0f);
        gestureSet (p, "scale", 7.0f);
        check (pm.isModified(), "Editing a control marks it modified");

        auto r = pm.save ("My Test Preset", "Tests", "Tester", "A test preset.", false);
        const auto file = pm.getUserDirectory().getChildFile ("My Test Preset.rvpreset");
        check (r.wasOk() && file.existsAsFile(), "Save As writes a .rvpreset file", file.getFileName());
        check (pm.getCurrent().name == "My Test Preset" && ! pm.isModified(), "Saved preset becomes current, unmodified");
        check (pm.getCategories().contains ("Tests"), "Custom category appears in the library");
        check (pm.save ("My Test Preset", "Tests", "", "", false).getErrorMessage() == "exists",
               "Saving over an existing name needs confirmation");

        pm.loadFactory (0);
        const rv::PresetInfo* mine = nullptr;
        for (const auto& info : pm.getAll()) if (info.name == "My Test Preset") mine = &info;
        check (mine != nullptr && pm.load (*mine) && std::abs (real (p, "decay") - 12.0f) < 0.01f && (int) real (p, "scale") == 7,
               "User preset round-trips its values", juce::String (real (p, "decay"), 2) + " s, scale " + juce::String ((int) real (p, "scale")));

        pm.setFavourite (pm.getCurrent(), true);
        check (pm.isFavourite (pm.getCurrent()), "Favourites persist", pm.getSettings().getFile().getFileName());

        r = pm.rename (pm.getCurrent(), "Renamed Preset");
        check (r.wasOk() && ! file.existsAsFile() && pm.getUserDirectory().getChildFile ("Renamed Preset.rvpreset").existsAsFile()
                   && pm.getCurrent().name == "Renamed Preset",
               "Rename moves the file and keeps it current");
        check (pm.isFavourite (pm.getCurrent()), "A renamed preset keeps its star");
        {
            auto at = [&] { for (int i = 0; i < pm.getAll().size(); ++i) if (pm.getAll()[i].getKey() == pm.getCurrent().getKey()) return i; return -1; };
            check (pm.listed (rv::PresetManager::ownOnes).size() == 1 && pm.listed (rv::PresetManager::favouriteOnes).size() == 1
                       && pm.listed (rv::PresetManager::lastUsed).front() == at(), "Own, favourite and last used presets have their groups");
            const auto category = pm.getAll()[2].category;
            const auto inside = pm.listed (category);
            pm.setGroup (category);
            pm.load (rv::PresetInfo (pm.getAll()[inside.front()]));
            bool within = inside.size() > 1;
            for (size_t i = 1; i <= inside.size(); ++i) { pm.loadNext (1); within &= at() == inside[i % inside.size()]; }
            pm.loadNext (-1);
            within &= at() == inside.back();
            for (int i = 0; i < 20; ++i) { const int was = at(); pm.loadRandom(); within &= at() != was && pm.getCurrent().category == category; }
            check (within, "The arrows and Random stay within the group", category);
            pm.setGroup (rv::PresetManager::lastUsed);
            const auto order = pm.listed (rv::PresetManager::lastUsed);
            bool same = true;
            for (size_t i = 1; i < order.size(); ++i) { pm.loadNext (1); same &= at() == order[i]; }
            check (same && pm.listed (rv::PresetManager::lastUsed) == order, "Stepping through the last used presets keeps their order");
            pm.setGroup (rv::PresetManager::everything);
            pm.load (rv::PresetInfo (pm.getAll()[pm.listed (rv::PresetManager::ownOnes).front()]));
        }

        const auto external = dir.getChildFile ("Shared.rvpreset");
        juce::XmlElement xml ("ResonanceVerbPreset");
        xml.setAttribute ("name", "Shared From Friend");
        xml.setAttribute ("category", "Imported");
        xml.createNewChildElement ("PARAM")->setAttribute ("id", "decay");
        xml.getChildByName ("PARAM")->setAttribute ("value", 3.5);
        xml.writeTo (external);
        r = pm.import (external);
        bool found = false;
        for (const auto& info : pm.getAll()) found |= info.name == "Shared From Friend" && info.category == "Imported";
        check (r.wasOk() && found, "Import copies a preset into the library");
        check (! pm.import (dir.getChildFile ("test.settings")).wasOk(), "Import rejects non-preset files");
    }

    std::puts ("MIDI learn");
    {
        const int mixIndex = param (p, "mix")->getParameterIndex();
        const int decayIndex = param (p, "decay")->getParameterIndex();
        p.startMidiLearn (mixIndex);
        sendCC (p, 21, 64);
        check (p.getCcForParameter (mixIndex) == 21 && p.getMidiLearnTarget() == -1, "Learn maps the next CC to the control", "CC 21");
        check (std::abs (param (p, "mix")->getValue() - 64.0f / 127.0f) < 1e-4f, "Mapped CC drives the parameter");
        sendCC (p, 21, 127);
        check (param (p, "mix")->getValue() > 0.999f, "Full CC range reaches the maximum");

        p.startMidiLearn (decayIndex);
        sendCC (p, 21, 0);
        check (p.getCcForParameter (decayIndex) == 21 && p.getCcForParameter (mixIndex) == -1, "Re-learning a CC moves it to the new control");

        p.startMidiLearn (param (p, "freeze")->getParameterIndex());
        sendCC (p, 64, 127);
        check (real (p, "freeze") > 0.5f, "Learned CC64 drives Freeze instead of the pedal");
        p.clearMidiMapping (param (p, "freeze")->getParameterIndex());
        check (p.getCcForParameter (param (p, "freeze")->getParameterIndex()) == -1, "Clear mapping");
        gestureSet (p, "freeze", 0.0f);

        sendCC (p, 123, 0);   // all notes off: never learnable
        check (p.getCcForParameter (decayIndex) == 21, "Channel-mode CCs (120-127) are not learnable");
    }

    std::puts ("Tuning");
    {
        ResonanceVerbProcessor a;
        isolate (a, dir);
        a.prepareToPlay (48000.0, 512);
        check (a.noteTuning.setScale (NoteTuning::getEqualScale (19), "19 equal steps").isEmpty(), "Scala scale loads");
        // Ring the string of MIDI note 70: one step above A in 19 equal steps is not B flat
        gestureSet (a, "mix", 1.0f); gestureSet (a, "blur", 0.0f); gestureSet (a, "unison", 0.0f); gestureSet (a, "inharm", 0.0f);
        auto frequency = [] (ResonanceVerbProcessor& q)
        {
            juce::Random rng (2);
            std::vector<float> out;
            for (int b = 0; b < 200; ++b)
            {
                juce::AudioBuffer<float> buffer (2, 512);
                for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 512; ++i) buffer.setSample (ch, i, b < 40 ? 0.2f * (rng.nextFloat() - 0.5f) : 0.0f);
                juce::MidiBuffer midi;
                if (b == 0) midi.addEvent (juce::MidiMessage::noteOn (1, 70, 1.0f), 0);
                q.processBlock (buffer, midi);
                if (b >= 60) out.insert (out.end(), buffer.getReadPointer (0), buffer.getReadPointer (0) + 512);
            }
            double best = 0, found = 0;
            for (double f = 430; f < 480; f += 0.25)
            {
                double re = 0, im = 0;
                for (size_t i = 0; i < out.size(); ++i) { re += out[i] * std::cos (6.283185307 * f * (double) i / 48000.0); im += out[i] * std::sin (6.283185307 * f * (double) i / 48000.0); }
                if (re * re + im * im > best) { best = re * re + im * im; found = f; }
            }
            return found;
        };
        const double expected = 440.0 * std::exp2 (1.0 / 19.0), got = frequency (a);
        check (std::abs (got - expected) < 0.6, "Strings ring at the scale's pitch",
               juce::String (got, 2) + " Hz, expected " + juce::String (expected, 2));
        juce::MemoryBlock state;
        a.getStateInformation (state);
        ResonanceVerbProcessor b;
        isolate (b, dir);
        b.setStateInformation (state.getData(), (int) state.getSize());
        b.noteTuning.update();   // normally done by processBlock
        check (b.noteTuning.getName() == "19 equal steps" && std::abs (b.noteTuning.getFrequency (70.0f) - expected) < 0.01, "Scale restored with the session");
    }

    std::puts ("Decay curve");
    {
        ResonanceVerbProcessor c;
        isolate (c, dir);
        juce::MidiKeyboardState keys;
        std::unique_ptr<juce::AudioProcessorEditor> window (c.createEditor());
        auto* curve = findIn<rvui::DecayCurve> (*window);
        check (curve != nullptr && curve->getHeight() >= 36, "It is in the window");
        const auto at = [&] (int i) { return real (c, ("decay" + juce::String (i)).toRawUTF8()); };
        const auto flat = [&] { bool f = true; for (int i = 1; i <= 5; ++i) f &= std::abs (at (i) - 1.0f) < 1e-4f; return f; };
        const auto mouse = [&] (float x, float y)
        {
            const auto now = juce::Time::getCurrentTime();
            return juce::MouseEvent (juce::Desktop::getInstance().getMainMouseSource(), { x, y }, juce::ModifierKeys::leftButtonModifier, 1, 0, 0, 0, 0, curve, curve, now, { x, y }, now, 1, true);
        };
        const float w = (float) curve->getWidth(), h = (float) curve->getHeight();
        curve->mouseDown (mouse (0, 4));
        curve->mouseDrag (mouse (w, h - 4));   // one quick stroke from long to short
        curve->mouseUp (mouse (w, h - 4));
        check (at (1) > 5 && at (1) > at (2) && at (2) > at (3) && at (3) > at (4) && at (4) > at (5) && at (5) < 0.2f, "A quick stroke sets every point it passes",
               juce::String (at (1), 2) + " " + juce::String (at (2), 2) + " " + juce::String (at (3), 2) + " " + juce::String (at (4), 2) + " " + juce::String (at (5), 2));
        c.getUndoManager().undo();
        check (flat() && ! c.getUndoManager().canUndo(), "One stroke is one undo step");
        c.getUndoManager().redo();
        curve->mouseDoubleClick (mouse (10, 10));
        check (flat(), "A double-click makes it flat");
        c.getUndoManager().undo();
        check (at (1) > 5 && at (5) < 0.2f, "and undo brings it back");
        c.getPresetManager().loadFactory (2);
        check (flat(), "Factory presets have a flat curve");
        window.reset();
    }

    std::puts ("Chord lane");
    {
        struct Song : juce::AudioPlayHead
        {
            double beats = 0.0;
            bool playing = true;
            juce::Optional<PositionInfo> getPosition() const override
            {
                PositionInfo info;
                info.setPpqPosition (beats);
                info.setBpm (120.0);
                info.setTimeSignature (TimeSignature { 3, 4 });
                info.setIsPlaying (playing);
                return info;
            }
        };
        // Plays from a place in the song, 120 bpm in 3/4, and returns the sound
        const auto play = [&] (ResonanceVerbProcessor& c, Song& song, int blockSize, int length)
        {
            juce::AudioBuffer<float> all (2, length);
            juce::MidiBuffer midi;
            for (int pos = 0; pos < length; pos += blockSize)
            {
                juce::AudioBuffer<float> block (2, blockSize);
                const int first = juce::roundToInt (song.beats * 24000.0);   // noise that belongs to the place in the song
                for (int i = 0; i < blockSize; ++i)
                    for (int ch = 0; ch < 2; ++ch) block.setSample (ch, i, juce::Random (first + i).nextFloat() * 0.2f);
                c.processBlock (block, midi);
                for (int ch = 0; ch < 2; ++ch) all.copyFrom (ch, pos, block, ch, 0, blockSize);
                if (song.playing) song.beats += blockSize * 2.0 / 48000.0;
            }
            return all;
        };
        const auto openClasses = [] (const ResonanceVerbProcessor& c)
        {
            int mask = 0;
            for (int n = 0; n < 128; ++n) if (c.isStringOpen (n)) mask |= 1 << (n % 12);
            return mask;
        };
        const auto chord = [] (std::initializer_list<int> notes) { int m = 0; for (int n : notes) m |= 1 << n; return m; };
        const auto start = [&] (ResonanceVerbProcessor& c, Song& song)
        {
            isolate (c, dir);
            c.setPlayHead (&song);
            c.setRateAndBufferSizeDetails (48000.0, 480);
            c.prepareToPlay (48000.0, 480);
        };
        Song song;
        ResonanceVerbProcessor c;
        start (c, song);
        play (c, song, 480, 4800);
        check (openClasses (c) == 0 && c.getLaneStep() == -1, "Off: no strings");
        gestureSet (c, "laneOn", 1.0f);
        song.beats = 0.1;
        play (c, song, 480, 480);
        const bool first = openClasses (c) == chord ({ 0, 4, 7 }) && c.getLaneStep() == 0;
        song.beats = 3.1;   // the second bar in 3/4
        play (c, song, 480, 480);
        const bool second = openClasses (c) == chord ({ 9, 0, 4 }) && c.getLaneStep() == 1;
        song.beats = 12.1;  // four chords later it starts again
        play (c, song, 480, 480);
        check (first && second && openClasses (c) == chord ({ 0, 4, 7 }), "C, then A minor in the second bar, and round again");
        gestureSet (c, "lane2", (float) ChordLane::kKeep);
        gestureSet (c, "lane3", (float) ChordLane::kNone);
        song.beats = 3.1;
        play (c, song, 480, 480);
        const bool kept = openClasses (c) == chord ({ 0, 4, 7 });
        song.beats = 6.1;
        play (c, song, 480, 480);
        check (kept && openClasses (c) == 0, "Keep stays on the chord, None closes the strings");
        song.playing = false;
        song.beats = 9.5;
        play (c, song, 480, 9600);
        check (openClasses (c) == chord ({ 7, 11, 2 }) && c.getLaneStep() == 3, "Stopped: the chord at that place");
        const auto stepText = c.apvts.getParameter ("lane2")->getText (c.apvts.getParameter ("lane2")->convertTo0to1 ((float) ChordLane::choiceFor (6, 1)), 20);
        check (stepText == "F#m", "Chord names", stepText);

        // The change comes in the middle of a block, on its sample: as if the host had split the block there
        const auto render = [&] (std::vector<int> blocks)
        {
            Song at;
            at.beats = 2.9;   // 2400 samples before the second bar
            ResonanceVerbProcessor d;
            start (d, at);
            gestureSet (d, "laneOn", 1.0f);
            std::vector<float> sound;
            for (const int size : blocks)
            {
                const auto part = play (d, at, size, size);
                sound.insert (sound.end(), part.getReadPointer (0), part.getReadPointer (0) + size);
            }
            return sound;
        };
        const auto inside = render ({ 256, 256, 256, 256, 256, 256, 256, 256, 480, 480, 480 });
        check (inside == render ({ 256, 256, 256, 256, 256, 256, 256, 256, 352, 128, 480, 480 }), "The chord changes on its exact sample");
        check (inside != render ({ 256, 256, 256, 256, 256, 256, 256, 256, 300, 180, 480, 480 }), "and splitting it anywhere else sounds different");
    }

    std::puts ("Reverb-only output");
    {
        ResonanceVerbProcessor c;
        isolate (c, dir);
        auto layout = c.getBusesLayout();
        check (layout.outputBuses.size() == 2 && layout.outputBuses[1].isDisabled(), "Off until the host asks for it");
        layout.outputBuses.getReference (1) = juce::AudioChannelSet::stereo();
        layout.inputBuses.getReference (1) = juce::AudioChannelSet::stereo();
        check (c.setBusesLayout (layout), "The host can switch it on, with the sidechain too");
        c.setRateAndBufferSizeDetails (48000.0, 256);
        c.prepareToPlay (48000.0, 256);
        gestureSet (c, "mode", 2.0f);
        gestureSet (c, "mix", 0.25f);
        juce::AudioBuffer<float> block (4, 256);
        juce::MidiBuffer midi;
        juce::Random noise (9);
        float worst = 0.0f, loudest = 0.0f;
        for (int b = 0; b < 200; ++b)
        {
            block.clear();
            float dry[2][256];
            for (int ch = 0; ch < 2; ++ch) for (int i = 0; i < 256; ++i) block.setSample (ch, i, dry[ch][i] = noise.nextFloat() * 0.2f - 0.1f);
            c.processBlock (block, midi);
            if (b < 50) continue;   // the mix glides to its value
            for (int ch = 0; ch < 2; ++ch)
                for (int i = 0; i < 256; ++i)
                {
                    const float wet = block.getSample (2 + ch, i);
                    worst = juce::jmax (worst, std::abs (block.getSample (ch, i) - (0.75f * dry[ch][i] + 0.25f * wet)));
                    loudest = juce::jmax (loudest, std::abs (wet));
                }
        }
        check (worst < 1.0e-4f && loudest > 0.01f, "It is the reverb without the dry sound, whatever Dry/Wet says", juce::String (worst, 6));
    }

    std::puts ("Session state");
    {
        juce::MemoryBlock state;
        p.getStateInformation (state);

        ResonanceVerbProcessor restored;
        isolate (restored, dir);
        restored.setStateInformation (state.getData(), (int) state.getSize());
        bool same = true;
        for (int i = 0; i < p.getParameters().size(); ++i)
            same &= std::abs (p.getParameters()[i]->getValue() - restored.getParameters()[i]->getValue()) < 1e-6f;
        check (same, "All parameter values restored");
        check (restored.getCcForParameter (param (restored, "decay")->getParameterIndex()) == 21, "MIDI mappings restored");
        check (restored.getPresetManager().getCurrent().name == "Renamed Preset", "Current preset restored",
               restored.getPresetManager().getCurrent().name);
        check (! restored.getUndoManager().canUndo(), "Restored session starts with a clean undo history");

        for (auto* q : restored.getParameters())
            if (dynamic_cast<juce::AudioParameterBool*> (q) != nullptr) q->setValueNotifyingHost (q->getValue() > 0.5f ? 0.647f : 0.353f);
        restored.setStateInformation (state.getData(), (int) state.getSize());
        same = true;
        for (int i = 0; i < p.getParameters().size(); ++i)
            same &= std::abs (p.getParameters()[i]->getValue() - restored.getParameters()[i]->getValue()) < 1e-6f;
        check (same, "Switches that a host left halfway are restored too");

        // CLAP hosts set values during processing without notifying parameter listeners;
        // the saved state must still contain them, and re-saving must be byte-identical.
        {
            ResonanceVerbProcessor a;
            isolate (a, dir);
            juce::Random rng (7);
            std::vector<float> set;
            for (auto* prm : a.getParameters()) { const float v = prm->isBoolean() ? (float) rng.nextInt (2) : rng.nextFloat(); prm->setValue (v); set.push_back (prm->getValue()); }
            juce::MemoryBlock sa;
            a.getStateInformation (sa);
            ResonanceVerbProcessor b;
            isolate (b, dir);
            b.setStateInformation (sa.getData(), (int) sa.getSize());
            int wrong = 0;
            for (int i = 0; i < b.getParameters().size(); ++i)
                wrong += std::abs (b.getParameters()[i]->getValue() - set[(size_t) i]) > 1e-3f ? 1 : 0;
            juce::MemoryBlock sb;
            b.getStateInformation (sb);
            check (wrong == 0, "Values set without notification are saved (CLAP)", juce::String (wrong) + " parameters wrong after reload");
            check (sa == sb, "Re-saving a loaded state is byte-identical", juce::String ((int) sa.getSize()) + " vs " + juce::String ((int) sb.getSize()) + " bytes");
        }

        // version-1 sessions (bare parameter tree) still load
        ResonanceVerbProcessor legacy;
        isolate (legacy, dir);
        gestureSet (p, "decay", 5.0f);
        juce::MemoryBlock v1;
        if (auto xml = p.apvts.copyState().createXml()) juce::AudioProcessor::copyXmlToBinary (*xml, v1);
        legacy.setStateInformation (v1.getData(), (int) v1.getSize());
        check (std::abs (real (legacy, "decay") - 5.0f) < 0.01f, "Version-1 session state still loads");
    }

    {
        // Every value's own text, typed back in, gives that value
        const auto plugin = std::make_unique<ResonanceVerbProcessor>();     // too big for the stack
        auto& a = *plugin;
        int wrong = 0;
        for (auto* prm : a.getParameters())
            for (float at : { 0.0f, 0.21f, 0.5f, 0.77f, 1.0f })
            {
                const auto text = prm->getText (at, 64);
                if (prm->getText (prm->getValueForText (text), 64) != text || text.startsWith ("-0.0")) { ++wrong; std::printf ("  %s misreads %s\n", prm->getName (40).toRawUTF8(), text.toRawUTF8()); }
            }
        check (wrong == 0, "Typed values are read correctly");
        auto* cut = a.apvts.getParameter ("inLP");
        check (std::abs (cut->convertFrom0to1 (cut->getValueForText ("1.2 kHz")) - 1200.0f) < 1.0f, "1.2 kHz can be typed");
    }
    {
        // The window's size belongs to the session, and every size works
        const auto first = std::make_unique<ResonanceVerbProcessor>(), second = std::make_unique<ResonanceVerbProcessor>();
        auto &a = *first, &b = *second;
        {
            std::unique_ptr<juce::AudioProcessorEditor> editor (a.createEditor());
            check (editor->getWidth() == 1240 && editor->getHeight() == 850, "The window opens at its normal size");
            editor->setSize (930, 637);
        }
        juce::MemoryBlock state;
        a.getStateInformation (state);
        b.setStateInformation (state.getData(), (int) state.getSize());
        std::unique_ptr<juce::AudioProcessorEditor> editor (b.createEditor());
        check (editor->getWidth() == 930, "The window's size is saved with the session", juce::String (editor->getWidth()));

        // One drag of a graph's point moves its settings and is one undo step
        auto* blur = findIn<rvui::BlurGraph> (*editor);
        check (blur != nullptr, "The blur graph is in the window");
        const auto source = juce::Desktop::getInstance().getMainMouseSource();
        const auto now = juce::Time::getCurrentTime();
        const auto event = [&] (juce::Point<float> at, juce::Point<float> from)
        {
            return juce::MouseEvent (source, at, juce::ModifierKeys::leftButtonModifier, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, blur, blur, now, from, now, 1, true);
        };
        const float amount = real (b, "blur"), tail = real (b, "blurTail");
        const juce::Point<float> start (6.0f + ((float) blur->getWidth() - 12.0f) * std::sqrt (tail / 10.0f), (float) blur->getHeight() - 8.0f - ((float) blur->getHeight() - 16.0f) * amount), end = start + juce::Point<float> (40.0f, -20.0f);
        blur->mouseDown (event (start, start));
        blur->mouseDrag (event (end, start));
        blur->mouseUp (event (end, start));
        check (real (b, "blur") > amount + 0.1f && real (b, "blurTail") > tail + 0.5f, "Dragging the blur graph changes Amount and Tail");
        b.getUndoManager().undo();
        check (std::abs (real (b, "blur") - amount) < 0.001f && std::abs (real (b, "blurTail") - tail) < 0.01f, "One undo takes the drag back");
    }

    check (testABCompare<ResonanceVerbProcessor>() == 0, "A and B are two separate versions of the sound");

    proc.reset();
    dir.deleteRecursively();   // our own temp folder
    std::printf ("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL PLUGIN CHECKS PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
