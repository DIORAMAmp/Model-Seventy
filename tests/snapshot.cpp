// Renders the plugin editor to PNGs (artwork/overlay check, no host needed) and checks the mouse.
//   snapshot <out-prefix>  ->  <prefix>_default.png, _allon.png (every LED / switch on, every option
//                              selected, as the "everything on" mockup), _third.png (3rd positions),
//                              _hover.png, _125.png
#include "../Source/PluginProcessor.h"
#include "../Source/PluginEditor.h"
#include <cstdio>
static void save (juce::Component& c, const juce::String& path)
{
    auto img = c.createComponentSnapshot (c.getLocalBounds(), true, 1.0f);
    juce::File out { path }; out.deleteFile();
    juce::FileOutputStream os (out); juce::PNGImageFormat().writeImageToStream (img, os);
    std::printf ("%s  %d x %d\n", path.toRawUTF8(), img.getWidth(), img.getHeight());
}
int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    const juce::String prefix = argc > 1 ? juce::String (argv[1]) : juce::String ("editor");
    ModelSeventyProcessor proc;
    proc.prepareToPlay (96000.0, 256);
    std::unique_ptr<juce::AudioProcessorEditor> ed (proc.createEditor());
    auto pump = [] { juce::MessageManager::getInstance()->runDispatchLoopUntil (150); };
    pump();
    save (*ed, prefix + "_default.png");
    auto set = [&] (const char* id, float norm) { if (auto* p = proc.apvts.getParameter (id)) p->setValueNotifyingHost (norm); };
    auto val = [&] (const char* id) { return proc.apvts.getParameter (id)->getCurrentValueAsText(); };
    // the "everything on" mockup: switches right / up, knobs at 5
    for (auto* id : { "ultraHi1", "midFreq", "bassSel", "ultraHi2", "ultraLo2", "calOn", "gateOn" }) set (id, 1.0f);
    set ("bypass", 0.0f);
    pump();
    save (*ed, prefix + "_allon.png");
    set ("midFreq", 0.0f); set ("bassSel", 0.0f); set ("bypass", 1.0f);
    set ("vol1", 0.0f); set ("treble1", 1.0f); set ("mid1", 0.25f); set ("gateThresh", 0.0f); set ("outLevel", 1.0f);
    pump();
    save (*ed, prefix + "_third.png");
    std::function<void (juce::Component&)> hov = [&] (juce::Component& c)
    { for (auto* ch : c.getChildren()) { if (auto* v = dynamic_cast<ValueControl*> (ch)) v->setHover (true); hov (*ch); } };
    hov (*ed);
    save (*ed, prefix + "_hover.png");
    ed->setBounds (0, 0, 2300, 1100);
    std::printf ("host asks 2300 x 1100 -> %d x %d\n", ed->getWidth(), ed->getHeight());
    save (*ed, prefix + "_125.png");
    ed->setBounds (0, 0, 1400, 700);
    std::printf ("host asks 1400 x 700 -> %d x %d\n", ed->getWidth(), ed->getHeight());
    ed->setBounds (0, 0, 1800, 900);
    std::printf ("back to %d x %d\n", ed->getWidth(), ed->getHeight());

    // ---- mouse (synthesised events, artwork coordinates)
    auto src = juce::Desktop::getInstance().getMainMouseSource();
    auto ev = [&] (juce::Component& c, juce::Point<float> pos, juce::ModifierKeys m, int clicks = 1, bool dragged = false)
    { return juce::MouseEvent (src, pos, m, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, &c, &c, juce::Time::getCurrentTime(), pos, juce::Time::getCurrentTime(), clicks, dragged); };
    M70Panel* panel = nullptr; ValueControl* vol = nullptr;
    std::function<void (juce::Component&)> find = [&] (juce::Component& c)
    { for (auto* ch : c.getChildren()) { if (auto* p = dynamic_cast<M70Panel*> (ch)) panel = p;
                                         if (auto* v = dynamic_cast<ValueControl*> (ch)) if (v->param.getParameterID() == "vol1") vol = v; find (*ch); } };
    find (*ed);
    const auto none = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier);
    const auto alt = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::altModifier);
    const auto fine = juce::ModifierKeys (juce::ModifierKeys::leftButtonModifier | juce::ModifierKeys::commandModifier);
    auto click = [&] (int x, int y) { panel->mouseDown (ev (*panel, { (float) x, (float) y }, none)); panel->mouseUp (ev (*panel, { (float) x, (float) y }, none)); };
    std::printf ("Volume 1 knob at (%d, %d), %d px; hit at centre %d, at r 30 %d, at r 45 %d\n", vol->getX(), vol->getY(), vol->getWidth(),
                 (int) vol->hitTest (64, 64), (int) vol->hitTest (94, 64), (int) vol->hitTest (109, 64));
    vol->mouseDown (ev (*vol, { 64, 64 }, alt)); vol->mouseUp (ev (*vol, { 64, 64 }, alt));
    std::printf ("Volume 1 at 0, Alt+click -> %s (default 5.00)\n", val ("vol1").toRawUTF8());
    vol->mouseDown (ev (*vol, { 64, 64 }, fine)); vol->mouseDrag (ev (*vol, { 64, 57 }, fine, 1, true)); vol->mouseUp (ev (*vol, { 64, 57 }, fine));
    std::printf ("Ctrl/Cmd-drag up 7 px -> %s (5.07)\n", val ("vol1").toRawUTF8());
    vol->mouseDoubleClick (ev (*vol, { 64, 64 }, none, 2));
    juce::TextEditor* te = nullptr;
    for (auto* ch : panel->getChildren()) if (auto* t = dynamic_cast<juce::TextEditor*> (ch)) te = t;
    if (te) { te->setText ("7.25"); te->onReturnKey(); }
    juce::MessageManager::getInstance()->runDispatchLoopUntil (50);
    std::printf ("double-click, type 7.25 -> %s\n", val ("vol1").toRawUTF8());

    const struct { int x, y; const char* id; } leds[] = { { 141, 165, "Bright One" }, { 286, 165, "Bright Two" }, { 141, 254, "Normal One" }, { 286, 254, "Normal Two" } };
    for (auto& l : leds) { click (l.x, l.y); std::printf ("click LED %-10s -> Input %s\n", l.id, val ("input").toRawUTF8()); }
    set ("bypass", 0.0f);
    click (1680, 210); std::printf ("click Power -> Bypass %s\n", val ("bypass").toRawUTF8());
    click (1680, 210); std::printf ("click Power -> Bypass %s\n", val ("bypass").toRawUTF8());
    const struct { int x, y; const char* id; const char* where; } zones[] = {
        { 615, 38, "ultraHi1", "Ultra Hi 1 left" }, { 670, 38, "ultraHi1", "Ultra Hi 1 right" },
        { 740, 38, "midFreq", "Midrange left" }, { 772, 38, "midFreq", "Midrange centre" }, { 805, 38, "midFreq", "Midrange right" },
        { 868, 38, "bassSel", "Ultra Lo 1 left" }, { 900, 38, "bassSel", "Ultra Lo 1 centre" }, { 933, 38, "bassSel", "Ultra Lo 1 right" },
        { 1190, 38, "ultraHi2", "Ultra Hi 2 right" }, { 1125, 38, "ultraHi2", "Ultra Hi 2 left" },
        { 1320, 38, "ultraLo2", "Ultra Lo 2 right" }, { 1250, 38, "ultraLo2", "Ultra Lo 2 left" } };
    for (auto& z : zones) { click (z.x, z.y); std::printf ("click %-18s -> %s\n", z.where, val (z.id).toRawUTF8()); }
    click (830, 570); std::printf ("click 'early 70s' -> Revision %s\n", val ("revision").toRawUTF8());
    click (900, 670); std::printf ("click 'late 70s' -> Revision %s\n", val ("revision").toRawUTF8());
    click (830, 570); std::printf ("click 'early 70s' -> Revision %s\n", val ("revision").toRawUTF8());
    for (int x : { 1605, 1665, 1718 }) { click (x, 472); std::printf ("click oversampling x=%d -> %s\n", x, val ("oversampling").toRawUTF8()); }
    click (55, 812); std::printf ("click Calibration toggle -> %s\n", val ("calOn").toRawUTF8());
    click (1418, 812); std::printf ("click Noise Gate toggle -> %s\n", val ("gateOn").toRawUTF8());
    return 0;
}
