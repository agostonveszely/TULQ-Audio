#include "Panel.h"
#include <iostream>
#include <fstream>
using namespace tulq;
int main(int argc, char **argv) {
    ScopedJuceInitialiser_GUI gui;
    Processor p;
    p.prepareToPlay(48000, 512);
    std::unique_ptr<AudioProcessorEditor> editor(p.createEditor());
    auto &panel = dynamic_cast<Panel &>(*editor);
    auto now = Panel::clockNow();
    panel.press(Pre, .75f);
    panel.press(Post, .375f);
    panel.sync(now);
    p.eq = true;
    p.post = true;
    panel.sync(now);
    panel.sync(now + .12);
    float mid = panel.motors[1].value;
    if (mid <= .5f || mid >= 1 || panel.motors[0].value <= .375f)
        return 1;
    p.eq = false;
    panel.sync(now + .12);
    if (mid != panel.motors[1].value)
        return 2;
    panel.sync(now + 1);
    if (panel.motors[1].value != 1 || panel.motors[0].value != .375f || panel.read(Pre) != .75f ||
        panel.read(Sat) != 1 || panel.read(Eq) != .5f)
        return 3;
    Motor m;
    m.move(1, 0);
    m.advance(.13);
    float before = m.value;
    m.snap(before);
    m.advance(1);
    if (before != m.value || m.duration != 0)
        return 4;
    for (int fps : {30, 60, 120}) {
        m.snap(0);
        m.move(1, 0);
        for (int i = 1; i <= fps; i++)
            m.advance(double(i) / fps);
        if (m.value != 1)
            return 5;
    }
    panel.press(SatEqMix, .38f);
    for (int id = BypassInput; id <= BypassOutput; id++)
        panel.press(id, 1);
    MemoryBlock state;
    panel.press(Match, 1);
    p.engine.correction = -4.5f;
    p.engine.status = 2;
    p.getStateInformation(state);
    Processor q;
    q.setStateInformation(state.getData(), int(state.getSize()));
    q.prepareToPlay(48000, 128);
    AudioBuffer<float> audio(2, 128);
    audio.clear();
    MidiBuffer midi;
    q.processBlock(audio, midi);
    if (q.engine.status != 2 || q.engine.correction != -4.5f || !q.post || q.eq)
        return 6;
    for (int i = 0; i < Count; i++)
        if (std::abs(panel.read(i) - q.params[i]->getValue()) > 1e-5)
            return 7;
    std::cout << "PASS parameter and MATCH state round trip, motor recall, interruption, reversal, frame "
                 "rates, bank independence\n";
    for (int id = BypassInput; id <= BypassOutput; id++)
        panel.press(id, 0);
    panel.press(SatEqMix, 1);
    if (argc > 1) {
        panel.setSize(W, H);
        p.post = false;
        panel.press(Pre, .5f);
        panel.press(Match, 0);
        p.engine.status = 0;
        panel.sync(now + 2);
        panel.sync(now + 3);
        auto img = panel.createComponentSnapshot(panel.getLocalBounds());
        File f = File::getCurrentWorkingDirectory().getChildFile(argv[1]);
        f.deleteFile();
        FileOutputStream stream(f);
        if (!PNGImageFormat().writeImageToStream(img, stream))
            return 8;
    }
    Processor test, control;
    test.prepareToPlay(48000, 256);
    control.prepareToPlay(48000, 256);
    Panel ui(test);
    ui.setSize(W, H);
    auto mouse = [&](float x, float y, int clicks = 1, bool fine = false) {
        auto time = Time::getCurrentTime();
        return MouseEvent(
            Desktop::getInstance().getMainMouseSource(), {x, y},
            ModifierKeys(ModifierKeys::leftButtonModifier | (fine ? ModifierKeys::shiftModifier : 0)), 1, 0,
            0, 0, 0, &ui, &ui, time, {x, y}, time, clicks, false);
    };
    auto click = [&](float x, float y) {
        auto e = mouse(x, y);
        ui.mouseDown(e);
        ui.mouseUp(e);
    };
    for (int i = 0; i < 4; i++) {
        click(Panel::centres[i], i == 2 ? 136 : 155);
        if (ui.read(BypassInput + i) != 1)
            return 17;
        click(Panel::centres[i], i == 2 ? 136 : 155);
        if (ui.read(BypassInput + i) != 0)
            return 18;
    }
    for (int k : {Pre, Post, Drive, Sat, Eq, Threshold}) {
        float val = .3f + k * .016f;
        ui.press(k, val);
        control.params[k]->setValueNotifyingHost(val);
    }
    AudioBuffer<float> a(2, 256), b(2, 256);
    float maxError = 0;
    for (int block = 0; block < 500; block++) {
        if (block % 7 == 0)
            click(163, 163);
        if (block % 9 == 0)
            click(test.eq ? 465 : 580, 153);
        for (int i = 0; i < 256; i++)
            for (int c = 0; c < 2; c++) {
                float z = .25f * std::sin((block * 256 + i) * .15f + c);
                a.setSample(c, i, z);
                b.setSample(c, i, z);
            }
        test.processBlock(a, midi);
        control.processBlock(b, midi);
        for (int i = 0; i < 256; i++)
            for (int c = 0; c < 2; c++)
                maxError = std::max(maxError, std::abs(a.getSample(c, i) - b.getSample(c, i)));
    }
    if (maxError != 0)
        return 9;
    std::cout << "PASS 500 blocks during PRE/POST and SAT/EQ switching, max error " << maxError << "\n";
    click(585, 153);
    ui.mouseDown(mouse(409, 333));
    float atGrab = ui.motors[1].value;
    ui.mouseDrag(mouse(409, 348, 1, true));
    ui.mouseUp(mouse(409, 348));
    if (std::abs(ui.read(Eq) - (atGrab - .005f)) > 1.e-5 || ui.read(Sat) != control.params[Sat]->getValue())
        return 10;
    ui.mouseDown(mouse(409, 333, 2));
    ui.mouseUp(mouse(409, 333, 2));
    if (ui.read(Eq) != .5f)
        return 11;
    click(1360, 635);
    click(1700, 690);
    click(1210, 430);
    if (ui.read(Limit) != 1 || !test.input || ui.read(Ratio) != 1)
        return 12;
    std::cout << "PASS simulated mouse drag during recall, fine control, double-click, limiter, input meter, "
                 "ratio\n";
    if (argc > 2) {
        click(462, 158);
        click(1210, 248);
        click(1790, 690);
        click(110, 162);
        ui.press(Pre, .58f);
        ui.press(Output, .59f);
        ui.press(Mix, .74f);
        ui.press(Drive, .59f);
        ui.press(Threshold, .61f);
        ui.press(Hp, .29f);
        ui.press(Lp, .85f);
        ui.press(Attack, .64f);
        ui.press(Release, .57f);
        ui.press(Knee, .63f);
        float values[] = {.27f, .66f, .42f, .81f, .57f};
        for (int i = 0; i < 5; i++)
            ui.press(Sat + i, values[i]);
        ui.sync(Panel::clockNow() + 2);
        click(1540, 482);
        for (int block = 0; block < 950; block++) {
            for (int i = 0; i < 256; i++)
                for (int c = 0; c < 2; c++)
                    a.setSample(c, i, .25f * std::sin((block * 256 + i) * .15f + c));
            test.processBlock(a, midi);
            ui.last = Panel::clockNow() - .016;
            ui.timerCallback();
        }
        if (test.engine.status != 2 || ui.needle <= 0 || ui.levels[0] < -50)
            return 13;
        auto img = ui.createComponentSnapshot(ui.getLocalBounds());
        File f = File::getCurrentWorkingDirectory().getChildFile(argv[2]);
        if (f.exists())
            return 14;
        FileOutputStream stream(f);
        if (!PNGImageFormat().writeImageToStream(img, stream))
            return 15;
        std::cout << "PASS MATCH active, GR needle and LED response during 950 blocks\n";
    }
    Processor legacy;

    const unsigned char bytes[] = {
        86,  67,  50,  33,  35,  2,   0,   0,   60,  63,  120, 109, 108, 32,  118, 101, 114, 115, 105, 111,
        110, 61,  34,  49,  46,  48,  34,  32,  101, 110, 99,  111, 100, 105, 110, 103, 61,  34,  85,  84,
        70,  45,  56,  34,  63,  62,  32,  60,  84,  117, 108, 99,  111, 109, 112, 114, 101, 115, 115, 111,
        114, 32,  80,  114, 101, 61,  34,  48,  46,  51,  52,  57,  57,  57,  57,  57,  57,  52,  48,  51,
        57,  53,  51,  53,  53,  34,  32,  80,  111, 115, 116, 61,  34,  48,  46,  51,  53,  57,  57,  57,
        57,  57,  56,  52,  53,  48,  50,  55,  57,  50,  52,  34,  32,  72,  80,  70,  61,  34,  48,  46,
        48,  34,  32,  76,  80,  70,  61,  34,  49,  46,  48,  34,  32,  68,  114, 105, 118, 101, 61,  34,
        48,  46,  51,  56,  57,  57,  57,  57,  57,  56,  53,  54,  57,  52,  56,  56,  53,  51,  34,  32,
        83,  97,  116, 76,  111, 119, 61,  34,  48,  46,  52,  48,  48,  48,  48,  48,  48,  48,  53,  57,
        54,  48,  52,  54,  52,  53,  34,  32,  83,  97,  116, 76,  111, 77,  105, 100, 61,  34,  49,  46,
        48,  34,  32,  83,  97,  116, 77,  105, 100, 61,  34,  49,  46,  48,  34,  32,  83,  97,  116, 72,
        105, 77,  105, 100, 61,  34,  49,  46,  48,  34,  32,  83,  97,  116, 72,  105, 103, 104, 61,  34,
        49,  46,  48,  34,  32,  69,  113, 76,  111, 119, 61,  34,  48,  46,  52,  52,  57,  57,  57,  57,
        57,  53,  56,  50,  55,  54,  55,  52,  56,  55,  34,  32,  69,  113, 76,  111, 77,  105, 100, 61,
        34,  48,  46,  53,  34,  32,  69,  113, 77,  105, 100, 61,  34,  48,  46,  53,  34,  32,  69,  113,
        72,  105, 77,  105, 100, 61,  34,  48,  46,  53,  34,  32,  69,  113, 72,  105, 103, 104, 61,  34,
        48,  46,  53,  34,  32,  84,  104, 114, 101, 115, 104, 111, 108, 100, 61,  34,  48,  46,  53,  34,
        32,  65,  116, 116, 97,  99,  107, 61,  34,  48,  46,  56,  52,  57,  55,  55,  55,  50,  50,  49,
        54,  55,  57,  54,  56,  55,  53,  34,  32,  82,  101, 108, 101, 97,  115, 101, 61,  34,  48,  46,
        51,  55,  50,  55,  55,  49,  56,  50,  57,  51,  54,  54,  54,  56,  52,  34,  32,  75,  110, 101,
        101, 61,  34,  48,  46,  50,  53,  34,  32,  82,  97,  116, 105, 111, 61,  34,  48,  46,  50,  53,
        34,  32,  77,  105, 120, 61,  34,  49,  46,  48,  34,  32,  79,  117, 116, 112, 117, 116, 61,  34,
        48,  46,  53,  54,  48,  48,  48,  48,  48,  48,  50,  51,  56,  52,  49,  56,  53,  56,  34,  32,
        77,  97,  116, 99,  104, 61,  34,  48,  46,  48,  34,  32,  76,  105, 109, 105, 116, 101, 114, 61,
        34,  48,  46,  48,  34,  32,  67,  101, 105, 108, 105, 110, 103, 61,  34,  48,  46,  57,  49,  54,
        54,  54,  54,  54,  56,  54,  53,  51,  52,  56,  56,  49,  54,  34,  32,  112, 111, 115, 116, 86,
        105, 101, 119, 61,  34,  49,  34,  32,  101, 113, 86,  105, 101, 119, 61,  34,  49,  34,  32,  105,
        110, 112, 117, 116, 77,  101, 116, 101, 114, 61,  34,  48,  34,  47,  62,  0};
    for (int i = SatEqMix; i < Count; i++)
        legacy.params[i]->setValueNotifyingHost(i == SatEqMix ? 0 : 1);
    legacy.setStateInformation(bytes, sizeof(bytes));
    for (int i = SatEqMix; i < Count; i++)
        if (legacy.params[i]->getValue() != (i == SatEqMix ? 1 : 0))
            return 19;
    if (!legacy.eq || !legacy.post)
        return 20;
    std::cout << "PASS 1.0.0 state restores new defaults and old views, new parameters roundtrip\n";
    if (argc > 3) {
        std::ifstream ref(argv[3], std::ios::binary);
        legacy.prepareToPlay(48000, 512);
        AudioBuffer<float> data(2, 512);
        float residual = 0;
        for (int k = 0; k < 100; k++) {
            for (int i = 0; i < 512; i++)
                for (int j = 0; j < 2; j++)
                    data.setSample(j, i, .32f * std::sin((i + 512 * k) * .11f + j));
            legacy.processBlock(data, midi);
            float orig[512];
            if (!ref.read((char *)orig, sizeof(orig)))
                return 21;
            for (int i = 0; i < 512; i++)
                residual = std::max(residual, std::abs(orig[i] - data.getSample(0, i)));
        }
        std::cout << "1.0.0 render residual " << residual << "\n";
        if (residual > 1.e-6)
            return 22;
    }
    return 0;
}
