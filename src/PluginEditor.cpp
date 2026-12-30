/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 swtdr34mz (PONYHOF; the panel's frame from F1VE) */
#include "PluginEditor.h"
#include "PonyParts.h"
#include "SwtdMidiLearn.h"
#include "SwtdPresets.h"
#include "PanelDialog.h"
#include "PatchFolderIO.h"
#include "WindowSize.h"
#include "StudioView.h"
#include "ui/P6Parts.h"
#include "ui/Render.h"
#include "../common/SwtdPicture.h"

using namespace f5ui;
using namespace f5;
using Panel = PnyPanel;

namespace
{
constexpr float KD = 70.0f;                      /* a knob's size (with its scale) */
constexpr float BW = 30.0f, BH = 17.0f;          /* a button's cap (the OB-6's small oblong keys) */
constexpr float LS = 11.0f;                      /* the legends' size */
constexpr double SHOW_FOR = 1.6;                 /* a touched control's value on the display: seconds */

/* ------------------------------------------------------------------------- a right click --- */
/* a right click on a control: the host's own menu for its parameter (MIDI learn, automation, ...), as the DAW offers
 * it; the value never changes. True: it was a right click (the control does nothing else with it). */
static bool hostMenu(juce::Component &c, const juce::MouseEvent &e, juce::RangedAudioParameter *p)
{
    return swtd::MidiLearn::showMenu(c, e, p);   /* MIDI Learn / Forget MIDI, then the host's menu */
}

/* ------------------------------------------------------------------------------- a knob --- */
/* a parameter's knob (target: which, now: the LFO chosen), or an endless encoder (onTurn, or a parameter stepped) */
class Knob : public juce::Component, public Panel::Live
{
public:
    using Target = std::function<juce::RangedAudioParameter *()>;
    Knob(Panel &p, Target t, std::function<void(juce::RangedAudioParameter *)> touched, KnobKind k = KnobKind::pot)
        : panel(p), target(std::move(t)), onTouch(std::move(touched)), kind(k), shownKind(k), bodyKind(k)
    {
    }
    Knob(Panel &p, std::function<void(int)> turn)
        : panel(p), onTurn(std::move(turn)), kind(KnobKind::encoder), shownKind(KnobKind::encoder), bodyKind(KnobKind::pot)
    {
        shownPos = 0.5f;                         /* (an endless encoder: its dot at the top) */
    }
    bool stepped = false;                        /* an encoder bound to a parameter: each detent one step */
    bool wing = false;                           /* (the pointer knob: RANGE, WAVEFORM) */
    bool big = false;                            /* (the large knob with its skirt: TUNE, FREQUENCY) */

    /* the knob's cap (its body is rendered into the panel's picture, PROBLEM 6's way): 68 % of its square */
    juce::Rectangle<float> cap() const
    {
        auto r = getLocalBounds().toFloat();
        float d = juce::jmin(r.getWidth(), r.getHeight()) * 0.68f;
        return r.withSizeKeepingCentre(d, d);
    }
    bool scaled() const { return kind != KnobKind::encoder && kind != KnobKind::plain; }
    bool bipolarNow() const { return shownKind == KnobKind::bipolar; }
    void paint(juce::Graphics &g) override
    {
        /* a Moog knob: the glossy black fluted skirt turns (its flutes rendered at steps within one flute), the spun
           aluminium top with it, the white line down the skirt; the lamp's light stays where the lamp is */
        const float pos = juce::jlimit(0.0f, 1.0f, shownPos);
        const float ang = kind == KnobKind::encoder ? encAng : -2.36f + pos * 4.72f;   /* (an encoder: endless, as turned) */
        const int seed = 1 + getX() * 7 + getY() * 131;
        const float per = juce::MathConstants<float>::twoPi / (float)rvart::KNOB_FLUTES;
        float ph = std::fmod(ang + 10.0f * per, per) / per;
        /* the Moog knobs, rendered (Render.cpp's way, as on PROBLEM 6 and OBERBÜRGERMEISTER): the small fluted one, the
           large one on its skirt (TUNE, FREQUENCY), the chicken head (RANGE, WAVEFORM: its pointer at its step) */
        auto c = cap();
        const int kindM = wing ? 2 : big ? 1 : 0;
        const int phase = wing ? juce::jlimit(0, 5, (int)std::lround(pos * 5.0f))
                               : juce::jlimit(0, rvart::KNOB_PHASES - 1, (int)(ph * (float)rvart::KNOB_PHASES));
        rvart::moogSprite(g, c, seed, kindM, phase, 1);
        rvart::moogMark(g, c, kindM, ang, seed);
        juce::ignoreUnused(ph);
    }
    void poll() override
    {
        if (!target)
            return;
        auto *p = target();
        float pos = p ? p->getValue() : 0.0f;
        KnobKind k = kind;
        if (kind == KnobKind::pot)
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p))
                k = ip->getRange().getStart() < 0 ? KnobKind::bipolar : KnobKind::pot;
        if (pos != shownPos || k != shownKind) {
            shownPos = pos;
            shownKind = k;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        rightClick = hostMenu(*this, e, target ? target() : nullptr);
        if (rightClick)
            return;
        startY = e.position.y;
        acc = 0.0f;
        if (!target)
            return;
        if (auto *p = target()) {
            startV = p->getValue();
            p->beginChangeGesture();
            if (onTouch)
                onTouch(p);
        }
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (rightClick || e.mods.isPopupMenu())   /* (a right drag turns nothing) */
            return;
        float dy = startY - e.position.y;
        bool fine = e.mods.isShiftDown();
        if (!target) {                           /* (an encoder: detents; a stepped knob turns like the others below) */
            float step = fine ? 24.0f : 12.0f;      /* (a detent every 12 pixels: as a real encoder's feel) */
            int n = (int)((dy - acc) / step);
            if (n != 0) {
                acc += (float)n * step;
                turn(n);
            }
            return;
        }
        auto *p = target();
        if (!p)
            return;
        if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
            int lo = ip->getRange().getStart(), hi = ip->getRange().getEnd(), range = hi - lo;
            if (range <= 40) {                       /* a few values: a step every so many pixels */
                float px = juce::jlimit(8.0f, 45.0f, 300.0f / (float)juce::jmax(1, range)) * (fine ? 3.0f : 1.0f);
                int v0 = (int)std::lround(p->convertFrom0to1(startV));
                set(p, juce::jlimit(lo, hi, v0 + (int)std::lround(dy / px)));
            } else {                                 /* many: the travel in 300 pixels (fine: 1200) */
                float v = juce::jlimit(0.0f, 1.0f, startV + dy / (fine ? 1200.0f : 300.0f));
                set(p, (int)std::lround(p->convertFrom0to1(v)));
            }
        } else                                       /* a continuous one (VOLUME): its travel in 300 pixels */
            p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, startV + dy / (fine ? 1200.0f : 300.0f)));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (rightClick) {
            rightClick = false;
            return;
        }
        if (target)
            if (auto *p = target())
                p->endChangeGesture();
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (d == 0)
            return;
        if (!target || stepped) {
            turn(d);
            return;
        }
        if (auto *p = target()) {
            if (onTouch)
                onTouch(p);
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
                int range = ip->getRange().getEnd() - ip->getRange().getStart();
                int step = range > 300 ? 8 : 1;
                p->beginChangeGesture();
                set(p, juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + d * step));
                p->endChangeGesture();
            } else {
                p->beginChangeGesture();
                p->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, p->getValue() + (float)d * 0.01f));
                p->endChangeGesture();
            }
        }
    }
    void mouseDoubleClick(const juce::MouseEvent &e) override
    {
        if (e.mods.isPopupMenu() || !target || stepped)
            return;
        if (auto *p = target()) {
            p->beginChangeGesture();
            p->setValueNotifyingHost(p->getDefaultValue());
            p->endChangeGesture();
        }
    }

private:
    void turn(int n)
    {
        encAng += (float)n * (juce::MathConstants<float>::twoPi / 24.0f);   /* (24 detents a turn: the knob turns with them) */
        encAng = std::remainder(encAng, juce::MathConstants<float>::twoPi);
        repaint();
        if (onTurn) {
            onTurn(n);
            return;
        }
        if (auto *p = target())
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(p)) {
                if (onTouch)
                    onTouch(p);
                p->beginChangeGesture();
                set(p, juce::jlimit(ip->getRange().getStart(), ip->getRange().getEnd(), ip->get() + n));
                p->endChangeGesture();
            }
    }
    void set(juce::RangedAudioParameter *p, int v) { p->setValueNotifyingHost(p->convertTo0to1((float)v)); }
    Panel &panel;
    Target target;
    std::function<void(juce::RangedAudioParameter *)> onTouch;
    std::function<void(int)> onTurn;
    KnobKind kind, shownKind, bodyKind;
    float shownPos = -1.0f, startY = 0.0f, acc = 0.0f, bodyScale = 0.0f, startV = 0.0f, encAng = 0.0f;
    bool rightClick = false;
    juce::Image body;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = target ? target() : nullptr; return f; }
};

/* ------------------------------------------------------------------------------ a button --- */
/* most keys sit straight in their holes; about every third or fourth one a hair turned or aside, now and then one pressed
   in a little deeper (from where it is on the panel: the same every time) */
struct Pose {
    float ang, dx, dy;
    bool sunk;
};
static Pose poseOf(int x, int y)
{
    juce::Random r(x * 7919 + y * 104729 + 17);
    Pose p;
    /* every one a hair off (a fraction of a degree, under a pixel), now and then one a little more */
    const float odd = r.nextInt(7) < 2 ? 1.8f : 1.0f;
    p.ang = (r.nextFloat() - 0.5f) * 0.022f * odd;
    p.dx = (r.nextFloat() - 0.5f) * 1.1f * odd;
    p.dy = (r.nextFloat() - 0.5f) * 0.8f * odd;
    p.sunk = r.nextFloat() < 0.12f;
    return p;
}
class Btn : public juce::Component, public Panel::Live
{
public:
    Btn(std::function<void()> press, std::function<bool()> on) : onPress(std::move(press)), isOn(std::move(on))
    {
        setRepaintsOnMouseActivity(true);
    }
    std::function<juce::RangedAudioParameter *()> param;   /* the parameter it sets (none: a function key) */
    float fw = BW, fh = BH;                                /* its key's size (PROGRAM SELECT's are small and square) */
    bool key = false;                                     /* a program key (0-9): PROBLEM 6's stepped key with its LED */
    int style = 0;                                        /* 0 a black key, 1 the chorus's yellow, 2 a red key, 3 a red pad */
    juce::Colour glow;                                    /* (lit: its colour; none: the panel's cyan) */
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().withSizeKeepingCentre(fw, fh); }
    void paint(juce::Graphics &g) override
    {
        if (key) {   /* (PROBLEM 6's tall stepped key, its LED in the top; it sits its own way by itself) */
            p6p::drawStepKey(g, cap(), juce::Colour(0xff1d1e21), lit, true, down, isMouseOver());
            return;
        }
        const Pose ps = poseOf(getX(), getY());
        juce::Graphics::ScopedSaveState ss(g);
        g.addTransform(juce::AffineTransform::rotation(ps.ang, cap().getCentreX(), cap().getCentreY()).translated(ps.dx, ps.dy));
        if (style == 1) {
            pony::yellowKey(g, cap(), down || ps.sunk, getX() + getY());
            return;
        }
        if (style >= 2) {
            pony::redKey(g, cap(), lit, down, style == 3, getX() * 3 + getY(), glow);
            return;
        }
        p6p::drawButtonLight(g, cap(), lit, down || ps.sunk, isMouseOver());   /* (its body is in the panel's picture) */
    }
    /* the key and a little around it - but never a neighbour's share: between two keys the nearer one takes the click
       (keys that stand close reached over each other, the right one won) */
    bool hitTest(int x, int y) override
    {
        const juce::Point<float> p((float)x, (float)y);
        if (!cap().expanded(5.0f, 5.0f).contains(p))
            return false;
        const float mine = away(p);
        if (mine <= 0.0f || getParentComponent() == nullptr)
            return true;
        for (auto *c : getParentComponent()->getChildren())
            if (auto *b = dynamic_cast<Btn *>(c); b != nullptr && b != this && b->isVisible())
                if (b->away(p + (getPosition() - b->getPosition()).toFloat()) < mine)
                    return false;
        return true;
    }
    float away(juce::Point<float> p) const { return cap().getConstrainedPoint(p).getDistanceFrom(p); }   /* from the key's edge */
    void poll() override
    {
        bool l = isOn ? isOn() : false;
        if (l != lit) {
            lit = l;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr))
            return;
        down = true;
        repaint();
        if (onPress)
            onPress();
        poll();
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (!down)
            return;
        down = false;
        repaint();
    }

private:
    std::function<void()> onPress;
    std::function<bool()> isOn;
    bool lit = false, down = false;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; return f; }
};

/* ----------------------------------------------------------------------------- LEDs --- */
class Leds : public juce::Component, public Panel::Live
{
public:
    Leds(std::vector<juce::Point<float>> at, std::function<float(int)> level, std::function<void(int)> pick = {})
        : pts(std::move(at)), level(std::move(level)), pick(std::move(pick)), shown(pts.size(), -1.0f)
    {
    }
    std::function<juce::RangedAudioParameter *()> param;   /* the parameter it chooses (none: it only shows) */
    bool yellow = false;                                  /* (the sequencer's page lamps) */
    const std::vector<juce::Point<float>> &points() const { return pts; }   /* (in the panel's units) */
    void moveBy(float dy)                                   /* (its LEDs with it: they are kept in the panel's places) */
    {
        for (auto &q : pts)
            q.y += dy;
        setTopLeftPosition(getX(), getY() + (int)std::lround(dy));
    }
    void paint(juce::Graphics &g) override
    {
        for (size_t i = 0; i < pts.size(); i++) {
            auto c = pts[i] - getPosition().toFloat();
            pony::led(g, juce::Rectangle<float>(yellow ? 30.0f : 22.0f, yellow ? 30.0f : 22.0f).withCentre(c), juce::Colour(0xff3fe6ff), shown[i], yellow);   /* (every lamp cyan: the one light colour) */
        }
    }
    void poll() override
    {
        bool ch = false;
        for (size_t i = 0; i < pts.size(); i++) {
            float v = std::round(juce::jlimit(0.0f, 1.0f, level((int)i)) * 16.0f) / 16.0f;
            if (v != shown[i]) {
                shown[i] = v;
                ch = true;
            }
        }
        if (ch)
            repaint();
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, param ? param() : nullptr) || !pick)
            return;
        float best = 1e9f;
        int bi = 0;
        for (size_t i = 0; i < pts.size(); i++) {
            float d = (pts[i] - getPosition().toFloat()).getDistanceFrom(e.position);
            if (d < best) {
                best = d;
                bi = (int)i;
            }
        }
        pick(bi);
    }
    void fit()
    {
        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;   /* (a union of empty rectangles stays empty: by hand) */
        for (auto &p : pts) {
            x0 = juce::jmin(x0, p.x);
            y0 = juce::jmin(y0, p.y);
            x1 = juce::jmax(x1, p.x);
            y1 = juce::jmax(y1, p.y);
        }
        setBounds(juce::Rectangle<float>(x0, y0, x1 - x0, y1 - y0).expanded(16.0f).toNearestInt());
    }

private:
    std::vector<juce::Point<float>> pts;
    std::function<float(int)> level;
    std::function<void(int)> pick;
    std::vector<float> shown;
public:
    /* the tooltip's parameter (SwtdHelp.h): as the host's right-click menu has it */
    swtd::Found tip() { swtd::Found f; f.param = param ? param() : nullptr; return f; }
};

/* --------------------------------------------------------------------- the program display --- */
class Seg : public juce::Component, public Panel::Live
{
public:
    Seg(Panel &p, std::function<juce::String()> what = {}, int digits = 3) : panel(p), custom(std::move(what)), n(digits) {}
    void poll() override
    {
        juce::String s = text();
        if (s != last) {
            last = s;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        auto r = getLocalBounds().toFloat().reduced(4.0f);
        p6p::drawSegWindow(g, r);
        p6p::drawSegText(g, r.reduced(3.0f, 2.0f), last.upToFirstOccurrenceOf(".", false, false), n);
        p6p::drawSegGlass(g, r);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (!custom && !e.mods.isPopupMenu())
            panel.programMenu(getScreenBounds());
    }

private:
    juce::String text() const
    {
        if (custom)
            return custom();
        int pr = panel.proc.getCurrentProgram();
        bool fac = pr < NFACTORY;
        int idx = fac ? pr : pr - NFACTORY;
        /* as the OB-6 counts: three digits from 000 (the factory), yours from 100 */
        juce::String s = juce::String(fac ? idx : 100 + idx).paddedLeft('0', 3);
        return s + (panel.proc.edited() ? "." : "");
    }
    Panel &panel;
    std::function<juce::String()> custom;
    int n = 3;
    juce::String last;
};
/* --------------------------------------------------------------------- rocker and slide switches --- */
/* a parameter's switch: a coloured rocker (the Poly D's) or a black slide; a click steps it (a rocker of three: the
   side clicked), the host's menu on a right click */
class Rocker : public juce::Component, public Panel::Live
{
public:
    Rocker(Panel &p, int prm, juce::Colour c, int positions, bool vert, bool slider = false)
        : panel(p), param(prm), colour(c), n(positions), vertical(vert), slideSw(slider)
    {
        setRepaintsOnMouseActivity(true);
    }
    juce::Rectangle<float> cap() const { return getLocalBounds().toFloat().reduced(4.0f); }
    void paint(juce::Graphics &g) override
    {
        int lo = PARAMS[param].lo;
        int pos = juce::jlimit(0, n - 1, shown - lo);
        if (invert)
            pos = n - 1 - pos;
        if (slideSw)
            pony::slide(g, cap(), n, pos, vertical);
        else {
            const Pose ps = poseOf(getX() + 3, getY() + 5);
            juce::Graphics::ScopedSaveState ss(g);
            g.addTransform(juce::AffineTransform::rotation(ps.ang, cap().getCentreX(), cap().getCentreY()).translated(ps.dx, ps.dy));
            pony::rocker(g, cap(), colour, n, n == 2 ? 1 - pos : pos, vertical, getX() + getY() * 3, isMouseOver());
        }
    }
    void poll() override
    {
        int v = panel.proc.value(param);
        if (v != shown) {
            shown = v;
            repaint();
        }
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        if (hostMenu(*this, e, panel.proc.param(param)))
            return;
        int lo = PARAMS[param].lo, v = panel.proc.value(param) - lo;
        if (n == 2)
            v = 1 - v;
        else {
            float t = vertical ? e.position.y / (float)getHeight() : e.position.x / (float)getWidth();
            v = juce::jlimit(0, n - 1, (int)(t * (float)n));
            if (invert)
                v = n - 1 - v;
        }
        panel.proc.setValue(param, lo + v);
        panel.touch(param);
        poll();
    }
    swtd::Found tip() { swtd::Found f; f.param = panel.proc.param(param); return f; }
    bool invert = false;                         /* (a vertical TRANSPOSE: UP at the top) */

private:
    Panel &panel;
    int param;
    juce::Colour colour;
    int n;
    bool vertical, slideSw;
    int shown = -99;
};

/* ------------------------------------------------------------------------------- the wheels --- */
/* PITCH (back to the middle when let go) and MOD: as MIDI from the panel, as a keyboard's wheels would send it */
class Wheel : public juce::Component, public Panel::Live
{
public:
    Wheel(Panel &p, bool pitchWheel) : panel(p), pitch(pitchWheel) { pos = pitch ? 0.5f : 0.0f; }
    void paint(juce::Graphics &g) override { pony::wheel(g, getLocalBounds().toFloat().reduced(2.0f), pos); }
    void poll() override {}
    void mouseDown(const juce::MouseEvent &e) override { startY = e.position.y; start = pos; }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        set(juce::jlimit(0.0f, 1.0f, start + (startY - e.position.y) / (float)getHeight()));
    }
    void mouseUp(const juce::MouseEvent &) override
    {
        if (pitch)
            set(0.5f);
    }

private:
    void set(float v)
    {
        if (v == pos)
            return;
        pos = v;
        repaint();
        auto m = pitch ? juce::MidiMessage::pitchWheel(1, juce::jlimit(0, 16383, (int)std::lround(v * 16383.0f)))
                       : juce::MidiMessage::controllerEvent(1, 1, juce::jlimit(0, 127, (int)std::lround(v * 127.0f)));
        m.setTimeStamp(juce::Time::getMillisecondCounterHiRes() * 0.001);
        panel.proc.uiMidi.addMessageToQueue(m);
    }
    Panel &panel;
    bool pitch;
    float pos = 0.0f, start = 0.0f, startY = 0.0f;
};
} // namespace

/* ---------------------------------------------------------------------------------- OLED --- */
class Oled : public juce::Component, public Panel::Live
{
public:
    explicit Oled(Panel &p) : panel(p) {}
    void paintWarm(juce::Graphics &g)
    {
        /* the warm-up, as on a cold synth just switched on: WARMING UP with steam either side, a cursor across */
        using namespace juce;
        const float w = panel.proc.warmNow.load();
        if (w <= 0.0f || panel.page != Panel::P_HOME)
            return;
        auto r = getLocalBounds().toFloat().reduced(7.0f, 5.0f);
        auto band = r.removeFromBottom(24.0f);
        g.setColour(Colours::black);
        g.fillRect(band.expanded(2.0f, 1.0f));
        const float t = (float)(Time::getMillisecondCounterHiRes() * 0.001);
        auto f = font(Face::mono, 10.5f);
        g.setFont(f);
        g.setColour(col::oled);
        auto txt = band.removeFromTop(13.0f);
        g.drawText("WARMING UP", txt, Justification::centred, false);
        for (int side = 0; side < 2; side++) {   /* the steam: three wisps rising and wavering, as over a hot cup */
            float cx = side == 0 ? txt.getX() + 12.0f : txt.getRight() - 12.0f;
            for (int k = 0; k < 3; k++) {
                Path p;
                float x0 = cx + (float)(k - 1) * 4.0f, y0 = txt.getBottom();
                p.startNewSubPath(x0, y0);
                for (int j = 1; j <= 8; j++) {
                    float yy = y0 - (float)j * 1.4f;
                    p.lineTo(x0 + 1.4f * std::sin(t * 3.0f + (float)j * 0.9f + (float)k * 2.1f), yy);
                }
                g.setColour(col::oled.withAlpha(0.35f + 0.25f * std::sin(t * 2.0f + (float)k)));
                g.strokePath(p, PathStrokeType(0.9f));
            }
        }
        auto bar = band.reduced(6.0f, 3.5f);
        g.setColour(col::oledDim);
        g.drawRect(bar, 0.8f);
        g.setColour(col::oled);
        g.fillRect(bar.reduced(1.5f).withWidth((bar.getWidth() - 3.0f) * (1.0f - w)));
    }
    void poll() override
    {
        if (panel.proc.warmNow.load() > 0.0f || warmShown) {
            warmShown = panel.proc.warmNow.load() > 0.0f;
            repaint();
        }
        juce::String s = signature();
        if (s != last) {
            last = s;
            repaint();
        }
    }
    void paint(juce::Graphics &g) override
    {
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        g.setColour(Colour(0xff000000));
        g.fillRoundedRectangle(r, 2.0f);
        auto in = r.reduced(7.0f, 5.0f);
        auto &proc = panel.proc;
        auto mono = [&](float h) { return font(Face::mono, h); };
        auto sans = [&](float h) { return font(Face::label, h); };
        bool transient = Time::getMillisecondCounterHiRes() * 0.001 - panel.shownAt < SHOW_FOR;
        auto page = panel.page;
        if (page == Panel::P_HOME && panel.msg.isNotEmpty() && transient) {
            g.setColour(col::oled);
            g.setFont(sans(15.0f));
            g.drawFittedText(panel.msg, in.toNearestInt(), Justification::centred, 3, 0.8f);
            return;
        }
        if (page == Panel::P_HOME) {
            /* the corners: BPM, CLK DIVIDE; ARP, EFFECT; the program large between */
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            g.drawText("BPM", in.withHeight(12.0f), Justification::centredLeft, false);
            g.drawText("VALUE", in.withHeight(12.0f), Justification::centredRight, false);
            g.setColour(col::oled);
            g.setFont(mono(14.0f));
            auto row2 = in.withTrimmedTop(12.0f).withHeight(15.0f);
            g.drawText(String((int)std::lround(proc.bpmNow.load())), row2, Justification::centredLeft, false);
            g.drawText(DIVIDE_NAME[jlimit(0, NDIVIDE - 1, proc.value(P_DIVIDE))], row2, Justification::centredRight, false);
            auto mid = in.withTrimmedTop(30.0f).withTrimmedBottom(30.0f);
            if (panel.shownParam >= 0 || panel.shownGlobal) {
                String n, v;
                what(n, v);
                if (false) {
                } else if (transient) {
                    g.setFont(sans(12.5f));
                    g.drawText(n, mid.removeFromTop(14.0f), Justification::centred, true);
                    g.setFont(sans(v.length() > 11 ? 16.0f : 21.0f));
                    g.drawFittedText(v, mid.toNearestInt(), Justification::centred, 1, 0.6f);
                } else
                    nameAndScope(g, mid);
            } else
                nameAndScope(g, mid);
            auto bot = in.withTrimmedTop(in.getHeight() - 28.0f);
            g.setFont(mono(13.0f));
            g.setColour(proc.value(P_ARP_ON) ? col::oled : col::oledDim);
            g.drawText(PARAMS[P_ARP_MODE].choice[jlimit(0, NARPMODE - 1, proc.value(P_ARP_MODE))], bot.withHeight(15.0f), Justification::centredLeft, false);
            g.setColour(col::oled);
            {
                const int md = jlimit(0, NMODE - 1, proc.value(P_MODE)), vc = proc.value(P_VOICES);
                const char *mt = md == MD_POLY && vc == VC_POLY4 ? "POLY 4" : md == MD_POLY && vc == VC_POLY8 ? "POLY 8" : md == MD_MONO ? "MONO" : md == MD_UNI ? "UNISON" : "PARA";
                g.drawText(mt, bot.withHeight(15.0f), Justification::centredRight, false);
            }
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            g.drawText("ARP", bot.withTrimmedTop(15.0f), Justification::centredLeft, false);
            g.drawText("MODE", bot.withTrimmedTop(15.0f), Justification::centredRight, false);
            return;
        }
        if (page == Panel::P_SEQ) {
            auto s = proc.seqCopy();
            bool rec = proc.recording.load();
            int st = rec ? proc.recStepNow.load() : jmax(0, proc.seqStepNow.load());
            g.setColour(col::oled);
            g.setFont(sans(13.5f));
            String head = rec ? (proc.value(P_SEQ_PLAY) ? "TRANSPOSE: play a key" : "RECORD") : "SEQUENCER";
            g.drawText(head, in.removeFromTop(16.0f), Justification::centredLeft, true);
            g.setFont(mono(13.0f));
            g.drawText("Step " + String(st + 1) + " / " + String(jmax<int>(s.length, rec ? st + 1 : 1)) +
                           (proc.seqTransNow.load() ? "  T" + String(proc.seqTransNow.load() > 0 ? "+" : "") + String(proc.seqTransNow.load()) : String()),
                       in.removeFromTop(16.0f), Justification::centredLeft, false);
            static const char *const N[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
            int show = rec && st > 0 ? st - 1 : st;
            String notes;
            for (int k = 0; k < SEQ_NOTES; k++) {
                int n = s.note[show % SEQ_STEPS][k];
                if (n == PN_TIE && k == 0)
                    notes = "tie";
                else if (n >= 2)
                    notes += String(N[(n - 2) % 12]) + String((n - 2) / 12 - 2) + " ";
            }
            g.drawFittedText(notes.isEmpty() ? String("rest") : notes, in.removeFromTop(30.0f).toNearestInt(), Justification::centredTop, 2, 0.7f);
            g.setColour(col::oledDim);
            g.setFont(sans(10.5f));
            g.drawText(rec ? "program: rest   write: tie" : "PLAY starts, RECORD records", in, Justification::centredLeft, true);
            return;
        }
        /* a page of lines: the one in hand large */
        auto es = panel.entries();
        if (es.empty())
            return;
        int it = jlimit(0, (int)es.size() - 1, panel.item);
        String title = page == Panel::P_PROGRAM ? "PROGRAM" : "GLOBALS";
        g.setColour(col::oledDim);
        g.setFont(sans(11.0f));
        g.drawText(title, in.removeFromTop(13.0f), Justification::centredLeft, false);
        g.setColour(col::oled);
        g.setFont(sans(14.0f));
        g.drawText(String(it + 1) + ". " + es[(size_t)it].label, in.removeFromTop(18.0f), Justification::centredLeft, true);
        auto &e = es[(size_t)it];
        int v = e.get();
        g.setFont(sans(22.0f));
        g.drawFittedText(e.text ? e.text(v) : String(v), in.removeFromTop(32.0f).toNearestInt(), Justification::centred, 1, 0.6f);
        if (it + 1 < (int)es.size()) {
            g.setColour(col::oledDim);
            g.setFont(sans(11.5f));
            g.drawText(String(it + 2) + ". " + es[(size_t)it + 1].label, in, Justification::centredLeft, true);
        }
    }
    /* the glass over it (as on PROBLEM 6): the room's window out of focus, the lamp's soft diagonal band, the top a touch
       brighter, its lip lit, its foot in the bezel's shadow; a little dust */
    void paintOverChildren(juce::Graphics &g) override
    {
        paintWarm(g);
        using namespace juce;
        auto r = getLocalBounds().toFloat();
        Graphics::ScopedSaveState ss(g);
        Path clip;
        clip.addRoundedRectangle(r, 2.0f);
        g.reduceClipRegion(clip);
        const float w = r.getWidth(), h = r.getHeight();
        {   /* the window, far out of focus: a soft cool glow at the top right, no edges */
            float cx = r.getX() + w * 0.74f, cy = r.getY() + h * 0.05f;
            ColourGradient win(Colour(0xffe6efff).withAlpha(0.10f), cx, cy, Colour(0xffe6efff).withAlpha(0.0f), cx + w * 0.30f, cy, true);
            win.addColour(0.45, Colour(0xffe6efff).withAlpha(0.05f));
            g.setGradientFill(win);
            g.fillEllipse(Rectangle<float>(w * 0.62f, h * 0.9f).withCentre({cx, cy}));
        }
        {   /* the lamp's sheen: a wide diagonal band, its edges fading out softly */
            Graphics::ScopedSaveState s2(g);
            g.addTransform(AffineTransform::shear(-0.55f, 0.0f).translated(h * 0.55f * 0.5f + r.getY() * 0.55f, 0.0f));
            float bx = r.getX() + w * 0.30f, bw = w * 0.30f;
            ColourGradient bg(Colours::white.withAlpha(0.0f), bx - bw * 0.5f, 0.0f, Colours::white.withAlpha(0.0f), bx + bw * 0.5f, 0.0f, false);
            bg.addColour(0.30, Colours::white.withAlpha(0.025f));
            bg.addColour(0.50, Colours::white.withAlpha(0.06f));
            bg.addColour(0.70, Colours::white.withAlpha(0.025f));
            g.setGradientFill(bg);
            g.fillRect(Rectangle<float>(bx - bw * 0.5f, r.getY(), bw, h));
        }
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(0.06f), 0.0f, r.getY(), Colours::transparentWhite, 0.0f, r.getY() + h * 0.5f, false));
        g.fillRect(r);
        g.setColour(Colours::white.withAlpha(0.16f));
        g.drawHorizontalLine((int)r.getY() + 1, r.getX() + 2.0f, r.getRight() - 2.0f);
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.35f), 0.0f, r.getBottom(), Colours::transparentBlack, 0.0f, r.getBottom() - 4.0f, false));
        g.fillRect(r.withTop(r.getBottom() - 4.0f));
        Random rnd(4711);                              /* a little dust, mostly near the edges */
        for (int i = 0; i < 26; i++) {
            float x = r.getX() + rnd.nextFloat() * w, y = r.getY() + rnd.nextFloat() * h;
            float edge = jmin(jmin(x - r.getX(), r.getRight() - x), jmin(y - r.getY(), r.getBottom() - y));
            if (edge > 18.0f && rnd.nextFloat() < 0.7f)
                continue;
            float s = rnd.nextFloat() < 0.9f ? 0.6f + rnd.nextFloat() * 0.6f : 1.3f + rnd.nextFloat() * 0.8f;
            g.setColour(Colours::white.withAlpha(0.10f + rnd.nextFloat() * 0.14f));
            g.fillEllipse(x, y, s, s * (0.7f + rnd.nextFloat() * 0.5f));
        }
    }
    void mouseWheelMove(const juce::MouseEvent &, const juce::MouseWheelDetails &w) override
    {
        int d = w.deltaY > 0 ? 1 : w.deltaY < 0 ? -1 : 0;
        if (d)
            panel.valueTurn(d);
    }
    void mouseDown(const juce::MouseEvent &e) override
    {
        /* a right click on the home page: PARA (the original's paraphony) or true POLY with 4 or 8 voices */
        if (e.mods.isPopupMenu() && panel.page == Panel::P_HOME && !panel.shownGlobal && panel.shownParam < 0) {
            panel.voiceMenu(getScreenBounds());
            return;
        }
        /* a right click: the host's menu for the parameter on show */
        if (hostMenu(*this, e, panel.shownGlobal ? panel.shownGlobal : panel.shownParam >= 0 ? panel.proc.param(panel.shownParam) : nullptr))
            return;
        dragged = false;
        dragFrom = 0;
        if (panel.page == Panel::P_HOME)
            panel.programMenu(getScreenBounds());
        else if (panel.page != Panel::P_SEQ)
            panel.entryMenu(getScreenBounds());
    }
    void mouseDrag(const juce::MouseEvent &e) override
    {
        if (dragFrom == 0)
            return;
        int px = e.mods.isShiftDown() ? 8 : 2;  /* 2 px a step; shift for fine */
        int steps = (dragFrom - e.getPosition().y) / px;
        if (steps != 0) {
            panel.valueTurn(steps);
            dragFrom -= steps * px;
            dragged = true;
        }
    }
private:
    int dragFrom = 0;
    bool dragged = false;
    /* the program's name; while it sounds, the output's scope under it */
    void nameAndScope(juce::Graphics &g, juce::Rectangle<float> mid)
    {
        auto &proc = panel.proc;
        if (proc.scopeLevel.load() < 0.0005f) {
            name(g, mid);
            return;
        }
        g.setColour(col::oled);
        g.setFont(font(Face::label, 15.0f));
        g.drawFittedText(proc.programName(), mid.removeFromTop(17.0f).toNearestInt(), juce::Justification::centred, 1, 0.65f);
        std::vector<float> ys(PnyProcessor::SCOPE_N);
        float pk = 0.0f;
        for (size_t i = 0; i < ys.size(); i++) {
            ys[i] = proc.scope[i].load(std::memory_order_relaxed);
            pk = std::max(pk, std::fabs(ys[i]));
        }
        trace(g, mid.reduced(2.0f, 1.0f), ys, 1.0f / std::max(0.05f, pk));   /* (scaled to fill it: a quiet sound shows too) */
    }
    /* a wave drawn across r (values -1..1 times gain), one line */
    static void trace(juce::Graphics &g, juce::Rectangle<float> r, const std::vector<float> &ys, float gain)
    {
        if (ys.size() < 2) return;
        juce::Path p;
        for (size_t i = 0; i < ys.size(); i++) {
            float x = r.getX() + r.getWidth() * (float)i / (float)(ys.size() - 1);
            float y = r.getCentreY() - juce::jlimit(-1.0f, 1.0f, ys[i] * gain) * r.getHeight() * 0.5f;
            if (i == 0) p.startNewSubPath(x, y); else p.lineTo(x, y);
        }
        g.setColour(col::oledDim);
        g.fillRect(r.getX(), r.getCentreY() - 0.25f, r.getWidth(), 0.5f);
        g.setColour(col::oled);
        g.strokePath(p, juce::PathStrokeType(1.4f, juce::PathStrokeType::curved, juce::PathStrokeType::rounded));
    }
    void name(juce::Graphics &g, juce::Rectangle<float> mid)
    {
        g.setColour(col::oled);
        g.setFont(font(Face::label, 20.0f));
        g.drawFittedText(panel.proc.programName(), mid.toNearestInt(), juce::Justification::centred, 1, 0.65f);
    }
    void what(juce::String &name, juce::String &val) const
    {
        if (panel.shownGlobal) {
            name = panel.shownGlobal->getName(30);
            val = panel.shownGlobal->getCurrentValueAsText();
            return;
        }
        int p = panel.shownParam;
        name = PARAMS[p].name;
        val = panel.valueText(p, panel.proc.value(p));
    }
    juce::String signature() const
    {
        auto &proc = panel.proc;
        bool transient = juce::Time::getMillisecondCounterHiRes() * 0.001 - panel.shownAt < SHOW_FOR;
        juce::String s;
        s << (int)panel.page << "|" << panel.item << "|" << proc.getCurrentProgram() << "|" << (int)std::lround(proc.bpmNow.load()) << "|"
          << (int)transient << "|" << panel.shownParam << "|" << panel.msg << "|"
          << proc.value(P_DIVIDE) << proc.value(P_ARP_MODE) << proc.value(P_ARP_ON) << proc.value(P_MODE);
        juce::String n, v;
        if (panel.page == Panel::P_HOME) {
            if (panel.shownParam >= 0 || panel.shownGlobal)
                what(n, v);
            s << n << v << proc.programName();
            if (proc.scopeLevel.load() >= 0.0005f)
                s << "|" << proc.scopeSeq.load();          /* (the scope moves: repaint) */
        } else if (panel.page == Panel::P_SEQ) {
            auto sd = proc.seqCopy();
            uint64_t h = 1469598103934665603ull;
            for (size_t i = 0; i < sizeof sd; i++)
                h = (h ^ reinterpret_cast<const uint8_t *>(&sd)[i]) * 1099511628211ull;
            s << (juce::int64)h << proc.seqStepNow.load() << "|" << proc.recStepNow.load() << (int)proc.recording.load()
              << proc.seqTransNow.load() << proc.value(P_SEQ_PLAY);
        } else {
            for (auto &e : panel.entries())
                s << e.get() << ",";
        }
        return s;
    }
    bool warmShown = false;
    Panel &panel;
    juce::String last;
};

/* ============================================================================ the panel === */
template <class T, class... A> T *Panel::add(A &&...a)
{
    auto c = std::make_unique<T>(std::forward<A>(a)...);
    T *raw = c.get();
    addAndMakeVisible(*raw);
    if (auto *lv = dynamic_cast<Live *>(raw))
        live.push_back(lv);
    parts.push_back(std::move(c));
    return raw;
}

Panel::PnyPanel(PnyProcessor &p) : proc(p)
{
    f5ui::printScale = 1.2f;             /* (the desktop panel's legends: larger, readable on a 1080p screen) */
    setLookAndFeel(&look);
    setSize(W, H);
    bank = bankOf(proc.getCurrentProgram());
    build();
    for (auto *c : getChildren()) {           /* (each control to its band's place) */
        if (firstOrder)
            break;
        auto b = c->getBounds();
        const float dy = bandShift((float)b.getCentreY());
        if (auto *l = dynamic_cast<Leds *>(c))
            l->moveBy(dy);
        else
            c->setTopLeftPosition(b.getX(), b.getY() + (int)dy);
    }
    startTimerHz(30);
}
Panel::~PnyPanel()
{
    stopTimer();
    if (dialog != nullptr)                       /* (an open WRITE dialog goes with the editor: it uses its look) */
        delete dialog.getComponent();
    setLookAndFeel(nullptr);
}

juce::String Panel::valueText(int p, int v) const
{
    if ((p == P_LFO_RATE && proc.value(P_LFO_SYNC)) || (p == P_LFO2_RATE && proc.value(P_LFO2_SYNC)))   /* (synced: a note value) */
        return LFO_SYNC_NAME[juce::jlimit(0, NLFOSYNC - 1, v * NLFOSYNC / 128)];
    char t[40];
    paramText(p, v, t, sizeof t);
    return juce::String(t);
}

void Panel::message(const juce::String &m)
{
    msg = m;
    shownParam = -1;
    shownGlobal = nullptr;
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    page = P_HOME;
}

void Panel::touch(int p)
{
    shownParam = p;
    shownGlobal = nullptr;
    msg.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (page != P_SEQ)
        page = P_HOME;
}
void Panel::touchGlobal(juce::RangedAudioParameter *p)
{
    shownGlobal = p;
    shownParam = -1;
    msg.clear();
    shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
    if (page != P_SEQ)
        page = P_HOME;
}

int Panel::bankOf(int pr) const { return pr < NFACTORY ? pr / 10 : (pr - NFACTORY) / 10; }

void Panel::gotoProgram(int index)
{
    if (index < 0 || index >= proc.programCount())
        return;
    proc.setCurrentProgram(index);
    bank = bankOf(index);
    shownParam = -1;
    shownGlobal = nullptr;
    msg.clear();
    page = P_HOME;
}

/* the pages' lines */
std::vector<Panel::Entry> Panel::entries() const
{
    std::vector<Entry> es;
    auto *self = const_cast<Panel *>(this);
    auto pe = [&](int p, const char *label = nullptr) {
        Entry e;
        e.label = label ? label : PARAMS[p].name;
        e.lo = PARAMS[p].lo;
        e.hi = PARAMS[p].hi;
        e.get = [self, p] { return self->proc.value(p); };
        e.set = [self, p](int v) { self->proc.setValue(p, v); };
        e.text = [self, p](int v) { return self->valueText(p, v); };
        es.push_back(e);
    };
    switch (page) {
    case P_PROGRAM:
        /* what the OB-6 keeps behind a held button or in its globals, here per program */
        for (int p : std::initializer_list<int>{P_VOICES, P_TRIGGER, P_PB_RANGE, P_TRANSPOSE, P_VEL_AMP, P_VEL_FLT, P_VCM, P_DRIFT, P_ARP_MODE, P_ARP_OCT, P_DIVIDE,
                      P_GATE, P_SWING, P_BPM})
            pe(p);
        break;
    case P_GLOBAL: {
        auto gp = [&](const char *id, const char *label) {
            auto *q = proc.apvts.getParameter(id);
            Entry e;
            e.label = label;
            auto *ip = dynamic_cast<juce::AudioParameterInt *>(q);
            auto *cp = dynamic_cast<juce::AudioParameterChoice *>(q);
            e.lo = ip ? ip->getRange().getStart() : 0;
            e.hi = ip ? ip->getRange().getEnd() : cp ? cp->choices.size() - 1 : 1;
            e.get = [q, ip, cp] { return ip ? ip->get() : cp ? cp->getIndex() : (q->getValue() > 0.5f ? 1 : 0); };
            e.set = [q, ip, cp](int v) {
                q->beginChangeGesture();
                if (ip)
                    q->setValueNotifyingHost(q->convertTo0to1((float)v));
                else if (cp)
                    q->setValueNotifyingHost(q->convertTo0to1((float)v));
                else
                    q->setValueNotifyingHost(v ? 1.0f : 0.0f);
                q->endChangeGesture();
            };
            e.text = [q, ip, cp](int v) { return (ip || cp) ? q->getText(q->convertTo0to1((float)v), 20) : q->getText(v ? 1.0f : 0.0f, 20); };
            es.push_back(e);
        };
        gp("quality", "Quality (CPU)");
        gp("host_sync", "Host Sync");
        gp("warmup", "Warm-Up on start");
        gp("transpose", "Transpose");
        gp("master_coarse", "Master Coarse");
        gp("master_fine", "Master Fine");
        {
            Entry e;
            e.label = "Window Size";
            e.lo = 5;
            e.hi = 16;
            e.get = [self] { return (int)std::lround(self->proc.uiScale.load() * 10.0f); };
            e.set = [self](int v) {
                if (auto *ed = self->findParentComponentOfClass<PnyEditor>())
                    ed->setSize((int)std::lround(W * v / 10.0), (int)std::lround(H * v / 10.0));
            };
            e.text = [](int v) { return juce::String(v * 10) + " %"; };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Compare (the saved sound)";
            e.lo = 0;
            e.hi = 1;
            e.get = [self] { return self->proc.compare ? 1 : 0; };
            e.set = [self](int v) { self->proc.setCompare(v != 0); };
            e.text = [](int v) { return juce::String(v ? "On" : "Off"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "MPE";
            e.lo = 0;
            e.hi = 1;
            e.get = [self] { return self->proc.mpeOn.load() ? 1 : 0; };
            e.set = [self](int v) { self->proc.mpeOn = v != 0; };
            e.text = [](int v) { return juce::String(v ? "On" : "Off"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Panic (all notes off)";
            e.lo = 0;
            e.hi = 1;
            e.get = [] { return 0; };
            e.set = [self](int) { self->proc.command(PnyProcessor::C_PANIC); };
            e.text = [](int) { return juce::String("turn VALUE"); };
            es.push_back(e);
        }
        {
            Entry e;
            e.label = "Init Patch";
            e.lo = 0;
            e.hi = 1;
            e.get = [] { return 0; };
            e.set = [self](int) { self->gotoProgram(0); };
            e.text = [](int) { return juce::String("turn VALUE"); };
            es.push_back(e);
        }
        break;
    }
    default: break;
    }
    return es;
}

void Panel::openPage(Page p, int at)
{
    page = p;
    item = at;
    msg.clear();
}

void Panel::selectTurn(int d)
{
    if (page == P_HOME) {
        openPage(P_PROGRAM);
        return;
    }
    if (page == P_SEQ) {
        if (d < 0)
            proc.command(PnyProcessor::C_BACK);
        return;
    }
    auto es = entries();
    item = juce::jlimit(0, juce::jmax(0, (int)es.size() - 1), item + d);
}

void Panel::valueTurn(int d)
{
    if (page == P_HOME) {
        if (shownGlobal) {
            shownGlobal->beginChangeGesture();
            if (auto *ip = dynamic_cast<juce::AudioParameterInt *>(shownGlobal))
                shownGlobal->setValueNotifyingHost(shownGlobal->convertTo0to1((float)(ip->get() + d)));
            else
                shownGlobal->setValueNotifyingHost(juce::jlimit(0.0f, 1.0f, shownGlobal->getValue() + 0.01f * (float)d));
            shownGlobal->endChangeGesture();
            shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
        } else if (shownParam >= 0) {
            int range = PARAMS[shownParam].hi - PARAMS[shownParam].lo;
            proc.setValue(shownParam, proc.value(shownParam) + d * (range > 300 ? 4 : 1));
            shownAt = juce::Time::getMillisecondCounterHiRes() * 0.001;
        } else
            gotoProgram(((proc.getCurrentProgram() + d) % proc.programCount() + proc.programCount()) % proc.programCount());
        return;
    }
    if (page == P_SEQ)
        return;
    auto es = entries();
    if (es.empty())
        return;
    auto &e = es[(size_t)juce::jlimit(0, (int)es.size() - 1, item)];
    e.set(juce::jlimit(e.lo, e.hi, e.get() + d));
}

void Panel::entryMenu(juce::Rectangle<int> screen)
{
    auto es = entries();
    if (es.empty())
        return;
    int it = juce::jlimit(0, (int)es.size() - 1, item);
    auto e = es[(size_t)it];
    juce::PopupMenu m;
    m.addSectionHeader(e.label);
    int cur = e.get();
    if (e.hi - e.lo > 64) {                      /* a long range: in groups of 32 */
        for (int g0 = e.lo; g0 <= e.hi; g0 += 32) {
            juce::PopupMenu sub;
            int g1 = juce::jmin(e.hi, g0 + 31);
            for (int v = g0; v <= g1; v++)
                sub.addItem(v - e.lo + 1, e.text ? e.text(v) : juce::String(v), true, v == cur);
            m.addSubMenu((e.text ? e.text(g0) : juce::String(g0)) + "  ..  " + (e.text ? e.text(g1) : juce::String(g1)), sub, true,
                         nullptr, cur >= g0 && cur <= g1);
        }
    } else {
        for (int v = e.lo; v <= e.hi; v++)
            m.addItem(v - e.lo + 1, e.text ? e.text(v) : juce::String(v), true, v == cur);
    }
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(200), [self, e](int r) {
        if (self && r > 0)
            e.set(e.lo + r - 1);
    });
}

void Panel::voiceMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    const int md = proc.value(P_MODE), vc = proc.value(P_VOICES);
    m.addSectionHeader("VOICES");
    m.addItem(1, "Paraphonic (original, 4 oscillators)", true, md == MD_POLY && vc == VC_PARA4);
    m.addItem(2, "Poly 4 voices", true, md == MD_POLY && vc == VC_POLY4);
    m.addItem(3, "Poly 8 voices", true, md == MD_POLY && vc == VC_POLY8);
    const int tr = proc.value(P_TRIGGER);
    m.addSectionHeader("TRIGGER");
    m.addItem(11, "Single (original: MONO plays legato)", true, tr == TR_SINGLE);
    m.addItem(12, "Multi (every key starts the contours again)", true, tr == TR_MULTI);
    m.addItem(13, "Reset (every key starts them from zero)", true, tr == TR_RESET);
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(220), [self](int r) {
        if (!self || r <= 0)
            return;
        if (r > 10) {
            self->proc.setValue(P_TRIGGER, r - 11);
            self->touch(P_TRIGGER);
            return;
        }
        self->proc.setValue(P_VOICES, r == 2 ? VC_POLY4 : r == 3 ? VC_POLY8 : VC_PARA4);
        self->proc.setValue(P_MODE, MD_POLY);
        self->touch(P_MODE);
    });
}

void Panel::programMenu(juce::Rectangle<int> screen)
{
    juce::PopupMenu m;
    m.addSectionHeader("FACTORY");
    for (int i = 0; i < NFACTORY; i++)
        m.addItem(i + 1, juce::String(i).paddedLeft('0', 3) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    m.addSeparator();
    m.addSectionHeader("YOUR PROGRAMS");
    swtd::presets::addGrouped(m, proc.userCategories, proc.getCurrentProgram() - NFACTORY, [this](juce::PopupMenu &t, int u) {
        int i = NFACTORY + u;
        t.addItem(i + 1, juce::String(100 + u) + "   " + proc.getProgramName(i), true, i == proc.getCurrentProgram());
    });
    if (proc.userPrograms.empty())
        m.addItem(-1, "(WRITE keeps the sound as a program of your own)", false, false);
    m.addSeparator();
    m.addItem(900000, "MPE (each note its own bend, pressure, slide)", true, proc.mpeOn.load());
    juce::Component::SafePointer<Panel> self(this);
    m.showMenuAsync(juce::PopupMenu::Options().withTargetScreenArea(screen).withMinimumWidth(260), [self](int r) {
        if (self && r == 900000)
            self->proc.mpeOn = !self->proc.mpeOn.load();
        else if (self && r > 0)
            self->gotoProgram(r - 1);
    });
}

void Panel::writeDialog()
{
    auto *w = new juce::AlertWindow("WRITE", "Keep the sound as a program of your own:", juce::MessageBoxIconType::NoIcon, this);
    w->setLookAndFeel(&look);
    w->addTextEditor("name", proc.programName(), "Name");
    w->addButton("Write", 1, juce::KeyPress(juce::KeyPress::returnKey));
    w->addButton("Cancel", 0, juce::KeyPress(juce::KeyPress::escapeKey));
    pfio::addButtons(*w);   /* Folder, Import... */
    juce::Component::SafePointer<Panel> self(this);
    dialog = w;
    pdlg::showInside(*this, w);
    w->enterModalState(true, juce::ModalCallbackFunction::create([self, w](int r) {
                           if (self && pfio::handle(r, *self, PnyProcessor::programFolder(), ".obm", "program", [self] { if (self) { self->proc.rescanUser(); self->repaint(); } }))
                               return;
                           if (self && r == 1) {
                               int k = pdlg::checked(self->proc.writeProgram(w->getTextEditorContents("name")), *self);
                               if (k >= 0) {
                                   self->bank = self->bankOf(k);
                                   self->message("Written: U" + juce::String(k - NFACTORY + 1).paddedLeft('0', 2));
                               }
                           }
                       }),
                       true);
}

/* ------------------------------------------------------------------------------- the build --- */
namespace L
{
/* the places (panel units), as the Poly D has them (Thomann's photos, scaled): the face's sections left to right, their
 * names printed at the foot; under the face the left-hand strip (LFO, GLIDE, TRANSPOSE, the wheels) and ours (the
 * program display, its keys, STUDIO, PHONE, the nameplate) */
constexpr float CHEEK = 40.0f;
constexpr float FACE_B = 500;                    /* the face's bottom */
constexpr float R[4] = {82, 186, 290, 392};      /* the four rows */
constexpr float NAMEY = 470;                     /* the sections' names */
constexpr float S0 = 40, S1 = 230, S2 = 590, S3 = 872, S4 = 1231.8, S5 = 1580.9, S6 = 1680;   /* the sections' borders */
/* CONTROLLERS */
constexpr float CA = 92, CB = 182;
/* OSCILLATOR BANK: OSC 4 CONTROL, RANGE, FREQUENCY, WAVEFORM */
constexpr float O4C = 258, ORG = 290.5f, OFQ = 411.5f, OWV = 526.5f;
/* MIXER: the volumes, their ON rockers, EXT IN / NOISE knobs, the noise colour */
constexpr float MV = 640, MR = 724, MK = 818, MW = 884;
constexpr float MEXT = 134, MNOI = 340;
/* FILTER and LOUDNESS CONTOUR: the switch column, three knobs */
constexpr float FS = 910.8;
constexpr float FK[3] = {997, 1083.2, 1167.2};
constexpr float FSW[5] = {54, 118, 182, 246, 310};
constexpr float SEQ_T = 352;                     /* the sequencer's top line */
/* DISTORTION, CHORUS, HALL */
constexpr float DK[3] = {1277.1, 1369.7, 1462.4};
constexpr float DON = 1539.9;
constexpr float CHO[2] = {1335.3, 1434.4};
/* the sequencer: its keys, the page LEDs, BACK / TIE, the pads */
constexpr float SQB[4] = {917.2, 966.8, 1016.4, 1065.9};
constexpr float SQBY[2] = {392, 430};
constexpr float SQL0 = 1115.5, SQLD = 18.3;
constexpr float PAD0 = 1277.1, PADD = 37.7f, PADY = 412;
/* OUTPUT */
constexpr float OUTX = 1630.4;
/* the strip under the face */
constexpr float BY = 570;
constexpr float LFX[2] = {120, 352}, LFD = 76, SPX = 556;   /* (the strip: LFO 1, LFO 2, LOW SPLIT) */
constexpr float OLX = 700, OLY = 518, OLW = 170, OLH = 104;
constexpr float ENCX = 908;
constexpr float DRAGX = 1216;                      /* (the WAV and MIDI keys: midway between STUDIO and the plate) */
constexpr float SK = 46;
} // namespace L

void Panel::build()
{
    using juce::Rectangle;
    using namespace L;
    auto P = [this](int p) { return [this, p]() -> juce::RangedAudioParameter * { return proc.param(p); }; };
    auto touchP = [this](int p) { return [this, p](juce::RangedAudioParameter *) { touch(p); }; };
    auto place = [](juce::Component *c, float x, float y, float w, float h) { c->setBounds(Rectangle<float>(w, h).withCentre({x, y}).toNearestInt()); };
    auto knob = [&](float x, float y, int p, float size = KD) {
        auto *c = add<Knob>(*this, P(p), touchP(p), KnobKind::pot);
        c->setName(PARAMS[p].id);                /* (for the test harness) */
        place(c, x, y, size, size);
        return c;
    };
    auto sknob = [&](float x, float y, int p, float size) {   /* a stepped one (RANGE, WAVEFORM): a step a detent */
        auto *c = knob(x, y, p, size);
        c->stepped = true;
        c->wing = true;
        return c;
    };
    auto encoder = [&](float x, float y, std::function<void(int)> f, float size) {
        auto *c = add<Knob>(*this, std::move(f));
        place(c, x, y, size, size);
        return c;
    };
    auto button = [&](float x, float y, std::function<void()> press, std::function<bool()> on) {
        auto *b = add<Btn>(std::move(press), std::move(on));
        place(b, x, y, BW * 2.0f, BH * 2.6f);
        return b;
    };
    /* every switch an ON/OFF key in the sequencer's style: lit is on (the coloured rockers were hard to read and to
       click). A two-way choice (OSC 4 / FILTER EG, NOISE / LFO) is two small keys side by side, one of them lit. */
    auto onKey = [&](float x, float y, int p, float side, bool flat = false, juce::Colour glow = juce::Colour()) {
        auto *b = add<Btn>([this, p] { proc.setValue(p, proc.value(p) ? 0 : 1); touch(p); }, [this, p] { return proc.value(p) != 0; });
        b->param = [this, p] { return proc.param(p); };
        b->glow = glow;
        if (flat) {   /* (little room: the small flat key) */
            b->style = 2;
            b->fw = 40.0f;
            b->fh = 15.0f;
            place(b, x, y, 44.0f, 24.0f);
        } else {
            b->style = 3;
            b->fw = b->fh = side;
            place(b, x, y, side + 6.0f, side + 8.0f);
        }
        return b;
    };
    /* lit in the colours of the old rockers: the mixer's and the effects' orange, MODE's and AUTO DAMP's green, white */
    const juce::Colour LIT_OR(0xffff6a1c), LIT_GR(0xff8ee03a), LIT_WH(0xfff2f2ee);
    auto litOf = [&](juce::Colour c) { return c == juce::Colour(0xfff36a2c) ? LIT_OR : c == juce::Colour(0xff7cc13a) ? LIT_GR : c == juce::Colour(0xffeeeeea) ? LIT_WH : juce::Colour(); };
    auto rocker = [&](float x, float y, int p, juce::Colour col, int = 2, bool = false, bool slider = false) {
        if (slider) {
            for (int k = 0; k < 2; k++) {
                auto *b = add<Btn>([this, p, k] { proc.setValue(p, k); touch(p); }, [this, p, k] { return proc.value(p) == k; });
                b->param = [this, p] { return proc.param(p); };
                b->style = 3;
                b->fw = b->fh = 19.0f;
                place(b, x + (k ? 17.0f : -17.0f), y, 25.0f, 27.0f);
            }
            return;
        }
        onKey(x, y, p, 26.0f, false, litOf(col));
    };
    const juce::Colour ORANGE(0xfff36a2c), TURQ(0xff7fd0cf), GREEN(0xff7cc13a), WHITE(0xffeeeeea);

    /* ---- CONTROLLERS */
    knob(CA, R[0], P_TUNE, KD * 1.36f)->big = true;
    rocker(CB, R[0] + 6.0f, P_OSC_MOD, TURQ);
    for (int i = 0; i < 3; i++) {   /* MODE: three small keys, MONO / UNI / PARA (PARA's key: the original's paraphony) */
        auto *b = add<Btn>([this, i] {
            proc.setValue(P_MODE, i);
            if (i == MD_POLY)
                proc.setValue(P_VOICES, VC_PARA4);
            touch(P_MODE);
        },
                           [this, i] { return proc.value(P_MODE) == i && (i != MD_POLY || proc.value(P_VOICES) == VC_PARA4); });
        b->param = [this] { return proc.param(P_MODE); };
        b->glow = juce::Colour(0xff8ee03a);
        b->style = 3;
        b->fw = 19.0f;
        b->fh = 19.0f;
        place(b, CA + 24.0f * (float)(i - 1), R[1], 23.0f, 30.0f);
    }
    rocker(CB, R[1], P_AUTODAMP, GREEN);
    knob(CA, R[2], P_GLIDE);
    knob(CB, R[2], P_MODMIX);
    rocker(CA, R[3] + 4.0f, P_MODSRC_A, juce::Colours::black, 2, false, true);
    rocker(CB, R[3] + 4.0f, P_MODSRC_B, juce::Colours::black, 2, false, true);

    /* ---- OSCILLATOR BANK */
    const int rg[4] = {P_O1_RANGE, P_O2_RANGE, P_O3_RANGE, P_O4_RANGE}, wv[4] = {P_O1_WAVE, P_O2_WAVE, P_O3_WAVE, P_O4_WAVE};
    const int fq[4] = {-1, P_O2_FREQ, P_O3_FREQ, P_O4_FREQ};
    for (int i = 0; i < 4; i++) {
        sknob(ORG, R[i], rg[i], KD * 1.30f);
        if (fq[i] >= 0)
            knob(OFQ, R[i] + 8.0f, fq[i], KD * 1.36f)->big = true;
        sknob(OWV, R[i], wv[i], KD * 1.30f);
    }
    rocker(O4C, NAMEY - 2.0f, P_O4_KEY, TURQ, 2, true);   /* (down in the corner, level with the section's name) */
    {   /* each oscillator's red lamp: it plays */
        std::vector<juce::Point<float>> pts;
        for (int i = 0; i < 4; i++)
            pts.push_back({ORG + 38.0f, R[i] - 33.0f});
        add<Leds>(pts, [this](int i) { return juce::jlimit(0.0f, 1.0f, proc.voiceLevel[i].load() * 1.4f); })->fit();
    }

    /* ---- MIXER */
    const int mv[4] = {P_O1_VOL, P_O2_VOL, P_O3_VOL, P_O4_VOL}, mo[4] = {P_O1_ON, P_O2_ON, P_O3_ON, P_O4_ON};
    for (int i = 0; i < 4; i++) {
        knob(MV, R[i], mv[i]);
        rocker(MR, R[i] - 4.0f, mo[i], ORANGE);
    }
    rocker(MR, MEXT, P_EXT_ON, ORANGE);
    knob(MK, MEXT, P_EXT_VOL);
    rocker(MR, MNOI, P_NOISE_ON, ORANGE);
    knob(MK, MNOI, P_NOISE_VOL);
    rocker(MK, MNOI + 68.0f, P_NOISE_PINK, ORANGE, 2, true);
    /* OVERLOAD: the mixer drives the filter hard */
    add<Leds>(std::vector<juce::Point<float>>{{MK, MEXT + 72.0f}}, [this](int) { return proc.overloadNow.load() ? 1.0f : 0.0f; })->fit();

    /* ---- FILTER, LOUDNESS CONTOUR */
    rocker(FS, FSW[0], P_FMODE, TURQ);
    rocker(FS, FSW[1], P_FMOD, TURQ);
    rocker(FS, FSW[2], P_KB1, TURQ);
    rocker(FS, FSW[3], P_KB2, TURQ);
    rocker(FS, FSW[4], P_DECAY_SW, WHITE);
    const int fk[3][3] = {{P_CUTOFF, P_EMPH, P_CONTOUR}, {P_FE_ATT, P_FE_DEC, P_FE_SUS}, {P_AE_ATT, P_AE_DEC, P_AE_SUS}};
    for (int row = 0; row < 3; row++)
        for (int k = 0; k < 3; k++)
            knob(FK[k], R[row], fk[row][k]);

    /* ---- DISTORTION, CHORUS, HALL */
    knob(DK[0], R[0], P_DIST);
    knob(DK[1], R[0], P_DIST_TONE);
    knob(DK[2], R[0], P_DIST_LEVEL);
    rocker(DON, R[0], P_DIST_ON, ORANGE);
    for (int i = 0; i < 2; i++) {
        int p = i ? P_CHO2 : P_CHO1;
        auto *b = add<Btn>([this, p] { proc.setValue(p, proc.value(p) ? 0 : 1); touch(p); }, [this, p] { return proc.value(p) != 0; });
        b->style = 1;
        b->fw = b->fh = 40.0f;
        b->param = P(p);
        place(b, CHO[i], R[1] + 6.0f, 52.0f, 52.0f);
    }
    add<Leds>(std::vector<juce::Point<float>>{{CHO[0] + 30.0f, R[1] - 26.0f}, {CHO[1] + 30.0f, R[1] - 26.0f}},
              [this](int i) { return proc.value(P_CHO_ON) && proc.value(i ? P_CHO2 : P_CHO1) ? 1.0f : 0.0f; })->fit();
    rocker(DON, R[1] + 6.0f, P_CHO_ON, ORANGE);
    knob(DK[0], R[2] + 8.0f, P_HALL_DECAY, KD * 0.86f);
    knob(DK[1], R[2] + 8.0f, P_HALL_TONE, KD * 0.86f);
    knob(DK[2], R[2] + 8.0f, P_HALL_MIX, KD * 0.86f);
    rocker(DON, R[2] + 6.0f, P_HALL_ON, ORANGE);

    /* ---- the SEQUENCER: HOLD/REST, RESET/ACCENT, ARP, PATTERN; PROGRAM, PAGE, PLAY/STOP, REC; BACK, TIE; the pads */
    {
        auto key = [&](float x, float y, std::function<void()> f, std::function<bool()> on) {
            auto *b = add<Btn>(std::move(f), std::move(on));
            b->style = 2;
            b->fw = 40.0f;   /* (narrow, flat keys, as on the hardware) */
            b->fh = 15.0f;
            place(b, x, y, 44.0f, 30.0f);
            return b;
        };
        key(SQB[0], SQBY[0],
            [this] {
                if (proc.recording.load() && !proc.value(P_SEQ_PLAY))
                    proc.command(PnyProcessor::C_REST);
                else
                    proc.command(PnyProcessor::C_HOLD, proc.holdNow.load() ? 0 : 1);
            },
            [this] { return proc.holdNow.load(); });
        key(SQB[1], SQBY[0],
            [this] {
                if (proc.recording.load())
                    proc.command(PnyProcessor::C_ACCENT);
                else
                    proc.command(PnyProcessor::C_PANIC);
            },
            [] { return false; });
        key(SQB[2], SQBY[0], [this] { proc.setValue(P_ARP_ON, proc.value(P_ARP_ON) ? 0 : 1); touch(P_ARP_ON); },
            [this] { return proc.value(P_ARP_ON) != 0; })->param = P(P_ARP_ON);
        key(SQB[3], SQBY[0], [this] { openPage(page == P_SEQ ? P_HOME : P_SEQ); }, [this] { return page == P_SEQ; });
        key(SQB[0], SQBY[1], [this] { openPage(page == P_PROGRAM ? P_HOME : P_PROGRAM); }, [this] { return page == P_PROGRAM; });
        key(SQB[1], SQBY[1],
            [this] {
                seqPage = (seqPage + 1) % 4;
                message("PAGE " + juce::String(seqPage + 1) + ": steps " + juce::String(seqPage * 8 + 1) + "-" + juce::String(seqPage * 8 + 8));
            },
            [] { return false; });
        key(SQB[2], SQBY[1], [this] { proc.setValue(P_SEQ_PLAY, proc.value(P_SEQ_PLAY) ? 0 : 1); touch(P_SEQ_PLAY); },
            [this] { return proc.value(P_SEQ_PLAY) != 0; })->param = P(P_SEQ_PLAY);
        key(SQB[3], SQBY[1], [this] { proc.command(PnyProcessor::C_RECORD, proc.recording.load() ? 0 : 1); openPage(P_SEQ); },
            [this] { return proc.recording.load(); });
        key(SQL0 + 3.5f * SQLD - 20.0f, SQBY[1], [this] { proc.command(PnyProcessor::C_BACK); }, [] { return false; })->fw = 34.0f;
        key(SQL0 + 3.5f * SQLD + 20.0f, SQBY[1], [this] { proc.command(PnyProcessor::C_TIE); }, [] { return false; })->fw = 34.0f;
        /* the page lamps (yellow): the page the sequencer plays, else the one the pads show */
        std::vector<juce::Point<float>> pts;
        for (int i = 0; i < 8; i++)
            pts.push_back({SQL0 + SQLD * (float)i, SQBY[0] - 6.0f});
        auto *l = add<Leds>(pts, [this](int i) {
            int st = proc.seqStepNow.load();
            if (st < 0)
                return i == seqPage ? 0.35f : 0.0f;
            return st / 8 == i ? 1.0f : 0.0f;
        }, [this](int i) { if (i < 4) seqPage = i; });
        l->fit();
        l->yellow = true;
        for (int i = 0; i < 8; i++) {
            auto *b = add<Btn>([this, i] { proc.command(PnyProcessor::C_STEP, seqPage * 8 + i); },
                               [this, i] {
                                   int st = proc.seqStepNow.load();
                                   if (st >= 0)
                                       return st == seqPage * 8 + i;
                                   auto sd = proc.seqCopy();
                                   int s = seqPage * 8 + i;
                                   return s < sd.length && sd.note[s][0] != PN_REST;
                               });
            b->style = 3;
            b->fw = 30.5f;   /* (square, close together) */
            b->fh = 30.5f;
            place(b, PAD0 + PADD * (float)i, PADY, 34.0f, 46.0f);
        }
    }

    /* ---- OUTPUT: VOLUME, MASTER (the plugin's level, where the Poly D has PHONES) */
    knob(OUTX, R[0], P_VOLUME);
    {
        auto *k = add<Knob>(*this, [this] { return proc.apvts.getParameter("volume"); }, [this](juce::RangedAudioParameter *q) { touchGlobal(q); });
        place(k, OUTX, R[1] + 8.0f, KD, KD);
    }

    /* ---- the strip: LFO 1, LFO 2 (each RATE, AMOUNT, its shape, its destination), LOW SPLIT, GLIDE */
    {
        const float LK = KD * 0.64f;
        for (int l = 0; l < 2; l++) {
            const float x0 = LFX[l];
            knob(x0, BY - 20.0f, l ? P_LFO2_RATE : P_LFO_RATE, LK);
            knob(x0 + LFD, BY - 20.0f, l ? P_LFO2_AMT : P_LFO_AMT, LK);
            knob(x0, BY + 30.0f, l ? P_LFO2_SHAPE : P_LFO_SHAPE, LK)->stepped = true;
            knob(x0 + LFD, BY + 30.0f, l ? P_LFO2_DEST : P_LFO_DEST, LK)->stepped = true;
            onKey(x0 - 50.0f, BY + 40.0f, l ? P_LFO2_SYNC : P_LFO_SYNC, 15.0f, false, juce::Colour());   /* SYNC: under its name */
        }
        onKey(SPX, BY - 26.0f, P_SPLIT_ON, 0, true, juce::Colour(0xffff6a1c));
        knob(SPX + 84.0f, BY + 5.0f, P_SPLIT_NOTE, KD * 0.70f);
        onKey(SPX, BY + 36.0f, P_GLIDE_ON, 0, true, juce::Colour(0xfff2f2ee));
    }

    /* ---- the programs: the display, SELECT and VALUE, WRITE, GLOBALS, PREV, NEXT; TEMPO; STUDIO, PHONE */
    {
        auto *o = add<Oled>(*this);
        o->setBounds(Rectangle<float>(OLX, OLY, OLW, OLH).toNearestInt());
        oledView = o;
        encoder(ENCX, BY - 26.0f, [this](int d) { selectTurn(d); }, SK);
        encoder(ENCX, BY + 28.0f, [this](int d) { valueTurn(d); }, SK);
        button(982, BY - 22.0f, [this] { writeDialog(); }, [] { return false; });
        button(1042, BY - 22.0f, [this] { openPage(page == P_GLOBAL ? P_HOME : P_GLOBAL); }, [this] { return page == P_GLOBAL; });
        auto stepProg = [this](int d) {
            return [this, d] {
                const int n = proc.programCount();
                if (n > 0)
                    gotoProgram((juce::jlimit(0, n - 1, proc.getCurrentProgram()) + d + n) % n);
            };
        };
        button(982, BY + 30.0f, stepProg(-1), [] { return false; });
        button(1042, BY + 30.0f, stepProg(1), [] { return false; });
        button(1110, BY - 22.0f, [this] { if (onStudio) onStudio(); }, [] { return false; });
        button(1110, BY + 30.0f, [this] { proc.remote.showPanel(*this, juce::Rectangle<int>(48, 30).withCentre({1110, (int)(BY + 30.0f)})); },
               [this] { return proc.remote.isEnabled(); });
        /* WAV / MIDI: pressed they make the file, dragged it goes into the DAW (common/SwtdDrag.h) */
        for (auto kind : {swtd::drag::Key::WAV, swtd::drag::Key::MIDI}) {
            const bool wav = kind == swtd::drag::Key::WAV;
            auto &k = wav ? dragWav : dragMidi;
            k = std::make_unique<swtd::drag::Key>(kind, "PONYHOF", [this, wav](swtd::drag::Take &t) { return proc.dragTake(t, wav); });
            k->body = juce::Colour(0xff35363a);
            k->text = col::legend;
            k->lit = col::cyan;
            k->fontFn = [](float h) { return font(Face::label, h); };
            addAndMakeVisible(*k);
            place(k.get(), DRAGX, BY + (wav ? -22.0f : 30.0f), 66.0f, 22.0f);
        }
    }
}

/* ------------------------------------------------------------------------------ painting --- */
void Panel::paintBackground(juce::Graphics &g, float sc)
{
    paintBackgroundRaw(g, sc);
}

void Panel::paintBackgroundRaw(juce::Graphics &g, float sc)
{
    using namespace juce;
    using namespace L;
    auto all = Rectangle<float>(0.0f, 0.0f, (float)W, (float)H);
    auto face = Rectangle<float>(CHEEK, 0.0f, (float)W - 2.0f * CHEEK, FACE_B);
    /* the face: the Poly D's charcoal, a fine powder coat, the lamp's fall-off */
    g.setGradientFill(ColourGradient(Colour(0xff3d3e41), face.getX(), face.getY(), Colour(0xff313235), face.getX(), face.getBottom(), false));   /* (the Poly D's mid grey, as in the photos) */
    g.fillRect(face);
    drawCoat(g, face, sc);
    rvart::lampFalloff(g, face);
    {   /* the lamp up left: a soft pool of light on the powder coat, fading across the panel (a touch, no beam) */
        ColourGradient pool(Colour(0x16fff4e6), face.getX() + face.getWidth() * 0.18f, face.getY() - 40.0f,
                            Colour(0x00fff4e6), face.getX() + face.getWidth() * 0.62f, face.getY() + face.getHeight() * 0.9f, true);
        g.setGradientFill(pool);
        g.fillRect(face);
    }
    /* the strip under it: the piano hinge, then the black left-hand panel and ours */
    {
        auto strip = Rectangle<float>(CHEEK, FACE_B, (float)W - 2.0f * CHEEK, (float)H - FACE_B);
        g.setGradientFill(ColourGradient(Colour(0xff17181a), 0.0f, strip.getY(), Colour(0xff0c0c0d), 0.0f, strip.getBottom(), false));
        g.fillRect(strip);
        g.setColour(Colour(0xff060606));
        g.fillRect(strip.withHeight(9.0f));
        for (float x = CHEEK + 6.0f; x < (float)W - CHEEK - 6.0f; x += 22.0f) {
            g.setColour(Colour(0xff2a2b2d));
            g.fillRoundedRectangle(Rectangle<float>(x, FACE_B + 2.0f, 16.0f, 5.0f), 1.5f);
            g.setColour(Colours::white.withAlpha(0.10f));
            g.fillRect(Rectangle<float>(x + 1.0f, FACE_B + 2.5f, 14.0f, 0.8f));
        }
        g.setColour(Colours::white.withAlpha(0.09f));
        g.fillRect(strip.withTop(FACE_B + 9.0f).withHeight(1.0f));
        rvart::lampFalloff(g, strip.withTop(FACE_B + 10.0f));
    }
    beechCheekPair(g, all);

    auto C = [](float x, float y, float w, float h) { return Rectangle<float>(w, h).withCentre({x, y}); };
    printedLabels.clear();
    printedLines.clear();
    const Colour ln(0xffd8d8d3);
    auto hline = [&](float x0, float x1, float y) {
        g.setColour(ln.withAlpha(0.8f));
        g.fillRect(Rectangle<float>(x0, y - 0.6f, x1 - x0, 1.2f));
        printedLines.push_back(Rectangle<float>(x0, y - 0.6f, x1 - x0, 1.2f));
    };
    auto vline = [&](float x, float y0, float y1) {
        g.setColour(ln.withAlpha(0.8f));
        g.fillRect(Rectangle<float>(x - 0.6f, y0, 1.2f, y1 - y0));
        printedLines.push_back(Rectangle<float>(x - 0.6f, y0, 1.2f, y1 - y0));
    };
    /* a legend in the Poly D's condensed sans; its ink kept for the check */
    auto small = [&](float x, float y, const String &t, float size = 9.0f) {
        float sz = legendSize(size);
        auto f = font(Face::label, sz).withHorizontalScale(0.9f);
        float tw = textWidth(f, t) * 0.9f;
        g.setColour(col::legend);
        g.setFont(f);
        g.drawText(t, C(x, y, tw + 14.0f, sz + 4.0f), Justification::centred, false);
        printedLabels.push_back({C(x, y, tw, sz * 0.72f), t});
    };
    auto two = [&](float x, float y, const String &a, const String &b, float size = 9.0f) {
        small(x, y - size * 0.7f, a, size);
        small(x, y + size * 0.7f, b, size);
    };
    /* a section's name, the Poly D's way: thin, condensed, large, at the section's foot */
    auto secName = [&](float x0, float x1, float y, const String &t, float size = 25.0f) {
        auto f = font(Face::label, size).withHorizontalScale(0.86f);
        float tw = textWidth(f, t);
        g.setColour(col::legend);
        g.setFont(f);
        g.drawText(t, C((x0 + x1) * 0.5f, y, tw + 30.0f, size + 4.0f), Justification::centred, false);
        tw *= 0.86f;
        printedLabels.push_back({C((x0 + x1) * 0.5f, y, tw, size * 0.72f), t});
    };
    /* a knob's scale: the ticks and the printed numbers round it */
    auto scale = [&](float x, float y, float size, const std::vector<String> &marks, bool ticks = true) {
        float rt = size * 0.40f;
        int n = (int)marks.size();
        for (int i = 0; i < 11 && ticks; i++) {
            float a = -2.36f + 4.72f * (float)i / 10.0f;
            Point<float> p0(x + std::sin(a) * rt, y - std::cos(a) * rt), p1(x + std::sin(a) * (rt + 4.5f), y - std::cos(a) * (rt + 4.5f));
            g.setColour(ln.withAlpha(0.85f));
            g.drawLine(Line<float>(p0, p1), 1.0f);
        }
        for (int i = 0; i < n; i++)
            if (marks[(size_t)i].isNotEmpty()) {
                float a = -2.36f + 4.72f * (float)i / (float)(n - 1);
                small(x + std::sin(a) * (rt + 9.5f), y - std::cos(a) * (rt + 9.5f), marks[(size_t)i], 6.5f);
            }
    };
    const std::vector<String> TEN = {"0", "", "2", "", "4", "", "6", "", "8", "", "10"};
    const std::vector<String> TENR = {"0", "", "", "", "4", "", "6", "", "8", "", "10"};   /* (a neighbour close on the left: its 8 there) */

    for (float x : {S1, S2, S3, S5})
        vline(x, 18.0f, FACE_B - 14.0f);
    vline(S4, 18.0f, SEQ_T);

    /* CONTROLLERS */
    small(CA, R[0] - 56.0f, "TUNE", 9.5f);
    scale(CA, R[0], KD * 1.3f, {"-2.5", "", "", "", "0", "", "", "", "2.5"});
    two(CB, R[0] - 30.0f, "OSCILLATOR", "MODULATION", 8.0f);
    small(CB, R[0] + 27.0f, "ON", 7.0f);
    small(CA, R[1] - 26.0f, "MODE", 9.0f);
    small(CA - 24.0f, R[1] + 21.0f, "MONO", 6.5f);
    small(CA, R[1] + 21.0f, "UNI", 6.5f);
    small(CA + 24.0f, R[1] + 21.0f, "PARA", 6.5f);
    small(CB, R[1] - 26.0f, "AUTO DAMP", 9.0f);
    small(CB, R[1] + 21.0f, "ON", 7.0f);
    small(CA, R[2] - 46.0f, "GLIDE", 9.5f);
    scale(CA, R[2], KD, TEN);
    small(CB, R[2] - 46.0f, "MODULATION MIX", 8.5f);
    scale(CB, R[2], KD, TEN);
    two(CB - 26.0f, R[2] + 50.0f, "OSC 4/", "FILTER EG", 6.0f);
    two(CB + 26.0f, R[2] + 50.0f, "NOISE/", "LFO", 6.0f);
    small(CA - 16.0f, R[3] + 24.0f, "OSC 4", 6.5f);
    small(CA + 18.0f, R[3] + 24.0f, "FILTER EG", 6.5f);
    small(CB - 14.0f, R[3] + 24.0f, "NOISE", 6.5f);
    small(CB + 16.0f, R[3] + 24.0f, "LFO", 6.5f);
    secName(S0, S1, NAMEY, "CONTROLLERS", 23.0f);

    /* OSCILLATOR BANK */
    {
        const std::vector<String> RN = {"LO", "32'", "16'", "8'", "4'", "2'"};
        const std::vector<String> FQ = {"-7", "", "-5", "", "-3", "", "-1", "", "1", "", "3", "", "5", "", "7"};
        for (int i = 0; i < 4; i++) {
            scale(ORG, R[i], KD * 1.0f, RN, false);
            for (int k = 0; k < 6; k++) {       /* the waveforms' symbols round the knob */
                float a = -2.36f + 4.72f * (float)k / 5.0f, rr = KD * 0.47f + 7.0f;
                auto r = C(OWV + std::sin(a) * rr, R[i] - std::cos(a) * rr, 12.0f, 8.0f);
                float x0 = r.getX(), x1 = r.getRight(), y0 = r.getY(), y1 = r.getBottom(), xm = r.getCentreX();
                Path p;
                switch (k) {
                case 0: p.startNewSubPath(x0, y1); p.lineTo(xm, y0); p.lineTo(x1, y1); break;
                case 1:
                    if (i == 3) { p.startNewSubPath(x0 + 2.0f, y1); p.lineTo(x0 + 2.0f, y0); p.lineTo(x1, y1); }   /* (osc 4: reverse saw) */
                    else { p.startNewSubPath(x0, y1); p.lineTo(x0 + r.getWidth() * 0.7f, y0); p.lineTo(x1, y1); }
                    break;
                case 2: p.startNewSubPath(x0, y1); p.lineTo(x1 - 2.0f, y0); p.lineTo(x1 - 2.0f, y1); break;
                case 3: p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(xm, y0); p.lineTo(xm, y1); p.lineTo(x1, y1); break;
                case 4: p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(x0 + r.getWidth() * 0.32f, y0); p.lineTo(x0 + r.getWidth() * 0.32f, y1); p.lineTo(x1, y1); break;
                default: p.startNewSubPath(x0, y1); p.lineTo(x0, y0); p.lineTo(x0 + 2.0f, y0); p.lineTo(x0 + 2.0f, y1); p.lineTo(x1, y1); break;
                }
                g.setColour(col::legend);
                g.strokePath(p, PathStrokeType(1.1f));
                printedLabels.push_back({r.reduced(1.0f), "wave"});
            }
            if (i == 0)
                two(OFQ, R[0] - 2.0f, "OSCILLATOR-1", "FREQUENCY", 10.0f);
            else {
                small(OFQ, R[i] - 47.0f, "OSCILLATOR-" + String(i + 1), 10.0f);
                scale(OFQ, R[i] + 8.0f, KD * 1.06f * 1.3f, FQ);
            }
        }
        small(ORG, R[0] - 54.0f, "RANGE", 9.0f);
        small(OWV, R[0] - 54.0f, "WAVEFORM", 9.0f);
        two(O4C + 46.0f, NAMEY - 10.0f, "OSC 4", "CONTROL", 7.0f);
        secName(S1, S2, NAMEY, "OSCILLATOR BANK");
    }

    /* MIXER: the name in its top, the volumes and their ON, FEEDBACK (EXT IN), NOISE, OVERLOAD */
    {
        pony::nameMark(g, C(770.0f, 36.0f, 230.0f, 34.0f), Colour(0xffe9e9e5));
        printedLabels.push_back({C(770.0f, 36.0f, 150.0f, 30.0f), "name"});
        for (int i = 0; i < 4; i++) {
            small(MV, R[i] - 44.0f, "VOLUME", 9.0f);
            scale(MV, R[i], KD, TEN);
            small(MR + 27.0f, R[i] - 4.0f, "ON", 6.5f);
            hline(MV + 42.0f, MR - 29.0f, R[i] - 4.0f);
        }
        small(MR + 27.0f, MEXT, "ON", 6.5f);
        small(MR + 27.0f, MNOI, "ON", 6.5f);
        hline(MR + 50.0f, MK - 42.0f, MEXT);
        hline(MR + 50.0f, MK - 42.0f, MNOI);
        two(MK, MEXT - 48.0f, "FEEDBACK", "VOLUME", 8.5f);
        scale(MK, MEXT, KD, TEN);
        two(MK, MNOI - 48.0f, "NOISE", "VOLUME", 8.5f);
        scale(MK, MNOI, KD, TEN);
        small(MK, MEXT + 58.0f, "OVERLOAD", 7.0f);
        small(MK - 36.0f, MNOI + 68.0f, "WHITE", 7.0f);
        small(MK + 34.0f, MNOI + 68.0f, "PINK", 7.0f);
        secName(S2, S3, NAMEY, "MIXER");
    }

    /* FILTER, LOUDNESS CONTOUR */
    {
        small(FS, FSW[0] - 22.0f, "FILTER MODE", 7.0f);
        small(FS - 21.0f, FSW[0] + 21.0f, "LO", 6.5f);
        small(FS + 21.0f, FSW[0] + 21.0f, "HI", 6.5f);
        two(FS, FSW[1] - 26.0f, "FILTER", "MODULATION", 6.0f);
        two(FS, FSW[2] - 26.0f, "KEYBOARD", "CONTROL 1", 6.0f);
        two(FS, FSW[3] - 26.0f, "KEYBOARD", "CONTROL 2", 6.0f);
        small(FS, FSW[4] - 22.0f, "DECAY", 7.0f);
        for (int k = 1; k < 5; k++)
            small(FS, FSW[k] + 21.0f, "ON", 6.5f);
        two(FK[0], R[0] - 51.0f, "CUTOFF", "FREQUENCY", 8.0f);
        small(FK[1], R[0] - 44.0f, "EMPHASIS", 8.0f);
        two(FK[2], R[0] - 51.0f, "AMOUNT", "OF CONTOUR", 8.0f);
        scale(FK[0], R[0], KD, {"-4", "", "-2", "", "0", "", "2", "", "4"});
        scale(FK[1], R[0], KD, TEN);
        scale(FK[2], R[0], KD, TENR);
        const char *ad[3] = {"ATTACK", "DECAY", "SUSTAIN"};
        for (int row = 1; row <= 2; row++)
            for (int k = 0; k < 3; k++) {
                small(FK[k], R[row] - 44.0f, ad[k], 8.0f);
                scale(FK[k], R[row], KD, k == 0 ? TEN : TENR);
            }
        small((FK[0] + FK[2]) * 0.5f, R[1] + 46.0f, "FILTER", 10.5f);
        hline(S3, S5, SEQ_T);
        small((FK[0] + FK[2]) * 0.5f, SEQ_T - 11.0f, "LOUDNESS CONTOUR", 10.5f);
        vline(S3 + 75.0f, 18.0f, SEQ_T);
    }

    /* DISTORTION, CHORUS, HALL */
    {
        const char *dn[3] = {"DIST", "TONE", "LEVEL"};
        for (int k = 0; k < 3; k++) {
            small(DK[k], R[0] - 44.0f, dn[k], 9.0f);
            scale(DK[k], R[0], KD, TEN);
        }
        small(DON, R[0] + 21.0f, "ON", 7.0f);
        small((S4 + S5) * 0.5f, R[0] + 50.0f, "DISTORTION", 11.0f);
        hline(S4, S5, R[0] + 62.0f);
        small(CHO[0], R[1] + 40.0f, "I", 10.0f);
        small(CHO[1], R[1] + 40.0f, "II", 10.0f);
        small(DON, R[1] + 27.0f, "ON", 7.0f);
        small((S4 + S5) * 0.5f, R[1] + 52.0f, "CHORUS", 11.0f);
        hline(S4, S5, R[1] + 64.0f);
        const char *hn[3] = {"DECAY", "TONE", "MIX"};
        for (int k = 0; k < 3; k++) {
            small(DK[k], R[2] - 29.0f, hn[k], 8.0f);
            scale(DK[k], R[2] + 8.0f, KD * 0.86f, {}, true);
        }
        small(DON, R[2] + 27.0f, "ON", 7.0f);
        small((S4 + S5) * 0.5f, SEQ_T - 11.0f, "HALL", 11.0f);
    }

    /* the SEQUENCER */
    {
        /* (no black frames: the keys sit in the panel itself, as every other key) */
        const char *top[4] = {"HOLD/REST", "RESET/ACCENT", "ARP", "PATTERN"};
        const char *bot[4] = {"PROGRAM", "PAGE", "PLAY/STOP", "REC"};
        for (int k = 0; k < 4; k++) {
            small(SQB[k], SQBY[0] + 18.0f, top[k], 6.0f);
            small(SQB[k], SQBY[1] + 18.0f, bot[k], 6.0f);
        }
        for (int i = 0; i < 8; i++)
            small(SQL0 + SQLD * (float)i, SQBY[0] + 8.0f, String(i + 1), 6.0f);
        {   /* BACK and TIE: the arrows either side, their names boxed */
            for (int k = 0; k < 2; k++) {
                float cx = SQL0 + 3.5f * SQLD + (k == 0 ? -20.0f : 20.0f), ax = SQL0 + 3.5f * SQLD + (k == 0 ? -50.0f : 50.0f), ay = SQBY[1];
                Path tri;
                if (k == 0) tri.addTriangle(ax + 5.0f, ay - 6.0f, ax + 5.0f, ay + 6.0f, ax - 5.0f, ay);
                else tri.addTriangle(ax - 5.0f, ay - 6.0f, ax - 5.0f, ay + 6.0f, ax + 5.0f, ay);
                g.setColour(ln);
                g.fillPath(tri);
                auto bx = C(cx, ay + 18.0f, 30.0f, 10.0f);
                g.fillRoundedRectangle(bx, 2.5f);
                g.setColour(Colour(0xff313235));
                g.setFont(f5ui::font(f5ui::Face::label, 7.0f));
                g.drawText(k == 0 ? "BACK" : "TIE", bx, Justification::centred, false);
            }
        }
        for (int i = 0; i < 8; i++)
            small(PAD0 + PADD * (float)i, PADY + 31.0f, String(i + 1), 7.5f);
        secName(S3, S5, NAMEY, "SEQUENCER");
    }

    /* OUTPUT */
    small(OUTX, R[0] - 44.0f, "VOLUME", 8.5f);
    scale(OUTX, R[0], KD, TEN);
    small(OUTX, R[1] - 36.0f, "MASTER", 8.5f);
    scale(OUTX, R[1] + 8.0f, KD, TEN);
    pony::jack(g, {OUTX, R[2] + 6.0f}, 19.0f);
    pony::led(g, C(OUTX, R[3] - 30.0f, 16.0f, 16.0f), Colour(0xffffb020), 1.0f);   /* (POWER stays amber) */
    small(OUTX, R[3] - 16.0f, "POWER", 7.0f);
    pony::redKey(g, C(OUTX, R[3] + 14.0f, 26.0f, 26.0f), true, false, true, 7, Colour(0xffff1a0e));   /* (Knight Rider red) */   /* (POWER: always on) */
    secName(S5, S6, NAMEY, "OUTPUT", 21.0f);

    /* the strip: the left-hand panel's legends, ours, the nameplate, the maker's tag */
    {
        auto sideTitle = [&](float x, const String &t) {   /* a block's name, upright, to the left of its knobs */
            Graphics::ScopedSaveState st(g);
            g.addTransform(AffineTransform::rotation(-MathConstants<float>::halfPi, x, BY + 4.0f));
            auto f = font(Face::label, legendSize(9.0f));
            g.setFont(f);
            g.setColour(col::legend);
            g.drawText(t, C(x, BY + 4.0f, 120.0f, 14.0f), Justification::centred, false);
        };
        const float LK = KD * 0.64f;
        const char *dn[NLFODEST] = {"PITCH", "OSC 4", "CUTOFF", "EMPH", "LOUD", "DIST"};
        for (int l = 0; l < 2; l++) {
            const float x0 = LFX[l];
            sideTitle(x0 - 50.0f, l ? "LFO 2" : "LFO 1");
            small(x0 - 50.0f, BY + 55.0f, "SYNC", 6.0f);
            small(x0, BY - 50.0f, "RATE", 6.5f);
            small(x0 + LFD, BY - 50.0f, "AMOUNT", 6.5f);
            scale(x0, BY - 20.0f, LK, {"", "", "", "", "", ""});
            scale(x0 + LFD, BY - 20.0f, LK, {"-", "", "", "", "", "", "+"});
            small(x0, BY + 4.0f, "WAVE", 6.5f);
            small(x0 + LFD, BY + 4.0f, "TO", 6.5f);
            scale(x0, BY + 30.0f, LK, {}, false);
            scale(x0 + LFD, BY + 30.0f, LK, {}, false);
            for (int k = 0; k < NLFOSHAPE; k++) {   /* the shapes round WAVE: dots at the detents, the names in the display */
                float a = -2.36f + 4.72f * (float)k / (float)(NLFOSHAPE - 1), rr = LK * 0.40f + 3.0f;
                g.setColour(ln.withAlpha(0.85f));
                g.fillEllipse(Rectangle<float>(2.2f, 2.2f).withCentre({x0 + std::sin(a) * rr, BY + 30.0f - std::cos(a) * rr}));
            }
            for (int k = 0; k < NLFODEST; k++) {
                float a = -2.36f + 4.72f * (float)k / (float)(NLFODEST - 1), rr = LK * 0.40f + 3.0f;
                g.setColour(ln.withAlpha(0.85f));
                g.fillEllipse(Rectangle<float>(2.2f, 2.2f).withCentre({x0 + LFD + std::sin(a) * rr, BY + 30.0f - std::cos(a) * rr}));
            }
            juce::ignoreUnused(dn);
        }
        vline(266.0f, FACE_B + 16.0f, BY + 64.0f);
        vline(SPX - 64.0f, FACE_B + 16.0f, BY + 64.0f);
        sideTitle(SPX - 46.0f, "LOW SPLIT");
        small(SPX, BY - 12.0f, "ON", 6.5f);
        small(SPX + 84.0f, BY - 29.0f, "SPLIT", 6.5f);
        scale(SPX + 84.0f, BY + 5.0f, KD * 0.70f, {"C1", "", "", "", "", "", "C7"});
        small(SPX, BY + 22.0f, "GLIDE", 6.5f);
        small(SPX, BY + 50.0f, "ON", 6.5f);
        auto o = Rectangle<float>(OLX, OLY, OLW, OLH).expanded(5.0f);
        g.setColour(Colour(0xff0e0f11));
        g.fillRoundedRectangle(o, 4.0f);
        g.setColour(Colours::black);
        g.drawRoundedRectangle(o, 4.0f, 1.2f);
        small(ENCX, BY - 54.0f, "SELECT", 6.5f);
        small(ENCX, BY + 56.0f, "VALUE", 6.5f);
        small(982, BY - 2.0f, "WRITE", 7.0f);
        small(1042, BY - 2.0f, "GLOBALS", 7.0f);
        small(982, BY + 50.0f, "< PREV", 7.0f);
        small(1042, BY + 50.0f, "NEXT >", 7.0f);
        small(1110, BY - 2.0f, "STUDIO", 7.0f);
        small(1110, BY + 50.0f, "PHONE", 7.0f);
        small(DRAGX, BY - 2.0f, "DRAG TO DAW", 7.0f);
        small(DRAGX, BY + 50.0f, "DRAG TO DAW", 7.0f);
        pony::namePlate(g, C(1440.0f, BY + 2.0f, 280.0f, 54.0f), false);   /* (the plate carries the maker's logo) */
        drawTag(g, C(1440.0f, BY + 2.0f, 228.0f, 34.0f), Colour(0xff17181a));
    }

    /* a few years of use (worn round the knobs played most), dust only between the parts; the knobs' shadows */
    std::vector<Rectangle<float>> keepOut;
    std::vector<Point<float>> played;
    for (auto *c : getChildren())
        if (c->isVisible()) {
            keepOut.push_back(c->getBounds().toFloat());
            if (auto *kn = dynamic_cast<Knob *>(c))
                if (kn->getWidth() >= (int)KD - 1 && played.size() < 8 && (c->getX() * 7 + c->getY()) % 5 == 0)
                    played.push_back(c->getBounds().toFloat().getCentre());
        }
    rvart::wear(g, face, 1.0f / jmax(1.0f, g.getInternalContext().getPhysicalPixelScaleFactor()), played, keepOut);
    for (auto *c : getChildren()) {
        if (!c->isVisible())
            continue;
        auto o = c->getBounds().toFloat().getTopLeft();
        if (auto *kn = dynamic_cast<Knob *>(c)) {
            rvart::moogSprite(g, kn->cap() + o, 1 + kn->getX() * 7 + kn->getY() * 131, kn->wing ? 2 : kn->big ? 1 : 0, 0, 2);   /* (its shadow on the panel) */
        } else if (auto *b = dynamic_cast<Btn *>(c))
            if (!b->key && b->style == 0) {
                const Pose ps = poseOf(b->getX(), b->getY());
                Graphics::ScopedSaveState ss(g);
                auto cr = b->cap() + o;
                g.addTransform(AffineTransform::rotation(ps.ang, cr.getCentreX(), cr.getCentreY()).translated(ps.dx, ps.dy));
                rvart::buttonBody(g, cr, 1, ps.sunk, 1 + b->getX());
            }
    }
}

void Panel::beechCheekPair(juce::Graphics &g, juce::Rectangle<float> all)
{
    using namespace juce;
    /* PROBLEM 6's rendered wood (grain, pores, the varnish's light), stained lighter: the Poly D's orange-brown beech */
    for (int side = 0; side < 2; side++) {
        auto r = side ? all.withLeft((float)W - L::CHEEK) : all.withWidth(L::CHEEK);
        p6p::drawWoodCheek(g, r, side == 1, 1 + side);
        g.setColour(Colour(0xffc8722e).withAlpha(0.26f));
        g.fillRect(r);
        g.setGradientFill(ColourGradient(Colours::white.withAlpha(side ? 0.03f : 0.08f), r.getX(), r.getY(), Colours::transparentWhite, r.getX(), r.getY() + r.getHeight() * 0.5f, false));
        g.fillRect(r);
    }
    for (float x : {L::CHEEK, (float)W - L::CHEEK}) {
        bool left = x < 100.0f;
        g.setGradientFill(ColourGradient(Colours::black.withAlpha(0.55f), x, 0.0f, Colours::transparentBlack, x + (left ? 12.0f : -12.0f), 0.0f, false));
        g.fillRect(left ? Rectangle<float>(x, 0.0f, 12.0f, (float)H) : Rectangle<float>(x - 12.0f, 0.0f, 12.0f, (float)H));
    }
}

void Panel::paint(juce::Graphics &g)
{
    float sc = g.getInternalContext().getPhysicalPixelScaleFactor();
    /* (under the section zoom: the whole panel at the size without the zoom, the shown section sharp on top) */
    float full = sharp.full(sc);
    if (sharp.remake(background, backgroundScale, full)) {
        backgroundScale = full;
        background = swtd::picture(juce::Image::RGB, juce::jmax(1, (int)std::ceil(W * full)), juce::jmax(1, (int)std::ceil(H * full)), true);
        juce::Graphics bg(background);
        bg.addTransform(juce::AffineTransform::scale(full));
        paintBackground(bg, full);
    }
    g.drawImage(background, getLocalBounds().toFloat(), juce::RectanglePlacement::stretchToFit);
    sharp.draw(g, sc, backgroundScale, [this](juce::Graphics &zg, float d) { paintBackground(zg, d); });
}

void Panel::timerCallback()
{
    for (auto *l : live)
        l->poll();
    /* (a moment's message gone: home again) */
    if (msg.isNotEmpty() && juce::Time::getMillisecondCounterHiRes() * 0.001 - shownAt > SHOW_FOR + 0.8)
        msg.clear();
}

/* ============================================================================== the editor === */
PnyEditor::PnyEditor(PnyProcessor &p) : AudioProcessorEditor(&p), proc(p), panel(p)
{
    addAndMakeVisible(panel);
    panel.setBounds(0, 0, PnyPanel::W, PnyPanel::H);
    zoom.setSections(panel.zoomSections());   /* (the section zoom: a click on a section's name) */
    const double W = PnyPanel::W, H = PnyPanel::H;
    /* the window: never larger than the screen it opens on (a MacBook Air too); the first time as large as the screen
     * comfortably allows, after that as it was left */
    auto area = juce::Rectangle<int>(0, 0, 1920, 1080);
    if (auto *d = juce::Desktop::getInstance().getDisplays().getPrimaryDisplay())
        area = d->userArea;
    double fit = juce::jmin((area.getWidth() - 40) / W, (area.getHeight() - 90) / H);
    fit = juce::jlimit(0.4, 1.6, fit);
    /* the size it was left at, read before the limits below resize the empty window (that resize would otherwise
     * overwrite it with the smallest size); a new instance: the size last used anywhere */
    const double keptScale = (double)proc.uiScale.load();
    const bool keptSet = proc.uiScaleSet;
    setResizable(true, true);
    setResizeLimits((int)(W * 0.4), (int)(H * 0.4), (int)(W * juce::jmax(0.5, fit)), (int)(H * juce::jmax(0.5, fit)));
    getConstrainer()->setFixedAspectRatio(W / H);
    double s = keptSet ? keptScale : winsize::last("PONYHOF", juce::jmin(1.0, juce::jmin(0.7 * area.getWidth() / W, 0.7 * area.getHeight() / H)));
    s = juce::jlimit(0.4, fit, s);
    sized = true;
    setSize((int)std::lround(W * s), (int)std::lround(H * s));
    help.withManual(kManual, "PONYHOF");
    addAndMakeVisible(help);
    help.place(1612.0f / 1720.0f, (L::BY + 2.0f) / 640.0f, 0.017f);   /* (on the row of STUDIO and PHONE, in the free space before the nameplate) */
    swtd::fitToScreen(*this);   /* never larger than the screen it opens on */
    studio = std::make_unique<StudioView>(proc, panel);
    addChildComponent(*studio);
    studio->onPanel = [this] { showView(0); };
    panel.onStudio = [this] { showView(1); };
    if (proc.uiView.load() == 1)
        showView(1);
    tips.setFinder([this](juce::Component &c, juce::Point<int> pt) -> swtd::Found {
        juce::ignoreUnused(c, pt);
        swtd::Found f;
        if (auto *k = dynamic_cast<swtd::drag::Key *>(&c)) {
            f.label = k->what() == swtd::drag::Key::WAV ? "DRAG WAV" : "DRAG MIDI";
            return f;
        }
        if (studio != nullptr && studio->isParentOf(&c))
            return studio->tipAt(c, pt);
        if (auto *k = dynamic_cast<Knob *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Btn *>(&c)) f = k->tip(); else if (auto *k = dynamic_cast<Leds *>(&c)) f = k->tip();
        return f;
    });
    if (welcome::pending("PONYHOF")) {
        welcome::Card::Info wi;
        wi.plugin = "PONYHOF";
        wi.title = "PONYHOF";
        wi.glow = f5ui::col::cyan;
        for (int i = 1; i < f5::NFACTORY && i <= 3; i++)
            wi.signature.add(juce::String(f5::FACTORY[i].name).fromFirstOccurrenceOf("SIG ", false, false));
        welcomeCard = std::make_unique<welcome::Card>(wi);
        welcomeCard->onClose = [sp = juce::Component::SafePointer<PnyEditor>(this)] {
            if (sp != nullptr)
                sp->welcomeCard.reset();
        };
        addAndMakeVisible(*welcomeCard);
        welcomeCard->setBounds(getLocalBounds());
    }
}

PnyEditor::~PnyEditor() { studio.reset(); }

void PnyEditor::showView(int v)
{
    proc.uiView = v;
    const bool st = v == 1;
    studio->setVisible(st);
    panel.setVisible(!st);
    help.setVisible(!st);
    resized();
}

void PnyEditor::resized()
{
    if (studio != nullptr) {
        studio->setBounds(0, 0, StudioView::W, StudioView::H);
        studio->setTransform(juce::AffineTransform::scale((float)getWidth() / (float)StudioView::W));
    }
    if (welcomeCard != nullptr)
        welcomeCard->setBounds(getLocalBounds());
    help.place(1612.0f / 1720.0f, (L::BY + 2.0f) / 640.0f, 0.017f);   /* (on the row of STUDIO and PHONE, in the free space before the nameplate) */
    float s = (float)getWidth() / (float)PnyPanel::W;
    zoom.resized();                          /* (the panel\'s scale, or the zoomed section\'s) */
    if (!sized)
        return;
    proc.uiScale = s;
    proc.uiScaleSet = true;
    winsize::remember("PONYHOF", (double)s);
}

/* the section zoom's sections: each frame and its name, as the panel's picture draws them */
juce::StringArray PnyPanel::layoutProblems()
{
    juce::StringArray out;
    {   /* (the background drawn once: its lines recorded) */
        juce::Image im = swtd::picture(juce::Image::RGB, 8, 8, true);
        juce::Graphics g(im);
        g.addTransform(juce::AffineTransform::scale(8.0f / (float)W));
        paintBackgroundRaw(g, 1.0f);
    }
    struct Part { juce::String what; juce::Point<float> c; float r; juce::Rectangle<float> box; };
    std::vector<Part> parts;
    for (auto *c : getChildren()) {
        if (!c->isVisible())
            continue;
        auto b = c->getBounds().toFloat();
        juce::String nm = juce::String(typeid(*c).name()).fromLastOccurrenceOf("N", false, false) + " at " + juce::String((int)b.getCentreX()) + "," + juce::String((int)b.getCentreY());
        if (auto *k = dynamic_cast<Knob *>(c))
            parts.push_back({nm, b.getCentre(), (k->scaled() ? 0.45f : 0.36f) * b.getWidth(), {}});
        else if (auto *bt = dynamic_cast<Btn *>(c))
            parts.push_back({nm, {}, 0.0f, (bt->cap() + b.getPosition()).expanded(2.0f)});
        else if (auto *l = dynamic_cast<Leds *>(c)) {
            for (auto &q : l->points())                  /* (each LED: its body, not the glow's room) */
                parts.push_back({nm, {}, 0.0f, juce::Rectangle<float>(9.0f, 7.0f).withCentre(q)});
        }
        else if (dynamic_cast<szoom::Tab *>(c) == nullptr)   /* (a section's name: a click area over its title) */
            parts.push_back({nm, {}, 0.0f, b});
    }
    auto hits = [](const Part &p, juce::Rectangle<float> r) {
        if (p.r > 0.0f) {
            float x = juce::jlimit(r.getX(), r.getRight(), p.c.x), y = juce::jlimit(r.getY(), r.getBottom(), p.c.y);
            return p.c.getDistanceFrom({x, y}) < p.r;
        }
        return p.box.intersects(r);
    };
    for (auto &l : printedLines)
        for (auto &p : parts)
            if (hits(p, l))
                out.add("line " + l.toString() + " crosses " + p.what);
    for (size_t i = 0; i < printedLabels.size(); i++) {
        auto &a = printedLabels[i];
        for (auto &l : printedLines)
            if (a.first.intersects(l))
                out.add("legend '" + a.second + "' on a line " + l.toString());
        for (size_t j = i + 1; j < printedLabels.size(); j++)
            if (a.first.reduced(1.0f).intersects(printedLabels[j].first.reduced(1.0f)))
                out.add("legend '" + a.second + "' touches '" + printedLabels[j].second + "'");
        for (auto &p : parts) {
            Part q = p;
            if (q.r > 0.0f)
                q.r = q.r / 0.45f * 0.36f;   /* (a legend may sit by the scale's ticks, not on the knob) */
            if (hits(q, a.first.reduced(1.0f)))
                out.add("legend '" + a.second + "' on " + p.what);
        }
    }
    for (size_t i = 0; i < parts.size(); i++)
        for (size_t j = i + 1; j < parts.size(); j++) {
            auto &a = parts[i], &b = parts[j];
            bool o = a.r > 0.0f && b.r > 0.0f ? a.c.getDistanceFrom(b.c) < a.r + b.r - 2.0f
                   : a.r > 0.0f ? hits(a, b.box) : b.r > 0.0f ? hits(b, a.box) : a.box.intersects(b.box);
            if (o)
                out.add(a.what + " overlaps " + b.what);
        }
    return out;
}

std::vector<szoom::Section> PnyPanel::zoomSections()
{
    using namespace L;
    std::vector<szoom::Section> v;
    auto tab = [](float x0, float x1, const char *t, float size) {
        auto f = font(Face::label, size).withHorizontalScale(0.86f);
        float tw = textWidth(f, t) * 0.86f, cx = (x0 + x1) * 0.5f;
        return juce::Rectangle<float>(cx - tw * 0.5f - 6.0f, NAMEY - 14.0f, tw + 12.0f, 28.0f);
    };
    v.push_back({{S0, 0, S1 - S0, FACE_B}, tab(S0, S1, "CONTROLLERS", 23.0f)});
    v.push_back({{S1, 0, S2 - S1, FACE_B}, tab(S1, S2, "OSCILLATOR BANK", 25.0f)});
    v.push_back({{S2, 0, S3 - S2, FACE_B}, tab(S2, S3, "MIXER", 25.0f)});
    v.push_back({{S3, 0, S5 - S3, FACE_B}, tab(S3, S5, "SEQUENCER", 25.0f)});
    return v;
}
