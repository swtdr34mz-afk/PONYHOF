/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PONYHOF) */
/* PONYHOF's factory: the INIT PATCH to start from and three SIGNATURE sounds to learn from (a poly, a pad, a bass), each
 * the Poly D's way - the mixer pushed into the ladder, the contour doing the talking, a touch of distortion, the chorus
 * where a Juno would have it. The rest is the player's to make.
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
        /* POLY: paraphonic brass-strings, four saws a voice apart in tune, the filter opening and settling, chorus I */
        {"SIG Paraphony",
         {{P_MODE, MD_POLY}, {P_O1_WAVE, WF_SAW}, {P_O2_WAVE, WF_SAW}, {P_O3_WAVE, WF_SHARK}, {P_O4_WAVE, WF_WIDE},
          {P_O2_FREQ, 6}, {P_O3_FREQ, -5}, {P_O4_FREQ, 3},
          {P_O1_VOL, 108}, {P_O2_VOL, 104}, {P_O3_VOL, 100}, {P_O4_VOL, 96},
          {P_CUTOFF, 470}, {P_EMPH, 38}, {P_CONTOUR, 74}, {P_KB1, 1},
          {P_FE_ATT, 46}, {P_FE_DEC, 78}, {P_FE_SUS, 52}, {P_DECAY_SW, 1},
          {P_AE_ATT, 22}, {P_AE_DEC, 90}, {P_AE_SUS, 116},
          {P_DIST, 22}, {P_DIST_TONE, 80}, {P_DIST_LEVEL, 66}, {P_DIST_ON, 1},
          {P_CHO_ON, 1}, {P_CHO1, 1}, {P_CHO2, 0}, {P_GLIDE, 18}, {P_GLIDE_ON, 1}, {P_VEL_FLT, 40}, {P_VCM, 70}, {P_DRIFT, 40}}},
        /* PAD: unison wide and slow, the LFO breathing in the filter, chorus I+II's shimmer off, II on */
        {"SIG Weidezaun Pad",
         {{P_MODE, MD_UNI}, {P_O1_WAVE, WF_SAW}, {P_O2_WAVE, WF_SAW}, {P_O3_WAVE, WF_TRI}, {P_O4_WAVE, WF_SAW},
          {P_O1_RANGE, RG_8}, {P_O2_RANGE, RG_8}, {P_O3_RANGE, RG_4}, {P_O4_RANGE, RG_16},
          {P_O2_FREQ, 9}, {P_O3_FREQ, -4}, {P_O4_FREQ, -7},
          {P_O1_VOL, 100}, {P_O2_VOL, 100}, {P_O3_VOL, 70}, {P_O4_VOL, 82}, {P_NOISE_VOL, 30}, {P_NOISE_ON, 1}, {P_NOISE_PINK, 1},
          {P_CUTOFF, 520}, {P_EMPH, 30}, {P_CONTOUR, 40}, {P_KB1, 1},
          {P_FE_ATT, 96}, {P_FE_DEC, 104}, {P_FE_SUS, 70}, {P_DECAY_SW, 1},
          {P_AE_ATT, 92}, {P_AE_DEC, 110}, {P_AE_SUS, 120},
          {P_MODSRC_B, 1}, {P_MODMIX, 127}, {P_FMOD, 1}, {P_LFO_RATE, 34},
          {P_CHO_ON, 1}, {P_CHO1, 0}, {P_CHO2, 1}, {P_AUTODAMP, 0}, {P_VCM, 80}, {P_DRIFT, 55}}},
        /* BASS: the Minimoog's own - mono, three oscillators an octave apart, the ladder hot, a quick contour, a hair of glide */
        {"SIG Ackergaul Bass",
         {{P_MODE, MD_MONO}, {P_O1_WAVE, WF_SAW}, {P_O2_WAVE, WF_SQUARE}, {P_O3_WAVE, WF_SAW}, {P_O4_WAVE, WF_TRI},
          {P_O1_RANGE, RG_16}, {P_O2_RANGE, RG_16}, {P_O3_RANGE, RG_32}, {P_O4_RANGE, RG_8},
          {P_O2_FREQ, 4}, {P_O3_FREQ, -3},
          {P_O1_VOL, 127}, {P_O2_VOL, 118}, {P_O3_VOL, 112}, {P_O4_VOL, 0}, {P_O4_ON, 0},
          {P_CUTOFF, 330}, {P_EMPH, 54}, {P_CONTOUR, 86}, {P_KB1, 1}, {P_KB2, 0},
          {P_FE_ATT, 0}, {P_FE_DEC, 62}, {P_FE_SUS, 30}, {P_DECAY_SW, 1},
          {P_AE_ATT, 0}, {P_AE_DEC, 80}, {P_AE_SUS, 104},
          {P_DIST, 30}, {P_DIST_TONE, 54}, {P_DIST_LEVEL, 70}, {P_DIST_ON, 1},
          {P_GLIDE, 22}, {P_GLIDE_ON, 1}, {P_VEL_AMP, 30}, {P_VEL_FLT, 50}, {P_VCM, 60}, {P_DRIFT, 25}}},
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
