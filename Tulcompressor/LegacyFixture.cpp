#include "Panel.h"
#include <fstream>
using namespace tulq;
int main() {
    ScopedJuceInitialiser_GUI gui;
    Processor p;
    for (int i : {Pre, Post, Drive, Sat, Eq, Threshold, Output})
        p.params[i]->setValueNotifyingHost(.35f + .01f * i);
    p.eq = true;
    p.post = true;
    MemoryBlock state;
    p.getStateInformation(state);
    std::ofstream("legacy.bin", std::ios::binary).write((char *)state.getData(), state.getSize());
    p.prepareToPlay(48000, 512);
    MidiBuffer m;
    AudioBuffer<float> a(2, 512);
    std::ofstream f("old.raw", std::ios::binary);
    for (int k = 0; k < 100; k++) {
        for (int i = 0; i < 512; i++)
            for (int j = 0; j < 2; j++)
                a.setSample(j, i, .32f * std::sin((i + 512 * k) * .11f + j));
        p.processBlock(a, m);
        f.write((char *)a.getReadPointer(0), 2048);
    }
}
