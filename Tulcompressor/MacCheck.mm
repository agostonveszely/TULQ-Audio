#include <algorithm>
#import <Cocoa/Cocoa.h>
#include <AudioToolbox/AudioToolbox.h>
#include <dlfcn.h>
#include "pluginterfaces/base/ipluginbase.h"
#include <cstdio>
#include "pluginterfaces/vst/ivstaudioprocessor.h"
static OSStatus input(void *, AudioUnitRenderActionFlags *, const AudioTimeStamp *, UInt32, UInt32 frames,
                      AudioBufferList *b) {
    for (unsigned c = 0; c < b->mNumberBuffers; c++) {
        float *x = (float *)b->mBuffers[c].mData;
        std::fill(x, x + frames, 0.f);
        x[0] = .25f;
    }
    return noErr;
}
int main(int argc, char **argv) {
    @autoreleasepool {
        if (argc != 3)
            return 1;
        [NSApplication sharedApplication];
        void *lib = dlopen(argv[1], RTLD_NOW);
        if (!lib) {
            puts(dlerror());
            return 2;
        }
        auto create = (AudioComponentFactoryFunction)dlsym(lib, "TulcompressorAUFactory");
        if (!create)
            return 3;
        AudioComponentDescription desc = {'aufx', 'Tlc1', 'Tulq', 0, 0};
        auto iface = (AudioComponentPlugInInterface *)create(&desc);
        if (!iface || iface->Open(iface, reinterpret_cast<AudioComponentInstance>(iface)))
            return 4;
        auto set = (OSStatus(*)(void *, UInt32, UInt32, UInt32, const void *, UInt32))iface->Lookup(
            kAudioUnitSetPropertySelect);
        auto init = (OSStatus(*)(void *))iface->Lookup(kAudioUnitInitializeSelect);
        auto render = (OSStatus(*)(void *, AudioUnitRenderActionFlags *, const AudioTimeStamp *, UInt32,
                                   UInt32, AudioBufferList *))iface->Lookup(kAudioUnitRenderSelect);
        if (!set || !init || !render)
            return 4;
        AudioStreamBasicDescription fmt{};
        fmt.mSampleRate = 48000;
        fmt.mFormatID = kAudioFormatLinearPCM;
        fmt.mFormatFlags = kAudioFormatFlagsNativeFloatPacked | kAudioFormatFlagIsNonInterleaved;
        fmt.mBytesPerPacket = fmt.mBytesPerFrame = 4;
        fmt.mFramesPerPacket = 1;
        fmt.mChannelsPerFrame = 2;
        fmt.mBitsPerChannel = 32;
        for (auto scope : {kAudioUnitScope_Input, kAudioUnitScope_Output})
            if (set(iface, kAudioUnitProperty_StreamFormat, scope, 0, &fmt, sizeof(fmt)))
                return 5;
        AURenderCallbackStruct cb{input, nullptr};
        if (set(iface, kAudioUnitProperty_SetRenderCallback, kAudioUnitScope_Input, 0, &cb, sizeof(cb)) ||
            init(iface))
            return 6;
        AudioTimeStamp stamp{};
        stamp.mFlags = kAudioTimeStampSampleTimeValid;
        AudioUnitRenderActionFlags flags = 0;
        float samples[2][512]{};
        struct {
            UInt32 n;
            AudioBuffer buffers[2];
        } out{2, {{1, 2048, samples[0]}, {1, 2048, samples[1]}}};
        if (render(iface, &flags, &stamp, 0, 512, (AudioBufferList *)&out))
            return 7;
        for (int c = 0; c < 2; c++)
            if (std::abs(samples[c][160] - .25f) > 1e-6)
                return 8;
        puts("PASS AUv2 stereo impulse at 48 kHz, sample 160");
        ((OSStatus(*)(void *))iface->Lookup(kAudioUnitUninitializeSelect))(iface);
        iface->Close(iface);
        auto bundle = [NSBundle bundleWithPath:[NSString stringWithUTF8String:argv[2]]];
        if (![bundle load])
            return 9;
        auto mod = dlopen([[bundle executablePath] fileSystemRepresentation], RTLD_NOW);
        if (!mod)
            return 10;
        auto enter = (bool (*)(CFBundleRef))dlsym(mod, "bundleEntry");
        auto ref = CFBundleCreate(nullptr, (__bridge CFURLRef)[bundle bundleURL]);
        if (!enter || !enter(ref))
            return 11;
        auto get = (Steinberg::IPluginFactory * (*)()) dlsym(mod, "GetPluginFactory");
        if (!get)
            return 12;
        auto factory = get();
        Steinberg::PClassInfo info{};
        if (!factory || factory->countClasses() < 2 || factory->getClassInfo(0, &info) != 0)
            return 13;
        printf("PASS VST3 factory %s %s\n", info.name, info.category);
        using namespace Steinberg::Vst;
        IComponent *instance = nullptr;
        IAudioProcessor *dsp = nullptr;
        if (factory->createInstance(info.cid, IComponent_iid, (void **)&instance) || !instance)
            return 14;
        if (instance->initialize(nullptr) || instance->queryInterface(IAudioProcessor_iid, (void **)&dsp))
            return 15;
        ProcessSetup setup{kRealtime, kSample32, 512, 48000};
        if (dsp->setupProcessing(setup))
            return 16;
        instance->activateBus(kAudio, Steinberg::Vst::kInput, 0, true);
        instance->activateBus(kAudio, Steinberg::Vst::kOutput, 0, true);
        if (instance->setActive(true))
            return 17;
        dsp->setProcessing(true);
        float src[2][512]{}, dst[2][512]{};
        src[0][0] = src[1][0] = .25f;
        float *inptr[] = {src[0], src[1]};
        float *outptr[] = {dst[0], dst[1]};
        AudioBusBuffers ib, ob;
        ib.numChannels = ob.numChannels = 2;
        ib.channelBuffers32 = inptr;
        ob.channelBuffers32 = outptr;
        ProcessData data;
        data.numSamples = 512;
        data.numInputs = data.numOutputs = 1;
        data.inputs = &ib;
        data.outputs = &ob;
        if (dsp->process(data) || dsp->getLatencySamples() != 160)
            return 18;
        for (int c = 0; c < 2; c++)
            for (int i = 0; i < 512; i++)
                if (std::abs(dst[c][i] - samples[c][i]) > 1e-6)
                    return 19;
        puts("PASS stereo VST3/AU impulse null within 1e-6, VST3 latency 160 samples");
        dsp->setProcessing(false);
        instance->setActive(false);
        dsp->release();
        instance->terminate();
        instance->release();
        factory->release();
        ((bool (*)())dlsym(mod, "bundleExit"))();
        CFRelease(ref);
        return 0;
    }
}
