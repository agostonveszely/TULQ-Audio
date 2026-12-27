#pragma once
#include "Stages.h"
namespace tulq {
enum Id {
    Pre,
    Post,
    Hp,
    Lp,
    Drive,
    Sat,
    Eq = Sat + 5,
    Threshold = Eq + 5,
    Attack,
    Release,
    Knee,
    Ratio,
    Mix,
    Output,
    Match,
    Limit,
    Ceiling,
    Count
};
struct Spec {
    const char *id;
    float lo, hi, init;
    const char *unit;
    bool log = false;
};
constexpr Spec specs[] = {{"Pre", -24, 24, 0, "dB"},
                          {"Post", -24, 24, 0, "dB"},
                          {"HPF", 20, 1000, 20, "Hz", true},
                          {"LPF", 1000, 20000, 20000, "Hz", true},
                          {"Drive", 0, 100, 0, "%"},
                          {"SatLow", 0, 100, 100, "%"},
                          {"SatLoMid", 0, 100, 100, "%"},
                          {"SatMid", 0, 100, 100, "%"},
                          {"SatHiMid", 0, 100, 100, "%"},
                          {"SatHigh", 0, 100, 100, "%"},
                          {"EqLow", -12, 12, 0, "dB"},
                          {"EqLoMid", -12, 12, 0, "dB"},
                          {"EqMid", -12, 12, 0, "dB"},
                          {"EqHiMid", -12, 12, 0, "dB"},
                          {"EqHigh", -12, 12, 0, "dB"},
                          {"Threshold", -60, 0, 0, "dBFS"},
                          {"Attack", .02f, 30, 10, "ms", true},
                          {"Release", 20, 1500, 100, "ms", true},
                          {"Knee", 0, 12, 3, "dB"},
                          {"Ratio", 0, 4, 1, ""},
                          {"Mix", 0, 100, 100, "%"},
                          {"Output", -24, 24, 0, "dB"},
                          {"Match", 0, 1, 0, ""},
                          {"Limiter", 0, 1, 0, ""},
                          {"Ceiling", -12, 0, -1, "dBTP"}};
using Values = std::array<float, Count>;
inline Values defaults() {
    Values a{};
    for (int i = 0; i < Count; i++)
        a[i] = specs[i].init;
    return a;
}
struct Channel {
    History raw;
    Biquad hp, lp, eq[5];
    Saturator sat;
};
struct Engine {
    Kernel kernel;
    Channel ch[2];
    Compressor comp;
    Limiter limiter;
    Loudness original, processed;
    std::atomic<float> meters[6]{}, correction{0}, recall{-100};
    std::atomic<int> status{0};
    Values v = defaults(), last{};
    double fs = 48000;
    int phase = 0, tenth = 4800;
    bool first = true, matching = false;
    Coeff cross[4], hp, lp, eq[5];
    float smooth = 0, slow = 0, leak = 0, highOn = 0, lowOn = 0, matchDb = 0;
    float pre = 1, post = 1, out = 1, attack = 0, release = 0, drive = 0, push = 0, level = 0;
    void prepare(double rate) {
        fs = std::clamp(rate, 44100., 192000.);
        tenth = int(std::round(fs * .1));
        for (auto &c : ch)
            c = {};
        limiter.prepare(fs);
        comp = {};
        phase = 0;
        first = true;
        last.fill(-999);
        smooth = 1 - exp(-1 / (fs * .006));
        slow = 1 - exp(-1 / (fs * .32));
        leak = 1 - exp(-2 * pi * 8 / fs);
        int freq[] = {120, 500, 2000, 6000};
        for (int i = 0; i < 4; i++)
            cross[i] = design(LP, fs, freq[i]);
        if (status.load() == 2 && recall.load() == -100)
            recall = correction.load();
        matching = false;
        for (auto &m : meters)
            m = 0;
    }
    int latency() const { return int(limiter.delay.size()) + 32; }
    void coefficients() {
        if (last[Hp] != v[Hp])
            hp = design(HP, fs, v[Hp]);
        if (last[Lp] != v[Lp])
            lp = design(LP, fs, v[Lp]);
        int freq[] = {80, 300, 1000, 3500, 10000};
        for (int i = 0; i < 5; i++)
            if (last[Eq + i] != v[Eq + i])
                eq[i] = design(i == 0 ? Low : i == 4 ? High : Bell, fs, freq[i], v[Eq + i]);
        if (last[Attack] != v[Attack])
            attack = 1 - exp(-1000 / (fs * v[Attack]));
        if (last[Release] != v[Release])
            release = 1 - exp(-1000 / (fs * v[Release]));
        if (last[Drive] != v[Drive]) {
            float d = v[Drive] * .01f;
            drive = std::min(1.f, d * 4);
            push = gain(43 * d);
            level = std::sqrt(1 + .035f * push * push) / (push * 1.01735f);
        }
        last = v;
    }
    void process(float *const *data, int n, int frames, Values target, bool playing = true) {
        if (frames <= 0)
            return;
        for (int i = 0; i < Count; i++) {
            auto s = specs[i];
            target[i] = std::isfinite(target[i]) ? std::clamp(target[i], s.lo, s.hi) : s.init;
        }
        constexpr float ratios[] = {2, 4, 8, 12, 20};
        target[Ratio] = 1 - 1 / ratios[int(target[Ratio] + .5f)];
        float saved = recall.exchange(-100);
        if (target[Match] < .5f) {
            matching = false;
            status = 0;
            correction = 0;
        } else if (saved >= -12 && saved <= 12) {
            matching = true;
            correction = saved;
            status = 2;
        } else if (!matching || saved == 99) {
            matching = true;
            original.prepare(fs);
            processed.prepare(fs);
            correction = 0;
            status = 1;
        }
        if (first) {
            v = target;
            highOn = v[Hp] > 20;
            lowOn = v[Lp] < 20000;
            matchDb = correction;
            first = false;
        }
        float peak[6]{};
        for (int j = 0; j < frames; j++) {
            for (int i = 0; i < Count; i++) {
                float diff = target[i] - v[i];
                v[i] = std::abs(diff) < std::max(.00001f, std::abs(target[i]) * .000012f)
                           ? target[i]
                           : v[i] + smooth * diff;
            }
            highOn += smooth * (float(target[Hp] > 20) - highOn);
            lowOn += smooth * (float(target[Lp] < 20000) - lowOn);
            if (phase++ % 8 == 0)
                coefficients();
            phase &= 7;
            float x[2]{}, dry[2]{}, detector = 0;
            pre = gain(v[Pre]);
            post = gain(v[Post]);
            out = gain(v[Output]);
            for (int i = 0; i < n; i++) {
                auto &c = ch[i];
                float input = sane(data[i][j]);
                peak[i] = std::max(peak[i], std::abs(input));
                c.raw.add(input);
                dry[i] = c.raw.delay(32);
                float y = input * pre;
                y += highOn * (float(c.hp.tick(y, hp)) - y);
                y += lowOn * (float(c.lp.tick(y, lp)) - y);
                y = c.sat.tick(y, drive, push, level, &v[Sat], kernel, cross, leak);
                for (int b = 0; b < 5; b++)
                    y = float(c.eq[b].tick(y, eq[b]));
                x[i] = y * post;
                detector = std::max(detector, std::abs(x[i]));
            }
            float cg = comp.tick(detector, v[Threshold], v[Knee], v[Ratio], attack, release, slow);
            for (int i = 0; i < n; i++)
                x[i] = (dry[i] * (1 - v[Mix] * .01f) + v[Mix] * .01f * comp.colour(x[i] * cg)) * out;
            if (status.load(std::memory_order_relaxed) == 1 && playing) {
                original.add(dry, n, tenth);
                processed.add(x, n, tenth);
                if (original.index == 50) {
                    auto a = original.integrated(), b = processed.integrated();
                    if (a > -70 && b > -70) {
                        correction = float(std::clamp(a - b, -12., 12.));
                        status = 2;
                    } else
                        status = 0;
                }
            }
            matchDb += smooth * (correction.load(std::memory_order_relaxed) - matchDb);
            for (int i = 0; i < n; i++)
                x[i] *= gain(matchDb);
            limiter.tick(x, n, gain(v[Ceiling]), v[Limit]);
            for (int i = 0; i < n; i++) {
                data[i][j] = sane(x[i]);
                peak[2 + i] = std::max(peak[2 + i], std::abs(data[i][j]));
            }
            peak[4] = std::max(peak[4], comp.gr);
            peak[5] = std::max(peak[5], limiter.gr);
        }
        if (n == 1) {
            peak[1] = peak[0];
            peak[3] = peak[2];
        }
        for (int i = 0; i < 6; i++)
            if (peak[i] > meters[i].load())
                meters[i] = peak[i];
    }
};
} // namespace tulq
