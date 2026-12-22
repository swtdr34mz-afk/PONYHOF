/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz */
#include "Params.h"
#include <cstdio>
#include <cstring>

namespace f5
{
static const char *const ONOFF[] = {"Off", "On"};
static const char *const MODE[] = {"Mono", "Unison", "Para"};
const char *const RANGE_NAME[NRANGE] = {"Lo", "32'", "16'", "8'", "4'", "2'"};
const char *const WAVE_NAME[NWAVE] = {"Triangle", "Triangle-Saw", "Sawtooth", "Square", "Medium Pulse", "Narrow Pulse"};
/* oscillator 4: the triangle-saw is a reverse saw there (the manual) */
static const char *const WAVE4_NAME[NWAVE] = {"Triangle", "Reverse Saw", "Sawtooth", "Square", "Medium Pulse", "Narrow Pulse"};
static const char *const SRC_A[] = {"Osc 4", "Filter EG"};
static const char *const SRC_B[] = {"Noise", "LFO"};
static const char *const FMODE[] = {"Lo", "Hi"};
static const char *const NOISE[] = {"White", "Pink"};
static const char *const LFOSH[] = {"Triangle", "Shark", "Sawtooth", "Ramp", "Square", "Wide Pulse", "Narrow Pulse", "Sample & Hold"};
static const char *const VOICES[] = {"Paraphonic", "Poly 4", "Poly 8"};
static const char *const TRIGGER[] = {"Single", "Multi", "Reset"};
static const char *const LFODEST[] = {"Pitch", "Osc 4", "Cutoff", "Emphasis", "Loudness", "Distortion"};
static const char *const TRANSP[] = {"Down", "Norm", "Up"};
static const char *const ARPMODE[] = {"Up", "Down", "Up+Down", "Random", "As Played"};
const char *const DIVIDE_NAME[NDIVIDE] = {"1/2", "1/4", "1/8", "1/8 Dot", "1/8 T", "1/16", "1/16 T", "1/32"};

#define N(id, name, lo, hi, def) {id, name, lo, hi, def, K_NUM, nullptr}
#define T(id, name, def) {id, name, 0, 127, def, K_TENTH, nullptr}
#define C(id, name, n, def, list) {id, name, 0, (n) - 1, def, K_CHOICE, list}
#define B(id, name, def) {id, name, 0, 1, def, K_ONOFF, ONOFF}

const ParamDef PARAMS[NPARAM] = {
    {"tune", "Tune", -250, 250, 0, K_CENTS, nullptr},   /* (the manual: +-2.5 semitones) */
    T("glide", "Glide", 40),
    T("modmix", "Modulation Mix", 0),
    B("osc_mod", "Oscillator Modulation", 0),
    C("mode", "Mode", NMODE, MD_POLY, MODE),
    B("auto_damp", "Auto Damp", 1),
    C("modsrc_a", "Mod Source A", 2, 0, SRC_A),
    C("modsrc_b", "Mod Source B", 2, 1, SRC_B),
    C("o1_range", "Osc 1 Range", NRANGE, RG_8, RANGE_NAME),
    C("o1_wave", "Osc 1 Waveform", NWAVE, WF_SAW, WAVE_NAME),
    C("o2_range", "Osc 2 Range", NRANGE, RG_8, RANGE_NAME),
    {"o2_freq", "Osc 2 Frequency", -700, 700, 0, K_FREQ, nullptr},
    C("o2_wave", "Osc 2 Waveform", NWAVE, WF_SAW, WAVE_NAME),
    C("o3_range", "Osc 3 Range", NRANGE, RG_8, RANGE_NAME),
    {"o3_freq", "Osc 3 Frequency", -700, 700, 0, K_FREQ, nullptr},
    C("o3_wave", "Osc 3 Waveform", NWAVE, WF_SAW, WAVE_NAME),
    C("o4_range", "Osc 4 Range", NRANGE, RG_8, RANGE_NAME),
    {"o4_freq", "Osc 4 Frequency", -700, 700, 0, K_FREQ, nullptr},
    C("o4_wave", "Osc 4 Waveform", NWAVE, WF_SAW, WAVE4_NAME),
    B("o4_key", "Osc 4 Control", 1),
    T("o1_vol", "Osc 1 Volume", 64), B("o1_on", "Osc 1 On", 1),
    T("o2_vol", "Osc 2 Volume", 64), B("o2_on", "Osc 2 On", 1),
    T("o3_vol", "Osc 3 Volume", 64), B("o3_on", "Osc 3 On", 1),
    T("o4_vol", "Osc 4 Volume", 64), B("o4_on", "Osc 4 On", 1),
    T("ext_vol", "Feedback Volume", 0), B("ext_on", "Feedback On", 0),
    T("noise_vol", "Noise Volume", 0), B("noise_on", "Noise On", 0),
    C("noise_pink", "Noise Color", 2, 0, NOISE),
    C("fmode", "Filter Mode", 2, 0, FMODE),
    B("fmod", "Filter Modulation", 0),
    B("kb1", "Keyboard Control 1", 0),
    B("kb2", "Keyboard Control 2", 0),
    {"cutoff", "Cutoff Frequency", 0, 1023, 640, K_CUTOFF, nullptr},
    T("emph", "Emphasis", 0),
    T("contour", "Amount of Contour", 0),
    T("fe_att", "Filter Attack", 0), T("fe_dec", "Filter Decay", 64), T("fe_sus", "Filter Sustain", 127),
    B("decay_sw", "Decay", 0),
    T("ae_att", "Loudness Attack", 0), T("ae_dec", "Loudness Decay", 64), T("ae_sus", "Loudness Sustain", 127),
    T("dist", "Distortion", 0), T("dist_tone", "Distortion Tone", 64), T("dist_level", "Distortion Level", 64),
    B("dist_on", "Distortion On", 0),
    B("cho1", "Chorus I", 1), B("cho2", "Chorus II", 0), B("cho_on", "Chorus On", 0),
    T("pnl_volume", "Output Volume", 96),
    T("hall_decay", "Hall Decay", 80), T("hall_tone", "Hall Tone", 64), T("hall_mix", "Hall Mix", 40),
    B("hall_on", "Hall On", 0),
    T("lfo_rate", "LFO Rate", 60),
    C("lfo_shape", "LFO Shape", NLFOSHAPE, LS_TRI, LFOSH),
    B("glide_on", "Glide On", 0),
    C("oct_transpose", "Octave Transpose", 3, 1, TRANSP),
    N("pb_range", "Bend Range", 1, 12, 2),
    N("bpm", "Tempo", 30, 300, 120),
    C("divide", "Clock Divide", NDIVIDE, DV_16, DIVIDE_NAME),
    N("gate", "Gate Length", 5, 100, 50),
    N("swing", "Swing", 0, 100, 0),
    B("arp_on", "Arpeggiator", 0),
    C("arp_mode", "Arp Mode", NARPMODE, AM_UP, ARPMODE),
    N("arp_oct", "Arp Octaves", 1, 4, 1),
    B("seq_play", "Sequencer Play", 0),
    T("vel_amp", "Velocity > Loudness", 0),
    T("vel_flt", "Velocity > Filter", 0),
    T("vcm", "VCM", 60),
    T("drift", "Drift", 30),
    B("rst_12", "Reset Osc 1+2", 0), B("rst_34", "Reset Osc 3+4", 0), B("rst_lfo", "Reset LFO", 0),
    C("lfo_dest", "LFO 1 Destination", NLFODEST, LD_PITCH, LFODEST), N("lfo_amt", "LFO 1 Amount", -64, 63, 0),
    T("lfo2_rate", "LFO 2 Rate", 40), C("lfo2_shape", "LFO 2 Shape", NLFOSHAPE, LS_TRI, LFOSH),
    C("lfo2_dest", "LFO 2 Destination", NLFODEST, LD_CUTOFF, LFODEST), N("lfo2_amt", "LFO 2 Amount", -64, 63, 0),
    B("split_on", "Low Split", 0), {"split_note", "Split Point", 24, 96, 48, K_NOTE, nullptr},
    C("voices", "Voices", NVOICES, VC_PARA4, VOICES),
    B("lfo_sync", "LFO 1 Sync", 0), B("lfo2_sync", "LFO 2 Sync", 0),
    C("trigger", "Trigger", NTRIGGER, TR_SINGLE, TRIGGER),
};

const float LFO_SYNC_BEATS[NLFOSYNC] = {16.0f, 8.0f, 4.0f, 2.0f, 1.0f, 2.0f / 3.0f, 0.5f, 1.0f / 3.0f, 0.25f, 1.0f / 6.0f, 0.125f, 1.0f / 16.0f};
const char *const LFO_SYNC_NAME[NLFOSYNC] = {"4 bars", "2 bars", "1 bar", "1/2", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "1/64"};

void paramText(int p, int v, char *out, int n)
{
    const ParamDef &d = PARAMS[p];
    switch (d.kind) {
    case K_SIGNED: std::snprintf(out, (size_t)n, v > 0 ? "+%d" : "%d", v); break;
    case K_CHOICE:
    case K_ONOFF: std::snprintf(out, (size_t)n, "%s", d.choice[v < d.lo ? d.lo : v > d.hi ? d.hi : v]); break;
    case K_TENTH: std::snprintf(out, (size_t)n, "%.1f", (double)v * 10.0 / 127.0); break;
    case K_FREQ: std::snprintf(out, (size_t)n, "%+.2f st", (double)v / 100.0); break;
    case K_CUTOFF: std::snprintf(out, (size_t)n, "%+.2f", ((double)v / 1023.0) * 8.0 - 4.0); break;
    case K_CENTS: std::snprintf(out, (size_t)n, "%+d ct", v); break;
    case K_NOTE: {   /* (a key by name, middle C = C3, as in the sequencer's display) */
        static const char *const nm[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
        std::snprintf(out, (size_t)n, "%s%d", nm[((v % 12) + 12) % 12], v / 12 - 2);
        break;
    }
    default: std::snprintf(out, (size_t)n, "%d", v);
    }
}

void seqClear(SeqData &s) { std::memset(&s, 0, sizeof s); }

void programInit(Program &p)
{
    std::memset(&p, 0, sizeof p);
    std::snprintf(p.name, NAME_LEN, "Init Patch");
    for (int i = 0; i < NPARAM; i++)
        p.p[i] = (int16_t)PARAMS[i].def;
    seqClear(p.seq);
}
} // namespace f5
