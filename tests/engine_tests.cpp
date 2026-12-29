/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PONYHOF) */
/* PONYHOF's engine tests: the engine alone, without JUCE. Each prints its name; a failure prints why and the run
 * ends with exit code 1. */
#include "Engine.h"
#include "Presets.h"
#include <cmath>
#include <cstdio>
#include <string>
#include <vector>
#include <cstdlib>

using namespace f5;

static int fails = 0;
#define CHECK(c, ...)                                                                                                  \
    do {                                                                                                               \
        if (!(c)) {                                                                                                    \
            std::printf("  FAIL %s:%d: ", __FILE__, __LINE__);                                                         \
            std::printf(__VA_ARGS__);                                                                                  \
            std::printf("\n");                                                                                         \
            fails++;                                                                                                   \
        }                                                                                                              \
    } while (0)

static const double SR = 48000.0;

struct Run {
    float peak = 0, rms = 0;
    bool finite = true;
};
static Run render(Engine &e, double sec)
{
    int n = (int)(sec * SR);
    std::vector<float> L((size_t)n), R((size_t)n);
    int done = 0;
    while (done < n) {
        int k = std::min(256, n - done);
        e.render(L.data() + done, R.data() + done, k);
        done += k;
    }
    Run r;
    double s = 0;
    for (int i = 0; i < n; i++) {
        if (!std::isfinite(L[i]) || !std::isfinite(R[i]))
            r.finite = false;
        r.peak = std::max(r.peak, std::max(std::fabs(L[i]), std::fabs(R[i])));
        s += (double)L[i] * L[i];
    }
    r.rms = (float)std::sqrt(s / std::max(1, n));
    return r;
}
static Engine *fresh(const Program &p)
{
    auto *e = new Engine();
    e->prepare(SR);
    e->setProgram(p);
    e->host(false, 0, 120, false);
    return e;
}

int main()
{
    Program init;
    programInit(init);

    std::printf("init sounds, clean, under -3 dBFS\n");
    {
        Engine *e = fresh(init);
        e->noteOn(60, 0.8f);
        Run r = render(*e, 0.5);
        CHECK(r.finite && r.rms > 0.01f, "rms %f", r.rms);
        CHECK(r.peak <= 0.7080f, "peak %f", r.peak);
        e->noteOff(60);
        render(*e, 0.5);
        Run q = render(*e, 0.2);
        CHECK(q.rms < 1e-4f, "after release still %f", q.rms);
        delete e;
    }

    std::printf("release at the maximum (DECAY on): a second after the key, the note still sounds\n");
    {
        Program p = init;
        p.p[P_AE_DEC] = 127;
        p.p[P_DECAY_SW] = 1;
        Engine *e = fresh(p);
        e->noteOn(60, 1.0f);
        render(*e, 0.3);
        e->noteOff(60);
        render(*e, 1.0);
        Run r = render(*e, 0.1);
        CHECK(r.rms > 0.005f, "rms %f", r.rms);
        delete e;
    }

    std::printf("long attack really takes its time\n");
    {
        Program p = init;
        p.p[P_AE_ATT] = 110;                     /* about 3 s */
        Engine *e = fresh(p);
        e->noteOn(60, 1.0f);
        render(*e, 0.3);
        float a1 = e->ampEnv();
        render(*e, 1.0);
        float a2 = e->ampEnv();
        CHECK(a1 < 0.3f && a2 > a1 + 0.1f && a2 < 0.95f, "attack %f -> %f", a1, a2);
        delete e;
    }

    std::printf("POLY: one oscillator a note; a melody over a held bass, the bass stays, the melody's let go fall silent\n");
    {
        Engine *e = fresh(init);
        e->noteOn(36, 0.8f);
        render(*e, 0.1);
        int bass = -1;
        for (int i = 0; i < 4; i++)
            if (e->oscNote(i) == 36)
                bass = i;
        CHECK(bass == 0, "the first note on oscillator %d (the manual: oscillator 1)", bass);
        e->noteOn(72, 0.8f);
        render(*e, 0.1);
        int mel = -1;
        for (int i = 0; i < 4; i++)
            if (e->oscNote(i) == 72 && i != bass)
                mel = i;
        CHECK(mel >= 0, "no oscillator on the melody");
        int playing = 0;
        for (int i = 0; i < 4; i++)
            playing += e->oscGate(i) > 0.5f;
        CHECK(playing == 2, "%d oscillators sound for two notes", playing);
        e->noteOff(72);
        render(*e, 0.15);                        /* (AUTO DAMP's breath: 80 ms) */
        CHECK(mel >= 0 && e->oscGate(mel) < 0.01f, "the melody's oscillator still %f", mel >= 0 ? e->oscGate(mel) : -1.f);
        CHECK(bass >= 0 && e->oscGate(bass) > 0.99f, "the bass went");
        CHECK(e->ampEnv() > 0.5f, "the contour closed with a key still held");
        e->noteOff(36);
        render(*e, 0.01);
        CHECK(bass >= 0 && e->oscGate(bass) > 0.99f, "the last note cut instead of released");
        delete e;
    }

    std::printf("UNISON: two notes, two oscillators each; MONO: all four on the last\n");
    {
        Program p = init;
        p.p[P_MODE] = MD_UNI;
        Engine *e = fresh(p);
        e->noteOn(48, 0.8f);
        e->noteOn(55, 0.8f);
        render(*e, 0.05);
        int a = 0, b = 0;
        for (int i = 0; i < 4; i++) {
            a += e->oscNote(i) == 48;
            b += e->oscNote(i) == 55;
        }
        CHECK(a == 2 && b == 2, "%d and %d", a, b);
        e->noteOn(62, 0.8f);                     /* three notes: one each, one oscillator left out */
        render(*e, 0.05);
        int lit = 0;
        for (int i = 0; i < 4; i++)
            lit += e->oscGate(i) > 0.5f;
        CHECK(lit == 3, "three notes: %d oscillators", lit);
        e->setParam(P_MODE, MD_MONO);
        e->noteOn(60, 0.8f);
        render(*e, 0.05);
        int m = 0;
        for (int i = 0; i < 4; i++)
            m += e->oscNote(i) == 60;
        CHECK(m == 4, "mono: %d on the last note", m);
        delete e;
    }

    std::printf("AUTO DAMP off: a key let go rings on while others play\n");
    {
        Program p = init;
        p.p[P_AUTODAMP] = 0;
        Engine *e = fresh(p);
        e->noteOn(60, 0.8f);
        e->noteOn(64, 0.8f);
        render(*e, 0.05);
        e->noteOff(64);
        render(*e, 0.05);
        int on = 0;
        for (int i = 0; i < 4; i++)
            on += e->oscGate(i) > 0.5f;
        CHECK(on == 2, "%d ringing", on);
        e->noteOn(67, 0.8f);                     /* a new key ends the ringing one (the manual: "until all the keys are */
        render(*e, 0.05);                        /*  released or a new key is pressed") */
        on = 0;
        for (int i = 0; i < 4; i++)
            on += e->oscGate(i) > 0.5f;
        CHECK(on == 2, "%d after a new key (60 and 67; the ringing 64 ended)", on);
        e->noteOff(60);
        e->noteOff(67);
        render(*e, 0.1);
        e->noteOn(62, 0.8f);                     /* (all let go, then one key: it alone, the old ones stay quiet) */
        render(*e, 0.3);
        on = 0;
        for (int i = 0; i < 4; i++)
            on += e->oscGate(i) > 0.5f;
        CHECK(on == 1, "%d sound for one new key after a chord", on);
        delete e;
    }

    std::printf("the oscillator's pitch: 8' at C3 is C3, RANGE and FREQUENCY move it\n");
    {
        Program p = init;
        p.p[P_MODE] = MD_MONO;
        p.p[P_GLIDE_ON] = 0;
        Engine *e = fresh(p);
        e->noteOn(60, 0.8f);
        render(*e, 0.02);
        CHECK(std::fabs(e->oscPitch(0) - 60.0f) < 0.01f, "pitch %f", e->oscPitch(0));
        delete e;
    }

    std::printf("a screaming patch: every feedback, full emphasis, osc 4 as FM, distortion - finite and under -3 dBFS\n");
    {
        Program p = init;
        p.p[P_EMPH] = 127;
        p.p[P_EXT_VOL] = 127;
        p.p[P_EXT_ON] = 1;
        p.p[P_CUTOFF] = 1023;
        p.p[P_DIST] = 127;
        p.p[P_DIST_ON] = 1;
        p.p[P_DIST_LEVEL] = 127;
        p.p[P_OSC_MOD] = 1;
        p.p[P_FMOD] = 1;
        p.p[P_O4_KEY] = 0;
        p.p[P_O4_RANGE] = RG_2;
        p.p[P_NOISE_ON] = 1;
        p.p[P_NOISE_VOL] = 127;
        for (int v : {P_O1_VOL, P_O2_VOL, P_O3_VOL, P_O4_VOL})
            p.p[v] = 127;
        p.p[P_VOLUME] = 127;
        p.p[P_CHO_ON] = 1;
        Engine *e = fresh(p);
        e->modWheel(1.0f);
        for (int n : {36, 60, 67, 84})
            e->noteOn(n, 1.0f);
        Run r = render(*e, 2.0);
        CHECK(r.finite, "broken numbers");
        CHECK(r.peak <= 0.7080f, "peak %f", r.peak);
        delete e;
    }

    std::printf("POLY 4 / 8: full chords stay under the limiter, even with every oscillator at 10\n");
    {
        for (int vc : {VC_POLY4, VC_POLY8}) {
            Program p = init;
            p.p[P_MODE] = MD_POLY;
            p.p[P_VOICES] = (int16_t)vc;
            for (int v : {P_O1_VOL, P_O2_VOL, P_O3_VOL, P_O4_VOL})
                p.p[v] = 127;
            Engine *e = fresh(p);
            render(*e, 0.05);
            for (int n : {36, 48, 55, 60, 64, 67, 71, 74})
                e->noteOn(n, 1.0f);
            render(*e, 0.5);
            Run r = render(*e, 1.0);
            CHECK(r.peak < 0.68f, "voices %d: peak %f, the limiter at work", vc, r.peak);
            delete e;
        }
    }

    std::printf("POLY: a key in the very first block plays all four oscillators\n");
    {
        Program p = init;
        p.p[P_MODE] = MD_POLY;
        p.p[P_VOICES] = VC_POLY4;
        p.p[P_O1_ON] = 0;                        /* (OSC 1 off: what sounds comes from 2-4) */
        Engine *e = fresh(p);
        e->noteOn(60, 0.8f);
        Run r = render(*e, 0.5);
        CHECK(r.rms > 0.01f, "OSC 2-4 silent (rms %f)", r.rms);
        delete e;
    }

    std::printf("the split point by name, C2 by default\n");
    {
        char t[16];
        paramText(P_SPLIT_NOTE, init.p[P_SPLIT_NOTE], t, sizeof t);
        CHECK(std::string(t) == "C2", "default split %s", t);
        paramText(P_SPLIT_NOTE, 61, t, sizeof t);
        CHECK(std::string(t) == "C#3", "61 reads %s", t);
    }

    std::printf("CUTOFF turned in steps (one per block) glides, no staircase, also while striking a key again and again\n");
    {
        Engine *e = fresh(init);
        float last = 0.0f, worst = 0.0f;
        int v = 300;
        for (int blk = 0; blk < 40; blk++) {
            if (blk % 4 == 0)
                e->noteOn(60, 0.8f);
            if (blk % 4 == 2)
                e->noteOff(60);
            v += 20;                              /* (a knob turned: 20 steps a block) */
            e->setParam(P_CUTOFF, v);
            for (int c = 0; c < 1024 / 16; c++) {
                float L[16], R[16];
                e->render(L, R, 16);
                float now = e->cutNow();
                if (blk > 0)
                    worst = std::max(worst, std::fabs(now - last));
                last = now;
            }
        }
        CHECK(worst < 0.02f, "cutoff jumps %.3f octaves at once", worst);
        delete e;
    }

    std::printf("chorus adds no whistle in the highs, at 44.1 / 48 / 96 kHz\n");
    {
        /* (once the bucket clock's held steps and an added hiss made a shrill tone that swept from side to side) */
        for (double rate : {44100.0, 48000.0, 96000.0})
            for (int mode = 0; mode < 4; mode++) {
                Program p = init;
                p.p[P_CHO_ON] = mode > 0;
                p.p[P_CHO1] = mode == 1 || mode == 3;
                p.p[P_CHO2] = mode == 2 || mode == 3;
                auto *e = new Engine();
                e->prepare(rate);
                e->setProgram(p);
                e->host(false, 0, 120, false);
                e->noteOn(48, 0.8f);
                int n = (int)(rate * 2.0), from = (int)rate;
                std::vector<float> L((size_t)n), R((size_t)n);
                for (int d = 0; d < n; d += 256)
                    e->render(L.data() + d, R.data() + d, std::min(256, n - d));
                double k = std::exp(-2.0 * M_PI * 8000.0 / rate), hs[2][4] = {}, xs[2][4] = {}, en = 0;
                for (int i = 0; i < n; i++)
                    for (int c = 0; c < 2; c++) {
                        double y = c ? R[i] : L[i];
                        for (int s = 0; s < 4; s++) {
                            double o = k * (hs[c][s] + y - xs[c][s]);
                            xs[c][s] = y;
                            hs[c][s] = o;
                            y = o;
                        }
                        if (i >= from)
                            en += y * y;
                    }
                static double dry;
                double db = 10.0 * std::log10(en / (n - from) + 1e-30);
                if (mode == 0)
                    dry = db;
                else
                    CHECK(db < dry + 3.0, "%.0f Hz, chorus %d: highs %.1f dB vs dry %.1f dB", rate, mode, db, dry);
                delete e;
            }
    }

    std::printf("the SIGNATURE poly: a single note stays clean, on each oscillator\n");
    {
        /* (dirt: what is left of the note after the same note at a quarter of the mixer's level is taken out) */
        auto one = [&](Program p, int osc, int note) {
            p.p[P_CHO_ON] = p.p[P_VCM] = p.p[P_DRIFT] = 0;
            Engine *e = fresh(p);
            e->rrNext = osc;
            e->noteOn(note, 0.9f);
            std::vector<float> L(48000), R(48000);
            for (int d = 0; d < 48000; d += 48)
                e->render(L.data() + d, R.data() + d, 48);
            delete e;
            return L;
        };
        for (int osc = 0; osc < 4; osc++)
            for (int note : {48, 60, 72}) {
                Program p = FACTORY[1], q = p;
                for (int v : {P_O1_VOL, P_O2_VOL, P_O3_VOL, P_O4_VOL})
                    q.p[v] = (int16_t)(p.p[v] / 4);
                q.p[P_DIST_ON] = 0;
                auto a = one(p, osc, note), b = one(q, osc, note);
                double ab = 0, bb = 0, aa = 0;
                for (size_t i = 200; i < a.size(); i++) {
                    ab += a[i] * b[i];
                    bb += b[i] * b[i];
                    aa += a[i] * a[i];
                }
                double dirt = 10.0 * std::log10((aa - ab * ab / bb) / aa + 1e-12);
                CHECK(dirt < -24.0, "osc %d note %d: dirt only %.0f dB down", osc + 1, note, dirt);
            }
    }

    std::printf("SIGNATURE: poly and pad paraphonic, the bass mono; no shrill highs, chords under the limiter\n");
    for (int k = 1; k <= 3; k++) {
        const Program &p = FACTORY[k];
        CHECK(p.p[P_VOICES] == VC_PARA4 && p.p[P_MODE] == (k == 3 ? MD_MONO : MD_POLY), "%s: mode", p.name);
        Engine *e = fresh(p);
        CHECK(render(*e, 0.5).rms < 1e-4f, "%s sounds by itself", p.name);
        for (int n : {60, 63, 67, 70})
            e->noteOn(n, 1.0f);
        Run r = render(*e, 3.0);
        CHECK(r.peak > 0.15f && r.peak < 0.69f, "%s: peak %f", p.name, r.peak);
        delete e;
    }

    std::printf("the same key struck again (pedal down; a DAW's overlap): every strike sounds, PARA, MONO and POLY\n");
    for (int vc : {VC_PARA4, VC_POLY4, VC_POLY8})
        for (int mode : {MD_MONO, MD_UNI, MD_POLY})
            for (int pedal : {0, 1}) {
                Program p = init;
                p.p[P_MODE] = (int16_t)mode;
                p.p[P_VOICES] = (int16_t)vc;
                p.p[P_AE_SUS] = 0;
                p.p[P_AE_DEC] = 50;
                Engine *e = fresh(p);
                render(*e, 0.05);
                e->sustain(pedal != 0);
                for (int k = 0; k < 4; k++) {
                    if (k && pedal)
                        e->noteOff(60);
                    e->noteOn(60, 0.8f);
                    if (k && !pedal)
                        e->noteOff(60);
                    Run hit = render(*e, 0.05);
                    render(*e, 0.6);
                    Run rest = render(*e, 0.05);
                    CHECK(hit.rms > 0.01f && rest.rms < hit.rms * 0.2f, "voices %d mode %d pedal %d strike %d: %f then %f", vc, mode, pedal,
                          k + 1, hit.rms, rest.rms);
                }
                delete e;
            }

    std::printf("a note-on sent twice with one note-off: the key let go ends the note\n");
    for (int mode : {MD_MONO, MD_UNI, MD_POLY}) {
        Program p = init;
        p.p[P_MODE] = (int16_t)mode;
        Engine *e = fresh(p);
        e->noteOn(60, 0.8f);
        e->noteOn(60, 0.8f);
        Run hit = render(*e, 0.3);
        e->noteOff(60);
        render(*e, 3.0);
        Run r = render(*e, 0.1);
        CHECK(hit.rms > 0.01f && r.rms < 1e-4f, "mode %d: %f then %f", mode, hit.rms, r.rms);
        delete e;
    }

    std::printf("AUTO DAMP off, the pedal and the last key up: nothing hangs\n");
    {
        Program p = init;
        p.p[P_AUTODAMP] = 0;
        Engine *e = fresh(p);
        e->noteOn(60, 0.8f);
        e->noteOn(64, 0.8f);
        render(*e, 0.1);
        e->noteOff(64);
        e->sustain(true);
        e->noteOff(60);
        e->sustain(false);
        render(*e, 0.5);
        Run r = render(*e, 0.1);
        CHECK(r.rms < 1e-4f, "rms %f", r.rms);
        delete e;
    }

    std::printf("a line played legato hands over at once, two notes don't growl on together\n");
    {
        Engine *e = fresh(init);
        e->noteOn(60, 0.8f);
        render(*e, 0.3);
        e->noteOn(62, 0.8f);
        render(*e, 0.03);
        e->noteOff(60);
        render(*e, 0.01);
        int on = 0;
        for (int i = 0; i < 4; i++)
            on += e->oscGate(i) > 0.05f;
        CHECK(on == 1, "%d oscillators sound", on);
        delete e;
    }

    std::printf("ARP switched on with keys held takes them; prepare leaves no key behind\n");
    {
        Engine *e = fresh(init);
        for (int n : {60, 64, 67})
            e->noteOn(n, 0.8f);
        render(*e, 0.1);
        e->setParam(P_ARP_ON, 1);
        render(*e, 0.3);
        int on = 0;
        for (int i = 0; i < 4; i++)
            on += e->oscGate(i) > 0.5f;
        CHECK(on <= 1, "%d oscillators: the chord stands", on);
        e->setParam(P_ARP_ON, 0);
        e->prepare(48000.0);
        render(*e, 0.3);
        CHECK(render(*e, 0.1).rms < 1e-4f, "a note hangs after prepare");
        delete e;
    }

    std::printf("ARP: keys let go while the sequencer plays are gone when it stops\n");
    {
        Program p = init;
        p.p[P_ARP_ON] = 1;
        Engine *e = fresh(p);
        e->noteOn(60, 0.8f);
        render(*e, 0.3);
        e->seqPlay(true);
        render(*e, 0.1);
        e->noteOff(60);
        e->seqPlay(false);
        render(*e, 0.5);
        CHECK(render(*e, 0.5).rms < 1e-4f, "the arp plays on with no key");
        delete e;
    }

    std::printf("knobs, switches and velocities that change in steps make no zipper noise\n");
    {
        auto hf = [](Engine &e, std::vector<float> &v, double sec) {
            (void)v;
            int n = (int)(48000 * sec);
            std::vector<float> L((size_t)n), R((size_t)n);
            for (int d = 0; d < n; d += 256)
                e.render(L.data() + d, R.data() + d, std::min(256, n - d));
            v.insert(v.end(), L.begin(), L.end());
        };
        struct T { int par, a, b; };
        for (T t : {T{P_O1_VOL, 20, 120}, T{P_VOLUME, 30, 120}, T{P_DIST, 0, 110}, T{P_DIST_LEVEL, 20, 120}, T{P_DIST_ON, 0, 1},
                    T{P_FMODE, 0, 1}, T{P_CHO2, 0, 1}}) {
            Program p = init;
            p.p[P_VCM] = p.p[P_DRIFT] = p.p[P_CONTOUR] = 0;
            for (int w : {P_O1_WAVE, P_O2_WAVE, P_O3_WAVE, P_O4_WAVE})
                p.p[w] = WF_TRI;
            p.p[P_CUTOFF] = 450;
            p.p[P_CHO_ON] = t.par == P_CHO2;
            p.p[P_DIST_ON] = t.par == P_DIST || t.par == P_DIST_LEVEL;
            p.p[t.par] = (int16_t)t.a;
            Engine *e = fresh(p);
            e->noteOn(48, 0.9f);
            render(*e, 0.6);
            std::vector<float> v;
            hf(*e, v, 0.05);
            for (int k = 1; k <= 12; k++) {
                e->setParam(t.par, t.a + (t.b - t.a) * k / 12);
                hf(*e, v, 0.0107);
            }
            double c = std::exp(-2.0 * M_PI * 9000.0 / 48000.0), h[4] = {}, x[4] = {}, top = 0;
            for (size_t i = 0; i < v.size(); i++) {
                double y = v[i];
                for (int s = 0; s < 4; s++) {
                    double o = c * (h[s] + y - x[s]);
                    x[s] = y;
                    h[s] = o;
                    y = o;
                }
                if (i > 200)
                    top = std::max(top, std::fabs(y));
            }
            double db = 20.0 * std::log10(top + 1e-12);
            CHECK(db < -85.0, "%s: %.0f dB of steps", PARAMS[t.par].id, db);
            delete e;
        }
    }

    std::printf("MPE: each POLY note bends on its own\n");
    {
        Program p = init;
        p.p[P_VOICES] = VC_POLY4;
        p.p[P_VCM] = p.p[P_DRIFT] = 0;
        auto cross = [&](float b) {
            Engine *e = fresh(p);
            e->setMpe(true);
            e->noteChannel(2);
            e->noteOn(60, 0.8f);
            e->mpeBend(2, b);
            render(*e, 0.2);
            std::vector<float> L(48000), R(48000);
            for (int d = 0; d < 48000; d += 48)
                e->render(L.data() + d, R.data() + d, 48);
            delete e;
            int n = 0;
            float lp = 0, was = 0;
            for (float x : L) {
                lp += (x - lp) * 0.02f;
                n += was <= 0.0f && lp > 0.0f;
                was = lp;
            }
            return n;
        };
        int a = cross(0.0f), b = cross(0.25f);   /* (12 of 48 semitones: an octave) */
        CHECK(b > a * 1.8 && b < a * 2.2, "%d Hz bent to %d", a, b);
    }

    std::printf("emphasis at the top rings by itself (self-oscillation)\n");
    {
        Program p = init;
        p.p[P_EMPH] = 127;
        for (int v : {P_O1_ON, P_O2_ON, P_O3_ON, P_O4_ON})
            p.p[v] = 0;
        p.p[P_CUTOFF] = 600;
        Engine *e = fresh(p);
        e->noteOn(60, 1.0f);
        render(*e, 0.5);
        Run r = render(*e, 0.2);
        CHECK(r.rms > 0.01f, "rms %f", r.rms);
        delete e;
    }

    std::printf("the factory: each program sounds, finite, under -3 dBFS, and no program sounds by itself\n");
    for (int i = 0; i < NFACTORY; i++) {
        Engine *e = fresh(FACTORY[i]);
        Run idle = render(*e, 0.2);
        CHECK(idle.peak < 1e-4f, "%s sounds by itself (%f)", FACTORY[i].name, idle.peak);
        for (int n : {48, 55, 60, 64})
            e->noteOn(n, 0.9f);
        Run r = render(*e, 1.5);
        CHECK(r.finite && r.rms > 0.005f && r.peak <= 0.7080f, "%s: rms %f peak %f", FACTORY[i].name, r.rms, r.peak);
        delete e;
    }

    std::printf("the arpeggiator and the sequencer play\n");
    {
        Program p = init;
        p.p[P_ARP_ON] = 1;
        Engine *e = fresh(p);
        e->noteOn(60, 0.8f);
        e->noteOn(64, 0.8f);
        Run r = render(*e, 1.0);
        CHECK(r.rms > 0.005f, "arp silent");
        delete e;
        Program q = init;
        q.seq.length = 4;
        for (int s = 0; s < 4; s++) {
            q.seq.note[s][0] = (uint8_t)(48 + 2 + s * 3);
            q.seq.vel[s][0] = 100;
        }
        e = fresh(q);
        e->seqPlay(true);
        r = render(*e, 1.0);
        CHECK(r.rms > 0.005f && e->seqPlaying(), "sequencer silent");
        delete e;
    }

    std::printf("the Model D mod: with RESET on, every note starts the same (the same first samples, twice)\n");
    {
        Program p = init;
        p.p[P_MODE] = MD_MONO;
        p.p[P_RST_12] = p.p[P_RST_34] = p.p[P_RST_LFO] = (int16_t)(getenv("NORST") ? 0 : 1);
        p.p[P_DRIFT] = 0;
        p.p[P_VCM] = 0;
        p.p[P_O2_FREQ] = 0; p.p[P_O3_FREQ] = 0; p.p[P_O4_FREQ] = 0;
        Engine *e = fresh(p);
        float a[2][400];
        for (int k = 0; k < 2; k++) {
            float R[400];
            (void)0;
            e->noteOn(48, 1.0f);
            e->render(a[k], R, 400);
            e->noteOff(48);
            render(*e, 0.7 + 656.0 / 48000.0 * k);    /* (a different moment each time: without the reset the phases differ) */
        }
        float d = 0.0f;
        for (int i = 200; i < 400; i++)
            d = std::max(d, std::fabs(a[0][i] - a[1][i]));
        CHECK(d < 0.13f, "the two starts differ by %f (without the reset: about 0.85)", d);   /* (the ladder and the output stage keep a little of the note before: more with the Moog emphasis curve) */
        delete e;
    }

    std::printf("nothing held, nothing playing: silence\n");
    {
        Engine *e = fresh(init);
        Run r = render(*e, 0.5);
        CHECK(r.peak == 0.0f, "peak %f", r.peak);
        delete e;
    }

    std::printf("PARA: the same key struck again quickly stays on its ringing oscillator (no click)\n");
    {
        Program p = init;
        p.p[P_MODE] = MD_POLY;
        p.p[P_DECAY_SW] = 1;                     /* (a long release: the key comes back while it still rings) */
        Engine *e = fresh(p);
        float L[256], R[256];
        int first = -1, moved = 0;
        for (int k = 0; k < 5; k++) {
            e->noteOn(60, 0.8f);
            for (int t = 0; t < 8; t++) e->render(L, R, 256);
            for (int i = 0; i < 4; i++)
                if (e->oscNote(i) == 60 && e->oscGate(i) > 0.5f) {
                    if (first < 0) first = i;
                    moved += i != first;
                }
            e->noteOff(60);
            for (int t = 0; t < 4; t++) e->render(L, R, 256);
        }
        CHECK(first >= 0 && moved == 0, "the key moved to another oscillator %d times", moved);
        delete e;
    }

    std::printf("PARA + AUTO DAMP: a chord let go (keys a few ms apart) rings out whole, not its last key alone\n");
    {
        Program p = init;
        p.p[P_MODE] = MD_POLY;
        p.p[P_AUTODAMP] = 1;
        p.p[P_DECAY_SW] = 1;
        Engine *e = fresh(p);
        for (int n : {59, 65, 71, 73})
            e->noteOn(n, 0.8f);
        render(*e, 0.3);
        for (int n : {59, 65, 71, 73}) {
            e->noteOff(n);
            render(*e, 0.015);
        }
        render(*e, 0.05);
        int on = 0;
        for (int i = 0; i < 4; i++)
            on += e->oscGate(i) > 0.5f;
        CHECK(on == 4, "%d of four ring out", on);
        e->noteOn(60, 0.8f);                     /* (one key held, another let go and kept up: damped as ever) */
        e->noteOn(64, 0.8f);
        render(*e, 0.1);
        e->noteOff(64);
        render(*e, 0.1);
        on = 0;
        for (int i = 0; i < 4; i++)
            on += e->oscGate(i) > 0.5f;
        CHECK(on == 1, "%d sound with one key held", on);
        delete e;
    }

    std::printf("PARA: a single line goes round the four oscillators (keys and arp)\n");
    {
        Engine *e = fresh(init);
        e->setParam(P_MODE, MD_POLY);
        int seen[4] = {0, 0, 0, 0};
        float L[256], R[256];
        for (int k = 0; k < 4; k++) {
            e->noteOn(48 + k * 2, 0.8f);
            for (int t = 0; t < 8; t++) e->render(L, R, 256);
            for (int i = 0; i < 4; i++) if (e->oscNote(i) == 48 + k * 2 && e->oscGate(i) > 0.5f) seen[i]++;
            e->noteOff(48 + k * 2);
            for (int t = 0; t < 8; t++) e->render(L, R, 256);
        }
        CHECK(seen[0] == 1 && seen[1] == 1 && seen[2] == 1 && seen[3] == 1, "single notes: %d %d %d %d (want one each)", seen[0], seen[1], seen[2], seen[3]);
        delete e;
    }
    {
        Engine *e = fresh(init);
        e->setParam(P_MODE, MD_POLY);
        e->setParam(P_ARP_ON, 1);
        e->host(false, 0, 120, false);
        for (int n : {48, 52, 55}) e->noteOn(n, 0.8f);
        bool used[4] = {false, false, false, false};
        float L[256], R[256];
        for (int t = 0; t < 48000 * 2 / 256; t++) {
            e->render(L, R, 256);
            for (int i = 0; i < 4; i++) if (e->oscGate(i) > 0.5f) used[i] = true;
        }
        CHECK(used[0] && used[1] && used[2] && used[3], "arp in PARA: oscillators used %d %d %d %d", used[0], used[1], used[2], used[3]);
        delete e;
    }

    std::printf("LFO SYNC: on the tempo, a quarter note at 120 BPM is 2 Hz\n");
    {
        Engine *e = fresh(init);
        e->setParam(P_LFO_SYNC, 1);
        e->setParam(P_LFO_RATE, 4 * 128 / NLFOSYNC + 1);   /* (1/4) */
        e->host(false, 0, 120, false);
        e->setParam(P_BPM, 120);
        int wraps = 0; float last = -1.0f;
        float L[64], R[64];
        for (int i = 0; i < 48000 / 64; i++) {
            e->render(L, R, 64);
            float ph = e->lfoPhase();
            if (last >= 0.0f && ph < last - 0.5f) wraps++;
            last = ph;
        }
        CHECK(wraps >= 1 && wraps <= 3, "%d cycles in a second, not 2", wraps);
        delete e;
    }

    std::printf("LOW SPLIT: under C2 (the default) oscillator 4 alone, a mono bass; above, oscillators 1-3 the chord\n");
    {
        Engine *e = fresh(init);
        e->setParam(P_SPLIT_ON, 1);
        e->setParam(P_O4_KEY, 1);
        e->noteOn(36, 0.8f);
        e->noteOn(64, 0.8f); e->noteOn(67, 0.8f); e->noteOn(71, 0.8f);
        render(*e, 0.1);
        CHECK(e->oscNote(3) == 36 && e->oscGate(3) > 0.5f, "oscillator 4 plays %d, not the bass", e->oscNote(3));
        int up = 0;
        for (int i = 0; i < 3; i++)
            up += e->oscNote(i) >= 64 && e->oscGate(i) > 0.5f;
        CHECK(up == 3, "%d of three upper notes sound", up);
        e->noteOn(40, 0.8f);
        render(*e, 0.05);
        CHECK(e->oscNote(3) == 40, "the bass is mono, last key: oscillator 4 plays %d", e->oscNote(3));
        CHECK(e->oscNote(0) >= 64 && e->oscNote(1) >= 64 && e->oscNote(2) >= 64, "a low key took an upper oscillator");
        {   /* (and it sounds: the contours open with the split on too) */
            Run rs = render(*e, 0.1);
            CHECK(rs.peak > 0.01f, "LOW SPLIT on: silent (peak %f)", rs.peak);
        }
        e->noteOff(36); e->noteOff(40);
        render(*e, 0.15);                        /* (AUTO DAMP's breath: 80 ms) */
        CHECK(e->oscGate(3) < 0.01f, "the bass rang on with its keys up");
        delete e;
    }
    std::printf("LOW SPLIT with AUTO DAMP: a chord let go without the bass rings out whole\n");
    {
        Program p = init;
        p.p[P_SPLIT_ON] = 1;
        p.p[P_AUTODAMP] = 1;
        p.p[P_DECAY_SW] = 1;
        Engine *e = fresh(p);
        for (int n : {64, 67, 71})
            e->noteOn(n, 0.8f);
        render(*e, 0.2);
        for (int n : {64, 67, 71}) {
            e->noteOff(n);
            render(*e, 0.01);
        }
        render(*e, 0.1);
        int on = 0;
        for (int i = 0; i < 3; i++)
            on += e->oscGate(i) > 0.5f;
        CHECK(on == 3, "%d of three ring out", on);
        delete e;
    }
    std::printf("LOW SPLIT in POLY 4 / 8: a mono bass under the split, the chords over it\n");
    {
        for (int vc : {VC_POLY4, VC_POLY8}) {
            Program p = init;
            p.p[P_MODE] = MD_POLY;
            p.p[P_VOICES] = (int16_t)vc;
            p.p[P_SPLIT_ON] = 1;
            Engine *e = fresh(p);
            render(*e, 0.05);
            e->noteOn(36, 0.8f);
            render(*e, 0.3);
            Run bass = render(*e, 0.2);
            CHECK(bass.rms > 0.005f, "voices %d: the bass is silent", vc);
            e->noteOff(36);
            render(*e, 0.5);
            Run gone = render(*e, 0.2);
            CHECK(gone.rms < bass.rms * 0.1f, "voices %d: the bass rang on", vc);
            delete e;
        }
    }
    std::printf("LFO 1 and 2: each to its destination, every shape finite and in range\n");
    {
        Engine *e = fresh(init);
        for (int sh = 0; sh < NLFOSHAPE; sh++)
            for (int d = 0; d < NLFODEST; d++) {
                e->setParam(P_LFO_SHAPE, sh); e->setParam(P_LFO2_SHAPE, (sh + 3) % NLFOSHAPE);
                e->setParam(P_LFO_DEST, d); e->setParam(P_LFO2_DEST, (d + 2) % NLFODEST);
                e->setParam(P_LFO_AMT, 63); e->setParam(P_LFO2_AMT, -64);
                e->setParam(P_LFO_RATE, 110); e->setParam(P_LFO2_RATE, 90);
                e->noteOn(60, 0.9f);
                Run rr = render(*e, 0.05);
                float pk = rr.finite ? rr.peak : NAN;
                e->noteOff(60);
                CHECK(std::isfinite(pk) && pk <= 0.7080f, "shape %d dest %d: peak %f", sh, d, pk);
            }
        delete e;
    }
    std::printf("POLY 4 / POLY 8: a whole voice a note, the oldest gives way; back to paraphonic cleanly\n");
    {
        Engine *e = fresh(init);
        e->setParam(P_VOICES, VC_POLY8);
        render(*e, 0.01);
        for (int i = 0; i < 8; i++)
            e->noteOn(48 + i * 3, 0.8f);
        Run r8 = render(*e, 0.2);
        CHECK(e->voicesSounding() == 8, "%d of 8 voices sound", e->voicesSounding());
        CHECK(r8.finite && r8.peak <= 0.7080f && r8.peak > 0.01f, "poly 8 peak %f", r8.peak);
        e->setParam(P_VOICES, VC_POLY4);
        render(*e, 0.05);
        CHECK(e->voicesSounding() <= 4, "poly 4 plays %d voices", e->voicesSounding());
        e->noteOn(90, 0.8f);
        render(*e, 0.05);
        CHECK(e->voicesSounding() == 4, "a ninth key: %d voices", e->voicesSounding());
        for (int i = 0; i < 8; i++)
            e->noteOff(48 + i * 3);
        e->noteOff(90);
        e->setParam(P_VOICES, VC_PARA4);
        Run rs = render(*e, 3.0);
        rs = render(*e, 0.2);
        CHECK(rs.peak < 1e-4f, "after the switch back, still sounding %f", rs.peak);
        delete e;
    }
    std::printf("the warm-up: cold at the start, in tune after about 30 s\n");
    {
        Engine *e = fresh(init);
        e->startWarmUp();
        render(*e, 1.0);
        CHECK(e->warmUp() > 0.9f, "the warm-up gone after a second (%f)", e->warmUp());
        render(*e, 30.0);
        CHECK(e->warmUp() == 0.0f, "still warming after 31 s (%f)", e->warmUp());
        delete e;
    }
    std::printf("TRIGGER: SINGLE is legato in MONO, MULTI strikes again, RESET from zero, in every mode without a jump\n");
    {
        auto play = [&](int mode, int vc, int tr, float &before, float &low, float &after) {
            Program p = init;
            p.p[P_MODE] = (int16_t)mode;
            p.p[P_VOICES] = (int16_t)vc;
            p.p[P_TRIGGER] = (int16_t)tr;
            p.p[P_AE_DEC] = 40;
            p.p[P_AE_SUS] = 40;
            Engine *e = fresh(p);
            e->noteOn(48, 0.9f);
            render(*e, 1.5);
            before = e->ampEnv();
            e->noteOn(55, 0.9f);
            low = 1.0f, after = 0.0f;
            for (int i = 0; i < 100; i++) {
                Run r = render(*e, 16.0 / SR);
                CHECK(r.finite, "broken numbers");
                low = std::min(low, e->ampEnv());
                after = std::max(after, e->ampEnv());
            }
            delete e;
        };
        float b, l, a;
        play(MD_MONO, VC_PARA4, TR_SINGLE, b, l, a);
        CHECK(std::fabs(a - b) < 0.02f, "SINGLE struck again in MONO: %f -> %f", b, a);
        for (int md : {MD_MONO, MD_UNI, MD_POLY}) {
            play(md, VC_PARA4, TR_MULTI, b, l, a);
            CHECK(a > 0.95f && l > b - 0.05f, "MULTI, mode %d: %f, low %f, high %f", md, b, l, a);
            play(md, VC_PARA4, TR_RESET, b, l, a);
            CHECK(a > 0.95f && l < 0.02f, "RESET, mode %d: %f, low %f, high %f", md, b, l, a);
        }
        play(MD_UNI, VC_PARA4, TR_SINGLE, b, l, a);
        CHECK(a > 0.95f, "SINGLE no longer strikes in UNISON (old projects): %f", a);
        CHECK(init.p[P_TRIGGER] == TR_SINGLE, "INIT is not on SINGLE");
        for (int vc : {VC_POLY4, VC_POLY8}) {    /* (a chord over and over: every voice reused in its release) */
            Program p = init;
            p.p[P_VOICES] = (int16_t)vc;
            p.p[P_TRIGGER] = TR_RESET;
            p.p[P_DECAY_SW] = 1;
            Engine *e = fresh(p);
            for (int k = 0; k < 12; k++) {
                for (int n : {48, 55, 60, 64})
                    e->noteOn(n + k % 3, 0.9f);
                Run r = render(*e, 0.1);
                CHECK(r.finite && r.rms > 0.003f && r.peak <= 0.7080f, "poly %d, chord %d: rms %f peak %f", vc, k, r.rms, r.peak);
                for (int n : {48, 55, 60, 64})
                    e->noteOff(n + k % 3);
                render(*e, 0.05);
            }
            delete e;
        }
    }
    std::printf("every waveform sounds on every oscillator (osc 4's reverse saw too)\n");
    for (int i = 0; i < 4; i++)
        for (int w = 0; w < NWAVE; w++) {
            Program p = init;
            for (int k = 0; k < 4; k++) {
                p.p[P_O1_ON + 2 * k] = (int16_t)(k == i ? 1 : 0);
                p.p[P_O1_VOL + 2 * k] = 127;
            }
            p.p[P_NOISE_ON] = p.p[P_EXT_ON] = 0;
            const int waveP[4] = {P_O1_WAVE, P_O2_WAVE, P_O3_WAVE, P_O4_WAVE};
            p.p[waveP[i]] = (int16_t)w;
            Engine *e = fresh(p);
            for (int n : {48, 55, 60, 64})
                e->noteOn(n, 0.9f);
            Run r = render(*e, 0.3);
            CHECK(r.finite && r.rms > 0.003f, "osc %d wave %s: rms %f", i + 1, WAVE_NAME[w], r.rms);
            delete e;
        }
    std::printf("POLY 8: silent voices sleep, and wake as if they had never slept\n");
    {
        Program p = init;
        p.p[P_VOICES] = VC_POLY8;
        Engine *e = fresh(p);
        render(*e, 0.5);
        CHECK(e->voicesAsleep() == 8, "nothing plays: %d of 8 voices sleep", e->voicesAsleep());
        e->noteOn(60, 0.9f), e->noteOn(64, 0.9f), e->noteOn(67, 0.9f);
        Run r = render(*e, 0.4);
        CHECK(e->voicesAsleep() == 5 && r.rms > 0.003f, "a chord of three: %d sleep, rms %f", e->voicesAsleep(), r.rms);
        e->noteOff(60), e->noteOff(64), e->noteOff(67);
        render(*e, 40.0);
        CHECK(e->voicesAsleep() == 8, "let go: %d of 8 voices sleep", e->voicesAsleep());
        /* a knob turned while they sleep is where it belongs when they wake: the same level as from a fresh engine
           (one oscillator: with four, how they meet decides the level) */
        Program q = p;
        for (int k : {(int)P_O2_ON, (int)P_O3_ON, (int)P_O4_ON}) q.p[k] = 0, e->setParam(k, 0);
        q.p[P_O1_ON] = 1, e->setParam(P_O1_ON, 1);
        q.p[P_CUTOFF] = PARAMS[P_CUTOFF].lo + (PARAMS[P_CUTOFF].hi - PARAMS[P_CUTOFF].lo) / 3;
        e->setParam(P_CUTOFF, q.p[P_CUTOFF]);
        render(*e, 1.0);
        Engine *g = fresh(q);
        render(*g, 1.0);
        for (Engine *x : {e, g}) x->noteOn(48, 0.9f);
        const float a = render(*e, 0.5).rms, b = render(*g, 0.5).rms;
        std::printf("  after sleeping %.4f, fresh %.4f\n", a, b);
        CHECK(std::fabs(20.0f * std::log10(a / b)) < 2.0f, "after sleeping: %.4f, fresh: %.4f", a, b);
        delete e;
        delete g;
    }
    std::printf(fails ? "\n%d FAILED\n" : "\nall passed\n", fails);

    return fails ? 1 : 0;
}
