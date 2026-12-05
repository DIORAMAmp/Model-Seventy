// Minimal VST3 host check: load plugin, list parameters, render, state round-trip.
#include <juce_audio_processors/juce_audio_processors.h>
#include <cstdio>
#include <vector>

int main (int argc, char** argv)
{
    juce::ScopedJuceInitialiser_GUI init;
    if (argc < 2) { std::printf ("usage: host <plugin.vst3>\n"); return 2; }
    juce::VST3PluginFormat fmt;
    juce::OwnedArray<juce::PluginDescription> descs;
    fmt.findAllTypesForFile (descs, juce::String (argv[1]));
    if (descs.isEmpty()) { std::printf ("no plugin found\n"); return 1; }
    auto& d = *descs[0];
    std::printf ("Loaded: %s by %s, %d in / %d out\n", d.name.toRawUTF8(), d.manufacturerName.toRawUTF8(), d.numInputChannels, d.numOutputChannels);
    juce::String err;
    const double sr = 96000.0; const int bs = 512;
    auto inst = fmt.createInstanceFromDescription (d, sr, bs, err);
    if (! inst) { std::printf ("instantiate failed: %s\n", err.toRawUTF8()); return 1; }
    inst->setPlayConfigDetails (2, 2, sr, bs);
    inst->prepareToPlay (sr, bs);
    std::printf ("Latency: %d samples\nParameters:\n", inst->getLatencySamples());
    for (auto* p : inst->getParameters())
        std::printf ("  %-30s = %-22s (%d steps)\n", p->getName (64).toRawUTF8(), p->getCurrentValueAsText().toRawUTF8(), p->getNumSteps());

    auto findParam = [&] (const char* name) -> juce::AudioProcessorParameter* {
        for (auto* p : inst->getParameters()) if (p->getName (64) == name) return p; return nullptr; };

    juce::AudioBuffer<float> buf (2, bs); juce::MidiBuffer midi;
    auto render = [&] (double seconds, float amp, double f) {
        double pk = 0, ss = 0; long cnt = 0; double ph = 0;
        int blocks = (int) (seconds * sr / bs);
        for (int b = 0; b < blocks; ++b) {
            for (int i = 0; i < bs; ++i) { float x = amp * (float) std::sin (ph); ph += 2 * juce::MathConstants<double>::pi * f / sr;
                buf.setSample (0, i, x); buf.setSample (1, i, x); }
            inst->processBlock (buf, midi);
            if (b > blocks / 2) for (int i = 0; i < bs; ++i) { double y = buf.getSample (0, i); if (! std::isfinite (y)) return -1.0; pk = std::max (pk, std::abs (y)); ss += y * y; ++cnt; }
        }
        return std::sqrt (ss / juce::jmax (1L, cnt));
    };
    if (auto* c = findParam ("Calibrate Input")) std::printf ("Calibrate Input default: %s\n", c->getCurrentValueAsText().toRawUTF8());
    if (auto* m = findParam ("Mid Frequency")) std::printf ("Mid Frequency menu: %s (default %s)\n", m->getAllValueStrings().joinIntoString (" / ").toRawUTF8(), m->getCurrentValueAsText().toRawUTF8());
    // input jacks: -24 dBFS sine at 220 Hz and at 41 Hz (E1)
    const char* label[] = { "Ch 1 Bright", "Ch 1 Normal", "Ch 2 Bright", "Ch 2 Normal" };
    for (int m = 0; m < 4; ++m) {
        findParam ("Input Jack")->setValueNotifyingHost ((float) m / 3.0f);
        render (0.1, 0.0f, 100);
        double r = render (0.6, 0.063f, 220), rb = render (0.6, 0.063f, 41.2);
        std::printf ("%-12s: -24 dBFS sine -> 220 Hz %.1f dBFS rms, 41 Hz %.1f dBFS rms%s\n", label[m],
                     juce::Decibels::gainToDecibels (r), juce::Decibels::gainToDecibels (rb), (r < 0 || rb < 0) ? " NaN!" : "");
    }
    findParam ("Input Jack")->setValueNotifyingHost (1.0f / 3.0f);
    {   // revision switch re-warms the amp
        findParam ("Revision")->setValueNotifyingHost (1.0f);
        render (0.3, 0.0f, 100);
        double r = render (0.6, 0.063f, 220);
        std::printf ("Late 70s revision, Ch 1 Normal: 220 Hz %.1f dBFS rms\n", juce::Decibels::gainToDecibels (r));
        findParam ("Revision")->setValueNotifyingHost (0.0f); render (0.3, 0.0f, 100);
    }
    {   // Revision / Oversampling while playing: the output fades out (10 ms) before the amp
        // re-warms, then back in. Largest sample-to-sample step, re the steady note's.
        auto sw = [&] (const char* name, float v0, float v1) {
            auto* p = findParam (name); p->setValueNotifyingHost (v0); render (0.5, 0.0f, 100);
            double ph = 0, prev = 0, dSteady = 0, dSwitch = 0;
            for (int b = 0; b < (int) (1.5 * sr / bs); ++b) {
                if (b == (int) (0.8 * sr / bs)) p->setValueNotifyingHost (v1);
                for (int i = 0; i < bs; ++i) { float x = 0.05f * (float) std::sin (ph); ph += 2 * juce::MathConstants<double>::pi * 110 / sr; buf.setSample (0, i, x); buf.setSample (1, i, x); }
                inst->processBlock (buf, midi);
                for (int i = 0; i < bs; ++i) { const double y = buf.getSample (0, i), d = std::abs (y - prev); prev = y;
                    if (b > (int) (0.4 * sr / bs) && b < (int) (0.8 * sr / bs)) dSteady = std::max (dSteady, d);
                    else if (b >= (int) (0.8 * sr / bs)) dSwitch = std::max (dSwitch, d); }
            }
            std::printf ("%s changed while playing: largest step %.4f vs %.4f steady (%s)\n", name, dSwitch, dSteady, dSwitch < 1.5 * dSteady ? "no click" : "CLICK");
            p->setValueNotifyingHost (v0); render (0.5, 0.0f, 100);
        };
        sw ("Revision", 0.0f, 1.0f);
        sw ("Oversampling", 0.5f, 0.0f);
    }
    if (auto* il = findParam ("Input Level"))
        std::printf ("Input Level at the middle of its range: %s dB; Output Level: %s dB\n", il->getText (0.5f, 16).toRawUTF8(), findParam ("Output Level")->getText (0.5f, 16).toRawUTF8());

    // ---- noise gate: quiet hiss below threshold must be muted, a note above it must pass
    {
        auto* gOn = findParam ("Noise Gate"); auto* gThr = findParam ("Gate Level");
        auto hiss = [&] (float lvl) {           // white noise at lvl, rms of the output's second half
            juce::Random rnd (7); double ss = 0; long cnt = 0; int blocks = (int) (1.0 * sr / bs);
            for (int b = 0; b < blocks; ++b) {
                for (int i = 0; i < bs; ++i) { float x = lvl * (rnd.nextFloat() * 2 - 1); buf.setSample (0, i, x); buf.setSample (1, i, x); }
                inst->processBlock (buf, midi);
                if (b > blocks / 2) for (int i = 0; i < bs; ++i) { double y = buf.getSample (0, i); ss += y * y; ++cnt; }
            }
            return juce::Decibels::gainToDecibels (std::sqrt (ss / juce::jmax (1L, cnt)), -200.0); };
        gThr->setValueNotifyingHost (gThr->getValueForText ("-50"));
        gOn->setValueNotifyingHost (0.0f); double off = hiss (0.0005f);   // -66 dBFS hiss
        gOn->setValueNotifyingHost (1.0f); double on = hiss (0.0005f);
        double note = render (0.6, 0.05f, 220);                           // -26 dBFS note, above threshold
        std::printf ("Noise gate (level -50 dB): hiss -66 dBFS -> output %.1f dB (gate off) / %.1f dB (gate on); note passes at %.1f dBFS\n",
                     off, on, juce::Decibels::gainToDecibels (note));
        gOn->setValueNotifyingHost (0.0f);
    }
    // ---- bypass: output must equal the input delayed by the reported latency
    {
        auto* bp = inst->getBypassParameter();
        std::printf ("Bypass parameter linked to host: %s\n", bp != nullptr ? bp->getName (32).toRawUTF8() : "NO");
        bp->setValueNotifyingHost (1.0f);
        render (0.1, 0.25f, 220);                                         // crossfade completes
        const int L = inst->getLatencySamples(); double maxErr = 0; double ph = 0; std::vector<float> hist;
        for (int b = 0; b < 400; ++b) {
            for (int i = 0; i < bs; ++i) { float x = 0.25f * (float) std::sin (ph); ph += 2 * juce::MathConstants<double>::pi * 220 / sr; hist.push_back (x); buf.setSample (0, i, x); buf.setSample (1, i, x); }
            inst->processBlock (buf, midi);
            if (b > 10) for (int i = 0; i < bs; ++i) { size_t k = (size_t) (b * bs + i - L); maxErr = std::max (maxErr, (double) std::abs (buf.getSample (0, i) - hist[k])); }
        }
        std::printf ("Bypassed: max |out - input delayed %d samples| = %.2e (amp idle after 1 s: CPU saved)\n", L, maxErr);
        bp->setValueNotifyingHost (0.0f);
        double r = render (0.5, 0.25f, 220);
        std::printf ("Un-bypassed: amp output back at %.1f dBFS rms\n", juce::Decibels::gainToDecibels (r));
    }
    // ---- MIDI through the real VST3 interface (needs a MidiMap.xml with Input Level <- CC 11,
    //      Ultra Lo 2 <- CC 20; written by the caller before running)
    std::printf ("Accepts MIDI: %s\n", inst->acceptsMidi() ? "yes" : "no");
    if (auto* il = findParam ("Input Level"); il != nullptr && inst->acceptsMidi())
    {
        auto cc = [&] (int num, int v) { juce::MidiBuffer mb; mb.addEvent (juce::MidiMessage::controllerEvent (1, num, v), 0);
                                          buf.clear(); inst->processBlock (buf, mb); };
        cc (11, 0);   juce::String a = il->getCurrentValueAsText();
        cc (11, 64);  juce::String b = il->getCurrentValueAsText();
        cc (11, 127); juce::String c = il->getCurrentValueAsText();
        std::printf ("MIDI CC 11 (expression) 0 / 64 / 127 -> Input Level %s / %s / %s dB\n", a.toRawUTF8(), b.toRawUTF8(), c.toRawUTF8());
        auto* g = findParam ("Ultra Lo 2");
        cc (20, 127); juce::String g1 = g->getCurrentValueAsText();
        cc (20, 0);   juce::String g2 = g->getCurrentValueAsText();
        cc (20, 127); juce::String g3 = g->getCurrentValueAsText();
        std::printf ("MIDI CC 20 (footswitch) press / release / press -> Ultra Lo 2 %s / %s / %s\n", g1.toRawUTF8(), g2.toRawUTF8(), g3.toRawUTF8());
        std::printf ("Programs: %d (0 = %s, 1 = %s)\n", inst->getNumPrograms(), inst->getProgramName (0).toRawUTF8(), inst->getProgramName (1).toRawUTF8());
    }
    // state round trip
    juce::MemoryBlock st; inst->getStateInformation (st);
    findParam ("Volume 1")->setValueNotifyingHost (0.0f);
    inst->setStateInformation (st.getData(), (int) st.getSize());
    std::printf ("State round-trip: Volume 1 restored to %s (%zu bytes)\n", findParam ("Volume 1")->getCurrentValueAsText().toRawUTF8(), st.getSize());
    // editor
    // typed value entry path (what the editor's value boxes use)
    if (auto* rg = findParam ("Volume 1")) { rg->setValueNotifyingHost (rg->getValueForText ("6.75")); std::printf ("Typed '6.75' into Volume 1 -> %s\n", rg->getCurrentValueAsText().toRawUTF8()); }
    if (auto* il = findParam ("Input Level")) { il->setValueNotifyingHost (il->getValueForText ("-4.5")); std::printf ("Typed '-4.5' into Input Level -> %s\n", il->getCurrentValueAsText().toRawUTF8()); }
    if (auto* ed = inst->createEditorIfNeeded())
    {
        std::printf ("Editor: %d x %d\n", ed->getWidth(), ed->getHeight());
        if (argc > 2)
        {
            ed->setSize (ed->getWidth(), 1100);
            auto img = ed->createComponentSnapshot (ed->getLocalBounds(), true, 1.0f);
            juce::File out { juce::String (argv[2]) }; out.deleteFile();
            juce::FileOutputStream os (out); juce::PNGImageFormat png; png.writeImageToStream (img, os);
            std::printf ("Editor snapshot -> %s\n", argv[2]);
        }
        delete ed;
    }
    inst->releaseResources();
    std::printf ("OK\n");
    return 0;
}
