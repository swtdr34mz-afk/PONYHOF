/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PONYHOF) */
/* PONYHOF's factory: the INIT PATCH to start from and three SIGNATURE sounds to learn from (a poly, a pad, a bass), each
 * the Poly D's way: poly and pad paraphonic (four oscillators, one filter), the bass mono. Dark and clean into the
 * ladder; movement, contour, chorus and hall make them. The rest is the player's to make.
 * Units: CUTOFF 0..1023 over ten octaves from 20 Hz (500 about 600 Hz, 700 2.4 kHz); the knobs 0..127 = 0..10. */
#include "Presets.h"
#include <cstdio>
#include <utility>
#include <vector>

namespace f5
{
namespace
{
using KV = std::pair<int, int>;
struct Def {
    const char *name;
    std::vector<KV> kv;
};

Program make(const Def &d)
{
    Program p;
    programInit(p);
    std::snprintf(p.name, NAME_LEN, "%s", d.name);
    for (auto &kv : d.kv)
        p.p[kv.first] = (int16_t)kv.second;
    return p;
}

std::vector<Def> defs()
{
    return {
        {"Init Patch", {}},
        /* POLY (PARA): a dark, round pluck for chords and single lines. The four oscillators nearly alike, so a line
           that goes round them keeps its colour; a quick filter contour, harder keys open it further; an LFO over
           four bars moves the filter; chorus I and a short, quiet hall */
        {"SIG Nachtritt",
         {{P_MODE, MD_POLY}, {P_VOICES, VC_PARA4},
          {P_O1_WAVE, WF_SAW}, {P_O2_WAVE, WF_SAW}, {P_O3_WAVE, WF_SAW}, {P_O4_WAVE, WF_SAW},
          {P_O2_FREQ, 5}, {P_O3_FREQ, -4}, {P_O4_FREQ, 2},
          {P_O1_VOL, 56}, {P_O2_VOL, 56}, {P_O3_VOL, 56}, {P_O4_VOL, 56},
          {P_CUTOFF, 384}, {P_EMPH, 26}, {P_CONTOUR, 88}, {P_KB1, 1},
          {P_FE_ATT, 6}, {P_FE_DEC, 72}, {P_FE_SUS, 26}, {P_DECAY_SW, 1},
          {P_AE_ATT, 10}, {P_AE_DEC, 78}, {P_AE_SUS, 84},
          {P_LFO_DEST, LD_CUTOFF}, {P_LFO_SHAPE, LS_TRI}, {P_LFO_SYNC, 1}, {P_LFO_RATE, 0}, {P_LFO_AMT, 6},
          {P_CHO_ON, 1}, {P_CHO1, 1}, {P_CHO2, 0}, {P_HALL_ON, 1}, {P_HALL_MIX, 26}, {P_HALL_DECAY, 40}, {P_HALL_TONE, 44},
          {P_VOLUME, 127}, {P_VEL_FLT, 60}, {P_VEL_AMP, 34}, {P_VCM, 70}, {P_DRIFT, 45}}},
        /* PAD (PARA): chords that melt. GLIDE carries each oscillator from the old chord's note to the new one's, one
           slow filter breathes over all four; two LFOs that never meet again; chorus II, a wide dark hall */
        {"SIG Morgennebel",
         {{P_MODE, MD_POLY}, {P_VOICES, VC_PARA4},
          {P_O1_WAVE, WF_SAW}, {P_O2_WAVE, WF_SHARK}, {P_O3_WAVE, WF_SAW}, {P_O4_WAVE, WF_SHARK},
          {P_O2_FREQ, 7}, {P_O3_FREQ, -6}, {P_O4_FREQ, -3},
          {P_O1_VOL, 58}, {P_O2_VOL, 66}, {P_O3_VOL, 58}, {P_O4_VOL, 60},
          {P_CUTOFF, 432}, {P_EMPH, 22}, {P_CONTOUR, 40}, {P_KB1, 1},
          {P_FE_ATT, 88}, {P_FE_DEC, 100}, {P_FE_SUS, 62}, {P_DECAY_SW, 1},
          {P_AE_ATT, 78}, {P_AE_DEC, 94}, {P_AE_SUS, 112},
          {P_LFO_DEST, LD_CUTOFF}, {P_LFO_SHAPE, LS_SHARK}, {P_LFO_RATE, 14}, {P_LFO_AMT, 9},
          {P_LFO2_DEST, LD_VOLUME}, {P_LFO2_SHAPE, LS_SHARK}, {P_LFO2_RATE, 23}, {P_LFO2_AMT, 7},
          {P_CHO_ON, 1}, {P_CHO1, 0}, {P_CHO2, 1}, {P_HALL_ON, 1}, {P_HALL_MIX, 52}, {P_HALL_DECAY, 74}, {P_HALL_TONE, 40},
          {P_GLIDE_ON, 1}, {P_GLIDE, 78}, {P_VOLUME, 124}, {P_VEL_FLT, 30}, {P_VCM, 80}, {P_DRIFT, 60}}},
        /* BASS (MONO): the Minimoog's own recipe. Saws at 16', 16' and 32' a few cents apart and left to run free, so no
           two notes are the same; the filter almost shut, the contour tearing it open and falling back (a hair of
           attack: the "wow"); the mixer warm; a little of the output fed back into it (EXT IN), the old headphone
           trick; no effects. Harder keys bark, legato slides without a new attack */
        {"SIG Hufschlag",
         {{P_MODE, MD_MONO}, {P_VOICES, VC_PARA4},
          {P_O1_WAVE, WF_SAW}, {P_O2_WAVE, WF_SAW}, {P_O3_WAVE, WF_SAW}, {P_O4_WAVE, WF_SQUARE},
          {P_O1_RANGE, RG_16}, {P_O2_RANGE, RG_16}, {P_O3_RANGE, RG_32}, {P_O4_RANGE, RG_16},
          {P_O2_FREQ, 7}, {P_O3_FREQ, -4}, {P_O4_FREQ, 0},
          {P_O1_VOL, 84}, {P_O2_VOL, 78}, {P_O3_VOL, 70}, {P_O4_VOL, 44},
          {P_EXT_ON, 1}, {P_EXT_VOL, 50},
          {P_CUTOFF, 245}, {P_EMPH, 56}, {P_CONTOUR, 118}, {P_KB1, 1},
          {P_FE_ATT, 20}, {P_FE_DEC, 65}, {P_FE_SUS, 40}, {P_DECAY_SW, 1},
          {P_AE_ATT, 6}, {P_AE_DEC, 56}, {P_AE_SUS, 116},
          {P_GLIDE_ON, 1}, {P_GLIDE, 56}, {P_VOLUME, 104}, {P_VEL_AMP, 20}, {P_VEL_FLT, 50}, {P_VCM, 70}, {P_DRIFT, 40}}},
    };
}
const std::vector<Program> &factory()
{
    static const std::vector<Program> v = [] {
        std::vector<Program> r;
        for (auto &d : defs())
            r.push_back(make(d));
        return r;
    }();
    return v;
}
} // namespace

const int NFACTORY = 4;
const Program *const FACTORY = factory().data();
const int NLEGACY = 0;
const Program *const LEGACY = nullptr;
} // namespace f5
