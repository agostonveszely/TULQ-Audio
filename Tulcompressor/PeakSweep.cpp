#include "TestSupport.h"
int main() {
    double highest = -100;
    int count = 0;
    Engine e;
    for (int rate : {44100, 48000, 96000, 192000}) {
        auto v = defaults();
        v[Limit] = 1;
        v[Ceiling] = -1;
        v[Mix] = 0;
        for (int j = 0; j < 20; j++) {
            auto x = tone(4800, rate, rate * (.01 + .025 * j), 3);
            for (int i = 1100; i < 2000; i++)
                x[i] *= .02;
            for (int i = 2400; i < 3600; i++)
                x[i] = 0;
            e.prepare(rate);
            render(e, x, v);
            double peak = truePeak(x);
            highest = max(highest, peak);
            if (peak > -1)
                count++;
        }
    }
    cout << "80 gated tone tests peak " << highest << " dBTP, over ceiling " << count << "\n";
    return count ? 1 : 0;
}
