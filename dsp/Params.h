/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
/* The parameters, laid out as the panel of a Behringer Poly D (a Minimoog with a fourth oscillator, played mono,
 * unison or paraphonic): CONTROLLERS (tune, glide, modulation mix and its two sources, the mode, AUTO DAMP),
 * the OSCILLATOR BANK (four, each RANGE, FREQUENCY, WAVEFORM; OSC 4 CONTROL), the MIXER (four volumes, EXT IN,
 * noise white/pink), the FILTER (the 24 dB ladder, LO/HI, its contour) and the LOUDNESS CONTOUR (ADS, DECAY switch
 * for the release), DISTORTION, CHORUS I/II, the clock with the arpeggiator and the sequencer. Every value an
 * integer; most knobs 0..127 (the panel's 0..10), the cutoff 0..1023. */
#pragma once
#include <cstdint>

namespace f5
{
/* ------------------------------------------------------------------ choices --- */
enum Mode { MD_MONO, MD_UNI, MD_POLY, NMODE };
enum Range { RG_LO, RG_32, RG_16, RG_8, RG_4, RG_2, NRANGE };
/* the Minimoog's six: triangle, shark tooth (triangle-saw), sawtooth, square, wide and narrow rectangle */
enum Waveform { WF_TRI, WF_SHARK, WF_SAW, WF_SQUARE, WF_WIDE, WF_NARROW, NWAVE };
enum LfoShape { LS_TRI, LS_SHARK, LS_SAW, LS_RAMP, LS_SQUARE, LS_WIDE, LS_NARROW, LS_SH, NLFOSHAPE };
/* a synced LFO's cycle in beats, RATE across them from slow to fast */
constexpr int NLFOSYNC = 12;
extern const float LFO_SYNC_BEATS[NLFOSYNC];
extern const char *const LFO_SYNC_NAME[NLFOSYNC];
enum Voices { VC_PARA4, VC_POLY4, VC_POLY8, NVOICES };
/* SINGLE: as on the original (MONO legato, UNISON and PARA struck again by each key); MULTI: each key strikes, in MONO
 * too; RESET: each key strikes from zero */
enum Trigger { TR_SINGLE, TR_MULTI, TR_RESET, NTRIGGER };
enum LfoDest { LD_PITCH, LD_OSC4, LD_CUTOFF, LD_EMPH, LD_VOLUME, LD_DIST, NLFODEST };
enum ArpMode { AM_UP, AM_DOWN, AM_UPDOWN, AM_RANDOM, AM_ASSIGN, NARPMODE };
enum Divide { DV_HALF, DV_QTR, DV_8, DV_8D, DV_8T, DV_16, DV_16T, DV_32, NDIVIDE };

/* ------------------------------------------------------------- the parameters --- */
enum Param {
    /* CONTROLLERS */
    P_TUNE, P_GLIDE, P_MODMIX, P_OSC_MOD, P_MODE, P_AUTODAMP, P_MODSRC_A, P_MODSRC_B,
    /* OSCILLATOR BANK (oscillator 1 has no FREQUENCY knob: TUNE is its) */
    P_O1_RANGE, P_O1_WAVE,
    P_O2_RANGE, P_O2_FREQ, P_O2_WAVE,
    P_O3_RANGE, P_O3_FREQ, P_O3_WAVE,
    P_O4_RANGE, P_O4_FREQ, P_O4_WAVE, P_O4_KEY,
    /* MIXER */
    P_O1_VOL, P_O1_ON, P_O2_VOL, P_O2_ON, P_O3_VOL, P_O3_ON, P_O4_VOL, P_O4_ON,
    P_EXT_VOL, P_EXT_ON, P_NOISE_VOL, P_NOISE_ON, P_NOISE_PINK,
    /* FILTER */
    P_FMODE, P_FMOD, P_KB1, P_KB2, P_CUTOFF, P_EMPH, P_CONTOUR,
    P_FE_ATT, P_FE_DEC, P_FE_SUS, P_DECAY_SW,
    /* LOUDNESS CONTOUR */
    P_AE_ATT, P_AE_DEC, P_AE_SUS,
    /* DISTORTION, CHORUS, OUTPUT */
    P_DIST, P_DIST_TONE, P_DIST_LEVEL, P_DIST_ON,
    P_CHO1, P_CHO2, P_CHO_ON, P_VOLUME,
    /* HALL (in the spirit of a Mercury7: huge, slow, moving) */
    P_HALL_DECAY, P_HALL_TONE, P_HALL_MIX, P_HALL_ON,
    /* the left-hand panel: LFO, GLIDE on, TRANSPOSE; the wheels' range */
    P_LFO_RATE, P_LFO_SHAPE, P_GLIDE_ON, P_TRANSPOSE, P_PB_RANGE,
    /* CLOCK, ARPEGGIATOR, SEQUENCER */
    P_BPM, P_DIVIDE, P_GATE, P_SWING, P_ARP_ON, P_ARP_MODE, P_ARP_OCT, P_SEQ_PLAY,
    /* off the panel (the STUDIO view): velocity onto loudness and filter, VCM, the drift */
    P_VEL_AMP, P_VEL_FLT, P_VCM, P_DRIFT,
    /* the Model D mod: the oscillators and the LFO restarted by each gate */
    P_RST_12, P_RST_34, P_RST_LFO,
    P_LFO_DEST, P_LFO_AMT, P_LFO2_RATE, P_LFO2_SHAPE, P_LFO2_DEST, P_LFO2_AMT, P_SPLIT_ON, P_SPLIT_NOTE, P_VOICES,
    P_LFO_SYNC, P_LFO2_SYNC,   /* the LFOs on the tempo (RATE: a note value) */
    P_TRIGGER,                 /* what a new key does to the contours */
    NPARAM
};

enum Kind : uint8_t {
    K_NUM,      /* a number as it is */
    K_SIGNED,   /* with its sign (+12, -3) */
    K_CHOICE,   /* a name from the list */
    K_ONOFF,
    K_TENTH,    /* 0..127 shown as the panel's 0.0 .. 10.0 */
    K_FREQ,     /* an oscillator's FREQUENCY: -7 .. +7 semitones */
    K_CUTOFF,   /* the cutoff: the panel's -4 .. +4 */
    K_CENTS, K_NOTE
};

struct ParamDef {
    const char *id;           /* the host's id (stable: saved projects) */
    const char *name;         /* the host's and the display's name */
    int lo, hi, def;
    Kind kind;
    const char *const *choice;
};

extern const ParamDef PARAMS[NPARAM];
extern const char *const DIVIDE_NAME[NDIVIDE];
extern const char *const RANGE_NAME[NRANGE];
extern const char *const WAVE_NAME[NWAVE];
void paramText(int p, int v, char *out, int n);

/* the sequencer: in the program, not host parameters (32 steps as the Poly D's, four notes a step) */
constexpr int SEQ_STEPS = 32, SEQ_NOTES = 4;
constexpr uint8_t PN_REST = 0, PN_TIE = 1;          /* a step's note slot: 0 rest, 1 tie, else note + 2 */
struct SeqData {
    uint8_t note[SEQ_STEPS][SEQ_NOTES];
    uint8_t vel[SEQ_STEPS][SEQ_NOTES];
    uint8_t accent[SEQ_STEPS];
    uint8_t length;                                 /* steps (0: none recorded) */
};
void seqClear(SeqData &s);

constexpr int NAME_LEN = 20;
struct Program {
    char name[NAME_LEN];
    int16_t p[NPARAM];
    SeqData seq;
};
void programInit(Program &p);                        /* the INIT PATCH */

} // namespace f5
