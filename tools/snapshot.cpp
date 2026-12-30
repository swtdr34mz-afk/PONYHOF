/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PONYHOF) */
/* A picture of the editor (a PNG), without a window: for checking the panel's drawing. First it right-clicks (and
 * right-drags) every control: no parameter may change (a right click is the host's menu, never a value). Last it
 * drags every knob up with the left button: each must move its parameter (VOLUME, the one continuous one, too).
 *   PnyShot out.png [scale] [program] [display page] [line] */
#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "StudioView.h"

int main(int argc, char **argv)
{
    juce::ScopedJuceInitialiser_GUI gui;
    juce::String out = argc > 1 ? argv[1] : "shot.png";
    float scale = argc > 2 ? (float)std::atof(argv[2]) : 1.0f;
    int prog = argc > 3 ? std::atoi(argv[3]) : 0;
    PnyProcessor proc;
    proc.setCurrentProgram(prog);
    proc.uiScale = 1.0f;
    {
        /* the processor as a host drives it: prepare, blocks with notes, its state out and back in */
        proc.setPlayConfigDetails(0, 2, 48000.0, 512);
        proc.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        float peak = 0.0f;
        for (int b = 0; b < 200; b++) {
            juce::MidiBuffer m;
            if (b == 2)
                for (int n : {48, 55, 60, 64})
                    m.addEvent(juce::MidiMessage::noteOn(1, n, (juce::uint8)100), 10);
            if (b == 190)
                for (int n : {48, 55, 60, 64})
                    m.addEvent(juce::MidiMessage::noteOff(1, n), 0);
            buf.clear();
            proc.processBlock(buf, m);
            peak = juce::jmax(peak, buf.getMagnitude(0, 512));
        }
        juce::MemoryBlock st;
        proc.getStateInformation(st);
        proc.setStateInformation(st.getData(), (int)st.getSize());
        std::printf("processed: peak %.3f, state %d bytes\n", peak, (int)st.getSize());
    }
    if (std::getenv("CLOCK")) {                  /* CLOCK=1: MIDI clock at 140 BPM (and START) comes in: its tempo is taken */
        const double rate = 48000.0, tick = rate * 60.0 / (140.0 * 24.0);
        double next = 0.0;
        juce::AudioBuffer<float> buf(2, 512);
        for (int b = 0; b < 400; b++) {
            juce::MidiBuffer m;
            if (b == 2)
                m.addEvent(juce::MidiMessage::midiStart(), 0);
            for (; next < (b + 1) * 512.0; next += tick)
                m.addEvent(juce::MidiMessage::midiClock(), (int)(next - b * 512.0));
            buf.clear();
            proc.processBlock(buf, m);
        }
        float got = proc.clockBpm.load();
        std::printf("MIDI clock 140 BPM in: tempo %.2f\n", got);
        if (std::fabs(got - 140.0f) > 1.0f)
            return 1;
    }
    if (std::getenv("DRAG")) {                   /* DRAG=1: the sequence as MIDI and WAV: the notes where the engine plays them, the files written */
        PnyProcessor q;
        q.setPlayConfigDetails(0, 2, 48000.0, 512);
        q.prepareToPlay(48000.0, 512);
        juce::AudioBuffer<float> buf(2, 512);
        juce::MidiBuffer none;
        auto run = [&] { buf.clear(); q.processBlock(buf, none); };
        run();
        swtd::drag::Take t;
        bool ok = !q.dragTake(t, false) && !q.dragTake(t, true);
        std::printf("drag, no sequence: %s\n", ok ? "nothing to take" : "FAIL");
        /* C3, a tie, a rest, E3 with accent, G3, A3, a tie, B3 chord: eight steps; then seven with swing */
        const int code[8] = {48 + 2, f5::PN_TIE, f5::PN_REST, 52 + 2, 55 + 2, 57 + 2, f5::PN_TIE, 59 + 2};
        for (int i = 0; i < 8; i++) {
            q.command(PnyProcessor::C_SETLEN, i + 1);
            run();
            q.command(PnyProcessor::C_SETNOTE, i | (0 << 8) | (code[i] << 16));
            run();
        }
        q.command(PnyProcessor::C_SETACC, 3);
        run();
        q.setValue(f5::P_MODE, f5::MD_MONO);     /* (one note on all four: oscillator 1 shows it) */
        q.setValue(f5::P_VOICES, f5::VC_PARA4);
        for (int round = 0; round < 3; round++) {
            q.setValue(f5::P_SWING, round ? 60 : 0);
            q.setValue(f5::P_GATE, round == 2 ? 100 : 50);
            q.command(PnyProcessor::C_SETLEN, round ? 7 : 8);
            run(), run();
            swtd::drag::Take m, w;
            bool got = q.dragTake(m, false) && q.dragTake(w, true);
            const double want = (round ? 14.0 : 8.0) / f5::Engine::stepsPerBeat(q.value(f5::P_DIVIDE));
            got = got && std::abs(m.beats - want) < 1e-9 && w.audio.getMagnitude(0, w.audio.getNumSamples()) > 0.01f;
            /* the engine by itself: when does the note change? */
            f5::Engine e;
            e.prepare(48000.0);
            e.setProgram(q.currentProgram());
            e.host(true, 0.0, m.bpm, true);
            e.seqPlay(true);
            std::vector<std::pair<double, int>> heard;
            float l[16], r[16];
            int last = -1;
            for (long at = 0; at < (long)(m.beats * 60.0 / m.bpm * 48000.0) - 32; at += 16) {
                const double ppq = (double)at * m.bpm / 60.0 / 48000.0;
                e.host(true, ppq, m.bpm, true);
                e.render(l, r, 16);
                if (e.oscNote(0) != last) heard.push_back({ppq, last = e.oscNote(0)});
            }
            size_t k = 0;
            for (auto &n : m.notes) {
                while (k < heard.size() && heard[k].second < 0) k++;
                const bool same = k < heard.size() && heard[k].second == n.note && std::abs(heard[k].first - n.beat) < 0.002;
                if (!same) std::printf("  note %d at %.3f, the engine %d at %.3f\n", n.note, n.beat, k < heard.size() ? heard[k].second : -1, k < heard.size() ? heard[k].first : -1.0);
                got = got && same && n.len > 0.0 && n.beat + n.len <= m.beats + 1e-9;
                k++;
            }
            got = got && (round || (m.notes.size() == 5 && m.notes[1].vel == 127 && std::abs(m.notes[0].len - 1.5 * m.beats / 8.0) < 1e-6));
            got = got && swtd::drag::writeMidi(juce::File("/tmp/pny-drag.mid"), m) && swtd::drag::writeWav(juce::File("/tmp/pny-drag.wav"), w);
            std::printf("drag %d: %d notes in %.2f beats at %.0f, peak %.2f: %s\n", round, (int)m.notes.size(), m.beats, m.bpm, w.audio.getMagnitude(0, w.audio.getNumSamples()), got ? "ok" : "FAIL");
            ok = ok && got;
        }
        if (!ok) return 1;
    }
    if (std::getenv("LEARN")) {                  /* LEARN=1: the same CC on two channels drives two controls */
        auto &ml = proc.getMidiLearn();
        auto &ps = proc.getParameters();
        int a = -1, b = -1;
        for (int i = 0; i < ps.size(); i++)
            if (auto *q = dynamic_cast<juce::AudioProcessorParameterWithID *>(ps[i])) {
                if (q->paramID == "cutoff") a = i;
                if (q->paramID == "emph") b = i;
            }
        juce::AudioBuffer<float> buf(2, 512);
        auto send = [&](int ch, int v) {
            juce::MidiBuffer m;
            m.addEvent(juce::MidiMessage::controllerEvent(ch, 45, v), 0);
            buf.clear();
            proc.processBlock(buf, m);
            juce::MessageManager::getInstance()->runDispatchLoopUntil(120);
        };
        ml.learn(a); send(1, 10);
        ml.learn(b); send(2, 20);
        send(1, 127);
        float va = ps[a]->getValue(), vb = ps[b]->getValue();
        send(2, 0);
        float va2 = ps[a]->getValue(), vb2 = ps[b]->getValue();
        std::printf("learn: ch1 CC45 -> cutoff %.2f, ch2 CC45 -> emphasis %.2f -> %.2f, cutoff stays %.2f\n", va, vb, vb2, va2);
        juce::ValueTree st("S");
        ml.save(st, proc);
        std::printf("saved: %s\n", st.toXmlString().replace("\n", " ").toRawUTF8());
        juce::ValueTree old("S"), t("SWTDMIDILEARN"), c("CC");   /* an old project: no channel, every channel */
        c.setProperty("cc", 46, nullptr); c.setProperty("id", "cutoff", nullptr); t.appendChild(c, nullptr); old.appendChild(t, nullptr);
        ml.load(old, proc);
        juce::MidiBuffer m; m.addEvent(juce::MidiMessage::controllerEvent(5, 46, 64), 0); buf.clear(); proc.processBlock(buf, m);
        juce::MessageManager::getInstance()->runDispatchLoopUntil(120);
        std::printf("old project, CC46 on ch5 -> cutoff %.2f\n", ps[a]->getValue());
        if (va < 0.99f || std::fabs(va2 - va) > 0.01f || vb2 > 0.01f || ps[a]->getValue() < 0.49f || ps[a]->getValue() > 0.52f)
            return 1;
    }
    std::unique_ptr<juce::AudioProcessorEditor> ed(proc.createEditor());
    ed->setSize(PnyPanel::W, PnyPanel::H);
    if (argc > 4)
        if (auto *panel = dynamic_cast<PnyPanel *>(ed->getChildComponent(0)))
            panel->openPage((PnyPanel::Page)std::atoi(argv[4]), argc > 5 ? std::atoi(argv[5]) : 0);
    for (auto *c : ed->getChildren())             /* (the live parts: their state, as the timer would) */
        for (auto *k : c->getChildren())
            if (auto *lv = dynamic_cast<PnyPanel::Live *>(k))
                lv->poll();
    if (!std::getenv("NOCLICK")) {               /* (NOCLICK=1: no right-click test - its menus need a window manager) */
        auto values = [&proc] {
            std::vector<float> v;
            for (auto *p : proc.getParameters())
                v.push_back(p->getValue());
            return v;
        };
        auto before = values();
        int n = 0;
        auto right = juce::ModifierKeys(juce::ModifierKeys::rightButtonModifier);
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        for (auto *c : ed->getChildren())
            for (auto *k : c->getChildren()) {
                if (!k->isVisible() || dynamic_cast<PnyPanel::Live *>(k) == nullptr)
                    continue;
                auto mid = k->getLocalBounds().getCentre().toFloat();
                auto t = juce::Time::getCurrentTime();
                juce::MouseEvent down(src, mid, right, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, false);
                juce::MouseEvent drag(src, mid.translated(0.0f, -80.0f), right, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, true);
                k->mouseDown(down);
                k->mouseDrag(drag);
                k->mouseUp(drag);
                n++;
            }
        auto after = values();
        int changed = 0;
        for (size_t i = 0; i < before.size(); i++)
            if (before[i] != after[i]) {
                std::printf("FAIL: a right click changed %s\n", proc.getParameters()[(int)i]->getName(40).toRawUTF8());
                changed++;
            }
        std::printf("right clicks on %d controls: %d parameters changed\n", n, changed);
        if (changed)
            return 1;
    }
    if (std::getenv("SENS")) {                   /* SENS=1: how far a knob turns per pixel dragged (RANGE, WAVEFORM, CUTOFF) */
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto left = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier);
        for (auto *c : ed->getChildren())
            for (auto *k : c->getChildren())
                if (k->getName() == "o1_range" || k->getName() == "o1_wave" || k->getName() == "cutoff") {
                    auto *p = proc.getParameters()[0];
                    for (auto *q : proc.getParameters())
                        if (auto *rp = dynamic_cast<juce::RangedAudioParameter *>(q))
                            if (rp->getParameterID() == k->getName())
                                p = rp;
                    juce::String n = k->getName();
                    for (int px : {20, 40, 100}) {
                        float v0 = p->getValue();
                        auto mid = k->getLocalBounds().getCentre().toFloat();
                        auto t = juce::Time::getCurrentTime();
                        juce::MouseEvent down(src, mid, left, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, false);
                        juce::MouseEvent drag(src, mid.translated(0.0f, -(float)px), left, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, true);
                        k->mouseDown(down);
                        k->mouseDrag(drag);
                        k->mouseUp(drag);
                        std::printf("%s: %d px up -> %s to %s\n", n.toRawUTF8(), px,
                                    p->getText(v0, 20).toRawUTF8(), p->getCurrentValueAsText().toRawUTF8());
                        p->setValueNotifyingHost(v0);
                    }
                }
    }
    if (std::getenv("CHECK"))                  /* CHECK=1: the layout's own check (lines through controls, overlaps) */
        for (auto *ch : ed->getChildren())
            if (auto *panel = dynamic_cast<PnyPanel *>(ch)) {
            auto pr = panel->layoutProblems();
            for (auto &l : pr)
                std::printf("LAYOUT: %s\n", l.toRawUTF8());
            std::printf("layout check: %d problems\n", pr.size());
        }
    if (std::getenv("STUDIO"))                 /* STUDIO=1: the STUDIO view */
        if (auto *oe = dynamic_cast<PnyEditor *>(ed.get())) {
            oe->showView(1);
            for (auto *c : oe->getChildren())
                if (auto *sv = dynamic_cast<StudioView *>(c)) {
                    if (std::getenv("SEQVIEW"))   /* SEQVIEW=1: its step view */
                        sv->setSeq(true);
                    for (auto *k : sv->getChildren())
                        if (auto *pt = dynamic_cast<StudioView::Part *>(k))
                            pt->poll();
                }
        }
    if (std::getenv("MANUAL"))                 /* MANUAL=1: the offline manual open over the panel */
        for (auto *c : ed->getChildren())
            if (dynamic_cast<swtd::HelpButton *>(c) != nullptr) { swtd::ManualView::show(*c, kManual, "PONYHOF"); break; }
    auto img = ed->createComponentSnapshot(ed->getLocalBounds(), true, scale);
    juce::File f = juce::File::getCurrentWorkingDirectory().getChildFile(out);
    f.deleteFile();
    juce::FileOutputStream os(f);
    juce::PNGImageFormat().writeImageToStream(img, os);
    std::printf("wrote %s (%d x %d)\n", f.getFullPathName().toRawUTF8(), img.getWidth(), img.getHeight());
    {
        auto src = juce::Desktop::getInstance().getMainMouseSource();
        auto left = juce::ModifierKeys(juce::ModifierKeys::leftButtonModifier);
        auto *vol = proc.apvts.getParameter("volume");
        vol->setValueNotifyingHost(0.5f);
        int n = 0;
        for (auto *c : ed->getChildren())
            for (auto *k : c->getChildren()) {
                if (!k->isVisible() || juce::String(typeid(*k).name()).indexOf("Knob") < 0)
                    continue;
                auto mid = k->getLocalBounds().getCentre().toFloat();
                auto t = juce::Time::getCurrentTime();
                juce::MouseEvent down(src, mid, left, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, false);
                juce::MouseEvent drag(src, mid.translated(0.0f, -40.0f), left, 0.0f, 0, 0, 0, 0, k, k, t, mid, t, 1, true);
                k->mouseDown(down);
                k->mouseDrag(drag);
                k->mouseUp(drag);
                n++;
            }
        std::printf("left drags on %d knobs: VOLUME %.2f (from 0.50)\n", n, vol->getValue());
        if (vol->getValue() <= 0.5f) {
            std::printf("FAIL: the VOLUME knob does not turn\n");
            return 1;
        }
    }
    ed.reset();
    return 0;
}
