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
    return 0;
}
