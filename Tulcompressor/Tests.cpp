#include "Engine.h"
#include <iostream>
#include <chrono>
#include <fstream>
#include <random>
#include <complex>
using namespace tulq;
using namespace std;
int failures = 0;
void check(bool good, const char *name, double value) {
    cout << (good ? "PASS " : "FAIL ") << name << " " << value << "\n";
    failures += !good;
}
using Wave = vector<float>;
Wave tone(int n, int fs = 48000, double f = 997, double a = .25) {
    Wave x(n);
    for (int i = 0; i < n; i++)
        x[i] = float(a * sin(2 * pi * f * i / fs));
    return x;
}
void render(Engine &e, Wave &x, Values v, Wave *right = nullptr) {
    int j = 0;
    while (j < int(x.size())) {
        int n = min(1 + (j * 19 + 63) % 1024, int(x.size()) - j);
        float *d[] = {x.data() + j, right ? right->data() + j : nullptr};
        e.process(d, right ? 2 : 1, n, v);
        j += n;
    }
}
double response(Coeff c, double hz) {
    auto z = polar(1., -2 * pi * hz / 48000);
    return 20 * log10(abs((c.b0 + c.b1 * z + c.b2 * z * z) / (1. + c.a1 * z + c.a2 * z * z)));
}
double truePeak(const Wave &x) {
    // Independent 16-phase 65-tap Hann-windowed reconstruction.
    double peak = 0;
    for (int p = 0; p < 16; p++) {
        double h[65]{};
        for (int j = 0; j < 65; j++) {
            double t = j - 32 + p / 16.;
            h[j] = t == 0 ? 1 : abs(t) > 32 ? 0 : sin(pi * t) / pi / t * (.5 + .5 * cos(pi * t / 32));
        }
        for (size_t i = 0; i + 65 <= x.size(); i++) {
            double v = 0;
            for (int j = 0; j < 65; j++)
                v += x[i + j] * h[j];
            peak = max(peak, abs(v));
        }
    }
    return 20 * log10(peak);
}
int main(int argc, char **argv) {
    for (int rate : {44100, 48000, 88200, 96000, 176400, 192000}) {
        Engine e;
        e.prepare(rate);
        auto x = tone(rate, rate), y = x;
        render(e, y, defaults());
        float error = 0;
        for (int i = 0; i < rate; i++)
            error = max(error, abs(y[i] - (i < e.latency() ? 0 : x[i - e.latency()])));
        cout << "Hz " << rate << " latency " << e.latency() << " samples ";
        check(error < 1e-6, "unity max error", error);
        auto v = defaults();
        v[Drive] = 78;
        v[Threshold] = -24;
        v[Limit] = 1;
        v[Output] = 19;
        v[Eq + 1] = 9;
        v[Hp] = 75;
        v[Lp] = 13500;
        e.prepare(rate);
        Wave r = x;
        auto t = chrono::steady_clock::now();
        render(e, x, v, &r);
        double ms = chrono::duration<double, milli>(chrono::steady_clock::now() - t).count();
        check(x == r && all_of(x.begin(), x.end(), [](float z) { return isfinite(z); }),
              "linked stereo, wall ms per second", ms);
    }
    for (auto type : {HP, LP, Low, Bell, High}) {
        auto c = design(type, 48000, 1000, 6);
        double d = response(c, 1000);
        check(abs(d - (type == Bell               ? 6.
                       : type == HP || type == LP ? -3.0103
                                                  : 3.)) < .001,
              "filter at cutoff/centre dB", d);
    }
    for (float ratio : {2, 4, 8, 12, 20}) {
        float g = Compressor::curve(12, 3, 1 - 1 / ratio);
        check(abs(g - (12 - 12 / ratio)) < 1e-5, "GR for +12 dB", g);
    }
    Compressor comp;
    for (int i = 0; i < 480; i++)
        comp.tick(1, -12, 0, .75, 1 - exp(-1. / 480), .1, 0);
    check(abs(comp.gr - 9 * (1 - exp(-1))) < .001, "10ms attack GR", comp.gr);
    for (int i = 0; i < 4800; i++)
        comp.tick(0, -12, 0, .75, .1, 1 - exp(-1. / 4800), 0);
    check(abs(comp.gr - 9 * (1 - exp(-1)) * exp(-1)) < .001, "100ms release GR", comp.gr);
    check(abs(Compressor::curve(0, 8, .75) - .75) < .0001, "soft knee centre GR",
          Compressor::curve(0, 8, .75));
    Engine e;
    auto v = defaults();
    Wave x = tone(240000);
    e.prepare(48000);
    v[Match] = 1;
    v[Output] = 6;
    render(e, x, v);
    check(abs(e.original.integrated() + 15.0512) < .06, "997Hz mono LUFS", e.original.integrated());
    check(e.status == 2 && abs(e.correction + 6) < .002, "MATCH dB", e.correction);
    Engine quiet;
    quiet.prepare(48000);
    Wave silence(240000);
    render(quiet, silence, v);
    check(quiet.status == 0, "silence rejected", quiet.status);
    for (int amount : {0, 10, 25, 50, 75, 100}) {
        e.prepare(48000);
        v = defaults();
        v[Drive] = float(amount);
        x = tone(96000);
        render(e, x, v);
        double power[4]{};
        for (int h = 1; h <= 3; h++) {
            complex<double> sum{};
            for (int i = 48000; i < 96000; i++)
                sum += double(x[i]) * polar(1., 2 * pi * 997 * i * h / 48000);
            power[h] = norm(sum);
        }
        double distortion = 100 * sqrt((power[2] + power[3]) / power[1]);
        cout << "Drive " << amount << " ";
        check(amount ? distortion > .001 : distortion < .001, "H2+H3 percent", distortion);
    }
    Wave source = tone(12000), total = source, wet = source;
    v = defaults();
    v[Drive] = 88;
    v[Threshold] = 0;
    e.prepare(48000);
    render(e, wet, v);
    for (int b = 0; b < 5; b++)
        v[Sat + b] = 0;
    e.prepare(48000);
    render(e, total, v);
    Wave clean = total;
    check(total[1024] == source[1024 - e.latency()], "clean SAT null",
          total[1024] - source[1024 - e.latency()]);
    for (int b = 0; b < 5; b++) {
        v[Sat + b] = 100;
        x = source;
        e.prepare(48000);
        render(e, x, v);
        v[Sat + b] = 0;
        float diff = 0;
        for (size_t i = 0; i < x.size(); i++) {
            total[i] += x[i] - clean[i];
            diff = max(diff, abs(x[i] - clean[i]));
        }
        check(diff > 1e-5, "single band delta", diff);
    }
    float error = 0;
    for (size_t i = 0; i < total.size(); i++)
        error = max(error, abs(total[i] - wet[i]));
    check(error < 2e-6, "sum of isolated SAT residuals max error", error);
    v[Mix] = 0;
    v[Pre] = 12;
    v[Post] = 12;
    v[Threshold] = -30;
    e.prepare(48000);
    render(e, source, v);
    check(source == clean, "dry alignment", source == clean);
    mt19937 gen(37);
    for (int f : {997, 11000, 18000, 0, -1}) {
        x = tone(24000, 48000, f, 2.4);
        if (!f)
            for (auto &z : x)
                z = uniform_real_distribution<float>(-3, 3)(gen);
        if (f < 0) {
            fill(x.begin(), x.end(), 0);
            x[400] = 5;
            x[800] = -4;
        }
        e.prepare(48000);
        v = defaults();
        v[Mix] = 0;
        v[Limit] = 1;
        v[Ceiling] = -1;
        render(e, x, v);
        auto tp = truePeak(x);
        cout << "source " << f << " ";
        check(tp <= -1, "16x peak dBTP", tp);
    }
    // Compare two independent instances under different buffer partitioning.
    Engine ref;
    ref.prepare(48000);
    e.prepare(48000);
    v = defaults();
    v[Drive] = 60;
    v[Sat + 2] = 35;
    v[Eq + 1] = -5;
    v[Threshold] = -18;
    v[Limit] = 1;
    x = tone(48000);
    Wave refx = x;
    render(e, x, v);
    float *ptr = refx.data();
    ref.process(&ptr, 1, int(refx.size()), v);
    check(x == refx, "block partition independence", x == refx);
    bool stable = true;
    for (int k = 0; k < 700; k++) {
        for (int i = 0; i < Count; i++)
            v[i] = uniform_real_distribution<float>(specs[i].lo, specs[i].hi)(gen);
        x = tone(1 + k % 319);
        x[0] = k % 2 ? INFINITY : NAN;
        render(e, x, v);
        for (auto a : x)
            stable &= isfinite(a);
    }
    check(stable, "automation and nonfinite input stress", stable);
    if (argc > 1) {
        ifstream f(argv[1], ios::binary);
        f.seekg(12);
        uint32_t length = 0;
        char tag[4]{};
        while (f.read(tag, 4) && f.read(reinterpret_cast<char *>(&length), 4)) {
            if (string(tag, 4) == "data")
                break;
            f.seekg(length + (length & 1), ios::cur);
        }
        int16_t sample;
        x.clear();
        while (x.size() < length / 2 && f.read(reinterpret_cast<char *>(&sample), 2))
            x.push_back(sample / 32768.f);
        v = defaults();
        v[Drive] = 50;
        v[Output] = 12;
        v[Threshold] = -20;
        v[Limit] = 1;
        e.prepare(48000);
        render(e, x, v);
        auto tp = truePeak(x);
        check(tp <= -1 && tp > -80, "external PCM dBTP", tp);
    }
    return failures ? 1 : 0;
}
