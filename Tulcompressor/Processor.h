#pragma once
#include <juce_audio_processors/juce_audio_processors.h>
#include "Engine.h"
namespace tulq {
using namespace juce;
struct Processor final : AudioProcessor {
    Engine engine;
    RangedAudioParameter *params[Count]{};
    std::atomic<bool> post{false}, eq{false}, input{false};
    Processor()
        : AudioProcessor(BusesProperties()
                             .withInput("Input", AudioChannelSet::stereo(), true)
                             .withOutput("Output", AudioChannelSet::stereo(), true)) {
        for (int i = 0; i < Count; i++) {
            auto s = specs[i];
            ParameterID id{s.id, i >= SatEqMix ? 2 : 1};
            if (i == Ratio)
                params[i] = new AudioParameterChoice(id, s.id, {"2:1", "4:1", "8:1", "12:1", "20:1"}, 1);
            else if (i == Match || i == Limit || i >= BypassInput)
                params[i] = new AudioParameterBool(id, s.id, false);
            else {
                NormalisableRange<float> r(s.lo, s.hi);
                if (s.log)
                    r = NormalisableRange<float>(
                        s.lo, s.hi, [](float a, float b, float t) { return a * std::pow(b / a, t); },
                        [](float a, float b, float v) { return std::log(v / a) / std::log(b / a); });
                auto attr = AudioParameterFloatAttributes()
                                .withLabel(s.unit)
                                .withStringFromValueFunction([i](float v, int) {
                                    if ((i == Hp && v <= 20) || (i == Lp && v >= 20000))
                                        return String("OFF");
                                    return String(v, v >= 100 ? 0 : 2);
                                })
                                .withValueFromStringFunction([i](const String &str) {
                                    return str.equalsIgnoreCase("OFF") ? specs[i].init : str.getFloatValue();
                                });
                params[i] = new AudioParameterFloat(id, s.id, r, s.init, attr);
            }
            addParameter(params[i]);
        }
    }
    bool isBusesLayoutSupported(const BusesLayout &l) const override {
        auto a = l.getMainInputChannelSet();
        return a == l.getMainOutputChannelSet() &&
               (a == AudioChannelSet::mono() || a == AudioChannelSet::stereo());
    }
    void prepareToPlay(double rate, int) override {
        engine.prepare(rate);
        setLatencySamples(engine.latency());
    }
    void releaseResources() override {}
    void processBlock(AudioBuffer<float> &b, MidiBuffer &) override {
        ScopedNoDenormals no;
        Values v;
        for (int i = 0; i < Count; i++)
            v[i] = params[i]->convertFrom0to1(params[i]->getValue());
        bool playing = true;
        if (auto *ph = getPlayHead())
            if (auto pos = ph->getPosition())
                playing = pos->getIsPlaying() || isNonRealtime();
        engine.process(b.getArrayOfWritePointers(), b.getNumChannels(), b.getNumSamples(), v, playing);
    }
    const String getName() const override { return "Tulcompressor"; }
    bool acceptsMidi() const override { return false; }
    bool producesMidi() const override { return false; }
    bool isMidiEffect() const override { return false; }
    double getTailLengthSeconds() const override { return .15; }
    int getNumPrograms() override { return 1; }
    int getCurrentProgram() override { return 0; }
    void setCurrentProgram(int) override {}
    const String getProgramName(int) override { return {}; }
    void changeProgramName(int, const String &) override {}
    bool hasEditor() const override { return true; }
    AudioProcessorEditor *createEditor() override;
    void getStateInformation(MemoryBlock &b) override {
        XmlElement x("Tulcompressor");
        for (int i = 0; i < Count; i++)
            x.setAttribute(specs[i].id, double(params[i]->getValue()));
        x.setAttribute("postView", int(post));
        x.setAttribute("eqView", int(eq));
        x.setAttribute("inputMeter", int(input));
        float pending = engine.recall.load();
        if (params[Match]->getValue() > .5f && (engine.status == 2 || std::abs(pending) <= 12 ||
                                                (engine.status == 1 && engine.correction.load() != 0)))
            x.setAttribute("fixedGain", double(std::abs(pending) <= 12 ? pending : engine.correction.load()));
        copyXmlToBinary(x, b);
    }
    void setStateInformation(const void *data, int bytes) override {
        auto x = getXmlFromBinary(data, bytes);
        if (!x || !x->hasTagName("Tulcompressor"))
            return;
        for (int i = 0; i < Count; i++) {
            float t = float(x->getDoubleAttribute(specs[i].id, params[i]->getDefaultValue()));
            if (std::isfinite(t))
                params[i]->setValueNotifyingHost(std::clamp(t, 0.f, 1.f));
        }
        post = x->getBoolAttribute("postView");
        eq = x->getBoolAttribute("eqView");
        input = x->getBoolAttribute("inputMeter");
        engine.recall = float(x->getDoubleAttribute("fixedGain", 99));
    }
};
} // namespace tulq
