# PONYHOF – changes

The newest first. Pull requests put their notes under "## Unreleased"- LFO 1 and LFO 2: a SYNC key each - RATE becomes a note value (4 bars to 1/64), locked to the bar while the host plays
- Fixed: LOW SPLIT on stayed silent
- The keys light in their section's colour: orange in the mixer, effects and LOW SPLIT, green for MODE and AUTO DAMP, white for DECAY and GLIDE, red POWER
- Every switch is now an ON/OFF key in the sequencer's style (lit is on); OSC 4 / FILTER EG and NOISE / LFO as two small keys; NOISE: lit is PINK
- MODE: three small keys MONO / UNI / PARA (PARA: the original's paraphony); POLY 4 / POLY 8 from a right click on the display
, each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml).

## Unreleased
- [major] First version: a paraphonic synth in the spirit of the Behringer Poly D - four oscillators with the Minimoog's six waveforms, MONO / UNISON / PARA with AUTO DAMP, true POLY with 4 or 8 voices, the 24 dB ladder with EMPHASIS up to self-oscillation, filter and loudness contours, MODULATION MIX, feedback, distortion, the Juno-style chorus I / II / I+II, a big hall, arpeggiator and a 32-step sequencer.
- The Model D reset mod built in: each gate can restart oscillators 1+2, 3+4 and the LFO, so every note starts the same.
- VOICES: Paraphonic 4 (the four oscillators shared), Poly 4 and Poly 8 (a whole voice per note, each with its own voice card).
- Two extra LFOs on the strip: rate, amount, eight shapes (triangle, shark, saw, ramp, square, wide and narrow pulse, sample & hold) and a destination each.
- LOW SPLIT: under the split point (C3 by default) oscillator 4 plays a mono bass, above it oscillators 1-3 play the chords.
- The filter and the mixer after the values measured on a Moog ladder: emphasis curve, loop gain that follows the cutoff, the mixer driving the ladder from 5 up, the first stage's warmth.
- CHORUS with neither I nor II pressed: off, as on the Juno.
- SEQ view (in STUDIO): all 32 steps at a glance, drag a note up or down, click a step for C3, a number for the end, right click for an accent.
- Warm-up on start: about 30 seconds out of tune like a cold analog synth, shown in the display; can be switched off in GLOBALS.
- Chorus: I and II in stereo, I+II in mono as on the original, the bucket brigade's clock and a faint hiss that sits under the playing.
