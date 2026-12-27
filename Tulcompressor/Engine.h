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
    SatEqMix,
    BypassInput,
    BypassSatEq,
    BypassComp,
    BypassOutput,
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
                          {"Ceiling", -12, 0, -1, "dBTP"},
                          {"SatEqMix", 0, 100, 100, "%"},
                          {"BypassInput", 0, 1, 0, ""},
                          {"BypassSatEq", 0, 1, 0, ""},
                          {"BypassComp", 0, 1, 0, ""},
                          {"BypassOutput", 0, 1, 0, ""}};
static_assert(sizeof(specs) / sizeof(Spec) == Count);
using Values = std::array<float, Count>;
inline Values defaults() {
    Values a{};
    for (int i = 0; i < Count; i++)
        a[i] = specs[i].init;
    return a;
}
// Endpoints are exact. Reversals begin at the last rendered sample.
struct Fade {
    float from = 0, value = 0, to = 0;
    int pos = 0, length = 0;
    void snap(float x) {
        from = value = to = x;
        pos = length = 0;
    }
    void set(float x, int samples) {
        if (x == to)
            return;
        from = value;
        to = x;
        pos = 0;
        length = samples;
    }
    float step() {
        if (pos >= length)
            return value;
        if (++pos == length)
            return value = to;
        float t = float(pos) / length;
        return value = from + (to - from) * t * t * (3 - 2 * t);
    }
};
inline float blend(float dry, float wet, float amount) {
    return amount == 1 ? wet : amount == 0 ? dry : (1 - amount) * dry + amount * wet;
}
struct Channel {
    History raw;
    Biquad hp, lp, eq[5];
    Saturator sat;
};
struct Engine {
    Kernel kernel;
    Fade matchRamp, sections[5];
    History inputWeight;
    int fadeSamples = 960, matchSamples = 19200;
    bool haveFixed = false, invalidMeasurement = false;
    std::atomic<bool> remeasure{false};
    int useful = 0;
    void startMatch() {
        original.prepare(fs);
        processed.prepare(fs);
        useful = 0;
        invalidMeasurement = false;
        // Freeze the applied level even if a previous ramp was still running.
        matchRamp.snap(matchDb);
        correction = matchDb;
        status = 1;
    }
    void measure(const float *dry, const float *wet, int n) {
        int previous = original.index;
        original.add(dry, n, tenth);
        processed.add(wet, n, tenth);
        if (previous == original.index)
            return;
        if (original.parts[previous] > 1e-6 && processed.parts[previous] > 1e-6)
            ++useful;
        if (original.index != 50)
            return;
        double a = original.integrated(), b = processed.integrated();
        if (!invalidMeasurement && useful >= 5 && std::isfinite(a) && std::isfinite(b) && a > -60 &&
            b > -60) {
            float result = float(std::clamp(a - b, -12., 12.));
            correction = result;
            matchRamp.set(result, matchSamples);
            haveFixed = true;
            status = 2;
        } else if (haveFixed)
            status = 2;
        else {
            correction = 0;
            matchRamp.set(0, matchSamples);
            status = 0;
        }
    }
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
        fadeSamples = int(std::round(fs * .020));
        matchSamples = int(std::round(fs * .400));
        inputWeight = {};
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
        if ((status.load() == 2 || (status.load() == 1 && haveFixed)) && recall.load() == -100)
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
        bool restart = remeasure.exchange(false);
        if (target[Match] < .5f) {
            matching = false;
            status = 0;
            correction = 0;
            haveFixed = false;
            matchRamp.set(0, matchSamples);
        } else if (std::isfinite(saved) && saved >= -12 && saved <= 12) {
            matching = true;
            haveFixed = true;
            correction = saved;
            status = 2;
            matchRamp.set(saved, matchSamples);
        } else if (!matching || restart || saved == 99) {
            if (first) {
                matchDb = 0;
                haveFixed = false;
            }
            matching = true;
            startMatch();
        }
        for (int k = 0; k < 5; k++) {
            float active = k == 4 ? float(target[Limit] >= .5f) : float(target[BypassInput + k] < .5f);
            if (first)
                sections[k].snap(active);
            else
                sections[k].set(active, fadeSamples);
        }
        if (first) {
            v = target;
            highOn = v[Hp] > 20;
            lowOn = v[Lp] < 20000;
            matchDb = correction;
            matchRamp.snap(matchDb);
            for (int i = 0; i < 33; i++)
                inputWeight.add(sections[0].value);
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
            float inputOn = sections[0].step(), satOn = sections[1].step(), compOn = sections[2].step(),
                  outOn = sections[3].step();
            inputWeight.add(inputOn);
            // Interpolate paired gains in dB with the same time-aligned weight.
            pre = gain(v[Pre] * inputOn);
            post = gain(v[Post] * inputWeight.delay(32));
            out = gain(v[Output]);
            for (int i = 0; i < n; i++) {
                auto &c = ch[i];
                if (!std::isfinite(data[i][j]) && playing)
                    invalidMeasurement = true;
                float input = sane(data[i][j]);
                peak[i] = std::max(peak[i], std::abs(input));
                c.raw.add(input);
                dry[i] = c.raw.delay(32);
                float y = input * pre;
                y += highOn * (float(c.hp.tick(y, hp)) - y);
                y += lowOn * (float(c.lp.tick(y, lp)) - y);
                y = blend(input * pre, y, inputOn);
                y = c.sat.tick(y, drive, push, level, &v[Sat], kernel, cross, leak);
                for (int b = 0; b < 5; b++)
                    y = float(c.eq[b].tick(y, eq[b]));
                // Saturator already retains the aligned, post-filter dry path.
                x[i] = blend(c.sat.in.delay(32), y, satOn * (v[SatEqMix] * .01f)) * post;
                detector = std::max(detector, std::abs(x[i]));
            }
            float cg = comp.tick(detector, v[Threshold], v[Knee], v[Ratio], attack, release, slow);
            float mixed[2]{};
            for (int i = 0; i < n; i++) {
                float wet = blend(x[i], comp.colour(x[i] * cg), compOn);
                mixed[i] = dry[i] * (1 - v[Mix] * .01f) + v[Mix] * .01f * wet;
                x[i] = mixed[i] * out;
            }
            matchDb = matchRamp.step();
            if (status.load(std::memory_order_relaxed) == 1 && playing)
                measure(dry, x, n);
            for (int i = 0; i < n; i++)
                x[i] = blend(mixed[i], x[i] * gain(matchDb), outOn);
            limiter.tick(x, n, gain(v[Ceiling]), sections[4].step());
            for (int i = 0; i < n; i++) {
                data[i][j] = sane(x[i]);
                peak[2 + i] = std::max(peak[2 + i], std::abs(data[i][j]));
            }
            peak[4] = std::max(peak[4], comp.gr * compOn);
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
