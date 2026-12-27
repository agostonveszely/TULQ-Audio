#include "TestSupport.h"
Wave run(Values v, Wave x, int rate = 48000) {
    Engine e;
    e.prepare(rate);
    render(e, x, v);
    return x;
}
float difference(const Wave &a, const Wave &b) {
    float peak = 0;
    for (size_t i = 0; i < a.size(); i++)
        peak = max(peak, abs(a[i] - b[i]));
    return peak;
}
int main() {
    for (int rate : {44100, 48000, 88200, 96000, 176400, 192000}) {
        cout << "Hz " << rate << "\n";
        auto v = defaults();
        v[BypassComp] = 1;
        v[Drive] = 78;
        v[Eq + 1] = 8;
        v[Hp] = 90;
        v[Lp] = 9800;
        v[Pre] = 4;
        v[Post] = -2;
        Wave src = tone(4096, rate, 317);
        auto wet = run(v, src, rate);
        v[SatEqMix] = 0;
        auto dry = run(v, src, rate);
        v[SatEqMix] = 100;
        v[BypassSatEq] = 1;
        check(run(v, src, rate) == dry, "SAT/EQ bypass equals local dry", difference(wet, dry));
        v[BypassSatEq] = 0;
        for (float t : {.25f, .5f, .75f}) {
            v[SatEqMix] = 100 * t;
            auto y = run(v, src, rate);
            for (size_t j = 0; j < y.size(); j++)
                y[j] -= dry[j] * (1 - t) + wet[j] * t;
            float error = 0;
            for (float z : y)
                error = max(error, abs(z));
            check(error < 2e-6, "parallel mix residual", error);
        }
        v[Mix] = 0;
        check(run(v, src, rate) == run(defaults(), src, rate), "global dry", 0);
        Engine e;
        e.prepare(rate);
        v = defaults();
        v[Output] = 12;
        v[Match] = 1;
        auto x = tone(rate * 5, rate, 997, .15);
        render(e, x, v);
        check(e.matchDb == 0 && e.status == 2 && abs(e.correction + 12) < .001, "5s unity, target dB",
              e.correction);
        x = tone(int(rate * .4) - 1, rate);
        render(e, x, v);
        float old = e.matchDb;
        x = {.1f};
        render(e, x, v);
        check(e.matchRamp.pos == int(rate * .4) && abs(e.matchDb + 12) < .001 && old <= -11.99,
              "ramp samples", e.matchRamp.pos);
        e.remeasure = true;
        float prev = e.matchDb;
        x = tone(rate * 5, rate);
        render(e, x, v);
        check(e.matchDb == prev, "remeasure held dB", e.matchDb);
        v[Match] = 0;
        x = tone(int(rate * .4), rate);
        render(e, x, v);
        check(e.matchDb == 0, "disabled unity", e.matchDb);
        int latency = e.latency();
        for (int id = BypassInput; id <= BypassOutput; id++)
            v[id] = 1;
        x = tone(int(rate * .02), rate);
        render(e, x, v);
        for (int i = 0; i < 4; i++)
            check(e.sections[i].value == 0 && e.latency() == latency, "bypass samples", e.sections[i].pos);
    }
    for (int enabled : {0, 1}) {
        Engine a, b;
        a.prepare(48000);
        b.prepare(48000);
        auto v = defaults();
        v[Drive] = 94;
        v[Threshold] = -36;
        v[Output] = 15;
        v[Limit] = float(enabled);
        float err = 0;
        int t = 0;
        for (int count : {4096, 240000}) {
            auto l = tone(count, 48000, 997, .96), r = tone(count, 48000, 331, .91), ref = l, refR = r;
            v[Match] = float(t++);
            render(a, l, v, &r);
            v[Match] = 0;
            render(b, ref, v, &refR);
            err = max({err, difference(l, ref), difference(r, refR)});
        }
        check(err == 0 && a.status == 2, "loud heavy stereo activation vs untouched, max error", err);
    }
    for (int mode = 0; mode < 4; mode++) {
        Engine e;
        e.prepare(48000);
        auto v = defaults();
        v[Match] = 1;
        v[Output] = -16;
        Wave x(240000, 0);
        if (mode == 1)
            x = tone(240000, 48000, 997, .00001);
        if (mode == 2)
            x[400] = .8f;
        if (mode == 3) {
            x = tone(240000);
            x[41] = NAN;
            x[220] = INFINITY;
        }
        render(e, x, v);
        check(e.status == 0 && e.matchDb == 0, "invalid/low data rejected", mode);
    }
    auto v = defaults();
    v[Pre] = 12;
    v[Post] = -6;
    v[Hp] = 200;
    v[Lp] = 6000;
    v[Drive] = 90;
    v[Eq + 2] = 8;
    v[Threshold] = -24;
    v[Output] = 9;
    auto x = tone(8192);
    for (int mask = 0; mask < 16; mask++) {
        auto actual = v, ref = v;
        for (int i = 0; i < 4; i++)
            if (mask & (1 << i))
                actual[BypassInput + i] = 1;
        if (mask & 1) {
            ref[Pre] = ref[Post] = 0;
            ref[Hp] = 20;
            ref[Lp] = 20000;
        }
        if (mask & 2) {
            ref[Drive] = 0;
            ref[Eq + 2] = 0;
        }
        if (mask & 4)
            ref[BypassComp] = 1;
        if (mask & 8)
            ref[Output] = 0;
        float err = difference(run(actual, x), run(ref, x));
        check(err < 2e-6, "section combination residual", err);
    }
    Engine e;
    e.prepare(48000);
    v = defaults();
    v[BypassOutput] = 1;
    v[Output] = 18;
    v[Limit] = 1;
    auto hot = tone(8000, 48000, 997, 2);
    render(e, hot, v);
    auto tp = truePeak(hot);
    check(tp <= -1 && tp > -1.2, "limiter independent dBTP", tp);
    e.prepare(48000);
    v = defaults();
    v[Output] = 12;
    v[Match] = 1;
    e.recall = -12;
    float last = .1f, delta = 0;
    for (int k = 0; k < 200; k++) {
        v[Match] = float(k % 2);
        v[BypassOutput] = float((k / 3) % 2);
        Wave block(120 + k % 89, .1f);
        render(e, block, v);
        for (auto z : block) {
            if (k > 1)
                delta = max(delta, abs(z - last));
            last = z;
        }
    }
    check(delta < .001, "rapid MATCH and output switch max sample step", delta);
    e.prepare(48000);
    v = defaults();
    v[BypassSatEq] = 1;
    v[BypassComp] = 1;
    for (int k = 0; k < 30; k++) {
        v[Drive] = float(3 * k);
        v[Eq] = float(k % 12);
        x = tone(512);
        render(e, x, v);
    }
    v[BypassSatEq] = 0;
    x = tone(8192);
    render(e, x, v);
    check(abs(e.v[Drive] - 87) < .01 && e.v[Eq] > 4.99, "automation retained after bypass", e.v[Drive]);
    return failures != 0;
}
