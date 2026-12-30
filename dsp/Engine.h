/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* The engine: a Behringer Poly D, which is a Minimoog Model D with a fourth oscillator and three ways to play them.
 *
 *   modes      MONO: all four oscillators on one note (the last). UNISON: the oscillators shared out among the notes
 *              held (one note: four, two: two each, four: one each). POLY: paraphonic, one oscillator a note. One
 *              filter, one VCA, one pair of envelopes for all: the envelopes start with the first key and close
 *              after the last. AUTO DAMP on: a key let go while others are held falls silent; off: it rings on
 *   oscillators  four band-limited oscillators, the Minimoog's six waveforms, RANGE LO .. 2', FREQUENCY +-7
 *              semitones (oscillator 1: TUNE only); OSC 4 CONTROL off: oscillator 4 leaves the keyboard (a drone,
 *              or at LO a modulator)
 *   mixer      the five sources into the filter, hot enough to overdrive it (the OVERLOAD lamp); EXT IN as on many
 *              a Minimoog: the output fed back into the mixer
 *   filter     the 24 dB transistor ladder (LO: low-pass, HI: high-pass), EMPHASIS up to self-oscillation, the
 *              contour (ADS, DECAY switch: the release as long as the decay), KEYBOARD CONTROL 1 and 2 (a third, two
 *              thirds, both: full)
 *   modulation MODULATION MIX between source A (osc 4 or the filter contour) and B (noise or the LFO), its amount the
 *              mod wheel (or pressure), onto oscillators 1-3 (OSC MODULATION) and the cutoff (FILTER MODULATION)
 *   effects    DISTORTION (drive, tone, level), the BBD CHORUS I / II / both, VOLUME
 *   play       GLIDE, TRANSPOSE, the ARPEGGIATOR, the 32-step SEQUENCER (four notes a step), the clock, MPE
 *
 * Everything runs at twice the host's rate; the modulation in chunks of 16 samples. All calls from the audio thread. */
#pragma once
#include "Dsp.h"
#include "Fx.h"
#include <cstdint>
#include <cmath>
#include "swtd_vcm.h"
#include "swtd_hall.h"
#include "Params.h"

namespace f5
{
constexpr int NOSC = 4, CH = 16, NKEYS = 32, NACT = 24;

/* the program as it sounds: a knob on its way (swtd::Glide) is between two steps. (Program's own p: whole numbers) */
struct Live : Program {
    float p[NPARAM];
    Live &operator=(const Program &o)
    {
        static_cast<Program &>(*this) = o;
        for (int i = 0; i < NPARAM; i++)
            p[i] = o.p[i];
        return *this;
    }
    void set(int i, float v)
    {
        p[i] = v;
        Program::p[i] = (int16_t)(v < 0.0f ? v - 0.5f : v + 0.5f);
    }
};

class Engine
{
public:
    Engine();
    ~Engine();
    Engine(const Engine &) = delete;
    Engine &operator=(const Engine &) = delete;
    void prepare(double sampleRate);
    void setProgram(const Program &p);
    const Program &program() const { return prog; }
    void setParam(int p, float v);
    void setVoices(int) {}
    void setQuality(int q) { quality = q ? 1 : 0; }
    void startWarmUp() { warm = 1.0f; }
    void stopWarmUp() { warm = 0.0f; }
    float warmUp() const { return warm; }
    void setTune(int coarse, int fineCents) { tuneSemis = (float)coarse + (float)fineCents * 0.01f; }
    int voiceCount() const { return NOSC; }

    void noteOn(int note, float vel);
    void setMpe(bool on) { mpe = on; }
    void noteChannel(int ch) { noteCh = ch >= 0 && ch <= 16 ? ch : 0; }
    void mpeBend(int ch, float v);
    void mpePressure(int ch, float v);
    void mpeSlide(int ch, float v);
    void noteOff(int note);
    void sustain(bool on);
    void bend(float v);
    void modWheel(float v);
    void pressure(float v);
    void breath(float) {}
    void foot(float) {}
    void expression(float v);
    void allOff();
    int keyDown(int note) const { return note >= 0 && note < 128 ? keyCount[note] : 0; }
    void panic();
    void host(bool playing, double ppq, double bpm, bool sync);

    void render(float *L, float *R, int n);

    /* the panel's buttons */
    void seqPlay(bool on);
    void seqRecord(bool on);
    void seqRest();
    void seqTie();
    void seqBack();
    void seqAccent();
    void seqToggleStep(int step);                /* a step button: the step on or a rest */
    void seqSetNote(int step, int slot, int code);   /* (code as stored: PN_REST, PN_TIE or note + 2) */
    void seqToggleAccentAt(int step);
    void seqSetLength(int n);
    int seqRecStep() const { return recStep; }
    bool seqRecording() const { return rec; }
    bool seqPlaying() const { return playing; }
    int seqTransposition() const { return seqTrans; }
    void hold(bool on);
    bool holding() const { return holdOn; }
    void storeChord() {}
    const SeqData &seqData() const { return prog.seq; }

    /* for the editor and the tests */
    int voicesSounding() const;
    int voicesAsleep() const;                    /* the poly voices that cost nothing now (for the tests) */
    float voiceLevel(int i) const { return i >= 0 && i < NOSC ? O[i].g * envA : 0.0f; }
    int oscNote(int i) const { return i >= 0 && i < NOSC ? O[i].note : -1; }
    float oscPitch(int i) const { return i >= 0 && i < NOSC ? O[i].pitch : 0.0f; }
    float oscGate(int i) const { return i >= 0 && i < NOSC ? O[i].g : 0.0f; }
    float ampEnv() const { return envA; }
    int seqStep() const;
    bool clockBeat() const;
    float bpmNow() const { return bpmCur; }
    static double stepsPerBeat(int divide);      /* (P_DIVIDE's) */
    int rrNext = 0;                              /* PARA: the oscillator whose turn it is next */
    float cutNow() const { return cutSm; }
    float lfoPhase() const { return lfoPh; }   /* (for the tests) */
    float lfoValue(int) const { return lfoOut; }
    float meter() const { return meterLvl; }
    bool overload() const { return overN > 0; }
    float limiterGain() const { return limG; }

private:
    struct Osc {
        OOsc o;
        OWave w;
        int note = -1, id = -1;                  /* the note it plays, who plays it (-1: free) */
        int ch = 0;
        float mbend = 0.0f;
        float pitch = 60.0f, target = 60.0f;     /* glided */
        float g = 0.0f, gt = 0.0f;               /* its own gate: now, target */
        float vel = 0.0f;
        uint32_t age = 0;
        float drift = 0.0f, driftT = 0.0f;
        bool reset = false;                      /* (the gate restarts it: at the next sample) */
        float dampT = -1.0f;                     /* AUTO DAMP: seconds until it is silenced (-1: not pending) */
        bool fromKey = false;                    /* (its last note came from a key, not the arp or the sequencer) */
    };
    struct Act {                                 /* a note sounding: who (a key, the arp, the sequencer), which, how hard */
        int id, note, ch;
        float vel;
        bool sus;
        bool ring;                               /* (let go with AUTO DAMP off: it rings on until a new key or the last) */
        double t;                                /* when it was struck, seconds */
    };

    Live prog;
    const float *P = prog.p;
    Osc O[NOSC];
    Act act[NACT];
    int nAct = 0;
    uint32_t ageN = 0;
    int quality = 1;
    float sr = 44100.0f, sr2 = 88200.0f, tuneSemis = 0.0f;
    const float *tab = nullptr;
    uint32_t noiseSeed = 0x2545F491u, driftSeed = 0x51F15EEDu;
    float bendV = 0, mwV = 0, prV = 0, exV = 1.0f;
    bool mpe = false;
    int noteCh = 0;
    float chBend[17] = {};
    bool susOn = false, holdOn = false;
    bool hostPlaying = false, hostSync = true;
    double hostPpq = 0.0, hostBpm = 120.0;
    float outL[CH] = {}, outR[CH] = {};
    int gpos = CH;
    int8_t keys[NKEYS];
    float keyVel[NKEYS];
    int nKeys = 0;
    unsigned char keyCount[128] = {};
    uint32_t keyClock = 0, keyAgain[128] = {};   /* the samples played, and when a key that was down came again */

    /* the envelopes (filter, loudness) */
    float envF = 0.0f, envA = 0.0f;
    int stF = 0, stA = 0;                        /* 0 idle/release, 1 attack, 2 decay/sustain, 3 down to zero, then 1 */
    void strike() { stF = stA = P[P_TRIGGER] == TR_RESET ? 3 : 1; }
    bool gateOn = false;
    float lastVel = 1.0f, accent = 0.0f;
    int keyNote = 60;                            /* the note the keyboard control follows */
    /* the LFO, the noise */
    float lfoPh = 0.0f, lfoOut = 0.0f, lfo2Ph = 0.0f, lfo2Out = 0.0f, lfoSH[2] = {0.0f, 0.0f};
    uint32_t shSeed = 0x5eed1234u;
    float lfoShape(float ph, float prevPh, int shape, int which);
    float pink[7] = {};
    /* the filter (four stages), its state */
    float fs[4] = {};
    float fb = 0.0f;                             /* EXT IN: the output a sample ago */
    HalfBand hbL, hbR;
    /* what the knobs, the wheel and the velocity set, glided over a few ms (a value a block would step: zipper) */
    enum { SM_O1, SM_O2, SM_O3, SM_O4, SM_NOISE, SM_EXT, SM_AMP, SM_DRIVE, SM_DLVL, SM_DON, SM_MIX, SM_OMOD, SM_FMOD, SM_HP,
           SM_KEYCUT, NSM };
    float sm[NSM] = {};
    bool smOk = false;
    float volSm = -1.0f, choLo = 0.0f, choHi = 0.0f, choSame = 0.0f;   /* (the same after the voices: VOLUME, the chorus's sweep) */
    /* the distortion's and the output's */
    float dTone = 0.0f, dcL = 0, dcR = 0, dcxL = 0, dcxR = 0, dcK = 0.999f;
    float limG = 1.0f, limK = 0.001f, limA = 0.03f, meterLvl = 0.0f;
    float hfL = 0, hfE = 0, hfK = 0.5f;
    int overN = 0;
    /* the chorus */
    DLine choL, choR;
    float choPh = 0.0f, choMix = 0.0f;
    float choIn[2] = {}, choOut[2][2] = {};      /* (the BBD's 12 dB filters, Butterworth: state of the one before it, and of the one after it per side) */
    /* the HALL */
    swtd::Hall hall;
    float hallMix = 0.0f, hallHp = 0.0f;
    /* VCM: a card for each oscillator, the fifth for the filter and the VCA */
    swtd_vcm_card_t vcm[NOSC + 1];
    int vcmAmt = -1;

    /* the clock, the arp, the sequencer */
    double pos = 0.0;
    float bpmCur = 120.0f;
    long stepIdx = -1;
    bool stepHigh = false;
    int8_t arpNotes[NKEYS];
    float arpVel[NKEYS];
    int arpN = 0, arpI = -1, arpDir = 1, arpPlaying = -1;
    bool arpLatched = false;
    bool playing = false, rec = false;
    int pStep = -1, recStep = 0, recHeld = 0, seqTrans = 0;
    bool recFresh = true;
    bool seqSounding = false;

    void key(int note, float vel, bool down);
    void start(int id, int note, float vel);
    void stop(int id);
    void assign();
    void clockChunk();
    void arpRebuild();
    void arpStep();
    void seqStepNext();
    void seqStopAll();
    void chunk();
    void voiceChunk();                           /* the voice: clock, contours, oscillators, filter, VCA, distortion */
    float busEnv = 0.0f;                         /* (the poly summing bus's compressor) */
    void subProg(Engine &e, bool bass = false) const;
    void fxChunk();                              /* after the voices: chorus, hall, volume, the output stage */
    void polyChunk();                            /* POLY 4 / 8: the voices, each a whole Poly D on one note, summed */
    void polyAssign();
    static constexpr int NSUB = 9, BASSV = 8;   /* (8 poly voices, and LOW SPLIT's mono bass) */
    Engine *sub[NSUB] = {};                      /* (the poly voices; made in prepare, never on the audio thread) */
    int subId[NSUB], subNote[NSUB], subCh[NSUB] = {};
    uint32_t subAge[NSUB] = {}, subRel[NSUB] = {};
    int asleep = 0;                              /* a poly voice: the chunks it has been silent (past a few it is not worked out) */
    bool isVoice = false;
    float mxHp = 0.0f, mxCouple = 0.0005f;   /* (the mixer's coupling) */
    float cutSm = 0.0f, kSm = 0.0f;
    bool smCut = false, smKnob = false, keyNew = false, lineOff = false;   /* (lineOff: a key let go as the line moved on) */
    double now = 0.0;                             /* seconds since switched on (when keys were struck) */
    float knCut = 0.0f, knEm = 0.0f;              /* (the CUTOFF and EMPHASIS knobs, glided) */
    float warm = 0.0f, warmDet[NOSC] = {}, warmT = 0.0f;   /* (the warm-up: 1 just switched on .. 0 in tune) */
    int voiceIdx = 0, polyN = 0;
    float envTime(float v, float lo, float hi) const;
};
} // namespace f5
