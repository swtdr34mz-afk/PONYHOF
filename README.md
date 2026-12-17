# PONYHOF

A paraphonic analog-style synth in the spirit of the Behringer **Poly D** (a Minimoog with a fourth oscillator), as a
**VST3** and **CLAP** for Windows, the Mac and Linux, an **AU** and a **standalone app** for the Mac (with installer), and
**LV2** and a standalone for Linux. By **swtdr34mz**.

Four oscillators with the Minimoog's six waveforms (oscillator 4 with a reverse saw), RANGE LO .. 2', OSC 4 CONTROL;
MONO, UNISON and POLY (paraphonic: one filter, one VCA, one pair of contours for all) with AUTO DAMP; the mixer hot
enough to drive the **24 dB transistor ladder** (LO / HI), EMPHASIS up to self-oscillation, KEYBOARD CONTROL 1 and 2,
the DECAY switch; MODULATION MIX between osc 4 / the filter contour and noise / the LFO onto the oscillators and the
cutoff; feedback (EXT IN), distortion, a BBD chorus in the Juno's manner (I, II, I+II), a big modulated hall; glide,
the arpeggiator and a 32-step sequencer; the Model D's reset-on-gate mod for the oscillators and the LFO; MPE.

Unofficial and independent: not made, endorsed or supported by Behringer or Moog. No factory sounds of theirs are
included.

## Download

The newest release: [swtdr34mz-afk.github.io](https://swtdr34mz-afk.github.io) (or this repository's Releases).

## Build

    cmake -B build -DCMAKE_BUILD_TYPE=Release && cmake --build build --config Release

The engine's tests, without JUCE:

    cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests

## License

MPL-2.0. The fonts (Fira Sans, Anonymous Pro) are under the SIL Open Font License.
