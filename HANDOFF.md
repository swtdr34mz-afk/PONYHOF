# HANDOFF – PONYHOF

**Stand (17.12.2026, abends):** erste Version gebaut (Poly-D-Klon, paraphon). Repo-Basis aus OBERBÜRGERMEISTER
(Prozessor, Editor-Rahmen, STUDIO, OLED, Tests), Engine und Panel neu.

**Engine (`dsp/`):** `Params.*` (Poly-D-Panel, Hall, Reset-Mod), `Engine.*`: 4 Oszillatoren (OOsc, Minimoog-Wellen, Osc 4
Reverse Saw), Modi nach Handbuch (MONO alle auf einen Ton; UNI 1→4, 2→2+2, 3→je 1, 4→je 1; POLY Osc 1 zuerst),
AUTO DAMP nach Handbuch (aus: losgelassene klingen bis neue Taste oder letzte Taste), Hüllkurven bei UNI/POLY neu
angeschlagen, MONO legato; Mixer → ZDF-Ladder 24 dB (LO/HI), Mod Mix, Feedback (EXT IN), Distortion, Juno-Chorus
(BBD je Seite, I 0,513 Hz / II 0,863 Hz / I+II 9,75 Hz, Filter ~8 kHz), Hall (swtd_hall, Mercury7-artig),
Model-D-Reset-Mod (RST 1+2, 3+4, LFO), Ausgang mit −3-dBFS-Limiter. `Presets.cpp`: Init + 3 SIGNATURE.
Tests: `cmake -S tests -B build-tests && cmake --build build-tests && build-tests/engine_tests` (alle grün).

**GUI:** `src/PluginEditor.cpp` (namespace L, build, paintBackgroundRaw) nach Thomann-Fotos, `src/PonyParts.*`
(Moog-Knopf mit Alu-Kappe, Wippschalter, Schiebeschalter, gelbe/rote Tasten, Räder, Buchenholz, Namensschild PONY[H]).
Bild: `cmake -B build -DPNY_SNAPSHOT=ON && cmake --build build --target PnyShot` →
`NOCLICK=1 CHECK=1 xvfb-run -a build/PnyShot_artefacts/Release/PnyShot out.png 1.4 1` (Layout-Check: 0 Probleme).
STUDIO-Ansicht neu belegt (`src/StudioView.cpp`).

**Offen / nächste Schritte:**
- Repo PONYHOF auf GitHub: Claude-App braucht Zugriff (swtdr34mz), dann Abläufe auf main, Arbeits-Branch, PR mit `hold`.
- swtdr34mz: Klang testen (Chorus gegen Juno-Ohr, Ladder, Modi), GUI ansehen.
- Manual (content.py), Homepage-Karte, Tooltips (TipsText.h, ManualText.h noch vom OB-6), MPC-Version offen.
- Sequencer-Bedienung ist vereinfacht (32 Schritte, 4 Seiten à 8, REC/REST/TIE/ACCENT); Ratchets/Pattern-Bänke fehlen.

## Notiz für später: Aufwärmphase (17.12.2026)
- Beim Start zeigt das Display unten klein „WARMING UP“, links und rechts Dampfzeichen wie bei einer Kaffeetasse, dazu ein Balken, der etwa 30 s von links nach rechts läuft.
- Solange ist der Synth deutlich verstimmt (jeder Oszillator anders, Akkorde schweben stark), danach zieht er auf Stimmung. Wie der echte Poly D nach dem Einschalten.
- Abschaltbar machen (GLOBALS), damit es im Studio nicht nervt.

## Offen: untere Leiste umbauen (wartet auf Entscheidung zum Routing)
- Weg: PITCH/MOD-Räder, TRANSPOSE UP/DOWN, TEMPO-Knopf. Bleiben: Display, Logo.
- Neu: LFO 1 + LFO 2 (Sinus, Dreieck, Sägezahn, Ramp, Rechteck, S&H), LOW SPLIT, zweites Display fürs Routing.

## Offen: rote Sequencer-Tasten (17.12.2026)
- Stand gefällt noch nicht: Die Step-Pads rechts wirken wie aneinandergereihte rote Vierecke. Vorlage sind die Fotos vom Chat am 17.12. (voll beleuchtet, schräg, aus).
- Vorerst ruhen lassen und später mit frischem Ansatz neu machen.

## Stand 17.12.2026, abends
- Erledigt: Knöpfe als Sprites (tools/knobsprites.c), Schalter/Tasten/Buchse als Sprites (tools/partsprites.c, tools/partsprites.sh), Tasten-LEDs cyan, Tasten/Wippschalter leicht verdreht/verschoben, untere Leiste neu (LFO 1, LFO 2, LOW SPLIT, GLIDE ON), SWTDR34MZ-Logo auf dem Metallschild, ?/Ko-fi rechts daneben.
- Nächster Schritt: STUDIO-Ansicht um LFO 2, LFO-Ziele/-Stärken und LOW SPLIT ergänzen; dann TipsText.h/ManualText.h für PONYHOF neu.
- Upload wartet auf GitHub-Zugriff der Claude-App auf swtdr34mz-afk/PONYHOF.

## 18.12.2026: GUI-Versuch nach User-Screenshot verworfen
- Zwei Tests (helleres ruhiges Panel, Knöpfe aus 35° schräg, flachere Wippschalter, kurze Schatten) hat er als deutlich schlechter abgelehnt; beide sind zurückgenommen.
- Stand im PR #1 (Branch first-version) ist der davor: Lichtpool, lange weiche Schatten, cyan LEDs, größeres Metallschild.
- Vorlage war der Screenshot eines Users (Controllers-Sektion im Poly-D-Stil): sauber, hoher Kontrast, Knöpfe mit deutlich sichtbarer Seitenwand. Nicht kopieren, nur die Wirkung erreichen.

## 22.12.2026: TRIGGER (SINGLE / MULTI / RESET)
- Parameter `trigger` (am Ende der Liste), Rechtsklick aufs Display oder STUDIO > PLAYER. SINGLE = Verhalten wie bisher (MONO legato, UNISON/PARA schlagen neu an), alte Projekte bleiben darauf.
- Engine: `Engine::strike()`; RESET fährt die Hüllkurven in 2 ms auf null (Stufe 3), damit nichts klickt. Test „TRIGGER“ in tests/engine_tests.cpp.

## 23.12.2026: Engine-Durchsicht
- SIGNATURE neu: Nachtritt (PARA), Morgennebel (PARA, Akkorde gleiten), Hufschlag (MONO); alte waren übersteuert. Pegel/Schalter gleiten (Engine `sm[]`, `glide`), Wiederanschlag, Hänger, MPE/Accent in POLY behoben.
- Zufallstest (6000 Läufe): kein NaN, kein Hänger, Limiter hält.

## 24.12.2026: SEQ-Ansicht

TEMPO, GATE, SWING, SEQ PLAY und VALUE stehen über den Steps (StudioView::build, Teile ab `nCards`), daneben das laufende Tempo (`TempoNow`). Offen aus demselben Nutzerwunsch: Phaser-Delay im Geist des Ensoniq DP/4+, erst besprechen (Wochenplan 5.1.2027).
- POLY 8: a voice without a gate and with its contour at zero sleeps after 8 chunks (`asleep` in `voiceChunk`); LFOs, drift, knobs and the oscillators' phases go on, so it wakes in step.
- CI job `standard`: common's StandardTest on the real plugin (click areas, right clicks, state, silence). Keys: `Btn::hitTest`, the nearer key takes the click. `swtd-card.json` is the plugin's card for D4WN.

## 30.12.2026: WAV / MIDI in die DAW ziehen
- `PnyProcessor::dragTake` (MIDI wird aus `SeqData` gerechnet, WAV spielt eine eigene Engine), Tasten aus `common/SwtdDrag.h`: Panel neben STUDIO/PHONE und STUDIO > SEQ.
- Prüfung: `DRAG=1 NOCLICK=1 PnyShot` vergleicht die Noten mit der Engine.
