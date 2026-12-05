// SeventyAmp.h — component-level model of the 1970s Ampeg SVT head (300 W, 6 × 6550).
// JUCE-free; used by the plugin and the tests.
//
// Sources (cross-checked, see docs/CIRCUIT_NOTES.md):
//   * Ampeg "SVT Pre Amp" drawing 591719 (1974, rev. 1975/1980) — two scans
//   * Ampeg "SVT Power Amp" drawing 591720 (1974) and "Model SVT Power Amplifier (6550)"
//     drawing 05800 (1970)
//   * Joe Piazza redraws: SVT power amp 1970 (6550A), SVT pre-amp 1972
//
// Revisions modelled ("Revision" setting):
//   Early 70s: V1/V3/V4 12DW7, V1b cathode R6 47K, V3a cathode R25 1K5, B+ 695 V (R49 8K2)
//   Late 70s : V1/V3/V4 12AX7, R6 220K, R25 4K7, B+ 660 V (R49 4K7)
//
// Blocks (each a nonlinear nodal circuit, see Circuit.h):
//  A  : channel 1 inputs (Bright 100K‖.0047 / Normal 47K), V1a, V1b cathode follower,
//       Bass Select (Bass Cut high-pass / Off / Ultra Low twin-T), Volume 1, Ultra Hi,
//       V3a, bass/treble network (P.E.C. 250762-1)
//  B  : V3b, V4a, V4b cathode follower, 56K loop from V4b to V3b's cathode, midrange
//       (50K pot between V3b cathode and the V4b output, tapped toroid + selector)
//  C  : channel 2 inputs, V2a, Ultra Lo, Volume 2, Ultra Hi, V2b, bass/treble network
//  D  : channel mixer (R42/R23 100K), V5 6C4 cathode follower, output into the power amp
//       (R51 + R1 1K, input clamp D1/D2 1N456, R2 470K)
//  PA : 12DW7 V1a + cathodyne, 12BH7 drivers + cathode followers with VR1/VR2 bias,
//       6 × 6550 with grid conduction, output transformer, speaker load, NFB, all solved
//       together (no delay inside the feedback loop)
#pragma once
#include "Circuit.h"
#include "Tubes.h"
#include "Parts.h"
#include <array>
#include <memory>

namespace tov {

struct SeventySettings {
    int input = 1;              // 0 = Ch 1 Bright, 1 = Ch 1 Normal, 2 = Ch 2 Bright, 3 = Ch 2 Normal
    int revision = 0;           // 0 = early 70s (12DW7), 1 = late 70s (12AX7)
    // channel 1
    double vol1 = 0.5, bass1 = 0.5, mid1 = 0.5, treble1 = 0.5;     // 0..1 rotation
    int midFreq = 1;            // 0 = 220 Hz, 1 = 800 Hz, 2 = 3 kHz (measured centres of the modelled network)
    int bassSelect = 1;         // 0 = Bass Cut, 1 = Off, 2 = Ultra Low
    bool ultraHi1 = false;
    // channel 2
    double vol2 = 0.5, bass2 = 0.5, treble2 = 0.5;
    bool ultraLo2 = false, ultraHi2 = false;
    double sag = 1.0;           // supply-impedance scale: 0 = stiff, 1 = stock, 2 = double
    int load = 1;               // 0 = resistive 4 Ω (tests), 1 = Ampeg 8x10
};

class SeventyAmp {
public:
    static constexpr double kFbSign = -1.0;
    double fbSign = kFbSign;
    explicit SeventyAmp(double fbSign_ = kFbSign) : fbSign(fbSign_) { build(); }
    void setDiagnostics(bool on) { diag = on; for (auto* c : all()) c->allOutputs = on; }

    // fsOS = rate the circuit runs at; os = oversampling factor (host rate = fsOS/os).
    // The revision is fixed at prepare(): changing it needs a new prepare() (re-warm).
    void prepare(double fsOS_, int os_) {
        fsOS = fsOS_; os = std::max(1, os_);
        dcOut.setLP(3.0, fsOS);
        warmup();
    }
    void setSettings(const SeventySettings& s) { Tg = s; if (!initialised) S = s; }
    const SeventySettings& settings() const { return S; }
    int preparedRevision() const { return S.revision; }

    // one oversampled sample; input = volts at the input jack; returns volts at the 4 Ω tap
    double process(double vin) {
        if (--ctrlCount <= 0) { controlTick(kCtrl / fsOS, false); ctrlCount = kCtrl; }
        updateRails(1.0 / fsOS);
        return step(vin);
    }

    struct OpPoint {
        double a1p, a1k, a1cf, a3p, a3k, b3p, b3k, b4p, b4k, b4cf, c2ap, c2ak, c2bp, c2bk, d5k, x,
               p1p, p1k, pbp, pbk, p2ap, p2ak, p2bk, p3ap, p3ak, p3bk, g1a, g1b,
               vA, vB, vC, vE, vH, vD, Iplate, Ig2, vr1, vr2;
    };
    OpPoint opPoint() const;
    int newtonFailures() const;
    double lastPrimary() const { return PA.out(oP); }
    bool powerAmpTest = false;          // test hook: vin drives the power-amp input (V1a grid) directly
    bool debugStaticRails = false;
    double preampOut() const { return D.out(oD_x); }
    static constexpr double kRaa = 1900.0;     // OT plate-to-plate impedance at the 4 Ω tap
    static constexpr double kVR3 = 5500.0;     // phase-inverter balance rheostat (calibration step 3)

private:
    SeventySettings S, Tg; bool initialised = false, diag = false;
    double fsOS = 192000; int os = 2;
    // control rate: knobs and switches update the circuit every 4 samples (v0.01: 32; steps
    // that coarse made switches and fast knob turns click). Costs ~3 % CPU.
    static constexpr int kCtrl = 4;
    int ctrlCount = 0;
    OnePole dcOut;

    // ---- block A: channel 1 front
    Circuit A; std::unique_ptr<Triode> tA1a, tA1b, tA3a; std::unique_ptr<GridDiode> gA3b;
    int uA_b, uA_n, uA_B, rA_jb, rA_R6, rA_R25, rA_sXV, rA_sVQ, rA_sVY, rA_sYZ, rA_vU, rA_vL, rA_uh;
    int rA_bU, rA_bL, rA_tU, rA_tL, rA_sXg;
    int oA_o, oA_1p, oA_1k, oA_cf, oA_3p, oA_3k;
    // ---- block B: channel 1 back (V3b, V4, midrange)
    Circuit B; std::unique_ptr<Triode> tB3b, tB4a, tB4b;
    int uB_o, uB_B, rB_mU, rB_mL, rB_msw[3];
    int oB_n4, oB_3p, oB_3k, oB_4p, oB_4k, oB_cf;
    // ---- block C: channel 2
    Circuit C; std::unique_ptr<Triode> tC2a, tC2b;
    int uC_b, uC_n, uC_B, rC_jb, rC_sL, rC_sP, rC_vU, rC_vL, rC_uh, rC_bU, rC_bL, rC_tU, rC_tL;
    int oC_o, oC_2ap, oC_2ak, oC_2bp, oC_2bk;
    // ---- block D: mixer + V5 + output
    Circuit D; std::unique_ptr<Triode> tD5; std::unique_ptr<DiodePair> dIn;
    int uD_n4, uD_o2, uD_B, oD_x, oD_k5;
    // ---- power amp
    Circuit PA; std::unique_ptr<Triode> tP1a, tP1b, tP2a, tP2b, tP3a, tP3b;
    std::unique_ptr<PushPullG> pp; std::unique_ptr<SatCore> core;
    int uP_x, uP_C, uP_H, uP_E, uP_D, rP_vr3, rP_vr1U, rP_vr1L, rP_vr2U, rP_vr2L;
    int rSp_Re, rSp_LeS, lSp_Le, lSp_L2, rSp_R2, rSp_Res, lSp_Lces, cSp_Ces;
    int oP, oN2, oP_1p, oP_1k, oP_bp, oP_bk, oP_2ap, oP_2ak, oP_2bk, oP_3ap, oP_3ak, oP_3bk, oP_g1a, oP_g1b;
    double vPrim = 0;

    // coupling (one-sample lagged reference)
    double kV3b = 18.0;
    double Ig2tube = 0.0015;
    // rails: preamp B+ (fixed: R47 8K2 + C23 40 µF from the power amp) and power amp (dynamic)
    static constexpr double kBpre = 300.0;
    double vA = 660, vB = 462, vC = 362, vE = 350, vH = 342, vD = -150, vHV = 310;
    double A0 = 660, B0 = 462, C0 = 362, R49 = 4.7e3, IBpre = 0.0358;
    double IC = 0.0062, IH = 0.0078, Iplates = 0.144, Icf = 0.0045, I0A = 0.188, I0E = 0.21;
    double vr1 = 0.5, vr2 = 0.5;

    void build();
    void buildA(); void buildB(); void buildC(); void buildD(); void buildPA();
    void applyRevision();
    void applyValues();
    void controlTick(double dt, bool instant);
    void updateRails(double dt);
    void railsStatic();
    void setBias();
    double step(double vin);
    void warmup();
    std::vector<Circuit*> all() { return {&A, &B, &C, &D, &PA}; }
    void setVar(Circuit& c, int id, double R) { double cur = c.getR(id); if (std::fabs(cur - R) > 2e-3 * cur) c.setR(id, R); }

    // Pop-free switches: each switch contact is a resistor that glides between "open" and
    // "closed" over kSwGlide instead of in one sample: a logarithmic sweep from the open value
    // down to 0.1 Ω, then the exact closed value. (Starting the sweep below the open value, a
    // jump of 1 GΩ to 300 MΩ was enough to ring the trapezoidal integration: a tick.)
    static constexpr double kSwGlide = 0.060;
    struct SwR { Circuit* c; int id; double Ron, Roff, g; };
    std::vector<SwR> sws;
    double swStep = 1.0; bool swInstant = true;
    int addSw(Circuit& c, int a, int b, double Ron, double Roff, bool on) {
        sws.push_back({&c, c.addR(a, b, on ? Ron : Roff), Ron, Roff, on ? 1.0 : 0.0});
        return (int) sws.size() - 1;
    }
    void sw(int k, bool on) {
        auto& w = sws[(size_t) k];
        const double t = on ? 1.0 : 0.0;
        w.g = swInstant ? t : w.g + std::clamp(t - w.g, -swStep, swStep);
        double R;
        if (w.g >= 1.0) R = w.Ron;
        else if (w.g <= 0.0) R = w.Roff;
        else {
            const double a = std::log10(std::max(w.Ron, 0.1)), b = std::log10(w.Roff);
            R = std::pow(10.0, a + (1.0 - w.g) * (b - a));
        }
        setVar(*w.c, w.id, R);
    }
    // input jacks: the signal moves between jacks along a kSwGlide ramp (an unused jack: 0 V)
    double gIn[4] = {0, 1, 0, 0}, gInStep = 1.0;
};

//============================================================================
inline void SeventyAmp::build() {
    buildA(); buildB(); buildC(); buildD(); buildPA();
    for (auto* c : all()) c->finalize();
}

constexpr double kAXgp = 1.7e-12, kAXgk = 1.6e-12, kAUgp = 1.5e-12, kAUgk = 1.6e-12;
// input capacitance of V3b (gain ≈ 35 with its local feedback): Cgk + Cgp·(1 + A) + wiring
constexpr double kCinV3b = 65e-12;

// Bass/treble network, P.E.C. 250762-1 (both channels). Drawing 591719 prints its parts:
// input -220K- bass 1M A (top); .001 top–wiper, .01 wiper–bottom; bottom -22K- ground;
// bass wiper -R26 120K- output; input -.00047- treble 1M A -.0047- ground; treble wiper =
// output. (The 1972 redraw shows 47 pF / 470 pF: a factor-10 misreading, see notes.)
struct PecIds { int bU, bL, tU, tL; };
inline PecIds addPEC(Circuit& c, int in, int out) {
    PecIds p;
    int t = c.addNode(), bw = c.addNode(), bb = c.addNode(), u = c.addNode(), v = c.addNode();
    c.addR(in, t, 220e3); c.addR(bb, 0, 22e3);
    p.bU = c.addR(t, bw, 500e3); p.bL = c.addR(bw, bb, 500e3);
    c.addC(t, bw, 0.001e-6); c.addC(bw, bb, 0.01e-6);
    c.addR(bw, out, 120e3);
    c.addC(in, u, 470e-12); c.addC(v, 0, 4700e-12);
    p.tU = c.addR(u, out, 500e3); p.tL = c.addR(out, v, 500e3);
    return p;
}

// ------------------------------------------- block A: channel 1 front end
inline void SeventyAmp::buildA() {
    auto& c = A;
    int sb = c.addNode(), sn = c.addNode(), nB = c.addNode();
    uA_b = c.addVsrc(sb, 0); uA_n = c.addVsrc(sn, 0); uA_B = c.addVsrc(nB, 0);
    // inputs: J1 Bright -R1 100K ‖ C1 .0047-, J2 Normal -R2 47K-; R4 5.6M grid resistor.
    // An unused J2 shorts its tip to ground (source 0 V); an unused J1 is open.
    int jb = c.addNode(), g1 = c.addNode();
    rA_jb = addSw(c, sb, jb, 1e-3, 1e9, false);
    c.addR(jb, g1, 100e3); c.addC(jb, g1, 0.0047e-6);
    c.addR(sn, g1, 47e3); c.addR(g1, 0, 5.6e6);
    // V1a: R3 220K plate, R5 3K3 cathode (unbypassed); V1b cathode follower (grid DC-coupled
    // to V1a's plate), R6 cathode resistor (47K early / 220K late)
    int p1 = c.addNode(), k1 = c.addNode(), cf = c.addNode();
    c.addR(nB, p1, 220e3); c.addR(k1, 0, 3.3e3);
    rA_R6 = c.addR(cf, 0, 47e3);
    c.addC(g1, p1, kAXgp + 0.3e-12); c.addC(g1, k1, kAXgk); c.addC(g1, 0, 1e-12);
    // C2 0.1 -> Bass Select (SW1): R8/R9 150K + C3 .002 to ground (T), C4/C5 .002 + R10 820K /
    // R11 68K. Bass Cut: C4–C5 high-pass; Off: direct; Ultra Low: twin-T (R10 shorted).
    int X = c.addNode(), P = c.addNode(), Q = c.addNode(), Y = c.addNode(), Z = c.addNode(), V = c.addNode();
    c.addC(cf, X, 0.1e-6);
    c.addR(X, P, 150e3); c.addR(P, Q, 150e3); c.addC(P, 0, 0.002e-6);
    c.addC(X, Y, 0.002e-6); c.addC(Y, V, 0.002e-6); c.addR(Y, Z, 820e3); c.addR(Z, 0, 68e3);
    rA_sXV = addSw(c, X, V, 1e-3, 1e9, true); rA_sVQ = addSw(c, V, Q, 1e-3, 1e9, false);
    rA_sVY = addSw(c, V, Y, 1e-3, 1e9, true); rA_sYZ = addSw(c, Y, Z, 1e-3, 1e9, false);
    // In Bass Cut, X has no DC path (C2 and C4 only): it would hold whatever charge it had and
    // step into the volume pot when switched back (a pop). A 22M bleed, in Bass Cut only,
    // keeps it at 0 V (C2 0.1 µF x 22M: 0.07 Hz, no audible effect).
    rA_sXg = addSw(c, X, 0, 22e6, 1e12, false);
    // Volume 1: VR1 1M linear; Ultra Hi (SW2): C6 500 pF top -> wiper
    int w = c.addNode(), uh = c.addNode();
    rA_vU = c.addR(V, w, 500e3); rA_vL = c.addR(w, 0, 500e3);
    c.addC(uh, w, 500e-12); rA_uh = addSw(c, V, uh, 1e-3, 1e9, false);
    // V3a: R24 47K plate, R25 cathode (1K5 early / 4K7 late, unbypassed); C7 0.1 -> P.E.C.
    int p3 = c.addNode(), k3 = c.addNode(), pin = c.addNode(), o = c.addNode();
    c.addR(nB, p3, 47e3); rA_R25 = c.addR(k3, 0, 1.5e3);
    c.addC(w, p3, kAUgp + 0.3e-12); c.addC(w, k3, kAUgk); c.addC(w, 0, 1e-12);
    c.addC(p3, pin, 0.1e-6);
    auto pe = addPEC(c, pin, o);
    rA_bU = pe.bU; rA_bL = pe.bL; rA_tU = pe.tU; rA_tL = pe.tL;
    // the next block's input at the network output: C14 .01 into V3b (R27 1M) + its capacitance
    int g3b = c.addNode(); c.addC(o, g3b, 0.01e-6); c.addR(g3b, 0, 1e6); c.addC(o, 0, kCinV3b);
    tA1a = std::make_unique<Triode>(p1, g1, k1, true); tA1a->P = k12AX7(); c.addDevice(tA1a.get());
    tA1b = std::make_unique<Triode>(nB, p1, cf, true); tA1b->P = k12AU7(); c.addDevice(tA1b.get());
    tA3a = std::make_unique<Triode>(p3, w, k3, true); tA3a->P = k12AU7(); c.addDevice(tA3a.get());
    gA3b = std::make_unique<GridDiode>(g3b); c.addDevice(gA3b.get());
    oA_o = c.addOutput(o); oA_1p = c.addOutput(p1, false); oA_1k = c.addOutput(k1, false); oA_cf = c.addOutput(cf, false);
    oA_3p = c.addOutput(p3, false); oA_3k = c.addOutput(k3, false);
}

// ------------------------------------- block B: V3b, V4a, V4b and the midrange
inline void SeventyAmp::buildB() {
    auto& c = B;
    int o = c.addNode(), nB = c.addNode();
    uB_o = c.addVsrc(o, 0); uB_B = c.addVsrc(nB, 0);
    // V3b (12AX7 half): C14 .01, R27 1M to the R29/R30 junction, R28 220K plate,
    // cathode R29 560 + R30 7K5
    int g = c.addNode(), p3 = c.addNode(), k3 = c.addNode(), j3 = c.addNode();
    c.addC(o, g, 0.01e-6); c.addR(g, j3, 1e6);
    c.addR(nB, p3, 220e3); c.addR(k3, j3, 560.0); c.addR(j3, 0, 7.5e3);
    c.addC(g, p3, kAXgp + 0.3e-12); c.addC(g, k3, kAXgk);
    // V4a: C15 .01, R31 1M, R32 470K plate, R33 3K3 cathode; V4b cathode follower
    // (DC-coupled), R37 47K + R36 6K8; R35 56K from V4b's cathode back to V3b's cathode
    int g4 = c.addNode(), p4 = c.addNode(), k4 = c.addNode(), cf = c.addNode(), n4 = c.addNode();
    c.addC(p3, g4, 0.01e-6); c.addR(g4, 0, 1e6);
    c.addR(nB, p4, 470e3); c.addR(k4, 0, 3.3e3);
    c.addR(cf, n4, 47e3); c.addR(n4, 0, 6.8e3);
    c.addR(cf, k3, 56e3);
    c.addC(g4, p4, kAXgp + 0.3e-12); c.addC(g4, k4, kAXgk); c.addC(g4, 0, 1e-12);
    // midrange: V3b cathode -C16 .68- R34 470 - VR7 50K lin - R39 620 -C19 .68- V4b output
    // node (R37/R36), R38 220K from the pot's V4b end to ground; wiper -> tap 4 of the
    // toroid L1; SW5 grounds tap 1 (full winding), or tap 2 via C18 .15 (R41 220K), or
    // tap 3 via C17 .033 (R40 220K). One switched leg: L (tap) + DCR, then C ‖ R to ground.
    int c16 = c.addNode(), mL = c.addNode(), mw = c.addNode(), mR = c.addNode(), c19 = c.addNode();
    c.addC(k3, c16, 0.68e-6); c.addR(c16, mL, 470.0);
    rB_mU = c.addR(mL, mw, 25e3); rB_mL = c.addR(mw, mR, 25e3);
    c.addR(mR, c19, 620.0); c.addC(c19, n4, 0.68e-6); c.addR(mR, 0, 220e3);
    // One leg per selector position (tap L + DCR, then C ‖ R to ground), each through its
    // switch contact, so the selector can glide between positions without a click.
    static constexpr double kMidC[3] = {10.0, 0.15e-6, 0.033e-6}, kMidL[3] = {0.8, 0.3, 0.1};
    static constexpr double kMidDCR[3] = {120.0, 60.0, 30.0}, kMidPar[3] = {1e9, 220e3, 220e3};
    for (int k = 0; k < 3; ++k) {
        int ms = c.addNode(), ml = c.addNode(), mc = c.addNode();
        rB_msw[k] = addSw(c, mw, ms, 1e-3, 1e9, k == 1);
        c.addL(ms, ml, kMidL[k]); c.addR(ml, mc, kMidDCR[k]);
        c.addC(mc, 0, kMidC[k]); c.addR(mc, 0, kMidPar[k]);
    }
    // the mixer input (next block): C20 0.1 + R42 100K, mix node ≈ AC ground for this load
    int c20 = c.addNode(); c.addC(n4, c20, 0.1e-6); c.addR(c20, 0, 100e3);
    tB3b = std::make_unique<Triode>(p3, g, k3, true); tB3b->P = k12AX7(); c.addDevice(tB3b.get());
    tB4a = std::make_unique<Triode>(p4, g4, k4, true); tB4a->P = k12AX7(); c.addDevice(tB4a.get());
    tB4b = std::make_unique<Triode>(nB, p4, cf, true); tB4b->P = k12AU7(); c.addDevice(tB4b.get());
    oB_n4 = c.addOutput(n4); oB_3k = c.addOutput(k3); oB_3p = c.addOutput(p3, false);
    oB_4p = c.addOutput(p4, false); oB_4k = c.addOutput(k4, false); oB_cf = c.addOutput(cf, false);
}

// ------------------------------------------------------- block C: channel 2
inline void SeventyAmp::buildC() {
    auto& c = C;
    int sb = c.addNode(), sn = c.addNode(), nB = c.addNode();
    uC_b = c.addVsrc(sb, 0); uC_n = c.addVsrc(sn, 0); uC_B = c.addVsrc(nB, 0);
    int jb = c.addNode(), g1 = c.addNode();
    rC_jb = addSw(c, sb, jb, 1e-3, 1e9, false);
    c.addR(jb, g1, 100e3); c.addC(jb, g1, 0.0047e-6);              // R12 100K ‖ C8 .0047 (Bright)
    c.addR(sn, g1, 47e3); c.addR(g1, 0, 5.6e6);                     // R13 47K (Normal), R15 5.6M
    // V2a: R14 220K plate, R16 3K3 cathode
    int p1 = c.addNode(), k1 = c.addNode();
    c.addR(nB, p1, 220e3); c.addR(k1, 0, 3.3e3);
    c.addC(g1, p1, kAXgp + 0.3e-12); c.addC(g1, k1, kAXgk); c.addC(g1, 0, 1e-12);
    // C9 0.1 -> node P; Ultra Lo (SW3): on = P straight to the volume and C10 0.1 + R18 68K to
    // ground (R17 1M keeps C10 discharged); off = P -(R19 10M ‖ C11 .001)- volume
    int P = c.addNode(), c10 = c.addNode(), L = c.addNode(), Vt = c.addNode();
    c.addC(p1, P, 0.1e-6);
    c.addC(P, c10, 0.1e-6); c.addR(c10, L, 68e3); c.addR(L, 0, 1e6);
    c.addR(P, Vt, 10e6); c.addC(P, Vt, 0.001e-6);
    rC_sL = addSw(c, L, 0, 1e-3, 1e9, false); rC_sP = addSw(c, P, Vt, 1e-3, 1e9, false);
    // Volume 2: VR2 1M linear; Ultra Hi (SW4): C12 500 pF top -> wiper
    int w = c.addNode(), uh = c.addNode();
    rC_vU = c.addR(Vt, w, 500e3); rC_vL = c.addR(w, 0, 500e3);
    c.addC(uh, w, 500e-12); rC_uh = addSw(c, Vt, uh, 1e-3, 1e9, false);
    // V2b: R20 100K plate, R21 3K3 cathode; C13 0.1 -> P.E.C. -> R23 100K to the mixer
    int p2 = c.addNode(), k2 = c.addNode(), pin = c.addNode(), o = c.addNode();
    c.addR(nB, p2, 100e3); c.addR(k2, 0, 3.3e3);
    c.addC(w, p2, kAXgp + 0.3e-12); c.addC(w, k2, kAXgk); c.addC(w, 0, 1e-12);
    c.addC(p2, pin, 0.1e-6);
    auto pe = addPEC(c, pin, o);
    rC_bU = pe.bU; rC_bL = pe.bL; rC_tU = pe.tU; rC_tL = pe.tL;
    c.addR(o, 0, 100e3);                                            // R23 into the mix node (≈ AC ground)
    tC2a = std::make_unique<Triode>(p1, g1, k1, true); tC2a->P = k12AX7(); c.addDevice(tC2a.get());
    tC2b = std::make_unique<Triode>(p2, w, k2, true); tC2b->P = k12AX7(); c.addDevice(tC2b.get());
    oC_o = c.addOutput(o); oC_2ap = c.addOutput(p1, false); oC_2ak = c.addOutput(k1, false);
    oC_2bp = c.addOutput(p2, false); oC_2bk = c.addOutput(k2, false);
}

// ------------------------------------- block D: mixer, V5 6C4, output to the power amp
inline void SeventyAmp::buildD() {
    auto& c = D;
    int n4 = c.addNode(), o2 = c.addNode(), nB = c.addNode();
    uD_n4 = c.addVsrc(n4, 0); uD_o2 = c.addVsrc(o2, 0); uD_B = c.addVsrc(nB, 0);
    int c20 = c.addNode(), M = c.addNode(), g = c.addNode(), k = c.addNode(), j = c.addNode(), out = c.addNode(), q = c.addNode(), x = c.addNode();
    c.addC(n4, c20, 0.1e-6); c.addR(c20, M, 100e3);                 // C20, R42
    c.addR(o2, M, 100e3);                                            // R23
    c.addC(M, g, 0.02e-6); c.addR(g, j, 1e6);                       // C21 .02, R43 1M bootstrapped
    c.addR(k, j, 1e3); c.addR(j, 0, 47e3);                          // R44 1K, R45 47K
    c.addC(g, 0, 2e-12);
    c.addC(k, out, 0.1e-6); c.addR(out, 0, 100e3);                  // C22 0.1, R46 100K
    // power amp input: R51 1K, patch jacks, R1 1K, D1/D2 1N456 clamp, R2 470K
    c.addR(out, q, 1e3); c.addR(q, x, 1e3); c.addR(x, 0, 470e3);
    tD5 = std::make_unique<Triode>(nB, g, k, true); tD5->P = k12AU7(); c.addDevice(tD5.get());   // 6C4 = one 12AU7 section
    dIn = std::make_unique<DiodePair>(x, 0); c.addDevice(dIn.get());
    oD_x = c.addOutput(x); oD_k5 = c.addOutput(k, false);
}

// ------------------------------------------------------- speaker loads
// Ampeg SVT enclosure: per the SVT drawings, eight 32 Ω 10" speakers all in parallel (4 Ω)
// in two sealed 4x10 compartments (48" x 26" x 16"). Electrical analogue of a closed box:
//   Re ─ Le ─ (L2 || R2) ─ (Res || Lces || Ces).
// No published data for the original 32 Ω CTS drivers: mechanical data of a 10" bass driver
// of the type used in these cabinets (Eminence Legend BP102: fs 35 Hz, Mms 38 g, Sd 335 cm²,
// Qms 5.4, Bl 10 T·m at Re 5.6 Ω), impedance-scaled to 32 Ω; ≈ 30 L per driver -> closed-box
// resonance ≈ 70 Hz. Eight 32 Ω in parallel = one 8 Ω driver's impedance / 2.
struct SpeakerLoad { double Re, Le, L2, R2, Res, Lces, Ces; };
inline SpeakerLoad ampeg8x10() {
    const double rho_c2 = 1.42e5, Sd = 0.0335, Bl2 = 10.0 * 10.0, Mms0 = 0.038, fs = 35.0, Qmc = 4.0;
    const double Cms = 1.0 / (std::pow(2 * kPi * fs, 2) * Mms0);
    const double Mms = Mms0 + 0.003;
    const double Cab = 30.0e-3 / (rho_c2 * Sd * Sd);
    const double Cmt = Cms * Cab / (Cms + Cab);
    const double wc = 1.0 / std::sqrt(Mms * Cmt);
    const double Rms = wc * Mms / Qmc;
    const double sc = 0.5;
    SpeakerLoad L;
    L.Re = 5.6 * sc; L.Le = 0.20e-3 * sc; L.L2 = 0.80e-3 * sc; L.R2 = 10.0 * sc;
    L.Res = Bl2 / Rms * sc; L.Lces = Cmt * Bl2 * sc; L.Ces = Mms / Bl2 / sc;
    return L;
}

// ---------------------------------------------- output stage constants
constexpr double k6550cin = 14e-12, k6550cgp = 0.85e-12, k6550cout = 12e-12;   // GE 6550A
// Output transformer 320825-1 (both drawings; 1970 drawing: replaces 8950004): no winding data.
constexpr double kOT_Rp = 30.0;
constexpr double kOT_Rs = 0.05 * (SeventyAmp::kRaa / 4.0);
constexpr double kOT_Ll1 = 5.0e-3, kOT_Ll2 = 5.0e-3;
constexpr double kOT_Cp = 1.0e-9;
constexpr double kOT_Rc = 100e3;
constexpr double kOT_Rac = 24e3;
constexpr double kOT_Lm = 40.0;
constexpr double kOT_phiS = 12.0;

// ------------------- PA: V1 + drivers + 6550s + OT + load + NFB (one circuit)
// Same circuit in drawings 591720 and 05800 (and the 1970 redraw), apart from the supply
// (see applyRevision) and the 6550 plate stoppers (5.1 / 3.6 / 10 Ω: neglected).
// Coupling caps C1, C3, C4 are 0.1 µF (05800 and the redraw print "0.1"; 591720's "Q1" glyph
// is the same draughtsman's 0.1, as on the preamp drawing).
inline void SeventyAmp::buildPA() {
    auto& c = PA;
    int x = c.addNode(), nC = c.addNode(), nH = c.addNode(), nE = c.addNode(), nD = c.addNode();
    uP_x = c.addVsrc(x, 0); uP_C = c.addVsrc(nC, 0); uP_H = c.addVsrc(nH, 0); uP_E = c.addVsrc(nE, 0); uP_D = c.addVsrc(nD, 0);
    // V1a (12DW7, 12AX7 half): R3 220K from C, R4 2K2 + R5 220 Ω, NFB R46 47K ‖ C7 120 pF
    int p1 = c.addNode(), k1 = c.addNode(), nf = c.addNode(), fbT = c.addNode();
    c.addR(nC, p1, 220e3); c.addR(k1, nf, 2.2e3); c.addR(nf, 0, 220.0);
    c.addR(fbT, nf, 47e3); c.addC(fbT, nf, 120e-12);
    // V1b cathodyne (12AU7 half): C1 0.1, R7 1M, C2 120 pF, R6 15K, R8 1K + R9 10K + VR3
    int gb = c.addNode(), pb = c.addNode(), kb = c.addNode(), kj = c.addNode(), vt = c.addNode();
    c.addC(p1, gb, 0.1e-6); c.addR(gb, kj, 1e6); c.addC(gb, 0, 120e-12);
    c.addR(nC, pb, 15e3); c.addR(kb, kj, 1e3); c.addR(kj, vt, 10e3);
    rP_vr3 = c.addR(vt, 0, kVR3);
    // drivers V2/V3 (12BH7): C3/C4 0.1, R10/R11 470K, R12/R13 1K8, R15/R14 47K from H;
    // C5/C6 .047, R16/R18 + R17/R19 150K; bias D -39K- VR 15K -22K- ground; CF R24/R25 47K to D
    int g2a = c.addNode(), p2a = c.addNode(), k2a = c.addNode(), j2 = c.addNode(), w2 = c.addNode(), t2 = c.addNode(), b2 = c.addNode();
    int g2b = c.addNode(), k2b = c.addNode(), G1 = c.addNode();
    c.addC(pb, g2a, 0.1e-6); c.addR(g2a, 0, 470e3);
    c.addR(k2a, 0, 1.8e3); c.addR(nH, p2a, 47e3);
    c.addC(p2a, j2, 0.047e-6); c.addR(j2, g2b, 150e3); c.addR(j2, w2, 150e3);
    c.addR(nD, t2, 39e3); rP_vr2U = c.addR(t2, w2, 7.5e3); rP_vr2L = c.addR(w2, b2, 7.5e3); c.addR(b2, 0, 22e3);
    c.addR(k2b, nD, 47e3); c.addR(k2b, G1, 47e3 / 3.0);
    int g3a = c.addNode(), p3a = c.addNode(), k3a = c.addNode(), j3 = c.addNode(), w3 = c.addNode(), t3 = c.addNode(), b3 = c.addNode();
    int g3b = c.addNode(), k3b = c.addNode(), G2 = c.addNode();
    c.addC(kj, g3a, 0.1e-6); c.addR(g3a, 0, 470e3);
    c.addR(k3a, 0, 1.8e3); c.addR(nH, p3a, 47e3);
    c.addC(p3a, j3, 0.047e-6); c.addR(j3, g3b, 150e3); c.addR(j3, w3, 150e3);
    c.addR(nD, t3, 39e3); rP_vr1U = c.addR(t3, w3, 7.5e3); rP_vr1L = c.addR(w3, b3, 7.5e3); c.addR(b3, 0, 22e3);
    c.addR(k3b, nD, 47e3); c.addR(k3b, G2, 47e3 / 3.0);
    // output tubes (3 per side): input and g1–plate capacitances
    int P = c.addNode(), pl1 = c.addNode(), pl2 = c.addNode();
    c.addVCVS(pl1, 0, P, 0, -0.5); c.addVCVS(pl2, 0, P, 0, +0.5);
    c.addC(G1, 0, 3 * k6550cin + 8e-12); c.addC(G2, 0, 3 * k6550cin + 8e-12);
    c.addC(G1, pl1, 3 * k6550cgp); c.addC(G2, pl2, 3 * k6550cgp);
    // output transformer
    int P1 = c.addNode(), Mg = c.addNode(), S1 = c.addNode(), N2 = c.addNode();
    c.addC(P, 0, kOT_Cp + 1.5 * k6550cout);
    c.addR(P, P1, kOT_Rp);
    c.addL(P1, Mg, kOT_Ll1); c.addR(P1, Mg, kOT_Rac);
    pp = std::make_unique<PushPullG>(P, G1, G2); pp->tube.P = k6550(); pp->nPar = 3; c.addDevice(pp.get());
    core = std::make_unique<SatCore>(Mg); core->Lm = kOT_Lm; core->phiS = kOT_phiS; c.addDevice(core.get());
    c.addR(Mg, 0, kOT_Rc);
    c.addL(Mg, S1, kOT_Ll2); c.addR(Mg, S1, kOT_Rac); c.addR(S1, N2, kOT_Rs);
    // speaker load on the 4 Ω tap, referred to the primary
    const double n2 = kRaa / 4.0;
    auto sp = ampeg8x10();
    int a1 = c.addNode(), a2 = c.addNode(), a3 = c.addNode();
    rSp_Re = c.addR(N2, a1, sp.Re * n2);
    lSp_Le = c.addL(a1, a2, sp.Le * n2);  rSp_LeS = c.addR(a1, a2, 1e9);
    lSp_L2 = c.addL(a2, a3, sp.L2 * n2);  rSp_R2 = c.addR(a2, a3, sp.R2 * n2);
    rSp_Res = c.addR(a3, 0, sp.Res * n2); lSp_Lces = c.addL(a3, 0, sp.Lces * n2); cSp_Ces = c.addC(a3, 0, sp.Ces / n2);
    c.addVCVS(fbT, 0, N2, 0, fbSign / std::sqrt(n2));
    tP1a = std::make_unique<Triode>(p1, x, k1, false); tP1a->P = k12AX7(); c.addDevice(tP1a.get());
    tP1b = std::make_unique<Triode>(pb, gb, kb, true); tP1b->P = k12AU7(); c.addDevice(tP1b.get());
    tP2a = std::make_unique<Triode>(p2a, g2a, k2a, true); tP2a->P = k12BH7(); c.addDevice(tP2a.get());
    tP2b = std::make_unique<Triode>(nE, g2b, k2b, true); tP2b->P = k12BH7(); c.addDevice(tP2b.get());
    tP3a = std::make_unique<Triode>(p3a, g3a, k3a, true); tP3a->P = k12BH7(); c.addDevice(tP3a.get());
    tP3b = std::make_unique<Triode>(nE, g3b, k3b, true); tP3b->P = k12BH7(); c.addDevice(tP3b.get());
    oP = c.addOutput(P); oN2 = c.addOutput(N2);
    oP_1p = c.addOutput(p1, false); oP_1k = c.addOutput(k1, false); oP_bp = c.addOutput(pb); oP_bk = c.addOutput(kb, false);
    oP_2ap = c.addOutput(p2a); oP_2ak = c.addOutput(k2a, false); oP_2bk = c.addOutput(k2b, false);
    oP_3ap = c.addOutput(p3a); oP_3ak = c.addOutput(k3a, false); oP_3bk = c.addOutput(k3b, false);
    oP_g1a = c.addOutput(G1, false); oP_g1b = c.addOutput(G2, false);
}

//============================================================================
// Revision-dependent parts (set before the warm-up)
inline void SeventyAmp::applyRevision() {
    const bool early = S.revision == 0;
    const auto pre = early ? k12AU7() : k12AX7();           // V1b, V3a, V4b: 12DW7 (12AU7 half) or 12AX7
    tA1b->P = pre; tA3a->P = pre; tB4b->P = pre;
    setVar(A, rA_R6, early ? 47e3 : 220e3);
    setVar(A, rA_R25, early ? 1.5e3 : 4.7e3);
    // supply: 1970 drawing 695 / 485 / 380 V with R49 8K2; 1974 drawing 660 / 462 / 362 V with R49 4K7
    A0 = early ? 695.0 : 660.0; B0 = early ? 485.0 : 462.0; C0 = early ? 380.0 : 362.0; R49 = early ? 8.2e3 : 4.7e3;
}

inline void SeventyAmp::applyValues() {
    double up, lo;
    // inputs: which jack is used (J2/J4 "Normal" grounded when empty, J1/J3 open)
    const bool ch1 = S.input <= 1, bright = (S.input == 0 || S.input == 2);
    sw(rA_jb, ch1 && bright);
    sw(rC_jb, !ch1 && bright);
    // channel 1
    const int bs = std::clamp(S.bassSelect, 0, 2);
    sw(rA_sXV, bs == 1); sw(rA_sVY, bs == 1);
    sw(rA_sVQ, bs == 2); sw(rA_sYZ, bs == 2); sw(rA_sXg, bs == 0);
    potSplit(1e6, taperLin(S.vol1), up, lo); setVar(A, rA_vU, up); setVar(A, rA_vL, lo);
    sw(rA_uh, S.ultraHi1);
    potSplit(1e6, taperAudio(S.bass1), up, lo); setVar(A, rA_bU, up); setVar(A, rA_bL, lo);
    potSplit(1e6, taperAudio(S.treble1), up, lo); setVar(A, rA_tU, up); setVar(A, rA_tL, lo);
    // midrange 50K linear: CW -> wiper toward V3b's cathode (boost)
    potSplit(50e3, taperLin(S.mid1), up, lo); setVar(B, rB_mU, up); setVar(B, rB_mL, lo);
    // SW5: tap 1 (full winding, ≈ 0.8 H, no cap) / tap 2 (≈ 0.3 H) + C18 .15 ‖ R41 / tap 3
    // (≈ 0.1 H) + C17 .033 ‖ R40. Tap inductances and DCR: estimated (same family as the
    // V4/V9 inductors). In this circuit the three positions centre at ≈ 210 / 820 / 2860 Hz,
    // i.e. the 220 / 800 / 3000 Hz still used on Ampeg's SVT selector.
    // (the legs are built in buildB)
    const int mf = std::clamp(S.midFreq, 0, 2);
    for (int k = 0; k < 3; ++k) sw(rB_msw[k], k == mf);
    // channel 2
    sw(rC_sL, S.ultraLo2); sw(rC_sP, S.ultraLo2);
    potSplit(1e6, taperLin(S.vol2), up, lo); setVar(C, rC_vU, up); setVar(C, rC_vL, lo);
    sw(rC_uh, S.ultraHi2);
    potSplit(1e6, taperAudio(S.bass2), up, lo); setVar(C, rC_bU, up); setVar(C, rC_bL, lo);
    potSplit(1e6, taperAudio(S.treble2), up, lo); setVar(C, rC_tU, up); setVar(C, rC_tL, lo);
    // bias pots
    potSplit(15e3, vr2, up, lo); setVar(PA, rP_vr2U, up); setVar(PA, rP_vr2L, lo);
    potSplit(15e3, vr1, up, lo); setVar(PA, rP_vr1U, up); setVar(PA, rP_vr1L, lo);
    // speaker load
    const double n2 = kRaa / 4.0;
    if (S.load == 0) {
        setVar(PA, rSp_Re, 4.0 * n2); setVar(PA, rSp_LeS, 1e-3); setVar(PA, rSp_R2, 1e-3); setVar(PA, rSp_Res, 1e-3);
    } else {
        auto sp = ampeg8x10();
        setVar(PA, rSp_Re, sp.Re * n2); setVar(PA, rSp_LeS, 1e9); setVar(PA, rSp_R2, sp.R2 * n2); setVar(PA, rSp_Res, sp.Res * n2);
    }
}

inline void SeventyAmp::controlTick(double dt, bool instant) {
    const double k = instant ? 1.0 : 1.0 - std::exp(-dt / 0.025);
    auto sm = [&](double& c, double t) { c += (t - c) * k; };
    sm(S.vol1, Tg.vol1); sm(S.bass1, Tg.bass1); sm(S.mid1, Tg.mid1); sm(S.treble1, Tg.treble1);
    sm(S.vol2, Tg.vol2); sm(S.bass2, Tg.bass2); sm(S.treble2, Tg.treble2); sm(S.sag, Tg.sag);
    S.input = Tg.input; S.midFreq = Tg.midFreq; S.bassSelect = Tg.bassSelect; S.ultraHi1 = Tg.ultraHi1;
    S.ultraLo2 = Tg.ultraLo2; S.ultraHi2 = Tg.ultraHi2; S.load = Tg.load;
    // (revision only changes in warmup())
    swInstant = instant; swStep = dt / kSwGlide;
    applyValues();
}

//============================================================================
// Power supply: LV full-wave -> E (350 V, C9A 100 µF); HV bridge stacked on E -> A
// (C10 + C12A in series), so the plate current also loads E; B = A -R49- (C11 30 µF),
// C = B -R50 15K- (C12B 40 µF), H = E -R52 1K- (C9B 40 µF), D = -150 V.
constexpr double kReqHV = 30.0, kReqE = 20.0;
inline void SeventyAmp::railsStatic() {
    vA = A0; vE = 350; vHV = A0 - 350.0; vB = B0; vC = C0; vH = 342; vD = -150;
}
inline void SeventyAmp::updateRails(double dt) {
    if (debugStaticRails) { railsStatic(); return; }
    const double k = std::clamp(S.sag, 0.0, 2.0);
    const double rHV = std::max(kReqHV * k, 1.0), rE = std::max(kReqE * k, 1.0);
    const double VpkHV = (A0 - 350.0) + I0A * rHV, VpkE = 350.0 + I0E * rE;
    const double IA = Iplates + IC + IBpre + 0.0015;
    const double IE = IA + 6.0 * Ig2tube + IH + Icf;
    vHV += dt / 50e-6 * (std::max(0.0, VpkHV - vHV) / rHV - IA);
    vE  += dt / 100e-6 * (std::max(0.0, VpkE - vE) / rE - IE);
    vA = vE + vHV;
    vB += (vA - R49 * (IC + IBpre) - vB) * (1.0 - std::exp(-dt / (R49 * 30e-6)));
    vC += (vB - 15e3 * IC - vC) * (1.0 - std::exp(-dt / (15e3 * 40e-6)));
    vH += (vE - 1e3 * IH - vH) * (1.0 - std::exp(-dt / (1e3 * 40e-6)));
    vD = -150.0;
}

// Bias per the calibration procedure: 0.072 V across each bank's 1 Ω = 24 mA per 6550.
inline void SeventyAmp::setBias() {
    auto bis = [](auto f, double lo, double hi) { for (int i = 0; i < 80; ++i) { double m = 0.5 * (lo + hi); (f(m) > 0 ? hi : lo) = m; } return 0.5 * (lo + hi); };
    const double vg2 = vE - 0.7 - 22.0 * 0.0015;
    Pentode t; t.P = k6550();
    const double vg1 = bis([&](double v) { double I, d; t.plate(v, vg2, vA - 0.144 * kOT_Rp / 2.0, I, d); return I - 0.024; }, -150.0, 0.0);
    const double Icf0 = (vg1 - vD) / 47e3;
    const double vpk = vE - vg1;
    const double vgk = bis([&](double v) { double I, a, b; Triode::plate(k12BH7(), vpk, v, I, a, b); return I - Icf0; }, -100.0, 5.0);
    const double vw = vg1 + vgk;
    const double vTop = vD * (1.0 - 39.0 / 76.0), vBot = vD * (22.0 / 76.0);
    vr1 = vr2 = std::clamp((vw - vBot) / (vTop - vBot), 0.0, 1.0);
}

//============================================================================
inline double SeventyAmp::step(double vin) {
    // jacks: the used jack gets the signal; an empty Normal jack is grounded (0 V source).
    // Changing jacks moves the signal along a kSwGlide ramp.
    for (int j = 0; j < 4; ++j) { const double t = j == S.input ? 1.0 : 0.0; gIn[j] += std::clamp(t - gIn[j], -gInStep, gInStep); }
    A.setInput(uA_b, gIn[0] * vin); A.setInput(uA_n, gIn[1] * vin); A.setInput(uA_B, kBpre);
    gA3b->vref = kV3b;
    A.process();
    B.setInput(uB_o, A.out(oA_o)); B.setInput(uB_B, kBpre); B.process();
    kV3b = B.out(oB_3k);
    C.setInput(uC_b, gIn[2] * vin); C.setInput(uC_n, gIn[3] * vin); C.setInput(uC_B, kBpre);
    C.process();
    D.setInput(uD_n4, B.out(oB_n4)); D.setInput(uD_o2, C.out(oC_o)); D.setInput(uD_B, kBpre); D.process();
    // power amp
    const double x = powerAmpTest ? vin : D.out(oD_x);
    PA.setInput(uP_x, x); PA.setInput(uP_C, vC); PA.setInput(uP_H, vH); PA.setInput(uP_E, vE); PA.setInput(uP_D, vD);
    pp->vA = vA;
    {   // screens: E - diode - 22 Ω per tube, current from the previous sample
        double ig2a = pp->tube.screen(pp->vg1a, pp->vg2a, vA - 0.5 * vPrim);
        double ig2b = pp->tube.screen(pp->vg1b, pp->vg2b, vA + 0.5 * vPrim);
        pp->vg2a = vE - 0.7 - 22.0 * ig2a; pp->vg2b = vE - 0.7 - 22.0 * ig2b;
        Ig2tube = 0.5 * (ig2a + ig2b);
    }
    PA.process();
    vPrim = PA.out(oP);
    Iplates = pp->I1 + pp->I2;
    IC = (vC - PA.out(oP_1p)) / 220e3 + (vC - PA.out(oP_bp)) / 15e3;
    IH = (vH - PA.out(oP_2ap)) / 47e3 + (vH - PA.out(oP_3ap)) / 47e3;
    Icf = (PA.out(oP_2bk) - vD) / 47e3 + (PA.out(oP_3bk) - vD) / 47e3;
    return dcOut.hp(PA.out(oN2) / std::sqrt(kRaa / 4.0));
}

//============================================================================
inline void SeventyAmp::warmup() {
    S = Tg; initialised = true;
    for (int j = 0; j < 4; ++j) gIn[j] = j == S.input ? 1.0 : 0.0;
    gInStep = 1.0 / (kSwGlide * fsOS);
    for (auto* c : all()) c->allOutputs = true;
    applyRevision();
    railsStatic();
    IBpre = (A0 - B0) / R49 - 0.0062;                 // preamp etc. on B (R49 drop minus the PI's C branch)
    setBias();
    controlTick(0.0, true);
    static constexpr double kStages[][2] = { {1.0, 40}, {0.1, 40}, {0.01, 60}, {2e-3, 150}, {5e-4, 200} };
    for (auto* c : all()) { c->resetStates(); c->setTimeStep(kStages[0][0], false); c->rebuild(); }
    vPrim = 0;
    const bool dbgStaticSave = debugStaticRails;
    for (int st = 0; st < 5; ++st) {
        const double dt = kStages[st][0];
        if (st > 0) for (auto* c : all()) c->switchMethod(dt, false);
        const int sub = std::max(1, (int) std::ceil(dt / 2e-4));
        if (st == 3) { I0A = Iplates + IC + IBpre + 0.0015; I0E = I0A + 6.0 * Ig2tube + IH + Icf; }
        debugStaticRails = st < 3 || dbgStaticSave;
        for (int n = 0; n < (int) kStages[st][1]; ++n) {
            for (int k = 0; k < sub; ++k) updateRails(dt / sub);
            step(0.0);
        }
    }
    debugStaticRails = dbgStaticSave;
    for (auto* c : all()) c->switchMethod(1.0 / fsOS, true);
    dcOut.reset(0.0);
    for (int n = 0; n < 8192; ++n) { updateRails(1.0 / fsOS); step(0.0); }
    dcOut.reset(0.0);
    for (auto* c : all()) c->allOutputs = diag;
    ctrlCount = kCtrl;
}

inline SeventyAmp::OpPoint SeventyAmp::opPoint() const {
    OpPoint o{};
    o.a1p = A.out(oA_1p); o.a1k = A.out(oA_1k); o.a1cf = A.out(oA_cf); o.a3p = A.out(oA_3p); o.a3k = A.out(oA_3k);
    o.b3p = B.out(oB_3p); o.b3k = B.out(oB_3k); o.b4p = B.out(oB_4p); o.b4k = B.out(oB_4k); o.b4cf = B.out(oB_cf);
    o.c2ap = C.out(oC_2ap); o.c2ak = C.out(oC_2ak); o.c2bp = C.out(oC_2bp); o.c2bk = C.out(oC_2bk);
    o.d5k = D.out(oD_k5); o.x = D.out(oD_x);
    o.p1p = PA.out(oP_1p); o.p1k = PA.out(oP_1k); o.pbp = PA.out(oP_bp); o.pbk = PA.out(oP_bk);
    o.p2ap = PA.out(oP_2ap); o.p2ak = PA.out(oP_2ak); o.p2bk = PA.out(oP_2bk);
    o.p3ap = PA.out(oP_3ap); o.p3ak = PA.out(oP_3ak); o.p3bk = PA.out(oP_3bk);
    o.g1a = PA.out(oP_g1a); o.g1b = PA.out(oP_g1b);
    o.vA = vA; o.vB = vB; o.vC = vC; o.vE = vE; o.vH = vH; o.vD = vD;
    o.Iplate = pp->I1 + pp->I2; o.Ig2 = Ig2tube; o.vr1 = vr1; o.vr2 = vr2;
    return o;
}
inline int SeventyAmp::newtonFailures() const {
    int n = 0; for (auto* c : const_cast<SeventyAmp*>(this)->all()) n += c->newtonFailures; return n;
}

} // namespace tov
