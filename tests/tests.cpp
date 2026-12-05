// Model Seventy DSP checks: operating point vs the SVT drawings (both revisions), power amp,
// tone/switch responses, stability, idle noise, CPU. No JUCE.
#include "../Source/dsp/SeventyAmp.h"
#include <cstdio>
#include <cstring>
#include <chrono>
#include <complex>
#include <vector>

using namespace tov;
static int flagged = 0;
static void flag(bool bad, const char* what) { if (bad) { ++flagged; std::printf("    ^^ FLAG: %s\n", what); } }

struct Run {
    SeventyAmp amp; double fs; int os;
    Run(const SeventySettings& s, double hostFs = 96000, int os_ = 2, bool pa = false) : fs(hostFs * os_), os(os_) {
        amp.powerAmpTest = pa; amp.setSettings(s); amp.prepare(fs, os);
    }
    std::pair<double, double> sine(double a, double f, double settle = 0.25, double meas = 0.2) {
        const int nS = (int) (settle * fs), cyc = std::max(1, (int) std::lround(meas * f));
        const int nM = (int) std::lround(cyc * fs / f);
        double ph = 0, w = 2 * kPi * f / fs;
        for (int n = 0; n < nS; ++n) { amp.process(a * std::sin(ph)); ph += w; }
        std::vector<double> y(nM);
        for (int n = 0; n < nM; ++n) { y[n] = amp.process(a * std::sin(ph)); ph += w; }
        auto harm = [&](int h) { std::complex<double> s = 0; for (int n = 0; n < nM; ++n) s += y[n] * std::polar(1.0, -h * w * n); return std::abs(s) * 2.0 / nM; };
        double a1 = harm(1), hs = 0;
        for (int h = 2; h <= 9; ++h) { double ah = harm(h); hs += ah * ah; }
        return {a1, std::sqrt(hs) / std::max(a1, 1e-30)};
    }
};
static double dB(double x) { return 20 * std::log10(std::max(x, 1e-30)); }

int main() {
#if defined(__AVX2__)
    std::printf("(this build: AVX2 / FMA)\n");
#else
    std::printf("(this build: baseline SSE2 / no AVX2)\n");
#endif
    std::printf("== Model Seventy (Ampeg SVT, 1970s) model checks ==\n");
    for (int rev = 0; rev < 2; ++rev) {
        SeventySettings s; s.revision = rev; Run r(s);
        r.amp.setDiagnostics(true);
        for (int n = 0; n < 2000; ++n) r.amp.process(0.0);
        auto o = r.amp.opPoint();
        std::printf("\n-- DC, %s revision (drawing values in brackets; 591719 prints one set of preamp voltages)\n", rev ? "LATE 70s (12AX7)" : "EARLY 70s (12DW7)");
        std::printf("  V1a        plate %6.1f [170]  cathode %5.2f [1.75]   V1b CF cathode %6.1f [190]\n", o.a1p, o.a1k, o.a1cf);
        std::printf("  V3a        plate %6.1f [200]  cathode %5.2f [3.2]\n", o.a3p, o.a3k);
        std::printf("  V3b        plate %6.1f [180]  cathode %5.2f [20]\n", o.b3p, o.b3k);
        std::printf("  V4a        plate %6.1f [130]  cathode %5.2f [1.2]    V4b CF cathode %6.1f [135]\n", o.b4p, o.b4k, o.b4cf);
        std::printf("  V2a        plate %6.1f [170]  cathode %5.2f [1.75]   V2b plate %6.1f [230] cathode %5.2f [2.2]\n", o.c2ap, o.c2ak, o.c2bp, o.c2bk);
        std::printf("  V5 6C4 CF  cathode %6.1f [170]\n", o.d5k);
        std::printf("  PA V1a     plate %6.1f [207/210]  cathode %5.2f [1.7]   cathodyne plate %6.1f [280] cathode %5.1f [95]\n", o.p1p, o.p1k, o.pbp, o.pbk);
        std::printf("  drivers    plates %6.1f / %6.1f [159/150]  CF cathodes = 6550 grids %6.1f / %6.1f [-47]\n", o.p2ap, o.p3ap, o.p2bk, o.p3bk);
        std::printf("  rails A %5.1f B %5.1f C %5.1f E %5.1f H %5.1f D %5.1f   [%s]\n", o.vA, o.vB, o.vC, o.vE, o.vH, o.vD, rev ? "660 / 462 / 362 / 350 / 342 / -150" : "695 / 485 / 380 / - / - / -150");
        std::printf("  6550 idle %.1f mA per tube [24 mA: 0.072 V per bank]; bias pots at %.2f\n", o.Iplate / 6 * 1e3, o.vr1);
        flag(std::fabs(o.Iplate / 6 - 0.024) > 0.002, "6550 idle current off");
        // V3a: the drawing's 200 V / 3.2 V (2.1 mA at -3.2 V grid) implies a much weaker tube than the
        // 12AU7/12DW7 data sheet (≈ 9 mA there); reported, not flagged (see docs/CIRCUIT_NOTES.md).
        flag(std::fabs(o.b3k - 20) > 4 || std::fabs(o.b4cf - 135) > 25, "V3b/V4 loop off the drawing");
    }
    {
        std::printf("\n-- Power amp (input at V1a grid), resistive 4 Ω  [spec: 300 W RMS]\n");
        SeventySettings s; s.load = 0;
        Run r(s, 96000, 2, true);
        for (double f : {40.0, 1000.0}) {
            double lo = 0.05, hi = 1.0;
            for (int it = 0; it < 13; ++it) { double m = 0.5 * (lo + hi); auto [y, thd] = r.sine(m, f, 0.12, 0.1); (thd > 0.03 ? hi : lo) = m; }
            auto [y, thd] = r.sine(lo, f, 0.15, 0.1);
            std::printf("  %5.0f Hz: %.1f W at %.1f %% THD (input %.3f V rms)\n", f, y * y / 2 / 4.0, thd * 100, lo / std::sqrt(2.0));
            flag(y * y / 8.0 < 260, "output power below spec");
        }
        flag(r.amp.newtonFailures() > 0, "Newton failures in the power amp");
    }
    auto level = [&](SeventySettings s, double f, double a = 0.003) { s.load = 0; Run r(s); return dB(r.sine(a, f, 0.25, 0.1).first); };
    {
        std::printf("\n-- Channel 1 tone (Normal input, volume 5, small signal)  [SVT-CL manual for reference: bass ±12 dB @ 40 Hz,\n"
                    "   treble +15/-20 dB @ 4 kHz, Ultra Lo +2 dB @ 40 Hz / -10 dB @ 500 Hz, Ultra Hi +9 dB @ 8 kHz]\n");
        SeventySettings m; m.input = 1;
        for (double f : {40.0, 100.0, 500.0, 1000.0, 4000.0, 8000.0}) {
            double ref = level(m, f);
            SeventySettings b1 = m, b0 = m, t1 = m, t0 = m, uh = m, bc = m, ul = m;
            b1.bass1 = 1; b0.bass1 = 0; t1.treble1 = 1; t0.treble1 = 0; uh.ultraHi1 = true; bc.bassSelect = 0; ul.bassSelect = 2;
            std::printf("  %5.0f Hz: ref %6.1f  bass %+5.1f/%+5.1f  treble %+5.1f/%+5.1f  ultra-hi %+5.1f  bass-cut %+5.1f  ultra-low %+5.1f\n", f, ref,
                        level(b1, f) - ref, level(b0, f) - ref, level(t1, f) - ref, level(t0, f) - ref, level(uh, f) - ref, level(bc, f) - ref, level(ul, f) - ref);
        }
        for (int mf = 0; mf < 3; ++mf) {
            SeventySettings a = m; a.midFreq = mf;
            double best = 0, fb = 0, cut = 0, fc = 0;
            for (double f = 150; f < 6000; f *= 1.12) {
                SeventySettings hi = a, lo = a; hi.mid1 = 1; lo.mid1 = 0;
                double ref = level(a, f), b = level(hi, f) - ref, c = level(lo, f) - ref;
                if (b > best) { best = b; fb = f; } if (c < cut) { cut = c; fc = f; }
            }
            std::printf("  mid position %d: max boost %+5.1f dB at %4.0f Hz, max cut %+5.1f dB at %4.0f Hz\n", mf + 1, best, fb, cut, fc);
        }
        SeventySettings br = m; br.input = 0;
        std::printf("  Bright input vs Normal: 100 Hz %+5.1f dB, 1 kHz %+5.1f dB, 4 kHz %+5.1f dB\n",
                    level(br, 100) - level(m, 100), level(br, 1000) - level(m, 1000), level(br, 4000) - level(m, 4000));
    }
    {
        std::printf("\n-- Channel 2 (Normal input, volume 5)\n");
        SeventySettings m; m.input = 3;
        for (double f : {40.0, 100.0, 500.0, 1000.0, 4000.0, 8000.0}) {
            double ref = level(m, f);
            SeventySettings b1 = m, b0 = m, t1 = m, t0 = m, uh = m, ul = m;
            b1.bass2 = 1; b0.bass2 = 0; t1.treble2 = 1; t0.treble2 = 0; uh.ultraHi2 = true; ul.ultraLo2 = true;
            std::printf("  %5.0f Hz: ref %6.1f  bass %+5.1f/%+5.1f  treble %+5.1f/%+5.1f  ultra-hi %+5.1f  ultra-lo %+5.1f\n", f, ref,
                        level(b1, f) - ref, level(b0, f) - ref, level(t1, f) - ref, level(t0, f) - ref, level(uh, f) - ref, level(ul, f) - ref);
        }
        SeventySettings c1; c1.input = 1;
        std::printf("  Channel 1 vs Channel 2 at 1 kHz (both Normal, volume 5): %+5.1f dB\n", level(c1, 1000) - level(m, 1000));
    }
    {
        SeventySettings s; s.input = 1; s.vol1 = 1.0; Run r(s);
        double lo = 0.0005, hi = 0.5;
        for (int it = 0; it < 14; ++it) { double mm = std::sqrt(lo * hi); auto [y, thd] = r.sine(mm, 1000.0, 0.15, 0.08); (y * y / 8.0 > 300 ? hi : lo) = mm; }
        std::printf("\n-- Sensitivity: 300 W at 1 kHz needs %.1f mV rms at Channel 1 Normal (volume 10, tone flat)\n", lo / std::sqrt(2.0) * 1e3);
    }
    {
        std::printf("\n-- Stability: idle output after loud bursts\n");
        for (int in = 0; in < 4; ++in) for (int rev = 0; rev < 2; ++rev) {
            SeventySettings s; s.input = in; s.revision = rev; s.vol1 = s.vol2 = 0.8; s.bass1 = s.bass2 = 0.8; s.mid1 = 1.0;
            Run r(s);
            r.sine(0.5, 55.0, 0.0, 0.3);
            double pk = 0; int N = (int) (1.0 * r.fs);
            for (int n = 0; n < N; ++n) { double y = r.amp.process(0.0); if (n > N / 2) pk = std::max(pk, std::fabs(y)); }
            std::printf("  input %d, %s: idle peak %.2e V after 1 s, Newton failures %d\n", in, rev ? "late " : "early", pk, r.amp.newtonFailures());
            flag(!(pk < 0.05) || r.amp.newtonFailures() > 50, "unstable / not settling");
        }
        SeventySettings s; Run r(s); double pk = 0;
        for (int n = 0; n < (int) r.fs; ++n) { double y = r.amp.process(0.0); pk = std::max(pk, std::fabs(y)); }
        std::printf("  fresh instance, 1 s idle: peak %.2e V at the 4 Ω tap (%.0f dB re 49 V = 300 W)\n", pk, dB(pk / 49.0));
        flag(pk > 1e-3, "idle noise");
    }
    {
        // A hard pick on a high note drives the preamp from cut-off to grid conduction within a
        // sample or two. v0.01's solver could lose the solution there and never recover (the
        // output ran away). Plucks start at a zero crossing, 1 s decay.
        std::printf("\n-- Hard picks (1.4 / 4 V, 98 / 392 / 1175 Hz): solver failures\n");
        struct Cfg { const char* nm; SeventySettings s; };
        std::vector<Cfg> cfgs;
        { SeventySettings s; cfgs.push_back({"default", s}); }
        { SeventySettings s; s.input = 0; s.vol1 = 1; s.treble1 = 1; s.ultraHi1 = true; s.mid1 = 1; s.midFreq = 2; cfgs.push_back({"Ch 1 Bright, all up", s}); }
        { SeventySettings s; s.input = 2; s.vol2 = 1; s.treble2 = 1; s.ultraHi2 = true; s.ultraLo2 = true; s.revision = 1; cfgs.push_back({"Ch 2 Bright, all up, late", s}); }
        for (double hostFs : {48000.0, 96000.0}) for (auto& c : cfgs) {
            int fails = 0; double worst = 0;
            for (double f : {98.0, 392.0, 1175.0}) for (double a : {1.4, 4.0}) {
                Run r(c.s, hostFs, 2);
                double ph = 0; const double w = 2 * kPi * f / r.fs;
                for (int n = 0; n < (int) (1.0 * r.fs); ++n) {
                    const double t = n / r.fs, env = t < 0.05 ? 0.0 : std::exp(-(t - 0.05));
                    if (n == (int) (0.05 * r.fs)) ph = 0;
                    const double y = r.amp.process(a * env * std::sin(ph)); ph += w;
                    worst = std::max(worst, std::isfinite(y) ? std::fabs(y) : 1e300);
                }
                fails += r.amp.newtonFailures();
            }
            std::printf("  %-28s at %3.0f kHz: failures %d, peak %.0f V\n", c.nm, hostFs * 2 / 1000, fails, worst);
            flag(fails > 0 || worst > 500, "solver failures on hard picks");
        }
    }
    {
        // switches and knobs: no pop at idle, no click while playing (a 61 Hz note driving the
        // amp hard; the click measure is the >3 kHz burst at the switch, re the steady signal)
        std::printf("\n-- Switches: idle pop / click while playing\n");
        struct Sw { const char* nm; void (*a)(SeventySettings&); void (*b)(SeventySettings&); };
        const Sw sws[] = {
            {"Input Ch1 Normal/Bright", [](SeventySettings& s) { s.input = 1; }, [](SeventySettings& s) { s.input = 0; }},
            {"Input Ch1/Ch2",           [](SeventySettings& s) { s.input = 1; }, [](SeventySettings& s) { s.input = 3; }},
            {"Input Ch2 Normal/Bright", [](SeventySettings& s) { s.input = 3; }, [](SeventySettings& s) { s.input = 2; }},
            {"Bass Select Off/Cut",     [](SeventySettings& s) { s.bassSelect = 1; }, [](SeventySettings& s) { s.bassSelect = 0; }},
            {"Bass Select Off/Ultra Low", [](SeventySettings& s) { s.bassSelect = 1; }, [](SeventySettings& s) { s.bassSelect = 2; }},
            {"Ultra Hi 1",              [](SeventySettings& s) { s.ultraHi1 = false; }, [](SeventySettings& s) { s.ultraHi1 = true; }},
            {"Mid Freq 800/3k, mid 10", [](SeventySettings& s) { s.mid1 = 1; s.midFreq = 1; }, [](SeventySettings& s) { s.mid1 = 1; s.midFreq = 2; }},
            {"Mid Freq 800/220, mid 0", [](SeventySettings& s) { s.mid1 = 0; s.midFreq = 1; }, [](SeventySettings& s) { s.mid1 = 0; s.midFreq = 0; }},
            {"Ultra Lo 2",              [](SeventySettings& s) { s.input = 3; }, [](SeventySettings& s) { s.input = 3; s.ultraLo2 = true; }},
            {"Ultra Hi 2",              [](SeventySettings& s) { s.input = 3; }, [](SeventySettings& s) { s.input = 3; s.ultraHi2 = true; }},
            {"Midrange knob 0/10 (ref.)", [](SeventySettings& s) { s.mid1 = 0; }, [](SeventySettings& s) { s.mid1 = 1; }},
        };
        struct BQ { double b0, b1, b2, a1, a2, z1 = 0, z2 = 0; double p(double v) { double y = b0 * v + z1; z1 = b1 * v - a1 * y + z2; z2 = b2 * v - a2 * y; return y; } };
        for (auto& w : sws) for (int dir = 0; dir < 2; ++dir) {
            SeventySettings s0, s1; w.a(s0); w.b(s1); if (dir) std::swap(s0, s1);
            double idle = 0, hB = 0, hS = 0, hA = 0;
            for (int sig = 0; sig < 2; ++sig) {
                Run r(s0);
                auto mk = [&](double q) { double om = 2 * kPi * 3000 / r.fs, al = std::sin(om) / (2 * q), c = std::cos(om), a0 = 1 + al;
                                          return BQ{(1 + c) / 2 / a0, -(1 + c) / a0, (1 + c) / 2 / a0, -2 * c / a0, (1 - al) / a0}; };
                BQ h1 = mk(0.541), h2 = mk(1.307);
                const int nSw = (int) (0.4 * r.fs), nEnd = (int) (sig ? 1.6 * r.fs : 1.2 * r.fs);
                for (int n = 0; n < nEnd; ++n) {
                    if (n == nSw) r.amp.setSettings(s1);
                    const double y = r.amp.process(sig ? 0.1 * std::sin(2 * kPi * 61.0 * n / r.fs) : 0.0);
                    if (!sig) { if (n >= nSw) idle = std::max(idle, std::fabs(y)); continue; }
                    const double hp = std::fabs(h2.p(h1.p(y)));
                    if (n > 0.2 * r.fs && n < nSw) hB = std::max(hB, hp);
                    else if (n >= nSw && n < nSw + 0.1 * r.fs) hS = std::max(hS, hp);
                    else if (n > 1.2 * r.fs) hA = std::max(hA, hp);
                }
            }
            const double click = dB(hS / std::max(hB, hA));
            std::printf("  %-26s %s: idle %6.1f dBFS, click %+5.1f dB\n", w.nm, dir ? "back" : "on  ", dB(idle / 50.0), click);
            // (a 60 ms crossfade between two separate amps scores 11-16 dB on the input jacks: the
            // two clipped waveforms differ. The knob line, a full sweep in 25 ms, is a reference.)
            const bool knob = std::strstr(w.nm, "knob") != nullptr;
            flag(dB(idle / 50.0) > -90 || click > (knob ? 35 : 20), "switch pop / click");
        }
    }
    {
        SeventySettings s; s.vol1 = 0.7;
        Run r(s);
        const int N = (int) (r.fs * 2.0);
        auto t0 = std::chrono::steady_clock::now();
        double ph = 0; for (int n = 0; n < N; ++n) { r.amp.process(0.3 * std::sin(ph)); ph += 2 * kPi * 220 / r.fs; }
        double sec = std::chrono::duration<double>(std::chrono::steady_clock::now() - t0).count();
        std::printf("\n-- CPU: 2 s of audio at 96 kHz x2 in %.2f s (%.0f %% of one core)\n", sec, sec / 2.0 * 100);
    }
    std::printf("\n%s (%d checks flagged)\n", flagged ? "SOME CHECKS FLAGGED" : "ALL CHECKS PASSED", flagged);
    return flagged ? 1 : 0;
}
