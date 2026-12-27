#include "TestSupport.h"
// Run the same automation stream with different subdivisions of the same host events.
Wave transitions(int rate, int blockSize, int channels) {
    Engine e;
    e.prepare(rate);
    auto v = defaults();
    v[Pre] = 9;
    v[Post] = -9;
    v[Drive] = 60;
    v[Eq + 1] = 6;
    v[Threshold] = -21;
    v[Output] = 8;
    v[Limit] = 1;
    Wave a = tone(rate, rate, 241, .27), b = tone(rate, rate, 331, .32);
    for (int offset = 0, k = 0; offset < rate; k++) {
        int samples = min(rate - offset, 1 + (53 * k) % 643);
        v[BypassInput] = (k / 2) % 2;
        v[BypassSatEq] = (k / 3) % 2;
        v[BypassComp] = (k / 4) % 2;
        v[BypassOutput] = (k / 5) % 2;
        v[Match] = k % 2;
        v[SatEqMix] = (k * 31) % 101;
        v[Drive] = (k * 17) % 101;
        while (samples) {
            int n = min(samples, blockSize);
            float *ptr[] = {a.data() + offset, b.data() + offset};
            e.process(ptr, channels, n, v);
            offset += n;
            samples -= n;
        }
    }
    if (channels == 2)
        a.insert(a.end(), b.begin(), b.end());
    return a;
}
int main() {
    for (int rate : {44100, 48000, 96000, 192000}) {
        for (int n : {1, 2}) {
            auto a = transitions(rate, 1024, n), b = transitions(rate, 31, n);
            cout << rate << " Hz " << n << " channels ";
            check(a == b && all_of(a.begin(), a.end(), [](float v) { return isfinite(v); }),
                  "rapid automation block identity", a == b);
        }
        Engine e;
        e.prepare(rate);
        auto v = defaults();
        v[Pre] = 24;
        v[Post] = -24;
        v[BypassComp] = 1;
        float err = 0;
        for (int k = 0; k < 200; k++) {
            v[BypassInput] = k % 2;
            Wave dc(217, .24f);
            render(e, dc, v);
            if (k > 3)
                for (float z : dc)
                    err = max(err, abs(z - .24f));
        }
        check(err < 1e-6, "opposing PRE/POST rapid bypass residual", err);
    }
    // Measure the worst step against a sustained, nonzero level.
    for (int i = BypassInput; i <= BypassOutput; i++) {
        Engine e;
        e.prepare(48000);
        auto v = defaults();
        v[Pre] = 2;
        v[Post] = 3;
        v[Eq] = 3;
        v[Threshold] = -30;
        v[Output] = 4;
        Wave warm(96000, .12f);
        render(e, warm, v);
        float last = warm.back(), largest = 0;
        for (int k = 0; k < 100; k++) {
            v[i] = (k + 1) % 2;
            Wave x(50 + ((k * 313) % 2424), .12f);
            render(e, x, v);
            for (float z : x) {
                largest = max(largest, abs(z - last));
                last = z;
            }
        }
        cout << specs[i].id << " ";
        check(largest < .002, "max consecutive step", largest);
    }
    return failures != 0;
}
