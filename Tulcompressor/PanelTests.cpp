#include "Panel.h"
#include <iostream>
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
    return 0;
}
