#pragma once
#include "Face.h"
namespace tulq {
struct Motor {
    float value = 0, from = 0, to = 0;
    double start = 0, duration = 0;
    void snap(float x) {
        value = from = to = x;
        duration = 0;
    }
    void advance(double now) {
        if (duration == 0)
            return;
        float t = float(std::clamp((now - start) / duration, 0., 1.));
        value = from + (to - from) * t * t * t * (10 + t * (-15 + 6 * t));
        if (t >= 1)
            snap(to);
    }
    void move(float target, double now) {
        advance(now);
        from = value;
        to = target;
        start = now;
        duration = from == to ? 0 : .095 + .3 * std::sqrt(std::abs(from - to));
    }
};
struct Panel final : AudioProcessorEditor, private Timer {
    Processor &p;
    Image base;
    Motor motors[6], scale, power[4];
    static constexpr int centres[4] = {275, 675, 773, 1309};
    bool post, eq;
    int grabbed = -1, slot = -1;
    float origin = 0, startY = 0, needle = 0, speed = 0, limGR = 0, levels[2]{-90, -90}, hold[2]{-90, -90};
    double expiry[2]{}, last = clockNow();
    static double clockNow() { return Time::getMillisecondCounterHiRes() * .001; }
    float read(int id) const { return p.params[id]->getValue(); }
    int idFor(int i) const { return i == 0 ? (post ? Post : Pre) : (eq ? Eq : Sat) + i - 1; }
    Panel(Processor &proc) : AudioProcessorEditor(proc), p(proc), post(p.post), eq(p.eq) {
        for (int i = 0; i < 6; i++)
            motors[i].snap(read(idFor(i)));
        scale.snap(eq);
        for (int i = 0; i < 4; i++)
            power[i].snap(1 - read(BypassInput + i));
        setOpaque(true);
        setResizable(true, false);
        getConstrainer()->setFixedAspectRatio(double(W) / H);
        setResizeLimits(846, 376, 2350, 1045);
        setSize(1316, 585);
        startTimerHz(60);
    }
    ~Panel() override {
        stopTimer();
        finish();
    }
    void finish() {
        if (grabbed >= 0)
            p.params[grabbed]->endChangeGesture();
        grabbed = slot = -1;
    }
    void sync(double now) {
        for (int i = 0; i < 4; i++) {
            auto &m = power[i];
            float active = 1 - read(BypassInput + i);
            if (m.to != active) {
                m.move(active, now);
                m.duration = .09;
            }
            m.advance(now);
        }
        bool a = post != p.post, b = eq != p.eq;
        post = p.post;
        eq = p.eq;
        if ((a && slot == 0) || (b && slot > 0))
            finish();
        double longest = 0;
        for (int i = 0; i < 6; i++) {
            auto &m = motors[i];
            if (slot == i)
                continue;
            float t = read(idFor(i));
            if (i == 0 ? a : b)
                m.move(t, now);
            else if (m.duration > 0) {
                m.to = t;
                m.advance(now);
            } else
                m.snap(t);
            if (i)
                longest = std::max(longest, m.duration);
        }
        if (b) {
            scale.move(eq, now);
            scale.duration = std::max(.09, longest);
        }
        scale.advance(now);
    }
    void timerCallback() override {
        double now = clockNow();
        float dt = float(std::clamp(now - last, 0., .08));
        last = now;
        sync(now);
        float meter[6];
        for (int i = 0; i < 6; i++)
            meter[i] = p.engine.meters[i].exchange(0);
        for (int i = 0; i < 2; i++) {
            float z = db(meter[i + (p.input ? 0 : 2)]);
            levels[i] = std::max(z, levels[i] - dt * 26);
            if (z >= hold[i]) {
                hold[i] = z;
                expiry[i] = now + 1.2;
            }
            if (now > expiry[i])
                hold[i] = std::max(z, hold[i] - dt * 36);
        }
        for (int i = 0; i < 8; i++) {
            speed += (610 * (std::min(20.f, meter[4]) - needle) - 44 * speed) * dt / 8;
            needle += speed * dt / 8;
        }
        limGR = std::max(meter[5], limGR - dt * 20);
        repaint();
    }
    void paint(G &g) override {
        if (base.isNull()) {
            base = Image(Image::RGB, W, H, true);
            G b(base);
            chassis(b);
        }
        g.addTransform(AffineTransform::scale(getWidth() / float(W), getHeight() / float(H)));
        g.drawImageAt(base, 0, 0);
        for (int i = 0; i < 4; i++) {
            float x = centres[i], light = std::clamp(power[i].value, 0.f, 1.f),
                  y = (i == 2 ? 133.f : 153.f) + 3 * light;
            frame(g, {x - 22, y - 20, 44, 40}, light);
            g.setColour(ink);
            Path ring;
            ring.addCentredArc(x, y + 1, 10, 10, 0, .62f, 5.66f, true);
            g.strokePath(ring, PathStrokeType(3.2f, PathStrokeType::curved, PathStrokeType::rounded));
            g.drawLine(x, y - 12, x, y, 3.2f);
        }
        for (auto d : dials) {
            float t = d.id == Pre ? motors[0].value : read(d.id);
            g.setColour(ink.withAlpha(.6f));
            radial(g, d.x + 1, d.y + 2, t, 0, d.r - 1, 8);
            g.setColour(ivory);
            radial(g, d.x, d.y, t, 0, d.r - 1, 6);
        }
        float end = post ? 186 : 140;
        g.setColour(ivory);
        g.drawLine(163, 163, end, 163, 10);
        metal(g, end, 163, 8);
        button(g, {424, 134, 86, 47}, "SAT", !eq);
        button(g, {540, 134, 85, 47}, "EQ", eq);
        for (int bank = 0; bank < 2; bank++) {
            float alpha = std::clamp(bank ? scale.value : 1 - scale.value, 0.f, 1.f);
            if (alpha == 0)
                continue;
            C c = ink.withAlpha(alpha);
            int count = bank ? 12 : 10;
            for (int i = 0; i <= count; i++) {
                float y = 516 - 300.f * i / count;
                int z = bank ? 2 * i - 12 : 10 * i;
                String txt = (bank && z > 0 ? "+" : "") + String(z);
                for (int x : {357, 687})
                    label(g, txt, x, y, 21, 42, c);
                g.setColour(c);
                for (int j = 0; j < 6; j++) {
                    int x = 381 + j * 57;
                    g.drawLine(x - 10, y, x + 10, y, 1.8f);
                }
            }
        }
        for (int i = 0; i < 5; i++) {
            float x = 409 + i * 57, y = 516 - 300 * motors[i + 1].value;
            frame(g, {x - 21, y - 21, 42, 42}, .13f);
            g.setColour(ink);
            g.fillRect(x - 18, y - 2, 36.f, 4.f);
        }
        for (int i = 0; i < 5; i++)
            button(g, {1172, 169.f + 59 * i, 73, 46}, p.params[Ratio]->getText(i * .25f, 8),
                   int(read(Ratio) * 4 + .5f) == i);
        float a = (std::clamp(needle, 0.f, 20.f) / 20 - .5f) * .92f;
        g.setColour(ink);
        g.drawLine(953 + 205 * std::tan(a), 354, 953 + 310 * std::sin(a), 559 - 310 * std::cos(a), 3);
        int state = p.engine.status;
        button(g, {1498, 458, 89, 52}, "MATCH",
               state == 2   ? 1.f
               : state == 1 ? .55f + .44f * std::sin(float(std::fmod(clockNow(), 1.) * 2 * pi))
                            : 0.f);
        button(g, {1312, 613, 100, 50}, "LIMITER", read(Limit));
        button(g, {1682, 667, 74, 49}, "IN", p.input);
        button(g, {1757, 667, 73, 49}, "OUT", !p.input);
        auto led = [&](float x, float y, int zone, bool on, bool round) {
            C c = zone == 2 ? C(0xffff3919) : zone == 1 ? C(0xffffd51a) : C(0xff8aff06);
            g.setColour(on ? c : c.darker(3.4f));
            if (round)
                disc(g, x, y, 6);
            else
                g.fillRoundedRectangle(x - 9, y - 7, 18, 14, 3);
            if (on) {
                g.setColour(c.withAlpha(.19f));
                disc(g, x, y, 12);
                g.setColour(ivory.withAlpha(.42f));
                disc(g, x, y - 2, 3);
            }
        };
        int marks[] = {6,   3,   0,   -1,  -3,  -5,  -7,  -9,  -12, -15, -18,
                       -21, -24, -27, -30, -33, -36, -42, -48, -54, -60};
        for (int i = 0; i < 21; i++) {
            float y = 182 + i * 21.2f;
            label(g, (i < 2 ? "+" : "") + String(marks[i]), 1754, y, 20, 45);
            for (int j = 0; j < 2; j++)
                led(1706 + 96 * j, y,
                    i < 3   ? 2
                    : i < 7 ? 1
                            : 0,
                    levels[j] >= marks[i] || (hold[j] >= marks[i] && (!i || hold[j] < marks[i - 1])), false);
        }
        for (int i = 0; i < 9; i++)
            led(1304 + 16 * i, 752, i < 5 ? 0 : i < 7 ? 1 : 2, limGR >= (i == 0 ? .1f : i * 1.5f), true);
    }
    void press(int id, float value) {
        auto *a = p.params[id];
        a->beginChangeGesture();
        a->setValueNotifyingHost(value);
        a->endChangeGesture();
    }
    void mouseDown(const MouseEvent &e) override {
        finish();
        sync(clockNow());
        float x = e.position.x * W / getWidth(), y = e.position.y * H / getHeight();
        auto hit = [&](float l, float t, float w, float h) { return Rect(l, t, w, h).contains(x, y); };
        for (int i = 0; i < 4; i++)
            if (hit(centres[i] - 24, i == 2 ? 111 : 129, 48, 53)) {
                press(BypassInput + i, 1 - read(BypassInput + i));
                sync(clockNow());
                repaint();
                return;
            }
        if (hit(75, 130, 176, 65))
            p.post = x < 135 ? false : x > 190 ? true : !post;
        else if (hit(420, 130, 95, 58))
            p.eq = false;
        else if (hit(535, 130, 95, 58))
            p.eq = true;
        else if (hit(1167, 165, 83, 292))
            press(Ratio, std::min(4, int((y - 165) / 59)) * .25f);
        else if (hit(1493, 453, 100, 62)) {
            if (read(Match) > .5f && (p.engine.status == 0 || e.mods.isShiftDown()))
                p.engine.remeasure = true;
            else
                press(Match, 1 - read(Match));
        } else if (hit(1307, 608, 110, 60))
            press(Limit, 1 - read(Limit));
        else if (hit(1678, 662, 157, 60)) {
            p.input = x < 1757;
            for (int j = 0; j < 2; j++)
                hold[j] = levels[j] = -90;
        } else {
            for (auto d : dials)
                if (std::hypot(x - d.x, y - d.y) < d.r + 8) {
                    grabbed = d.id;
                    if (grabbed == Pre)
                        slot = 0;
                }
            if (hit(381, 189, 285, 348))
                slot = 1 + int((x - 381) / 57);
            if (slot >= 0)
                grabbed = idFor(slot);
            if (grabbed < 0)
                return;
            origin = slot < 0 ? read(grabbed) : motors[slot].value;
            startY = y;
            if (slot >= 0)
                motors[slot].snap(origin);
            p.params[grabbed]->beginChangeGesture();
            if (e.getNumberOfClicks() > 1) {
                auto *a = p.params[grabbed];
                origin = a->getDefaultValue();
                a->setValueNotifyingHost(origin);
                if (slot >= 0)
                    motors[slot].snap(origin);
            }
        }
        sync(clockNow());
        repaint();
    }
    void mouseDrag(const MouseEvent &e) override {
        if (grabbed < 0)
            return;
        float y = e.position.y * H / getHeight();
        if (y == startY)
            return;
        float v = std::clamp(origin + (startY - y) / (e.mods.isShiftDown() ? 3000.f : 300.f), 0.f, 1.f);
        p.params[grabbed]->setValueNotifyingHost(v);
        if (slot >= 0)
            motors[slot].snap(v);
        origin = v;
        startY = y;
        repaint();
    }
    void mouseUp(const MouseEvent &) override { finish(); }
};
} // namespace tulq
