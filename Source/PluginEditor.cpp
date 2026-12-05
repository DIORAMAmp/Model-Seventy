#include "PluginEditor.h"
#include "M70Art.h"            // generated: artwork, knob strip, font (juce_add_binary_data)

using namespace m70_gui;

//==============================================================================
const Art& Art::get()
{
    static const Art a = []
    {
        Art r;
        auto img = [] (const void* d, int n) { return juce::ImageCache::getFromMemory (d, n); };
        // every LED off / switch down / nothing selected (no knobs), every LED on / switch up /
        // everything selected, and the third (left) position of the Midrange and Ultra Lo 1 switches
        r.off   = img (M70Art::Model_Seventy_everything_off_png, M70Art::Model_Seventy_everything_off_pngSize);
        r.on    = img (M70Art::Model_Seventy_everything_on_png, M70Art::Model_Seventy_everything_on_pngSize);
        r.third = img (M70Art::Model_Seventy_third_state_png, M70Art::Model_Seventy_third_state_pngSize);
        r.strip = img (M70Art::knob_strip_png, M70Art::knob_strip_pngSize);   // modelseventyKNOBSTACK: 101 frames, 126 x 126
        r.face = juce::Typeface::createSystemTypefaceFor (M70Art::TeXGyreHerosCn_Bold_otf, M70Art::TeXGyreHerosCn_Bold_otfSize);
        r.faceRegular = juce::Typeface::createSystemTypefaceFor (M70Art::TeXGyreHeros_Regular_otf, M70Art::TeXGyreHeros_Regular_otfSize);
        return r;
    }();
    return a;
}

juce::Font Art::font (float h) const
{
    if (face != nullptr) return juce::Font (juce::FontOptions (face).withHeight (h));
    return juce::Font (juce::FontOptions (h, juce::Font::bold));
}

namespace
{
    const juce::Colour kText (0xffeeeeee), kLearn (0xffff9a1f);
    void drawPart (juce::Graphics& g, const juce::Image& src, juce::Rectangle<int> r)
    {
        r = r.getIntersection (src.getBounds());
        g.drawImage (src, r.getX(), r.getY(), r.getWidth(), r.getHeight(), r.getX(), r.getY(), r.getWidth(), r.getHeight());
    }
    // text in a box of the artwork (preset / MIDI / calibration)
    void boxText (juce::Graphics& g, juce::Rectangle<int> r, const juce::String& t, bool arrow, bool centred = false)
    {
        g.setFont (Art::get().font (17.0f));
        g.setColour (kText);
        auto inner = r.reduced (10, 0);
        if (arrow)
        {
            auto a = inner.removeFromRight (14).toFloat().withSizeKeepingCentre (10.0f, 6.0f);
            juce::Path p; p.addTriangle (a.getX(), a.getY(), a.getRight(), a.getY(), a.getCentreX(), a.getBottom());
            g.fillPath (p);
            inner.removeFromRight (6);
        }
        g.drawFittedText (t, inner, centred ? juce::Justification::centred : juce::Justification::centredLeft, 1, 0.8f);   // left, like "Default" / "Omni"
    }
}

//==============================================================================
PresetBar::PresetBar (PresetManager& pm) : presets (pm)
{
    setMouseCursor (juce::MouseCursor::PointingHandCursor);
    refresh();
    startTimerHz (10);
}

void PresetBar::paint (juce::Graphics& g) { boxText (g, getLocalBounds(), shown, true); }
void PresetBar::mouseDown (const juce::MouseEvent&) { showMenu(); }

void PresetBar::refresh()
{
    auto text = presets.currentName() + (presets.isModified() ? " *" : "");
    if (text != shown) { shown = text; repaint(); }
}

void PresetBar::showMenu()
{
    const auto cur = presets.currentName();
    const bool isUser = cur != PresetManager::kDefaultName && PresetManager::exists (cur);
    const auto list = PresetManager::listPresets();
    juce::PopupMenu m;
    m.addItem (1, "Save preset...");
    m.addItem (2, "Save as default");
    m.addItem (3, "Rename...", isUser);
    m.addItem (4, "Delete current preset", isUser);
    m.addSeparator();
    m.addItem (10, PresetManager::kDefaultName, true, cur == PresetManager::kDefaultName);
    for (int i = 0; i < list.size(); ++i) m.addItem (100 + i, list[i], true, list[i] == cur);
    juce::Component::SafePointer<PresetBar> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe, list] (int r)
    {
        if (safe == nullptr || r == 0) return;
        auto& self = *safe;
        if (r == 1) self.doSaveAs();
        else if (r == 2) { if (! self.presets.saveAsDefault()) self.error ("Couldn't write the Default preset."); }
        else if (r == 3) self.doRename();
        else if (r == 4) self.doDelete();
        else if (r == 10) self.presets.loadDefault();
        else if (r >= 100 && r - 100 < list.size())
        { if (! self.presets.loadPreset (list[r - 100])) self.error ("Couldn't read preset \"" + list[r - 100] + "\"."); }
        self.refresh();
    });
}

void PresetBar::askName (const juce::String& t, const juce::String& initial, std::function<void (juce::String)> onOk)
{
    auto* w = new juce::AlertWindow (t, "Preset name:", juce::MessageBoxIconType::NoIcon, this);
    w->addTextEditor ("name", initial);
    w->addButton ("OK", 1, juce::KeyPress (juce::KeyPress::returnKey));
    w->addButton ("Cancel", 0, juce::KeyPress (juce::KeyPress::escapeKey));
    juce::Component::SafePointer<PresetBar> safe (this);
    w->enterModalState (true, juce::ModalCallbackFunction::create ([safe, w, onOk] (int r)
    {
        if (safe != nullptr && r == 1) onOk (w->getTextEditorContents ("name"));
    }), true);
}

void PresetBar::confirm (const juce::String& t, const juce::String& msg, const juce::String& yes, std::function<void()> onYes)
{
    juce::Component::SafePointer<PresetBar> safe (this);
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::QuestionIcon)
                                      .withTitle (t).withMessage (msg).withButton (yes).withButton ("Cancel")
                                      .withAssociatedComponent (this),
                                  [safe, onYes] (int r) { if (safe != nullptr && r == 1) onYes(); });
}

void PresetBar::error (const juce::String& msg)
{
    juce::AlertWindow::showAsync (juce::MessageBoxOptions().withIconType (juce::MessageBoxIconType::WarningIcon)
                                      .withTitle ("Presets").withMessage (msg).withButton ("OK").withAssociatedComponent (this),
                                  nullptr);
}

void PresetBar::doSaveAs()
{
    const auto cur = presets.currentName();
    askName ("Save preset", cur == PresetManager::kDefaultName ? juce::String() : cur, [this] (juce::String raw)
    {
        const auto name = PresetManager::cleanName (raw);
        if (name.isEmpty()) { error ("Please enter a name (\"Default\" is reserved)."); return; }
        auto save = [this, name] { if (! presets.savePreset (name)) error ("Couldn't save preset \"" + name + "\"."); refresh(); };
        if (PresetManager::exists (name)) confirm ("Save preset", "A preset named \"" + name + "\" already exists. Replace it?", "Replace", save);
        else save();
    });
}

void PresetBar::doRename()
{
    const auto cur = presets.currentName();
    askName ("Rename preset", cur, [this, cur] (juce::String raw)
    {
        const auto name = PresetManager::cleanName (raw);
        if (name.isEmpty()) { error ("Please enter a name (\"Default\" is reserved)."); return; }
        if (name == cur) return;
        if (PresetManager::exists (name) && ! name.equalsIgnoreCase (cur)) { error ("A preset named \"" + name + "\" already exists."); return; }
        if (! presets.renamePreset (cur, name)) error ("Couldn't rename the preset.");
        refresh();
    });
}

void PresetBar::doDelete()
{
    const auto cur = presets.currentName();
    confirm ("Delete preset", "Delete the preset \"" + cur + "\"? This can't be undone.", "Delete", [this, cur]
    {
        if (! presets.deletePreset (cur)) error ("Couldn't delete the preset.");
        refresh();
    });
}

//==============================================================================
void MidiBox::paint (juce::Graphics& g)
{
    shown = midi.channel();
    boxText (g, getLocalBounds(), shown == 0 ? juce::String ("Omni") : "Ch " + juce::String (shown), true);
}

void MidiBox::mouseDown (const juce::MouseEvent&)
{
    juce::PopupMenu m;
    m.addSectionHeader ("MIDI channel");
    m.addItem (1, "Omni", true, midi.channel() == 0);
    for (int c = 1; c <= 16; ++c) m.addItem (1 + c, "Channel " + juce::String (c), true, midi.channel() == c);
    m.addSeparator();
    m.addItem (100, "Clear all MIDI mappings", midi.numMapped() > 0);
    m.addSeparator();
    m.addItem (101, "Right-click a control for MIDI Learn", false);
    juce::Component::SafePointer<MidiBox> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options().withTargetComponent (this), [safe] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r >= 1 && r <= 17) safe->midi.setChannel (r - 1);
        else if (r == 100) safe->midi.forgetAll();
        safe->repaint();
    });
}

//==============================================================================
ValueControl::ValueControl (ModelSeventyEditor& ed, juce::RangedAudioParameter& p, const juce::Image* s, bool always)
    : param (p), editor (ed), strip (s), alwaysShow (always)
{
    midiIndex = ed.midi.indexOf (p.getParameterID());
}

bool ValueControl::hitTest (int x, int y)
{
    if (strip == nullptr) return true;
    const float c = getWidth() * 0.5f;                      // round knob (the strip cell is larger: shadow)
    return juce::Point<float> ((float) x, (float) y).getDistanceFrom ({ c, c }) <= kKnobRadius;
}

juce::String ValueControl::valueText() const
{
    auto t = param.getCurrentValueAsText();
    if (alwaysShow || t == "-inf") return t;
    const auto unit = param.getLabel();
    return unit.isNotEmpty() ? t + " " + unit : t;
}

void ValueControl::paint (juce::Graphics& g)
{
    const float v = param.getValue();
    shownValue = v;
    shownMidi = midiIndex >= 0 ? editor.midi.codeFor (midiIndex) : -1;
    shownLearning = midiIndex >= 0 && editor.midi.isLearning (midiIndex);
    auto b = getLocalBounds().toFloat();

    if (strip != nullptr)
    {
        const int sz = strip->getWidth(), frames = strip->getHeight() / sz;
        const int f = juce::jlimit (0, frames - 1, juce::roundToInt (v * (float) (frames - 1)));
        g.drawImage (*strip, 0, 0, sz, sz, 0, f * sz, sz, sz);
        if (shownLearning)
        {
            g.setColour (kLearn);
            g.drawEllipse (juce::Rectangle<float> (2.0f * kKnobRadius, 2.0f * kKnobRadius).withCentre (b.getCentre()), 3.0f);
        }
        if ((hover || dragging) && entry == nullptr)
        {
            const float h = 17.0f;
            const auto font = Art::get().font (h);
            auto txt = valueText();
            juce::String sub = shownLearning ? juce::String ("learning...") : MidiControl::describe (shownMidi);
            const float w = juce::jmax (juce::GlyphArrangement::getStringWidth (font, txt), 20.0f) + 12.0f;
            auto pill = juce::Rectangle<float> (w, h + 8.0f).withCentre (b.getCentre());
            g.setColour (juce::Colours::black.withAlpha (0.78f));
            g.fillRoundedRectangle (pill, 5.0f);
            g.setColour (kText);
            g.setFont (font);
            g.drawText (txt, pill, juce::Justification::centred, false);
            if (sub.isNotEmpty())
            {
                auto sr = juce::Rectangle<float> (b.getWidth(), 12.0f).withCentre ({ b.getCentreX(), pill.getBottom() + 9.0f });
                g.setFont (Art::get().font (10.0f));
                g.setColour (shownLearning ? kLearn : kText);
                g.drawText (sub, sr, juce::Justification::centred, false);
            }
        }
    }
    else if (entry == nullptr)
    {
        if (shownLearning) { g.setColour (kLearn); g.drawRect (b, 2.0f); }
        boxText (g, getLocalBounds(), valueText(), false);
    }
}

void ValueControl::refresh()
{
    const int code = midiIndex >= 0 ? editor.midi.codeFor (midiIndex) : -1;
    const bool learn = midiIndex >= 0 && editor.midi.isLearning (midiIndex);
    if (param.getValue() != shownValue || code != shownMidi || learn != shownLearning) repaint();
}

void ValueControl::setNorm (float v)
{
    v = juce::jlimit (0.0f, 1.0f, v);
    if (v != param.getValue()) param.setValueNotifyingHost (v);
    repaint();
}

void ValueControl::mouseDown (const juce::MouseEvent& e)
{
    if (entry != nullptr) closeEntry (false);
    if (e.mods.isPopupMenu())
    {
        if (midiIndex >= 0) editor.showMidiMenu (midiIndex, param.getName (64));
        return;
    }
    if (e.mods.isAltDown())                                 // Alt+click: default value
    {
        param.beginChangeGesture(); setNorm (param.getDefaultValue()); param.endChangeGesture();
        return;
    }
    dragging = true;
    accNorm = param.getValue();
    lastX = e.getScreenX(); lastY = e.getScreenY();
    param.beginChangeGesture();
    repaint();
}

void ValueControl::mouseDrag (const juce::MouseEvent& e)
{
    if (! dragging) return;
    // screen pixels (independent of the 75/100/125 % size); up / right = more
    const int d = (lastY - e.getScreenY()) + (e.getScreenX() - lastX);
    lastX = e.getScreenX(); lastY = e.getScreenY();
    if (d == 0) return;
    const auto& range = param.getNormalisableRange();
    if (e.mods.isCommandDown())                             // Ctrl (Windows/Linux) / Cmd (Mac): 0.01 per pixel
    {
        const float real = juce::jlimit (range.start, range.end, range.convertFrom0to1 (accNorm) + 0.01f * (float) d);
        accNorm = range.convertTo0to1 (real);
    }
    else
        accNorm = juce::jlimit (0.0f, 1.0f, accNorm + (float) d / 250.0f);
    setNorm (accNorm);
}

void ValueControl::mouseUp (const juce::MouseEvent&)
{
    if (dragging) { dragging = false; param.endChangeGesture(); repaint(); }
}

void ValueControl::mouseWheelMove (const juce::MouseEvent& e, const juce::MouseWheelDetails& w)
{
    const float d = (w.deltaY != 0.0f ? w.deltaY : -w.deltaX) * (w.isReversed ? -1.0f : 1.0f);
    if (d == 0.0f) return;
    const auto& range = param.getNormalisableRange();
    float nv;
    if (e.mods.isCommandDown())
        nv = range.convertTo0to1 (juce::jlimit (range.start, range.end, range.convertFrom0to1 (param.getValue()) + (d > 0 ? 0.01f : -0.01f)));
    else
        nv = param.getValue() + d * 0.08f;
    param.beginChangeGesture(); setNorm (nv); param.endChangeGesture();
}

void ValueControl::mouseDoubleClick (const juce::MouseEvent& e)
{
    if (e.mods.isPopupMenu() || e.mods.isAltDown()) return;
    openEntry();
}

void ValueControl::openEntry()
{
    auto* parent = getParentComponent();
    if (parent == nullptr) return;
    entry = std::make_unique<juce::TextEditor>();
    entry->setFont (Art::get().font (17.0f));
    entry->setJustification (juce::Justification::centred);
    entry->setColour (juce::TextEditor::backgroundColourId, juce::Colours::black.withAlpha (0.9f));
    entry->setColour (juce::TextEditor::textColourId, kText);
    entry->setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff777777));
    entry->setColour (juce::TextEditor::focusedOutlineColourId, juce::Colour (0xffbbbbbb));
    entry->setText (param.getCurrentValueAsText(), false);
    entry->selectAll();
    const int w = strip != nullptr ? 86 : juce::jmax (getWidth(), 86), h = 28;
    entry->setBounds (juce::Rectangle<int> (w, h).withCentre (getBounds().getCentre()));
    entry->onReturnKey = [this] { closeEntry (true); };
    entry->onEscapeKey = [this] { closeEntry (false); };
    entry->onFocusLost = [this] { closeEntry (false); };     // clicked outside the plugin window: cancel
    watched = getTopLevelComponent();                        // clicks anywhere in the editor
    if (watched != nullptr) watched->addMouseListener (&outsideClick, true);
    parent->addAndMakeVisible (*entry);
    entry->grabKeyboardFocus();
    repaint();
}

void ValueControl::clickWhileEditing (const juce::MouseEvent& e)
{
    if (entry == nullptr) return;
    auto* c = e.eventComponent;
    if (c == entry.get() || entry->isParentOf (c)) return;   // a click inside the box: keep typing
    closeEntry (false);
}

void ValueControl::closeEntry (bool apply)
{
    if (entry == nullptr) return;
    auto e = std::move (entry);                             // entry == nullptr from here (re-entrancy safe)
    if (watched != nullptr) { watched->removeMouseListener (&outsideClick); watched = nullptr; }
    if (apply)
    {
        const auto t = e->getText().trim();
        if (t.isNotEmpty())
        {
            param.beginChangeGesture();
            setNorm (param.getValueForText (t));
            param.endChangeGesture();
        }
    }
    e->onFocusLost = nullptr;
    juce::MessageManager::callAsync ([p = e.release()] { delete p; });   // not inside its own callback
    repaint();
}


//==============================================================================
M70Panel::M70Panel (ModelSeventyEditor& ed, juce::AudioProcessorValueTreeState& s, PresetManager& pm, MidiControl& mc)
    : editor (ed), state (s), midi (mc), presetBox (pm), midiBox (mc)
{
    setSize (kW, kH);
    setOpaque (true);
    const auto& A = Art::get();

    // ---- knobs: top-left of each 126 x 126 strip frame, as placed on the mockup
    addKnob ("vol1", 452, 155);    addKnob ("treble1", 580, 155);  addKnob ("mid1", 709, 155);  addKnob ("bass1", 837, 155);
    addKnob ("vol2", 965, 155);    addKnob ("treble2", 1094, 155); addKnob ("bass2", 1222, 155);
    addKnob ("sag", 730, 748);     addKnob ("inLevel", 837, 748);  addKnob ("outLevel", 945, 748);
    addKnob ("gateThresh", 1551, 748);  addKnob ("gateHold", 1658, 748);

    // ---- calibration level box
    if (auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter ("calDbu")))
    {
        auto c = std::make_unique<ValueControl> (editor, *p, nullptr, true);
        c->setBounds (88, 824, 118, 34);
        c->setMouseCursor (juce::MouseCursor::UpDownResizeCursor);
        addAndMakeVisible (*c);
        controls.push_back (std::move (c));
    }
    presetBox.setBounds (141, 454, 388, 34);  addAndMakeVisible (presetBox);
    midiBox.setBounds (544, 454, 119, 34);    addAndMakeVisible (midiBox);

    // ---- channel LEDs: click one to select that input jack
    addOption ("input", 0, { 124, 149, 36, 34 }, { 112, 137, 60, 58 }, &A.on);    // Bright, channel one
    addOption ("input", 1, { 124, 238, 36, 34 }, { 112, 226, 60, 58 }, &A.on);    // Normal, channel one
    addOption ("input", 2, { 269, 149, 36, 34 }, { 257, 137, 60, 58 }, &A.on);    // Bright, channel two
    addOption ("input", 3, { 269, 238, 36, 34 }, { 257, 226, 60, 58 }, &A.on);    // Normal, channel two

    // ---- top slide switches (click zones)
    addSlide ("ultraHi1", { 601, 24, 85, 29 }, 2);     // Off | On
    addSlide ("midFreq",  { 730, 24, 84, 29 }, 3);     // 220 Hz | 800 Hz | 3000 Hz
    addSlide ("bassSel",  { 858, 24, 84, 29 }, 3);     // Bass Cut | Off | Ultra Lo
    addSlide ("ultraHi2", { 1115, 24, 85, 29 }, 2);    // Off | On
    addSlide ("ultraLo2", { 1244, 24, 85, 29 }, 2);    // Off | On

    // ---- power: up = on (not bypassed), the rectangle LED is lit with it
    addSwitch ("bypass", 0, true, { 1657, 168, 48, 84 });
    powerLed = { 1561, 167, 48, 84 };

    // ---- toggles
    addSwitch ("calOn",  1, false, { 46, 785, 19, 54 });
    addSwitch ("gateOn", 1, false, { 1409, 785, 19, 54 });

    // ---- hand-written options: the selected one shows its mark
    addOption ("revision", 0, { 996, 537, 75, 42 },  { 600, 540, 480, 88 }, &A.on);     // early '70s (12DW7)
    addOption ("revision", 1, { 1032, 632, 71, 39 }, { 670, 630, 440, 92 }, &A.on);     // late '70s (12AX7)
    addOption ("oversampling", 0, { 1574, 444, 64, 58 }, { 1574, 444, 64, 58 }, &A.on);  // 1x
    addOption ("oversampling", 1, { 1638, 444, 56, 58 }, { 1638, 444, 56, 58 }, &A.on);  // 2x
    addOption ("oversampling", 2, { 1694, 444, 50, 58 }, { 1694, 444, 50, 58 }, &A.on);  // 4x

    startTimerHz (30);
}

void M70Panel::addKnob (const char* id, int x, int y)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id));
    if (p == nullptr) return;
    const auto& img = Art::get().strip;
    const int sz = img.getWidth();
    auto c = std::make_unique<ValueControl> (editor, *p, &img, false);
    c->setBounds (x, y, sz, sz);
    addAndMakeVisible (*c);
    controls.push_back (std::move (c));
}

void M70Panel::addSwitch (const char* id, int upIndex, bool invert, juce::Rectangle<int> art, int pad)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id));
    if (p == nullptr) return;
    spots.push_back ({ p, upIndex, invert, art, art.expanded (pad), midi.indexOf (id), true, &Art::get().on });
}

void M70Panel::addOption (const char* id, int index, juce::Rectangle<int> art, juce::Rectangle<int> hit, const juce::Image* img)
{
    auto* p = dynamic_cast<juce::RangedAudioParameter*> (state.getParameter (id));
    if (p == nullptr) return;
    spots.push_back ({ p, index, false, art, hit, midi.indexOf (id), false, img });
}

// A slide switch: the switch is split into 2 or 3 click zones, left to right = choice 0, 1 (, 2).
// The "everything off" artwork shows Off (2 positions) / the centre (3 positions); the right
// position comes from the "everything on" artwork, the left one of 3 from the "third state" artwork.
void M70Panel::addSlide (const char* id, juce::Rectangle<int> art, int positions)
{
    const auto& A = Art::get();
    auto zones = art.expanded (6, 10);
    const int zw = zones.getWidth() / positions;
    for (int i = 0; i < positions; ++i)
    {
        auto hit = i == positions - 1 ? zones : zones.removeFromLeft (zw);
        const juce::Image* img = i == positions - 1 ? &A.on : (positions == 3 && i == 0 ? &A.third : nullptr);
        addOption (id, i, img != nullptr ? art : juce::Rectangle<int>(), hit, img);
    }
}

int M70Panel::indexOf (const juce::RangedAudioParameter& p)
{
    const int n = juce::jmax (2, p.getNumSteps());
    return juce::roundToInt (p.getValue() * (float) (n - 1));
}

bool M70Panel::isUp (const Spot& s) const
{
    if (s.invert) return indexOf (*s.param) == 0;            // bypass off = switch up
    return indexOf (*s.param) == s.index;
}

const M70Panel::Spot* M70Panel::spotAt (juce::Point<int> pt) const
{
    for (auto& s : spots) if (s.hit.contains (pt)) return &s;
    return nullptr;
}

void M70Panel::paint (juce::Graphics& g)
{
    g.setImageResamplingQuality (juce::Graphics::highResamplingQuality);
    const auto& art = Art::get();
    g.drawImageAt (art.off, 0, 0);
    for (auto& s : spots)
        if (isUp (s) && s.img != nullptr && ! s.art.isEmpty())
        {
            drawPart (g, *s.img, s.art);
            if (s.invert) drawPart (g, art.on, powerLed);    // power LED follows the power switch
        }
    // MIDI Learn: one outline around everything that belongs to the control being learnt
    juce::Rectangle<int> learn;
    for (auto& s : spots)
        if (s.midiIndex >= 0 && midi.isLearning (s.midiIndex)) learn = learn.isEmpty() ? s.hit : learn.getUnion (s.hit);
    if (! learn.isEmpty())
    {
        g.setColour (kLearn);
        g.drawRoundedRectangle (learn.toFloat().reduced (1.0f), 6.0f, 2.0f);
    }
    // version number, bottom left (M70_ITERATION in CMakeLists.txt)
    if (art.faceRegular != nullptr)
    {
        g.setFont (juce::Font (juce::FontOptions (art.faceRegular).withHeight (kVersionH)));
        g.setColour (juce::Colour (229, 230, 231));
        g.drawSingleLineText ("v" M70_VERSION_STRING, kVersionX, kVersionBaseline);
    }
}

void M70Panel::timerCallback()
{
    juce::String st;
    for (auto& s : spots) st << (isUp (s) ? '1' : '0') << (s.midiIndex >= 0 && midi.isLearning (s.midiIndex) ? 'L' : '-');
    if (st != lastState) { lastState = st; repaint(); }
    for (auto& c : controls) c->refresh();
}

void M70Panel::mouseMove (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    if (triangle.contains (pt)) setMouseCursor (juce::MouseCursor::BottomRightCornerResizeCursor);
    else if (spotAt (pt) != nullptr) setMouseCursor (juce::MouseCursor::PointingHandCursor);
    else setMouseCursor (juce::MouseCursor::NormalCursor);
}

void M70Panel::mouseDown (const juce::MouseEvent& e)
{
    const auto pt = e.getPosition();
    if (triangle.contains (pt) && ! e.mods.isPopupMenu()) { resizing = true; return; }
    const auto* s = spotAt (pt);
    if (s == nullptr) return;
    if (e.mods.isPopupMenu())
    {
        if (s->midiIndex >= 0) editor.showMidiMenu (s->midiIndex, s->param->getName (64));
        return;
    }
    auto& p = *s->param;
    const int target = s->toggle ? 1 - indexOf (p)          // a switch: flip it
                                 : s->index;                // a zone / LED / option: select it
    if (target == indexOf (p)) return;
    p.beginChangeGesture();
    p.setValueNotifyingHost (p.convertTo0to1 ((float) target));
    p.endChangeGesture();
    repaint();
}

void M70Panel::mouseDrag (const juce::MouseEvent& e)
{
    if (! resizing) return;
    // the editor's width follows the mouse; it snaps to 75 / 100 / 125 %. e.x is in artwork
    // units (1800 = the current width), so the wanted width in screen pixels is x * current scale.
    const float w = e.position.x * ModelSeventyEditor::kScales[editor.scaleIndex()];
    const int i = ModelSeventyEditor::nearestScale (w);
    if (i != editor.scaleIndex()) editor.setScaleIndex (i, true);
}

void M70Panel::mouseUp (const juce::MouseEvent&) { resizing = false; }

//==============================================================================
constexpr float ModelSeventyEditor::kScales[3];

int ModelSeventyEditor::nearestScale (float width)
{
    int best = 1; float bd = 1e9f;
    for (int i = 0; i < 3; ++i)
    {
        const float d = std::abs (width - (float) kW * kScales[i]);
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

ModelSeventyEditor::ModelSeventyEditor (juce::AudioProcessor& p, juce::AudioProcessorValueTreeState& s, PresetManager& pm, MidiControl& mc)
    : AudioProcessorEditor (p), midi (mc), panel (*this, s, pm, mc)
{
    addAndMakeVisible (panel);
    if (auto xml = juce::XmlDocument::parse (sizeFile()))
        scaleIdx = juce::jlimit (0, 2, xml->getIntAttribute ("size", 1));
    snap.ed = this;
    setConstrainer (&snap);
    setResizable (true, false);                 // host resizing snaps too; no JUCE corner (the artwork has one)
    applyLayout();
    startTimer (300);                           // follows a move to a screen with other display scaling
}

float ModelSeventyEditor::systemScale() const
{
   #if JUCE_MAC
    return 1.0f;
   #else
    // total scale from this editor's units to screen pixels: the host's content scale (applied to
    // the editor as a transform) and the window's display scaling (Windows per-monitor DPI)
    const float s = juce::Component::getApproximateScaleFactorForComponent (this);
    return s > 0.2f && s < 8.0f ? s : 1.0f;
   #endif
}

void ModelSeventyEditor::setScaleFactor (float f)
{
    // The VST3 wrapper calls this when the display scale changes (Windows 150 %, a move to another
    // monitor), then sets the editor back to its previous size in editor units. That size isn't a
    // user resize: keep the chosen 75 / 100 / 125 % and re-fit afterwards.
    hostScaling = true;
    AudioProcessorEditor::setScaleFactor (f);
    applyLayout();
    juce::Component::SafePointer<ModelSeventyEditor> safe (this);
    juce::MessageManager::callAsync ([safe] { if (safe != nullptr) { safe->hostScaling = false; safe->applyLayout(); } });
}

void ModelSeventyEditor::applyLayout()
{
    setScaleIndex (scaleIdx, false);
}

void ModelSeventyEditor::setScaleIndex (int i, bool save)
{
    i = juce::jlimit (0, 2, i);
    const float sc = kScales[i];
    if (save && i != scaleIdx)
    {
        juce::XmlElement xml ("ModelSeventyEditor");
        xml.setAttribute ("size", i);
        sizeFile().getParentDirectory().createDirectory();
        xml.writeTo (sizeFile());
    }
    scaleIdx = i;
    appliedSys = systemScale();
    const float u = sc / appliedSys;            // editor units per artwork pixel
    panel.setTransform (juce::AffineTransform::scale (u));
    panel.setTopLeftPosition (0, 0);
    setSize ((int) std::ceil (kW * u - 0.01f), (int) std::ceil (kH * u - 0.01f));
}

void ModelSeventyEditor::resized()
{
    // a size set by the host (or anyone) snaps to the nearest of 75 / 100 / 125 % (screen pixels)
    const float sys = systemScale();
    if (hostScaling)
    {
        panel.setTransform (juce::AffineTransform::scale (kScales[scaleIdx] / sys));
        panel.setTopLeftPosition (0, 0);
        return;
    }
    const int i = nearestScale ((float) getWidth() * sys);
    const float u = kScales[i] / sys;
    if (i != scaleIdx || std::abs (getWidth() - (int) std::ceil (kW * u - 0.01f)) > 1 || std::abs (getHeight() - (int) std::ceil (kH * u - 0.01f)) > 1)
    {
        juce::Component::SafePointer<ModelSeventyEditor> safe (this);
        if (i != scaleIdx) setScaleIndex (i, true);
        else juce::MessageManager::callAsync ([safe, i] { if (safe != nullptr) safe->setScaleIndex (i, false); });
        return;
    }
    panel.setTransform (juce::AffineTransform::scale (u));
    panel.setTopLeftPosition (0, 0);
}

void ModelSeventyEditor::showMidiMenu (int i, const juce::String& name)
{
    const int code = midi.codeFor (i);
    juce::PopupMenu m;
    m.addSectionHeader (name);
    if (midi.isLearning (i)) m.addItem (2, "Cancel MIDI Learn");
    else m.addItem (1, "MIDI Learn");
    m.addItem (3, code >= 0 ? "Forget MIDI (" + MidiControl::describe (code) + ")" : juce::String ("Forget MIDI"), code >= 0);
    juce::Component::SafePointer<ModelSeventyEditor> safe (this);
    m.showMenuAsync (juce::PopupMenu::Options(), [safe, i] (int r)
    {
        if (safe == nullptr || r == 0) return;
        if (r == 1) safe->midi.startLearn (i);
        else if (r == 2) safe->midi.cancelLearn();
        else if (r == 3) safe->midi.forget (i);
    });
}
