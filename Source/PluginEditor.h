// PluginEditor.h — Model Seventy image-based editor (artwork by DIORAMAmp).
//
// The panel is the artwork at its native size (1800 x 900), shown at 75 / 100 / 125 %.
//   * Knobs: a 101-frame knob strip drawn on the panel (the panel artwork has no knobs).
//       hover            -> value in the centre of the knob
//       drag             -> change (vertical or horizontal)
//       Ctrl+drag (Win) / Cmd+drag (Mac) -> fine: 0.01 per pixel
//       Alt+click        -> default value
//       double-click     -> type a value
//       right-click      -> MIDI Learn / Forget MIDI
//   * Switches, LEDs and the hand-written options: the "everything on" artwork (or the
//     "third state" artwork for the left position of the 3-way switches) is shown over the
//     "everything off" artwork where a switch is in that position or an option is selected.
//       Channel LEDs     -> click one to select that input (its LED lights)
//       Power            -> up = on (rectangle LED lit), down = bypassed
//       top slide switches: click zones. Ultra Hi 1 / 2 and Ultra Lo 2: left = Off, right = On.
//         Midrange: left 220 Hz, centre 800 Hz, right 3000 Hz.
//         Ultra Lo 1: left Bass Cut, centre Off, right On (Ultra Low).
//     Right-click any of them for MIDI Learn.
//   * Preset, MIDI and Calibration Level boxes: click for the preset / MIDI menu; the
//     calibration box works like a knob (drag, Alt+click, double-click to type).
//   * The hand-drawn lines in the bottom right corner resize: 75 / 100 / 125 %. The size is
//     saved (Editor.xml next to the presets) and used by every new instance.
// Text (boxes, values) uses TeX Gyre Heros Cn Bold.
#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "PresetManager.h"
#include "MidiControl.h"

namespace m70_gui
{
    constexpr int kW = 1800, kH = 900;
    struct Art
    {
        juce::Image off, on, third, strip;
        juce::Typeface::Ptr face, faceRegular;   // TeX Gyre Heros Cn Bold (boxes, values); TeX Gyre Heros Regular (version)
        juce::Font font (float h) const;
        static const Art& get();
    };
}

//==============================================================================
// Preset box: shows the current preset ("*" when modified); click for the menu:
//   Save preset...  /  Save as default  /  Rename...  /  Delete current preset
//   Default  /  user presets (alphabetical)
class PresetBar : public juce::Component, private juce::Timer
{
public:
    explicit PresetBar (PresetManager& pm);
    ~PresetBar() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;

private:
    PresetManager& presets;
    juce::String shown;
    void timerCallback() override { refresh(); }
    void refresh();
    void showMenu();
    void askName (const juce::String& title, const juce::String& initial, std::function<void (juce::String)> onOk);
    void confirm (const juce::String& title, const juce::String& msg, const juce::String& yes, std::function<void()> onYes);
    void error (const juce::String& msg);
    void doSaveAs();
    void doRename();
    void doDelete();
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (PresetBar)
};

// MIDI box: shows the MIDI channel; click for the channel list and "Clear all MIDI mappings".
class MidiBox : public juce::Component, private juce::Timer
{
public:
    explicit MidiBox (MidiControl& m) : midi (m) { startTimerHz (10); setMouseCursor (juce::MouseCursor::PointingHandCursor); }
    ~MidiBox() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void mouseDown (const juce::MouseEvent&) override;
private:
    MidiControl& midi;
    int shown = -2;
    void timerCallback() override { if (midi.channel() != shown) repaint(); }
    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MidiBox)
};

class ModelSeventyEditor;

// A knob (strip != null) or a value box (strip == null) for one continuous parameter.
class ValueControl : public juce::Component
{
public:
    ValueControl (ModelSeventyEditor&, juce::RangedAudioParameter&, const juce::Image* strip, bool alwaysShowValue);
    static constexpr float kKnobRadius = 37.0f;   // clickable radius of a knob (artwork pixels)
    void paint (juce::Graphics&) override;
    void mouseEnter (const juce::MouseEvent&) override { hover = true; repaint(); }
    void mouseExit (const juce::MouseEvent&) override { hover = false; repaint(); }
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;
    void mouseDoubleClick (const juce::MouseEvent&) override;
    void mouseWheelMove (const juce::MouseEvent&, const juce::MouseWheelDetails&) override;
    bool hitTest (int x, int y) override;
    void refresh();                         // repaint if the value / MIDI state changed
    void setHover (bool h) { hover = h; repaint(); }   // (snapshot tool)
    juce::String valueText() const;
    void clickWhileEditing (const juce::MouseEvent&);
    ~ValueControl() override { if (watched != nullptr) watched->removeMouseListener (&outsideClick); }
    juce::RangedAudioParameter& param;
    int midiIndex = -1;

private:
    ModelSeventyEditor& editor;
    const juce::Image* strip;
    bool alwaysShow, hover = false, dragging = false;
    float accNorm = 0.0f, shownValue = -1.0f;
    int lastX = 0, lastY = 0, shownMidi = -9;
    bool shownLearning = false;
    std::unique_ptr<juce::TextEditor> entry;
    // while a value is being typed: a click anywhere outside the box cancels it (like Esc)
    struct OutsideClick : juce::MouseListener
    {
        ValueControl& owner;
        explicit OutsideClick (ValueControl& o) : owner (o) {}
        void mouseDown (const juce::MouseEvent& e) override { owner.clickWhileEditing (e); }
    } outsideClick { *this };
    juce::Component::SafePointer<juce::Component> watched;
    void setNorm (float v);
    void openEntry();
    void closeEntry (bool apply);
};

// The panel: artwork + overlays + all controls, in artwork coordinates (1800 x 900).
class M70Panel : public juce::Component, private juce::Timer
{
public:
    M70Panel (ModelSeventyEditor&, juce::AudioProcessorValueTreeState&, PresetManager&, MidiControl&);
    ~M70Panel() override { stopTimer(); }
    void paint (juce::Graphics&) override;
    void mouseMove (const juce::MouseEvent&) override;
    void mouseDown (const juce::MouseEvent&) override;
    void mouseDrag (const juce::MouseEvent&) override;
    void mouseUp (const juce::MouseEvent&) override;

    struct Spot                      // a switch position, an LED or a hand-written option
    {
        juce::RangedAudioParameter* param;
        int index;                   // choice index shown (bool: 1 = true)
        bool invert;                 // power: up = NOT bypassed
        juce::Rectangle<int> art, hit;   // art: drawn from img when selected (empty: nothing drawn)
        int midiIndex;
        bool toggle;                 // a 2-way switch (click flips it) rather than a zone / option (click selects it)
        const juce::Image* img;      // artwork with that position / mark
    };

    static constexpr int kVersionX = 22, kVersionBaseline = 895;   // "v1.00", bottom left
    static constexpr float kVersionH = 13.2f;
private:
    ModelSeventyEditor& editor;
    juce::AudioProcessorValueTreeState& state;
    MidiControl& midi;
    PresetBar presetBox;
    MidiBox midiBox;
    std::vector<std::unique_ptr<ValueControl>> controls;
    std::vector<Spot> spots;
    juce::Rectangle<int> powerLed, triangle { 1740, 840, 60, 60 };
    juce::String lastState;
    bool resizing = false;

    void addKnob (const char* id, int x, int y);
    void addSwitch (const char* id, int upIndex, bool invert, juce::Rectangle<int> art, int pad = 12);
    void addOption (const char* id, int index, juce::Rectangle<int> art, juce::Rectangle<int> hit, const juce::Image* img);
    void addSlide (const char* id, juce::Rectangle<int> art, int positions);   // top slide switch with click zones
    static int indexOf (const juce::RangedAudioParameter&);
    bool isUp (const Spot&) const;
    const Spot* spotAt (juce::Point<int>) const;
    void timerCallback() override;
};

//==============================================================================
// Sizes are in screen pixels: 100 % = 1800 x 900 pixels whatever the Windows display scaling
// (125 %, 150 %, ...), so the editor cancels the system / host scale (Windows, Linux). On macOS
// the sizes are in points, as for every Mac app (a Retina screen draws them with 2x pixels).
class ModelSeventyEditor : public juce::AudioProcessorEditor, private juce::Timer
{
public:
    ModelSeventyEditor (juce::AudioProcessor&, juce::AudioProcessorValueTreeState&, PresetManager&, MidiControl&);
    ~ModelSeventyEditor() override { stopTimer(); }
    void paint (juce::Graphics& g) override { g.fillAll (juce::Colours::black); }
    void resized() override;
    void setScaleFactor (float) override;
    void parentHierarchyChanged() override { applyLayout(); }

    void showMidiMenu (int midiIndex, const juce::String& name);
    void setScaleIndex (int i, bool save);
    int scaleIndex() const { return scaleIdx; }
    static constexpr float kScales[3] = { 0.75f, 1.0f, 1.25f };
    static int nearestScale (float physicalWidth);
    float systemScale() const;           // screen pixels per editor unit (display scaling x host scale)
    MidiControl& midi;

private:
    struct Snap : juce::ComponentBoundsConstrainer
    {
        ModelSeventyEditor* ed = nullptr;
        void checkBounds (juce::Rectangle<int>& b, const juce::Rectangle<int>&, const juce::Rectangle<int>&, bool, bool, bool, bool) override
        {
            const float sys = ed != nullptr ? ed->systemScale() : 1.0f;
            const float s = kScales[nearestScale ((float) b.getWidth() * sys)];
            b.setSize (juce::roundToInt (m70_gui::kW * s / sys), juce::roundToInt (m70_gui::kH * s / sys));
        }
    } snap;
    M70Panel panel;
    int scaleIdx = 1;
    float appliedSys = 0.0f;
    bool hostScaling = false;           // the host is applying a new display scale (its setBounds follows)
    void applyLayout();
    void timerCallback() override { if (std::abs (systemScale() - appliedSys) > 0.01f) applyLayout(); }
    static juce::File sizeFile() { return PresetManager::rootFolder().getChildFile ("Editor.xml"); }

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (ModelSeventyEditor)
};
