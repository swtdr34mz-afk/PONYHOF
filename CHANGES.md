# PONYHOF – changes

The newest first. Pull requests put their notes under "## Unreleased", each point on one line (the notes go into the
Discord post as they are; `[minor]` / `[major]` on a line for a bigger version step, `<!-- no-announce -->` for no
post), and leave VERSION alone. After the merge into main the release is made by itself (auto-release.yml).

## Unreleased
- [minor] New: drag your sequence into the DAW. Beside STUDIO, and in STUDIO > SEQ, are two keys, WAV and MIDI: hold one and drop it on a track. MIDI is the notes with gate, swing, ties and accents, WAV is the sequence as you hear it, ready to loop

## 2.7
- Fix: a note no longer rings on forever when a DAW sends its note-on twice

## 2.6
- The BACK and TIE keys no longer take each other's clicks at the edge.
- D4WN: PONYHOF brings its own tile, colours and tip.

## 2.5
- POLY 8: the voices nobody plays no longer cost CPU. Eight voices used to be calculated in silence too. <!-- no-announce -->

## 2.4
- Turning a knob or automating it is smooth now: levels, effects and modulation amounts no longer move in small steps <!-- no-announce -->

## 2.3
- Windows: the open window needs less CPU while knobs move, by automation or MIDI. It looks the same as before. <!-- no-announce -->
- While you drag the window's corner the panel is only stretched, and drawn sharp again the moment you stop. <!-- no-announce -->

## 2.2
- STUDIO, SEQ view: TEMPO, GATE and SWING right above the steps, with SEQ PLAY and the note value, so a pattern is edited and timed in one place
- The SEQ view shows the tempo that is really running, also when it comes from the host
- SEQ view: the note names and the help line are brighter and easy to read

## 2.1
- Three new SIGNATURE sounds: Nachtritt (a dark paraphonic pluck for chords and lines), Morgennebel (a paraphonic pad whose chords glide into each other) and Hufschlag (the classic three-saw Moog bass: mono, the filter almost shut and torn open by the contour, sliding when played legato). They replace the old ones, one of which overdrove badly on single notes
- The same key struck again always sounds: with the pedal down, or when a DAW's repeated notes overlap (strikes went missing in MONO, UNISON, PARA and POLY)
- PARA: a line played legato hands over at once, two notes no longer growl on together after each change
- No more zipper noise or pops: mixer, VOLUME, DISTORTION, HI/LO, chorus I/II, mod wheel and velocity all glide to their new value
- POLY 4 / 8: each note bends on its own with MPE, and the sequencer's ACCENT works
- ARP: switched on with keys held it takes them; no notes left playing after the sequencer or a preset change
- No hanging note with AUTO DAMP off and the sustain pedal, or after the host stops the audio

## 2.0
- New: TRIGGER - right click the display (or STUDIO, PLAYER). SINGLE is the original's way (MONO plays legato), MULTI starts the contours again with every key, RESET starts them from zero with every key. Your projects stay on SINGLE and sound as before

## 1.9
- MIDI Learn keeps the channel: the same CC on two channels can drive two controls (CH1 CC45 and CH2 CC45); older learned CCs still answer on every channel

## 1.8
- OSC 4: the reverse saw (second position on the WAVE knob) sounds again - it was silent

## 1.7
- SELECT and VALUE turn with each detent now, as a real encoder
- Knobs less touchy: a full turn takes 300 pixels of drag (was 220), and RANGE, WAVEFORM and the LFO's SHAPE and DESTINATION step about every 45 pixels (was 7)

## 1.6
- MIDI clock in: the standalone (and any host that sends clock) follows an external clock's tempo, START / STOP and song position, so LFO SYNC, the arpeggiator and the sequencer lock to a drum machine or hardware sequencer

## 1.5
- LOW SPLIT now follows AUTO DAMP like the rest: a chord let go rings out whole, a new key ends what still rings
- LOW SPLIT works in POLY 4 / 8 too: the bass under the split on oscillator 4, mono, the chords over it on oscillators 1-3

## 1.4
- PARA: a new key after a chord no longer brings the chord's ringing notes back up with it; with AUTO DAMP off, a new key ends the notes let go that rang on, as on the original
- PARA with AUTO DAMP: a chord let go rings out whole; before, only its last key rang on (a different one each time)

## 1.3
- CUTOFF and EMPHASIS glide smoothly when turned or automated, no more stepping
- PARA: striking the same key again while it still rings stays on its oscillator, no more click on quick repeats
- POLY 4 / 8: a gentle compressor on the voice sum, so full chords no longer pile up into the limiter and single notes come out louder
- POLY 4 / 8: a key in the very first moment after loading now plays all four oscillators, not OSC 1 alone
- Init patch: the mixer starts clean at 5 instead of 8 (turn it up for the filter overdrive)
- LOW SPLIT: the split point shows as a note name (C2, C#3, ...) and starts at C2

## 1.2
- Chorus rebuilt after the Juno-106's: a clean, smoothly swept bucket-brigade delay with its 12 dB filters, no more shrill whistle sweeping from side to side (heard at 44.1 kHz)

## 1.1
- PARA: each new note takes the next oscillator in turn, as on the hardware - a single line from the keys, the arpeggiator or the sequencer now steps through oscillators 1 to 4 (give them different waves for the classic wave sequencing)

## 1.0
- First version: a paraphonic synth in the spirit of the Behringer Poly D - four oscillators with the Minimoog's six waveforms, MONO / UNISON / PARA with AUTO DAMP, true POLY with 4 or 8 voices (a right click on the display), the 24 dB ladder with EMPHASIS up to self-oscillation, filter and loudness contours, MODULATION MIX, feedback, distortion, the Juno-style chorus I / II / I+II, a big hall, arpeggiator and a 32-step sequencer.
- The filter and the mixer after the values measured on a Moog ladder: emphasis curve, loop gain that follows the cutoff, the mixer driving the ladder hard.
- Two extra LFOs on the strip: rate, amount, eight shapes, a destination and a SYNC key each (4 bars to 1/64, on the bar while the host plays).
- LOW SPLIT: under the split point (C3 by default) oscillator 4 plays a mono bass, above it oscillators 1-3 play the chords.
- The Model D reset mod built in: each gate can restart oscillators 1+2, 3+4 and the LFO.
- Every switch an ON/OFF key that lights in its section's colour.
- STUDIO view with every setting on one page, and a SEQ view for all 32 steps.
- Warm-up on start: about 30 seconds out of tune like a cold analog synth (off in GLOBALS).

