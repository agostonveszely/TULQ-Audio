#pragma once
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
