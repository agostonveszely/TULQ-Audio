#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <cmath>
#include <vector>
#include <cstdint>
namespace tulq {
constexpr double pi = 3.141592653589793;
inline float gain(float db) { return std::exp(db * 0.11512925465f); }
inline float db(float x) { return 8.68588964f * std::log(std::max(x, 1e-10f)); }
inline float sane(float x) { return std::isfinite(x) ? std::clamp(x, -64.f, 64.f) : 0.f; }
struct Coeff {
    double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
};
struct Biquad {
    double s = 0, t = 0;
    double tick(double x, const Coeff &c) {
        double y = c.b0 * x + s;
        s = c.b1 * x - c.a1 * y + t;
        t = c.b2 * x - c.a2 * y;
        return y;
    }
};
enum Type { HP, LP, Low, Bell, High };
inline Coeff design(Type type, double fs, double f, double g = 0) {
    double w = 2 * pi * f / fs, c = cos(w), a = sin(w) / (type == Bell ? 1.6 : sqrt(2.)),
           A = pow(10., g / 40.);
    if (type == HP || type == LP) {
        double sign = type == HP ? -1 : 1, b = (1 - sign * c) * .5 / (1 + a);
        return {b, 2 * sign * b, b, -2 * c / (1 + a), (1 - a) / (1 + a)};
    }
    if (type == Bell) {
        double d = 1 + a / A;
        return {(1 + a * A) / d, -2 * c / d, (1 - a * A) / d, -2 * c / d, (1 - a / A) / d};
    }
    double p = A + 1, m = A - 1, z = 2 * sqrt(A) * a, h = type == High ? 1 : -1, d = p - h * m * c + z;
    return {A * (p + h * m * c + z) / d, -2 * A * (m * h + p * c) / d, A * (p + h * m * c - z) / d,
            2 * (h * m - p * c) / d, (p - h * m * c - z) / d};
}
// Four symmetric, windowed sinc phases. Each interpolator delays by 16 base samples.
struct Kernel {
    float taps[4][33]{};
    Kernel() {
        for (int p = 0; p < 4; p++) {
            double sum = 0;
            for (int i = 0; i < 33; i++) {
                double x = i - 16 + p * .25;
                double v =
                    std::abs(x) > 16 ? 0
                    : x == 0         ? 1
                             : sin(pi * x) / (pi * x) * (.42 + .5 * cos(pi * x / 16) + .08 * cos(pi * x / 8));
                sum += (taps[p][i] = float(v));
            }
            for (float &a : taps[p])
                a /= float(sum);
        }
    }
};
struct History {
    float h[66]{};
    int pos = 0;
    void add(float x) {
        if (--pos < 0)
            pos = 32;
        h[pos] = h[pos + 33] = x;
    }
    float delay(int n) const { return h[pos + n]; }
    float dot(const float *taps, int step = 1) const {
        float a = 0, b = 0, c = 0, d = 0;
        auto s = h + pos;
        for (int i = 0; i < 32; i += 4) {
            a += s[i] * taps[i * step];
            b += s[i + 1] * taps[(i + 1) * step];
            c += s[i + 2] * taps[(i + 2) * step];
            d += s[i + 3] * taps[(i + 3) * step];
        }
        return (a + b) + (c + d) + s[32] * taps[32 * step];
    }
};
struct Saturator {
    History in, down[4];
    float dc = 0;
    Biquad split[4];
    float tick(float x, float drive, float push, float level, const float *mix, const Kernel &k,
               const Coeff *cross, float leak) {
        in.add(x);
        float delta = 0;
        for (int p = 0; p < 4; p++) {
            float residual = 0;
            if (drive > 0) {
                float u = in.dot(k.taps[p]);
                float v = u * push + .085f;
                float shaped = (v / std::sqrt(1 + v * v) - .08469458f) * level;
                residual = drive * (shaped - u);
            }
            down[p].add(residual);
            // Time-reversed interpolation kernel for decimation.
            delta += down[p].dot(k.taps[p] + 32, -1) * .25f;
        }
        dc += leak * (delta - dc);
        delta -= dc;
        // Decompose only the difference. By linearity this equals splitting both
        // paths and recombining clean + sum(mix[i] * (wet[i]-clean[i])).
        float y = in.delay(32) + delta * mix[4] * .01f;
        for (int i = 0; i < 4; i++)
            y += float(split[i].tick(delta, cross[i])) * (mix[i] - mix[i + 1]) * .01f;
        return y;
    }
};
struct Compressor {
    float gr = 0, make = 0;
    static float curve(float over, float knee, float slope) {
        if (over <= -.5f * knee)
            return 0;
        if (over >= .5f * knee)
            return over * slope;
        float x = over + .5f * knee;
        return x * x * slope / (2 * knee);
    }
    float tick(float peak, float threshold, float knee, float slope, float attack, float release,
               float slow) {
        float target = curve(db(peak) - threshold, knee, slope);
        gr += (target - gr) * (target > gr ? attack : release);
        float wanted = peak > .0001f ? std::min(9.f, .55f * curve(-16 - threshold, knee, slope)) : 0;
        make += slow * (wanted - make);
        return gain(make - gr);
    }
    float colour(float x) const { return x * (1 - .016f * std::min(gr * .1f, 1.f) * x * x / (1 + x * x)); }
};
struct Loudness {
    Coeff shelf, rlb;
    Biquad a[2], b[2];
    int count = 0, index = 0;
    double sum = 0, parts[50]{}, blocks[50 - 4 + 1]{};
    void prepare(double rate) {
        *this = {};
        double k = tan(pi * 1681.974450955533 / rate), q = .7071752369554196,
               v = pow(10., 3.999843853973347 / 20), m = pow(v, .4996667741545416), d = 1 + k / q + k * k;
        shelf = {(v + m * k / q + k * k) / d, 2 * (k * k - v) / d, (v - m * k / q + k * k) / d,
                 2 * (k * k - 1) / d, (1 - k / q + k * k) / d};
        k = tan(pi * 38.13547087602444 / rate);
        q = .5003270373238773;
        d = 1 + k / q + k * k;
        rlb = {1, -2, 1, 2 * (k * k - 1) / d, (1 - k / q + k * k) / d};
    }
    void add(const float *x, int channels, int tenth) {
        if (index >= 50)
            return;
        for (int i = 0; i < channels; i++) {
            double z = b[i].tick(a[i].tick(x[i], shelf), rlb);
            sum += z * z;
        }
        if (++count == tenth) {
            parts[index] = sum / tenth;
            sum = 0;
            count = 0;
            if (index >= 3)
                blocks[index - 3] =
                    .25 * (parts[index] + parts[index - 1] + parts[index - 2] + parts[index - 3]);
            ++index;
        }
    }
    double integrated() const {
        double gate = pow(10., (-70 + .691) / 10), mean = 0;
        for (int pass = 0; pass < 2; pass++) {
            int n = 0;
            mean = 0;
            for (double e : blocks)
                if (e > gate) {
                    mean += e;
                    ++n;
                }
            if (!n)
                return -200;
            mean /= n;
            gate = std::max(gate, .1 * mean);
        }
        return -.691 + 10 * log10(mean);
    }
};
struct PeakDetector {
    float buffer[130]{};
    int pos = 0;
    float tick(float x, const float (&taps)[12][65], bool active) {
        if (--pos < 0)
            pos = 64;
        buffer[pos] = buffer[pos + 65] = x;
        if (!active)
            return 0;
        float peak = std::abs(buffer[pos + 32]);
        for (int p = 1; p < 12; p++) {
            float a = 0, b = 0, c = 0, d = 0;
            for (int i = 0; i < 64; i += 4) {
                a += buffer[pos + i] * taps[p][i];
                b += buffer[pos + i + 1] * taps[p][i + 1];
                c += buffer[pos + i + 2] * taps[p][i + 2];
                d += buffer[pos + i + 3] * taps[p][i + 3];
            }
            peak = std::max(peak, std::abs((a + b) + (c + d)));
        }
        return peak;
    }
};
struct Limiter {
    PeakDetector peaks[2];
    float taps[12][65]{};
    std::vector<std::array<float, 2>> delay;
    std::vector<float> envelope;
    std::vector<int64_t> queue;
    int window = 0, head = 0, tail = 0;
    int64_t time = 0;
    double sum = 0;
    float held = 1, gr = 0, fast = 0, slow = 0;
    void prepare(double fs) {
        *this = {};
        window = int(fs * .002);
        delay.resize(window + 32);
        for (int p = 1; p < 12; p++)
            for (int j = 0; j < 64; j++) {
                double t = j - 32 + p / 12.;
                taps[p][j] = float(sin(pi * t) / (pi * t) * (.5 + .5 * cos(pi * t / 32)));
            }
        envelope.assign(window + 2, 1);
        queue.resize(window + 2);
        sum = window;
        fast = 1 - std::exp(-1 / (fs * .045));
        slow = 1 - std::exp(-1 / (fs * .32));
    }
    void tick(float *x, int n, float ceiling, float enable) {
        float peak = 0;
        for (int i = 0; i < n; i++) {
            peak = std::max(peak, peaks[i].tick(x[i], taps, true));
        }
        float required = std::min(1.f, ceiling * .98855f / std::max(peak, 1e-12f));

        int size = window + 2;
        // Sliding minimum followed by a boxcar. Every contributing minimum
        // contains the peak corresponding to the sample leaving the delay.
        if (head != tail && queue[head] < time - window)
            head = (head + 1) % size;
        while (head != tail) {
            int last = (tail + size - 1) % size;
            if (envelope[queue[last] % size] < required)
                break;
            tail = last;
        }
        envelope[time % size] = required;
        queue[tail] = time;
        tail = (tail + 1) % size;
        float target = envelope[queue[head] % size];
        held = std::min(target, held + (target - held) * (slow + (fast - slow) * held));
        auto &slot = delay[time % delay.size()];
        sum += double(held) - history[time % window];
        history[time % window] = held;
        float g = float(sum / window);
        g = enable == 1 ? g : (1 - enable) + enable * g;
        gr = -db(g);
        for (int i = 0; i < n; i++) {
            float y = slot[i];
            slot[i] = x[i];
            x[i] = y * g;
        }
        ++time;
    }
    std::array<float, 400> history = []() {
        std::array<float, 400> a{};
        a.fill(1);
        return a;
    }();
};
} // namespace tulq
