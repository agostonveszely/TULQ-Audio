#pragma once
#include "Processor.h"
namespace tulq {
using G = Graphics;
using C = Colour;
using Rect = Rectangle<float>;
constexpr int W = 1880, H = 836;
const C ink(0xff211912), ivory(0xffffedcb), amber(0xffffa535);
inline void label(G &g, String s, float x, float y, float size, float width = 160, C colour = ink) {
    g.setColour(colour);
    g.setFont(Font(FontOptions("Arial Narrow", size, Font::bold)));
    g.drawText(s, Rect(x - width / 2, y - size * .65f, width, size * 1.3f), Justification::centred, true);
}
inline void grad(G &g, C a, C b, float x, float y, float h) {
    ColourGradient gradient(a, x, y, b, x, y + h, false);
    gradient.addColour(.46, a.interpolatedWith(Colours::white, .28f));
    g.setGradientFill(gradient);
}
inline void disc(G &g, float x, float y, float r) { g.fillEllipse(x - r, y - r, 2 * r, 2 * r); }
inline void metal(G &g, float x, float y, float r) {
    g.setColour(ink);
    disc(g, x, y, r + 2);
    for (int i = 0; i < 720; i++) {
        float t = i * .00872664626f;
        float light = .48f + .18f * std::cos(3 * t) + .21f * std::sin(5 * t) + .035f * std::sin(i * 59.f);
        g.setColour(C(0xff503e31).interpolatedWith(C(0xfffff6e5), light));
        g.drawLine(x, y, x + r * std::sin(t), y + r * std::cos(t), 1.6f);
    }
    g.setColour(Colours::white.withAlpha(.12f));
    for (float d = 3; d < r; d += 2)
        g.drawEllipse(x - d, y - d, 2 * d, 2 * d, .45f);
}
inline void frame(G &g, Rect r, float light) {
    g.setColour(ink.withAlpha(.32f));
    g.fillRoundedRectangle(r.translated(0, 5).expanded(2), 7);
    grad(g, C(0xff756353), C(0xff17110c), 0, r.getY(), r.getHeight());
    g.fillRoundedRectangle(r.expanded(2), 6);
    g.setColour(ink);
    g.fillRoundedRectangle(r, 5);
    grad(g, C(0xffeadac4).interpolatedWith(amber, light),
         C(0xffb89978).interpolatedWith(C(0xffff8616), light), 0, r.getY(), r.getHeight());
    g.fillRoundedRectangle(r.reduced(4), 4);
    g.setColour(ivory.withAlpha(.8f));
    g.drawRoundedRectangle(r.reduced(5), 4, 1.8f);
    if (light > 0) {
        g.setColour(C(0xffff8c00).withAlpha(.21f * light));
        g.drawRoundedRectangle(r.expanded(2), 6, 6);
    }
}
inline void button(G &g, Rect r, String s, float light) {
    frame(g, r, light);
    label(g, s, r.getCentreX(), r.getCentreY(), 25, r.getWidth() - 8);
}
struct Dial {
    int id;
    float x, y, r;
    const char *title;
    const char *unit;
};
constexpr Dial dials[] = {{Pre, 170, 373, 78, "INPUT", "dB"},
                          {Hp, 88, 668, 36, "HPF", "Hz"},
                          {Lp, 246, 668, 36, "LPF", "Hz"},
                          {Drive, 527, 706, 63, "DRIVE", "%"},
                          {Threshold, 956, 527, 66, "THRESHOLD", "dBFS"},
                          {Attack, 824, 714, 35, "ATTACK", "ms"},
                          {Release, 998, 714, 35, "RELEASE", "ms"},
                          {Knee, 1172, 714, 35, "KNEE", "dB"},
                          {Output, 1460, 282, 78, "OUTPUT", "dB"},
                          {Mix, 1372, 486, 42, "MIX", "%"},
                          {Ceiling, 1547, 701, 48, "CEILING", "dBTP"}};
inline float angle(float t) { return float((t - .5) * 1.5 * pi); }
inline void radial(G &g, float x, float y, float t, float from, float to, float thick) {
    float s = std::sin(angle(t)), c = -std::cos(angle(t));
    g.drawLine(x + s * from, y + c * from, x + s * to, y + c * to, thick);
}
inline void dialBase(G &g, Dial d) {
    auto [id, x, y, r, title, unit] = d;
    int steps = (id == Drive || id == Mix) ? 10 : r > 55 ? 12 : 6;
    label(g, title, x, y - r - (id == Threshold ? 55 : r > 55 ? 58 : 51), r > 70 ? 34 : 27);
    label(g, unit, x, y + r + (id == Threshold ? 12 : 28), id == Threshold ? 19 : 23);
    for (int i = 0; i <= steps * 2; i++) {
        float t = float(i) / (steps * 2);
        g.setColour(ink);
        radial(g, x, y, t, r + 4, r + (i % 2 ? 10 : 17), i % 2 ? 1.4f : 2.4f);
        if (i % (steps == 12 ? 4 : 2) || (id == Mix && i % 4 != 0))
            continue;
        auto s = specs[id];
        float z = s.log ? s.lo * std::pow(s.hi / s.lo, t) : s.lo + t * (s.hi - s.lo);
        String txt =
            z >= 1000
                ? (z >= 10000 || z == 1000 ? String(int(std::round(z * .001f))) : String(z * .001f, 1)) + "k"
                : (z > 0 && z < 1 ? String(z, 2) : String(int(std::round(z))));

        if ((id == Hp && i == 0) || (id == Lp && i == steps * 2))
            txt = "OFF";
        if (s.lo < 0 && z > 0)
            txt = "+" + txt;
        label(g, txt, x + (r + ((id == Hp || id == Lp) ? 26 : 33)) * std::sin(angle(t)),
              y - (r + 31) * std::cos(angle(t)), r > 55 ? 23 : 18, 46);
    }
    for (int i = 10; i > 0; i--) {
        g.setColour(ink.withAlpha(.043f));
        disc(g, x - 2, y + r * .13f, r + i);
    }
    grad(g, C(0xff695b4d), C(0xff0a0806), x, y - r, 2 * r);
    disc(g, x, y, r);
    for (int i = 0; i < 36; i++) {
        float t = i * float(pi / 18);
        g.setColour(ink.withAlpha(.8f));
        disc(g, x + .92f * r * std::sin(t), y + .92f * r * std::cos(t), r * .077f);
    }
    g.setColour(C(0xff161310));
    disc(g, x, y, .875f * r);
    grad(g, C(0xff463d34), C(0xff0d0906), x, y - r, 2 * r);
    disc(g, x, y, .82f * r);
    metal(g, x, y, r * .67f);
}
inline void logo(G &g) {
    g.setColour(ink);
    Path p;
    p.startNewSubPath(91, 59);
    p.lineTo(152, 23);
    p.startNewSubPath(120, 42);
    p.lineTo(120, 102);
    p.startNewSubPath(133, 42);
    p.lineTo(133, 89);
    p.cubicTo(133, 106, 155, 106, 155, 89);
    p.lineTo(155, 41);
    p.startNewSubPath(168, 18);
    p.lineTo(168, 100);
    p.lineTo(195, 100);
    p.startNewSubPath(211, 54);
    p.lineTo(211, 23);
    p.cubicTo(211, 5, 184, 5, 184, 23);
    p.lineTo(184, 75);
    p.cubicTo(184, 94, 211, 94, 211, 75);
    p.lineTo(211, 59);
    p.startNewSubPath(199, 59);
    p.lineTo(228, 59);
    p.lineTo(228, 74);
    p.lineTo(253, 74);
    g.strokePath(p, PathStrokeType(5));
    label(g, "A U D I O", 232, 96, 16, 70);
#if JUCE_MAC
    g.setFont(Font(FontOptions("Snell Roundhand", 89, Font::bold)));
#else
    g.setFont(Font(FontOptions("Segoe Script", 72, Font::bold)));
#endif
    g.drawText("Tulcompressor", 268, 0, 490, 103, Justification::centredLeft);
}
inline void chassis(G &g) {
    grad(g, C(0xffb8a496), C(0xffbca896), 0, 0, H);
    g.fillRect(0, 0, W, H);
    Random rand(37);
    for (int i = 0; i < 46000; i++) {
        float x = rand.nextFloat() * W, y = rand.nextFloat() * H;
        g.setColour((i % 2 ? ink : Colours::white).withAlpha(.045f));
        g.drawLine(x, y, x + rand.nextFloat() * 170, y, .7f);
    }
    g.setColour(ivory);
    g.drawRoundedRectangle(2, 2, W - 4, H - 4, 14, 3);
    g.setColour(ink);
    g.drawRoundedRectangle(1, 1, W - 2, H - 2, 14, 2);
    g.drawLine(18, 109, 1860, 109, 3);
    g.drawLine(54, 820, 1828, 820, 3);
    for (int x : {319, 723, 1264, 1645})
        g.drawLine(x, 117, x, 811, 3);
    g.drawLine(1279, 578, 1632, 578, 3);
    for (int x : {24, 1855})
        for (int y : {28, 804}) {
            metal(g, x, y, 15);
            g.setColour(ink);
            g.drawLine(x - 8, y, x + 8, y, 5);
            g.drawLine(x, y - 8, x, y + 8, 5);
        }
    logo(g);
    label(g, "PRE", 106, 162, 25);
    label(g, "POST", 223, 162, 25);
    metal(g, 163, 163, 21);
    g.setColour(ink);
    disc(g, 163, 163, 15);
    for (auto d : dials)
        dialBase(g, d);
    const char *names[] = {"LOW", "LO MID", "MID", "HI MID", "HIGH"};
    for (int i = 0; i < 5; i++) {
        int x = 409 + i * 57;
        label(g, names[i], x, 543, 21, 55);
        g.setColour(ink);
        g.fillRoundedRectangle(x - 5, 212, 10, 309, 5);
    }
    label(g, "FET COMPRESSOR", 975, 132, 34, 400);
    grad(g, C(0xff58473a), C(0xff17130e), 0, 165, 227);
    g.fillRoundedRectangle(759, 165, 386, 228, 7);
    g.setColour(ink);
    g.fillRoundedRectangle(770, 176, 364, 182, 5);
    ColourGradient glow(C(0xffffe495), 951, 307, C(0xffc46d28), 951, 110, true);
    glow.addColour(.75, C(0xffffbe60));
    g.setGradientFill(glow);
    g.fillRoundedRectangle(775, 181, 354, 173, 3);
    label(g, "GR", 955, 204, 27);
    label(g, "dB", 955, 318, 25);
    for (int i = 0; i <= 100; i++) {
        float t = i / 100.f, a = (t - .5f) * .92f;
        C c = i >= 75 ? C(0xffb62a0c) : ink;
        g.setColour(c);
        float s = sin(a), b = cos(a), r = i % 5 ? 300 : ((i % 25) ? 309 : 317);
        g.drawLine(953 + s * 299, 559 - b * 299, 953 + s * r, 559 - b * r, 3);
        if (i % 25 == 0 || i == 10 || i == 5 || i == 35)
            label(g, String(i / 5), 953 + s * 330, 559 - b * 330, 22, 32, c);
    }
    for (int x : {784, 1119})
        metal(g, x, 375, 7);
    for (int x : {1706, 1802}) {
        label(g, x == 1706 ? "L" : "R", x, 135, 28);
        g.setColour(ink);
        g.fillRoundedRectangle(x - 18, 158, 36, 466, 8);
    }
    label(g, "dB", 1754, 153, 22);
    g.setColour(ink);
    g.fillRoundedRectangle(1290, 738, 159, 29, 14);
    label(g, "GR", 1306, 719, 24);
}
} // namespace tulq
