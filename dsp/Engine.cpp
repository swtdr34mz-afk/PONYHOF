/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (the band-limited steps and the half-band from F1VE) */
#include "Engine.h"
#include <algorithm>
#include <cstring>
#include <vector>

namespace f5
{
/* ------------------------------------------------------------------ tables --- */
const float *blepTables()
{
    /* a Kaiser-windowed sinc (cutoff 0.9 of Nyquist, beta 8) over 16 samples, integrated once (the band-limited step)
     * and its residual once more (the ramp's), 1024 points a sample. Made once, shared */
    static const std::vector<float> t = [] {
        const int H = BL_H, OS = BL_OS, N = BL_N;
        const double fc = 0.9, beta = 8.0, pi = 3.14159265358979323846;
        auto i0 = [](double x) {
            double s = 1, term = 1;
            for (int k = 1; k < 60; k++) {
                term *= (x / (2 * k)) * (x / (2 * k));
                s += term;
            }
            return s;
        };
        std::vector<double> h(N), B(N), R(N);
        for (int i = 0; i < N; i++) {
            double x = -H + (double)i / OS, r = x / H;
            double w = std::fabs(r) <= 1 ? i0(beta * std::sqrt(1 - r * r)) / i0(beta) : 0;
            double sc = x == 0 ? 1.0 : std::sin(pi * fc * x) / (pi * fc * x);
            h[i] = fc * sc * w;
        }
        double acc = 0;
        B[0] = 0;
        for (int i = 1; i < N; i++)
            B[i] = (acc += 0.5 * (h[i - 1] + h[i]) / OS);
        double total = B[2 * H * OS];
        for (int i = 0; i < N; i++)
            B[i] /= total;
        acc = 0;
        R[0] = 0;
        for (int i = 1; i < N; i++) {
            double x0 = -H + (double)(i - 1) / OS, x1 = -H + (double)i / OS;
            double e0 = B[i - 1] - (x0 >= 0 ? 1.0 : 0.0), e1 = B[i] - (x1 >= 0 ? 1.0 : 0.0);
            if (x0 < 0 && x1 >= 0)
                e0 = B[i - 1];
            R[i] = (acc += 0.5 * (e0 + e1) / OS);
        }
        double drift = R[2 * H * OS];
        std::vector<float> out(2 * N);
        for (int i = 0; i < N; i++) {
            out[i] = (float)B[i];
            out[N + i] = (float)(R[i] - drift * std::min(1.0, (double)i / (2 * H * OS)));
        }
        out[N - 1] = 1.0f;
        out[2 * N - 1] = 0.0f;
        return out;
    }();
    return t.data();
}

namespace
{
enum { K_ARP = 1000, K_SEQ = 2000 };
const float RANGE_SEMIS[NRANGE] = {-84.0f, -24.0f, -12.0f, 0.0f, 12.0f, 24.0f};
const float DIV_SPB[NDIVIDE] = {0.5f, 1, 2, 4.0f / 3.0f, 3, 4, 6, 8};       /* steps a beat */

/* a soft clip, tanh-like, exact enough and cheap (|x| > 3: the rail) */
inline float tanhA(float x)
{
    x = clampf(x, -3.0f, 3.0f);
    float x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}
/* the Minimoog's six, as the oscillator's three parts */
void setWave(OWave &w, int wf)
{
    w.wTri = w.wSaw = w.wPul = 0.0f;
    w.pw = 0.5f;
    switch (wf) {
    case WF_TRI: w.wTri = 1.0f; break;
    case WF_SHARK: w.wTri = 0.55f; w.wSaw = 0.5f; break;          /* the shark tooth: a ramp up, a steeper one down */
    case WF_SAW: w.wSaw = 1.0f; break;
    case WF_SQUARE: w.wPul = 0.9f; break;
    case WF_WIDE: w.wPul = 0.9f; w.pw = 0.30f; break;
    default: w.wPul = 0.9f; w.pw = 0.10f; break;
    }
    w.dc = 2.0f * w.pw - 1.0f;
}
} // namespace

/* ------------------------------------------------------------------- setup --- */
Engine::Engine()
{
    { Program p; programInit(p); prog = p; };
    tab = blepTables();
    std::memset(keys, 0, sizeof keys);
    for (int i = 0; i < NOSC; i++)
        setWave(O[i].w, WF_SAW);
}

Engine::~Engine()
{
    for (auto *v : sub)
        delete v;
}

void Engine::prepare(double sampleRate)
{
    if (!isVoice) {
        for (int v = 0; v < NSUB; v++) {
            if (sub[v] == nullptr) {
                sub[v] = new Engine();
                sub[v]->isVoice = true;
                sub[v]->voiceIdx = v + 1;
                sub[v]->driftSeed ^= 0x9E3779B9u * (uint32_t)(v + 1);
                sub[v]->noiseSeed ^= 0x85EBCA6Bu * (uint32_t)(v + 1);
            }
            sub[v]->prepare(sampleRate);
            subId[v] = -1;
            subNote[v] = -1;
        }
    }
    panic();                                     /* (the host stopped or changed its rate: a key's note-off may be lost) */
    sr = (float)sampleRate;
    sr2 = 2.0f * sr;
    mxCouple = 1.0f - std::exp(-2.0f * PI * 10.0f / sr2);   /* (the mixer AC coupled about 10 Hz) */
    for (auto &o : O) {
        o.o.clear();
        o.g = o.gt = 0.0f;
    }
    std::memset(fs, 0, sizeof fs);
    fb = 0.0f;
    hbL = HalfBand();
    hbR = HalfBand();
    choL.alloc((int)(0.02f * sr) + 8);
    choR.alloc((int)(0.02f * sr) + 8);
    hall.prepare(sr, 1.7f);
    hallMix = 0.0f;
    dcK = 1.0f - 2.0f * PI * 8.0f / sr;
    hfK = 1.0f - std::exp(-2.0f * PI * 5000.0f / sr);
    limK = 1.0f - std::exp(-1.0f / (0.15f * sr));
    limA = 1.0f - std::exp(-1.0f / (0.0008f * sr));
    limG = 1.0f;
    smOk = false;
    smCut = false;
    smKnob = false;
    envF = envA = 0.0f;
    stF = stA = 0;
    gpos = CH;
    {   /* each oscillator its own way out of tune while cold (fixed per voice, a third to half a semitone) */
        uint32_t ws = 0xC0FFEE11u ^ (0x27D4EB2Fu * (uint32_t)(voiceIdx + 1));
        for (int i = 0; i < NOSC; i++)
            warmDet[i] = rndF(ws) * 0.35f + (rndF(ws) > 0.0f ? 0.12f : -0.12f);
    }
}

void Engine::setProgram(const Program &p)
{
    if (playing)
        seqPlay(false);
    prog = p;
    prog.p[P_SEQ_PLAY] = 0;
    rec = false;
    seqTrans = 0;
    if (!P[P_ARP_ON]) {                          /* (the arp follows the program: off, its notes and its latch go) */
        stop(K_ARP);
        arpN = 0;
        arpI = arpPlaying = -1;
        arpLatched = false;
    } else
        arpRebuild();                            /* (on: what is held now, not what was held the last time) */
    assign();
}
void Engine::setParam(int p, float v)
{
    if (p < 0 || p >= NPARAM)
        return;
    const float old = prog.p[p];
    prog.set(p, clampf(v, (float)PARAMS[p].lo, (float)PARAMS[p].hi));
    if ((p == P_MODE || p == P_O4_KEY) && old != prog.p[p]) {
        for (auto &o : O)
            o.id = -1;
        assign();
    }
    if (p == P_ARP_ON && old != prog.p[p] && !prog.p[p]) {
        stop(K_ARP);
        arpN = 0;
        arpI = arpPlaying = -1;
        arpLatched = false;
        for (int i = 0; i < nKeys; i++)
            start(keys[i], keys[i], keyVel[i]);
    }
    if (p == P_ARP_ON && old != prog.p[p] && prog.p[p] && nKeys > 0 && !playing) {   /* (the keys held: the arp takes them) */
        nAct = 0;
        assign();
        arpRebuild();
    }
}

/* ------------------------------------------------------------------- notes --- */
void Engine::noteOn(int note, float vel)
{
    if (note < 0 || note > 127)
        return;
    if (keyCount[note] > 0)
        keyAgain[note] = keyClock;
    if (keyCount[note] < 255)
        keyCount[note]++;
    key(note, vel, true);
}
void Engine::noteOff(int note)
{
    if (note < 0 || note > 127)
        return;
    /* a DAW's old note-off right behind the new note-on: the new one stays. Later it is the key itself let go (a note-on
       sent twice has one note-off: it must not ring on) */
    if (keyCount[note] > 1 && keyClock - keyAgain[note] < 1024u) {
        keyCount[note]--;
        return;
    }
    keyCount[note] = 0;
    key(note, 0.0f, false);
}

void Engine::key(int note, float vel, bool down)
{
    int at = -1;
    for (int i = 0; i < nKeys; i++)
        if (keys[i] == note)
            at = i;
    if (down) {
        if (at >= 0) {                           /* (a DAW's repeated note, the new one before the old one's off: struck again) */
            keyVel[at] = vel;
            if (!P[P_ARP_ON] && !rec)
                start(note, note, vel);
            return;
        }
        bool wasHeld = nKeys > 0;
        if (playing && rec) {                    /* RECORD held while it plays: a key transposes (C3 as recorded) */
            seqTrans = note - 60;
            return;
        }
        if (nKeys < NKEYS) {
            keys[nKeys] = (int8_t)note;
            keyVel[nKeys++] = vel;
        }
        if (rec) {
            SeqData &s = prog.seq;
            if (recFresh) {
                for (int k = 0; k < SEQ_NOTES; k++)
                    s.note[recStep][k] = PN_REST;
                s.accent[recStep] = 0;
                recFresh = false;
            }
            for (int k = 0; k < SEQ_NOTES; k++)
                if (s.note[recStep][k] == PN_REST) {
                    s.note[recStep][k] = (uint8_t)(note + 2);
                    s.vel[recStep][k] = (uint8_t)clampf(vel * 127.0f, 1.0f, 127.0f);
                    break;
                }
            recHeld++;
        }
        if (P[P_ARP_ON] && !playing) {
            if (arpLatched && !wasHeld)
                arpLatched = false;              /* a new chord: the old one goes */
            arpRebuild();
            if (arpI < 0 && !(hostSync && hostPlaying)) {
                pos = 0.0;
                stepIdx = 0;
                stepHigh = true;
                arpStep();
            }
            return;
        }
        start(note, note, vel);
    } else {
        if (at < 0) {
            stop(note);                          /* (more keys than the list holds: it must still end) */
            return;
        }
        for (int i = at; i < nKeys - 1; i++) {
            keys[i] = keys[i + 1];
            keyVel[i] = keyVel[i + 1];
        }
        nKeys--;
        if (rec && recHeld > 0 && --recHeld == 0) {
            recStep = (recStep + 1) % SEQ_STEPS;
            prog.seq.length = (uint8_t)std::max<int>(prog.seq.length, recStep == 0 ? SEQ_STEPS : recStep);
            recFresh = true;
        }
        if (P[P_ARP_ON] && !playing) {
            stop(note);
            if (holdOn || susOn) {
                arpLatched = true;
                return;
            }
            arpRebuild();
            return;
        }
        stop(note);
    }
}

void Engine::start(int id, int note, float vel)
{
    bool again = false;
    for (int i = 0; i < nAct; i++)
        if (act[i].id == id) {                   /* (struck again: to the end, as the newest) */
            again = true;
            for (int j = i; j < nAct - 1; j++)
                act[j] = act[j + 1];
            nAct--;
            break;
        }
    if (nAct >= NACT) {
        for (int j = 0; j < nAct - 1; j++)
            act[j] = act[j + 1];
        nAct--;
    }
    /* AUTO DAMP off: the notes let go rang on; a new key ends them (the manual: "until all the keys are released
       or a new key is pressed") */
    for (int i = 0; i < nAct;)
        if (act[i].ring) {
            for (int j = i; j < nAct - 1; j++)
                act[j] = act[j + 1];
            nAct--;
        } else
            i++;
    act[nAct++] = {id, note, mpe ? noteCh : 0, vel, false, false, now};
    lastVel = vel;
    if (again && !isVoice && polyN > 0)          /* POLY: its own voice strikes again (the pedal down, a repeated note) */
        for (int v = 0; v < NSUB; v++)
            if (subId[v] == id && sub[v] != nullptr) {
                sub[v]->noteOff(subNote[v]);
                subId[v] = -1;
                subRel[v] = 0;                   /* (first in line for the note coming now) */
            }
    /* UNISON and POLY: one envelope for all, struck again by each new key; MONO: legato, unless TRIGGER says so */
    if (gateOn && (again || P[P_MODE] != MD_MONO || P[P_TRIGGER] != TR_SINGLE))
        strike();
    keyNew = true;                               /* (for the sharing out: a key just struck) */
    assign();
    keyNew = false;
}

void Engine::stop(int id)
{
    for (int i = 0; i < nAct; i++)
        if (act[i].id == id) {
            if ((susOn || holdOn) && id < K_ARP) {
                act[i].sus = true;
                return;
            }
            bool others = false;
            for (int j = 0; j < nAct; j++)
                others |= j != i && !act[j].ring;
            if (!P[P_AUTODAMP] && P[P_MODE] != MD_MONO && others && id < K_ARP) {
                act[i].ring = true;              /* (AUTO DAMP off: it rings on while others are held) */
                return;
            }
            /* a line played legato: the next key already down, just now, clearly after this one. The old note ends at
               once, as on the original (two notes at a time in one hot mixer and filter growl); a chord's keys were
               struck together, or long ago, and get AUTO DAMP's breath */
            lineOff = false;
            for (int j = 0; j < nAct; j++)
                lineOff |= j != i && !act[j].sus && !act[j].ring && act[j].t - act[i].t > 0.040 && now - act[j].t < 0.300;
            for (int j = i; j < nAct - 1; j++)
                act[j] = act[j + 1];
            nAct--;
            if (!others)
                nAct = 0;                        /* (the last key: the ringing ones into the release with it) */
            assign();
            lineOff = false;
            return;
        }
}

/* the oscillators shared out among the notes, as the MODE says */
float Engine::lfoShape(float ph, float prevPh, int shape, int which)
{
    switch (shape) {
    case LS_SHARK: return std::sin(2.0f * PI * ph);
    case LS_SAW: return 2.0f * ph - 1.0f;
    case LS_RAMP: return 1.0f - 2.0f * ph;
    case LS_SQUARE: return ph < 0.5f ? 1.0f : -1.0f;
    case LS_WIDE: return ph < 0.75f ? 1.0f : -1.0f;
    case LS_NARROW: return ph < 0.1f ? 1.0f : -1.0f;
    case LS_SH:
        if (ph < prevPh)                         /* (a new value each cycle) */
            lfoSH[which] = rndF(shSeed);
        return lfoSH[which];
    default: return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    }
}

void Engine::assign()
{
    if (!isVoice && polyN > 0 && sub[0] != nullptr) {
        polyAssign();
        return;
    }
    int ks[NOSC], nk = 0;
    for (int i = 0; i < NOSC; i++)
        if (i < 3 || P[P_O4_KEY])
            ks[nk++] = i;
    if (!P[P_O4_KEY]) {
        O[3].id = -1;
        O[3].note = -1;
        O[3].gt = 1.0f;                          /* (oscillator 4 off the keyboard: always there, the VCA decides) */
    }
    auto give = [&](Osc &o, const Act &a) {
        bool fresh = o.id != a.id || o.note != a.note;
        o.id = a.id;
        o.ch = a.ch;
        o.vel = a.vel;
        o.mbend = a.ch ? chBend[a.ch] : 0.0f;
        o.target = (float)a.note;
        if (fresh) {
            bool glide = P[P_GLIDE_ON] && (o.note >= 0 || P[P_MODE] == MD_MONO) && o.g > 0.001f;
            if (!glide)
                o.pitch = o.target;
            o.note = a.note;
            o.age = ++ageN;
            int idx = (int)(&o - O);
            if (P[idx < 2 ? P_RST_12 : P_RST_34]) {
                o.reset = true;                  /* (the Model D mod: a new note, the oscillator from the start) */
                mxHp = 0.0f;                     /* (and the mixer's coupling with it: the same start every time) */
            }
        }
        o.gt = 1.0f;
        o.dampT = -1.0f;
        o.fromKey = a.id < K_ARP;
    };
    /* a keyed oscillator without a note while others play: AUTO DAMP silences it, else it rings on */
    auto damp = [&](Osc &o) {
        if (o.id >= 0 || o.gt <= 0.0f)
            return;
        if (!gateOn || (keyNew && !P[P_AUTODAMP])) {
            /* a new key ends what still rings: after all keys were let go, those in the release (or the contour,
               struck again, would raise them with it), and with AUTO DAMP off, the notes let go that rang on (the
               manual: "until all the keys are released or a new key is pressed") */
            o.gt = 0.0f;
            o.dampT = -1.0f;
        } else if (P[P_AUTODAMP] && o.dampT < 0.0f) {
            /* (a key let go: silenced after a breath, 80 ms, not at once. A chord is never let go of in one instant;
               its keys come up a few ms apart, and damped one by one only the last would ring out. Let go within the
               breath, they all go into the release together. The arp's steps: at once) */
            o.dampT = o.fromKey && !lineOff ? 0.080f : 0.0f;
            if (o.dampT <= 0.0f) {
                o.gt = 0.0f;
                o.dampT = -1.0f;
            }
        }
    };
    int mode = P[P_MODE];
    if (P[P_SPLIT_ON] && nAct > 0) {   /* (no key down: the release below, as without the split) */
        /* LOW SPLIT: under the split point oscillator 4 alone, a mono bass (the last key down); above it oscillators
           1-3 share the chords, each its own note */
        const int sp = P[P_SPLIT_NOTE];
        int lo = -1;
        for (int i = 0; i < nAct; i++)
            if (act[i].note < sp)
                lo = i;
        if (lo >= 0)
            give(O[3], act[lo]);
        else
            O[3].id = -1;
        int hi[NACT], nh = 0;
        for (int i = 0; i < nAct; i++)
            if (act[i].note >= sp)
                hi[nh++] = i;
        for (int j = 0; j < 3; j++) {            /* (an oscillator whose note is gone lets go) */
            bool in = false;
            for (int i = 0; i < nh; i++)
                in |= act[hi[i]].id == O[j].id;
            if (!in)
                O[j].id = -1;
        }
        for (int i = std::max(0, nh - 3); i < nh; i++) {
            const Act &a = act[hi[i]];
            int have = -1;
            for (int j = 0; j < 3; j++)
                if (O[j].id == a.id)
                    have = j;
            if (have < 0)
                for (int j = 0; j < 3 && have < 0; j++)
                    if (O[j].id < 0)
                        have = j;
            if (have < 0) {                      /* (all busy: the oldest gives way) */
                uint32_t ba = 0xFFFFFFFFu;
                for (int j = 0; j < 3; j++)
                    if (O[j].age < ba) { ba = O[j].age; have = j; }
            }
            give(O[have], a);
        }
        for (int j = 0; j < NOSC; j++)           /* (let go: as AUTO DAMP says, as without the split) */
            damp(O[j]);
        keyNote = act[nAct - 1].note;
        if (!gateOn) {                           /* the first key: the contours start (as below) */
            gateOn = true;
            strike();
            accent = 0.0f;
            for (int i = 0; i < NOSC; i++)
                if (P[i < 2 ? P_RST_12 : P_RST_34])
                    O[i].reset = true;
            if (P[P_RST_LFO])
                lfoPh = 0.25f;
        }
        return;
    }
    if (nAct > 0) {
        if (mode == MD_MONO) {
            for (int j = 0; j < nk; j++)
                give(O[ks[j]], act[nAct - 1]);
        } else if (mode == MD_UNI) {
            /* the manual's: one note all four, two notes two each, three notes one each (one left out), four one each */
            int n = std::min(nAct, nk);
            const Act *sel = act + (nAct - n);
            for (int j = 0; j < nk; j++) {
                if (2 * n <= nk)
                    give(O[ks[j]], sel[j * n / nk]);
                else if (j < n)
                    give(O[ks[j]], sel[j]);
                else {
                    O[ks[j]].id = -1;
                    O[ks[j]].gt = 0.0f;
                }
            }
        } else {
            /* POLY: the oscillators keep their notes; a note without one takes a free one, else the oldest */
            for (int j = 0; j < nk; j++) {
                Osc &o = O[ks[j]];
                bool in = false;
                for (int i = 0; i < nAct; i++)
                    in |= act[i].id == o.id;
                if (!in)
                    o.id = -1;
            }
            int first = std::max(0, nAct - nk);  /* (more notes than oscillators: the newest play) */
            for (int i = first; i < nAct; i++) {
                int have = -1;
                for (int j = 0; j < nk; j++)
                    if (O[ks[j]].id == act[i].id)
                        have = ks[j];
                if (have >= 0) {
                    give(O[have], act[i]);
                    continue;
                }
                int best = -1;
                uint32_t ba = 0xFFFFFFFFu;
                int bestJ = -1;
                for (int j = 0; j < nk; j++)     /* the same key again: back on the oscillator still ringing with it */
                    if (O[ks[j]].id < 0 && O[ks[j]].note == act[i].note && O[ks[j]].gt > 0.5f && envA > 0.001f)
                        bestJ = j;               /* (handing it to another would cut its tail and start a new phase: a click) */
                const bool again = bestJ >= 0;
                if (again)
                    best = ks[bestJ];
                for (int j = 0; !again && j < nk; j++) {   /* a free one, the next in turn: the Poly D goes round its oscillators */
                    Osc &o = O[ks[j]];           /* (a single line, from the keys, the arp or the sequencer, steps */
                    if (o.id >= 0)               /*  through 1, 2, 3, 4: its "wave sequencing") */
                        continue;
                    uint32_t a = (uint32_t)((j - rrNext + nk) % nk);
                    if (a < ba) {
                        ba = a;
                        best = ks[j];
                        bestJ = j;
                    }
                }
                if (bestJ >= 0)
                    rrNext = (bestJ + 1) % nk;
                if (best < 0)
                    for (int j = 0; j < nk; j++) {
                        Osc &o = O[ks[j]];
                        bool newer = false;          /* (never one of the notes kept this round) */
                        for (int q = first; q < i; q++)
                            newer |= act[q].id == o.id;
                        if (!newer && o.age < ba) {
                            ba = o.age;
                            best = ks[j];
                        }
                    }
                if (best >= 0)
                    give(O[best], act[i]);
            }
        }
        for (int j = 0; j < nk; j++)
            damp(O[ks[j]]);
        keyNote = act[nAct - 1].note;
        if (!gateOn) {                           /* the first key: the contours start */
            gateOn = true;
            strike();
            accent = 0.0f;
            for (int i = 0; i < NOSC; i++)       /* the gate: the oscillators the mod's switches name, the LFO */
                if (P[i < 2 ? P_RST_12 : P_RST_34])
                    O[i].reset = true;
            if (P[P_RST_LFO])
                lfoPh = 0.25f;                   /* (the triangle from its middle, rising) */
        }
    } else {
        for (int j = 0; j < nk; j++) {
            O[ks[j]].id = -1;                    /* (all of them go on into the release, the ones about to be damped too) */
            O[ks[j]].dampT = -1.0f;
        }
        gateOn = false;
        stF = stA = 0;
    }
}

void Engine::sustain(bool on)
{
    susOn = on;
    if (!on && !holdOn) {
        bool any = false;
        for (int i = 0; i < nAct;)
            if (act[i].sus) {
                for (int j = i; j < nAct - 1; j++)
                    act[j] = act[j + 1];
                nAct--;
                any = true;
            } else
                i++;
        bool held = false;
        for (int i = 0; i < nAct; i++)
            held |= !act[i].ring;
        if (any && !held)
            nAct = 0;                            /* (AUTO DAMP off: the last key gone, the ringing ones go with it) */
        if (any)
            assign();
        if (arpLatched) {
            arpLatched = false;
            arpRebuild();
        }
    }
}
void Engine::hold(bool on)
{
    holdOn = on;
    if (!on)
        sustain(susOn);
}
void Engine::bend(float v) { bendV = clampf(v, -1.0f, 1.0f); }
void Engine::mpeBend(int ch, float x)
{
    if (!mpe || ch < 2 || ch > 16) {
        bend(x);
        return;
    }
    chBend[ch] = clampf(x, -1.0f, 1.0f);
    for (auto &o : O)
        if (o.id >= 0 && o.ch == ch)
            o.mbend = chBend[ch];
}
void Engine::mpePressure(int ch, float x)
{
    (void)ch;
    pressure(x);                                 /* (one filter: the pressure is everyone's) */
}
void Engine::mpeSlide(int, float) {}
void Engine::modWheel(float v) { mwV = clampf(v, 0.0f, 1.0f); }
void Engine::pressure(float v) { prV = clampf(v, 0.0f, 1.0f); }
void Engine::expression(float v) { exV = clampf(v, 0.0f, 1.0f); }

void Engine::allOff()
{
    for (auto &k : keyCount)
        k = 0;
    nKeys = 0;
    arpN = 0;
    arpI = -1;
    arpLatched = false;
    recHeld = 0;
    nAct = 0;
    seqSounding = false;
    assign();
    for (auto *v : sub)
        if (v != nullptr)
            v->allOff();
}
void Engine::panic()
{
    allOff();
    envF = envA = 0.0f;
    stF = stA = 0;
    for (auto &o : O) {
        o.o.clear();
        o.g = 0.0f;
        o.gt = &o == &O[3] && !P[P_O4_KEY] ? 1.0f : 0.0f;   /* (oscillator 4 off the keyboard is always there) */
        o.note = -1;
        o.dampT = -1.0f;
        if (!std::isfinite(o.pitch))
            o.pitch = o.target = 60.0f;
    }
    for (auto *v : sub)                          /* (the poly voices too, their filters and all) */
        if (v != nullptr)
            v->panic();
    for (float &x : pink)
        x = 0.0f;
    mxHp = dTone = busEnv = 0.0f;
    dcL = dcR = dcxL = dcxR = hfL = hfE = hallHp = meterLvl = 0.0f;
    smCut = smKnob = false;
    volSm = -1.0f;
    std::memset(fs, 0, sizeof fs);
    fb = 0.0f;
    hbL = HalfBand();
    hbR = HalfBand();
    choL.clear();
    choR.clear();
    choIn[0] = choIn[1] = 0.0f;
    for (auto &o : choOut)
        o[0] = o[1] = 0.0f;
    hall.clear();
    smOk = false;
    playing = false;
    prog.p[P_SEQ_PLAY] = 0;
    limG = 1.0f;
}

void Engine::host(bool playing_, double ppq, double bpm, bool sync)
{
    hostSync = sync;
    if (bpm > 10.0)
        hostBpm = bpm;
    if (playing_ && !hostPlaying) {
        stepIdx = -1;
        pStep = -1;
    }
    hostPlaying = playing_;
    hostPpq = ppq;
    if (sync && playing_)
        pos = ppq;
}

/* ----------------------------------------------------------------- the sequencer --- */
void Engine::seqStopAll()
{
    for (int k = 0; k < SEQ_NOTES; k++)
        stop(K_SEQ + k);
    seqSounding = false;
}
void Engine::seqPlay(bool on)
{
    if (on == playing)
        return;
    playing = on;
    prog.p[P_SEQ_PLAY] = on ? 1 : 0;
    if (on) {
        pStep = -1;
        if (rec) {
            rec = false;
            recHeld = 0;
        }
        if (!hostSync) {
            pos = 0.0;
            stepIdx = 0;
            stepHigh = true;
            seqStepNext();
        }
    } else {
        seqStopAll();
        pStep = -1;
        seqTrans = 0;
        if (P[P_ARP_ON])                         /* (keys let go while it played: the arp must not go on with them) */
            arpRebuild();
    }
}
void Engine::seqRecord(bool on)
{
    rec = on;
    if (on && !playing) {
        recStep = 0;
        recHeld = 0;
        recFresh = true;
        seqClear(prog.seq);
    }
}
void Engine::seqRest()
{
    if (!rec || playing)
        return;
    for (int k = 0; k < SEQ_NOTES; k++)
        prog.seq.note[recStep][k] = PN_REST;
    recStep = (recStep + 1) % SEQ_STEPS;
    prog.seq.length = (uint8_t)std::max<int>(prog.seq.length, recStep == 0 ? SEQ_STEPS : recStep);
    recFresh = true;
}
void Engine::seqTie()
{
    if (!rec || playing)
        return;
    for (int k = 0; k < SEQ_NOTES; k++)
        prog.seq.note[recStep][k] = k == 0 ? PN_TIE : PN_REST;
    recStep = (recStep + 1) % SEQ_STEPS;
    prog.seq.length = (uint8_t)std::max<int>(prog.seq.length, recStep == 0 ? SEQ_STEPS : recStep);
    recFresh = true;
}
void Engine::seqBack()
{
    if (rec && recStep > 0) {
        recStep--;
        recFresh = true;
    }
}
void Engine::seqAccent()
{
    int s = rec ? (recFresh && recStep > 0 ? recStep - 1 : recStep) : -1;
    if (s >= 0)
        prog.seq.accent[s] ^= 1;
}
void Engine::seqToggleStep(int s)
{
    SeqData &d = prog.seq;
    if (s < 0 || s >= SEQ_STEPS)
        return;
    if (s >= d.length) {                         /* past the end: the sequence grows to it, a C3 there */
        for (int i = d.length; i <= s; i++)
            for (int k = 0; k < SEQ_NOTES; k++)
                d.note[i][k] = PN_REST;
        d.length = (uint8_t)(s + 1);
    }
    if (d.note[s][0] == PN_REST) {
        d.note[s][0] = (uint8_t)(60 + 2);
        d.vel[s][0] = 100;
    } else
        for (int k = 0; k < SEQ_NOTES; k++)
            d.note[s][k] = PN_REST;
}

void Engine::seqSetNote(int step, int slot, int note)
{
    SeqData &d = prog.seq;
    if (step < 0 || step >= SEQ_STEPS || slot < 0 || slot >= SEQ_NOTES)
        return;
    if (step >= d.length) {
        for (int i = d.length; i <= step; i++)
            for (int k = 0; k < SEQ_NOTES; k++)
                d.note[i][k] = PN_REST;
        d.length = (uint8_t)(step + 1);
    }
    d.note[step][slot] = (uint8_t)std::max(0, std::min(129, note));   /* (as stored: 0 rest, 1 tie, else note + 2) */
    if (d.vel[step][slot] == 0)
        d.vel[step][slot] = 100;
}
void Engine::seqToggleAccentAt(int step)
{
    if (step >= 0 && step < SEQ_STEPS)
        prog.seq.accent[step] = prog.seq.accent[step] ? 0 : 1;
}
void Engine::seqSetLength(int n)
{
    SeqData &d = prog.seq;
    n = std::max(1, std::min(SEQ_STEPS, n));
    for (int i = d.length; i < n; i++)
        for (int k = 0; k < SEQ_NOTES; k++)
            d.note[i][k] = PN_REST;
    d.length = (uint8_t)n;
}

int Engine::seqStep() const { return playing ? pStep : (rec ? recStep : -1); }
double Engine::stepsPerBeat(int d) { return DIV_SPB[d < 0 ? 0 : d >= NDIVIDE ? NDIVIDE - 1 : d]; }
bool Engine::clockBeat() const { return pos - std::floor(pos) < 0.5; }

void Engine::clockChunk()
{
    float dt = (float)CH / sr;
    bpmCur = hostSync ? (float)hostBpm : (float)P[P_BPM];
    pos += (double)(dt * bpmCur / 60.0f);
    double x = pos * DIV_SPB[(int)P[P_DIVIDE]];
    /* SWING: of each pair of steps the first longer (0: even, 100: three quarters) */
    double sw = 0.5 + 0.25 * (double)P[P_SWING] / 100.0;
    {
        double pr = x * 0.5, base = std::floor(pr), f = pr - base;
        x = base * 2.0 + (f < sw ? f / sw : 1.0 + (f - sw) / (1.0 - sw));
    }
    long s = (long)std::floor(x);
    if (s < stepIdx - 1 || s > stepIdx + 64)
        stepIdx = s - 1;
    bool arp = P[P_ARP_ON] && !playing && arpN > 0;
    double gate = (double)P[P_GATE] / 100.0;
    if (s != stepIdx) {
        stepIdx = s;
        stepHigh = true;
        if (arp)
            arpStep();
        if (playing && !(hostSync && !hostPlaying))
            seqStepNext();
        else if (playing && seqSounding)
            seqStopAll();
    } else if (stepHigh && x - (double)s >= std::min(gate, 0.98)) {
        stepHigh = false;
        if (arpPlaying >= 0) {
            stop(K_ARP);
            arpPlaying = -1;
        }
        if (playing && pStep >= 0 && gate < 1.0) {
            const SeqData &sd = prog.seq;
            int nx = sd.length ? (pStep + 1) % sd.length : 0;
            if (sd.note[nx][0] != PN_TIE && seqSounding)
                seqStopAll();
        }
    }
}

void Engine::arpRebuild()
{
    if (arpLatched && nKeys == 0)
        return;
    arpN = nKeys;
    for (int i = 0; i < nKeys; i++) {
        arpNotes[i] = keys[i];
        arpVel[i] = keyVel[i];
    }
    if (arpN == 0) {
        arpI = -1;
        if (arpPlaying >= 0) {
            stop(K_ARP);
            arpPlaying = -1;
        }
    }
}

void Engine::arpStep()
{
    if (arpN == 0)
        return;
    if (arpPlaying >= 0) {
        stop(K_ARP);
        arpPlaying = -1;
    }
    int8_t order[NKEYS];
    float ov[NKEYS];
    int n = arpN;
    for (int i = 0; i < n; i++) {
        order[i] = arpNotes[i];
        ov[i] = arpVel[i];
    }
    int mode = P[P_ARP_MODE];
    if (mode != AM_ASSIGN)
        for (int i = 1; i < n; i++)
            for (int j = i; j > 0 && order[j] < order[j - 1]; j--) {
                std::swap(order[j], order[j - 1]);
                std::swap(ov[j], ov[j - 1]);
            }
    int total = n * std::max(1, (int)P[P_ARP_OCT]);
    switch (mode) {
    case AM_DOWN: arpI = arpI <= 0 ? total - 1 : arpI - 1; break;
    case AM_UPDOWN:
        if (total == 1)
            arpI = 0;
        else if (arpI < 0) {
            arpI = 0;
            arpDir = 1;
        } else {
            arpI += arpDir;
            if (arpI >= total) {
                arpI = total - 2;
                arpDir = -1;
            } else if (arpI < 0) {
                arpI = 1;
                arpDir = 1;
            }
        }
        break;
    case AM_RANDOM: arpI = (int)(rndU(noiseSeed) % (uint32_t)total); break;
    default: arpI = arpI + 1 >= total ? 0 : arpI + 1;
    }
    if (arpI >= total || arpI < 0)
        arpI = 0;
    int note = order[arpI % n] + 12 * (arpI / n);
    while (note > 127)
        note -= 12;
    arpPlaying = note;
    if (nAct == 0 || P[P_MODE] != MD_POLY)
        gateOn = false;                          /* (each arp note its own contour) */
    start(K_ARP, note, ov[arpI % n]);
}

void Engine::seqStepNext()
{
    const SeqData &s = prog.seq;
    if (s.length == 0)
        return;
    pStep = (pStep + 1) % s.length;
    const uint8_t *st = s.note[pStep];
    if (st[0] == PN_TIE)
        return;
    if (seqSounding)
        seqStopAll();
    bool any = false;
    for (int k = 0; k < SEQ_NOTES; k++)
        any |= st[k] >= 2;
    if (!any)
        return;
    if (nAct == 0)
        gateOn = false;
    for (int k = 0; k < SEQ_NOTES; k++)
        if (st[k] >= 2) {
            int note = std::min(127, std::max(0, st[k] - 2 + seqTrans));
            start(K_SEQ + k, note, s.vel[pStep][k] / 127.0f);
            seqSounding = true;
        }
    accent = s.accent[pStep] ? 1.0f : 0.0f;
}

/* ------------------------------------------------------------------ the sound --- */
/* a knob's time, the panel's taper: lo at 0, hi at 10, logarithmic */
float Engine::envTime(float v, float lo, float hi) const
{
    return lo * std::pow(hi / lo, clampf((float)v / 127.0f, 0.0f, 1.0f));
}

void Engine::chunk()
{
    if (!isVoice && warm > 0.0f) {               /* the warm-up: about 30 s from switched on to in tune */
        warm = std::max(0.0f, warm - (float)CH / sr / 30.0f);
        warmT += (float)CH / sr;
    }
    now += (double)CH / sr;
    if (!isVoice) {
        int nv = P[P_VOICES] == VC_POLY8 ? 8 : P[P_VOICES] == VC_POLY4 ? 4 : 0;
        if (nv != polyN) {                       /* (switched: the old voices let go, the held notes go round again) */
            for (auto *v : sub)
                if (v != nullptr)
                    v->panic();
            for (int v = 0; v < NSUB; v++)
                subId[v] = -1;
            for (auto &o : O)
                o.gt = 0.0f;
            polyN = nv;
            assign();
        }
    }
    if (!isVoice && polyN > 0 && sub[0] != nullptr)
        polyChunk();
    else
        voiceChunk();
    if (!isVoice)
        fxChunk();
}

void Engine::polyChunk()
{
    clockChunk();
    float sum[CH] = {};
    const bool bassOn = P[P_SPLIT_ON] || subId[BASSV] >= 0 || sub[BASSV]->ampEnv() > 0.0f;
    for (int v = 0; v < NSUB; v++) {
        if (v >= polyN && !(v == BASSV && bassOn))
            continue;
        Engine &e = *sub[v];
        subProg(e, v == BASSV);
        e.bendV = bendV;
        e.mwV = mwV;
        e.prV = prV;
        e.exV = exV;
        e.tuneSemis = tuneSemis;
        e.warm = warm;
        e.warmT = warmT;
        e.hostSync = hostSync;                   /* (the tempo and the bar for a synced LFO) */
        e.hostPlaying = hostPlaying;
        e.hostBpm = hostBpm;
        e.pos = pos;
        e.now = now;
        e.accent = accent;                       /* (the sequencer's accent) */
        for (auto &o : e.O)                      /* (MPE: each note its own bend) */
            o.mbend = mpe && subCh[v] ? chBend[subCh[v]] : 0.0f;
        e.voiceChunk();
        for (int s = 0; s < CH; s++)
            sum[s] += e.outL[s];
    }
    /* many voices into one output stage: as on a poly's summing bus, a gentle compressor (3:1 above the threshold,
       quick to catch a chord, slow to let go) keeps full chords from piling up into the limiter, single notes pass
       untouched */
    const float g = polyN > 4 ? 0.62f : 0.9f, thr = 0.26f;
    const float atk = 1.0f - std::exp(-1.0f / (0.003f * sr)), rel = 1.0f - std::exp(-1.0f / (0.18f * sr));
    for (int s = 0; s < CH; s++) {
        float x = sum[s] * g, a = std::fabs(x);
        busEnv += (a - busEnv) * (a > busEnv ? atk : rel);
        float want = busEnv > thr ? std::pow(busEnv / thr, -2.0f / 3.0f) : 1.0f;
        outL[s] = x * want;
    }
}

void Engine::subProg(Engine &e, bool bass) const
{
    /* a poly voice: this program, played as one MONO voice of all four oscillators; with LOW SPLIT on, as without
       poly: the chords on oscillators 1-3, the bass under the split point on oscillator 4 alone, its own mono voice */
    std::memcpy(e.prog.p, prog.p, sizeof prog.p);
    if (prog.p[P_SPLIT_ON]) {
        if (bass) {
            e.prog.p[P_O1_ON] = e.prog.p[P_O2_ON] = e.prog.p[P_O3_ON] = 0;
            e.prog.p[P_O4_KEY] = 1;
        } else
            e.prog.p[P_O4_ON] = 0;
    }
    e.prog.p[P_MODE] = MD_MONO;
    e.prog.p[P_ARP_ON] = 0;
    e.prog.p[P_SEQ_PLAY] = 0;
    e.prog.p[P_SPLIT_ON] = 0;
    e.prog.p[P_VOICES] = VC_PARA4;
}

void Engine::polyAssign()
{
    for (int v = 0; v < NSUB; v++)            /* (before any key reaches a voice: else a key in the very first block */
        subProg(*sub[v], v == BASSV);         /*  is shared out as in PARA, OSC 1 alone) */
    const bool split = P[P_SPLIT_ON];
    const int sp = P[P_SPLIT_NOTE];
    int lo = -1;                                 /* LOW SPLIT: the last key down under the split point, the mono bass */
    if (split)
        for (int i = 0; i < nAct; i++)
            if (act[i].note < sp)
                lo = i;
    if (subId[BASSV] >= 0 && (lo < 0 || act[lo].id != subId[BASSV])) {
        sub[BASSV]->noteOff(subNote[BASSV]);
        subId[BASSV] = -1;
    }
    if (lo >= 0 && subId[BASSV] < 0) {
        sub[BASSV]->noteOn(act[lo].note, act[lo].vel);
        subId[BASSV] = act[lo].id;
        subNote[BASSV] = act[lo].note;
        subCh[BASSV] = act[lo].ch;
    }
    int up[NACT], nu = 0;                        /* (the keys the poly voices play: all, or those over the split) */
    for (int i = 0; i < nAct; i++)
        if (!split || act[i].note >= sp)
            up[nu++] = i;
    for (int v = 0; v < polyN; v++) {
        if (subId[v] < 0)
            continue;
        bool in = false;
        for (int k = 0; k < nu; k++)
            in |= act[up[k]].id == subId[v];
        if (!in) {
            sub[v]->noteOff(subNote[v]);
            subId[v] = -1;
            subRel[v] = ++ageN;
        }
    }
    for (int k = std::max(0, nu - polyN); k < nu; k++) {
        const Act &a = act[up[k]];
        bool have = false;
        for (int v = 0; v < polyN; v++)
            have |= subId[v] == a.id;
        if (have)
            continue;
        int best = -1;
        for (int v = 0; v < polyN; v++)          /* a free voice, the one let go longest ago */
            if (subId[v] < 0 && (best < 0 || subRel[v] < subRel[best]))
                best = v;
        if (best < 0) {                          /* (all busy: the oldest note gives way) */
            for (int v = 0; v < polyN; v++)
                if (best < 0 || subAge[v] < subAge[best])
                    best = v;
            sub[best]->noteOff(subNote[best]);
        }
        sub[best]->noteOn(a.note, a.vel);
        subId[best] = a.id;
        subNote[best] = a.note;
        subCh[best] = a.ch;
        subAge[best] = ++ageN;
    }
}

void Engine::voiceChunk()
{
    clockChunk();
    const float dt = (float)CH / sr;
    for (auto &o : O)                            /* (AUTO DAMP's breath: the keys let go, silenced now if still free) */
        if (o.dampT >= 0.0f && (o.dampT -= dt) < 0.0f) {
            o.dampT = -1.0f;
            if (o.id < 0 && gateOn)
                o.gt = 0.0f;
        }

    if (P[P_VCM] != vcmAmt) {
        vcmAmt = P[P_VCM];
        swtd_vcm_make(vcm, NOSC + 1, 1, swtd_vcm_seed("polyd") + 7919u * (uint32_t)voiceIdx, (float)vcmAmt / 100.0f);   /* (each poly voice its own cards) */
    }

    /* the contours (attack towards 1.25, cut at 1; decay to the sustain; release: the decay's time with DECAY on) */
    auto run = [&](float &e, int &st, float a, float d, float s, float tsc) {
        float ta = envTime(a, 0.001f, 10.0f) * tsc, td = envTime(d, 0.004f, 35.0f) * tsc;
        float sus = (float)s / 127.0f;
        if (st == 3) {                           /* (TRIGGER RESET: to zero within 2 ms, no click) */
            e -= dt / 0.002f;
            if (e <= 0.0f) {
                e = 0.0f;
                st = 1;
            }
        } else if (st == 1) {
            e += (1.25f - e) * (1.0f - std::exp(-dt / (ta * 0.9f)));
            if (e >= 1.0f) {
                e = 1.0f;
                st = 2;
            }
        } else if (st == 2) {
            e += (sus - e) * (1.0f - std::exp(-dt / (td * 0.35f)));
        } else {
            float tr = P[P_DECAY_SW] ? td : 0.010f;
            e += (0.0f - e) * (1.0f - std::exp(-dt / (tr * 0.35f)));
            if (e < 1e-6f)
                e = 0.0f;
        }
    };
    float tsc = vcm[NOSC].env;
    float eF0 = envF, eA0 = envA;
    run(envF, stF, P[P_FE_ATT], P[P_FE_DEC], P[P_FE_SUS], tsc);
    run(envA, stA, P[P_AE_ATT], P[P_AE_DEC], P[P_AE_SUS], tsc);

    /* the LFO */
    /* SYNC: RATE picks a note value; with the host playing, the phase follows its bar */
    auto syncBeats = [&](int rate) { return LFO_SYNC_BEATS[std::min(NLFOSYNC - 1, rate * NLFOSYNC / 128)]; };
    auto advance = [&](float &ph, int rateP, int syncP) {
        if (P[syncP]) {
            float beats = syncBeats(P[rateP]);
            if (hostSync && hostPlaying)
                ph = (float)(pos / beats - std::floor(pos / beats));
            else {
                ph += bpmCur / 60.0f / beats * dt;
                ph -= std::floor(ph);
            }
            return;
        }
        ph += 0.05f * std::pow(4000.0f, (float)P[rateP] / 127.0f) * dt;   /* 0.05 .. 200 Hz */
        ph -= std::floor(ph);
    };
    float pp = lfoPh;
    advance(lfoPh, P_LFO_RATE, P_LFO_SYNC);
    lfoOut = lfoShape(lfoPh, pp, P[P_LFO_SHAPE], 0);
    pp = lfo2Ph;
    advance(lfo2Ph, P_LFO2_RATE, P_LFO2_SYNC);
    lfo2Out = lfoShape(lfo2Ph, pp, P[P_LFO2_SHAPE], 1);
    /* where the two LFOs go (each its own destination and amount, -1 .. 1) */
    float dst[NLFODEST] = {0, 0, 0, 0, 0, 0};
    dst[(int)P[P_LFO_DEST]] += lfoOut * (float)P[P_LFO_AMT] / 64.0f;
    dst[(int)P[P_LFO2_DEST]] += lfo2Out * (float)P[P_LFO2_AMT] / 64.0f;

    /* the oscillators' pitch, gates, waveforms */
    float glideTau = envTime(P[P_GLIDE], 0.002f, 6.0f) * 0.4f;
    float gk = P[P_GLIDE_ON] ? 1.0f - std::exp(-dt / glideTau) : 1.0f;
    float bendS = bendV * (float)P[P_PB_RANGE];
    float base = (float)(P[P_TRANSPOSE] - 1) * 12.0f + tuneSemis;
    float tuneK = (float)P[P_TUNE] * 0.01f;      /* (TUNE: oscillator 4 only with OSC 4 CONTROL on) */
    const int rng[NOSC] = {(int)P[P_O1_RANGE], (int)P[P_O2_RANGE], (int)P[P_O3_RANGE], (int)P[P_O4_RANGE]};
    const int wav[NOSC] = {(int)P[P_O1_WAVE], (int)P[P_O2_WAVE], (int)P[P_O3_WAVE], (int)P[P_O4_WAVE]};
    const float frq[NOSC] = {0.0f, P[P_O2_FREQ] * 0.01f, P[P_O3_FREQ] * 0.01f, P[P_O4_FREQ] * 0.01f};
    float drAmt = (float)P[P_DRIFT] / 127.0f;
    float semis[NOSC];
    for (int i = 0; i < NOSC; i++) {
        Osc &o = O[i];
        bool keyed = i < 3 || P[P_O4_KEY];
        if (!keyed)
            o.target = o.pitch = 60.0f;
        else
            o.pitch += (o.target - o.pitch) * gk;
        if ((rndU(driftSeed) & 63u) == 0u)       /* the drift: a slow wander, now and then a new aim */
            o.driftT = rndF(driftSeed);
        o.drift += (o.driftT - o.drift) * (dt * 0.4f);
        setWave(o.w, wav[i]);
        if (i == 3 && wav[i] == WF_SHARK) {      /* (oscillator 4: a reverse saw in its place) */
            o.w.wTri = o.w.wPul = 0.0f;
            o.w.wSaw = -1.0f;
        }
        float n = o.pitch + base + (keyed ? tuneK : 0.0f) + RANGE_SEMIS[rng[i]] + frq[i] + (keyed ? bendS + o.mbend * 48.0f : 0.0f) +
                  (swtd_vcm_cents(&vcm[i], o.pitch) + o.drift * drAmt * 9.0f) * 0.01f;
        n += (keyed ? dst[LD_PITCH] * 7.0f : 0.0f) + (i == 3 ? dst[LD_OSC4] * 12.0f : 0.0f);
        if (warm > 0.0f)                         /* (cold: each oscillator off on its own, wandering, settling as it warms) */
            n += warm * warm * (warmDet[i] * 1.6f + 0.25f * std::sin(warmT * (0.7f + 0.37f * (float)i) + (float)i * 1.9f));
        semis[i] = n;
    }

    /* the modulation: MIX between A (osc 4, the filter contour) and B (noise, the LFO); the wheel (or pressure) its amount */
    float amt = std::max(mwV, prV);
    float mix = (float)P[P_MODMIX] / 127.0f;
    bool aOsc = P[P_MODSRC_A] == 0, bNoise = P[P_MODSRC_B] == 0;
    float oscModOn = P[P_OSC_MOD] ? amt : 0.0f, fltModOn = P[P_FMOD] ? amt : 0.0f;

    /* the filter's cutoff in octaves over 20 Hz: the knob, the contour, the keyboard, the velocity, the accent */
    float vel = lastVel;
    float trk = (P[P_KB1] ? 1.0f / 3.0f : 0.0f) + (P[P_KB2] ? 2.0f / 3.0f : 0.0f);
    /* (the CUTOFF and EMPHASIS knobs glide to a new value over about 30 ms: a knob turned by hand, a host's automation
       arrive in steps, once per block or per mouse move, which the filter would otherwise play as a staircase) */
    const float knA = 1.0f - std::exp(-(float)(CH * 2) / (0.03f * sr2));
    if (!smKnob) {
        knCut = (float)P[P_CUTOFF];
        knEm = (float)P[P_EMPH];
        smKnob = true;
    }
    knCut += ((float)P[P_CUTOFF] - knCut) * knA;
    knEm += ((float)P[P_EMPH] - knEm) * knA;
    /* (from here on: glided over about 4 ms; from silence, straight there) */
    const bool snap = !smOk || (eA0 < 1e-4f && eF0 < 1e-4f);
    const float smA = snap ? 1.0f : 1.0f - std::exp(-dt / 0.004f);
    float sm0[NSM], smD[NSM];
    auto glide = [&](int i, float to) {
        sm0[i] = snap ? to : sm[i];
        sm[i] = snap ? to : sm[i] + (to - sm[i]) * smA;
        smD[i] = (sm[i] - sm0[i]) / (float)(CH * 2);
    };
    glide(SM_KEYCUT, trk * ((float)keyNote - 60.0f) / 12.0f + (float)P[P_VEL_FLT] / 127.0f * (vel - 0.7f) * 2.0f + accent * 0.6f);
    float cutOct = knCut * (10.0f / 1023.0f) + vcm[NOSC].cutoff + sm[SM_KEYCUT];
    cutOct += dst[LD_CUTOFF] * 4.0f;
    float contour = (float)P[P_CONTOUR] / 127.0f * 5.0f;
    /* the emphasis as measured on a Moog ladder (KONSEQUENT 73: 4.6 * r^0.8); the cutoff shapes the loop further below */
    const float rEm = knEm / 127.0f;
    float k = clampf(4.6f * std::pow(rEm, 0.8f) * (1.0f + 0.04f * rEm) + vcm[NOSC].reso * 0.3f + dst[LD_EMPH] * 2.0f, 0.0f, 5.2f);

    /* the mixer's gains (the panel's 0..10: a curve, 5 about a quarter) */
    /* (as on KONSEQUENT 73's Moog mixer: 5 about half, past it the ladder's input is driven, a Model D's trick) */
    auto vol = [&](int v, int on) { float x = (float)P[v] / 127.0f; return P[on] ? 1.6f * std::pow(x, 1.6f) : 0.0f; };
    float gO[NOSC] = {vol(P_O1_VOL, P_O1_ON), vol(P_O2_VOL, P_O2_ON), vol(P_O3_VOL, P_O3_ON), vol(P_O4_VOL, P_O4_ON)};
    for (int i = 0; i < NOSC; i++)
        gO[i] *= vcm[i].level;
    float gN = vol(P_NOISE_VOL, P_NOISE_ON) * 0.8f, gE = vol(P_EXT_VOL, P_EXT_ON) * 3.0f;
    bool pinkN = P[P_NOISE_PINK] == 1;
    float velA = 1.0f - (float)P[P_VEL_AMP] / 127.0f * (1.0f - vel);
    float aAmt = velA * (1.0f + 0.35f * accent) * vcm[NOSC].level * clampf(1.0f + dst[LD_VOLUME] * 0.9f, 0.0f, 1.9f);
    /* the distortion */
    bool dOn = P[P_DIST_ON];
    float drive = 1.0f + 30.0f * std::pow(clampf((float)P[P_DIST] / 127.0f + dst[LD_DIST] * 0.5f, 0.0f, 1.0f), 2.0f);
    float dLvl = 2.0f * (float)P[P_DIST_LEVEL] / 127.0f;
    for (int i = 0; i < NOSC; i++)
        glide(SM_O1 + i, gO[i]);
    glide(SM_NOISE, gN);
    glide(SM_EXT, gE);
    glide(SM_AMP, aAmt);
    glide(SM_DRIVE, drive);
    glide(SM_DLVL, dLvl);
    glide(SM_DON, dOn ? 1.0f : 0.0f);
    glide(SM_MIX, mix);
    glide(SM_OMOD, oscModOn);
    glide(SM_FMOD, fltModOn);
    glide(SM_HP, P[P_FMODE] == 1 ? 1.0f : 0.0f);
    smOk = true;
    const bool dRun = sm0[SM_DON] > 0.001f || sm[SM_DON] > 0.001f, oMod = sm0[SM_OMOD] > 1e-5f || sm[SM_OMOD] > 1e-5f;
    float dHz = 600.0f * std::pow(30.0f, (float)P[P_DIST_TONE] / 127.0f);
    float dK = 1.0f - std::exp(-2.0f * PI * dHz / sr2);

    /* per sample, at twice the rate */
    const int N2 = CH * 2;
    float inc[NOSC];
    for (int i = 0; i < NOSC; i++)
        inc[i] = clampf(hzOf(semis[i]) / sr2, 0.0f, 0.45f);
    float gStart[NOSC], gStep[NOSC];
    for (int i = 0; i < NOSC; i++) {
        Osc &o = O[i];
        float tgt = o.gt;
        float d = tgt - o.g, mx = (float)N2 / (0.003f * sr2);
        float nd = clampf(d, -mx, mx);
        gStart[i] = o.g;
        gStep[i] = nd / (float)N2;
        o.g += nd;
    }
    float eAstep = (envA - eA0) / (float)N2, eFstep = (envF - eF0) / (float)N2;
    /* the knobs' and LFOs' cutoff and emphasis glide through the chunk (no steps, no zipper) */
    if (!smCut) {
        cutSm = cutOct;
        kSm = k;
        smCut = true;
    }
    const float cut0 = cutSm, cutStep = (cutOct - cutSm) / (float)N2, k0 = kSm, kStep = (k - kSm) / (float)N2;
    cutSm = cutOct;
    kSm = k;
    /* a poly voice nobody plays, its contour down at zero, sleeps: the LFOs, the drift and the knobs above go on, so it
       wakes in step with the others, but no sound is worked out (POLY 8 cost its eight voices in silence too) */
    if (isVoice) {
        asleep = gateOn || stA != 0 || eA0 > 0.0f || envA > 0.0f ? 0 : std::min(asleep + 1, 1000);
        if (asleep > 8) {
            for (int i = 0; i < NOSC; i++) {
                float p = O[i].o.ph + inc[i] * (float)N2;
                O[i].o.ph = p - std::floor(p);
            }
            std::memset(outL, 0, sizeof outL);
            fb = 0.0f;
            return;
        }
    }
    float eA = eA0, eF = eF0;
    float outBuf[CH * 2];
    float m2 = 0.0f;
    for (int s = 0; s < N2; s++) {
        eA += eAstep;
        eF += eFstep;
        const float sf = (float)(s + 1);
        auto at = [&](int i) { return sm0[i] + smD[i] * sf; };
        /* noise */
        float wn = rndF(noiseSeed);
        float noise = wn;
        if (pinkN) {                             /* (Kellet's economy pink) */
            pink[0] = 0.99765f * pink[0] + wn * 0.0990460f;
            pink[1] = 0.96300f * pink[1] + wn * 0.2965164f;
            pink[2] = 0.57000f * pink[2] + wn * 1.0526913f;
            noise = (pink[0] + pink[1] + pink[2] + wn * 0.1848f) * 0.25f;
        }
        /* oscillator 4 first: it can be a modulator */
        int wr;
        float wd;
        float o4 = O[3].o.tick(tab, O[3].w, inc[3], O[3].reset ? 0.0f : -1.0f, wr, wd);
        O[3].reset = false;
        float srcA = aOsc ? o4 : eF;
        float srcB = bNoise ? noise : lfoOut;
        const float mx = at(SM_MIX);
        float mod = (1.0f - mx) * srcA + mx * srcB;
        float pm = oMod ? fexp2(mod * at(SM_OMOD) * (4.0f / 12.0f)) : 1.0f;
        float x = 0.0f;
        for (int i = 0; i < 3; i++) {
            float y = O[i].o.tick(tab, O[i].w, clampf(inc[i] * pm, 0.0f, 0.45f), O[i].reset ? 0.0f : -1.0f, wr, wd);
            O[i].reset = false;
            x += y * at(SM_O1 + i) * (gStart[i] + gStep[i] * (float)s);
        }
        x += o4 * at(SM_O4) * (gStart[3] + gStep[3] * (float)s);
        x += noise * at(SM_NOISE) + fb * at(SM_EXT);
        /* the mixer: AC coupled, linear at playing levels, a soft and slightly lopsided limit when driven hot */
        mxHp += (x - mxHp) * mxCouple;
        x -= mxHp;
        x = (tanhA(x * 0.25f + 0.035f) - 0.0349857f) * 4.0f;
        float drv = x * 0.42f + 2e-5f * wn;   /* (the circuit's own hiss: what starts it singing) */
        m2 = std::max(m2, std::fabs(drv));
        /* the ladder: four one-poles (zero-delay), the feedback solved, the input stage saturating */
        float oct = (cut0 + cutStep * (float)(s + 1)) + contour * eF + mod * at(SM_FMOD) * 2.5f;
        const float kk = k0 + kStep * (float)(s + 1);
        float fc = clampf(20.0f * fexp2(oct), 10.0f, 0.42f * sr2);
        float g = tanW(PI * fc / sr2);
        float G = g / (1.0f + g);
        float b1 = fs[0] / (1.0f + g), b2 = fs[1] / (1.0f + g), b3 = fs[2] / (1.0f + g), b4 = fs[3] / (1.0f + g);
        float S = G * G * G * b1 + G * G * b2 + G * b3 + b4;
        float G4 = G * G * G * G;
        /* the loop gain follows the cutoff: the mids whistle, the lows and the very top less (a Moog ladder) */
        const float lo = clampf(oct, 0.0f, 10.0f);
        const float km = kk * (lo < 7.5f ? 0.8f + 0.4f * lo / 7.5f : 1.2f - 0.3f * std::min(1.0f, (lo - 7.5f) / 1.9f));
        float u = (drv * (1.0f + 0.1f * km) - km * S) / (1.0f + km * G4);
        u = tanhA(u + 1e-7f * wn);
        float y0 = u, yy[4];
        for (int st = 0; st < 4; st++) {
            float v = (y0 - fs[st]) * G;
            float y = v + fs[st];
            fs[st] = y + v;
            yy[st] = y;
            y0 = st == 0 ? tanhA(y * 1.15f) * (1.0f / 1.15f) : y;   /* (the first stage's transistors: their own warmth) */
        }
        const float hpM = at(SM_HP);
        float out = yy[3];
        if (hpM > 0.0f)                          /* (HI: the switch a quick crossfade, no pop) */
            out += hpM * (u - 4.0f * yy[0] + 6.0f * yy[1] - 4.0f * yy[2]);
        /* the VCA */
        out *= eA * at(SM_AMP) * 1.18f;   /* (the ladder after the Moog values: its level made up) */
        fb = out;
        /* DISTORTION */
        if (dRun) {
            const float dr = at(SM_DRIVE) * 0.5f;
            float d = tanhA(out * dr) / tanhA(std::min(dr, 3.0f));
            dTone += (d - dTone) * dK;
            out += at(SM_DON) * (dTone * at(SM_DLVL) - out);
        }
        outBuf[s] = out;
    }
    overN = m2 > 1.0f ? (int)(0.15f * sr / (float)CH) : std::max(0, overN - 1);
    for (int i = 0; i < 4; i++)
        fs[i] = flushDn(fs[i]);

    /* down to the host's rate */
    for (int s = 0; s < CH; s++)
        outL[s] = hbL.down(outBuf[2 * s], outBuf[2 * s + 1]);
}

void Engine::fxChunk()
{
    /* CHORUS, the JUNO-106's: one bucket brigade (MN3009, 256 stages) per side, both swept by one triangle LFO, the
     * right side's inverted; wet and dry mixed equally on each side. I: 0.513 Hz, II: 0.863 Hz, both 1.66 .. 5.35 ms;
     * I+II: a quick 9.75 Hz shimmer over 3.3 .. 3.7 ms, both sides the same. The bucket clock runs at 24 .. 77 kHz,
     * far above the audio, so the chain itself is a clean, smoothly swept delay; its colour comes from the 12 dB
     * filters before and after it (about 9 kHz) and the soft edge of a driven input. (No hold steps at the host's
     * rate and no added hiss: at 44.1 kHz those turned into a shrill whistle that swept from side to side.) */
    bool cOn = P[P_CHO_ON] && (P[P_CHO1] || P[P_CHO2]);   /* (neither I nor II pressed: no chorus, as on the Juno) */
    choMix += ((cOn ? 1.0f : 0.0f) - choMix) * 0.05f;
    int cm = P[P_CHO1] && P[P_CHO2] ? 3 : P[P_CHO2] ? 2 : 1;
    float cHz = cm == 1 ? 0.513f : cm == 2 ? 0.863f : 9.75f;
    float cLo = cm == 3 ? 0.0033f : 0.00166f, cHi = cm == 3 ? 0.0037f : 0.00535f;
    /* (the 12 dB Butterworth, as a two-pole state-variable filter: g, and the damping 1/Q = sqrt 2) */
    float cG = std::tan(PI * std::min(9000.0f, 0.45f * sr) / sr), cR2 = 1.41421356f;
    float cH = 1.0f / (1.0f + cR2 * cG + cG * cG);
    auto lp12 = [&](float in, float *z) {
        float hp = (in - (cR2 + cG) * z[0] - z[1]) * cH;
        float bp = cG * hp + z[0];
        z[0] = cG * hp + bp;
        float lp = cG * bp + z[1];
        z[1] = cG * bp + lp;
        return lp;
    };
    float volG = std::pow((float)P[P_VOLUME] / 127.0f, 2.0f) * 1.4f * exV;
    if (volSm < 0.0f) {
        volSm = volG;
        choLo = cLo;
        choHi = cHi;
    }
    const float volK = 1.0f - std::exp(-1.0f / (0.006f * sr)), choK = 1.0f - std::exp(-1.0f / (0.030f * sr));
    if (!cOn && choMix < 0.001f) {               /* (off: the next time on starts from an empty line, not an old bit of sound) */
        choL.clear();
        choIn[0] = choIn[1] = 0.0f;
        std::memset(choOut, 0, sizeof choOut);
    }
    /* the HALL: a vast, slowly moving tank (DECAY 0.8 .. 30 s, TONE its damping), the lows kept out of it */
    hallMix += ((P[P_HALL_ON] ? (float)P[P_HALL_MIX] / 127.0f : 0.0f) - hallMix) * 0.05f;
    float t60 = 0.8f * std::pow(37.5f, (float)P[P_HALL_DECAY] / 127.0f);
    float damp = 1500.0f * std::pow(9.0f, (float)P[P_HALL_TONE] / 127.0f);
    float hpK = 1.0f - std::exp(-2.0f * PI * 160.0f / sr);
    for (int s = 0; s < CH; s++) {
        float x = outL[s];
        float l = x, r = x;
        if (choMix > 0.001f) {
            float bb = lp12(x, choIn);
            bb = tanhA(bb * 1.2f) * (1.0f / 1.2f);
            choL.push(bb);
            choPh += cHz / sr;
            choPh -= std::floor(choPh);
            float tri = choPh < 0.5f ? 4.0f * choPh - 1.0f : 3.0f - 4.0f * choPh;
            choLo += (cLo - choLo) * choK;       /* (I, II, both: the sweep moves over, it doesn't jump) */
            choHi += (cHi - choHi) * choK;
            choSame += ((cm == 3 ? 1.0f : 0.0f) - choSame) * choK;
            float mid = 0.5f * (choLo + choHi), dep = 0.5f * (choHi - choLo);
            float dL = mid + dep * tri, dR = mid - dep * tri * (1.0f - 2.0f * choSame);
            float w[2] = {choL.read(dL * sr), choL.read(dR * sr)};
            for (int k = 0; k < 2; k++)
                w[k] = lp12(w[k], choOut[k]);
            l = x + choMix * w[0];
            r = x + choMix * w[1];
            l *= 1.0f - 0.29f * choMix;
            r *= 1.0f - 0.29f * choMix;
        }
        if (hallMix > 0.0005f) {
            float m = 0.5f * (l + r);
            hallHp += (m - hallHp) * hpK;
            float yl, yr;
            hall.run((m - hallHp) * 0.6f, t60, damp, yl, yr, 1.6f, 0.035f);
            float dry = 1.0f - 0.45f * hallMix;
            l = l * dry + yl * hallMix * 1.1f;
            r = r * dry + yr * hallMix * 1.1f;
        }
        volSm += (volG - volSm) * volK;
        l *= volSm;
        r *= volSm;
        /* the output stage: DC out, a guard against shrill highs, a broken number to silence, the limiter at -3 dBFS */
        float yl = l - dcxL + dcK * dcL;
        dcxL = l;
        dcL = yl;
        float yr = r - dcxR + dcK * dcR;
        dcxR = r;
        dcR = yr;
        hfL += ((yl + yr) * 0.5f - hfL) * hfK;
        float hi = (yl + yr) * 0.5f - hfL;
        hfE += (hi * hi - hfE) * 0.002f;
        float hg = hfE > 0.05f ? std::sqrt(0.05f / hfE) : 1.0f;
        yl = hfL + (yl - hfL) * hg;
        yr = hfL + (yr - hfL) * hg;
        float pk = std::max(std::fabs(yl), std::fabs(yr));
        float want = pk * limG > 0.70f ? 0.70f / pk : 1.0f;
        limG += (want - limG) * (want < limG ? limA : limK);
        if (pk * limG > 0.7079f)
            limG = 0.7079f / pk;
        outL[s] = yl * limG;
        outR[s] = yr * limG;
        meterLvl = std::max(pk * limG, meterLvl * 0.9995f);
    }
    if (!std::isfinite(outL[0]) || !std::isfinite(outR[CH - 1]) || !std::isfinite(envA)) {
        panic();
        choIn[0] = choIn[1] = 0.0f;
        std::memset(choOut, 0, sizeof choOut);
        std::memset(outL, 0, sizeof outL);
        std::memset(outR, 0, sizeof outR);
    }
}

void Engine::render(float *L, float *R, int n)
{
    keyClock += (uint32_t)n;
    for (int i = 0; i < n; i++) {
        if (gpos >= CH) {
            chunk();
            gpos = 0;
        }
        L[i] = outL[gpos];
        R[i] = outR[gpos];
        gpos++;
    }
}

int Engine::voicesAsleep() const
{
    int n = 0;
    for (int v = 0; v < polyN; v++)
        n += sub[v] != nullptr && sub[v]->asleep > 8;
    return n;
}

int Engine::voicesSounding() const
{
    int n = 0;
    if (!isVoice && polyN > 0) {               /* (poly: the voices playing) */
        for (int v = 0; v < polyN; v++)
            n += sub[v] != nullptr && sub[v]->envA > 0.001f && sub[v]->nAct > 0;
        return n;
    }
    for (auto &o : O)
        n += o.g > 0.01f && envA > 0.001f;
    return n;
}
} // namespace f5
